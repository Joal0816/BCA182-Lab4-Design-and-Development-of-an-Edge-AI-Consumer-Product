#!/usr/bin/env python3
"""Merge captured ParcelSense split files into one leakage-safe training CSV.

S01 contains 5 training trials/class at 8 windows each; S02 contains one
held-out trial/class at 10 windows. The pipeline's group split then selects the
10-window S02 trial as held out and keeps S01 for training.
"""
from __future__ import annotations

import argparse
import csv
import sys
from collections import Counter
from pathlib import Path


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("inputs", nargs="+", type=Path)
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args(argv)

    header: list[str] | None = None
    rows: list[dict[str, str]] = []
    groups: Counter[tuple[str, str]] = Counter()
    for path in args.inputs:
        if not path.is_file():
            parser.error(f"input not found: {path}")
        with path.open(newline="", encoding="utf-8-sig") as stream:
            reader = csv.DictReader(stream)
            if reader.fieldnames is None:
                parser.error(f"missing header: {path}")
            if header is None:
                header = list(reader.fieldnames)
            elif list(reader.fieldnames) != header:
                parser.error(f"header mismatch: {path}")
            count = 0
            for row in reader:
                rows.append(row)
                groups[(row["session_id"], row["trial_id"])] += 1
                count += 1
            print(f"{path}: {count} rows, {count / 100:.0f} windows")

    if header is None or not rows:
        parser.error("no rows to merge")

    duplicates = [group for group, count in groups.items() if count > 1000]
    if duplicates:
        print("duplicate trials detected:", duplicates, file=sys.stderr)
        return 2

    args.output.parent.mkdir(parents=True, exist_ok=True)
    with args.output.open("w", newline="", encoding="utf-8") as stream:
        writer = csv.DictWriter(stream, fieldnames=header)
        writer.writeheader()
        writer.writerows(rows)
    print(f"wrote {args.output}: {len(rows)} rows, {len(groups)} trials")
    return 0


if __name__ == "__main__":
    sys.exit(main())
