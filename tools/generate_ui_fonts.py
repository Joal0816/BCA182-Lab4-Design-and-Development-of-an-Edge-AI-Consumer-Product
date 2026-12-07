#!/usr/bin/env python3
"""Generate the compact proportional bitmap fonts used by the LCD UI.

Source font: DejaVu Sans / DejaVu Sans Bold (Bitstream Vera derivative,
permissive license) from the Windows font directory. The generated C arrays are
checked in; this script only needs Pillow and the font files when regenerating.
"""
from __future__ import annotations

import argparse
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

REGULAR = Path(r"C:\Windows\Fonts\DejaVuSans.ttf")
BOLD = Path(r"C:\Windows\Fonts\DejaVuSans-Bold.ttf")

SPECS = (
    ("ui_font_title", BOLD, 20, "PARCELSENSE"),
    ("ui_font_state", BOLD, 18, "UNAVAILABLE"),
    ("ui_font_body", REGULAR, 14, "88.7 %"),
    ("ui_font_small", REGULAR, 11, "Place package near sensor"),
    ("ui_font_tiny", REGULAR, 9, "K2 PAGE   K1 MUTE   WKUP BEEP"),
)


def glyph_bitmap(font: ImageFont.FreeTypeFont, ch: str, height: int, ascent: int) -> tuple[int, bytes]:
    advance = max(1, int(round(font.getlength(ch))))
    image = Image.new("L", (advance, height), 0)
    draw = ImageDraw.Draw(image)
    draw.text((0, ascent), ch, font=font, fill=255, anchor="ls")
    pixels = image.load()
    data = bytearray()
    for row in range(height):
        for byte_start in range(0, advance, 8):
            value = 0
            for bit in range(8):
                column = byte_start + bit
                if column < advance and pixels[column, row] >= 128:
                    value |= 0x80 >> bit
            data.append(value)
    return advance, bytes(data)


def emit_font(name: str, path: Path, size: int, sample: str) -> tuple[int, str]:
    font = ImageFont.truetype(str(path), size)
    ascent, descent = font.getmetrics()
    height = ascent + descent
    data = bytearray()
    offsets: list[int] = []
    widths: list[int] = []
    for code in range(32, 127):
        ch = chr(code)
        width, bitmap = glyph_bitmap(font, ch, height, ascent)
        offsets.append(len(data))
        widths.append(width)
        data.extend(bitmap)

    sample_width = sum(widths[ord(ch) - 32] + 1 for ch in sample) - 1
    max_width = max(widths)
    print(f"{name}: size={size} height={height} max_glyph_width={max_width} "
          f"sample_width={sample_width} sample={sample!r}")

    def array(name_: str, values: list[int], ctype: str, per_line: int = 16) -> str:
        lines = []
        for index in range(0, len(values), per_line):
            chunk = ", ".join(str(value) for value in values[index:index + per_line])
            lines.append(f"    {chunk},")
        return f"static const {ctype} {name_}[] = {{\n" + "\n".join(lines) + "\n};\n\n"

    data_text = array(f"{name}_data", list(data), "uint8_t", 20)
    offsets_text = array(f"{name}_offsets", offsets, "uint16_t", 12)
    widths_text = array(f"{name}_widths", widths, "uint8_t", 20)
    definition = (
        f"{data_text}{offsets_text}{widths_text}"
        f"const UiFont {name} = {{{height}U, {name}_data, {name}_offsets, {name}_widths}};\n\n"
    )
    return height, definition


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output-header", default="firmware/include/ui_font.h")
    parser.add_argument("--output-source", default="firmware/src/ui_fonts.c")
    args = parser.parse_args()

    definitions = [emit_font(name, path, size, sample) for name, path, size, sample in SPECS]

    header = """#ifndef PARCELSENSE_UI_FONT_H
#define PARCELSENSE_UI_FONT_H

#include <stdint.h>

typedef struct {
    uint8_t height;
    const uint8_t *data;
    const uint16_t *offsets;
    const uint8_t *widths;
} UiFont;

extern const UiFont ui_font_title;
extern const UiFont ui_font_state;
extern const UiFont ui_font_body;
extern const UiFont ui_font_small;
extern const UiFont ui_font_tiny;

#endif
"""
    source = '#include "ui_font.h"\n\n' + "".join(definition for _, definition in definitions)
    Path(args.output_header).parent.mkdir(parents=True, exist_ok=True)
    Path(args.output_header).write_text(header, encoding="utf-8")
    Path(args.output_source).parent.mkdir(parents=True, exist_ok=True)
    Path(args.output_source).write_text(source, encoding="utf-8")
    print(f"wrote {args.output_header} and {args.output_source}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
