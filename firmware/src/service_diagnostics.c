#include "service_diagnostics.h"

#include "board_sensors.h"
#include "stm32f4xx_hal.h"

#include <stdio.h>
#include <string.h>

/* Spark-1 service-module wiring, from the official Spark-1 schematic:
 *   W25Q128 flash: SPI2 SCK PB13 / MISO PC2 / MOSI PC3, CS PB12
 *   RW007:         SPI2 shared bus, CS PF10, RST PG15, INT PG11
 *   microSD:       SDIO CK PC12 / CMD PD2 / D0-D3 PC8-PC11
 *   RTC:           STM32 internal RTC, LSE on PC14/PC15
 *   ES8388:        soft I2C2, address 0x10
 * RW007 has no lightweight health register in this firmware; it is reported
 * as PRIOR (present per the prior verified project), not as a false READY. */

#define FLASH_CS_PORT   GPIOB
#define FLASH_CS_PIN    GPIO_PIN_12
#define RW007_CS_PORT   GPIOF
#define RW007_CS_PIN    GPIO_PIN_10
#define RW007_RST_PORT  GPIOG
#define RW007_RST_PIN   GPIO_PIN_15

volatile ServiceDiagnostics g_service_diagnostics;

static SPI_HandleTypeDef s_flash_spi;
static SD_HandleTypeDef s_sd;
static RTC_HandleTypeDef s_rtc;

const char *service_state_text(ServiceState state)
{
    switch (state) {
    case SERVICE_STATE_READY: return "READY";
    case SERVICE_STATE_ABSENT: return "ABSENT";
    case SERVICE_STATE_FAULT: return "FAULT";
    case SERVICE_STATE_PRIOR: return "PRIOR";
    case SERVICE_STATE_UNSET: return "UNSET";
    case SERVICE_STATE_NO_CARD: return "NO CARD";
    default: return "UNKNOWN";
    }
}

static void gpio_output(GPIO_TypeDef *port, uint16_t pin, GPIO_PinState state)
{
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin = pin;
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(port, &gpio);
    HAL_GPIO_WritePin(port, pin, state);
}

static bool flash_spi_init(void)
{
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOF_CLK_ENABLE();
    __HAL_RCC_GPIOG_CLK_ENABLE();
    __HAL_RCC_SPI2_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio.Alternate = GPIO_AF5_SPI2;
    gpio.Pin = GPIO_PIN_13;
    HAL_GPIO_Init(GPIOB, &gpio);
    gpio.Pin = GPIO_PIN_2 | GPIO_PIN_3;
    HAL_GPIO_Init(GPIOC, &gpio);

    gpio_output(FLASH_CS_PORT, FLASH_CS_PIN, GPIO_PIN_SET);
    gpio_output(RW007_CS_PORT, RW007_CS_PIN, GPIO_PIN_SET);
    gpio_output(RW007_RST_PORT, RW007_RST_PIN, GPIO_PIN_SET);

    s_flash_spi.Instance = SPI2;
    s_flash_spi.Init.Mode = SPI_MODE_MASTER;
    s_flash_spi.Init.Direction = SPI_DIRECTION_2LINES;
    s_flash_spi.Init.DataSize = SPI_DATASIZE_8BIT;
    s_flash_spi.Init.CLKPolarity = SPI_POLARITY_LOW;
    s_flash_spi.Init.CLKPhase = SPI_PHASE_1EDGE;
    s_flash_spi.Init.NSS = SPI_NSS_SOFT;
    s_flash_spi.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_8;
    s_flash_spi.Init.FirstBit = SPI_FIRSTBIT_MSB;
    s_flash_spi.Init.TIMode = SPI_TIMODE_DISABLE;
    s_flash_spi.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
    s_flash_spi.Init.CRCPolynomial = 7U;
    return HAL_SPI_Init(&s_flash_spi) == HAL_OK;
}

static bool flash_probe(uint8_t *manufacturer, uint8_t *memory_type,
                        uint8_t *capacity)
{
    const uint8_t command = 0x9FU; /* JEDEC ID */
    uint8_t id[3] = {0};

    HAL_GPIO_WritePin(FLASH_CS_PORT, FLASH_CS_PIN, GPIO_PIN_RESET);
    const HAL_StatusTypeDef tx = HAL_SPI_Transmit(&s_flash_spi, (uint8_t *)&command,
                                                  1U, 100U);
    const HAL_StatusTypeDef rx = HAL_SPI_Receive(&s_flash_spi, id, 3U, 100U);
    HAL_GPIO_WritePin(FLASH_CS_PORT, FLASH_CS_PIN, GPIO_PIN_SET);

    *manufacturer = id[0];
    *memory_type = id[1];
    *capacity = id[2];
    return tx == HAL_OK && rx == HAL_OK && id[0] != 0x00U && id[0] != 0xFFU;
}

static bool sd_probe(void)
{
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_SDIO_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio.Alternate = GPIO_AF12_SDIO;
    gpio.Pin = GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_11 | GPIO_PIN_12;
    HAL_GPIO_Init(GPIOC, &gpio);
    gpio.Pin = GPIO_PIN_2;
    HAL_GPIO_Init(GPIOD, &gpio);

    s_sd.Instance = SDIO;
    s_sd.Init.ClockEdge = SDIO_CLOCK_EDGE_RISING;
    s_sd.Init.ClockBypass = SDIO_CLOCK_BYPASS_DISABLE;
    s_sd.Init.ClockPowerSave = SDIO_CLOCK_POWER_SAVE_DISABLE;
    s_sd.Init.BusWide = SDIO_BUS_WIDE_1B;
    s_sd.Init.HardwareFlowControl = SDIO_HARDWARE_FLOW_CONTROL_DISABLE;
    s_sd.Init.ClockDiv = SDIO_INIT_CLK_DIV;
    if (HAL_SD_Init(&s_sd) != HAL_OK) {
        return false;
    }
    HAL_SD_CardCIDTypeDef cid = {0};
    return HAL_SD_GetCardCID(&s_sd, &cid) == HAL_OK;
}

static uint8_t month_from_name(const char *name)
{
    static const char *months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                   "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    for (uint8_t month = 0U; month < 12U; ++month) {
        if (strncmp(name, months[month], 3U) == 0) return (uint8_t)(month + 1U);
    }
    return 1U;
}

static bool rtc_probe(void)
{
    __HAL_RCC_PWR_CLK_ENABLE();
    HAL_PWR_EnableBkUpAccess();

    RCC_OscInitTypeDef oscillator = {0};
    oscillator.OscillatorType = RCC_OSCILLATORTYPE_LSE;
    oscillator.LSEState = RCC_LSE_ON;
    if (HAL_RCC_OscConfig(&oscillator) != HAL_OK) {
        return false;
    }

    __HAL_RCC_RTC_CONFIG(RCC_RTCCLKSOURCE_LSE);
    __HAL_RCC_RTC_ENABLE();

    s_rtc.Instance = RTC;
    s_rtc.Init.HourFormat = RTC_HOURFORMAT_24;
    s_rtc.Init.AsynchPrediv = 127U;
    s_rtc.Init.SynchPrediv = 255U;
    s_rtc.Init.OutPut = RTC_OUTPUT_DISABLE;
    s_rtc.Init.OutPutPolarity = RTC_OUTPUT_POLARITY_HIGH;
    s_rtc.Init.OutPutType = RTC_OUTPUT_TYPE_OPENDRAIN;
    if (HAL_RTC_Init(&s_rtc) != HAL_OK) {
        return false;
    }

    if ((RTC->ISR & RTC_ISR_INITS) == 0U) {
        RTC_TimeTypeDef time = {0};
        RTC_DateTypeDef date = {0};
        unsigned day = 1U;
        unsigned year = 2026U;
        char month_name[4] = {0};
        (void)sscanf(__DATE__, "%3s %u %u", month_name, &day, &year);
        (void)sscanf(__TIME__, "%hhu:%hhu:%hhu", &time.Hours, &time.Minutes,
                     &time.Seconds);
        time.DayLightSaving = RTC_DAYLIGHTSAVING_NONE;
        time.StoreOperation = RTC_STOREOPERATION_RESET;
        date.WeekDay = RTC_WEEKDAY_MONDAY;
        date.Month = month_from_name(month_name);
        date.Date = (uint8_t)day;
        date.Year = (uint8_t)(year >= 2000U ? year - 2000U : year);
        if (HAL_RTC_SetTime(&s_rtc, &time, RTC_FORMAT_BIN) != HAL_OK ||
            HAL_RTC_SetDate(&s_rtc, &date, RTC_FORMAT_BIN) != HAL_OK) {
            return false;
        }
    }

    RTC_TimeTypeDef now = {0};
    RTC_DateTypeDef today = {0};
    if (HAL_RTC_GetTime(&s_rtc, &now, RTC_FORMAT_BIN) != HAL_OK ||
        HAL_RTC_GetDate(&s_rtc, &today, RTC_FORMAT_BIN) != HAL_OK) {
        return false;
    }
    g_service_diagnostics.rtc_hour = now.Hours;
    g_service_diagnostics.rtc_minute = now.Minutes;
    return true;
}

void service_diagnostics_init(void)
{
    g_service_diagnostics.rw007 = SERVICE_STATE_PRIOR;
    g_service_diagnostics.es8388 = SERVICE_STATE_UNKNOWN;
    g_service_diagnostics.rtc = SERVICE_STATE_UNKNOWN;
    g_service_diagnostics.flash = SERVICE_STATE_UNKNOWN;
    g_service_diagnostics.sd = SERVICE_STATE_UNKNOWN;

    g_service_diagnostics.es8388 = board_sensors_probe_es8388()
        ? SERVICE_STATE_READY : SERVICE_STATE_ABSENT;

    if (!flash_spi_init()) {
        g_service_diagnostics.flash = SERVICE_STATE_FAULT;
    } else {
        uint8_t manufacturer = 0U;
        uint8_t memory_type = 0U;
        uint8_t capacity = 0U;
        if (flash_probe(&manufacturer, &memory_type, &capacity)) {
            g_service_diagnostics.flash = SERVICE_STATE_READY;
            g_service_diagnostics.flash_manufacturer = manufacturer;
            g_service_diagnostics.flash_memory_type = memory_type;
            g_service_diagnostics.flash_capacity = capacity;
        } else {
            g_service_diagnostics.flash = SERVICE_STATE_ABSENT;
        }
    }

    g_service_diagnostics.sd = sd_probe()
        ? SERVICE_STATE_READY : SERVICE_STATE_NO_CARD;

    if (rtc_probe()) {
        g_service_diagnostics.rtc = SERVICE_STATE_READY;
    } else {
        g_service_diagnostics.rtc = SERVICE_STATE_FAULT;
    }

    printf("service: rw007=PRIOR es8388=%s rtc=%s flash=%s (id=%02X/%02X/%02X) sd=%s\r\n",
           service_state_text(g_service_diagnostics.es8388),
           service_state_text(g_service_diagnostics.rtc),
           service_state_text(g_service_diagnostics.flash),
           (unsigned)g_service_diagnostics.flash_manufacturer,
           (unsigned)g_service_diagnostics.flash_memory_type,
           (unsigned)g_service_diagnostics.flash_capacity,
           service_state_text(g_service_diagnostics.sd));
}
