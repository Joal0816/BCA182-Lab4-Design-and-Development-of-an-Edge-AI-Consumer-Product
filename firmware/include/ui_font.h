#ifndef PARCELSENSE_UI_FONT_H
#define PARCELSENSE_UI_FONT_H

#include <stdint.h>

typedef struct {
    uint8_t height;
    const uint8_t *data;
    const uint16_t *offsets;
    const uint8_t *widths;
} UiFont;

extern const UiFont ui_font_title;
extern const UiFont ui_font_state;
extern const UiFont ui_font_body;
extern const UiFont ui_font_small;
extern const UiFont ui_font_tiny;

#endif
