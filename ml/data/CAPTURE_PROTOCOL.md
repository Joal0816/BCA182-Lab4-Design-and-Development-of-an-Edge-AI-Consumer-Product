# Capture protocol

**Status: READY FOR INSTRUCTOR-APPROVED TRIALS.** The board, sensors, display, and serial capture path were verified on 2026-12-07. No labeled handling data has been captured yet. The class definitions below are project labels, not force or drop thresholds; obtain instructor approval before performing any rough-handling trial.

## Recording format

- 50 samples/second, 2-second non-overlapping windows (100 samples/window).
- The firmware records all six motion axes in SI units, a millisecond timestamp, validity/status, and one label per trial. Optional context columns carry AP3216C light/proximity and AHT21 temperature/humidity.
- One command captures one continuous trial: `R,<session>,<trial>,<label>,<windows>` on COM7 at 115200 8N1. The firmware buffers the whole trial, then prints the CSV and `CAPTURE_DONE`.
- The host script `tools/capture_serial.py` sends the command, validates the row count, and appends to `ml/data/raw/<session>.csv`. Raw captures stay out of Git.

## Trial plan

The pipeline requires at least 30 training and 10 held-out windows per class, split by whole trial/session.

| Split | Session | Trials per class | Windows per trial | Windows per class |
|---|---|---:|---:|---:|
| Training | `S01` | 5 (`*_01` … `*_05`) | 8 | 40 |
| Held out | `S02` | 1 (`TEST_*_01`) | 10 | 10 |

The held-out session is separate from training. The test trial has 10 windows while training trials have 8, so the deterministic group split selects the `S02` trial as the held-out group for each class.

## Safe trial procedure

1. Before collection, obtain instructor approval for the operational definitions of **Stable**, **Normal Handling**, and **Rough Handling**, and for the handling setup. The labels do not yet have force, acceleration, or drop-height thresholds.
2. Verify the board, mounting, axes, units, sample rate, and serial connection. Keep the board on a clear, padded surface; keep people and fragile objects clear.
3. Use only these approved actions:
   - **Stable:** leave the board/parcel at rest for the whole capture.
   - **Normal Handling:** gentle lifts, tilts, and short moves; no impacts.
   - **Rough Handling:** vigorous but controlled shaking/tilting within the instructor-approved limits. **Do not drop, throw, or strike the board or parcel.**
4. Start a fresh trial for each action. Do not label from the classifier output; label from the written protocol.
5. Stop immediately for a loose mount, unexpected sensor fault, damaged parcel, unsafe movement, or discomfort. Mark the affected trial invalid and repeat it with a new trial ID.

## Commands

From the repository root, with the board on COM7:

```sh
pio run -t upload

# 15 training trials: 5 per class, 8 windows each
python tools/capture_serial.py --protocol train

# 3 held-out trials: 1 per class, 10 windows each
python tools/capture_serial.py --protocol test
```

Each training trial is a 16-second action followed by CSV printing; each held-out trial is 20 seconds. The script prompts before every trial. Delete `ml/data/raw/S01.csv` or `S02.csv` to restart a split; do not mix repeated trial IDs into an existing file.

Single-trial smoke check:

```sh
python tools/capture_serial.py --protocol single --session SMOKE_S01 \
  --trial SMOKE_T01 --label Stable --windows 2 --output .pio/smoke.csv --no-prompt
```

## Processing

The pipeline accepts one CSV, so merge the two split files first. The merge keeps the `S02` trials intact; the pipeline's group split then selects the 10-window `S02` trial as held out and keeps the 8-window `S01` trials for training.

```sh
python tools/merge_captures.py \
  ml/data/raw/S01.csv ml/data/raw/S02.csv \
  --output ml/data/raw/all.csv

python ml/scripts/pipeline.py train \
  --input ml/data/raw/all.csv \
  --output-dir ml/models/real \
  --window-samples 100 --min-train 30 --min-test 10 \
  --data-origin real_board
```

The pipeline validates rows, breaks windows at invalid samples, extracts the 24 motion features, compares the threshold baseline with the bounded decision tree, reports held-out confusion/per-class metrics, and exports `model.json` and `model.c`. The held-out session must not be used for tuning. Review label quality, leakage, sensor faults, and error cases before selecting the model for firmware.

## Independent 20-per-state validation (not training)

After the model is installed, run 20 additional independent trials per state. The firmware captures one 2-second window, runs the **on-device** tree on that window, and prints a `predict:` line with the model status and class. The host script records expected vs predicted in `evidence/tests/validation-trials.csv`; these trials are never merged into `S01`/`S02` or used for training.

```sh
python tools/capture_serial.py --protocol validate --no-prompt
```

The LCD guides each trial (`GET READY` → `RECORDING` → `SAVING` → `DONE`). The expected class is in the trial ID/action; the prediction is logged after each capture. Trial IDs must be 1–24 characters (`[A-Za-z0-9_-]`); the firmware rejects longer IDs. Completed rows are written incrementally, and `--resume` continues after an interruption; retried commands use a unique wire ID so a stale capture is ignored.

The completed run scored **58/60 (96.7%)**, macro-F1 0.967: Stable 19/20, Normal 19/20, Rough 20/20. The two errors (Stable 01 and Normal 20) were over-called Rough and retained; the validation was not used for tuning. Raw validation windows were not retained; only labels/predictions are in `evidence/tests/validation-trials.csv`.
