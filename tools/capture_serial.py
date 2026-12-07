#!/usr/bin/env python3
"""Capture board-generated ParcelSense CSV over the ST-Link VCP.

The firmware accepts `R,<session>,<trial>,<label>` on USART1 (COM7 at
115200 8N1). Each command records one 2-second, 50 Hz, 100-sample window and
prints a schema-conforming CSV block ending with CAPTURE_DONE.

Usage:
  python tools/capture_serial.py --protocol single --session S01 \
      --trial STABLE_01 --label Stable --windows 8 --output ml/data/raw/S01.csv
  python tools/capture_serial.py --protocol train
  python tools/capture_serial.py --protocol test
  python tools/capture_serial.py --protocol validate
"""
from __future__ import annotations

import argparse
import csv
import re
import sys
import time
from pathlib import Path

LABELS = ("Stable", "Normal Handling", "Rough Handling")
TRAIN_WINDOWS = 8
TEST_WINDOWS = 10
TRAIN_TRIALS = 5
VALIDATE_TRIALS = 20


def slug(label: str) -> str:
    return label.upper().replace(" ", "_")


def open_port(port: str, baud: int):
    try:
        import serial
    except ImportError as error:  # pragma: no cover - host tooling
        raise SystemExit("pyserial is required: python -m pip install pyserial") from error
    link = serial.Serial(port, baud, timeout=1)
    link.reset_input_buffer()
    return link


def wait_for_board(link, timeout_s: float = 10.0) -> None:
    deadline = time.time() + timeout_s
    while time.time() < deadline:
        link.write(b"PING\n")
        end = time.time() + 1.0
        while time.time() < end:
            line = link.readline().decode("utf-8", "replace").strip()
            if line == "PONG":
                return
    raise SystemExit("board did not answer PING; check COM port, firmware, and power")


def capture_trial(link, session: str, trial: str, label: str,
                  windows: int, timeout_s: float) -> tuple[str, list[str]]:
    expected = windows * 100
    link.write(f"R,{session},{trial},{label},{windows}\n".encode())
    header = ""
    rows: list[str] = []
    deadline = time.time() + timeout_s
    while time.time() < deadline:
        raw = link.readline()
        if not raw:
            continue
        line = raw.decode("utf-8", "replace").strip()
        if line.startswith("schema_version,"):
            header = line
        elif line.startswith("1.0,"):
            rows.append(line)
        elif line.startswith("CAPTURE_DONE"):
            if not header:
                raise RuntimeError("capture finished without a CSV header")
            if len(rows) != expected:
                raise RuntimeError(f"expected {expected} rows, received {len(rows)}")
            return header, rows
        elif line.startswith("capture:"):
            print(f"  {line}")
    raise TimeoutError(f"no CAPTURE_DONE for {session}/{trial} within {timeout_s:.0f}s")


def capture_validation_trial(link, session: str, trial: str, label: str,
                             timeout_s: float, attempts: int = 4) -> tuple[int | None, int | None]:
    if not re.fullmatch(r"[A-Za-z0-9_-]{1,24}", session):
        raise ValueError(f"invalid session {session!r}: 1-24 chars")
    if not re.fullmatch(r"[A-Za-z0-9_-]{1,24}", trial):
        raise ValueError(f"invalid trial {trial!r}: firmware allows 1-24 chars")
    last_error = "no response"
    for attempt in range(1, attempts + 1):
        wire_trial = trial if attempt == 1 else f"{trial}R{attempt}"
        if len(wire_trial) > 24:
            wire_trial = f"{trial[:21]}R{attempt}"
        link.reset_input_buffer()
        time.sleep(0.4)
        link.write(b"\r\n")
        time.sleep(0.1)
        link.write(f"R,{session},{wire_trial},{label},1\n".encode())
        predicted = None
        status = None
        deadline = time.time() + min(timeout_s, 15.0)
        while time.time() < deadline:
            raw = link.readline()
            if not raw:
                continue
            line = raw.decode("utf-8", "replace").strip()
            if line.startswith("predict:"):
                match = re.search(r"trial=(\S+) window=\d+ status=(-?\d+) class=(-?\d+)", line)
                if match:
                    seen = match.group(1)
                    if seen == wire_trial:
                        status = int(match.group(2))
                        predicted = int(match.group(3))
                    else:
                        print(f"  ignoring stale prediction for {seen}")
            elif line.startswith("CAPTURE_DONE"):
                if predicted is not None:
                    time.sleep(0.3)
                    return predicted, status
                print("  ignoring stale CAPTURE_DONE")
            elif line.startswith("capture:"):
                if any(token in line for token in ("expected", "must be", "invalid", "failed")):
                    last_error = line
                    break
                print(f"  {line}")
        print(f"  retry {session}/{trial} ({attempt}/{attempts}): {last_error}")
        time.sleep(0.5)
    raise TimeoutError(f"no CAPTURE_DONE for {session}/{trial}; last error: {last_error}")


def append_rows(path: Path, header: str, rows: list[str]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    is_new = not path.exists() or path.stat().st_size == 0
    with path.open("a", encoding="utf-8", newline="") as stream:
        if is_new:
            stream.write(header + "\n")
        for row in rows:
            stream.write(row + "\n")


def run_protocol(link, protocol: str, args) -> None:
    if protocol == "train":
        session, windows = "S01", TRAIN_WINDOWS
        output = Path(args.output or "ml/data/raw/S01.csv")
        plan = [(label, f"{slug(label)}_{index:02d}") for label in LABELS
                for index in range(1, TRAIN_TRIALS + 1)]
    elif protocol == "test":
        session, windows = "S02", TEST_WINDOWS
        output = Path(args.output or "ml/data/raw/S02.csv")
        plan = [(label, f"TEST_{slug(label)}_01") for label in LABELS]
    elif protocol == "validate":
        session, windows = "V01", 1
        output = Path(args.output or "evidence/tests/validation-trials.csv")
        expected_ui = {"Stable": 1, "Normal Handling": 2, "Rough Handling": 3}
        short = {"Stable": "STABLE", "Normal Handling": "NORMAL",
                 "Rough Handling": "ROUGH"}
        plan = [(label, f"VALIDATE_{short[label]}_{index:02d}") for label in LABELS
                for index in range(1, VALIDATE_TRIALS + 1)]
        rows: list[dict[str, object]] = []
        if args.resume and output.exists():
            with output.open(newline="", encoding="utf-8") as stream:
                rows = list(csv.DictReader(stream))
        done = {(str(row["trial_id"]), str(row["label"])) for row in rows}
        fields = ("trial_id", "label", "expected_ui", "predicted_ui",
                  "status", "correct")
        for label, trial in plan:
            if (trial, label) in done:
                print(f"skip existing {session}/{trial}")
                continue
            if not args.no_prompt:
                input(f"\nPrepare '{label}' trial {trial}; 1 window (2 s). "
                      "Press Enter to start...")
            else:
                print(f"\nValidate {session}/{trial} label={label}")
            predicted, status = capture_validation_trial(
                link, session, trial, label, args.timeout)
            expected = expected_ui[label]
            rows.append({
                "trial_id": trial,
                "label": label,
                "expected_ui": expected,
                "predicted_ui": predicted,
                "status": status,
                "correct": int(predicted == expected),
            })
            print(f"  expected={label} predicted_ui={predicted} status={status}")
            output.parent.mkdir(parents=True, exist_ok=True)
            with output.open("w", newline="", encoding="utf-8") as stream:
                writer = csv.DictWriter(stream, fieldnames=fields)
                writer.writeheader()
                writer.writerows(rows)
        for label in LABELS:
            subset = [row for row in rows if row["label"] == label]
            correct = sum(int(row["correct"]) for row in subset)
            print(f"{label}: {correct}/{len(subset)} correct")
        correct = sum(int(row["correct"]) for row in rows)
        print(f"overall: {correct}/{len(rows)} correct")
        print(f"saved {output}")
        return
    else:
        session = args.session
        windows = args.windows
        output = Path(args.output)
        plan = [(args.label, args.trial)]

    for label, trial in plan:
        if not args.no_prompt:
            input(f"\nPrepare '{label}' trial {trial} in {session}; "
                  f"{windows} windows ({windows * 2}s). Press Enter to start...")
        else:
            print(f"\nCapture {session}/{trial} label={label} windows={windows}")
        header, rows = capture_trial(link, session, trial, label, windows, args.timeout)
        append_rows(output, header, rows)
        print(f"  saved {len(rows)} rows to {output}")

    print("\nNext after both splits exist:")
    print("  python tools/merge_captures.py ml/data/raw/S01.csv ml/data/raw/S02.csv "
          "--output ml/data/raw/all.csv")
    print("  python ml/scripts/pipeline.py train --input ml/data/raw/all.csv "
          "--output-dir ml/models/real --data-origin real_board")


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", default="COM7")
    parser.add_argument("--baud", type=int, default=115200)
    parser.add_argument("--protocol", choices=("single", "train", "test", "validate"),
                        default="single")
    parser.add_argument("--session", default="S01")
    parser.add_argument("--trial", default="T01")
    parser.add_argument("--label", choices=LABELS, default="Stable")
    parser.add_argument("--windows", type=int, default=1)
    parser.add_argument("--output", default=None)
    parser.add_argument("--timeout", type=float, default=60.0)
    parser.add_argument("--no-prompt", action="store_true")
    parser.add_argument("--resume", action="store_true",
                        help="validation: keep existing rows and run missing trials")
    args = parser.parse_args(argv)

    if args.protocol == "single" and not args.output:
        parser.error("--output is required for --protocol single")
    if args.windows <= 0:
        parser.error("--windows must be positive")

    link = open_port(args.port, args.baud)
    try:
        wait_for_board(link)
        run_protocol(link, args.protocol, args)
    finally:
        link.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
