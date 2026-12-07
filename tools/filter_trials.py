#!/usr/bin/env python3
"""Remove selected trials from a captured CSV, preserving the header.

Used when a trial's action intensity does not match its label; the replacement
trial is captured later with the same session/trial ID.
"""
from __future__ import annotations

import argparse
import csv
import sys
from collections import Counter
from pathlib import Path


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path)
    parser.add_argument("--exclude", action="append", default=[],
                        help="trial_id to remove; repeat for multiple trials")
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args(argv)

    with args.input.open(newline="", encoding="utf-8-sig") as stream:
        reader = csv.DictReader(stream)
        if reader.fieldnames is None:
            parser.error(f"missing header: {args.input}")
        fieldnames = list(reader.fieldnames)
        kept: list[dict[str, str]] = []
        removed: Counter[str] = Counter()
        for row in reader:
            if row["trial_id"] in args.exclude:
                removed[row["trial_id"]] += 1
            else:
                kept.append(row)

    if not removed:
        parser.error("no rows matched --exclude")
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with args.output.open("w", newline="", encoding="utf-8") as stream:
        writer = csv.DictWriter(stream, fieldnames=fieldnames)
        writer.writeheader()
        writer.writerows(kept)
    for trial, count in sorted(removed.items()):
        print(f"removed {trial}: {count} rows")
    print(f"wrote {args.output}: {len(kept)} rows")
    return 0


if __name__ == "__main__":
    sys.exit(main())
