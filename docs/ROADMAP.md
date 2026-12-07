# Development roadmap

Six phases are planned. **Phases 1–4 are complete, including a 150-window board dataset and real held-out model evaluation. Phase 5 on-device inference and 50 timing samples are complete. The independent 20-per-state validation is complete (58/60, macro-F1 0.967).** The remaining work is service-mode diagnostics for the remaining fitted modules, live demonstration/video, final photos, and the final PDF/evidence index.

| Phase | Focus | Measurable deliverables / exit evidence |
|---|---|---|
| 1. Initialization | Repository, requirements, design, inventory, blockers | Required directory tree and documents exist; relative Markdown links resolve; Git status reviewed; no hardware claims. |
| 2. Firmware foundation | PlatformIO `ststm32` + `stm32cube`, STM32Cube HAL/LL, FreeRTOS | Reproducible target build where tooling and verified board configuration permit; at least three independent FreeRTOS tasks; build log and Flash/RAM report. Board manifest, clock, linker and interrupt settings documented with evidence. |
| 3. Sensor interfaces | Define interfaces; then verify and bring up installed sensing/UI modules | Typed IMU/context/UI interfaces and host validity/fault tests (software portion complete); inventory evidence for each physical module; bus/pin mapping from board evidence; diagnostics for each supported module; safe invalid-data handling. Physical acceptance remains gated on board inspection. |
| 4. ML pipeline | Capture protocol, processing, baseline and model comparison | **Complete:** 150 board-generated windows (40 train/10 held out per class), grouped split, zero invalid rows, baseline 0.967 vs deployed tree 0.933 macro-F1, C export, and a documented recapture/exclusion record. |
| 5. Embedded inference | Offline feature and model inference with local feedback | **Complete:** real sensor windows, 50 Hz acquisition, installed real tree, LCD/LED/buzzer/button feedback, 50 timing samples (median 7.326 ms / p95 7.351 ms), sampling-to-result 15 ms, runtime heap/stack logs. |
| 6. Testing and documentation | Independent evaluation, reliability, evidence and handoff | **Data/model/validation evidence complete:** data manifest, model card, independent 20-per-state validation (58/60), timing/soak logs, restart/recovery, report, demo script, evidence index, and CI. **Pending physical/demo:** service-mode diagnostics for remaining modules, live demo/video, final photos, and final PDF. |

## Hardware gates

Before board-dependent claims: identify exact RT-Spark revision; obtain authoritative schematic/pinout and board support configuration; inspect installed modules; verify debugger/programming access and power; record actual toolchain and build. Then test module diagnostics and capture data on the target. Never substitute synthetic samples for actual board-generated evaluation data. Follow the detailed [board-arrival checklist](BOARD_ARRIVAL_CHECKLIST.md).

## Next steps

1. Add service-mode diagnostics for RW007, ES8388, RTC, and storage, or obtain instructor-approved exceptions.
2. Photograph the board revision/marking and final UI; confirm the audible buzzer and all button actions.
3. Record the live demonstration/video, fill the report metadata, and produce the final PDF/evidence index.
4. Commit/publish the final revision; the optional PWA transport remains gated on a verified board protocol.
