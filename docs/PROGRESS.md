# Progress

## Current status

**Phase 1 — Initialization: complete. Phase 2 — Firmware foundation: software build complete. Phase 3 — Sensor interfaces: software interfaces complete. Phase 4 — Host ML pipeline: software portion complete. Phase 5 — portable feature extraction and inference composition: software portion complete. Independent 20-per-state validation complete: 58/60 (96.7%), macro-F1 0.967.** The STM32F407ZGT6 MCU foundation compiles and links with PlatformIO, STM32CubeF4, and FreeRTOS, and the bring-up firmware runs on the connected RT-Spark. See the 2026-12-07 record below and [build instructions](BUILD.md).

**Phase 3 — Sensor interfaces: software portion complete; physical bring-up started.** Typed sensor/UI APIs and safe diagnostics are present; the board is now connected and the onboard I²C sensors, display, LED matrix, buzzer, and buttons have been initialized in firmware.

## 2026-12-07 hardware bring-up

The RT-Spark (STM32F407ZGT6) is connected over ST-Link (`VID:PID 0483:374B`) with its virtual COM port on **COM7**.

- **Clock and debug:** the firmware boots from the 8 MHz HSE through the PLL at **168 MHz**; FreeRTOS runs a 1 kHz tick. `pio run -t upload` programs and verifies the image over ST-Link.
- **Verified sensors:** ICM20608 at `0x68` (`WHO_AM_I=0xAF`), AP3216C at `0x1E`, and AHT10/AHT21 at `0x38` respond on the verified soft-I²C buses (PF1/PF0 and PE0/PE1). Live SI readings are recorded in `evidence/logs/bringup-2026-12-07.txt`; no sensor faults were observed.
- **Verified UI initialization:** ST7789 240×240 through FSMC bank 3, red/blue LEDs, 19-LED matrix, PB0 buzzer, and PC0/PC1/PC4/PC5 buttons initialize. The LCD and 19-LED matrix are visually confirmed in `evidence/hardware/rtspark-bringup-2026-12-07.jpg`; the final demonstration video shows the buzzer and button actions. Board revision/serial confirmation remains pending; no marking is visible.
- **Capture path:** `R,<session>,<trial>,<label>[,<windows>]` on COM7 records 50 Hz, 2-second windows, prints schema-conforming CSV, and validates 100 rows per window with exact 20 ms spacing. `tools/capture_serial.py` drives the guided train/test protocol.
- **Firmware architecture:** `InferenceTask` now samples the IMU at 50 Hz, forms 100-sample windows, and calls the existing feature/model boundary. The exported real model was subsequently linked; see the real dataset section below. `BoardTask` owns context sensors/UI, `CaptureTask` owns labeled capture, and `DiagnosticTask` reports heap/stack/module health.
- **Build:** `pio run` passes at **37,536 B Flash / 57,568 B RAM** (link-time). The 24 KB capture buffer accounts for most of the RAM increase.

At the bring-up gate, pending: board revision/marking photo, human display/button/buzzer confirmation, Wi-Fi/audio/RTC/storage diagnostics, the real labeled dataset, trained model, on-target timing, and reliability tests. These were completed later; the display/button/buzzer actions are in the video, the service modules are in the service page, and only the board revision/serial confirmation remains.

## 2026-12-07 real dataset and on-device model

- **Dataset:** 150 windows — `S01` has 15 training trials (5 per class × 8 windows = 120); `S02` has 3 held-out trials (1 per class × 10 windows = 30). Six first-pass trials were excluded and recaptured because their action intensity did not match the label; the final pipeline reports zero invalid records. See [the real-data manifest](DATA_MANIFEST.md).
- **Model:** a compact CART restricted to `accel_norm_std` (selected to avoid orientation/gyro overfitting) scores held-out **macro-F1 0.933** raw. The deployed firmware applies a Normal/Rough guard at `0.36639444` (the training-median baseline boundary), giving held-out **macro-F1 0.967** (Stable 10/10, Normal 9/10, Rough 10/10). The tree is installed as `firmware/src/parcel_model.c`; the guard is in `firmware/src/model_calibration.c`.
- **On-device:** the real model returns valid classes (`status=0`); at rest the UI reports `STABLE`. The AP3216C proximity reading is advisory context only: the fixture's captured response (p90 7–12 counts, max 21) was too weak for the original 20-count gate, so proximity does not suppress the class or the rough alert. Inference timing measured **7.326 ms median / 7.351 ms p95**, with the result available **15 ms** after the window; UI refresh is ≤100 ms. `pio run` reports **65,580 B Flash / 61,236 B RAM** (link-time).
- **Service-mode diagnostics PASS:** ES8388 I²C `0x10` `READY`; internal RTC/LSE `READY`; W25Q64 JEDEC `EF/40/17` `READY`; microSD `NO CARD` (no card detected); RW007 `PRIOR`. Log: `evidence/logs/service-diagnostics-2026-12-08.txt`; UI stills: `evidence/hardware/lcd-*`.
- **15-minute continuous offline soak PASS:** 900 s, 450 captured inferences, all `status=0`, zero sensor faults, no resets, heap fixed at 12,280 B, stacks stable; this also covers the 5-minute offline requirement. Log: `evidence/tests/soak-15min-real.log`; summary: `evidence/tests/soak-15min-real.summary.md`.
- **Controlled restart/recovery PASS:** a reflash reset resumed inference within the first window, an invalid capture command was rejected, and PING/PONG plus inference continued. Log: `evidence/tests/restart-recovery.log`.
- **Independent 20-per-state validation PASS:** 60 one-window trials; **58/60 (96.7%)**, macro-F1 0.967; Stable 19/20, Normal 19/20, Rough 20/20. Two Rough over-calls (Stable 01, Normal 20) retained. This run predates the Normal/Rough guard; no tree weights were retrained. Rows: `evidence/tests/validation-trials.csv`.
- **Offline video evidence recorded:** the main demo is 1:33 and closes on a 16 s network-disabled beat; `evidence/hardware/ParcelSense_Offline_Demo_2026-12-09.mp4` (6:05) is the evidence reel, opening with a single unbroken 5:05 power-bank take (`ParcelSense_Offline_PowerBank5min_2026-12-09.mp4`, laptop Wi-Fi tile reading `Not Connected`) and continuing through two clips labelled supplementary. The 3:03 legible battery take (`ParcelSense_Offline_PowerBank_2026-12-08.mp4`) is what the film embeds. Audio is gated to device sounds; room tone is muted.
- **Submitted:** [Google Drive video](https://drive.google.com/file/d/1J2FPO4_jdiAPnfSGyFPWPAuomBDXNxMF/view?usp=sharing) (6:05 offline evidence reel). **Still pending:** instructor sign-off on board identity (no printed revision or serial; the operator confirms the same unit used across all labs).
 The official Laboratory Activity 4 sheet is now in `docs/BCA182 - Laboratory Activity 4.pdf`; the report must be updated to match its rubric.

## Verified in this phase

- MCU manifest uses the locally available `ststm32` metadata for the F407ZG, startup/system files from installed STM32CubeF4, and a project linker script derived from the locally installed F407ZG linker script. No local RT-Spark schematic or board support package was found.
- HAL clock selection is internal 16 MHz HSI. HAL 1 ms tick is on TIM6; FreeRTOS 1 kHz tick is on SysTick. Cortex-M4F SVC/PendSV/SysTick handlers are owned by one FreeRTOS port.
- Four FreeRTOS tasks, two one-slot overwrite queues, a diagnostic task notification, and a 24 KiB `heap_4` arena compile and link.
- Host unit command `sh tools/test_host.sh`: **PASS**. It verifies unavailable task placeholders, the host-testable classifier adapter's label/error contract, and RAM log-buffer behavior.
- `pio run`: **PASS**. PlatformIO-reported usage is 9,524 bytes Flash and 25,380 bytes RAM. ELF/raw-bin and linker-reserved stack details are recorded in `docs/BUILD.md` and `evidence/build/`.
- Existing workflow file and Phase 1 project documents were preserved; Git history was retained.

## Phase 3 software evidence

- `sh tools/test_host.sh`: **PASS** with AddressSanitizer/UndefinedBehaviorSanitizer; checks valid and invalid samples, unbound drivers, bus fault propagation, verified/unverified/absent module states, and probe counters. Test fixtures are isolated in `tests/support/`.
- Runtime diagnostics retain all nine candidate modules as **UNVERIFIED** and do not call probe functions until presence is explicitly set. The diagnostic task updates this registry without accessing hardware.
- `pio run`: **PASS** after the final interface changes. PlatformIO reports 9,956 bytes Flash and 25,640 bytes RAM; output is in `evidence/build/phase3-pio-run.log`.

## Phase 4 software evidence

- `ml/data/SCHEMA.md` defines required motion/session/label fields and optional context fields; `ml/data/CAPTURE_PROTOCOL.md` specifies an initial 50 Hz / 2-second procedure, pending sensor and instructor verification.
- `ml/scripts/pipeline.py` implements validation, fault-aware windowing, 24 motion features, trial-group splitting with class minimums, threshold/tree comparison, held-out metrics, and C export.
- `python3 -m unittest discover -s tests/ml -v`: **PASS**, 4 tests. Temporary `SYNTHETIC_TEST_ONLY` fixtures exercise segment breaks, leakage-safe split, report artifacts, the shared 24-feature ABI count, and compiled C/Python parity. These test fixtures are distinct from the explicitly labeled synthetic-only demonstration dataset added later.
- `sh tools/test_host.sh`: **PASS** with AddressSanitizer/UndefinedBehaviorSanitizer, including the classifier-adapter fixture. `pio run`: **PASS** on the current tree; PlatformIO reports 9,956 bytes Flash and 25,640 bytes RAM. The adapter has no caller in firmware tasks, so no model is linked. These remain link-time estimates, not runtime measurements.
- Real board data, labeling definitions, model quality, and embedded performance are **PENDING**. Target-connected Phase 5 work has not started.

## Phase 5 software-only progress (2026-10-30)

- Added `firmware/src/features.c`, which computes the pipeline's ordered 24-feature vector from a valid timestamped motion window. Invalid samples, invalid timestamp order, and features outside finite `float` range return an error with a zeroed output.
- Added `firmware/src/inference.c`, a host-testable composition from samples through features to the existing model callback and three-state mapping. The FreeRTOS `InferenceTask` intentionally remains unavailable until a verified sensor source and real-data model exist.
- `sh tools/test_host.sh`: **PASS** with AddressSanitizer/UndefinedBehaviorSanitizer, including feature formulas, timestamp wrap, invalid windows, unavailable model handling, and inference callback mapping.
- `python3 -m unittest discover -s tests/ml -v`: **PASS**, 5 tests. The additional parity case compares every C feature with the Python pipeline on a temporary fixture explicitly marked synthetic. This is implementation parity only, not a performance result.
- Added the software test plan, report outline, demo script, project rationale, license/attribution status, and evidence manifest. Added Arch Linux setup guidance and a local Markdown-link checker to CI.
- `PLATFORMIO_CORE_DIR=/tmp/parcelsense-platformio pio run`: **PASS** after a clean build. PlatformIO reports 9,976 bytes Flash and 25,640 bytes RAM. The complete output is `evidence/build/phase5-host-feature-pio-run.log`; the MCU profile still does not establish RT-Spark compatibility or runtime use.
- `python3 -m unittest discover -s backend/tests -v`: **PASS**, 7 tests. Loopback permission was needed to start the isolated local API fixture; output is `evidence/tests/phase5-backend-tests.log`.
- Frontend `npm run typecheck`, `npm test`, and `npm run build`: **PASS**; 14 tests passed. Output is `evidence/tests/phase5-frontend-checks.log`.
- `npm run e2e:local-api`: **PASS** in Chromium. `npm run e2e:readiness`: **PASS** in Chromium and Firefox, including responsive checks and offline shell reload/navigation. Logs are in `evidence/tests/`.
- `python3 tools/check_docs.py`: **PASS**, 63 local Markdown file targets resolve. Output is `evidence/tests/phase5-doc-links.log`.

## Optional frontend/PWA workstream

- The initial ParcelSense Field Desk app is implemented in `frontend/`: local CSV review, browser storage/export, pipeline report review, install metadata, and an app-shell service worker. This companion does not change the embedded phase status or provide board connectivity.
- `cd frontend && npm test`: **PASS**, 14 tests. `npm run typecheck`: **PASS**. `npm run build`: **PASS**; production bundle, manifest, service worker, and security headers are generated.
- An opt-in loopback-only API in `backend/` supports generated synthetic demo CSVs and explicit storage/deletion of reviewed copies in local SQLite. `python3 -m unittest discover -s backend/tests -v`: **PASS**, 7 tests covering provenance, CSV validation, request limits, origin checks, persistence, and deletion. The deterministic 1,200-row demo uses the software-only synthetic signal pattern from pipeline fixtures; it is not board data or evaluation evidence. The API is not deployed to Cloudflare Pages.
- `cd frontend && npm run e2e:local-api`: **PASS** in headless Chromium. The repeatable check launches an isolated backend database and verifies synthetic sample → browser review/save → explicit API copy → backend deletion while retaining the browser copy. `PARCELSENSE_DEV_ORIGIN` supports this test's free Vite port while accepting only an exact loopback HTTP origin.
- `cd frontend && npm run e2e:readiness`: **PASS** in Chromium and Firefox. It checks named landmarks and controls, duplicate IDs, keyboard skip/navigation and heading focus in Chromium, responsive widths 1440/768/390/320 px without horizontal overflow in both engines, and production service-worker reload plus client navigation after stopping the preview server. It also confirms the production build hides development API controls.
- `cd frontend && npm run dev:local`: **PASS** smoke check. Starts the API and PWA together, selects a free loopback port when the default Vite port is busy, and stops only its child services on Ctrl+C. The standalone Vite dev and preview commands now bind to loopback too.
- An isolated Chromium smoke test used a temporary `SYNTHETIC_TEST_ONLY` CSV to verify review, IndexedDB save, reload/reopen, exact-value export, and deletion. The fixture and export were kept outside the repository; this is software workflow coverage, not board-generated data validation.
- The `parcelsense-ai` Cloudflare Pages Direct Upload project is live at `https://parcelsense-ai.pages.dev`. Hosted production HTTPS, security headers, manifest, service-worker cache, offline navigation, and no-external-resource behavior were verified in Chromium.
- The custom domain `parcelsense.joalvergs.tech` is live. Name.com authoritative DNS and public resolvers return the expected CNAME, Cloudflare Pages reports DNS and HTTP validation active, and HTTPS responds with HTTP 200. After clearing the test environment's cached NXDOMAIN, the system resolver and normal HTTPS request both succeed; custom-host offline navigation also passed in Chromium.
- Latest Pages production deployment serves commit `8f4a0ee` (deployment `f9cddb6d-22d9-40d9-8108-195c14240d1a`) on both production hosts. The new bundle/assets returned HTTP 200, and the custom-domain service worker passed an offline app-shell reload check. Details are in [PWA deployment](PWA_DEPLOYMENT.md).
- Muted-text contrast was improved and checked against light surfaces. Automated desktop checks cover Chromium and Firefox, while real screen-reader/mobile-device use, representative real captures, real storage-quota pressure, browser eviction, and Safari/mobile-browser coverage remain pending. The app-shell service worker and local API checks use synthetic data only.
- Deployment commands, DNS guidance, and current blockers are recorded in [PWA deployment](PWA_DEPLOYMENT.md).

## Pending

**Hardware-gated — requires the RT-Spark, matching schematic/pinout, and instructor-approved capture:**

- RT-Spark revision/serial marking remains unverified. Module population, bus/pin mapping, and physical diagnostic results are now recorded; the official Spark-1 schematic Rev HW1.1 supplies the service pin map.
- FreeRTOS runtime heap/stack, scheduler behavior, and inference timing are now observed on target (see below).
- Board dataset, real model, on-device inference, timing, soak, restart, independent validation, and service-mode diagnostics are complete. The demonstration video covers the human LCD/button/buzzer actions.
- Phase 6 independent validation, 15-minute continuous/5-minute offline soak, restart recovery, service diagnostics, and the demonstration video are complete. Board revision/serial confirmation, external video link, and the final PDF/evidence index remain pending.

**Software-only:**

- GitHub Actions CI/CD on `master` passed all five CI jobs and the production deployment; run `#41008312778` passed on commit `a8a1c70`, including the production-domain smoke check. No git tag or GitHub Release has been published; publishing one remains a submission decision.
- Mobile screen-reader, Safari/iOS, storage-pressure, and browser-eviction validation remain unverified.

Use the [board-arrival checklist](BOARD_ARRIVAL_CHECKLIST.md) to collect the missing hardware, real capture, target timing/memory, and submission evidence. The host feature extractor and window-inference composition validate software interfaces; neither supplies a trained model or changes the target Phase 5 gate.

## Next step

Final submission pass: student fields and UI stills are recorded; confirm the board revision/serial; upload the final video and insert its external link; regenerate the PDF/evidence index; then commit and push the final tree.

## Synthetic-only software package (2026-10-30)

- Added `ml/scripts/generate_synthetic.py` and a checked-in 12,000-row dataset with an adjacent manifest that marks it `synthetic` and `measured_hardware: false`.
- Ran the host pipeline on 120 generated windows (40 per label); its grouped split contains 30 training and 10 held-out synthetic windows per label. Both the threshold baseline and bounded tree scored 30/30 on the generated holdout. This deliberately easy simulation only demonstrates pipeline/report mechanics and says nothing about real-world performance.
- Exported a synthetic-tagged `model.json` and `model.c` under `ml/models/synthetic/`; these files are not included in the PlatformIO firmware target.
- Added a one-action Overview entry for the bundled synthetic evaluation report. The frontend build/dev hooks copy only a report explicitly tagged `data_origin: synthetic`, and the PWA app shell caches it for offline viewing.
- Added a clearly scoped synthetic-only report and a copy-ready instructor disclaimer. At that point, board diagnostics, real data, RT-Spark inference, and the live demonstration were pending; the current status is recorded above.

## Repository rename (2026-11-24)

- The local checkout and GitHub repository were renamed to `BCA182-Lab4-Design-and-Development-of-an-Edge-AI-Consumer-Product`; `origin` points at the new URL and old `parcelsense-ai` links redirect.
- `master` and the source tree are unchanged. The Cloudflare Pages project remains `parcelsense-ai` because its name is independent of the repository and is used by the deployment workflow and custom-domain CNAME.
