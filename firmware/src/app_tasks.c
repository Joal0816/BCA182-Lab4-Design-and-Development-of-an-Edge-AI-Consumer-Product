#include "app_tasks.h"

#include "board_io.h"
#include "board_sensors.h"
#include "board_status.h"
#include "board_ui.h"
#include "classifier.h"
#include "hardware/ui.h"
#include "inference.h"
#include "model.h"
#include "queue.h"
#include "service_diagnostics.h"
#include "stm32f4xx_hal.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CAPTURE_WINDOW_SAMPLES 100U
#define PACKAGE_PRESENT_COUNTS 8U
#define PACKAGE_ABSENT_COUNTS 4U
#define CAPTURE_MAX_WINDOWS 10U
#define CAPTURE_MAX_SAMPLES (CAPTURE_WINDOW_SAMPLES * CAPTURE_MAX_WINDOWS)
#define CAPTURE_PERIOD_MS 20U
#define INFERENCE_SAMPLES 100U
#define INFERENCE_PERIOD_MS 20U

static QueueHandle_t feedback_queue;
static TaskHandle_t inference_task, feedback_task, diagnostic_task, board_task;
static TaskHandle_t capture_task;
LogBuffer g_log_buffer;
volatile DiagnosticSnapshot g_diagnostics;
ModuleDiagnosticRegistry g_module_diagnostics;
volatile BoardStatus g_board_status;

typedef struct {
    uint32_t timestamp_ms;
    int16_t accel_raw[3];
    int16_t gyro_raw[3];
    int32_t light_lux_x10;
    uint16_t proximity_counts;
    bool valid;
    bool light_valid;
    bool proximity_valid;
} CaptureSample;

static CaptureSample capture_buffer[CAPTURE_MAX_SAMPLES];
static MotionSample prediction_window[CAPTURE_WINDOW_SAMPLES];
static MotionSample inference_window[INFERENCE_SAMPLES];
static char capture_label[24];
static char capture_trial_id[24];
static uint32_t capture_window;
static uint32_t capture_windows;
static uint32_t capture_percent;
static const char *capture_phase = "IDLE";
static volatile UiClassification latest_classification = UI_STATE_UNAVAILABLE;
static volatile bool latest_classification_valid;
static volatile bool capture_active;

enum { LOG_FEEDBACK_RESULT = 1, LOG_HEAP_MINIMUM = 2 };

/* Task-context only; never blocks the producer on I/O. */
static void record_event(uint32_t event, uint32_t value)
{
    LogRecord record = {xTaskGetTickCount(), event, value};
    taskENTER_CRITICAL();
    log_buffer_push(&g_log_buffer, record);
    taskEXIT_CRITICAL();
}

static HandlingState handling_from_ui(UiClassification classification, bool valid)
{
    if (!valid) return HANDLING_UNAVAILABLE;
    switch (classification) {
    case UI_STATE_STABLE:
        return HANDLING_STABLE;
    case UI_STATE_NORMAL_HANDLING:
        return HANDLING_NORMAL;
    case UI_STATE_ROUGH_HANDLING:
        return HANDLING_ROUGH;
    default:
        return HANDLING_UNAVAILABLE;
    }
}

static const char *ui_state_text(void)
{
    if (!latest_classification_valid) return "UNAVAILABLE";
    switch (latest_classification) {
    case UI_STATE_STABLE:
        return "STABLE";
    case UI_STATE_NORMAL_HANDLING:
        return "NORMAL";
    case UI_STATE_ROUGH_HANDLING:
        return "ROUGH";
    default:
        return "UNAVAILABLE";
    }
}

static void print_fixed6(float value)
{
    int32_t micro = (int32_t)(value * 1000000.0f);
    if (micro < 0) {
        micro = -micro;
        printf("-%ld.%06ld", (long)(micro / 1000000), (long)(micro % 1000000));
    } else {
        printf("%ld.%06ld", (long)(micro / 1000000), (long)(micro % 1000000));
    }
}

static void print_tenths(int32_t value)
{
    const int32_t magnitude = value < 0 ? -value : value;
    printf("%s%ld.%ld", value < 0 ? "-" : "",
           (long)(magnitude / 10), (long)(magnitude % 10));
}

static bool token_valid(const char *token)
{
    if (token == NULL || *token == '\0') return false;
    const size_t length = strlen(token);
    if (length > 24U) return false;
    for (size_t i = 0U; i < length; ++i) {
        const char c = token[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9') || c == '_' || c == '-')) {
            return false;
        }
    }
    return true;
}

static void capture_trial(const char *session, const char *trial, const char *label,
                          uint32_t windows)
{
    const uint32_t sample_count = windows * CAPTURE_WINDOW_SAMPLES;
    if (sample_count == 0U || sample_count > CAPTURE_MAX_SAMPLES) {
        printf("capture: invalid window count\r\n");
        return;
    }

    (void)snprintf(capture_label, sizeof(capture_label), "%s", label);
    (void)snprintf(capture_trial_id, sizeof(capture_trial_id), "%s", trial);
    capture_window = 1U;
    capture_windows = windows;
    capture_percent = 0U;
    capture_phase = "GET READY";
    capture_active = true;
    board_led_blue_set(true);

    BoardSensorSnapshot context = {0};
    (void)board_sensors_read_context(&context);

    printf("capture: recording %lu samples (%lu windows) in 5 s\r\n",
           (unsigned long)sample_count, (unsigned long)windows);
    vTaskDelay(pdMS_TO_TICKS(5000U));
    capture_phase = "RECORDING";

    printf("schema_version,session_id,trial_id,timestamp_ms,"
           "accel_x_m_s2,accel_y_m_s2,accel_z_m_s2,"
           "gyro_x_rad_s,gyro_y_rad_s,gyro_z_rad_s,"
           "valid,status,label,ambient_illuminance_lux,proximity_counts,"
           "temperature_celsius,relative_humidity_percent\r\n");

    TickType_t wake = xTaskGetTickCount();
    uint32_t valid_samples = 0U;
    for (uint32_t i = 0U; i < sample_count; ++i) {
        BoardMotionSample motion;
        const bool motion_ok = board_sensors_read_motion(&motion);
        BoardSensorSnapshot light = {0};
        (void)board_sensors_read_light(&light);

        CaptureSample *sample = &capture_buffer[i];
        sample->timestamp_ms = motion.timestamp_ms;
        sample->valid = motion_ok && motion.valid;
        for (size_t axis = 0U; axis < 3U; ++axis) {
            sample->accel_raw[axis] = motion.accel_raw[axis];
            sample->gyro_raw[axis] = motion.gyro_raw[axis];
        }
        sample->light_lux_x10 = light.light_lux_x10;
        sample->proximity_counts = light.proximity_counts;
        sample->light_valid = light.light_valid;
        sample->proximity_valid = light.proximity_valid;
        if (sample->valid) valid_samples++;
        capture_window = (i / CAPTURE_WINDOW_SAMPLES) + 1U;
        capture_percent = (i * 100U) / sample_count;
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(CAPTURE_PERIOD_MS));
    }

    capture_phase = "SAVING";
    capture_percent = 100U;

    /* Run the deployed model on each captured window for independent validation. */
    for (uint32_t window = 0U; window < windows; ++window) {
        for (uint32_t i = 0U; i < CAPTURE_WINDOW_SAMPLES; ++i) {
            const CaptureSample *sample =
                &capture_buffer[window * CAPTURE_WINDOW_SAMPLES + i];
            MotionSample *target = &prediction_window[i];
            target->timestamp_ms = sample->timestamp_ms;
            target->status = sample->valid ? PARCEL_STATUS_OK
                                           : PARCEL_STATUS_INVALID_DATA;
            target->valid = sample->valid;
            for (size_t axis = 0U; axis < 3U; ++axis) {
                target->acceleration_m_s2[axis] =
                    board_motion_accel_m_s2(sample->accel_raw[axis]);
                target->angular_velocity_rad_s[axis] =
                    board_motion_gyro_rad_s(sample->gyro_raw[axis]);
            }
        }
        UiClassification classification = UI_STATE_UNAVAILABLE;
        const ParcelStatus status = parcelsense_infer_window(
            prediction_window, CAPTURE_WINDOW_SAMPLES, parcelsense_predict_calibrated,
            &classification);
        printf("predict: trial=%s window=%lu status=%d class=%d\r\n",
               trial, (unsigned long)(window + 1U), (int)status,
               (int)classification);
    }

    for (uint32_t i = 0U; i < sample_count; ++i) {
        const CaptureSample *sample = &capture_buffer[i];
        printf("1.0,%s,%s,%lu,", session, trial,
               (unsigned long)sample->timestamp_ms);
        print_fixed6(board_motion_accel_m_s2(sample->accel_raw[0])); printf(",");
        print_fixed6(board_motion_accel_m_s2(sample->accel_raw[1])); printf(",");
        print_fixed6(board_motion_accel_m_s2(sample->accel_raw[2])); printf(",");
        print_fixed6(board_motion_gyro_rad_s(sample->gyro_raw[0])); printf(",");
        print_fixed6(board_motion_gyro_rad_s(sample->gyro_raw[1])); printf(",");
        print_fixed6(board_motion_gyro_rad_s(sample->gyro_raw[2])); printf(",");
        printf("%s,%s,%s,", sample->valid ? "true" : "false",
               sample->valid ? "ok" : "sensor_fault", label);
        if (sample->light_valid) print_tenths(sample->light_lux_x10);
        printf(",");
        if (sample->proximity_valid) {
            printf("%u", (unsigned)sample->proximity_counts);
        }
        printf(",");
        if (context.temperature_valid) print_tenths(context.temperature_c_x10);
        printf(",");
        if (context.humidity_valid) print_tenths(context.humidity_pct_x10);
        printf("\r\n");
    }
    capture_phase = "DONE";
    printf("CAPTURE_DONE,%lu\r\n", (unsigned long)valid_samples);
    vTaskDelay(pdMS_TO_TICKS(500U));
    capture_active = false;
    board_led_blue_set(false);
}

static void handle_capture_command(char *line)
{
    if (strcmp(line, "PING") == 0) {
        printf("PONG\r\n");
        return;
    }
    if (strncmp(line, "R,", 2U) != 0) {
        printf("capture: expected R,<session>,<trial>,<label>[,<windows>]\r\n");
        return;
    }

    char *session = line + 2U;
    char *first = strchr(session, ',');
    if (first == NULL) {
        printf("capture: missing trial/label\r\n");
        return;
    }
    *first = '\0';
    char *trial = first + 1U;
    char *second = strchr(trial, ',');
    if (second == NULL) {
        printf("capture: missing label\r\n");
        return;
    }
    *second = '\0';
    char *label = second + 1U;

    uint32_t windows = 1U;
    char *count_text = strchr(label, ',');
    if (count_text != NULL) {
        *count_text = '\0';
        char *end = NULL;
        const long parsed = strtol(count_text + 1, &end, 10);
        if (end == count_text + 1 || *end != '\0' ||
            parsed < 1 || parsed > (long)CAPTURE_MAX_WINDOWS) {
            printf("capture: windows must be 1-%u\r\n", (unsigned)CAPTURE_MAX_WINDOWS);
            return;
        }
        windows = (uint32_t)parsed;
    }

    if (!token_valid(session) || !token_valid(trial)) {
        printf("capture: session/trial must be 1-24 chars [A-Za-z0-9_-]\r\n");
        return;
    }
    if (strcmp(label, "Stable") != 0 &&
        strcmp(label, "Normal Handling") != 0 &&
        strcmp(label, "Rough Handling") != 0) {
        printf("capture: label must be Stable, Normal Handling, or Rough Handling\r\n");
        return;
    }

    printf("capture: start session=%s trial=%s label=%s windows=%lu\r\n",
           session, trial, label, (unsigned long)windows);
    capture_trial(session, trial, label, windows);
}

static void CaptureTask(void *argument)
{
    (void)argument;
    char line[96];
    size_t length = 0U;
    for (;;) {
        uint8_t byte = 0U;
        if (!board_uart_read_byte(&byte, 200U)) {
            continue;
        }
        if (byte == '\r' || byte == '\n') {
            if (length > 0U) {
                line[length] = '\0';
                handle_capture_command(line);
                length = 0U;
            }
        } else if (length + 1U < sizeof(line)) {
            line[length++] = (char)byte;
        } else {
            length = 0U;
            printf("capture: command too long\r\n");
        }
    }
}

static void BoardTask(void *argument)
{
    (void)argument;
    board_sensors_init();
    board_ui_init();
    service_diagnostics_init();

    TickType_t wake = xTaskGetTickCount();
    uint32_t next_sensor = 0U;
    const char *last_state_text = "UNAVAILABLE";
    bool package_present = false;
    BoardSensorSnapshot snapshot = {0};
    for (;;) {
        if (capture_active) {
            board_ui_capture(capture_label, capture_trial_id, capture_window,
                             capture_windows, capture_percent, capture_phase);
            vTaskDelayUntil(&wake, pdMS_TO_TICKS(100));
            continue;
        }
        const uint32_t now = xTaskGetTickCount();
        if (!capture_active && (int32_t)(now - next_sensor) >= 0) {
            board_sensors_read(&snapshot);
            g_board_status.sensor_reads++;
            const uint32_t valid = (snapshot.temperature_valid ? 1U : 0U) |
                                   (snapshot.humidity_valid ? 2U : 0U) |
                                   (snapshot.light_valid ? 4U : 0U) |
                                   (snapshot.proximity_valid ? 8U : 0U) |
                                   (snapshot.motion_valid ? 16U : 0U);
            if (valid != 0x1FU) {
                g_board_status.sensor_faults++;
            }
            printf("board: t=%lu valid=0x%02lX temp=%ld.%ldC hum=%ld.%ld%% "
                   "light=%ld.%ldlux ps=%u accel_mg=%ld/%ld/%ld "
                   "gyro_mrad=%ld/%ld/%ld\r\n",
                   (unsigned long)now, (unsigned long)valid,
                   (long)(snapshot.temperature_c_x10 / 10),
                   (long)labs(snapshot.temperature_c_x10 % 10),
                   (long)(snapshot.humidity_pct_x10 / 10),
                   (long)labs(snapshot.humidity_pct_x10 % 10),
                   (long)(snapshot.light_lux_x10 / 10),
                   (long)labs(snapshot.light_lux_x10 % 10),
                   (unsigned)snapshot.proximity_counts,
                   (long)(snapshot.acceleration_m_s2[0] * 1000.0f),
                   (long)(snapshot.acceleration_m_s2[1] * 1000.0f),
                   (long)(snapshot.acceleration_m_s2[2] * 1000.0f),
                   (long)(snapshot.angular_velocity_rad_s[0] * 1000.0f),
                   (long)(snapshot.angular_velocity_rad_s[1] * 1000.0f),
                   (long)(snapshot.angular_velocity_rad_s[2] * 1000.0f));
            next_sensor = now + 1000U;
        }
        /* Advisory package-presence context only. The AP3216C's response to the
         * cardboard fixture is weak (captured p90 7-12 counts, max 21), so
         * proximity must not gate the class or the rough alert. These
         * thresholds are calibrated from the 150-window capture. */
        if (snapshot.proximity_valid) {
            if (snapshot.proximity_counts >= PACKAGE_PRESENT_COUNTS) {
                package_present = true;
            } else if (snapshot.proximity_counts <= PACKAGE_ABSENT_COUNTS) {
                package_present = false;
            }
        }
        const char *state_text = ui_state_text();
        const bool state_valid = latest_classification_valid;
        if (strcmp(state_text, last_state_text) != 0) {
            last_state_text = state_text;
            if (!capture_active) {
                printf("ui: state=%s pkg=%u t=%lu\r\n", state_text,
                       package_present ? 1U : 0U, (unsigned long)now);
            }
        }
        board_ui_step(&snapshot, state_text, state_valid, package_present);
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(100));
    }
}

static void InferenceTask(void *argument)
{
    (void)argument;
    TickType_t wake = xTaskGetTickCount();
    size_t index = 0U;
    uint32_t sequence = 0U;
    uint32_t last_timestamp = 0U;
    for (;;) {
        if (capture_active) {
            index = 0U;
            vTaskDelayUntil(&wake, pdMS_TO_TICKS(INFERENCE_PERIOD_MS));
            continue;
        }
        BoardMotionSample sample;
        const bool sample_ok = board_sensors_read_motion(&sample);
        if (sample_ok && sample.valid) {
            uint32_t timestamp = sample.timestamp_ms;
            if (timestamp <= last_timestamp) {
                timestamp = last_timestamp + 1U;
            }
            last_timestamp = timestamp;
            MotionSample *target = &inference_window[index];
            target->timestamp_ms = timestamp;
            target->status = PARCEL_STATUS_OK;
            target->valid = true;
            for (size_t axis = 0U; axis < 3U; ++axis) {
                target->acceleration_m_s2[axis] = sample.acceleration_m_s2[axis];
                target->angular_velocity_rad_s[axis] = sample.angular_velocity_rad_s[axis];
            }
            index++;
        } else {
            index = 0U;
        }

        if (index == INFERENCE_SAMPLES) {
            UiClassification classification = UI_STATE_UNAVAILABLE;
            float features[PARCELSENSE_FEATURE_COUNT] = {0};
            const uint32_t start_cycles = DWT->CYCCNT;
            const ParcelStatus status = parcelsense_infer_window_features(
                inference_window, INFERENCE_SAMPLES, parcelsense_predict_calibrated,
                &classification, features);
            const uint32_t elapsed_cycles = DWT->CYCCNT - start_cycles;
            const uint32_t elapsed_us = elapsed_cycles / (SystemCoreClock / 1000000U);
            g_diagnostics.inference_count++;
            g_diagnostics.inference_last_us = elapsed_us;
            g_diagnostics.inference_total_us += elapsed_us;
            if (elapsed_us > g_diagnostics.inference_max_us) {
                g_diagnostics.inference_max_us = elapsed_us;
            }
            latest_classification = classification;
            latest_classification_valid = status == PARCEL_STATUS_OK;
            if (!capture_active) {
                printf("infer: seq=%lu us=%lu status=%d class=%d std_m=%ld t=%lu last=%lu\r\n",
                       (unsigned long)sequence, (unsigned long)elapsed_us,
                       (int)status, (int)classification,
                       (long)(features[19] * 1000.0f),
                       (unsigned long)xTaskGetTickCount(),
                       (unsigned long)inference_window[INFERENCE_SAMPLES - 1U].timestamp_ms);
            }
            const FoundationResult result = {
                .sequence = sequence++,
                .tick = xTaskGetTickCount(),
                .state = handling_from_ui(classification, latest_classification_valid),
                .classification_valid = latest_classification_valid,
            };
            configASSERT(xQueueOverwrite(feedback_queue, &result) == pdPASS);
            index = 0U;
        }
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(INFERENCE_PERIOD_MS));
    }
}

static void FeedbackTask(void *argument)
{
    (void)argument;
    FoundationResult result;
    for (;;) {
        if (xQueueReceive(feedback_queue, &result, portMAX_DELAY) == pdPASS) {
            g_diagnostics.latest_result = result;
            record_event(LOG_FEEDBACK_RESULT,
                         (uint32_t)result.state |
                         (result.classification_valid ? 0x100U : 0U));
            if (!capture_active) {
                printf("feedback: seq=%lu tick=%lu state=%u valid=%u\r\n",
                       (unsigned long)result.sequence, (unsigned long)result.tick,
                       (unsigned)result.state, result.classification_valid ? 1U : 0U);
            }
            xTaskNotifyGive(diagnostic_task);
        }
    }
}

static ParcelStatus board_probe(void *context, ModuleId id)
{
    (void)context;
    switch (id) {
    case MODULE_ICM20608_IMU:
        return g_board_status.icm20608_ready ? PARCEL_STATUS_OK : PARCEL_STATUS_IO_ERROR;
    case MODULE_AP3216C_LIGHT_PROXIMITY:
        return g_board_status.ap3216c_ready ? PARCEL_STATUS_OK : PARCEL_STATUS_IO_ERROR;
    case MODULE_AHT10_ENVIRONMENT:
        return g_board_status.aht10_ready ? PARCEL_STATUS_OK : PARCEL_STATUS_IO_ERROR;
    case MODULE_DISPLAY:
        return g_board_status.display_ready ? PARCEL_STATUS_OK : PARCEL_STATUS_IO_ERROR;
    case MODULE_INDICATORS:
        return g_board_status.indicators_ready ? PARCEL_STATUS_OK : PARCEL_STATUS_IO_ERROR;
    case MODULE_BUZZER:
        return g_board_status.buzzer_ready ? PARCEL_STATUS_OK : PARCEL_STATUS_IO_ERROR;
    case MODULE_BUTTONS:
        return g_board_status.buttons_ready ? PARCEL_STATUS_OK : PARCEL_STATUS_IO_ERROR;
    case MODULE_STORAGE:
        return (g_service_diagnostics.flash == SERVICE_STATE_READY ||
                g_service_diagnostics.sd == SERVICE_STATE_READY)
            ? PARCEL_STATUS_OK : PARCEL_STATUS_IO_ERROR;
    default:
        return PARCEL_STATUS_UNVERIFIED;
    }
}

static void refresh_presence(void)
{
    if (g_board_status.sensors_initialized) {
        (void)module_diagnostics_set_presence(
            &g_module_diagnostics, MODULE_ICM20608_IMU,
            g_board_status.icm20608_present ? MODULE_PRESENCE_PRESENT
                                            : MODULE_PRESENCE_ABSENT);
        (void)module_diagnostics_set_presence(
            &g_module_diagnostics, MODULE_AP3216C_LIGHT_PROXIMITY,
            g_board_status.ap3216c_present ? MODULE_PRESENCE_PRESENT
                                           : MODULE_PRESENCE_ABSENT);
        (void)module_diagnostics_set_presence(
            &g_module_diagnostics, MODULE_AHT10_ENVIRONMENT,
            g_board_status.aht10_present ? MODULE_PRESENCE_PRESENT
                                         : MODULE_PRESENCE_ABSENT);
    }
    if (g_board_status.ui_initialized) {
        (void)module_diagnostics_set_presence(
            &g_module_diagnostics, MODULE_DISPLAY, MODULE_PRESENCE_PRESENT);
        (void)module_diagnostics_set_presence(
            &g_module_diagnostics, MODULE_INDICATORS, MODULE_PRESENCE_PRESENT);
        (void)module_diagnostics_set_presence(
            &g_module_diagnostics, MODULE_BUZZER, MODULE_PRESENCE_PRESENT);
        (void)module_diagnostics_set_presence(
            &g_module_diagnostics, MODULE_BUTTONS, MODULE_PRESENCE_PRESENT);
    }
    if (g_service_diagnostics.flash == SERVICE_STATE_READY ||
        g_service_diagnostics.sd == SERVICE_STATE_READY) {
        (void)module_diagnostics_set_presence(
            &g_module_diagnostics, MODULE_STORAGE, MODULE_PRESENCE_PRESENT);
    }
}

static void DiagnosticTask(void *argument)
{
    (void)argument;
    uint32_t last_health = 0U;
    for (;;) {
        /* Notifications count completed inference results; timeout allows idle checks. */
        uint32_t completed = ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(1000));
        const uint32_t now = xTaskGetTickCount();
        g_diagnostics.completed_results += completed;
        refresh_presence();
        module_diagnostics_run(&g_module_diagnostics, board_probe, NULL, now);
        g_diagnostics.minimum_free_heap = xPortGetMinimumEverFreeHeapSize();
        g_diagnostics.stack_free_words[0] = uxTaskGetStackHighWaterMark(inference_task);
        g_diagnostics.stack_free_words[1] = uxTaskGetStackHighWaterMark(feedback_task);
        g_diagnostics.stack_free_words[2] = uxTaskGetStackHighWaterMark(board_task);
        g_diagnostics.stack_free_words[3] = uxTaskGetStackHighWaterMark(capture_task);
        g_diagnostics.stack_free_words[4] = uxTaskGetStackHighWaterMark(NULL);
        record_event(LOG_HEAP_MINIMUM, g_diagnostics.minimum_free_heap);
        if (!capture_active && (int32_t)(now - last_health) >= 0) {
            last_health = now + 5000U;
            printf("diag: heap_min=%lu stacks=%lu/%lu/%lu/%lu/%lu results=%lu reads=%lu faults=%lu infer_n=%lu infer_max_us=%lu\r\n",
                   (unsigned long)g_diagnostics.minimum_free_heap,
                   (unsigned long)g_diagnostics.stack_free_words[0],
                   (unsigned long)g_diagnostics.stack_free_words[1],
                   (unsigned long)g_diagnostics.stack_free_words[2],
                   (unsigned long)g_diagnostics.stack_free_words[3],
                   (unsigned long)g_diagnostics.stack_free_words[4],
                   (unsigned long)g_diagnostics.completed_results,
                   (unsigned long)g_board_status.sensor_reads,
                   (unsigned long)g_board_status.sensor_faults,
                   (unsigned long)g_diagnostics.inference_count,
                   (unsigned long)g_diagnostics.inference_max_us);
        }
    }
}

void app_tasks_start(void)
{
    module_diagnostics_init(&g_module_diagnostics);
    /* Single-slot latest-value mailbox: bounded RAM, no stale backlog. */
    feedback_queue = xQueueCreate(1U, sizeof(FoundationResult));
    configASSERT(feedback_queue != NULL);
    vQueueAddToRegistry(feedback_queue, "feedback");
    /* Stack depths are 32-bit words. BoardTask owns the display and context
     * sensors; InferenceTask owns the 50 Hz IMU window. */
    configASSERT(xTaskCreate(InferenceTask, "InferenceTask", 512U, NULL, 2U, &inference_task) == pdPASS);
    configASSERT(xTaskCreate(FeedbackTask, "FeedbackTask", 256U, NULL, 2U, &feedback_task) == pdPASS);
    configASSERT(xTaskCreate(BoardTask, "BoardTask", 768U, NULL, 2U, &board_task) == pdPASS);
    configASSERT(xTaskCreate(CaptureTask, "CaptureTask", 768U, NULL, 4U, &capture_task) == pdPASS);
    configASSERT(xTaskCreate(DiagnosticTask, "DiagnosticTask", 384U, NULL, 1U, &diagnostic_task) == pdPASS);
    vTaskStartScheduler();
    foundation_assert_failed(__FILE__, __LINE__); /* Scheduler allocation failure. */
}
