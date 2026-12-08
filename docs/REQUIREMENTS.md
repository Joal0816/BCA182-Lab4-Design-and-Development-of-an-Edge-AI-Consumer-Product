# Requirements and evidence matrix

This matrix turns the BCA182 Laboratory Activity No. 4 project goals into observable deliverables. Every hardware result remains **PENDING** until it is collected and recorded. Phase 1 defined the plan; Phase 2 added and compiled a hardware-independent firmware foundation.

The repository now also includes a reproducible synthetic-only dataset/model demonstration. It is deliberately kept separate from hardware evidence and does not satisfy requirements for board-collected data, target inference, or a live RT-Spark prototype. See [the synthetic-only report](SYNTHETIC_ONLY_REPORT.md).

| Requirement | Measurable deliverable | Evidence location / acceptance |
|---|---|---|
| Offline package-handling classification | Three output labels: Stable, Normal Handling, Rough Handling; prediction path works without network access | **PASS:** real model on target; 15-minute continuous offline soak (450 inferences, zero faults, no resets); 5:05 unbroken power-bank video take with no host link; independent 20-per-state validation 58/60 (macro-F1 0.967). |
| Target and required stack | Verified RT-Spark revision / STM32F407ZGT6 setup; PlatformIO `ststm32`, `stm32cube`; STM32Cube HAL/LL; explicit FreeRTOS integration | **Verified:** 168 MHz HSE/PLL, upload, boot log; `pio run` 65,580 B Flash / 61,236 B RAM. |
| Independent concurrent work | At least three FreeRTOS tasks with documented responsibility and scheduling/communication | **Five tasks** (Inference, Board, Capture, Feedback, Diagnostic) with queue/notification diagnostics. |
| Actual data collection | Board-generated labeled recordings across all three classes; schema includes session/trial, timestamps, acceleration XYZ, angular velocity XYZ, context readings where available, and label | **150 windows** (120 train/30 held out); see `docs/DATA_MANIFEST.md`; raw CSVs ignored. |
| Dataset sufficiency and leakage control | At least 30 training and 10 held-out windows per class, split by session/trial; record exclusions and class balance | **PASS:** 40 train / 10 test per class; S02 held out; six recaptures documented. |
| Sensor/module diagnostics | Each physically present and supported sensor/UI module receives a repeatable detection/self-test with pass/fail/fault result; absent hardware is reported | ICM20608/AP3216C/AHT21/display/LED matrix verified; service mode: ES8388 READY, RTC READY, W25Q64 READY (EF/40/17), microSD NO CARD, RW007 PRIOR; buzzer/buttons shown in video. |
| Baseline comparison | Compare a documented threshold baseline with one or more compact trained classifiers using held-out real trials | **PASS:** baseline macro-F1 0.967; raw tree 0.933; deployed tree + Normal/Rough guard 0.967; confusion/error analysis in model card. |
| Independent validation | At least 20 additional trials per state after model installation, observed vs predicted, not used for training/tuning | **PASS:** 58/60 (96.7%), macro-F1 0.967; Stable 19/20, Normal 19/20, Rough 20/20; two Rough over-calls retained. Recorded before the Normal/Rough guard; no tree weights were retrained. |
| Offline embedded inference | Portable preprocessing/model callback composition accepts validated motion windows; an evaluated model and fixed preprocessing run on target with validated inputs and no network dependency | **PASS:** real tree installed; on-device `status=0`; 15-minute offline soak captured. |
| Latency | At least 50 on-board inference timing observations; report median and p95 plus sampling-to-response latency | **PASS:** 50 samples, median 7.326 ms, p95 7.351 ms; result 15 ms; UI ≤100 ms. |
| Memory | Report compiled Flash and RAM sections, FreeRTOS heap use, and task stack high-water marks; distinguish link-time from runtime values | **PASS:** 65,580 B Flash / 61,236 B RAM; runtime heap min 12,280 B; task stacks logged. |
| Reliability / fault handling | At least 15-minute continuous run and controlled sensor/data fault test; document recovery and observed behavior | **PASS (restart):** 900 s soak, no resets/faults; restart recovery and invalid-command rejection passed. Physical sensor-fault injection remains host-tested/pending for the demo. |
| Submission evidence | Reproducible build steps, test plan/results, logs, screenshots/photos only when captured, limitations, and evidence manifest | Data/model/validation/timing/soak/service-mode evidence present; live demo and UI stills captured; board revision photo and external video link pending. |

## Phase 1 and Phase 2 acceptance

- Required folder layout and named documents are present.
- Architecture, six phases, measurable deliverables, limitations, and next steps are documented.
- Every onboard component is marked **UNVERIFIED** in the inventory.
- Git status and local Markdown links are checked; Phase 1 and Phase 2 changes are committed if identity is available.
- Phase 2 source contains four FreeRTOS tasks, two bounded queues, task notifications, the ARM_CM4F port, and heap_4; `pio run` links the image.
- Host tests cover invalid/unavailable classification output and bounded logging. No hardware behavior is accepted from a host test or cross-compile.
- Flash/RAM evidence distinguishes PlatformIO's report, ELF sections and runtime measurements. FreeRTOS heap and stack high-water values remain runtime-only diagnostics.

## Phase 3 software deliverables

- Typed callback interfaces describe IMU, AP3216C light/proximity, AHT10 environment, display, indicators, buzzer, and buttons without assigning a bus or pin.
- Samples include timestamp, units, validity, and status. Read wrappers clear outputs and propagate transport and invalid-data errors.
- The runtime module registry begins with all candidate components **UNVERIFIED** and cannot probe them until presence is established. Probe outcomes distinguish ready, absent, unprobed, and fault.
- Host-only fixtures are under `tests/support/`; none are linked into the PlatformIO target. Host checks cover invalid readings, unavailable drivers, unknown inventory, and injected probe faults.
- Physical component presence, module self-tests, bus/pin mapping, sensor-fault recovery, and usefulness of the secondary context modality remain **PENDING** until board inspection and bring-up.

## Phase 4 software deliverables

- `ml/data/SCHEMA.md` defines the CSV fields, units, labels, and invalid-row behavior; `ml/data/CAPTURE_PROTOCOL.md` records a draft safe procedure at an initial 50 Hz / 2-second window target, pending hardware and instructor verification.
- `ml/scripts/pipeline.py` validates rows, breaks windows at invalid samples, records exclusions, extracts 24 motion features, splits by session/trial, enforces 30 train and 10 held-out windows per class, compares a median-based threshold baseline with a bounded depth-3 tree, reports confusion/per-class precision/recall/macro-F1, and exports compact C plus JSON metadata.
- `python3 -m unittest discover -s tests/ml -v` creates temporary `SYNTHETIC_TEST_ONLY` fixtures and checks window segmentation, group separation, artifact generation, and Python/C prediction parity. These test fixtures do not count as a dataset or performance evidence. The separate retained synthetic-only demonstration dataset and model are documented in [the synthetic-only report](SYNTHETIC_ONLY_REPORT.md); their metrics also do not count as real-data evidence.
- Board-generated data, real held-out results, approved operational label definitions, verified sampling rate, and any useful context-sensor contribution remain **PENDING** until the RT-Spark and installed sensors are available.

## Phase 5 software deliverables

- `firmware/src/features.c` implements the ordered 24-feature ABI from validated motion windows, including centered population standard deviation, RMS, magnitude features, and timestamp-aware jerk.
- `firmware/src/inference.c` composes the feature extractor with the validated model callback boundary; failures preserve `UI_STATE_UNAVAILABLE`.
- Host tests cover the feature formulas, uint32 timestamp wrap, invalid samples, feature ordering/value parity with Python, and callback-to-class mapping. Fixtures are synthetic and are not linked as a production model.
- Actual sensor-window acquisition, a selected real-data model, task connection, local hardware feedback, measured execution time, and runtime memory remain **PENDING** until board and real-data gates are satisfied.

## Phase 6 software/documentation deliverables

- `docs/TEST_PLAN.md`, `docs/DEMO_SCRIPT.md`, `docs/REPORT_OUTLINE.md`, `docs/PROJECT_RATIONALE.md`, `docs/ATTRIBUTION.md`, and `evidence/README.md` provide the software handoff and evidence boundaries.
- `tools/check_docs.py` checks relative Markdown file links and runs in CI. It does not validate external URLs or replace review of technical claims.
- The documentation link job is included in CI and blocks production deployment if it fails. Verify the current revision's release job after publishing; board-only acceptance remains pending.
