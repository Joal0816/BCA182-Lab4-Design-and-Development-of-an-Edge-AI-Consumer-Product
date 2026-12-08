#include "parcel_display.h"

#include "board_status.h"
#include "service_diagnostics.h"
#include "stm32f4xx_hal.h"
#include "ui_font.h"
#include "ui_theme.h"

#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Spark-1 LCD: ST7789V3, 240x240, 8080 parallel through FSMC bank 3.
 * Schematic: D0..D7 = PD14, PD15, PD0, PD1, PE7..PE10;
 * NOE=PD4, NWE=PD5, NE3=PG10, A18=PD13, RST=PD3, BL=PF9. */
#define LCD_BASE 0x6803FFFEU
#define LCD_RST_PORT GPIOD
#define LCD_RST_PIN GPIO_PIN_3
#define LCD_BL_PORT GPIOF
#define LCD_BL_PIN GPIO_PIN_9

typedef struct {
    volatile uint8_t reg;
    uint8_t reserved;
    volatile uint8_t data8;
} LcdPort;

#define LCD ((LcdPort *)LCD_BASE)

static SRAM_HandleTypeDef lcd_sram;
static bool display_ready;

typedef struct {
    int8_t page;
    char state[24];
    bool valid;
    bool muted;
    bool package;
    int32_t temperature;
    int32_t humidity;
    int32_t light;
    uint16_t proximity;
} DisplayCache;

static DisplayCache cache = {.page = -1};


typedef enum {
    STATE_ICON_WARNING = 0,
    STATE_ICON_CHECK,
    STATE_ICON_WAVE
} StateIcon;

typedef void (*SmallIconFn)(uint16_t x, uint16_t y, uint16_t color);

static void lcd_command(uint8_t command)
{
    LCD->reg = command;
}

static void lcd_data8(uint8_t value)
{
    LCD->data8 = value;
}

static void lcd_data16(uint16_t value)
{
    lcd_data8((uint8_t)(value >> 8));
    lcd_data8((uint8_t)value);
}

static void lcd_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
    lcd_command(0x2A);
    lcd_data16(x0);
    lcd_data16(x1);
    lcd_command(0x2B);
    lcd_data16(y0);
    lcd_data16(y1);
    lcd_command(0x2C);
}

static void lcd_pixel(uint16_t x, uint16_t y, uint16_t color)
{
    if (x >= PARCEL_DISPLAY_WIDTH || y >= PARCEL_DISPLAY_HEIGHT) return;
    lcd_window(x, y, x, y);
    lcd_data16(color);
}

static void lcd_fill_rect(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1,
                          uint16_t color)
{
    if (x0 >= PARCEL_DISPLAY_WIDTH || y0 >= PARCEL_DISPLAY_HEIGHT) return;
    if (x1 >= PARCEL_DISPLAY_WIDTH) x1 = PARCEL_DISPLAY_WIDTH - 1U;
    if (y1 >= PARCEL_DISPLAY_HEIGHT) y1 = PARCEL_DISPLAY_HEIGHT - 1U;
    lcd_window(x0, y0, x1, y1);
    const uint32_t count = (uint32_t)(x1 - x0 + 1U) * (uint32_t)(y1 - y0 + 1U);
    for (uint32_t i = 0; i < count; ++i) {
        lcd_data16(color);
    }
}

static void lcd_hline(uint16_t x0, uint16_t x1, uint16_t y, uint16_t color)
{
    if (x0 > x1) {
        const uint16_t temp = x0;
        x0 = x1;
        x1 = temp;
    }
    lcd_fill_rect(x0, y, x1, y, color);
}

static void lcd_vline(uint16_t x, uint16_t y0, uint16_t y1, uint16_t color)
{
    if (y0 > y1) {
        const uint16_t temp = y0;
        y0 = y1;
        y1 = temp;
    }
    lcd_fill_rect(x, y0, x, y1, color);
}

static void lcd_rect(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1,
                     uint16_t color)
{
    lcd_hline(x0, x1, y0, color);
    lcd_hline(x0, x1, y1, color);
    lcd_vline(x0, y0, y1, color);
    lcd_vline(x1, y0, y1, color);
}

static void lcd_line(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1,
                     uint16_t color)
{
    int x = (int)x0;
    int y = (int)y0;
    const int dx = abs((int)x1 - x);
    const int sx = x < (int)x1 ? 1 : -1;
    const int dy = -abs((int)y1 - y);
    const int sy = y < (int)y1 ? 1 : -1;
    int error = dx + dy;
    for (;;) {
        lcd_pixel((uint16_t)x, (uint16_t)y, color);
        if (x == (int)x1 && y == (int)y1) break;
        const int twice = error * 2;
        if (twice >= dy) {
            error += dy;
            x += sx;
        }
        if (twice <= dx) {
            error += dx;
            y += sy;
        }
    }
}

static void lcd_fill_circle(uint16_t cx, uint16_t cy, uint16_t radius,
                            uint16_t color)
{
    const int r = (int)radius;
    const int r2 = r * r;
    for (int dy = -r; dy <= r; ++dy) {
        const int dx = (int)sqrtf((float)(r2 - dy * dy));
        lcd_hline((uint16_t)((int)cx - dx), (uint16_t)((int)cx + dx),
                  (uint16_t)((int)cy + dy), color);
    }
}

static uint16_t font_text_width(const UiFont *font, const char *text)
{
    uint16_t width = 0U;
    while (*text != '\0') {
        uint8_t ch = (uint8_t)*text++;
        if (ch < ' ' || ch > '}') ch = '?';
        width = (uint16_t)(width + font->widths[ch - ' '] + 1U);
    }
    return width > 0U ? (uint16_t)(width - 1U) : 0U;
}

static void font_text(uint16_t x, uint16_t y, uint16_t foreground,
                      uint16_t background, const char *text,
                      const UiFont *font)
{
    while (*text != '\0') {
        uint8_t ch = (uint8_t)*text++;
        if (ch < ' ' || ch > '}') ch = '?';
        const uint8_t width = font->widths[ch - ' '];
        if (width == 0U || x >= PARCEL_DISPLAY_WIDTH) {
            x = (uint16_t)(x + width + 1U);
            continue;
        }
        if (x + width > PARCEL_DISPLAY_WIDTH) break;

        const uint8_t bytes_per_row = (uint8_t)((width + 7U) / 8U);
        const uint16_t offset = font->offsets[ch - ' '];
        lcd_window(x, y, (uint16_t)(x + width - 1U),
                   (uint16_t)(y + font->height - 1U));
        for (uint8_t row = 0U; row < font->height; ++row) {
            for (uint8_t column = 0U; column < width; ++column) {
                const uint8_t value =
                    font->data[offset + (uint16_t)row * bytes_per_row +
                               (uint8_t)(column / 8U)];
                const bool on = (value & (0x80U >> (column % 8U))) != 0U;
                lcd_data16(on ? foreground : background);
            }
        }
        x = (uint16_t)(x + width + 1U);
    }
}

static void font_text_centered(uint16_t y, uint16_t foreground,
                               uint16_t background, const char *text,
                               const UiFont *font)
{
    const uint16_t width = font_text_width(font, text);
    const uint16_t x = width < PARCEL_DISPLAY_WIDTH
        ? (uint16_t)((PARCEL_DISPLAY_WIDTH - width) / 2U) : 0U;
    font_text(x, y, foreground, background, text, font);
}

static void font_text_right(uint16_t right, uint16_t y, uint16_t foreground,
                            uint16_t background, const char *text,
                            const UiFont *font)
{
    const uint16_t width = font_text_width(font, text);
    const uint16_t x = width < right ? (uint16_t)(right - width) : 0U;
    font_text(x, y, foreground, background, text, font);
}

/* ---- icons ------------------------------------------------------------ */

static void icon_warning_large(uint16_t x, uint16_t y, uint16_t color)
{
    lcd_line((uint16_t)(x + 12U), (uint16_t)(y + 2U),
             (uint16_t)(x + 23U), (uint16_t)(y + 22U), color);
    lcd_line((uint16_t)(x + 23U), (uint16_t)(y + 22U),
             (uint16_t)(x + 1U), (uint16_t)(y + 22U), color);
    lcd_line((uint16_t)(x + 1U), (uint16_t)(y + 22U),
             (uint16_t)(x + 12U), (uint16_t)(y + 2U), color);
    lcd_vline((uint16_t)(x + 12U), (uint16_t)(y + 9U),
              (uint16_t)(y + 15U), color);
    lcd_fill_rect((uint16_t)(x + 11U), (uint16_t)(y + 18U),
                  (uint16_t)(x + 13U), (uint16_t)(y + 20U), color);
}

static void icon_check_large(uint16_t x, uint16_t y, uint16_t color)
{
    lcd_fill_circle((uint16_t)(x + 12U), (uint16_t)(y + 12U), 10U, color);
    lcd_fill_circle((uint16_t)(x + 12U), (uint16_t)(y + 12U), 8U, UI_PANEL);
    lcd_line((uint16_t)(x + 7U), (uint16_t)(y + 12U),
             (uint16_t)(x + 11U), (uint16_t)(y + 16U), color);
    lcd_line((uint16_t)(x + 11U), (uint16_t)(y + 16U),
             (uint16_t)(x + 18U), (uint16_t)(y + 8U), color);
}

static void icon_wave_large(uint16_t x, uint16_t y, uint16_t color)
{
    for (uint8_t index = 0U; index < 3U; ++index) {
        const uint16_t base = (uint16_t)(y + 6U + index * 6U);
        lcd_line((uint16_t)(x + 2U), base, (uint16_t)(x + 7U),
                 (uint16_t)(base - 3U), color);
        lcd_line((uint16_t)(x + 7U), (uint16_t)(base - 3U),
                 (uint16_t)(x + 12U), base, color);
        lcd_line((uint16_t)(x + 12U), base, (uint16_t)(x + 17U),
                 (uint16_t)(base - 3U), color);
        lcd_line((uint16_t)(x + 17U), (uint16_t)(base - 3U),
                 (uint16_t)(x + 22U), base, color);
    }
}

static void draw_state_icon(StateIcon icon, uint16_t x, uint16_t y,
                            uint16_t color)
{
    switch (icon) {
    case STATE_ICON_CHECK:
        icon_check_large(x, y, color);
        break;
    case STATE_ICON_WAVE:
        icon_wave_large(x, y, color);
        break;
    default:
        icon_warning_large(x, y, color);
        break;
    }
}

static void icon_thermo_small(uint16_t x, uint16_t y, uint16_t color)
{
    lcd_rect((uint16_t)(x + 5U), (uint16_t)(y + 1U),
             (uint16_t)(x + 8U), (uint16_t)(y + 9U), color);
    lcd_fill_circle((uint16_t)(x + 6U), (uint16_t)(y + 11U), 3U, color);
    lcd_vline((uint16_t)(x + 6U), (uint16_t)(y + 4U),
              (uint16_t)(y + 9U), color);
}

static void icon_drop_small(uint16_t x, uint16_t y, uint16_t color)
{
    lcd_fill_circle((uint16_t)(x + 7U), (uint16_t)(y + 9U), 4U, color);
    lcd_line((uint16_t)(x + 3U), (uint16_t)(y + 7U),
             (uint16_t)(x + 7U), (uint16_t)(y + 2U), color);
    lcd_line((uint16_t)(x + 7U), (uint16_t)(y + 2U),
             (uint16_t)(x + 11U), (uint16_t)(y + 7U), color);
}

static void icon_sun_small(uint16_t x, uint16_t y, uint16_t color)
{
    lcd_rect((uint16_t)(x + 4U), (uint16_t)(y + 4U),
             (uint16_t)(x + 10U), (uint16_t)(y + 10U), color);
    lcd_vline((uint16_t)(x + 7U), (uint16_t)(y + 1U),
              (uint16_t)(y + 3U), color);
    lcd_vline((uint16_t)(x + 7U), (uint16_t)(y + 11U),
              (uint16_t)(y + 13U), color);
    lcd_hline((uint16_t)(x + 1U), (uint16_t)(x + 3U),
              (uint16_t)(y + 7U), color);
    lcd_hline((uint16_t)(x + 11U), (uint16_t)(x + 13U),
              (uint16_t)(y + 7U), color);
}

static void icon_package_small(uint16_t x, uint16_t y, uint16_t color)
{
    lcd_rect((uint16_t)(x + 2U), (uint16_t)(y + 4U),
             (uint16_t)(x + 11U), (uint16_t)(y + 12U), color);
    lcd_line((uint16_t)(x + 2U), (uint16_t)(y + 4U),
             (uint16_t)(x + 7U), (uint16_t)(y + 1U), color);
    lcd_line((uint16_t)(x + 7U), (uint16_t)(y + 1U),
             (uint16_t)(x + 11U), (uint16_t)(y + 4U), color);
    lcd_vline((uint16_t)(x + 7U), (uint16_t)(y + 1U),
              (uint16_t)(y + 12U), color);
}

/* ---- page primitives -------------------------------------------------- */

static void draw_header(const char *title)
{
    lcd_fill_rect(0, 0, PARCEL_DISPLAY_WIDTH - 1U, 43, UI_HEADER);
    font_text(12, 10, UI_TEXT, UI_HEADER, title, &ui_font_title);
    lcd_fill_rect(202, 11, 232, 33, UI_ACCENT);
    const uint16_t width = font_text_width(&ui_font_state, "AI");
    font_text((uint16_t)(202 + (31U - width) / 2U), 11, UI_BG, UI_ACCENT,
              "AI", &ui_font_state);
    lcd_fill_rect(0, 44, PARCEL_DISPLAY_WIDTH - 1U, 45, UI_ACCENT);
}

static void draw_footer(const char *hints, uint8_t page)
{
    lcd_fill_rect(0, 217, PARCEL_DISPLAY_WIDTH - 1U,
                  PARCEL_DISPLAY_HEIGHT - 1U, UI_HEADER);
    lcd_fill_rect(0, 217, PARCEL_DISPLAY_WIDTH - 1U, 218, UI_SLATE);
    font_text(12, 222, UI_MUTED, UI_HEADER, hints, &ui_font_tiny);
    for (uint8_t index = 0U; index < 4U; ++index) {
        lcd_fill_circle((uint16_t)(208U + index * 7U), 226, 2U,
                        index == page ? UI_ACCENT : UI_SLATE);
    }
}

static void clear_content(void)
{
    lcd_fill_rect(0, 46, PARCEL_DISPLAY_WIDTH - 1U, 216, UI_BG);
}

static void draw_row(uint16_t y, const char *label, const char *value,
                     uint16_t value_color, SmallIconFn icon,
                     uint16_t icon_color)
{
    lcd_fill_rect(8, y, PARCEL_DISPLAY_WIDTH - 8U, (uint16_t)(y + 18U),
                  UI_PANEL);
    lcd_rect(8, y, PARCEL_DISPLAY_WIDTH - 8U, (uint16_t)(y + 18U), UI_SLATE);
    icon(12, (uint16_t)(y + 2U), icon_color);
    font_text(32, (uint16_t)(y + 1U), UI_MUTED, UI_PANEL, label, &ui_font_body);
    font_text_right(226, (uint16_t)(y + 1U), value_color, UI_PANEL, value,
                    &ui_font_body);
}

static void format_tenths(char *buffer, size_t size, int32_t value,
                          bool valid, const char *unit)
{
    if (!valid) {
        snprintf(buffer, size, "-- %s", unit);
        return;
    }
    const int32_t magnitude = value < 0 ? -value : value;
    snprintf(buffer, size, "%s%ld.%ld %s", value < 0 ? "-" : "",
             (long)(magnitude / 10), (long)(magnitude % 10), unit);
}

static void state_style(const char *state_text, bool state_valid,
                        uint16_t *color, const char **subtext, StateIcon *icon)
{
    if (!state_valid || state_text == NULL) {
        *color = UI_ACCENT;
        *subtext = "Waiting for model";
        *icon = STATE_ICON_WARNING;
        return;
    }
    if (strcmp(state_text, "STABLE") == 0) {
        *color = UI_GREEN;
        *subtext = "Package steady";
        *icon = STATE_ICON_CHECK;
    } else if (strcmp(state_text, "NORMAL") == 0 ||
               strcmp(state_text, "NORMAL HANDLING") == 0) {
        *color = UI_AMBER;
        *subtext = "Normal handling";
        *icon = STATE_ICON_WAVE;
    } else if (strcmp(state_text, "ROUGH") == 0 ||
               strcmp(state_text, "ROUGH HANDLING") == 0) {
        *color = UI_RED;
        *subtext = "Rough handling";
        *icon = STATE_ICON_WARNING;
    } else {
        *color = UI_ACCENT;
        *subtext = "Waiting for model";
        *icon = STATE_ICON_WARNING;
    }
}

static void render_status(const BoardSensorSnapshot *snapshot,
                          const char *state_text, bool state_valid, bool muted,
                          bool package_present)
{
    char value[20];
    const char *state = (state_text != NULL && state_text[0] != '\0')
        ? state_text : "UNAVAILABLE";
    uint16_t state_color = UI_ACCENT;
    const char *subtext = "Waiting for model";
    StateIcon state_icon = STATE_ICON_WARNING;
    state_style(state, state_valid, &state_color, &subtext, &state_icon);

    draw_header("PARCELSENSE");

    lcd_fill_rect(8, 52, PARCEL_DISPLAY_WIDTH - 8U, 120, UI_PANEL);
    lcd_rect(8, 52, PARCEL_DISPLAY_WIDTH - 8U, 120, UI_SLATE);
    lcd_fill_rect(8, 52, 12, 120, state_color);
    draw_state_icon(state_icon, 22, 72, state_color);
    font_text(56, 60, state_color, UI_PANEL, state, &ui_font_state);
    font_text(56, 92, UI_MUTED, UI_PANEL, subtext, &ui_font_small);

    format_tenths(value, sizeof(value), snapshot->temperature_c_x10,
                  snapshot->temperature_valid, "C");
    draw_row(128, "TEMP", value, UI_TEXT, icon_thermo_small, UI_RED);
    format_tenths(value, sizeof(value), snapshot->humidity_pct_x10,
                  snapshot->humidity_valid, "%");
    draw_row(148, "HUM", value, UI_TEXT, icon_drop_small, UI_ACCENT);
    format_tenths(value, sizeof(value), snapshot->light_lux_x10,
                  snapshot->light_valid, "LUX");
    draw_row(168, "LIGHT", value, UI_TEXT, icon_sun_small, UI_AMBER);
    if (snapshot->proximity_valid) {
        snprintf(value, sizeof(value), "%s (%u)",
                 package_present ? "NEAR" : "NONE",
                 (unsigned)snapshot->proximity_counts);
        draw_row(188, "PKG", value, package_present ? UI_GREEN : UI_AMBER,
                 icon_package_small, package_present ? UI_GREEN : UI_AMBER);
    } else {
        draw_row(188, "PKG", "--", UI_MUTED,
                 icon_package_small, UI_MUTED);
    }

    draw_footer(muted ? "K2 PAGE   K1 UNMUTE   WKUP BEEP"
                      : "K2 PAGE   K1 MUTE   WKUP BEEP", 0);
}

static const char *module_word(bool present, bool ready)
{
    if (!present) return "ABSENT";
    return ready ? "READY" : "FAULT";
}

static uint16_t module_color(bool present, bool ready)
{
    if (!present) return UI_MUTED;
    return ready ? UI_GREEN : UI_RED;
}

static void draw_module_row(uint16_t y, const char *name,
                            const char *status, uint16_t color)
{
    lcd_fill_rect(8, y, PARCEL_DISPLAY_WIDTH - 8U, (uint16_t)(y + 18U),
                  UI_PANEL);
    lcd_rect(8, y, PARCEL_DISPLAY_WIDTH - 8U, (uint16_t)(y + 18U), UI_SLATE);
    lcd_fill_circle(17, (uint16_t)(y + 8U), 3U, color);
    font_text(28, (uint16_t)(y + 1U), UI_TEXT, UI_PANEL, name, &ui_font_body);
    font_text_right(226, (uint16_t)(y + 1U), color, UI_PANEL, status,
                    &ui_font_body);
}

static void render_diagnostics(void)
{
    draw_header("DIAGNOSTICS");
    draw_module_row(56, "ICM20608",
                    module_word(g_board_status.icm20608_present,
                                g_board_status.icm20608_ready),
                    module_color(g_board_status.icm20608_present,
                                 g_board_status.icm20608_ready));
    draw_module_row(76, "AP3216C",
                    module_word(g_board_status.ap3216c_present,
                                g_board_status.ap3216c_ready),
                    module_color(g_board_status.ap3216c_present,
                                 g_board_status.ap3216c_ready));
    draw_module_row(96, "AHT21",
                    module_word(g_board_status.aht10_present,
                                g_board_status.aht10_ready),
                    module_color(g_board_status.aht10_present,
                                 g_board_status.aht10_ready));
    draw_module_row(116, "DISPLAY",
                    module_word(g_board_status.ui_initialized,
                                g_board_status.display_ready),
                    module_color(g_board_status.ui_initialized,
                                 g_board_status.display_ready));
    draw_module_row(136, "LEDS",
                    module_word(g_board_status.ui_initialized,
                                g_board_status.indicators_ready),
                    module_color(g_board_status.ui_initialized,
                                 g_board_status.indicators_ready));
    draw_module_row(156, "BUZZER",
                    module_word(g_board_status.ui_initialized,
                                g_board_status.buzzer_ready),
                    module_color(g_board_status.ui_initialized,
                                 g_board_status.buzzer_ready));
    draw_module_row(176, "BUTTONS",
                    module_word(g_board_status.ui_initialized,
                                g_board_status.buttons_ready),
                    module_color(g_board_status.ui_initialized,
                                 g_board_status.buttons_ready));
    draw_footer("K2 NEXT   WKUP BEEP", 1);
}

static void draw_control_row(uint16_t y, const char *key, const char *action)
{
    lcd_fill_rect(8, y, PARCEL_DISPLAY_WIDTH - 8U, (uint16_t)(y + 19U),
                  UI_PANEL);
    lcd_rect(8, y, PARCEL_DISPLAY_WIDTH - 8U, (uint16_t)(y + 19U), UI_SLATE);
    lcd_fill_rect(12, (uint16_t)(y + 1U), 56, (uint16_t)(y + 17U), UI_SLATE);
    const uint16_t width = font_text_width(&ui_font_body, key);
    font_text((uint16_t)(12U + (44U - width) / 2U), (uint16_t)(y + 1U),
              UI_ACCENT, UI_SLATE, key, &ui_font_body);
    font_text(64, (uint16_t)(y + 1U), UI_TEXT, UI_PANEL, action, &ui_font_body);
}

static void render_controls(void)
{
    draw_header("CONTROLS");
    draw_control_row(56, "KEY0", "ACKNOWLEDGE");
    draw_control_row(84, "KEY1", "MUTE / UNMUTE");
    draw_control_row(112, "KEY2", "NEXT PAGE");
    draw_control_row(140, "WKUP", "TEST BEEP");
    font_text_centered(184, UI_MUTED, UI_BG,
                       "LOCAL INFERENCE - NO NETWORK", &ui_font_small);
    draw_footer("K2 NEXT   WKUP BEEP", 2);
}

static uint16_t service_color(ServiceState state)
{
    switch (state) {
    case SERVICE_STATE_READY: return UI_GREEN;
    case SERVICE_STATE_FAULT: return UI_RED;
    case SERVICE_STATE_ABSENT:
    case SERVICE_STATE_UNSET:
    case SERVICE_STATE_NO_CARD: return UI_AMBER;
    default: return UI_MUTED;
    }
}

static void render_service(void)
{
    draw_header("SERVICE");
    draw_module_row(56, "RW007", service_state_text(g_service_diagnostics.rw007),
                    service_color(g_service_diagnostics.rw007));
    draw_module_row(76, "ES8388", service_state_text(g_service_diagnostics.es8388),
                    service_color(g_service_diagnostics.es8388));
    draw_module_row(96, "RTC", service_state_text(g_service_diagnostics.rtc),
                    service_color(g_service_diagnostics.rtc));
    draw_module_row(116, "FLASH", service_state_text(g_service_diagnostics.flash),
                    service_color(g_service_diagnostics.flash));
    draw_module_row(136, "SD CARD", service_state_text(g_service_diagnostics.sd),
                    service_color(g_service_diagnostics.sd));
    font_text_centered(168, UI_MUTED, UI_BG, "SERVICE INVENTORY",
                       &ui_font_small);
    draw_footer("K2 NEXT   WKUP BEEP", 3);
}

static void render_splash(void)
{
    lcd_fill_rect(0, 0, PARCEL_DISPLAY_WIDTH - 1U,
                  PARCEL_DISPLAY_HEIGHT - 1U, UI_BG);
    font_text_centered(78, UI_TEXT, UI_BG, "PARCELSENSE", &ui_font_title);
    font_text_centered(114, UI_ACCENT, UI_BG, "EDGE AI PACKAGE MONITOR",
                       &ui_font_small);
    lcd_rect(40, 146, 200, 154, UI_SLATE);
    for (uint8_t percent = 0U; percent <= 100U; percent += 5U) {
        const uint16_t x1 = (uint16_t)(42U + (156U * percent) / 100U);
        lcd_fill_rect(42, 148, x1, 152, UI_ACCENT);
        HAL_Delay(7);
    }
    font_text_centered(176, UI_MUTED, UI_BG, "RT-Spark - STM32F407",
                       &ui_font_small);
    font_text_centered(198, UI_MUTED, UI_BG, "OFFLINE INFERENCE",
                       &ui_font_tiny);
    HAL_Delay(500);
}

/* ---- cache ------------------------------------------------------------ */

static uint16_t capture_color(const char *label)
{
    if (label == NULL) return UI_ACCENT;
    if (strncmp(label, "Stable", 6U) == 0) return UI_GREEN;
    if (strncmp(label, "Normal", 6U) == 0) return UI_AMBER;
    if (strncmp(label, "Rough", 5U) == 0) return UI_RED;
    return UI_ACCENT;
}

static const char *capture_action(const char *label)
{
    if (label == NULL) return "FOLLOW PROTOCOL";
    if (strncmp(label, "Stable", 6U) == 0) return "HOLD STILL";
    if (strncmp(label, "Normal", 6U) == 0) return "GENTLE LIFT / TILT";
    if (strncmp(label, "Rough", 5U) == 0) return "FIRM SAFE MOTION";
    return "FOLLOW PROTOCOL";
}

static void draw_capture_footer(const char *left, const char *right)
{
    lcd_fill_rect(0, 217, PARCEL_DISPLAY_WIDTH - 1U,
                  PARCEL_DISPLAY_HEIGHT - 1U, UI_HEADER);
    lcd_fill_rect(0, 217, PARCEL_DISPLAY_WIDTH - 1U, 218, UI_SLATE);
    font_text(12, 222, UI_MUTED, UI_HEADER, left, &ui_font_tiny);
    font_text_right(232, 222, UI_MUTED, UI_HEADER, right, &ui_font_tiny);
}

void parcel_display_capture(const char *label, const char *trial,
                            uint32_t window, uint32_t windows,
                            uint32_t percent, const char *phase)
{
    if (!display_ready || label == NULL || trial == NULL || phase == NULL) return;
    if (percent > 100U) percent = 100U;
    const uint32_t bucket = percent / 10U;

    static char last_label[24];
    static char last_trial[24];
    static char last_phase[16];
    static uint32_t last_window = 0xFFFFFFFFU;
    static uint32_t last_windows = 0U;
    static uint32_t last_bucket = 0xFFFFFFFFU;

    if (strcmp(last_label, label) == 0 && strcmp(last_trial, trial) == 0 &&
        strcmp(last_phase, phase) == 0 && last_window == window &&
        last_windows == windows && last_bucket == bucket) {
        return;
    }
    (void)snprintf(last_label, sizeof(last_label), "%s", label);
    (void)snprintf(last_trial, sizeof(last_trial), "%s", trial);
    (void)snprintf(last_phase, sizeof(last_phase), "%s", phase);
    last_window = window;
    last_windows = windows;
    last_bucket = bucket;
    cache.page = -1;

    clear_content();
    draw_header("CAPTURE");

    char line[40];
    const uint16_t label_color = capture_color(label);
    font_text_centered(56, label_color, UI_BG, label, &ui_font_state);
    font_text_centered(84, UI_MUTED, UI_BG, capture_action(label), &ui_font_small);

    (void)snprintf(line, sizeof(line), "TRIAL %s", trial);
    font_text_centered(110, UI_TEXT, UI_BG, line, &ui_font_small);
    (void)snprintf(line, sizeof(line), "WINDOW %lu/%lu",
                   (unsigned long)window, (unsigned long)windows);
    font_text_centered(130, UI_MUTED, UI_BG, line, &ui_font_body);

    const uint16_t phase_color = strcmp(phase, "DONE") == 0 ? UI_GREEN
        : (strcmp(phase, "SAVING") == 0 ? UI_AMBER : UI_ACCENT);
    font_text_centered(156, phase_color, UI_BG, phase, &ui_font_state);

    lcd_rect(8, 186, PARCEL_DISPLAY_WIDTH - 8U, 200, UI_SLATE);
    if (percent > 0U) {
        const uint16_t x1 = (uint16_t)(10U + (220U * percent) / 100U);
        lcd_fill_rect(10, 188, x1, 198, UI_ACCENT);
    }
    (void)snprintf(line, sizeof(line), "%lu%%", (unsigned long)percent);
    font_text_centered(202, UI_MUTED, UI_BG, line, &ui_font_tiny);

    if (strcmp(phase, "DONE") == 0) {
        draw_capture_footer("CAPTURE COMPLETE", "NEXT TRIAL...");
    } else if (strcmp(phase, "SAVING") == 0) {
        draw_capture_footer("SAVING CSV", "DO NOT UNPLUG");
    } else {
        draw_capture_footer("CAPTURE ACTIVE", "DO NOT UNPLUG");
    }
}

bool parcel_display_is_ready(void)
{
    return display_ready;
}

bool parcel_display_init(void)
{
    if (display_ready) return true;

    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_GPIOE_CLK_ENABLE();
    __HAL_RCC_GPIOF_CLK_ENABLE();
    __HAL_RCC_GPIOG_CLK_ENABLE();
    RCC->AHB3ENR |= RCC_AHB3ENR_FSMCEN;
    __DSB();

    GPIO_InitTypeDef gpio = {0};
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio.Alternate = GPIO_AF12_FSMC;
    gpio.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_4 | GPIO_PIN_5 |
               GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15;
    HAL_GPIO_Init(GPIOD, &gpio);
    gpio.Pin = GPIO_PIN_7 | GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10;
    HAL_GPIO_Init(GPIOE, &gpio);
    gpio.Pin = GPIO_PIN_10;
    HAL_GPIO_Init(GPIOG, &gpio);

    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    gpio.Pin = LCD_RST_PIN;
    HAL_GPIO_Init(LCD_RST_PORT, &gpio);
    gpio.Pin = LCD_BL_PIN;
    HAL_GPIO_Init(LCD_BL_PORT, &gpio);
    HAL_GPIO_WritePin(LCD_BL_PORT, LCD_BL_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LCD_RST_PORT, LCD_RST_PIN, GPIO_PIN_RESET);
    HAL_Delay(20);
    HAL_GPIO_WritePin(LCD_RST_PORT, LCD_RST_PIN, GPIO_PIN_SET);
    HAL_Delay(120);

    FSMC_NORSRAM_TimingTypeDef read_timing = {0};
    FSMC_NORSRAM_TimingTypeDef write_timing = {0};
    lcd_sram.Instance = FSMC_NORSRAM_DEVICE;
    lcd_sram.Extended = FSMC_NORSRAM_EXTENDED_DEVICE;
    lcd_sram.Init.NSBank = FSMC_NORSRAM_BANK3;
    lcd_sram.Init.DataAddressMux = FSMC_DATA_ADDRESS_MUX_DISABLE;
    lcd_sram.Init.MemoryType = FSMC_MEMORY_TYPE_SRAM;
    lcd_sram.Init.MemoryDataWidth = FSMC_NORSRAM_MEM_BUS_WIDTH_8;
    lcd_sram.Init.BurstAccessMode = FSMC_BURST_ACCESS_MODE_DISABLE;
    lcd_sram.Init.WaitSignalPolarity = FSMC_WAIT_SIGNAL_POLARITY_LOW;
    lcd_sram.Init.WrapMode = FSMC_WRAP_MODE_DISABLE;
    lcd_sram.Init.WaitSignalActive = FSMC_WAIT_TIMING_BEFORE_WS;
    lcd_sram.Init.WriteOperation = FSMC_WRITE_OPERATION_ENABLE;
    lcd_sram.Init.WaitSignal = FSMC_WAIT_SIGNAL_DISABLE;
    lcd_sram.Init.ExtendedMode = FSMC_EXTENDED_MODE_ENABLE;
    lcd_sram.Init.AsynchronousWait = FSMC_ASYNCHRONOUS_WAIT_DISABLE;
    lcd_sram.Init.WriteBurst = FSMC_WRITE_BURST_DISABLE;
    lcd_sram.Init.PageSize = FSMC_PAGE_SIZE_NONE;

    read_timing.AddressSetupTime = 0x0F;
    read_timing.AddressHoldTime = 0x00;
    read_timing.DataSetupTime = 60;
    read_timing.BusTurnAroundDuration = 0x00;
    read_timing.CLKDivision = 0x00;
    read_timing.DataLatency = 0x00;
    read_timing.AccessMode = FSMC_ACCESS_MODE_A;
    write_timing.AddressSetupTime = 9;
    write_timing.AddressHoldTime = 0x00;
    write_timing.DataSetupTime = 8;
    write_timing.BusTurnAroundDuration = 0x00;
    write_timing.CLKDivision = 0x00;
    write_timing.DataLatency = 0x00;
    write_timing.AccessMode = FSMC_ACCESS_MODE_A;
    if (HAL_SRAM_Init(&lcd_sram, &read_timing, &write_timing) != HAL_OK) {
        printf("display: FSMC init failed\r\n");
        return false;
    }

    lcd_command(0x36); lcd_data8(0x00);
    lcd_command(0x3A); lcd_data8(0x65);
    lcd_command(0xB2); lcd_data8(0x0C); lcd_data8(0x0C);
    lcd_data8(0x00); lcd_data8(0x33); lcd_data8(0x33);
    lcd_command(0xB7); lcd_data8(0x35);
    lcd_command(0xBB); lcd_data8(0x37);
    lcd_command(0xC0); lcd_data8(0x2C);
    lcd_command(0xC2); lcd_data8(0x01);
    lcd_command(0xC3); lcd_data8(0x12);
    lcd_command(0xC4); lcd_data8(0x20);
    lcd_command(0xC6); lcd_data8(0x0F);
    lcd_command(0xD0); lcd_data8(0xA4); lcd_data8(0xA1);
    lcd_command(0xE0);
    lcd_data8(0xD0); lcd_data8(0x04); lcd_data8(0x0D); lcd_data8(0x11);
    lcd_data8(0x13); lcd_data8(0x2B); lcd_data8(0x3F); lcd_data8(0x54);
    lcd_data8(0x4C); lcd_data8(0x18); lcd_data8(0x0D); lcd_data8(0x0B);
    lcd_data8(0x1F); lcd_data8(0x23);
    lcd_command(0xE1);
    lcd_data8(0xD0); lcd_data8(0x04); lcd_data8(0x0C); lcd_data8(0x11);
    lcd_data8(0x13); lcd_data8(0x2C); lcd_data8(0x3F); lcd_data8(0x44);
    lcd_data8(0x51); lcd_data8(0x2F); lcd_data8(0x1F); lcd_data8(0x1F);
    lcd_data8(0x20); lcd_data8(0x23);
    lcd_command(0x21);
    lcd_command(0x11);
    HAL_Delay(120);
    lcd_command(0x29);

    /* ST7789v3 can accept the faster write timing once initialized. */
    FSMC_Bank1E->BWTR[6] &= ~(0xFU << 0);
    FSMC_Bank1E->BWTR[6] &= ~(0xFU << 8);
    FSMC_Bank1E->BWTR[6] |= 3U << 0;
    FSMC_Bank1E->BWTR[6] |= 2U << 8;

    display_ready = true;
    lcd_fill_rect(0, 0, PARCEL_DISPLAY_WIDTH - 1U,
                  PARCEL_DISPLAY_HEIGHT - 1U, UI_BG);
    HAL_GPIO_WritePin(LCD_BL_PORT, LCD_BL_PIN, GPIO_PIN_SET);
    printf("display: ST7789 240x240 ready\r\n");
    render_splash();
    return true;
}

void parcel_display_render(const BoardSensorSnapshot *snapshot,
                           const char *state_text, bool state_valid,
                           bool muted, bool package_present, uint8_t page)
{
    if (!display_ready || snapshot == NULL) return;
    const char *state = (state_text != NULL && state_text[0] != '\0')
        ? state_text : "UNAVAILABLE";

    const bool page_changed = cache.page != (int8_t)page;
    if (page_changed) {
        clear_content();
    }

    if (page == 0U) {
        if (!page_changed && strcmp(cache.state, state) == 0 &&
            cache.valid == state_valid && cache.muted == muted &&
            cache.package == package_present &&
            cache.temperature == snapshot->temperature_c_x10 &&
            cache.humidity == snapshot->humidity_pct_x10 &&
            cache.light == snapshot->light_lux_x10 &&
            cache.proximity == snapshot->proximity_counts) {
            return;
        }
        (void)snprintf(cache.state, sizeof(cache.state), "%s", state);
        cache.valid = state_valid;
        cache.muted = muted;
        cache.package = package_present;
        cache.temperature = snapshot->temperature_c_x10;
        cache.humidity = snapshot->humidity_pct_x10;
        cache.light = snapshot->light_lux_x10;
        cache.proximity = snapshot->proximity_counts;
        cache.page = 0;
        render_status(snapshot, state_text, state_valid, muted, package_present);
    } else if (page == 1U) {
        if (!page_changed) return;
        cache.page = 1;
        render_diagnostics();
    } else if (page == 2U) {
        if (!page_changed) return;
        cache.page = 2;
        render_controls();
    } else {
        if (!page_changed) return;
        cache.page = 3;
        render_service();
    }
}
