#include "board_ui.h"

#include "board_io.h"
#include "board_status.h"
#include "led_matrix.h"
#include "parcel_display.h"
#include "stm32f4xx_hal.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define KEY0_PORT GPIOC
#define KEY0_PIN GPIO_PIN_0
#define KEY1_PORT GPIOC
#define KEY1_PIN GPIO_PIN_1
#define KEY2_PORT GPIOC
#define KEY2_PIN GPIO_PIN_4
#define WKUP_PORT GPIOC
#define WKUP_PIN GPIO_PIN_5
#define BUZZER_PORT GPIOB
#define BUZZER_PIN GPIO_PIN_0

typedef struct {
    GPIO_TypeDef *port;
    uint16_t pin;
    bool previous;
    uint32_t changed_at;
} Button;

static Button buttons[4];
static bool initialized;
static bool muted;
static bool page_dirty;
static uint8_t page;
static uint32_t last_render;
static uint32_t beep_until;
static uint32_t last_alert_tick;

static bool state_is(const char *state_text, bool state_valid, const char *name)
{
    return state_valid && state_text != NULL && strcmp(state_text, name) == 0;
}

static void button_init(Button *button, GPIO_TypeDef *port, uint16_t pin)
{
    button->port = port;
    button->pin = pin;
    button->previous = true;
    button->changed_at = 0U;
}

static void read_button(Button *button, uint32_t now, uint8_t index)
{
    const bool pressed = HAL_GPIO_ReadPin(button->port, button->pin) == GPIO_PIN_RESET;
    if (pressed != button->previous && (now - button->changed_at) >= 25U) {
        button->changed_at = now;
        if (!pressed) {
            button->previous = false;
            return;
        }
        button->previous = true;
        switch (index) {
        case 0:
            printf("ui: key0 acknowledge\r\n");
            break;
        case 1:
            muted = !muted;
            page_dirty = true;
            printf("ui: key1 mute=%u\r\n", muted ? 1U : 0U);
            break;
        case 2:
            page = (uint8_t)((page + 1U) % 3U);
            page_dirty = true;
            printf("ui: key2 page=%u\r\n", (unsigned)page);
            break;
        default:
            beep_until = now + 100U;
            printf("ui: wkup beep\r\n");
            break;
        }
    }
}

void board_ui_init(void)
{
    if (initialized) return;
    initialized = true;

    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    gpio.Pin = BUZZER_PIN;
    HAL_GPIO_Init(BUZZER_PORT, &gpio);
    HAL_GPIO_WritePin(BUZZER_PORT, BUZZER_PIN, GPIO_PIN_RESET);

    gpio.Mode = GPIO_MODE_INPUT;
    gpio.Pull = GPIO_PULLUP;
    gpio.Pin = KEY0_PIN | KEY1_PIN | KEY2_PIN | WKUP_PIN;
    HAL_GPIO_Init(GPIOC, &gpio);

    button_init(&buttons[0], KEY0_PORT, KEY0_PIN);
    button_init(&buttons[1], KEY1_PORT, KEY1_PIN);
    button_init(&buttons[2], KEY2_PORT, KEY2_PIN);
    button_init(&buttons[3], WKUP_PORT, WKUP_PIN);

    led_matrix_init();
    g_board_status.indicators_ready = true;

    g_board_status.display_ready = parcel_display_init();
    g_board_status.buzzer_ready = true;
    g_board_status.buttons_ready = true;
    g_board_status.ui_initialized = true;

    printf("ui: display=%s; buttons, LEDs, and buzzer active\r\n",
           g_board_status.display_ready ? "ready" : "unavailable");
    last_render = HAL_GetTick() - 1000U;
}

void board_ui_step(const BoardSensorSnapshot *snapshot,
                   const char *state_text, bool state_valid,
                   bool package_present)
{
    if (!initialized || snapshot == NULL) return;

    const uint32_t now = HAL_GetTick();
    for (uint8_t i = 0; i < 4U; ++i) {
        read_button(&buttons[i], now, i);
    }

    const bool rough = state_is(state_text, state_valid, "ROUGH") ||
                       state_is(state_text, state_valid, "ROUGH HANDLING");
    if (rough && package_present && !muted && beep_until == 0U &&
        (now - last_alert_tick) >= 2000U) {
        last_alert_tick = now;
        beep_until = now + 200U;
    }

    const bool beep = beep_until != 0U && (int32_t)(now - beep_until) < 0;
    HAL_GPIO_WritePin(BUZZER_PORT, BUZZER_PIN, beep ? GPIO_PIN_SET : GPIO_PIN_RESET);
    if (beep_until != 0U && !beep) {
        beep_until = 0U;
    }

    /* State colour: green stable, yellow normal, red rough, blue unavailable. */
    uint8_t red = 0U;
    uint8_t green = 0U;
    uint8_t blue = 10U;
    if (state_is(state_text, state_valid, "STABLE")) {
        green = 24U;
        blue = 0U;
    } else if (state_is(state_text, state_valid, "NORMAL") ||
               state_is(state_text, state_valid, "NORMAL HANDLING")) {
        red = 24U;
        green = 24U;
        blue = 0U;
    } else if (state_is(state_text, state_valid, "ROUGH") ||
               state_is(state_text, state_valid, "ROUGH HANDLING")) {
        red = 48U;
        blue = 0U;
    }
    led_matrix_show(red, green, blue);
    board_led_blue_set(!state_valid);
    board_led_red_set(rough);

    if ((int32_t)(now - last_render) >= 500 || page_dirty) {
        parcel_display_render(snapshot, state_text, state_valid, muted,
                              package_present, page);
        last_render = now;
        page_dirty = false;
    }
}

void board_ui_capture(const char *label, const char *trial,
                      uint32_t window, uint32_t windows,
                      uint32_t percent, const char *phase)
{
    if (!initialized) return;
    uint8_t red = 0U;
    uint8_t green = 0U;
    uint8_t blue = 16U;
    if (label != NULL && strncmp(label, "Stable", 6U) == 0) {
        green = 16U;
        blue = 0U;
    } else if (label != NULL && strncmp(label, "Normal", 6U) == 0) {
        red = 16U;
        green = 16U;
        blue = 0U;
    } else if (label != NULL && strncmp(label, "Rough", 5U) == 0) {
        red = 32U;
        blue = 0U;
    }
    led_matrix_show(red, green, blue);
    board_led_blue_set(true);
    board_led_red_set(false);
    parcel_display_capture(label, trial, window, windows, percent, phase);
}

bool board_ui_muted(void)
{
    return muted;
}

uint8_t board_ui_page(void)
{
    return page;
}
