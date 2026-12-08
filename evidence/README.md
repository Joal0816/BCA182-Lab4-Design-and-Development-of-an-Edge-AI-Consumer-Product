# Evidence manifest

This index describes evidence currently in the repository and separates host/software artifacts from hardware evidence. A log's presence is not proof beyond the command and revision it records. Check the date, source commit, tool versions, and exit status in each artifact before citing it.

## Existing software evidence

| Artifact | What it supports | What it does not establish |
| --- | --- | --- |
| `build/phase2-pio-run.log` | Earlier PlatformIO compile/link attempt and tool output. | RT-Spark compatibility, upload, or runtime behavior. |
| `build/phase3-pio-run.log` | Phase 3 firmware interface build output. | Sensor presence, timing, free heap at runtime, or on-board operation. |
| `build/phase2-elf-audit.txt` | ELF section and linker reservation analysis for that recorded build. | Runtime FreeRTOS heap/stack headroom. |
| `tests/phase2-host-tests.log` | Earlier firmware host-test output. | Hardware behavior or classification quality. |
| `tests/phase3-host-tests.log` | Earlier sensor-interface/module-registry host tests. | Physical probes or sensor diagnostics. |
| `tests/phase4-firmware-host-tests.log` | Earlier classifier adapter, sensor validation, module registry, and log-buffer host tests. | A trained classifier or target inference. |
| `tests/phase4-ml-host-tests.log` | Earlier synthetic-only host pipeline checks and C/Python model-export parity. | Real dataset adequacy or model performance. |
| `build/phase5-host-feature-pio-run.log` | Clean MCU-profile compile/link with portable feature and inference modules included; 9,976 bytes Flash / 25,640 bytes RAM reported. | Board compatibility, upload, runtime measurement, or real inference. |
| `tests/phase5-host-inference-tests.log` | Sanitized host tests for feature extraction, inference composition, and existing firmware interfaces. | Target timing or sensor behavior. |
| `tests/phase5-ml-parity-tests.log` | Five temporary-fixture pipeline tests, including all-feature C/Python parity. | Real-data classifier performance. |
| `tests/phase5-backend-tests.log` | Seven local API unit tests. | Hosted backend behavior; no public API is deployed. |
| `tests/phase5-frontend-checks.log` | Frontend typecheck, 14 unit tests, and production static build. | Browser/device behavior beyond the listed automation. |
| `tests/phase5-frontend-e2e-local-api.log` | Chromium synthetic browser-to-local-API flow. | STM32 integration or physical capture. |
| `tests/phase5-frontend-e2e-readiness.log` | Chromium/Firefox semantics, responsive widths, offline app-shell checks. | Mobile screen-reader, Safari/iOS, or board behavior. |
| `tests/phase5-doc-links.log` | Local Markdown links resolved in the current checkout. | External URL availability or factual review. |
| `tests/inference-timing-real.log` | 50 on-device inference timings with the installed real model; median/p95 and result-queue timing. | Sampling-to-visual-response beyond the 100 ms UI refresh bound, or other boards. |
| `tests/soak-15min-real.log` + `tests/soak-15min-real.summary.md` | 900 s continuous offline run with the real model: 450 captured inferences, zero faults/resets, stable heap/stacks; covers 5-minute offline. | Physical long-term reliability beyond 15 minutes or other boards. |
| `tests/restart-recovery.log` | Controlled reflash reset, inference resumption, invalid-command rejection, and PING/PONG. | Physical sensor-fault injection or power-loss behavior. |
| `tests/validation-trials.csv` | 60 independent one-window validation trials (20/state): expected vs on-device predicted class, status, and accuracy. **58/60 (96.7%)**, macro-F1 0.967; two Rough over-calls retained. | Raw validation windows were not retained; cross-operator or parcel-mass generalization. |
| `../ml/models/real/` and `../docs/DATA_MANIFEST.md` | Reviewed real-data model, anonymized feature table, split provenance, checksums, and held-out metrics. | Raw recordings themselves (Git-ignored) or cross-operator generalization. |
| `logs/bringup-2026-12-07.txt` | RT-Spark boot at HSE/PLL 168 MHz, I²C scan (`0x10`, `0x1E`, `0x68`, `0x38`), ICM20608 `WHO_AM_I=0xAF`, AHT21/AP3216C readings, ST7789 init, task stacks, and zero sensor faults. | Board revision/marking, human display/button/buzzer checks, model performance, or target timing. |
| `logs/service-diagnostics-2026-12-08.txt` | Service-mode probes: ES8388 `READY` at I²C `0x10`; internal RTC/LSE `READY`; W25Q64 JEDEC `EF/40/17` `READY`; microSD `NO CARD`; RW007 `PRIOR`. | RW007 RF operation, audio playback/capture, SD media read/write, or RTC long-term accuracy. |
| `../docs/PWA_DEPLOYMENT.md` | Recorded web build, browser checks, and production release evidence. | Embedded offline inference or a live sensor link. |
| `../ml/data/synthetic/activity4-synthetic-only.csv.manifest.json` and `../ml/models/synthetic/` | Reproducible generated-data parameters, synthetic provenance, extracted windows, split counts, model exports, and pipeline metrics. | Sensor readings, class validity, real-world model performance, or STM32 inference. |

The generated dataset and model export are accompanied by [`../docs/SYNTHETIC_ONLY_REPORT.md`](../docs/SYNTHETIC_ONLY_REPORT.md). They are retained for the software demonstration and must not be counted as hardware evidence.

New dated software checks should be added under `evidence/tests/` or `evidence/build/` and linked here. Record the exact command, revision, date, tool versions, exit status, and any warnings. Never replace a prior run in a way that removes its provenance.

## Hardware evidence: partial bring-up

The RT-Spark is connected over ST-Link/COM7 and the 2026-12-07 bring-up log is linked above. The board/LCD/LED-matrix photo is `hardware/rtspark-bringup-2026-12-07.jpg`; final UI stills are `hardware/lcd-stable-2026-12-08.jpg`, `hardware/lcd-normal-2026-12-08.jpg`, `hardware/lcd-rough-2026-12-08.jpg`, `hardware/lcd-diagnostics-2026-12-08.jpg`, and the SERVICE page photo is `hardware/lcd-service-2026-12-08.jpg`. The final board-only demonstration is `hardware/ParcelSense_Lab4_Final.mp4` (1:33, 1080p, closing on a 16 s network-disabled beat); the 10-second live service paging clip is `hardware/ParcelSense_Service_Demo_2026-12-08.mp4`. The offline evidence reel is `hardware/ParcelSense_Offline_Demo_2026-12-09.mp4` (6:05: a single unbroken 5:05 power-bank run plus two clips labelled supplementary); that 5:05 take is `hardware/ParcelSense_Offline_PowerBank5min_2026-12-09.mp4`, and the shorter 3:03 take with the clearer board framing is `hardware/ParcelSense_Offline_PowerBank_2026-12-08.mp4`. Supplementary clips are `hardware/ParcelSense_Handling_Demo_2026-12-08.mp4`, `hardware/ParcelSense_Network_Context_2026-12-08.mp4`, and the raw setup demo `hardware/ParcelSense_Lab4_RawDemo_2026-12-08.mp4` (91 s; board states plus VS Code, not a network-disconnection proof). The older network-context clip shows the laptop network flyout, but its Wi-Fi tile is too dark to read and it is **not** counted as proof. Network-disabled proof is the power-bank take: one unbroken 3:03 run with no host link, the laptop tile reading `Not connected` at 00:07, and the product still classifying. The submitted video link is [Google Drive](https://drive.google.com/file/d/1J2FPO4_jdiAPnfSGyFPWPAuomBDXNxMF/view?usp=sharing). The main and service clips preserve the original footage timing and show the LCD states, diagnostics, controls, buzzer, and button actions. Service-mode probes are recorded in `logs/service-diagnostics-2026-12-08.txt`. Still pending:

- Board revision/serial confirmation; the silkscreen photo shows **RT-Spark 星火①号 / Spark-1**, and no revision marking is visible.
- Dated final UI photos; the demonstration video, UI stills, and SERVICE page photo cover the live LCD/button/buzzer actions.
- RW007 RF operation, ES8388 audio playback/capture, microSD media read/write, and RTC long-term accuracy. Service mode reports RW007 `PRIOR`, ES8388 `READY`, RTC `READY`, flash `READY`, and SD `NO CARD`.
- Board-generated labeled CSV and capture metadata are recorded in `../docs/DATA_MANIFEST.md`; raw CSVs remain Git-ignored.
- Held-out real-trial evaluation and error analysis are in `../ml/models/real/README.md`.
- On-target model output, 50 inference timing observations, runtime heap/stack, the 900 s offline soak, restart/recovery, and the independent 20-per-state validation (58/60) are recorded. The external video upload link remains pending.

Use the [board-arrival checklist](../docs/BOARD_ARRIVAL_CHECKLIST.md) and [capture protocol](../ml/data/CAPTURE_PROTOCOL.md) to collect the missing evidence. Store participant-safe data only after privacy review; raw recordings remain ignored by Git by default.
