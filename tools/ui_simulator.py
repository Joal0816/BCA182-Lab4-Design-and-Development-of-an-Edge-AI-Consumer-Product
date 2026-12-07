#!/usr/bin/env python3
"""Render the exact C LCD font bitmaps and page layout to a PNG.

This is not a generic mockup: it parses firmware/src/ui_fonts.c and reproduces
the C fill/line/circle/text primitives and page coordinates. Use it to catch
glyph packing, clipping, and overlap bugs before flashing.
"""
from __future__ import annotations

import re
from pathlib import Path

from PIL import Image, ImageDraw

W = H = 240
SCALE = 3

PALETTE = {
    "BG": 0x0884,
    "PANEL": 0x10E5,
    "HEADER": 0x08A5,
    "ACCENT": 0x269D,
    "GREEN": 0x262B,
    "AMBER": 0xF4E1,
    "RED": 0xEA28,
    "TEXT": 0xFFDF,
    "MUTED": 0x9517,
    "SLATE": 0x320A,
    "WHITE": 0xFFFF,
}


def rgb565(value: int) -> tuple[int, int, int]:
    return (((value >> 11) & 0x1F) * 255 // 31,
            ((value >> 5) & 0x3F) * 255 // 63,
            (value & 0x1F) * 255 // 31)


COLORS = {name: rgb565(value) for name, value in PALETTE.items()}


def parse_fonts():
    source = Path("firmware/src/ui_fonts.c").read_text(encoding="utf-8")
    fonts = {}
    for name in ("title", "state", "body", "small", "tiny"):
        def array(suffix: str) -> list[int]:
            match = re.search(
                rf"ui_font_{name}_{suffix}\[\]\s*=\s*\{{(.*?)\}};",
                source, re.S,
            )
            if not match:
                raise RuntimeError(f"missing ui_font_{name}_{suffix}")
            return [int(item) for item in re.findall(r"\d+", match.group(1))]

        height_match = re.search(
            rf"const UiFont ui_font_{name}\s*=\s*\{{\s*(\d+)U,", source
        )
        if not height_match:
            raise RuntimeError(f"missing height for ui_font_{name}")
        fonts[name] = {
            "height": int(height_match.group(1)),
            "data": array("data"),
            "offsets": array("offsets"),
            "widths": array("widths"),
        }
    return fonts


FONTS = parse_fonts()


class Screen:
    def __init__(self):
        self.image = Image.new("RGB", (W, H), COLORS["BG"])
        self.draw = ImageDraw.Draw(self.image)

    def fill_rect(self, x0, y0, x1, y1, color):
        if x0 >= W or y0 >= H:
            return
        x1 = min(x1, W - 1)
        y1 = min(y1, H - 1)
        self.draw.rectangle((x0, y0, x1, y1), fill=color)

    def rect(self, x0, y0, x1, y1, color):
        self.draw.rectangle((x0, y0, x1, y1), outline=color, width=1)

    def line(self, x0, y0, x1, y1, color):
        self.draw.line((x0, y0, x1, y1), fill=color, width=1)

    def fill_circle(self, cx, cy, radius, color):
        self.draw.ellipse((cx - radius, cy - radius, cx + radius, cy + radius),
                          fill=color)

    def font_width(self, name, text):
        font = FONTS[name]
        width = 0
        for ch in text:
            code = ord(ch)
            if code < 32 or code > 126:
                code = ord("?")
            width += font["widths"][code - 32] + 1
        return max(0, width - 1)

    def text(self, x, y, fg, bg, text, name):
        font = FONTS[name]
        height = font["height"]
        for ch in text:
            code = ord(ch)
            if code < 32 or code > 126:
                code = ord("?")
            width = font["widths"][code - 32]
            if width == 0 or x >= W:
                x += width + 1
                continue
            if x + width > W:
                break
            offset = font["offsets"][code - 32]
            bpr = (width + 7) // 8
            for row in range(height):
                for column in range(width):
                    value = font["data"][offset + row * bpr + column // 8]
                    on = value & (0x80 >> (column % 8))
                    self.image.putpixel((x + column, y + row), fg if on else bg)
            x += width + 1

    def text_centered(self, y, fg, bg, text, name):
        width = self.font_width(name, text)
        x = (W - width) // 2 if width < W else 0
        self.text(x, y, fg, bg, text, name)

    def text_right(self, right, y, fg, bg, text, name):
        width = self.font_width(name, text)
        self.text(max(0, right - width), y, fg, bg, text, name)


def header(screen, title):
    screen.fill_rect(0, 0, W - 1, 43, COLORS["HEADER"])
    screen.text(12, 10, COLORS["TEXT"], COLORS["HEADER"], title, "title")
    screen.fill_rect(202, 11, 232, 33, COLORS["ACCENT"])
    width = screen.font_width("state", "AI")
    screen.text(202 + (31 - width) // 2, 11, COLORS["BG"], COLORS["ACCENT"],
                "AI", "state")
    screen.fill_rect(0, 44, W - 1, 45, COLORS["ACCENT"])


def footer(screen, hints, page):
    screen.fill_rect(0, 217, W - 1, H - 1, COLORS["HEADER"])
    screen.fill_rect(0, 217, W - 1, 218, COLORS["SLATE"])
    screen.text(12, 222, COLORS["MUTED"], COLORS["HEADER"], hints, "tiny")
    for index in range(3):
        screen.fill_circle(215 + index * 7, 226, 2,
                           COLORS["ACCENT"] if index == page else COLORS["SLATE"])


def icon_package_large(s, x, y, color):
    s.rect(x + 2, y + 7, x + 21, y + 21, color)
    s.line(x + 2, y + 7, x + 12, y + 2, color)
    s.line(x + 12, y + 2, x + 21, y + 7, color)
    s.line(x + 12, y + 2, x + 12, y + 21, color)


def icon_warning_large(s, x, y, color):
    s.line(x + 12, y + 2, x + 23, y + 22, color)
    s.line(x + 23, y + 22, x + 1, y + 22, color)
    s.line(x + 1, y + 22, x + 12, y + 2, color)
    s.line(x + 12, y + 9, x + 12, y + 15, color)
    s.fill_rect(x + 11, y + 18, x + 13, y + 20, color)


def icon_check_large(s, x, y, color):
    s.fill_circle(x + 12, y + 12, 10, color)
    s.fill_circle(x + 12, y + 12, 8, COLORS["PANEL"])
    s.line(x + 7, y + 12, x + 11, y + 16, color)
    s.line(x + 11, y + 16, x + 18, y + 8, color)


def icon_wave_large(s, x, y, color):
    for index in range(3):
        base = y + 6 + index * 6
        s.line(x + 2, base, x + 7, base - 3, color)
        s.line(x + 7, base - 3, x + 12, base, color)
        s.line(x + 12, base, x + 17, base - 3, color)
        s.line(x + 17, base - 3, x + 22, base, color)


def icon_thermo_small(s, x, y, color):
    s.rect(x + 5, y + 1, x + 8, y + 9, color)
    s.fill_circle(x + 6, y + 11, 3, color)
    s.line(x + 6, y + 4, x + 6, y + 9, color)


def icon_drop_small(s, x, y, color):
    s.fill_circle(x + 7, y + 9, 4, color)
    s.line(x + 3, y + 7, x + 7, y + 2, color)
    s.line(x + 7, y + 2, x + 11, y + 7, color)


def icon_sun_small(s, x, y, color):
    s.rect(x + 4, y + 4, x + 10, y + 10, color)
    s.line(x + 7, y + 1, x + 7, y + 3, color)
    s.line(x + 7, y + 11, x + 7, y + 13, color)
    s.line(x + 1, y + 7, x + 3, y + 7, color)
    s.line(x + 11, y + 7, x + 13, y + 7, color)


def icon_package_small(s, x, y, color):
    s.rect(x + 2, y + 4, x + 11, y + 12, color)
    s.line(x + 2, y + 4, x + 7, y + 1, color)
    s.line(x + 7, y + 1, x + 11, y + 4, color)
    s.line(x + 7, y + 1, x + 7, y + 12, color)


def draw_state_icon(screen, icon, x, y, color):
    if icon == "package":
        icon_package_large(screen, x, y, color)
    elif icon == "warning":
        icon_warning_large(screen, x, y, color)
    elif icon == "check":
        icon_check_large(screen, x, y, color)
    else:
        icon_wave_large(screen, x, y, color)


def state_style(state, valid):
    if state == "NO PACKAGE":
        return "amber", "Move package closer", "package"
    if not valid:
        return "accent", "Waiting for model", "warning"
    if state == "STABLE":
        return "green", "Package steady", "check"
    if state in ("NORMAL", "NORMAL HANDLING"):
        return "amber", "Normal handling", "wave"
    if state in ("ROUGH", "ROUGH HANDLING"):
        return "red", "Rough handling", "warning"
    return "accent", "Waiting for model", "warning"


def draw_row(screen, y, label, value, value_color, icon, icon_color):
    screen.fill_rect(8, y, W - 8, y + 18, COLORS["PANEL"])
    screen.rect(8, y, W - 8, y + 18, COLORS["SLATE"])
    icon(screen, 12, y + 2, icon_color)
    screen.text(32, y + 1, COLORS["MUTED"], COLORS["PANEL"], label, "body")
    screen.text_right(226, y + 1, value_color, COLORS["PANEL"], value, "body")


def status_page():
    s = Screen()
    header(s, "PARCELSENSE")
    color, subtext, icon = state_style("NO PACKAGE", False)
    s.fill_rect(8, 52, W - 8, 120, COLORS["PANEL"])
    s.rect(8, 52, W - 8, 120, COLORS["SLATE"])
    s.fill_rect(8, 52, 12, 120, COLORS[color.upper()])
    draw_state_icon(s, icon, 22, 72, COLORS[color.upper()])
    s.text(56, 60, COLORS[color.upper()], COLORS["PANEL"], "NO PACKAGE", "state")
    s.text(56, 92, COLORS["MUTED"], COLORS["PANEL"], subtext, "small")
    draw_row(s, 128, "TEMP", "29.6 C", COLORS["TEXT"], icon_thermo_small, COLORS["RED"])
    draw_row(s, 148, "HUM", "88.1 %", COLORS["TEXT"], icon_drop_small, COLORS["ACCENT"])
    draw_row(s, 168, "LIGHT", "0.7 LUX", COLORS["TEXT"], icon_sun_small, COLORS["AMBER"])
    draw_row(s, 188, "PKG", "NONE (5)", COLORS["AMBER"], icon_package_small, COLORS["AMBER"])
    footer(s, "K2 PAGE   K1 MUTE   WKUP BEEP", 0)
    return s.image


def diagnostics_page():
    s = Screen()
    header(s, "DIAGNOSTICS")
    modules = (
        ("ICM20608", "READY", "GREEN"),
        ("AP3216C", "READY", "GREEN"),
        ("AHT21", "READY", "GREEN"),
        ("DISPLAY", "READY", "GREEN"),
        ("LEDS", "READY", "GREEN"),
        ("BUZZER", "READY", "GREEN"),
        ("BUTTONS", "READY", "GREEN"),
    )
    for index, (name, status, color) in enumerate(modules):
        y = 56 + index * 20
        s.fill_rect(8, y, W - 8, y + 18, COLORS["PANEL"])
        s.rect(8, y, W - 8, y + 18, COLORS["SLATE"])
        s.fill_circle(17, y + 8, 3, COLORS[color])
        s.text(28, y + 1, COLORS["TEXT"], COLORS["PANEL"], name, "body")
        s.text_right(226, y + 1, COLORS[color], COLORS["PANEL"], status, "body")
    footer(s, "K2 NEXT   WKUP BEEP", 1)
    return s.image


def controls_page():
    s = Screen()
    header(s, "CONTROLS")
    rows = (("KEY0", "ACKNOWLEDGE"), ("KEY1", "MUTE / UNMUTE"),
            ("KEY2", "NEXT PAGE"), ("WKUP", "TEST BEEP"))
    for index, (key, action) in enumerate(rows):
        y = 56 + index * 28
        s.fill_rect(8, y, W - 8, y + 19, COLORS["PANEL"])
        s.rect(8, y, W - 8, y + 19, COLORS["SLATE"])
        s.fill_rect(12, y + 1, 56, y + 17, COLORS["SLATE"])
        width = s.font_width("body", key)
        s.text(12 + (44 - width) // 2, y + 1, COLORS["ACCENT"], COLORS["SLATE"], key, "body")
        s.text(64, y + 1, COLORS["TEXT"], COLORS["PANEL"], action, "body")
    s.text_centered(184, COLORS["MUTED"], COLORS["BG"],
                    "LOCAL INFERENCE - NO NETWORK", "small")
    footer(s, "K2 NEXT   WKUP BEEP", 2)
    return s.image



def capture_page():
    s = Screen()
    label = "Normal Handling"
    trial = "NORMAL_HANDLING_02"
    window, windows, percent, phase = 3, 8, 37, "RECORDING"
    s.fill_rect(0, 0, W - 1, 43, COLORS["HEADER"])
    s.text(12, 10, COLORS["TEXT"], COLORS["HEADER"], "CAPTURE", "title")
    s.fill_rect(202, 11, 232, 33, COLORS["ACCENT"])
    width = s.font_width("state", "AI")
    s.text(202 + (31 - width) // 2, 11, COLORS["BG"], COLORS["ACCENT"], "AI", "state")
    s.fill_rect(0, 44, W - 1, 45, COLORS["ACCENT"])
    s.fill_rect(0, 46, W - 1, 216, COLORS["BG"])
    s.text_centered(56, COLORS["AMBER"], COLORS["BG"], label, "state")
    s.text_centered(84, COLORS["MUTED"], COLORS["BG"], "GENTLE LIFT / TILT", "small")
    s.text_centered(110, COLORS["TEXT"], COLORS["BG"], f"TRIAL {trial}", "small")
    s.text_centered(130, COLORS["MUTED"], COLORS["BG"], f"WINDOW {window}/{windows}", "body")
    s.text_centered(156, COLORS["ACCENT"], COLORS["BG"], phase, "state")
    s.rect(8, 186, W - 8, 200, COLORS["SLATE"])
    s.fill_rect(10, 188, 10 + 220 * percent // 100, 198, COLORS["ACCENT"])
    s.text_centered(202, COLORS["MUTED"], COLORS["BG"], f"{percent}%", "tiny")
    s.fill_rect(0, 217, W - 1, H - 1, COLORS["HEADER"])
    s.fill_rect(0, 217, W - 1, 218, COLORS["SLATE"])
    s.text(12, 222, COLORS["MUTED"], COLORS["HEADER"], "CAPTURE ACTIVE", "tiny")
    s.text_right(232, 222, COLORS["MUTED"], COLORS["HEADER"], "DO NOT UNPLUG", "tiny")
    return s.image

def main():
    pages = [status_page(), diagnostics_page(), controls_page(), capture_page()]
    sheet = Image.new("RGB", (W * 4, H), COLORS["BG"])
    for index, page in enumerate(pages):
        sheet.paste(page, (index * W, 0))
    sheet = sheet.resize((W * 4 * SCALE, H * SCALE), Image.Resampling.NEAREST)
    output = Path("docs/ui_simulator.png")
    output.parent.mkdir(parents=True, exist_ok=True)
    sheet.save(output)
    print(output, sheet.size)


if __name__ == "__main__":
    main()
