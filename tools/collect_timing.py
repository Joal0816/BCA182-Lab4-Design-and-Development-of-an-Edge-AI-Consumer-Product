#!/usr/bin/env python3
"""Collect on-board inference timings from the COM7 serial log.

The firmware prints one `infer:` line per 2-second window and one `feedback:`
line after the result is queued. 50 or more samples satisfy the Lab 4 timing
evidence requirement.
"""
from __future__ import annotations

import argparse
import re
import statistics
import sys
import time
from pathlib import Path

INFER = re.compile(
    r"^infer: seq=(\d+) us=(\d+) status=(-?\d+) class=(-?\d+) t=(\d+) last=(\d+)$"
)
FEEDBACK = re.compile(r"^feedback: seq=(\d+) tick=(\d+) state=(\d+) valid=(\d+)$")


def percentile(values: list[float], fraction: float) -> float:
    if not values:
        raise ValueError("empty sample set")
    ordered = sorted(values)
    index = min(len(ordered) - 1, max(0, int(round(fraction * (len(ordered) - 1)))))
    return ordered[index]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", default="COM7")
    parser.add_argument("--baud", type=int, default=115200)
    parser.add_argument("--samples", type=int, default=50)
    parser.add_argument("--timeout", type=float, default=240.0)
    parser.add_argument("--output", default="evidence/tests/inference-timing.log")
    args = parser.parse_args(argv)

    try:
        import serial
    except ImportError as error:  # pragma: no cover - host tooling
        raise SystemExit("pyserial is required: python -m pip install pyserial") from error

    link = serial.Serial(args.port, args.baud, timeout=1)
    link.reset_input_buffer()
    link.write(b"PING\n")

    inference: dict[int, tuple[int, int, int, int, int]] = {}
    feedback: dict[int, int] = {}
    raw: list[str] = []
    deadline = time.time() + args.timeout
    while time.time() < deadline and len(inference) < args.samples:
        raw_line = link.readline()
        if not raw_line:
            continue
        line = raw_line.decode("utf-8", "replace").strip()
        match = INFER.match(line)
        if match:
            sequence, microseconds, status, classification, tick, last = match.groups()
            inference[int(sequence)] = (
                int(microseconds), int(status), int(classification),
                int(tick), int(last),
            )
            raw.append(line)
            print(f"  inference {len(inference)}/{args.samples}: {microseconds} us", flush=True)
            continue
        match = FEEDBACK.match(line)
        if match:
            sequence, tick, _state, _valid = match.groups()
            feedback[int(sequence)] = int(tick)
            raw.append(line)
            continue
        if line.startswith(("capture:", "display:", "sensors:", "icm20608:", "ui:")):
            print(f"  {line}")
    link.close()

    if len(inference) < args.samples:
        raise SystemExit(f"only {len(inference)} inference samples collected in {args.timeout:.0f}s")

    microseconds = [entry[0] for entry in inference.values()]
    response_ms = []
    for sequence, (_, _status, _classification, _tick, last) in inference.items():
        if sequence in feedback:
            response_ms.append(max(0, feedback[sequence] - last))

    output = Path(args.output)
    output.parent.mkdir(parents=True, exist_ok=True)
    with output.open("w", encoding="utf-8") as stream:
        stream.write("# ParcelSense inference timing evidence\n")
        stream.write(f"# port={args.port} baud={args.baud} samples={len(inference)}\n")
        stream.write("# infer columns: seq, inference_us, status, class, completion_tick, last_sample_tick\n")
        stream.write("# feedback columns: seq, result_tick, state, valid\n")
        for line in raw:
            stream.write(line + "\n")
        stream.write(
            f"# median_us={statistics.median(microseconds):.1f} "
            f"p95_us={percentile(microseconds, 0.95):.1f} "
            f"max_us={max(microseconds)}\n"
        )
        if response_ms:
            stream.write(
                f"# response_ms_median={statistics.median(response_ms):.1f} "
                f"response_ms_p95={percentile(response_ms, 0.95):.1f} "
                f"response_ms_max={max(response_ms)}\n"
            )

    print(f"collected {len(inference)} samples")
    print(f"median inference: {statistics.median(microseconds):.1f} us")
    print(f"p95 inference:    {percentile(microseconds, 0.95):.1f} us")
    print(f"max inference:    {max(microseconds)} us")
    if response_ms:
        print(f"median result tick - last sample: {statistics.median(response_ms):.1f} ms")
        print(f"p95 result tick - last sample:    {percentile(response_ms, 0.95):.1f} ms")
    print(f"saved {output}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
