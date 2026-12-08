# Hardware inventory

Target: **RT-Thread RT-Spark (Spark-1), STM32F407ZGT6**. The board is connected over ST-Link (USB `VID:PID 0483:374B`) and exposes a virtual COM port at **COM7**. Bring-up was performed on 2026-12-07 with the firmware in this repository.

The MCU-facing facts below are verified by the recorded boot log in [`evidence/logs/bringup-2026-12-07.txt`](../evidence/logs/bringup-2026-12-07.txt). Board revision/serial still require confirmation; the official schematic Rev HW1.1 is cited below. Display/button/buzzer actions are shown in the final video, and service probes are recorded in `evidence/logs/service-diagnostics-2026-12-08.txt`.

| Component | Presence | Identifier | Bus / pins | Diagnostic result | Evidence / notes |
|---|---|---|---|---|---|
| STM32F407ZGT6 MCU | **VERIFIED** | `DEV_ID 0x413`, 1 MiB Flash | HSE 8 MHz → PLL 168 MHz | **PASS** | Boot log: `core clock: 168000000 Hz (HSE/PLL)`. Prior SWD identify recorded the same MCU. Board silkscreen photo: `evidence/hardware/rtspark-bringup-2026-12-07.jpg`; no revision marking observed. |
| ICM20608 IMU | **VERIFIED** | `WHO_AM_I=0xAF`, address `0x68` | Soft I²C2: SCL PF1, SDA PF0 | **PASS** | Live SI readings at 50 Hz; ±4 g / ±1000 dps; no faults over the test run. |
| AP3216C light/proximity | **VERIFIED** | address `0x1E` | Soft I²C2: SCL PF1, SDA PF0 | **PASS** | ALS ~8–10 lux in room light; proximity counts 0–20. Controlled cover/uncover test still recommended. |
| AHT10/AHT21 temperature/humidity | **VERIFIED** | address `0x38` | Soft I²C3: SCL PE0, SDA PE1 | **PASS** | ~29.2 °C, ~89 % RH. The AHT21 NACKs the AHT10 normal-mode command but returns valid measurements, matching the prior project. |
| ST7789 LCD | **VERIFIED** | 240×240, FSMC bank 3 | D0–D7 PD14/PD15/PD0/PD1/PE7–PE10; NOE PD4; NWE PD5; NE3 PG10; A18 PD13; RST PD3; BL PF9 | **PASS (firmware + visual)** | Boot log `display: ST7789 240x240 ready`; LCD rendered the ParcelSense status page. Photo: `evidence/hardware/rtspark-bringup-2026-12-07.jpg`. |
| Red/blue user LEDs | **VERIFIED init** | PF12 red, PF11 blue, common anode | GPIOF | **PASS (firmware)** | Initialized active-low; state indications shown in the final demonstration video. |
| 19-LED matrix | **VERIFIED** | PF2 enable, PA7 data | GPIOA/GPIOF | **PASS (firmware + visual)** | Green/amber/red state colours shown in the final demonstration video and UI stills. |
| Buzzer | **VERIFIED init** | PB0 | GPIOB | **PASS (firmware)** | Active-high drive; audible test and rough alert shown in the final demonstration video. |
| Buttons KEY0–KEY2 / WK_UP | **VERIFIED init** | PC0, PC1, PC4, PC5 | GPIOC, pull-up, active-low | **PASS (firmware)** | Debounced 25 ms; page/mute/beep actions shown in the final demonstration video. |
| RW007 Wi-Fi | **PRESENT (prior project)** | SPI2 | SCK PB13, MISO PC2, MOSI PC3, CS PF10, RST PG15, INT PG11 | **SERVICE MODE: PRIOR** | Prior project verified join/DHCP/TLS on the same board. The service page reports `PRIOR`; no lightweight health register is implemented in this firmware. |
| ES8388 audio codec | **PRESENT (prior project)** | address `0x10` | Soft I²C2 PF1/PF0; I²S3 PA15/PB3/PB5/PB4/PC7 | **PASS (service mode)** | I²C probe at `0x10` returns `READY`; prior project verified live capture. |
| RTC, external flash, microSD/TF | **PRESENT** | Internal RTC; W25Q64; SD slot | RTC LSE PC14/PC15; flash SPI2 CS PB12; SDIO PC8–PC12/PD2 | **PASS (service mode)** | Internal RTC/LSE `READY`; W25Q64 JEDEC `EF/40/17` `READY`; microSD `NO CARD` (SDIO init detected no card). |
| ST-Link/VCP | **VERIFIED** | `VID:PID 0483:374B`, COM7 | SWD + USART1 PA9/PA10 | **PASS** | PlatformIO upload and 115200 8N1 serial log both work. |

## Inspection record

- Board model visible: **RT-Spark 星火①号 (Spark-1)**; silkscreen photo captured; no revision/serial marking observed. Operator confirms it is the same board used for every laboratory activity and project.
- Board photo: `evidence/hardware/rtspark-bringup-2026-12-07.jpg`.
- Source document: official [Spark-1 schematic `SCH_Spark-1_V1_0.pdf`, Rev HW1.1](https://www.rt-thread.org/document/site/rt-thread-version/rt-thread-standard/hw-board/spark-1/SCH_Spark-1_V1_0.pdf) (RT-Thread), used for the service-module pin map.
- Physical inspection of component markings: **PARTIAL** — board photo captured; module presence verified by I²C/SPI/SDIO probes.
- Human visual checks: **LCD PASS**, **19-LED matrix PASS**; buzzer and button actions shown in the final demonstration video.
- Service mode: ES8388/RTC/W25Q64 `READY`; microSD `NO CARD`; RW007 `PRIOR`. Probe log: `evidence/logs/service-diagnostics-2026-12-08.txt`; SERVICE page photo: `evidence/hardware/lcd-service-2026-12-08.jpg`.
- Handling labels, intensities, and the safe trial protocol are documented in `ml/data/CAPTURE_PROTOCOL.md`; instructor review of that protocol is outstanding.

## Firmware state used for this inventory

- `platformio.ini`: `ststm32@20.0.0`, `framework = stm32cube`, `HSE_VALUE=8000000`.
- Boot: HSE/PLL 168 MHz, FreeRTOS 1 kHz tick, USART1 115200.
- Sensors: ICM20608 + AP3216C on soft I²C2; AHT21 on soft I²C3.
- Display: ST7789 through FSMC bank 3.
- Capture command: `R,<session>,<trial>,<label>[,<windows>]` on COM7; 50 Hz, 2 s windows.
- Build: 65,580 B Flash / 61,236 B RAM (link-time) at the time of this record.

Update this table only with observed or sourced facts and retain the evidence reference.
