"""Draw the three coins as a colour font, so they go inside any text.

    pip install fonttools
    python tools/art/gen_font_coins.py      # -> client/assets/font/Coins.ttf

Each coin is one character of the private use area: U+E000 gold, U+E001
silver, U+E002 copper. The client writes them through MONEY_GOLD, MONEY_SILVER
and MONEY_COPPER (client/i18n/es.json). Each has its own mark, so they
are told apart by more than their colour: the castle of Castile on the dobla,
a crown on the real and a cross on the cornado (docs/sistemas/11).

The colours are layers (COLR/CPAL version 0, what FreeType draws).
"""

from __future__ import annotations

import math
from pathlib import Path

from fontTools.colorLib.builder import buildCOLR, buildCPAL
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen

OUT = Path(__file__).resolve().parents[2] / "client/assets/font/Coins.ttf"
EM = 1000
RADIUS = 430
CENTER = (470, 315)  # the middle of the digits of Baloo 2
ADVANCE = 940
INK = "2a1c36"
# rim, face, shine, mark
COINS = {
    "gold": (0xE000, "c47a12", "f3b93b", "ffe58f", "8a4d06"),
    "silver": (0xE001, "7f8ba3", "c9d3e2", "f7fbff", "56617a"),
    "copper": (0xE002, "93431f", "d57f48", "f7b788", "6b2b10"),
}


def circle(radius: float, dx: float = 0, dy: float = 0) -> list[tuple[float, float]]:
    return arc(radius, 0, 360, dx, dy)[:-1]


def arc(radius: float, start: float, end: float, dx: float = 0, dy: float = 0) -> list[tuple[float, float]]:
    """Clockwise, as the outside of a TrueType glyph goes."""
    steps = max(8, round(abs(end - start) / 7.5))
    turns = [math.radians(start + (end - start) * i / steps) for i in range(steps + 1)]
    return [(dx + radius * math.cos(-t), dy + radius * math.sin(-t)) for t in turns]


MARKS = {
    "gold": [(-190, 190), (-90, 190), (-90, 110), (-50, 110), (-50, 190), (50, 190), (50, 110), (90, 110),
             (90, 190), (190, 190), (190, -185), (70, -185), (70, -50), (-70, -50), (-70, -185), (-190, -185)],
    "silver": [(-215, 130), (-105, 30), (0, 200), (105, 30), (215, 130), (175, -165), (-175, -165)],
    "copper": [(-65, 215), (65, 215), (65, 65), (215, 65), (215, -65), (65, -65),
               (65, -215), (-65, -215), (-65, -65), (-215, -65), (-215, 65), (-65, 65)],
}


def glyph(points: list[tuple[float, float]]):
    pen = TTGlyphPen(None)
    placed = [(round(CENTER[0] + x), round(CENTER[1] + y)) for x, y in points]
    pen.moveTo(placed[0])
    for p in placed[1:]:
        pen.lineTo(p)
    pen.closePath()
    return pen.glyph()


def main() -> None:
    palette: list[str] = [INK]
    glyphs = {".notdef": TTGlyphPen(None).glyph()}
    layers = {}
    for name, (_code, *colors) in COINS.items():
        shine = arc(300, 200, 285) + arc(235, 285, 200)
        shapes = [circle(RADIUS), circle(355), circle(300), shine, MARKS[name]]
        glyphs[name] = glyph(shapes[0])
        layers[name] = []
        for i, (shape, hexa) in enumerate(zip(shapes, [INK, *colors])):
            if hexa not in palette:
                palette.append(hexa)
            glyphs[f"{name}.{i}"] = glyph(shape)
            layers[name].append((f"{name}.{i}", palette.index(hexa)))

    font = FontBuilder(EM, isTTF=True)
    font.setupGlyphOrder(list(glyphs))
    font.setupCharacterMap({coin[0]: name for name, coin in COINS.items()})
    font.setupGlyf(glyphs)
    table = font.font["glyf"]
    font.setupHorizontalMetrics({g: (ADVANCE, getattr(table[g], "xMin", 0)) for g in glyphs})
    # Low lines: the coins never make a line taller than its letters.
    font.setupHorizontalHeader(ascent=750, descent=-120)
    font.setupNameTable({"familyName": "Tierras Fantasma Coins", "styleName": "Regular"})
    font.setupOS2(sTypoAscender=750, sTypoDescender=-120, sTypoLineGap=0, usWinAscent=750, usWinDescent=120)
    font.setupPost()
    font.font["COLR"] = buildCOLR(layers, version=0)
    font.font["CPAL"] = buildCPAL([[tuple(int(c[i:i + 2], 16) / 255 for i in (0, 2, 4)) + (1.0,) for c in palette]])
    font.font["head"].created = font.font["head"].modified = 0  # the same file every time
    font.font.recalcTimestamp = False
    font.save(OUT)
    print(f"{OUT.name}: {OUT.stat().st_size} bytes")


if __name__ == "__main__":
    main()
