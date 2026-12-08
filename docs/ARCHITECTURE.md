# Planned architecture

The system is organized as **Sense → Process → Infer → Act → Record**. The board now runs the verified ICM20608/AP3216C/AHT21 drivers, ST7789/LED/buzzer/button UI, 50 Hz acquisition, the real-data tree, local feedback, and a service-mode inventory for ES8388, internal RTC, W25Q64 flash, microSD, and RW007 (prior-project status).

1. **Sense:** Acquire timestamped motion readings from the verified onboard IMU and optional verified context sensors. Attach units and validity/error status. Never assume a sensor, bus, or pin before inspection.
2. **Process:** Validate samples, handle missing/invalid values, form fixed-duration windows, and apply the same documented features and scaling used during model training.
3. **Infer:** Run a compact, exported classifier locally on the STM32F407. Emit Stable, Normal Handling, or Rough Handling with any confidence/quality metadata the selected model supports. Invalid input must not produce an unqualified classification.
4. **Act:** Present the state using verified onboard display/LED/buzzer components where available. Keep handling feedback local and avoid blocking acquisition.
5. **Record:** Capture diagnostics, labels, timings, faults, and experiment metadata for evaluation. Logging must not disrupt sampling or inference. Network access is not part of the prediction path.

## Planned scheduling

The firmware uses independently scheduled FreeRTOS responsibilities for acquisition, inference, feedback, and diagnostics. Queues and task notifications define ownership and data flow. The current task count and rates are provisional; priorities, stack sizes, interrupt priorities, and periods need measurement and board-specific review.

### Phase 2 implementation

`InferenceTask` samples the verified ICM20608 at 50 Hz, forms 100-sample (2 s) windows, extracts the 24 features, and calls the model callback. A one-slot overwrite queue passes each `FoundationResult` to `FeedbackTask`, which records a bounded event and notifies `DiagnosticTask`. `BoardTask` owns the AHT21/AP3216C context sensors and the ST7789/LED/buzzer/button UI. `CaptureTask` handles UART capture commands and labeled 50 Hz CSV trials. Diagnostics expose result count, inference timing, minimum FreeRTOS heap, task stack high-water marks, latest result, and a 32-record RAM log through debugger-visible state. USART1 PA9/PA10 is initialized at 115200 8N1 over the ST-Link VCP (COM7).

The GCC `ARM_CM4F` port owns SVC, PendSV, and SysTick. SysTick is the 1 kHz FreeRTOS tick. HAL's 1 ms tick uses internal TIM6 and `TIM6_DAC_IRQHandler`; this avoids HAL/RTOS SysTick ownership conflict. The bring-up firmware selects the 8 MHz HSE through the PLL at **168 MHz** (APB1 42 MHz, APB2 84 MHz), with an HSI 16 MHz fallback. FreeRTOS uses `heap_4` with a 24 KiB arena in main SRAM. Task stack high-water marks are measured on target and reported over COM7.

## Data and evaluation flow

Board capture produces trial/session-identified labeled records. Preprocessing splits data by trial/session to reduce leakage, compares a simple threshold baseline with compact candidates, and exports fixed preprocessing parameters with the chosen model. Host parity checks support model integration; final performance claims require held-out real board trials. Generated synthetic data is limited to clearly labeled software test/demo workflows and must never support real performance claims.

The optional Field Desk development API can generate a clearly synthetic CSV fixture and store user-selected reviewed copies locally for software integration work. It is not a board transport or part of the embedded prediction path; sensor capture, connectivity, and classifier performance are covered by the recorded bring-up and validation evidence, not by this optional API.

## Phase 3 interface boundary

`firmware/include/hardware/sensors.h` defines typed ICM20608, AP3216C, and AHT10 interfaces and samples. Timestamps are caller-supplied monotonic milliseconds; motion units are m/s² and rad/s, ambient light is lux, proximity is reported as device counts, and humidity is percent. Read wrappers clear outputs before calling an adapter, propagate transport errors, and reject invalid or non-finite readings. `board_sensors.c` now supplies the Spark-1 adapters over soft I²C2/soft I²C3 with separate bus mutexes; `soft_i2c.c` performs the physical transactions.

`hardware/ui.h` defines display, indicator, buzzer, and button callbacks. A future adapter maps `UiClassification` to the model's handling state; this phase does not perform that mapping or drive an output. `module_diagnostics.h` keeps an explicit presence state separate from diagnostic health. The registry now reflects the 2026-12-08 service probes (ES8388/RTC/W25Q64 `READY`, microSD `NO CARD`, RW007 `PRIOR`). The scheduler's diagnostic task records that state without probing hardware. Candidate probe failures are surfaced as faults and counters. The registry is single-writer state owned by `DiagnosticTask` after scheduler start; other task consumers need a serialized snapshot. A present module without a registered probe explicitly reports NOT_PROBED / NOT_INITIALIZED. Host fixtures live under `tests/support/` and are excluded from PlatformIO firmware compilation.

AP3216C ambient-light readings are a secondary context modality only. Their usefulness to handling classification must be demonstrated with labeled trials and a baseline comparison before inclusion in a model.

## Phase 4 host pipeline

`ml/scripts/pipeline.py` is an offline host tool that consumes the documented CSV schema. Invalid required samples become segment breaks; complete windows are featurized with 24 motion features. Training and held-out sets are grouped by `(session_id, trial_id)` so windows from one trial cannot leak across the split. A simple acceleration-norm-variability threshold is compared with a bounded depth-3 CART tree. The held-out report includes confusion matrix, per-class precision/recall/F1, and macro-F1. The compact tree is emitted as C with a fixed feature order recorded in JSON. No generated model is integrated into firmware in Phase 4.

Host smoke tests use temporary synthetic fixtures solely to check mechanics and C/Python parity. They are not evidence of sensor behavior or classification quality. Real board capture, held-out results, and label thresholds are recorded separately; AP3216C context remains advisory because its proximity response was too weak to gate the classifier.

## Host-testable feature and inference boundary

`firmware/include/motion_features.h` and `firmware/src/features.c` implement the same 24-value feature order and population-statistics formulas as `ml/scripts/pipeline.py`. They require a non-empty window of valid samples and strictly increasing uint32 millisecond timestamps (including supported wraparound). An invalid window or a feature that cannot be represented as a finite `float` returns an error and leaves the output zeroed.

`firmware/include/inference.h` and `firmware/src/inference.c` compose a motion window, the feature extractor, and `parcelsense_classify_features()`. The classifier rejects a missing callback, wrong feature count, null/non-finite input, and out-of-range model result; every failure keeps the output unavailable. Host parity tests compare all 24 feature values with the Python pipeline on temporary synthetic fixtures. A deterministic callback fixture checks only the interface and class-index mapping; it is not a trained model and does not claim class quality. `InferenceTask` now calls this composition on real 50 Hz windows. The exported real-data tree is installed as `firmware/src/parcel_model.c`; the weak `parcelsense_predict` stub remains only so a clean build still links without a model. On-device inference returns valid classes and the UI updates the state card.

## Constraints and limitations

- The board is physically verified as an **RT-Spark 星火①号 (Spark-1)** with STM32F407ZGT6; the official Spark-1 schematic `SCH_Spark-1_V1_0.pdf` Rev HW1.1 supplies the service-module pin map. No revision/serial marking is visible on the board.
- STM32F407ZG local linker evidence describes 1 MiB Flash, 128 KiB main SRAM, and 64 KiB CCM RAM. The PlatformIO SRAM limit is 128 KiB; this project leaves CCM unused. These capacities do not establish free application memory.
- The board runs at 168 MHz from the 8 MHz HSE; the MCU profile and linker script are locally validated by build/upload/boot evidence. No authoritative RT-Spark BSP manifest is used.
- Live motion/context readings, 50 Hz capture, inference timing, heap, and stack high-water marks are measured on target; real-data classification accuracy, class thresholds, 15-minute/offline/fault tests, and service module probes are recorded.
- Service mode reports RW007 `PRIOR` (present per prior project), ES8388 `READY` (I²C 0x10), internal RTC `READY` (LSE), W25Q64 `READY` (JEDEC EF/40/17), and microSD `NO CARD` (no card detected).
- Classification quality depends on safe, repeatable labeling and independent trials across realistic parcel masses, orientations, operators, and sessions.
- Offline prediction does not itself establish safety, tamper detection, or suitability for every parcel type.
