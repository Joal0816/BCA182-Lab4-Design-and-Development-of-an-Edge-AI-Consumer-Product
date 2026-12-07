#!/usr/bin/env python3
"""Generate the report's Sense -> Process -> Infer -> Act -> Record diagram."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

W, H = 1400, 320
BG = "#FFFFFF"
INK = "#102A43"
MUTED = "#486581"
ACCENT = "#0E7490"
PANEL = "#F0F4F8"
BORDER = "#BCCCDC"
FONT = r"C:\Windows\Fonts\DejaVuSans.ttf"
BOLD = r"C:\Windows\Fonts\DejaVuSans-Bold.ttf"
title = ImageFont.truetype(BOLD, 24)
head = ImageFont.truetype(BOLD, 17)
body = ImageFont.truetype(FONT, 14)
small = ImageFont.truetype(FONT, 12)

img = Image.new("RGB", (W, H), BG)
d = ImageDraw.Draw(img)
boxes = [
    ("SENSE", "ICM20608 50 Hz\nAP3216C proximity\nAHT21 context"),
    ("PROCESS", "validate samples\n100-sample window\n24 features"),
    ("INFER", "compact tree\non STM32F407\noffline"),
    ("ACT", "LCD state card\nLED matrix / buzzer\nbuttons"),
    ("RECORD", "session/trial CSV\ndiagnostic RAM log\ntimings"),
]
bw, bh, gap = 230, 130, 35
x0 = (W - (bw * len(boxes) + gap * (len(boxes) - 1))) // 2
for index, (name, lines) in enumerate(boxes):
    x = x0 + index * (bw + gap)
    y = 92
    d.rectangle((x, y, x + bw, y + bh), fill=PANEL, outline=BORDER, width=2)
    d.rectangle((x, y, x + bw, y + 8), fill=ACCENT)
    d.text((x + 16, y + 20), name, font=head, fill=ACCENT)
    for row, line in enumerate(lines.split("\n")):
        d.text((x + 16, y + 50 + row * 22), line, font=body, fill=INK)
    if index < len(boxes) - 1:
        ax = x + bw + 4
        ay = y + bh // 2
        d.line((ax, ay, ax + gap - 8, ay), fill=MUTED, width=3)
        d.polygon(((ax + gap - 8, ay - 6), (ax + gap - 8, ay + 6), (ax + gap, ay)), fill=MUTED)

d.text((x0, 34), "ParcelSense AI — Sense → Process → Infer → Act → Record", font=title, fill=INK)
d.text((x0, 240), "sampling: 50 Hz · window: 2 s / 100 samples · inference and feedback stay on the STM32F407 · no network",
       font=small, fill=MUTED)
img.save("docs/block_diagram.png")
print("wrote docs/block_diagram.png", img.size)
