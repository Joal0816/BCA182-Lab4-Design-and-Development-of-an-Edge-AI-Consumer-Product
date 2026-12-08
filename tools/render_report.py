#!/usr/bin/env python3
"""Render the Laboratory Activity 4 Markdown report to a polished PDF."""
from __future__ import annotations

import posixpath
import re
import sys
import urllib.parse
from pathlib import Path

from reportlab.lib import colors
from reportlab.lib.enums import TA_LEFT
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle
from reportlab.lib.units import mm
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.platypus import (Image, KeepTogether, PageBreak, Paragraph,
                                Preformatted, SimpleDocTemplate, Spacer, Table,
                                TableStyle)

FONT_DIR = Path(r"C:\Windows\Fonts")
pdfmetrics.registerFont(TTFont("DejaVu", str(FONT_DIR / "DejaVuSans.ttf")))
pdfmetrics.registerFont(TTFont("DejaVu-Bold", str(FONT_DIR / "DejaVuSans-Bold.ttf")))
pdfmetrics.registerFont(TTFont("DejaVu-Oblique", str(FONT_DIR / "DejaVuSans-Oblique.ttf")))
pdfmetrics.registerFont(TTFont("DejaVu-BoldOblique", str(FONT_DIR / "DejaVuSans-BoldOblique.ttf")))
pdfmetrics.registerFont(TTFont("DejaVuMono", str(FONT_DIR / "DejaVuSansMono.ttf")))
pdfmetrics.registerFontFamily("DejaVu", normal="DejaVu", bold="DejaVu-Bold",
                              italic="DejaVu-Oblique", boldItalic="DejaVu-BoldOblique")

INK = colors.HexColor("#102A43")
MUTED = colors.HexColor("#486581")
ACCENT = colors.HexColor("#0E7490")
RULE = colors.HexColor("#BCCCDC")
PANEL = colors.HexColor("#F0F4F8")

STYLES = {
    "title": ParagraphStyle("title", fontName="DejaVu-Bold", fontSize=20, leading=24,
                            textColor=INK, spaceAfter=6),
    "h1": ParagraphStyle("h1", fontName="DejaVu-Bold", fontSize=14.5, leading=18,
                         textColor=ACCENT, spaceBefore=12, spaceAfter=5),
    "h2": ParagraphStyle("h2", fontName="DejaVu-Bold", fontSize=12, leading=15,
                         textColor=INK, spaceBefore=10, spaceAfter=4),
    "h3": ParagraphStyle("h3", fontName="DejaVu-Bold", fontSize=10.5, leading=13,
                         textColor=INK, spaceBefore=8, spaceAfter=3),
    "body": ParagraphStyle("body", fontName="DejaVu", fontSize=9.4, leading=13,
                           textColor=INK, spaceAfter=5, alignment=TA_LEFT),
    "bullet": ParagraphStyle("bullet", fontName="DejaVu", fontSize=9.4, leading=13,
                             textColor=INK, leftIndent=12, bulletIndent=2, spaceAfter=2),
    "quote": ParagraphStyle("quote", fontName="DejaVu-Oblique", fontSize=9.2, leading=12.5,
                            textColor=MUTED, leftIndent=12, spaceAfter=5),
    "code": ParagraphStyle("code", fontName="DejaVuMono", fontSize=7.8, leading=9.8,
                           textColor=INK, backColor=PANEL, borderPadding=4,
                           leftIndent=6, spaceBefore=3, spaceAfter=6),
    "cell": ParagraphStyle("cell", fontName="DejaVu", fontSize=7.6, leading=9.6,
                           textColor=INK),
    "head": ParagraphStyle("head", fontName="DejaVu-Bold", fontSize=7.6, leading=9.6,
                           textColor=INK),
}


REPO_BLOB = ("https://github.com/Joal0816/"
             "BCA182-Lab4-Design-and-Development-of-an-Edge-AI-Consumer-Product/blob/master/")


def absolute_link(target: str) -> str:
    """Relative markdown links only resolve inside the repo; point them at GitHub."""
    if re.match(r"^(?:[a-z]+:|#)", target):
        return target
    resolved = posixpath.normpath(posixpath.join("docs", target))
    return REPO_BLOB + urllib.parse.quote(resolved)


def inline(text: str) -> str:
    text = text.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
    text = re.sub(r"\*\*(.+?)\*\*", r"<b>\1</b>", text)
    text = re.sub(r"(?<!\*)\*(?!\*)(.+?)(?<!\*)\*(?!\*)", r"<i>\1</i>", text)
    text = re.sub(r"`(.+?)`", r'<font face="DejaVuMono" size="8">\1</font>', text)
    text = re.sub(r"\[([^\]]+)\]\(([^)]+)\)",
                  lambda m: f'<link href="{absolute_link(m.group(2)).replace(chr(34), "%22")}">{m.group(1)}</link>',
                  text)
    return text


def table_from_lines(lines: list[str], width: float) -> Table:
    rows = []
    for line in lines:
        cells = [cell.strip() for cell in line.strip().strip("|").split("|")]
        if all(re.fullmatch(r":?-{2,}:?", cell or "") for cell in cells):
            continue
        rows.append(cells)
    if not rows:
        return Table([])
    columns = max(len(row) for row in rows)
    rows = [row + [""] * (columns - len(row)) for row in rows]
    data = [[Paragraph(inline(cell), STYLES["head"] if index == 0 else STYLES["cell"])
             for cell in row] for index, row in enumerate(rows)]
    table = Table(data, colWidths=[width / columns] * columns, repeatRows=1, hAlign="LEFT")
    table.setStyle(TableStyle([
        ("BACKGROUND", (0, 0), (-1, 0), colors.HexColor("#E6EEF6")),
        ("TEXTCOLOR", (0, 0), (-1, 0), INK),
        ("GRID", (0, 0), (-1, -1), 0.25, RULE),
        ("VALIGN", (0, 0), (-1, -1), "TOP"),
        ("LEFTPADDING", (0, 0), (-1, -1), 3),
        ("RIGHTPADDING", (0, 0), (-1, -1), 3),
        ("TOPPADDING", (0, 0), (-1, -1), 2.5),
        ("BOTTOMPADDING", (0, 0), (-1, -1), 2.5),
    ]))
    return table


def build_story(source: str, width: float, source_dir: Path):
    lines = source.splitlines()
    story = []
    index = 0
    while index < len(lines):
        line = lines[index]
        if not line.strip():
            index += 1
            continue
        if line.strip() in ("<!-- pagebreak -->", "\\pagebreak"):
            story.append(PageBreak())
            index += 1
            continue
        image_match = re.match(r"!\[[^\]]*\]\(([^)]+)\)\s*$", line.strip())
        if image_match:
            image_path = (source_dir / image_match.group(1)).resolve()
            if image_path.is_file():
                from PIL import Image as PILImage
                with PILImage.open(image_path) as probe:
                    image_width, image_height = probe.size
                display_height = width * image_height / image_width
                story.append(Spacer(1, 4))
                story.append(Image(str(image_path), width=width, height=display_height))
                story.append(Spacer(1, 6))
            index += 1
            continue
        if line.startswith("```"):
            code = []
            index += 1
            while index < len(lines) and not lines[index].startswith("```"):
                code.append(lines[index])
                index += 1
            index += 1
            story.append(Preformatted("\n".join(code), STYLES["code"]))
            continue
        if line.lstrip().startswith("|"):
            table_lines = []
            while index < len(lines) and lines[index].lstrip().startswith("|"):
                table_lines.append(lines[index])
                index += 1
            story.append(table_from_lines(table_lines, width))
            story.append(Spacer(1, 4))
            continue
        heading = re.match(r"^(#{1,3})\s+(.*)$", line)
        if heading:
            level = len(heading.group(1))
            style = {1: "h1", 2: "h2", 3: "h3"}[level]
            story.append(Paragraph(inline(heading.group(2)), STYLES[style]))
            index += 1
            continue
        if re.match(r"^\s*[-*]\s+", line):
            story.append(Paragraph("• " + inline(re.sub(r"^\s*[-*]\s+", "", line)),
                                   STYLES["bullet"]))
            index += 1
            continue
        if re.match(r"^\s*\d+\.\s+", line):
            story.append(Paragraph(inline(line.strip()), STYLES["bullet"]))
            index += 1
            continue
        if line.startswith(">"):
            story.append(Paragraph(inline(line.lstrip("> ").strip()), STYLES["quote"]))
            index += 1
            continue
        if line.strip() in ("---", "***"):
            story.append(Paragraph('<hr width="100%" color="#BCCCDC"/>', STYLES["body"]))
            index += 1
            continue
        paragraph = [line.strip()]
        index += 1
        while index < len(lines):
            candidate = lines[index]
            if (not candidate.strip() or candidate.startswith("#") or
                    candidate.lstrip().startswith("|") or
                    candidate.startswith("```") or
                    re.match(r"^\s*[-*]\s+", candidate) or
                    re.match(r"^\s*\d+\.\s+", candidate) or
                    candidate.startswith(">")):
                break
            paragraph.append(candidate.strip())
            index += 1
        story.append(Paragraph(inline(" ".join(paragraph)), STYLES["body"]))
    return story


def main() -> int:
    source = Path("docs/BCA182_Lab4_Report.md")
    output = Path("docs/BCA182_Lab4_Report.pdf")
    if len(sys.argv) > 1:
        source = Path(sys.argv[1])
    if len(sys.argv) > 2:
        output = Path(sys.argv[2])
    text = source.read_text(encoding="utf-8")
    doc = SimpleDocTemplate(str(output), pagesize=A4,
                            leftMargin=17 * mm, rightMargin=17 * mm,
                            topMargin=18 * mm, bottomMargin=16 * mm,
                            title="ParcelSense AI — BCA182 Laboratory Activity 4",
                            author="ParcelSense AI")
    width = A4[0] - 34 * mm

    def footer(canvas, doc_):
        canvas.saveState()
        canvas.setFont("DejaVu", 7.5)
        canvas.setFillColor(MUTED)
        canvas.drawString(17 * mm, 9 * mm, "ParcelSense AI — BCA182 Laboratory Activity No. 4")
        canvas.drawRightString(A4[0] - 17 * mm, 9 * mm, f"Page {doc_.page}")
        canvas.restoreState()

    story = build_story(text, width, source.parent)
    grouped = []
    position = 0
    while position < len(story):
        current = story[position]
        following = story[position + 1] if position + 1 < len(story) else None
        if (isinstance(current, Paragraph) and getattr(current.style, "name", "") == "body"
                and isinstance(following, Table)
                and len(getattr(following, "_cellvalues", [])) <= 5):
            grouped.append(KeepTogether([current, following]))
            position += 2
        else:
            grouped.append(current)
            position += 1
    doc.build(grouped, onFirstPage=footer, onLaterPages=footer)
    print(f"wrote {output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
