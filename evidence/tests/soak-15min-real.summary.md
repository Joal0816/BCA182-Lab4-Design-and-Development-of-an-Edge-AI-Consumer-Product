# 15-minute continuous offline soak — summary

**Log:** `evidence/tests/soak-15min-real.log`  
**Date:** 2026-12-08  
**Board/firmware:** RT-Spark STM32F407ZGT6; final real-model working tree; USART1 COM7 115200  
**Network:** the firmware has no network interface on the inference path; the full run is offline.

| Metric | Result |
|---|---|
| Wall duration | 900.7 s (15 min) |
| Board samples | 901 (1 Hz) |
| Captured `infer:` lines | 450 |
| Cumulative inference counter | 508 (includes pre-log run) |
| Valid model outputs | 450/450 `status=0` |
| Predicted classes (captured lines) | Stable 447, Normal 1, Rough 2 |
| Sensor faults | 0 |
| Reset/boot banners during soak | 0 |
| Heap minimum | 12,280 B (stable) |
| Task stack high-water (free words) | 266 / 127 / 584 / 632 / 245 |
| Diagnostic cycles | 177 |

The 5-minute offline requirement is covered by this 15-minute continuous offline run. The three non-Stable inferences occurred while the board was briefly moved; no unqualified output or sensor fault was produced.

**Note:** several high-rate `printf` calls share newlib without a UART mutex; occasional lines can interleave in the raw log. The `diag` counters above are complete and the inference status/class fields were parsed from intact `infer:` records.

## Controlled restart / invalid-input recovery

`evidence/tests/restart-recovery.log` records a controlled `pio run -t upload` reset followed by:
- boot and sensor initialization;
- `infer: status=0` resuming within the first 2-second window;
- an invalid capture command rejected (`capture: missing label`);
- `PING`/`PONG` and continued inference after the rejection.

The scheduler and feedback path remained responsive. A physical sensor-fault injection remains covered by the host fault tests and is listed as pending for the live demonstration if required.
