#include "board_sensors.h"

#include "FreeRTOS.h"
#include "board_status.h"
#include "semphr.h"
#include "soft_i2c.h"
#include "stm32f4xx_hal.h"
#include "task.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

/* Spark-1 soft-I2C buses, verified on the same board by Project 1 and Lab 3:
 *   I2C2: SCL PF1, SDA PF0, AP3216C (0x1E), ICM20608 (0x68)
 *   I2C3: SCL PE0, SDA PE1, AHT10/AHT21 (0x38)
 */
#define AHT10_ADDRESS    0x38U
#define AP3216C_ADDRESS  0x1EU
#define ICM20608_ADDRESS 0x68U

#define AHT10_CMD_NORMAL    0xA8U
#define AHT10_CMD_CALIBRATE 0xE1U
#define AHT10_CMD_MEASURE   0xACU

#define AP3216C_REG_SYSTEM  0x00U
#define AP3216C_REG_ALS_LOW 0x0CU
#define AP3216C_REG_PS_LOW  0x0EU

#define ICM20608_REG_SMPLRT_DIV 0x19U
#define ICM20608_REG_CONFIG     0x1AU
#define ICM20608_REG_GYRO_CFG   0x1BU
#define ICM20608_REG_ACCEL_CFG1 0x1CU
#define ICM20608_REG_ACCEL_CFG2 0x1DU
#define ICM20608_REG_ACCEL      0x3BU
#define ICM20608_REG_PWR1       0x6BU
#define ICM20608_REG_PWR2       0x6CU
#define ICM20608_REG_WHO_AM_I   0x75U

#define ICM20608_WHO_AM_I_DATASHEET 0xAEU
#define ICM20608_WHO_AM_I_SPARK     0xAFU

/* Spark-1 ICM20608 configuration: +/-4 g, +/-1000 dps, 50 Hz ODR. */
#define ICM20608_ACCEL_LSB_PER_G   8192.0f
#define ICM20608_GYRO_LSB_PER_DPS  32.8f
#define ICM20608_DEG_TO_RAD        0.017453292519943295f
#define ICM20608_GRAVITY_M_S2      9.80665f

static SoftI2C s_sensor_bus;
static SoftI2C s_environment_bus;
static SemaphoreHandle_t s_sensor_mutex;
static SemaphoreHandle_t s_environment_mutex;
static volatile bool s_initialized;

static int32_t round_nearest(int32_t numerator, int32_t denominator)
{
    if (numerator >= 0) {
        return (numerator + denominator / 2) / denominator;
    }
    return (numerator - denominator / 2) / denominator;
}

static int16_t read_be16(const uint8_t *data)
{
    return (int16_t)(((uint16_t)data[0] << 8) | data[1]);
}

float board_motion_accel_m_s2(int16_t raw)
{
    return (float)raw / ICM20608_ACCEL_LSB_PER_G * ICM20608_GRAVITY_M_S2;
}

float board_motion_gyro_rad_s(int16_t raw)
{
    return (float)raw / ICM20608_GYRO_LSB_PER_DPS * ICM20608_DEG_TO_RAD;
}

static void scan_bus(const char *name, SoftI2C *bus)
{
    printf("i2c %s found:", name);
    for (uint8_t address = 0x08U; address <= 0x77U; ++address) {
        if (soft_i2c_probe(bus, address)) {
            printf(" 0x%02X", address);
        }
    }
    printf("\r\n");
}

static bool aht10_command(const uint8_t *command, size_t length)
{
    for (uint8_t attempt = 0U; attempt < 3U; ++attempt) {
        if (soft_i2c_write(&s_environment_bus, AHT10_ADDRESS, command, length)) {
            return true;
        }
        vTaskDelay(pdMS_TO_TICKS(50U));
    }
    return false;
}

static bool aht10_read(BoardSensorSnapshot *snapshot)
{
    const uint8_t measure[3] = {AHT10_CMD_MEASURE, 0x33U, 0x00U};
    uint8_t data[6] = {0};

    if (!soft_i2c_write(&s_environment_bus, AHT10_ADDRESS, measure, sizeof(measure))) {
        return false;
    }
    vTaskDelay(pdMS_TO_TICKS(80U));
    if (!soft_i2c_read(&s_environment_bus, AHT10_ADDRESS, data, sizeof(data))) {
        return false;
    }
    if ((data[0] & 0x80U) != 0U || (data[0] & 0x08U) == 0U) {
        return false;
    }

    const uint32_t raw_humidity = ((uint32_t)data[1] << 12) |
                                  ((uint32_t)data[2] << 4) |
                                  ((uint32_t)data[3] >> 4);
    const uint32_t raw_temperature = (((uint32_t)data[3] & 0x0FU) << 16) |
                                     ((uint32_t)data[4] << 8) |
                                     (uint32_t)data[5];
    snapshot->humidity_pct_x10 =
        (int32_t)(((uint64_t)raw_humidity * 1000U) / (1U << 20));
    snapshot->temperature_c_x10 =
        (int32_t)(((uint64_t)raw_temperature * 2000U) / (1U << 20)) - 500;
    snapshot->humidity_valid = true;
    snapshot->temperature_valid = true;
    return true;
}

static bool aht10_init(void)
{
    const uint8_t normal[3] = {AHT10_CMD_NORMAL, 0x00U, 0x00U};
    const uint8_t calibrate[3] = {AHT10_CMD_CALIBRATE, 0x08U, 0x00U};
    bool configured = true;

    vTaskDelay(pdMS_TO_TICKS(100U));
    if (!aht10_command(normal, sizeof(normal))) {
        /* The factory-calibrated AHT21 on this board NACKs the AHT10
         * normal-mode command but still measures correctly. */
        printf("aht10: normal command not acknowledged\r\n");
        configured = false;
    } else {
        vTaskDelay(pdMS_TO_TICKS(500U));
        if (!aht10_command(calibrate, sizeof(calibrate))) {
            printf("aht10: calibration command not acknowledged\r\n");
            configured = false;
        }
        vTaskDelay(pdMS_TO_TICKS(450U));
    }

    BoardSensorSnapshot probe = {0};
    const bool measured = aht10_read(&probe);
    printf("aht10: configured=%u measured=%u\r\n",
           configured ? 1U : 0U, measured ? 1U : 0U);
    return measured;
}

static bool ap3216c_write(uint8_t reg, uint8_t value)
{
    const uint8_t frame[2] = {reg, value};
    return soft_i2c_write(&s_sensor_bus, AP3216C_ADDRESS, frame, sizeof(frame));
}

static bool ap3216c_read_reg(uint8_t reg, uint8_t *value)
{
    const uint8_t reg_value = reg;
    return soft_i2c_write_read(&s_sensor_bus, AP3216C_ADDRESS,
                               &reg_value, 1U, value, 1U);
}

static bool ap3216c_init(void)
{
    if (!ap3216c_write(AP3216C_REG_SYSTEM, 0x04U)) {
        return false;
    }
    vTaskDelay(pdMS_TO_TICKS(100U));
    if (!ap3216c_write(AP3216C_REG_SYSTEM, 0x03U)) {
        return false;
    }
    vTaskDelay(pdMS_TO_TICKS(100U));
    return true;
}

static bool ap3216c_read(BoardSensorSnapshot *snapshot)
{
    uint8_t als_low = 0U;
    uint8_t als_high = 0U;
    uint8_t ps_low = 0U;
    uint8_t ps_high = 0U;

    if (!ap3216c_read_reg(AP3216C_REG_ALS_LOW, &als_low) ||
        !ap3216c_read_reg((uint8_t)(AP3216C_REG_ALS_LOW + 1U), &als_high) ||
        !ap3216c_read_reg(AP3216C_REG_PS_LOW, &ps_low) ||
        !ap3216c_read_reg((uint8_t)(AP3216C_REG_PS_LOW + 1U), &ps_high)) {
        return false;
    }

    const uint16_t raw_light = (uint16_t)als_low | ((uint16_t)als_high << 8);
    const uint16_t raw_ps = (uint16_t)ps_low | ((uint16_t)ps_high << 8);

    /* Default ALS range is 0.35 lux/count. Proximity uses the low 4 bits
     * of the first byte and the low 6 bits of the second byte. */
    snapshot->light_lux_x10 = round_nearest((int32_t)raw_light * 35, 10);
    snapshot->proximity_counts = (uint16_t)((raw_ps & 0x000FU) |
                                            (((raw_ps >> 8) & 0x003FU) << 4));
    snapshot->light_valid = true;
    snapshot->proximity_valid = true;
    return true;
}

static bool icm20608_write(uint8_t reg, uint8_t value)
{
    const uint8_t frame[2] = {reg, value};
    return soft_i2c_write(&s_sensor_bus, ICM20608_ADDRESS, frame, sizeof(frame));
}

static bool icm20608_read(uint8_t reg, uint8_t *data, size_t length)
{
    const uint8_t reg_value = reg;
    return soft_i2c_write_read(&s_sensor_bus, ICM20608_ADDRESS,
                               &reg_value, 1U, data, length);
}

static bool icm20608_init(void)
{
    uint8_t identity = 0U;

    if (!icm20608_read(ICM20608_REG_WHO_AM_I, &identity, 1U)) {
        return false;
    }
    if (identity != ICM20608_WHO_AM_I_DATASHEET &&
        identity != ICM20608_WHO_AM_I_SPARK) {
        printf("icm20608: unexpected WHO_AM_I=0x%02X\r\n", identity);
        return false;
    }

    /* Reset, then wake with the gyro PLL as the clock source. */
    if (!icm20608_write(ICM20608_REG_PWR1, 0x80U)) {
        return false;
    }
    vTaskDelay(pdMS_TO_TICKS(100U));
    if (!icm20608_write(ICM20608_REG_PWR1, 0x01U)) {
        return false;
    }
    vTaskDelay(pdMS_TO_TICKS(10U));

    if (!icm20608_write(ICM20608_REG_PWR2, 0x00U) ||
        !icm20608_write(ICM20608_REG_CONFIG, 0x03U) ||
        !icm20608_write(ICM20608_REG_SMPLRT_DIV, 19U) ||
        !icm20608_write(ICM20608_REG_GYRO_CFG, 0x10U) ||
        !icm20608_write(ICM20608_REG_ACCEL_CFG1, 0x08U) ||
        !icm20608_write(ICM20608_REG_ACCEL_CFG2, 0x03U)) {
        return false;
    }
    vTaskDelay(pdMS_TO_TICKS(50U));

    uint8_t pwr1 = 0U;
    uint8_t accel_config = 0U;
    uint8_t gyro_config = 0U;
    (void)icm20608_read(ICM20608_REG_PWR1, &pwr1, 1U);
    (void)icm20608_read(ICM20608_REG_ACCEL_CFG1, &accel_config, 1U);
    (void)icm20608_read(ICM20608_REG_GYRO_CFG, &gyro_config, 1U);
    printf("icm20608: ready WHO_AM_I=0x%02X PWR1=0x%02X ACCEL=0x%02X GYRO=0x%02X\r\n",
           identity, pwr1, accel_config, gyro_config);
    return true;
}

static bool icm20608_read_motion(BoardSensorSnapshot *snapshot)
{
    uint8_t raw[14] = {0};

    /* 0x3B..0x48: accel (6), temperature (2), gyro (6), big-endian. */
    if (!icm20608_read(ICM20608_REG_ACCEL, raw, sizeof(raw))) {
        return false;
    }

    for (size_t axis = 0U; axis < 3U; ++axis) {
        snapshot->accel_raw[axis] = read_be16(&raw[axis * 2U]);
        snapshot->gyro_raw[axis] = read_be16(&raw[8U + axis * 2U]);
        snapshot->acceleration_m_s2[axis] =
            board_motion_accel_m_s2(snapshot->accel_raw[axis]);
        snapshot->angular_velocity_rad_s[axis] =
            board_motion_gyro_rad_s(snapshot->gyro_raw[axis]);
    }
    snapshot->motion_valid = true;
    return true;
}

void board_sensors_init(void)
{
    if (s_initialized) return;

    s_sensor_mutex = xSemaphoreCreateMutex();
    s_environment_mutex = xSemaphoreCreateMutex();
    configASSERT(s_sensor_mutex != NULL && s_environment_mutex != NULL);

    soft_i2c_init(&s_sensor_bus, GPIOF, GPIO_PIN_1, GPIO_PIN_0);
    soft_i2c_init(&s_environment_bus, GPIOE, GPIO_PIN_0, GPIO_PIN_1);

    scan_bus("PF1/PF0", &s_sensor_bus);
    scan_bus("PE0/PE1", &s_environment_bus);

    g_board_status.aht10_present =
        soft_i2c_probe(&s_environment_bus, AHT10_ADDRESS);
    g_board_status.ap3216c_present =
        soft_i2c_probe(&s_sensor_bus, AP3216C_ADDRESS);
    g_board_status.icm20608_present =
        soft_i2c_probe(&s_sensor_bus, ICM20608_ADDRESS);

    g_board_status.aht10_ready =
        g_board_status.aht10_present && aht10_init();
    g_board_status.ap3216c_ready =
        g_board_status.ap3216c_present && ap3216c_init();
    g_board_status.icm20608_ready =
        g_board_status.icm20608_present && icm20608_init();

    s_initialized = true;
    g_board_status.sensors_initialized = true;
    printf("sensors: aht10=%u/%u ap3216c=%u/%u icm20608=%u/%u (found/ready)\r\n",
           g_board_status.aht10_present ? 1U : 0U,
           g_board_status.aht10_ready ? 1U : 0U,
           g_board_status.ap3216c_present ? 1U : 0U,
           g_board_status.ap3216c_ready ? 1U : 0U,
           g_board_status.icm20608_present ? 1U : 0U,
           g_board_status.icm20608_ready ? 1U : 0U);
}

void board_sensors_read(BoardSensorSnapshot *snapshot)
{
    if (snapshot == NULL) return;
    memset(snapshot, 0, sizeof(*snapshot));
    snapshot->timestamp_ms = xTaskGetTickCount();
    snapshot->aht10_present = g_board_status.aht10_present;
    snapshot->ap3216c_present = g_board_status.ap3216c_present;
    snapshot->icm20608_present = g_board_status.icm20608_present;

    if (!s_initialized) return;
    if (xSemaphoreTake(s_sensor_mutex, pdMS_TO_TICKS(200U)) == pdTRUE) {
        if (snapshot->ap3216c_present) {
            (void)ap3216c_read(snapshot);
        }
        if (snapshot->icm20608_present) {
            (void)icm20608_read_motion(snapshot);
        }
        (void)xSemaphoreGive(s_sensor_mutex);
    }
    if (xSemaphoreTake(s_environment_mutex, pdMS_TO_TICKS(200U)) == pdTRUE) {
        if (snapshot->aht10_present) {
            (void)aht10_read(snapshot);
        }
        (void)xSemaphoreGive(s_environment_mutex);
    }
}

bool board_sensors_read_motion(BoardMotionSample *sample)
{
    if (sample == NULL) return false;
    memset(sample, 0, sizeof(*sample));
    sample->timestamp_ms = xTaskGetTickCount();

    if (!s_initialized || !g_board_status.icm20608_present) {
        return false;
    }
    if (xSemaphoreTake(s_sensor_mutex, pdMS_TO_TICKS(200U)) != pdTRUE) {
        return false;
    }
    BoardSensorSnapshot scratch = {0};
    const bool ok = icm20608_read_motion(&scratch);
    (void)xSemaphoreGive(s_sensor_mutex);

    if (!ok) return false;
    sample->valid = true;
    for (size_t axis = 0U; axis < 3U; ++axis) {
        sample->accel_raw[axis] = scratch.accel_raw[axis];
        sample->gyro_raw[axis] = scratch.gyro_raw[axis];
        sample->acceleration_m_s2[axis] = scratch.acceleration_m_s2[axis];
        sample->angular_velocity_rad_s[axis] = scratch.angular_velocity_rad_s[axis];
    }
    return true;
}

bool board_sensors_read_light(BoardSensorSnapshot *snapshot)
{
    if (snapshot == NULL) return false;
    snapshot->timestamp_ms = xTaskGetTickCount();
    if (!s_initialized || !g_board_status.ap3216c_present) {
        return false;
    }
    if (xSemaphoreTake(s_sensor_mutex, pdMS_TO_TICKS(200U)) != pdTRUE) {
        return false;
    }
    const bool ok = ap3216c_read(snapshot);
    (void)xSemaphoreGive(s_sensor_mutex);
    return ok;
}

bool board_sensors_read_context(BoardSensorSnapshot *snapshot)
{
    if (snapshot == NULL) return false;
    snapshot->timestamp_ms = xTaskGetTickCount();
    if (!s_initialized) return false;
    if (xSemaphoreTake(s_sensor_mutex, pdMS_TO_TICKS(200U)) == pdTRUE) {
        if (g_board_status.ap3216c_present) {
            (void)ap3216c_read(snapshot);
        }
        (void)xSemaphoreGive(s_sensor_mutex);
    }
    if (xSemaphoreTake(s_environment_mutex, pdMS_TO_TICKS(200U)) == pdTRUE) {
        if (g_board_status.aht10_present) {
            (void)aht10_read(snapshot);
        }
        (void)xSemaphoreGive(s_environment_mutex);
    }
    return snapshot->temperature_valid && snapshot->humidity_valid &&
           snapshot->light_valid && snapshot->proximity_valid;
}

bool board_sensors_probe_es8388(void)
{
    if (!s_initialized || s_sensor_mutex == NULL) return false;
    if (xSemaphoreTake(s_sensor_mutex, pdMS_TO_TICKS(200U)) != pdTRUE) {
        return false;
    }
    const bool present = soft_i2c_probe(&s_sensor_bus, 0x10U);
    (void)xSemaphoreGive(s_sensor_mutex);
    return present;
}
