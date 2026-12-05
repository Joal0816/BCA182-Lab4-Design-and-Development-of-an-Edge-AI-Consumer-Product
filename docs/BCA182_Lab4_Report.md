# Laboratory Activity 4 — ParcelSense AI

**Course:** BCA 182 Embedded Systems Programming  
**Platform:** RT-Thread RT-Spark, STM32F407ZGT6  
**Firmware:** STM32Cube HAL + FreeRTOS + PlatformIO

> The official Laboratory Activity 4 PDF is not present in this workspace or the
> reference repository. This report follows `docs/REQUIREMENTS.md` and the
> reference `LAB_4_Appliance_Monitor/docs/design.md`; obtain the official sheet
> before final submission.

## 1. Product concept

ParcelSense AI is an offline package-handling monitor. It classifies motion
windows into **Stable**, **Normal Handling**, and **Rough Handling**, reports the
state locally, and records evaluation data. The prediction path is local and
does not require a network.

## 2. Architecture

The firmware foundation runs four FreeRTOS tasks:

| Task | Priority | Responsibility |
|---|---:|---|
| SensorTask | 3 | Emits liveness heartbeats; physical sensor driver is pending |
| InferenceTask | 2 | Placeholder result until a verified sensor source and model exist |
| FeedbackTask | 2 | Consumes results and records bounded diagnostics |
| DiagnosticTask | 1 | Heap/stack high-water, module registry, RAM log |

Two one-slot overwrite queues carry heartbeats and results. A task notification
wakes diagnostics. The HAL 1 ms tick is on TIM6; FreeRTOS owns SysTick. The
current clock is the MCU-only 16 MHz HSI profile; the board clock is unverified.

## 3. ML pipeline

- CSV schema and capture protocol: `ml/data/SCHEMA.md`, `ml/data/CAPTURE_PROTOCOL.md`.
- 24 motion features shared by Python and C; host parity tests pass.
- Pipeline validates rows, breaks windows at invalid samples, splits by
  session/trial, enforces 30 training / 10 held-out windows per class, compares
  a median threshold baseline with a depth-3 tree, and exports C/JSON.
- The checked-in model and report are explicitly **SYNTHETIC_TEST_ONLY**:
  `ml/models/synthetic/`, `docs/SYNTHETIC_ONLY_REPORT.md`.
- No real board dataset, real held-out metrics, or target inference exists yet.

## 4. Software verification

| Check | Result |
|---|---|
| `pio run` | PASS; 9,972 B flash, 25,640 B RAM |
| `SANITIZERS= bash tools/test_host.sh` | PASS; feature/classifier/sensor/log checks |
| `python -m unittest discover -s tests/ml -v` | PASS; 5/5 |
| `python -m unittest discover -s backend/tests -v` | PASS; 7/7 |
| `cd frontend && npm run typecheck` | PASS |
| `cd frontend && npm test` | PASS; 14/14 |
| `cd frontend && npm run build` | PASS; service worker generated |
| `python tools/check_docs.py` | PASS; 72 links |

Windows host tests use `SANITIZERS=` because the portable MinGW toolchain does
not ship ASan/UBSan; CI keeps the sanitizer build.

## 5. Hardware gates

The following remain **PENDING** until the RT-Spark is available:

1. Board revision, installed modules, pinout, clock, debugger, and upload.
2. Physical ICM20608, AHT10, AP3216C, ST7789, LED/buzzer/button, and UART drivers.
3. Board-generated labeled data: at least 30 training and 10 held-out windows
   per class, split by session/trial.
4. Real-data baseline/model comparison with confusion matrix and per-class
   precision/recall/macro-F1.
5. Task-connected on-device inference with local feedback.
6. At least 50 inference timing samples, median/p95, sampling-to-response
   latency, runtime heap, and stack high-water marks.
7. 15-minute continuous run, 5-minute offline run, and sensor/data fault tests.
8. Live demonstration and final evidence photos/video.

## 6. Safety and privacy

The project senses motion and optional ambient context only. It makes no
medical, safety, or package-integrity guarantee. Synthetic fixtures are labeled
and are not presented as board data. Raw participant or package data must stay
out of Git unless reviewed.

## 7. Attribution

See `docs/ATTRIBUTION.md` and the repository README. The firmware uses
STM32CubeF4 HAL, FreeRTOS, and a local PWA; the ML pipeline is original Python
and C code with synthetic fixtures.
