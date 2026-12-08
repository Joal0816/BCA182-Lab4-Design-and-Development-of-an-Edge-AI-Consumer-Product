# Blockers and dependencies

**Status 2026-12-09: every hardware gate below is closed and has recorded evidence.** This page started as a phase-1 gate list written before the board arrived; it is kept for the record, with the resolution for each gate. Nothing here should be read as an open dependency unless the row says so.

| Gate | Why it mattered | Resolution |
|---|---|---|
| RT-Spark board unavailable to the project operator | No inventory, capture, upload, or on-board timing possible | **Closed 2026-12-07.** Board connected over ST-Link/COM7; bring-up photo `evidence/hardware/rtspark-bringup-2026-12-07.jpg`. |
| Exact board revision and installed configuration unknown | MCU profile is not a board definition | **Closed with a documented limitation.** Silkscreen reads `RT-Spark 星火①号 / Spark-1`; the operator confirms it is the same unit used for every laboratory activity and project. No revision/serial marking is visible, so the unit is identified by operator statement plus photo, not by a printed revision. Instructor sign-off on unit identity is the only outstanding item. |
| Onboard sensors and modules not physically inspected | No module could be claimed present or tested | **Closed.** ICM20608, AP3216C, AHT21, ST7789, 19-LED matrix, buzzer, and buttons driven by the shipped firmware; ES8388/RTC/W25Q64 `READY`, microSD `NO CARD`, RW007 `PRIOR` in service mode. `evidence/logs/service-diagnostics-2026-12-08.txt`. |
| Pinout, buses, addresses, clock, interrupt lines unverified | Drivers cannot choose a bus or pin without board evidence | **Closed.** Clock 168 MHz; ICM20608 on SPI1, AP3216C and AHT21 on I²C2/I²C3, ST7789 on FSMC bank 3; see [hardware inventory](HARDWARE_INVENTORY.md). |
| `ststm32` manifest / linker map board compatibility unverified | Build success alone is not board compatibility | **Closed.** Uploads and runs; `pio run` reports 65,580 B Flash / 61,236 B RAM, heap fixed at 12,280 B across a 900 s run. |
| FreeRTOS periods/priorities/stacks unmeasured on target | Link-time stacks do not prove runtime headroom | **Closed.** High-water marks recorded per task; stacks stable at 266/127/584/632/245 free words over 900 s. |
| Programmer/debug path unknown | Upload and debug evidence unavailable | **Closed.** ST-Link VCP on COM7, `pio run -t upload` documented in [BUILD.md](BUILD.md). |
| No board dataset or approved labeling procedure | Cannot train or evaluate useful classes | **Closed with a documented limitation.** 150 board-generated windows across 12 trials, 24 motion features, grouped split by `(session_id, trial_id)`. Label definitions and the safety protocol live in `ml/data/CAPTURE_PROTOCOL.md`; instructor review of that protocol is still outstanding. |
| No board runtime or model performance measurements | Link-time figures do not show latency or accuracy | **Closed.** 50 timing samples (7.326 ms median / 7.351 ms p95), 58/60 independent validation, fifteen-minute soak. |
| Mobile accessibility and storage field validation incomplete | Desktop automation does not represent real mobile AT or storage pressure | **Open, and outside the embedded deliverable.** The companion PWA is optional; the product runs on the board without it. |

Use the [board-arrival checklist](BOARD_ARRIVAL_CHECKLIST.md) for the original gate procedure, and [PROGRESS.md](PROGRESS.md) for the dated results.
