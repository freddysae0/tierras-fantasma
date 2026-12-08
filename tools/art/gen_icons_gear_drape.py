"""Draped and rounded armor pieces (catalog 5.4), used by gen_icons_gear_armor.py:
hoods and the mail coif, cloaks, shoulder capes and pauldrons.

These shapes are curves, so they are computed instead of typed as text grids.
Every function takes the role of the main material ("c" cloth, "l" leather,
"m" metal) and returns a Drawing; the tones come from the palette swap.
"""

from __future__ import annotations

import math

from gen_icons_gear import Drawing

CX = 15.5


def _main(d: Drawing, x: int, y: int, role: str, tone: int | None, region: str, mail: bool) -> None:
    d.put(x, y, role, "mail" if mail else tone, region)


# ------------------------------------------------------------------ hoods

def hood(role: str, liripipe: bool = False, dagged: bool = False, mail: bool = False,
         laces: bool = False, seam: bool = False) -> Drawing:
    """A hood seen from the front: a rounded, slightly pointed crown, an oval
    face opening in deep shadow and a short shoulder cape. The 14th-century
    cloth hood ends in a long tail (liripipe) hanging at the side."""
    d = Drawing(dim_y=22)
    head_cy, head_r = 11.5, 8.2
    for y in range(2, 30):
        for x in range(2, 30):
            dx = x - CX
            if y <= 19:
                if y < head_cy:
                    # a crown that rises to a soft point
                    w = math.sqrt(max(0.0, head_r ** 2 - (y - head_cy) ** 2)) * (1 - 0.18 * (head_cy - y) / head_r)
                    if y <= 3:
                        w = min(w, 1.5)
                else:
                    w = head_r + (y - head_cy) * 0.12
                if abs(dx) <= w:
                    u = dx / max(w, 1)
                    tone = 4 if (u < -0.55 or y <= 5 and u < 0.2) else (2 if u > 0.6 else 3)
                    _main(d, x, y, role, tone, "head", mail)
            if 19 <= y <= 27:
                w = 9 + min(4.5, (y - 19) * 1.3)
                if abs(dx) <= w:
                    tone = 4 if y <= 20 else (2 if dx > w * 0.55 or y >= 26 else 3)
                    if dagged and y >= 26 and int((x - 2) // 3) % 2 == 1:
                        continue
                    _main(d, x, y, role, tone, "cape", mail)
    # face opening: dark at the top, a little less at the bottom; its lower rim catches light
    for y in range(7, 20):
        for x in range(2, 30):
            k = ((x - CX) / 4.6) ** 2 + ((y - 13.5) / 5.4) ** 2
            if k <= 1:
                d.put(x, y, role, 0 if y < 11 else 1, "face")
            elif k <= 1.45 and y >= 15:
                d.put(x, y, role, 4, "rim")
    if seam:
        for y in range(3, 8):
            d.put(15, y, "t", 4, "seam")
            d.put(16, y, "t", 2, "seam")
    if laces:
        for y in (20, 21, 22):
            d.put(15, y, "g", 4, "lace")
            d.put(16, y, "g", 3, "lace")
    if liripipe:
        # the tail leaves the crown and hangs down the right side
        path = [(18, 3), (19, 3), (20, 4), (21, 4), (22, 5), (23, 6), (24, 7), (25, 8), (25, 9), (26, 10),
                (26, 11), (26, 12), (27, 13), (27, 14), (27, 15), (27, 16), (27, 17), (27, 18)]
        for i, (x, y) in enumerate(path):
            for w in (0, 1):
                if not d.cells[y + w][x] or d.cells[y + w][x][2] in ("tail",):
                    d.put(x, y + w, role, 3 if i < 8 else 2, "tail")
    # trim at the hem of the cape
    for x in range(2, 30):
        for y in (27,):
            if d.cells[y][x] and not mail:
                d.put(x, y, "t", None, "hem")
            elif d.cells[y][x]:
                d.put(x, y, "t", None, "hem")
    return d.dim_below(20)


# ------------------------------------------------------------------ cloaks

def drape(d: Drawing, role: str, y0: int, y1: int, w0: float, w1: float, folds: int = 3,
          lining: bool = True, mail: bool = False, scallop: bool = True) -> None:
    """Cloth hanging from the shoulders: it widens toward the hem, falls in
    folds (lit ridge, dark crease) and, open at the front, shows its lining."""
    for y in range(y0, y1 + 1):
        t = (y - y0) / max(1, y1 - y0)
        # round shoulders at the top rows
        w = w0 + (w1 - w0) * t ** 0.8
        if y - y0 < 3:
            w -= (3 - (y - y0)) * 1.4
        for x in range(2, 30):
            dx = x - CX
            if abs(dx) > w:
                continue
            u = dx / w
            # folds: creases fanning out from the shoulders
            phase = (u * folds) % 1.0
            band = int((u + 1) * folds)
            if scallop and y >= y1 - 1 and band % 2 == 1:
                if y == y1 or phase > 0.25:
                    continue
            if lining and y >= y0 + 4 and abs(dx) <= 0.5 + (y - y0 - 4) * 0.16:
                d.put(x, y, "t", 2 if abs(dx) > 0.6 else 3, "lining")
                continue
            base = 4 if u < -0.55 else (2 if u > 0.55 else 3)
            if y - y0 >= 4:
                if phase < 0.18:
                    base = max(1, base - 1)       # crease
                elif phase < 0.45:
                    base = min(4, base + 1)       # ridge in the light
            if y >= 22:
                base = max(1, base - 1)
            d.put(x, y, role, "mail" if mail else base, "drape" if not mail else "mail")


def collar(d: Drawing, y: int, half: int, role: str = "t", fur: bool = False) -> None:
    """A standing collar (or a fur collar) round the neck, with a round clasp."""
    for yy in range(y, y + (4 if fur else 3)):
        w = half + (yy - y) * (1.2 if fur else 0.6)
        for x in range(2, 30):
            if abs(x - CX) <= w:
                top = yy == y
                d.put(x, y=yy, role=role, shade=4 if top or x < CX - w * 0.5 else (2 if x > CX + w * 0.5 else 3),
                      region="collar")
    for x, yy in ((15, y + 3 + fur), (16, y + 3 + fur), (15, y + 4 + fur), (16, y + 4 + fur)):
        d.put(x, yy, "g", 5 if (x, yy) == (15, y + 3 + fur) else 3, "clasp")


def cloak(role: str, fur: bool = False) -> Drawing:
    """A long cloak: collar and clasp at the neck, folds, open front, wavy hem."""
    d = Drawing(dim_y=40)
    drape(d, role, 7, 29, 7.5, 13.5, folds=3)
    collar(d, 4, 5 if not fur else 6, fur=fur)
    return d


def mantle(role: str, mail: bool = False) -> Drawing:
    """A short shoulder cape: collar, clasp and folds down to a wavy hem."""
    d = Drawing(dim_y=40)
    drape(d, role, 10, 26, 9.0, 13.5, folds=3, lining=False, mail=mail, scallop=not mail)
    collar(d, 7, 5)
    return d


# ------------------------------------------------------------------ pauldrons

def pauldron(role: str, trim: str | None = "g", rivets: bool = False, strap: str = "t") -> Drawing:
    """A pair of pauldrons seen from the front, as they sit on the shoulders:
    each a domed cap over three lames that hang lower on the outer side, the
    dark hollow where the arm goes, and a leather yoke with a buckle across
    the top that ties them together."""
    d = Drawing(dim_y=40)
    rx = 6.8
    for side, cx in ((-1, 8.3), (1, 22.7)):
        # the cap: highest over the point of the shoulder (the outer side)
        peak = cx + side * 2.0
        arch = lambda x, cx=cx, side=side: 13 + 2.0 * ((x - cx) / rx) ** 2 + 0.3 * side * (x - cx)
        for y in range(2, 30):
            for x in range(2, 30):
                dx = x - cx
                if abs(dx) > rx or (abs(x - CX) < 2 and y > 8):
                    continue      # a gap between the two shoulders, below the yoke
                spread = rx + 1.5 if (x - peak) * side > 0 else rx * 1.25
                dome_top = 6 + 6 * min(1.0, ((x - peak) / spread) ** 2)
                if dome_top <= y < arch(x):
                    glow = math.hypot(x - (peak - 2), y - 8)
                    tone = 5 if glow < 1.6 else 4 if glow < 3.8 else (3 if dx < 3 else 2)
                    d.put(x, y, role, tone, f"cap{side}")
                    continue
                k = int((y - arch(x)) // 4)
                if 0 <= k < 2 and abs(dx) <= rx - 0.5 * k:
                    row = (y - arch(x)) - 4 * k
                    tone = 4 if row < 1.5 else (3 if row < 3 else 2)
                    if dx > 3:
                        tone = max(1, tone - 1)
                    d.put(x, y, role, tone, f"lame{side}{k}")
                elif k == 2 and abs(dx) <= rx - 2 and y - arch(x) < 10:
                    d.put(x, y, role, 0, "hollow")
        if trim:
            for x in range(2, 30):
                if abs(x - cx) <= rx:
                    y = math.ceil(arch(x)) - 1
                    if 2 <= y < 30 and d.cells[y][x] and d.cells[y][x][2] == f"cap{side}":
                        d.put(x, y, trim, 4 if x < cx + 2 else 3, "roll")
        if rivets:
            for x, y in ((cx - 3, 10), (cx - 2, 10), (cx + 2, 10), (cx + 3, 10)):
                d.put(int(x), y, "g", 5, "rivet")
    # the yoke across the top, between the two caps, with its buckle
    for x in range(9, 23):
        for y in (6, 7, 8):
            if not d.cells[y][x]:
                d.put(x, y, strap, 4 if y == 6 else (3 if y == 7 else 2), "yoke")
    for x, y in ((14, 5), (15, 5), (16, 5), (17, 5), (14, 9), (15, 9), (16, 9), (17, 9), (14, 6), (14, 7),
                 (14, 8), (17, 6), (17, 7), (17, 8)):
        d.put(x, y, "g", 4 if y <= 6 or x == 14 else 2, "buckle")
    return d
