"""Render the title/chapter cards for the ParcelSense evidence videos.

Design tokens are sampled from the existing lab film so the new cards match it.
Outputs PNGs to .local/video_cards/ (git-ignored working directory).
"""

from __future__ import annotations

import subprocess
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / ".local" / "video_cards"
FONTS = Path("C:/Windows/Fonts")

BG = (9, 19, 26)
WHITE = (237, 243, 247)
MUTED = (148, 163, 184)
DIM = (100, 116, 139)
TEAL = (78, 222, 196)
LINE = (20, 30, 37)
BORDER = (28, 40, 51)

W, H = 1920, 1080
LEFT = 80
RIGHT = 1180

# Film beat panel, measured from ParcelSense_Lab4_Final.mp4.
PANEL = (1248, 48, 1812, 1032)
REEL_VIDEO = (234, 200, 1685, 1016)
PANEL_RADIUS = 14


def font(name: str, size: int) -> ImageFont.FreeTypeFont:
    return ImageFont.truetype(str(FONTS / name), size)


def tracked(
    draw: ImageDraw.ImageDraw,
    xy: tuple[int, int],
    text: str,
    fnt: ImageFont.FreeTypeFont,
    fill: tuple[int, int, int],
    tracking: float = 0.0,
) -> int:
    """Draw text with explicit letter spacing; returns the end x."""
    x, y = xy
    for ch in text:
        draw.text((x, y), ch, font=fnt, fill=fill)
        x += draw.textlength(ch, font=fnt) + tracking
    return int(x)


def canvas() -> tuple[Image.Image, ImageDraw.ImageDraw]:
    im = Image.new("RGB", (W, H), BG)
    d = ImageDraw.Draw(im)
    # Faint vertical rules, matching the film's grid.
    for x in range(0, W, 96):
        d.line([(x, 0), (x, H)], fill=(11, 22, 29))
    return im, d


def chrome(d: ImageDraw.ImageDraw, right_label: str) -> None:
    tracked(d, (LEFT, 54), "PARCELSENSE", font("segoeuib.ttf", 26), WHITE, 1.6)
    f = font("consola.ttf", 19)
    tw = d.textlength(right_label, font=f)
    d.text((RIGHT - tw, 60), right_label, font=f, fill=DIM)
    d.line([(LEFT, 101), (RIGHT, 101)], fill=LINE, width=2)


def panel_outline(im: Image.Image, box: tuple[int, int, int, int], radius: int = PANEL_RADIUS) -> None:
    ImageDraw.Draw(im).rounded_rectangle(box, radius=radius, outline=BORDER, width=2)


def beat_card() -> Image.Image:
    """The 16 s offline beat appended to the lab film."""
    im, d = canvas()
    chrome(d, "BCA182 / LAB 04")
    tracked(d, (LEFT, 160), "07 / OFFLINE PROOF", font("segoeuib.ttf", 18), TEAL, 3.0)

    head = font("segoeuib.ttf", 62)
    d.text((LEFT, 208), "No network.", font=head, fill=WHITE)
    d.text((LEFT, 282), "Ever.", font=head, fill=WHITE)

    body = font("segoeui.ttf", 29)
    lines = [
        "Same board, same model. Power comes from a pocket",
        "power bank, not the laptop. The laptop shows no",
        "network connection. Inference never leaves the MCU.",
    ]
    for i, line in enumerate(lines):
        d.text((LEFT, 386 + i * 42), line, font=body, fill=MUTED)

    d.line([(LEFT, 546), (RIGHT, 546)], fill=LINE, width=2)

    num = font("segoeuib.ttf", 44)
    lab = font("segoeui.ttf", 18)
    for x, value, label in (
        (LEFT, "3:03", "Unbroken run on battery"),
        (LEFT + 520, "450", "Offline inferences, 15-min soak"),
    ):
        d.text((x, 572), value, font=num, fill=TEAL)
        d.text((x, 630), label, font=lab, fill=MUTED)

    inset_box = (LEFT, 676, LEFT + 384, 676 + 216)
    src = ROOT / "evidence" / "hardware" / "ParcelSense_Offline_PowerBank_2026-12-08.mp4"
    tmp = OUT / "_inset.png"
    subprocess.run(
        [
            "ffmpeg", "-v", "error", "-y", "-ss", "19.8", "-i", str(src),
            "-frames:v", "1", "-vf", "scale=384:216:flags=lanczos", str(tmp),
        ],
        check=True,
    )
    im.paste(Image.open(tmp).convert("RGB"), (inset_box[0], inset_box[1]))
    ImageDraw.Draw(im).rectangle(inset_box, outline=BORDER, width=2)

    cap = font("segoeui.ttf", 17)
    d.text((LEFT, 902), "Power bank feeding the board; no host link.", font=cap, fill=DIM)

    tracked(d, (LEFT, 966), "BATTERY-POWERED FOOTAGE / REAL STATES / AUDIO GATED TO DEVICE SOUNDS",
            font("consola.ttf", 15), DIM, 1.2)

    panel_outline(im, PANEL)
    return im


def intro_card() -> Image.Image:
    im, d = canvas()
    chrome(d, "BCA182 / LAB 04")
    tracked(d, (LEFT, 160), "OFFLINE DEMONSTRATION", font("segoeuib.ttf", 18), TEAL, 3.0)

    head = font("segoeuib.ttf", 62)
    d.text((LEFT, 208), "Five minutes.", font=head, fill=WHITE)
    d.text((LEFT, 282), "Unplugged.", font=head, fill=WHITE)

    body = font("segoeui.ttf", 27)
    for i, line in enumerate(
        [
            "One board on a power bank: a single unbroken",
            "5:05 take, then two clips recorded earlier",
            "and labelled at capture.",
        ]
    ):
        d.text((LEFT, 386 + i * 40), line, font=body, fill=MUTED)

    d.line([(LEFT, 546), (RIGHT, 546)], fill=LINE, width=2)

    row = font("consola.ttf", 20)
    chapters = [
        ("01", "0:07", "Battery run - 5:05 unbroken", TEAL),
        ("02", "5:12", "Service paging - supplementary", MUTED),
        ("03", "5:22", "Handling states - supplementary", MUTED),
    ]
    for i, (n, t, label, colour) in enumerate(chapters):
        y = 578 + i * 52
        d.text((LEFT, y), n, font=row, fill=TEAL)
        d.text((LEFT + 46, y), t, font=row, fill=DIM)
        d.text((LEFT + 150, y), label, font=row, fill=colour)

    tracked(d, (LEFT, 966), "REAL BOARD / NO SIMULATED STATES / AUDIO GATED TO DEVICE SOUNDS",
            font("consola.ttf", 15), DIM, 1.2)
    return im


def reel_bg() -> Image.Image:
    """Background held under every reel chapter; the clip is composited by ffmpeg."""
    im, d = canvas()
    chrome(d, "BCA182 / LAB 04")
    panel_outline(im, REEL_VIDEO, radius=12)
    return im


def chapter_band(title: str, meta: str) -> Image.Image:
    """Label strip above the reel's video area."""
    w = REEL_VIDEO[2] - REEL_VIDEO[0]
    im = Image.new("RGBA", (w, 56), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    tracked(d, (0, 6), title, font("segoeuib.ttf", 20), TEAL + (255,), 2.4)
    f = font("consola.ttf", 18)
    tw = d.textlength(meta, font=f)
    d.text((w - tw, 10), meta, font=f, fill=DIM + (255,))
    return im


def main() -> None:
    OUT.mkdir(parents=True, exist_ok=True)
    beat_card().save(OUT / "beat.png")
    intro_card().save(OUT / "reel_intro.png")
    reel_bg().save(OUT / "reel_bg.png")
    chapter_band("01 / BATTERY RUN - NETWORK DISABLED", "5:05 UNBROKEN").save(OUT / "band1.png")
    chapter_band("02 / SERVICE PAGING - SUPPLEMENTARY", "CAPTURED ON LAPTOP POWER").save(OUT / "band2.png")
    chapter_band("03 / HANDLING STATES - SUPPLEMENTARY", "CAPTURED ON LAPTOP POWER").save(OUT / "band3.png")
    chapter_band("04 / BRING-UP AND FLASHING - SUPPLEMENTARY", "CAPTURED ON LAPTOP POWER").save(OUT / "band4.png")
    print(f"cards -> {OUT}")


if __name__ == "__main__":
    main()
