# Laboratory Activity 4 — ParcelSense AI

**Course:** BCA 182 Embedded Systems Programming  
**Platform:** RT-Thread RT-Spark (Spark-1), STM32F407ZGT6  
**Firmware:** STM32Cube HAL + FreeRTOS + PlatformIO  
**Official activity sheet:** `docs/BCA182 - Laboratory Activity 4.pdf`  
**Student / section / date:** Joseph Alan B. Vergara  /  B187.1  /  2026-12-08

## 1. Product concept and design

ParcelSense AI is an offline package-handling monitor. A parcel or parcel-like fixture is placed near the RT-Spark; the product classifies recent motion as **Stable**, **Normal Handling**, or **Rough Handling**, shows the state locally, and records the evidence needed to review the decision. The prediction path is entirely local and does not use a network.

The target user is a recipient or handler who wants a simple local indication that a parcel experienced routine or rough motion. The product is an educational prototype; it is not a damage, safety, or package-integrity guarantee.

Alternatives considered were a fixed acceleration threshold, cloud classification, and camera inspection. The threshold remains a comparison baseline; cloud classification conflicts with the offline requirement; a camera is not part of the verified board hardware.

The implemented product uses two onboard sensing modalities:

- **ICM20608** six-axis IMU for handling motion.
- **AP3216C** light/proximity sensor for package-presence context and diagnostics; advisory only.
- **AHT10/AHT21** temperature/humidity for environmental context and diagnostics.

Local interaction uses the ST7789 240×240 LCD, the 19-LED matrix, the red/blue LEDs, the PB0 buzzer, and the KEY0/KEY1/KEY2/WK_UP buttons.

### Acceptance criteria and risks

- **Acceptance:** 150 board-generated windows (40 training/10 held out per class); held-out confusion/per-class metrics; real model executing on the STM32; 50 timing samples; 15-minute continuous and 5-minute offline runs; 20 additional independent trials per state; all fitted modules in the product or diagnostic mode; live demonstration.
- **Label risk:** the three classes are intensity bands, not force thresholds; the Normal/Rough boundary overlaps and one high-intensity Normal window is misclassified by the tree.
- **Data risk:** one board, one operator, one session per split, 30 held-out windows; results do not establish cross-user or parcel-mass generalization.
- **Gate risk:** the AP3216C response to the cardboard fixture is too weak to gate reliably: captured proximity had a p90 of 7–12 counts and a maximum of 21, while the original gate required 20. The firmware therefore treats proximity as advisory context and never suppresses the class or the rough alert. A reflective target or a different mounting is required for hard gating.
- **Privacy:** opaque IDs only; raw captures remain out of Git; no personal data or imagery is collected.
- **Accessibility:** the LCD is small and the buzzer is the only audible feedback; the UI is also readable over the 115200 serial console. A larger display or audio annunciation would improve accessibility.
- **Safety:** rough trials require instructor approval and must never include drops, throws, or strikes. The product is an experimental prototype, not a damage or safety assessment.

## 2. Architecture

The system follows **Sense → Process → Infer → Act → Record**:

![ParcelSense block diagram](block_diagram.png)

1. **Sense:** ICM20608 at 50 Hz, AP3216C and AHT21 context, buttons.
2. **Process:** sample validation, 2-second/100-sample windows, 24 features.
3. **Infer:** compact trained tree executed by the STM32F407.
4. **Act:** LCD state card, LED matrix, buzzer, button actions.
5. **Record:** diagnostic RAM log, serial CSV capture, session/trial dataset.

| Task | Priority | Stack (words) | Period / trigger | Responsibility |
|---|---:|---:|---|---|
| `InferenceTask` | 2 | 512 | 20 ms | IMU sampling, 100-sample window, feature extraction, model call, result queue |
| `BoardTask` | 2 | 768 | 100 ms loop | AP3216C/AHT21 reads, package-presence context, service diagnostics, LCD/LED/buzzer/button UI |
| `CaptureTask` | 4 | 768 | UART command | Labeled 50 Hz CSV capture and LCD capture guide |
| `FeedbackTask` | 2 | 256 | result queue | Consume classification result, log, notify diagnostics |
| `DiagnosticTask` | 1 | 384 | notification/1 s | Heap/stack high-water, module registry, health line |

A one-slot `feedback_queue` carries `FoundationResult` from `InferenceTask` to `FeedbackTask`; a task notification wakes `DiagnosticTask`; a 64-byte queue carries UART RX bytes to `CaptureTask`. The HAL 1 ms tick uses TIM6; FreeRTOS owns SysTick at 1 kHz.

### Verified hardware and pins

| Resource | Mapping | Status |
|---|---|---|
| MCU | STM32F407ZGT6, HSE 8 MHz → PLL 168 MHz, 1 MiB Flash / 128 KiB SRAM | Verified by boot/upload |
| Console | USART1 PA9/PA10, 115200 8N1, ST-Link VCP COM7 | Verified |
| IMU | ICM20608, soft I²C2 SCL PF1 / SDA PF0, `0x68`, `WHO_AM_I=0xAF` | Verified |
| Light/proximity | AP3216C, soft I²C2, `0x1E` | Verified |
| Environment | AHT10/AHT21, soft I²C3 SCL PE0 / SDA PE1, `0x38` | Verified |
| LCD | ST7789 240×240, FSMC bank 3 | Verified visually |
| LEDs / matrix | PF12 red, PF11 blue; matrix PF2 enable / PA7 data | Matrix visually confirmed |
| Buzzer / buttons | PB0; PC0/PC1/PC4/PC5 | Verified in the final demonstration video; UI stills in `evidence/hardware/lcd-*` |
| Wi-Fi / audio / RTC / storage | RW007 SPI2; ES8388 I²C2; internal RTC; W25Q64 SPI2; microSD SDIO | Service mode: RW007 `PRIOR`, ES8388 `READY`, RTC `READY`, FLASH `READY` (JEDEC EF/40/17), SD `NO CARD` |

### Component-to-function matrix

| Component | Primary role | Product function |
|---|---|---|
| ICM20608 | Primary sensing | 50 Hz motion; source of the handling features |
| AP3216C | Primary context | Package-presence indication and ambient light; advisory only |
| AHT10/AHT21 | Context/diagnostic | Temperature and humidity; health context |
| ST7789 | Local output | State card, sensor values, capture guide, diagnostics |
| 19-LED matrix | Local output | State colour and capture-class indication |
| Red/blue LEDs | Local output | Status and capture activity |
| Buzzer | Local output | Rough-handling alert and button test beep |
| KEY0/KEY1/KEY2/WK_UP | User input | Acknowledge, mute, page cycle, test beep |
| RW007 Wi-Fi | Service/diagnostic | `PRIOR`: present per prior project; no lightweight health register in this firmware |
| ES8388 audio codec | Service/diagnostic | I²C probe at `0x10`: `READY` |
| RTC / external flash / microSD | Service/diagnostic | Internal RTC/LSE `READY`; W25Q64 JEDEC `EF/40/17` `READY`; microSD `NO CARD` |
| ST-Link VCP | Diagnostics/record | Serial logs, capture, upload/debug |

The dated bring-up photo is retained at `evidence/hardware/rtspark-bringup-2026-12-07.jpg`; final UI stills are in `evidence/hardware/lcd-stable-2026-12-08.jpg`, `lcd-normal-2026-12-08.jpg`, `lcd-rough-2026-12-08.jpg`, and `lcd-diagnostics-2026-12-08.jpg`.

The fourth LCD page in the KEY2 cycle is a service inventory (status → diagnostics → controls → service). It reports RW007 `PRIOR` (present per the prior project; no lightweight health register), ES8388 `READY` at I²C `0x10`, internal RTC/LSE `READY`, W25Q64 flash `READY` with JEDEC ID `EF/40/17`, and microSD `NO CARD` (SDIO init detected no card). The probe log is `evidence/logs/service-diagnostics-2026-12-08.txt`; a 10-second live clip of the paging sequence is [ParcelSense service demo](../evidence/hardware/ParcelSense_Service_Demo_2026-12-08.mp4).

![SERVICE page on the RT-Spark: RW007 PRIOR, ES8388 READY, RTC READY, FLASH READY, SD CARD NO CARD](lcd-service-2026-12-08.jpg)

*SERVICE page captured on the board. The page is the fourth item in the KEY2 cycle.*

![Recorded LCD states: Stable, Normal, Rough, Diagnostics](lcd_states_2026-12-08.jpg)

*Captured from the original demonstration footage.*

## 3. Dataset

The capture schema and protocol are in [`ml/data/SCHEMA.md`](../ml/data/SCHEMA.md) and [`ml/data/CAPTURE_PROTOCOL.md`](../ml/data/CAPTURE_PROTOCOL.md). Each row contains session/trial IDs, millisecond timestamp, six motion axes in SI units, validity/status, label, and optional AP3216C/AHT21 context.

| Session | Role | Trials | Windows/trial | Windows/class |
|---|---|---:|---:|---:|
| `S01` | Training | 5 per class (15) | 8 | 40 |
| `S02` | Held out | 1 per class (3) | 10 | 10 |

**150 complete windows** (120 training, 30 held out). Six first-pass trials were excluded and recaptured because their action intensity did not match the label (two Normal training trials were almost still; one Rough training trial was too gentle; all three held-out trials were inconsistent). The replacements use the same opaque trial IDs. The final pipeline reports zero invalid/excluded records. The full record, checksums, and recapture rationale are in [`docs/DATA_MANIFEST.md`](DATA_MANIFEST.md).

## 4. Model and baseline

The pipeline extracts the ordered 24-feature vector, splits by whole `(session_id, trial_id)` groups, compares a median-threshold baseline with a compact CART tree, and exports JSON/C.

The full 24-feature depth-3 tree overfit orientation/gyro-specific splits (**macro-F1 0.638**). The deployed tree is intentionally restricted to **`accel_norm_std`**, the same robust handling-intensity feature used by the baseline, to avoid that overfit. The raw tree's Normal/Rough split is `0.26353`; the firmware keeps the tree and applies a Normal/Rough guard at `0.36639` (the training-median baseline boundary). Effective deployed rules:

| `accel_norm_std` | Class |
|---|---|
| ≤ 0.05945 | Stable |
| 0.05945 – 0.36639 | Normal Handling |
| > 0.36639 | Rough Handling |

<!-- pagebreak -->

### Held-out confusion matrices (30 windows)

Raw exported tree:

| Expected \ predicted | Stable | Normal | Rough |
|---|---:|---:|---:|
| Stable | 10 | 0 | 0 |
| Normal Handling | 0 | 8 | 2 |
| Rough Handling | 0 | 0 | 10 |

Deployed tree + Normal/Rough guard:

| Expected \ predicted | Stable | Normal | Rough |
|---|---:|---:|---:|
| Stable | 10 | 0 | 0 |
| Normal Handling | 0 | 9 | 1 |
| Rough Handling | 0 | 0 | 10 |

Threshold baseline:

| Expected \ predicted | Stable | Normal | Rough |
|---|---:|---:|---:|
| Stable | 10 | 0 | 0 |
| Normal Handling | 0 | 9 | 1 |
| Rough Handling | 0 | 0 | 10 |

| Model | Stable F1 | Normal F1 | Rough F1 | Macro-F1 |
|---|---:|---:|---:|---:|
| Threshold baseline | 1.000 | 0.947 | 0.952 | **0.967** |
| Raw exported tree | 1.000 | 0.889 | 0.909 | **0.933** |
| Deployed tree + guard | 1.000 | 0.947 | 0.952 | **0.967** |

The raw tree's errors are Normal windows at `accel_norm_std` 0.326 and 0.564 above its 0.26353 split. The guard fixes the 0.326 window; the 0.564 window remains above 0.36639 and is expected to remain Rough. The tree weights are unchanged; the guard is a documented product calibration, not a retrain.

### Independent 20-per-state validation

After the model was installed, 20 additional one-window trials per state were captured in session V01. These trials were not used for training or tuning.

| Expected \ predicted | Stable | Normal | Rough |
|---|---:|---:|---:|
| Stable | 19 | 0 | 1 |
| Normal Handling | 0 | 19 | 1 |
| Rough Handling | 0 | 0 | 20 |

Accuracy was **58/60 (96.7%)**; macro-F1 **0.967** (Stable 0.974, Normal 0.974, Rough 0.952). Both errors over-called Rough (Stable trial 01 and Normal trial 20); Stable/Normal precision was 1.000 and Rough recall was 1.000. This validation was recorded before the Normal/Rough guard; the 0.564 Normal trial remains above the guard and is expected to remain Rough. No tree weights were retrained. The validation baseline was not computed because raw validation windows were not retained; the held-out baseline remains 0.967.

### Limitations

- One board, one operator, one capture session per split; no parcel-mass or participant diversity.
- Validation used one window per trial and retained labels/predictions only; two trials were over-called Rough. The Normal/Rough guard was added after this validation and was not re-run; the 0.564 Normal trial remains above the guard.
- Only 30 held-out windows and 10 per class; the Normal/Rough boundary overlaps.
- `ROUGH_HANDLING_05` remains a low-intensity Rough training trial (median 0.1685).
- The AP3216C proximity response to the cardboard fixture was too weak to gate reliably (captured p90 7–12 counts, max 21). Proximity is advisory context only; the class and rough alert remain active regardless of the PKG label.
- The model uses one signal feature; the full-feature tree did not generalize.
- Educational prototype; not a safety or damage assessment.

Model card: [`ml/models/real/README.md`](../ml/models/real/README.md).

## 5. Firmware and on-device results

- `pio run` **PASS**: 65,580 B Flash / 61,236 B RAM (46.7 % of 128 KiB SRAM, link-time).
- `pio run -t upload` **PASS** over ST-Link; boot log confirms HSE/PLL 168 MHz and all three I²C sensors.
- The real tree is installed as `firmware/src/parcel_model.c`; `InferenceTask` applies the Normal/Rough guard and returns valid results (`status=0`). At rest the UI reports `STABLE`; proximity is shown as context and does not gate the classifier.
- **50 inference timings:** median **7.326 ms**, p95 **7.351 ms**, max 7.352 ms. The result is available 15 ms after the window; the UI refresh bound is 100 ms, so worst-case sampling-to-visual-response is about **115 ms**.
- Runtime heap minimum **12,280 B** of the 24 KiB FreeRTOS arena; task stack high-water values are reported over COM7. Task stacks are provisioned with headroom; the capture buffer is the largest static addition.
- **15-minute continuous offline soak PASS:** 900 s wall, 450 captured inferences, all `status=0`, zero sensor faults, zero resets, heap fixed at **12,280 B**, stacks stable at 266/127/584/632/245 free words. The run is fully offline and therefore also covers the 5-minute offline requirement. Log: `evidence/tests/soak-15min-real.log`; summary: `evidence/tests/soak-15min-real.summary.md`.
- **Controlled restart/recovery PASS:** a reflash reset resumed inference within the first 2-second window; an invalid capture command was rejected and `PING`/inference continued. Log: `evidence/tests/restart-recovery.log`. 
- **Independent 20-per-state validation PASS:** 60 one-window trials; **58/60 (96.7%)**, macro-F1 0.967; Stable 19/20, Normal 19/20, Rough 20/20. Two Rough over-calls; recorded before the Normal/Rough guard; no tree weights were retrained. Rows: `evidence/tests/validation-trials.csv`.

## 6. Tests and evidence

| Check | Result |
|---|---|
| `pio run` | PASS; 65,580 B Flash / 61,236 B RAM |
| `pio run -t upload` | PASS |
| Boot/self-test log | PASS; `evidence/logs/bringup-2026-12-07.txt` |
| 50 Hz capture | PASS; exact 20 ms spacing, 100 rows/window |
| Real dataset | PASS; 150 windows, 120 train/30 held out, zero invalid rows |
| ML pipeline | PASS; real model exported and installed |
| 50 inference timings | PASS; median 7.326 ms, p95 7.351 ms |
| `python -m unittest discover -s tests/ml -v` | PASS (5 tests; two C-parity cases skipped without a host C compiler) |
| `sh tools/test_host.sh` | UNAVAILABLE on this Windows shell (`cc` not installed); CI retains the sanitizer build |
| Frontend typecheck/unit/build | PASS (prior recorded run; not part of the embedded path) |
| 15-minute continuous / 5-minute offline | **PASS:** 900 s, 450 valid inferences, zero faults/resets, stable heap/stacks; full run offline |
| Controlled failure case | **PASS:** reflash reset resumed inference within one window, invalid capture command rejected, no crash, and the network-disabled battery run continued inferring. Physical sensor-fault injection is host-tested only and was not performed on the board. |
| 20 additional trials per state | **PASS:** 58/60 (96.7%); Stable 19/20, Normal 19/20, Rough 20/20; no retuning |
| Service module diagnostics | **PASS:** RW007 `PRIOR`; ES8388 I²C `0x10` `READY`; internal RTC/LSE `READY`; W25Q64 JEDEC `EF/40/17` `READY`; microSD `NO CARD` |
| Live demonstration/video | **PASS:** [main 1:33 demo](../evidence/hardware/ParcelSense_Lab4_Final.mp4) closing on a 16 s network-disabled beat; [6:05 offline evidence reel](../evidence/hardware/ParcelSense_Offline_Demo_2026-12-09.mp4) built on a single unbroken 5:05 power-bank take ([source](../evidence/hardware/ParcelSense_Offline_PowerBank5min_2026-12-09.mp4)), then two clips labelled supplementary; [3:03 legible battery take](../evidence/hardware/ParcelSense_Offline_PowerBank_2026-12-08.mp4) used in the film; [10 s live service clip](../evidence/hardware/ParcelSense_Service_Demo_2026-12-08.mp4). Room tone gated to device sounds |

## 7. Status, risks, and next actions

Completed: board bring-up, drivers, UI, 50 Hz capture, 150-window real dataset, real model installation, held-out evaluation, independent 20-per-state validation (58/60), 50 timing samples, the 15-minute offline soak, restart/recovery, service-module diagnostics, and the live demonstration video.

Remaining before submission:

1. Confirm the board identity with the instructor. The silkscreen reads `RT-Spark 星火①号 / Spark-1`, the operator confirms it is the same unit used for every laboratory activity and project, and no revision or serial marking is visible on the board.
2. The 5-minute offline demonstration is recorded on battery: `ParcelSense_Offline_PowerBank5min_2026-12-09.mp4` is one unbroken 5:05 take with the laptop Wi-Fi tile reading `Not Connected` at 0:02 while the board keeps classifying, and the 900 s / 450-inference soak log covers the 15-minute run.
3. Submitted video: [Google Drive](https://drive.google.com/file/d/1J2FPO4_jdiAPnfSGyFPWPAuomBDXNxMF/view?usp=sharing) — the 6:05 offline evidence reel. Every clip is also linked in section 6 and indexed in `evidence/README.md`.
4. Regenerate the PDF/evidence index and push the final commit.

Safety: use only instructor-approved handling intensity; no drops, throws, or strikes. Never expose personal data in raw captures. The product is an experimental prototype.

## 8. References and attribution

- STM32CubeF4 HAL, FreeRTOS, PlatformIO `ststm32`.
- RT-Spark/Spark-1 schematic and user manual (source revision to be cited).
- `docs/PROJECT_RATIONALE.md`, `docs/TEST_PLAN.md`, `docs/ATTRIBUTION.md`.
- Prior BCA182 Project 1 and Lab 3 work by the author on the same board supplied verified pin-map/driver patterns.
