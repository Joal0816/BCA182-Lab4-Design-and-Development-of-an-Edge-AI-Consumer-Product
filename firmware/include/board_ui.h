#ifndef PARCELSENSE_BOARD_UI_H
#define PARCELSENSE_BOARD_UI_H

#include "board_sensors.h"

#include <stdbool.h>
#include <stdint.h>

void board_ui_init(void);
void board_ui_step(const BoardSensorSnapshot *snapshot,
                   const char *state_text, bool state_valid,
                   bool package_present);
void board_ui_capture(const char *label, const char *trial,
                      uint32_t window, uint32_t windows,
                      uint32_t percent, const char *phase);
bool board_ui_muted(void);
uint8_t board_ui_page(void);

#endif
