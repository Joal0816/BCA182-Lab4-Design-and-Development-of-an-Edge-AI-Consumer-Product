#ifndef PARCELSENSE_BOARD_STATUS_H
#define PARCELSENSE_BOARD_STATUS_H

#include <stdbool.h>
#include <stdint.h>

/* Shared bring-up state. Written by BoardTask/board init, read by DiagnosticTask.
 * Simple aligned fields; no multi-field atomicity is required for diagnostics. */
typedef struct {
    bool sensors_initialized;
    bool ui_initialized;
    bool aht10_present;
    bool ap3216c_present;
    bool icm20608_present;
    bool aht10_ready;
    bool ap3216c_ready;
    bool icm20608_ready;
    bool display_ready;
    bool indicators_ready;
    bool buzzer_ready;
    bool buttons_ready;
    uint32_t sensor_reads;
    uint32_t sensor_faults;
} BoardStatus;

extern volatile BoardStatus g_board_status;

#endif
