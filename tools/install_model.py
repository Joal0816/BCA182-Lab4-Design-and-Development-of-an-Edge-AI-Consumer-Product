#!/usr/bin/env python3
"""Install an exported real-data model into the firmware source tree.

The model exporter emits a strong `parcelsense_predict` symbol. The firmware
also contains a weak fallback that returns -1, so copying the real model is
enough to activate inference after the next build.
"""
from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("model", nargs="?", default="ml/models/real/model.c")
    parser.add_argument("--output", default="firmware/src/parcel_model.c")
    parser.add_argument("--allow-non-real", action="store_true",
                        help="permit a model.json whose data_origin is not real_board")
    args = parser.parse_args(argv)

    source = Path(args.model)
    if not source.is_file():
        parser.error(f"model not found: {source}")
    text = source.read_text(encoding="utf-8")
    if "parcelsense_predict" not in text or "count != 24U" not in text:
        raise SystemExit("model.c does not implement the 24-feature parcelsense_predict ABI")

    metadata_path = source.with_name("model.json")
    if metadata_path.is_file() and not args.allow_non_real:
        metadata = json.loads(metadata_path.read_text(encoding="utf-8"))
        origin = metadata.get("data_origin")
        if origin != "real_board":
            raise SystemExit(
                f"refusing to install data_origin={origin!r}; use --allow-non-real only for a smoke test"
            )

    output = Path(args.output)
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(text, encoding="utf-8")
    print(f"installed {source} -> {output}")
    print("next: pio run -t upload")
    return 0


if __name__ == "__main__":
    sys.exit(main())
