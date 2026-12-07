#ifndef PARCELSENSE_PARCEL_DISPLAY_H
#define PARCELSENSE_PARCEL_DISPLAY_H

#include "board_sensors.h"

#include <stdbool.h>
#include <stdint.h>

#define PARCEL_DISPLAY_WIDTH 240U
#define PARCEL_DISPLAY_HEIGHT 240U

bool parcel_display_init(void);
bool parcel_display_is_ready(void);

/* page: 0 = sensor/status, 1 = module diagnostics, 2 = controls. */
void parcel_display_render(const BoardSensorSnapshot *snapshot,
                           const char *state_text, bool state_valid,
                           bool muted, bool package_present, uint8_t page);
void parcel_display_capture(const char *label, const char *trial,
                            uint32_t window, uint32_t windows,
                            uint32_t percent, const char *phase);

#endif
