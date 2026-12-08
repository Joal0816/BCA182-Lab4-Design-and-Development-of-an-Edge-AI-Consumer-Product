#ifndef PARCELSENSE_BOARD_SENSORS_H
#define PARCELSENSE_BOARD_SENSORS_H

#include <stdbool.h>
#include <stdint.h>

/* SI-unit snapshot from the Spark-1 onboard I2C sensors.
 * x10 integer fields are retained for display without float printf. */
typedef struct {
    uint32_t timestamp_ms;
    bool aht10_present;
    bool ap3216c_present;
    bool icm20608_present;
    bool temperature_valid;
    bool humidity_valid;
    bool light_valid;
    bool proximity_valid;
    bool motion_valid;
    int32_t temperature_c_x10;
    int32_t humidity_pct_x10;
    int32_t light_lux_x10;
    uint16_t proximity_counts;
    int16_t accel_raw[3];
    int16_t gyro_raw[3];
    float acceleration_m_s2[3];
    float angular_velocity_rad_s[3];
} BoardSensorSnapshot;

typedef struct {
    uint32_t timestamp_ms;
    bool valid;
    int16_t accel_raw[3];
    int16_t gyro_raw[3];
    float acceleration_m_s2[3];
    float angular_velocity_rad_s[3];
} BoardMotionSample;

void board_sensors_init(void);
void board_sensors_read(BoardSensorSnapshot *snapshot);
bool board_sensors_read_motion(BoardMotionSample *sample);
bool board_sensors_read_light(BoardSensorSnapshot *snapshot);
bool board_sensors_read_context(BoardSensorSnapshot *snapshot);
bool board_sensors_probe_es8388(void);
float board_motion_accel_m_s2(int16_t raw);
float board_motion_gyro_rad_s(int16_t raw);

#endif
