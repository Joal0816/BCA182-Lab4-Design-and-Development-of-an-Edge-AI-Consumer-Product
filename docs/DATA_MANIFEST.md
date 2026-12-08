# Real-data manifest — ParcelSense AI

**Capture date:** 2026-12-07  
**Board:** RT-Thread RT-Spark (Spark-1), STM32F407ZGT6, ST-Link VCP `COM7`  
**Firmware:** this working tree; 50 Hz, 100-sample (2 s) windows; ICM20608 ±4 g / ±1000 dps  
**Labels:** `Stable`, `Normal Handling`, `Rough Handling` (instructor-approved intensity definitions)  
**Privacy:** opaque `session_id`/`trial_id`; no names, voices, images, or personal data. Raw CSVs stay out of Git.

## Split and counts

| Session | Role | Trials | Windows/trial | Windows/class | Total |
|---|---|---:|---:|---:|---:|
| `S01` | Training | 5 per class (15) | 8 | 40 | 120 |
| `S02` | Held out | 1 per class (3) | 10 | 10 | 30 |
| **Total** | | **18** | | | **150** |

Final trial medians (`accel_norm_std`; the feature used by the deployed tree):

| Session | Trial | Label | Windows | Median |
|---|---|---|---:|---:|
| S01 | STABLE_01…05 | Stable | 8 each | 0.0178 – 0.0248 |
| S01 | NORMAL_HANDLING_01…05 | Normal Handling | 8 each | 0.1047 – 0.1810 |
| S01 | ROUGH_HANDLING_01…05 | Rough Handling | 8 each | 0.1685 – 5.6413 |
| S02 | TEST_STABLE_01 | Stable | 10 | 0.0202 |
| S02 | TEST_NORMAL_HANDLING_01 | Normal Handling | 10 | 0.1433 |
| S02 | TEST_ROUGH_HANDLING_01 | Rough Handling | 10 | 0.6123 |

The final `ROUGH_HANDLING_05` median (0.1685) remains lower than the other Rough trials; the Normal/Rough training distributions still overlap. The held-out Rough trial (0.6123) and Normal trial (0.1433) are clearly separated except for two Normal windows at 0.326 and 0.564. This limitation is reported with the model.

## Exclusions / recaptures

Six first-pass trials did not match the class intensity and were removed before retraining:

| Session | Trial | First-pass issue |
|---|---|---|
| S01 | NORMAL_HANDLING_01 | too still (median 0.0233) |
| S01 | NORMAL_HANDLING_02 | too still (median 0.0181) |
| S01 | ROUGH_HANDLING_05 | too gentle (median 0.1533) |
| S02 | TEST_STABLE_01 | moved (median 0.0556) |
| S02 | TEST_NORMAL_HANDLING_01 | overlapped Rough (median 0.2060) |
| S02 | TEST_ROUGH_HANDLING_01 | gentler than Normal (median 0.1526) |

The replacements use the same opaque trial IDs. The first-pass files are retained locally as `S01.attempt1.csv` and `S02.attempt1.csv` (Git-ignored) for audit; they are **not** part of the final dataset. The final pipeline reports zero invalid/excluded records.

## Independent validation

`evidence/tests/validation-trials.csv` contains 60 one-window trials (20 per class) from session `V01`, captured after the model was installed and not used for training or tuning. It stores expected/predicted UI classes and model status, not raw sample rows. Accuracy **58/60 (96.7%)**, macro-F1 **0.967**; Stable 19/20, Normal 19/20, Rough 20/20. The two errors (Stable 01 and Normal 20) were over-called Rough and were retained. This validation was recorded before the deployed Normal/Rough guard; the 0.564 Normal trial remains above the guard. The guard changes no tree weights; it sets the deployed Normal/Rough boundary to the training-median baseline `0.36639444`.

## Integrity

```
04788f70c8de2f68dd65fffce3488fec26b298d846f8736fae0e2c54882197ec  S01.csv
fe610d0ab70bd1dc53ca2af1415443713e350c0921dcf090cb2693a445ec1dfd  S02.csv
c19917eb5bf239bdd47660427061a1c403487c87e8513d2b64cfec7e1a34a12d  all.csv
9cfe4bc568a8bc628d56fccfe96d8de4b27856530881c650313bf08cb4796add  ml/models/real/model.c
6c0963eb7ff12008c22dda983a2ed3d657b7e49c688ef6b5503e45fcdcf67194  ml/models/real/model.json
a10aaa8536d338028d8c83b7660b034489c90435de2e0c351ce0cc02555cee2e  evidence/tests/validation-trials.csv
```

## Retained derived artifacts

- `ml/models/real/windows_features.csv` — anonymized 150-window feature table.
- `ml/models/real/exclusions.csv` — pipeline exclusions (empty for the final capture).
- `ml/models/real/model.json` — model, thresholds, split groups, metrics.
- `ml/models/real/model.c` — generated C tree, installed as `firmware/src/parcel_model.c`.

## Reproduction

1. `python tools/capture_serial.py --protocol train`
2. `python tools/capture_serial.py --protocol test`
3. `python tools/merge_captures.py ml/data/raw/S01.csv ml/data/raw/S02.csv --output ml/data/raw/all.csv`
4. `python ml/scripts/pipeline.py train --input ml/data/raw/all.csv --output-dir ml/models/real --window-samples 100 --min-train 30 --min-test 10 --data-origin real_board --tree-features accel_norm_std`
5. `python tools/install_model.py ml/models/real/model.c`

The capture procedure, safe-action definitions, and trial plan are in [`ml/data/CAPTURE_PROTOCOL.md`](../ml/data/CAPTURE_PROTOCOL.md) and [`ml/data/SCHEMA.md`](../ml/data/SCHEMA.md).
