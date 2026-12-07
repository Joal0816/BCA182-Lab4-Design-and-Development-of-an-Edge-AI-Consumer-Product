# Hardware inventory

Target: **RT-Thread RT-Spark (Spark-1), STM32F407ZGT6**. The board is connected over ST-Link (USB `VID:PID 0483:374B`) and exposes a virtual COM port at **COM7**. Bring-up was performed on 2026-12-07 with the firmware in this repository.

The MCU-facing facts below are verified by the recorded boot log in [`evidence/logs/bringup-2026-12-07.txt`](../evidence/logs/bringup-2026-12-07.txt). Component markings, board revision, and human-observed display/button/buzzer behavior still require a dated photo and physical check.

| Component | Presence | Identifier | Bus / pins | Diagnostic result | Evidence / notes |
|---|---|---|---|---|---|
| STM32F407ZGT6 MCU | **VERIFIED** | `DEV_ID 0x413`, 1 MiB Flash | HSE 8 MHz → PLL 168 MHz | **PASS** | Boot log: `core clock: 168000000 Hz (HSE/PLL)`. Prior SWD identify recorded the same MCU. Board revision/marking photo pending. |
| ICM20608 IMU | **VERIFIED** | `WHO_AM_I=0xAF`, address `0x68` | Soft I²C2: SCL PF1, SDA PF0 | **PASS** | Live SI readings at 50 Hz; ±4 g / ±1000 dps; no faults over the test run. |
| AP3216C light/proximity | **VERIFIED** | address `0x1E` | Soft I²C2: SCL PF1, SDA PF0 | **PASS** | ALS ~8–10 lux in room light; proximity counts 0–20. Controlled cover/uncover test still recommended. |
| AHT10/AHT21 temperature/humidity | **VERIFIED** | address `0x38` | Soft I²C3: SCL PE0, SDA PE1 | **PASS** | ~29.2 °C, ~89 % RH. The AHT21 NACKs the AHT10 normal-mode command but returns valid measurements, matching the prior project. |
| ST7789 LCD | **VERIFIED** | 240×240, FSMC bank 3 | D0–D7 PD14/PD15/PD0/PD1/PE7–PE10; NOE PD4; NWE PD5; NE3 PG10; A18 PD13; RST PD3; BL PF9 | **PASS (firmware + visual)** | Boot log `display: ST7789 240x240 ready`; LCD rendered the ParcelSense status page. Photo: `evidence/hardware/rtspark-bringup-2026-12-07.jpg`. |
| Red/blue user LEDs | **VERIFIED init** | PF12 red, PF11 blue, common anode | GPIOF | **PASS (firmware)** | Initialized active-low; human visual check pending separately from the matrix. |
| 19-LED matrix | **VERIFIED** | PF2 enable, PA7 data | GPIOA/GPIOF | **PASS (firmware + visual)** | Lit blue for the unavailable state in the dated photo. |
| Buzzer | **VERIFIED init** | PB0 | GPIOB | **PASS (firmware)** | Active-high drive; human audible check pending. |
| Buttons KEY0–KEY2 / WK_UP | **VERIFIED init** | PC0, PC1, PC4, PC5 | GPIOC, pull-up, active-low | **PASS (firmware)** | Debounced 25 ms; press/action log pending. |
| RW007 Wi-Fi | **PRESENT (prior project)** | SPI2 | SCK PB13, MISO PC2, MOSI PC3, CS PF10, RST PG15, INT PG11 | **NOT YET INTEGRATED IN THIS FIRMWARE** | Prior project verified join/DHCP/TLS on the same board. Add a diagnostic/service-mode status and record here. |
| ES8388 audio codec | **PRESENT (prior project)** | address `0x10` | Soft I²C2 PF1/PF0; I²S3 PA15/PB3/PB5/PB4/PC7 | **NOT YET INTEGRATED IN THIS FIRMWARE** | Prior project verified live capture. Add a diagnostic/service-mode status and record here. |
| RTC, external flash, microSD/TF | **PRESENT per BSP** | Untested | Untested | **PENDING** | Verify against the exact board and document an instructor-approved exception if not usable. |
| ST-Link/VCP | **VERIFIED** | `VID:PID 0483:374B`, COM7 | SWD + USART1 PA9/PA10 | **PASS** | PlatformIO upload and 115200 8N1 serial log both work. |

## Inspection record

- Board model visible: **RT-Spark 星火①号 (Spark-1)**; exact revision/serial identifier still **PENDING**.
- Board photo: `evidence/hardware/rtspark-bringup-2026-12-07.jpg`.
- Source document or schematic revision: **PENDING** — cite the official Spark-1 schematic/user manual used for the pin map.
- Physical inspection of component markings: **PARTIAL** — board photo captured; MCU/module marking check pending.
- Human visual checks: **LCD PASS**, **19-LED matrix PASS**; audible buzzer and button actions **PENDING**.
- Instructor-approved handling labels and safe trial setup: **PENDING**.

## Firmware state used for this inventory

- `platformio.ini`: `ststm32@20.0.0`, `framework = stm32cube`, `HSE_VALUE=8000000`.
- Boot: HSE/PLL 168 MHz, FreeRTOS 1 kHz tick, USART1 115200.
- Sensors: ICM20608 + AP3216C on soft I²C2; AHT21 on soft I²C3.
- Display: ST7789 through FSMC bank 3.
- Capture command: `R,<session>,<trial>,<label>[,<windows>]` on COM7; 50 Hz, 2 s windows.
- Build: 37,536 B Flash / 57,568 B RAM (link-time) at the time of this record.

Update this table only with observed or sourced facts and retain the evidence reference.
