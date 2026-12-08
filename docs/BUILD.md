# Firmware build instructions

## Local software requirements

Use PlatformIO Core with the versions pinned in `platformio.ini`: `ststm32` 20.0.0, STM32CubeF4 1.28.3, and the ARM GCC 12.3.1 package. `pio run` resolves missing packages through PlatformIO; the Phase 2 build used packages already installed locally. No UART, upload, or board connection is needed for compilation. Host checks use `cc` plus AddressSanitizer and UndefinedBehaviorSanitizer.

### Arch Linux setup

Install the host tools from the Arch repositories, then use a Python virtual environment for PlatformIO so the system-managed Python installation is not modified:

```sh
sudo pacman -S --needed base-devel git python python-pip nodejs npm
python3 -m venv .venv
. .venv/bin/activate
python -m pip install platformio
pio --version
node --version
npm --version
```

Vite 8 requires Node.js 22.12 or newer. If the `nodejs` package on the machine is older, install a supported Node version with a user-level version manager before running the frontend. PlatformIO downloads the pinned embedded platform/toolchain packages on first build; allow network access for that step.

## Commands

From the repository root:

```sh
pio run
sh tools/test_host.sh
python3 -m unittest discover -s tests/ml -v
```

The build environment is `rtspark_f407zg_hsi`, using `platform = ststm32`, `framework = stm32cube`, the project board manifest, CubeF4 HAL/LL, and FreeRTOS `ARM_CM4F` plus `heap_4`. Firmware output is under `.pio/build/rtspark_f407zg_hsi/`. The linker map is `firmware.map` in that directory.

The local manifest sets STM32F407ZGT6, 16 MHz internal HSI, 1 MiB Flash, and 128 KiB main SRAM. These are MCU profile settings, not verified RT-Spark oscillator, clock, upload, or pin mappings. Do not upload until the board revision, programmer, and board-specific setup have been checked. A successful cross-build does not mean the program has run on the board.

## Phase 2 build record

Build command: `pio run` — **PASS**, using PlatformIO Core 6.2.0, `ststm32` 20.0.0, STM32CubeF4 1.28.3, and GNU Arm Embedded 12.3.1. Full output and exit status: `evidence/build/phase2-pio-run.log`.

PlatformIO reports 9,524 bytes Flash and 25,380 bytes RAM. The ELF section report shows 9,940 bytes in the raw binary, including the 392-byte interrupt vector and initialized sections; `.data` + `.bss` use 25,380 bytes. The linker also reserves 2,052 bytes for the initial process stack and zero C-library heap, putting static main SRAM use plus that reserve at 27,432 bytes. The 24 KiB FreeRTOS `heap_4` arena is included in `.bss`; its runtime free/minimum values and task stack high-water marks are **not available until execution**. CCM is unused.

The linker emits expected newlib syscall warnings (`_read`, `_write`, `_close`, `_lseek` are unimplemented) because this foundation has no console, plus an RWX load-segment warning from the inherited STM32 linker layout. The build has three CubeF4 `-Wextra` unused-parameter warnings. These warnings do not prevent the image from linking. Review memory sections and these warnings if adding console, bootloader, or MPU requirements.

Host command: `sh tools/test_host.sh` — **PASS**. Results: `evidence/tests/phase2-host-tests.log`. The current test also checks the host-testable classifier callback contract, including feature count, finite values, valid class mapping, invalid return codes, and unavailable fallback. The callback fixture is not a trained model. Tests do not exercise FreeRTOS scheduling or hardware.

## Phase 3 interface build

After adding the typed sensor interfaces and module registry, `pio run` passed again. PlatformIO reports 9,956 bytes Flash and 25,640 bytes RAM; the increase is limited to the software interface/diagnostic code and static registry. The exact output is in `evidence/build/phase3-pio-run.log`. Host tests now include validation and injected fault cases; see `evidence/tests/phase3-host-tests.log`. Both figures are link-time estimates, not on-board runtime measurements.

## Phase 4 host pipeline

See [ML pipeline guide](ML_PIPELINE.md) for the CSV schema, capture protocol, processing outputs, and evidence limits. The ML smoke test uses temporary synthetic fixtures. It requires Python 3 standard library and a host C compiler for the C parity case; the compiler-specific test is skipped if `cc` is unavailable. No real-data-trained product model or board dataset is committed. The explicitly labeled synthetic demonstration dataset and exports live under `ml/data/synthetic/` and `ml/models/synthetic/` and are not linked into the firmware.

## Classifier integration preparation

`firmware/src/classifier.c` validates the 24-feature model ABI emitted by the pipeline and maps valid model result indices to the three UI states. It rejects invalid inputs/results while keeping the output unavailable. `InferenceTask` does not call this adapter; no trained model is linked. The `pio run` smoke build on the current tree passed with 9,956 bytes Flash and 25,640 bytes RAM reported. A cross-language test checks that the firmware feature count matches the pipeline feature list. These checks validate interfaces only, not prediction quality, target execution, or runtime memory.

The portable `firmware/src/features.c` implementation computes the same 24 population-statistics features as the Python pipeline. `firmware/src/inference.c` composes sample-window validation, feature extraction, and the model callback into a host-testable path. Host parity tests compare each C feature to the Python implementation on temporary synthetic fixtures. These modules are compiled into the MCU image but are not called by `InferenceTask`: no verified sensor backend, real-data model, or board execution is available. Their presence establishes software parity only, not target accuracy or runtime cost.

Current clean compile after adding the portable feature/inference modules: `PLATFORMIO_CORE_DIR=/tmp/parcelsense-platformio pio run` — **PASS**, PlatformIO Core 6.2.0, `ststm32` 20.0.0, STM32CubeF4 1.28.3, ARM GCC 12.3.1; reports 9,976 bytes Flash and 25,640 bytes RAM. Full output: `../evidence/build/phase5-host-feature-pio-run.log`. The build retains the known CubeF4 unused-parameter and newlib syscall/RWX linker warnings recorded above. No upload or hardware test was performed.

## Real-model build (2026-12-07)

The final firmware includes the real-data tree (`firmware/src/parcel_model.c`), the proportional LCD fonts, the 24 KB capture buffer, and the five-task application.

- `pio run`: **PASS**; PlatformIO reports **65,580 bytes Flash / 61,236 bytes RAM** (46.7 % of 128 KiB SRAM, link-time).
- `pio run -t upload`: **PASS** over ST-Link; boot log reports HSE/PLL 168 MHz and all three I2C sensors ready.
- Runtime minimum free heap: **12,280 bytes** of the 24 KiB FreeRTOS arena.
- Task stack high-water values are printed by `DiagnosticTask` every 5 s; see `evidence/logs/bringup-2026-12-07.txt` and the timing/soak logs.
- The real model adds a negligible code/data footprint; the capture buffer and LCD fonts dominate the static increase.

## Troubleshooting

| Symptom | Cause | Fix |
|---|---|---|
| `pio run -t upload` reports the port is busy or times out | A serial monitor or `tools/capture_serial.py` still holds COM7 | Close the monitor and stop the capture script, then upload again; the port is exclusive on Windows |
| Upload succeeds but the board stays blank | The probe reset the MCU before the image committed, or BOOT0 is not at logic 0 | Press reset once; confirm BOOT0 is strapped to flash and not to the system bootloader |
| First build stalls for minutes | `.pio/` is gitignored, so the platform, toolchain, and CubeF4/FreeRTOS packages are fetched once | Allow network access for the first `pio run`; later builds reuse the cache |
| `sh tools/test_host.sh` fails with missing `cc` | It needs a host C compiler for the sanitizer build | Run it on Linux/CI; on Windows use `python -m unittest discover -s tests/ml -v` and the firmware host tests instead |
| `firmware/src/parcel_model.c` is stale | The model was retrained without re-running the installer | `python tools/install_model.py` then rebuild; the tree and the 24-feature order must come from the same `model.json` |
| Only `UNAVAILABLE` on the LCD after boot | One of the three I2C sensors did not answer during the self-test | Check the service page for the failing module; the classifier needs a valid window before it reports a class |
| `tools/render_report.py` cannot open a font | ReportLab expects the DejaVu fonts in `C:/Windows/Fonts` | Install DejaVu Sans/Mono or edit `FONT_DIR` at the top of the script |
| `tools/build_evidence_video.sh` fails on `alphamerge`/`drawbox` | ffmpeg older than 5 | Use ffmpeg 6+; the beat compositing relies on `alphamerge` and expression-driven `drawbox` |
