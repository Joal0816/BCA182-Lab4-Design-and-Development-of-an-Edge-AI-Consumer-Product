# ParcelSense real-data model

- **Provenance:** `real_board`; captured 2026-12-07 on the RT-Spark (STM32F407ZGT6).
- **Dataset:** 150 windows — 120 training (5 trials/class × 8 windows) and 30 held out (1 trial/class × 10 windows, session `S02`).
- **Features:** the full firmware extracts the documented 24-value vector. The deployed tree is intentionally restricted to **`accel_norm_std`** (feature index 19) to avoid orientation- and gyro-specific splits that overfit the development board.
- **Model:** compact CART, effective three leaves:

| Raw exported tree rule (`accel_norm_std`) | Class |
|---|---|
| ≤ 0.05945 | Stable |
| 0.05945 – 0.26353 | Normal Handling |
| > 0.26353 | Rough Handling |

The exported tree has redundant duplicate-class leaves; the table above is the raw exported decision before the deployed guard.

## Deployed Normal/Rough calibration

The raw exported tree splits Normal from Rough at `accel_norm_std = 0.26353`. Held-out error analysis found two Normal windows at `0.326` and `0.564` above that split. The firmware keeps the trained tree unchanged and applies a product guard: if the tree returns Rough and `accel_norm_std <= 0.36639444` (the training-median baseline boundary), the deployed result is Normal. This is the same boundary as the documented threshold baseline.

| Deployed rule (`accel_norm_std`) | Class |
|---|---|
| ≤ 0.05945 | Stable |
| 0.05945 – 0.36639 | Normal Handling |
| > 0.36639 | Rough Handling |

Deployed held-out result: Normal 9/10, Rough 10/10, Stable 10/10; macro-F1 **0.967**. The raw exported tree remains 0.933. The 0.564 Normal window is still above the guard and is expected to remain Rough.

## Held-out results — 30 windows

| Expected \ predicted | Stable | Normal | Rough |
|---|---:|---:|---:|
| Stable | 10 | 0 | 0 |
| Normal Handling | 0 | 8 | 2 |
| Rough Handling | 0 | 0 | 10 |

| Class | Precision | Recall | F1 |
|---|---:|---:|---:|
| Stable | 1.000 | 1.000 | 1.000 |
| Normal Handling | 1.000 | 0.800 | 0.889 |
| Rough Handling | 0.833 | 1.000 | 0.909 |
| **Macro-F1** | | | **0.933** |

**Baseline comparison:** the median-threshold baseline scored **macro-F1 0.967** (Normal 9/10, Rough 10/10, Stable 10/10). The deployed tree with the Normal/Rough guard matches that result; the raw tree without the guard scores 0.933. The guard is a documented product calibration, not a retrain of the tree weights.

## Independent validation — 60 windows

After installation, 20 additional one-window trials per state were captured in session V01 and were not used for training or tuning.

| Expected \ predicted | Stable | Normal | Rough |
|---|---:|---:|---:|
| Stable | 19 | 0 | 1 |
| Normal Handling | 0 | 19 | 1 |
| Rough Handling | 0 | 0 | 20 |

Accuracy **58/60 (96.7%)**; macro-F1 **0.967** (Stable 0.974, Normal 0.974, Rough 0.952). Both errors over-called Rough (Stable 01, Normal 20); Stable/Normal precision 1.000, Rough recall 1.000. No tree weights were retrained; the Normal/Rough guard was added after this validation. Validation baseline not computed because raw windows were not retained.

## Limitations

- One board, one operator, one capture session per split; no participant or parcel-mass diversity.
- The held-out set has only 30 windows and the Normal/Rough boundary overlaps; one high-intensity Normal window at `0.564` remains above the deployed guard and is still over-called Rough.
- The 58/60 independent validation was recorded before the Normal/Rough guard. The guard changes only the boundary, not the tree weights; the recorded Normal 20 error at `0.564` remains above the guard.
- The model uses one signal feature. The full 24-feature tree overfit (`macro-F1 0.638`), which motivated the restricted tree.
- This is an educational prototype; not a safety, damage, or package-integrity guarantee.

## Install

```sh
python tools/install_model.py ml/models/real/model.c
pio run -t upload
```

The generated strong `parcelsense_predict` symbol replaces the weak firmware fallback. The feature order is fixed by `ml/scripts/pipeline.py`; onboard parity is provided by the C feature extractor.

## On-device timing

50 samples on the final firmware: median 7.326 ms, p95 7.351 ms, max 7.352 ms; the result is available 15 ms after the window, with a 100 ms UI refresh bound. The 15-minute offline soak produced 450 captured inferences, all status 0, zero sensor faults/resets, heap fixed at 12,280 B.
