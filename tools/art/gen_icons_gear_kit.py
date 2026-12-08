"""Jewels, bags and the quiver (end of catalog 5.4), used by gen_icons_gear.py."""

from __future__ import annotations

import math

from gen_icons_gear import Drawing, save_icon
from gen_icons_gear_misc import disc, lit
from gen_icons_gear_weapons import area, strip, taper


def metal_tone(cx: float, cy: float, hi: float = 0.55, lo: float = -0.35):
    """Shade of a round metal surface by the way it faces the light."""
    def f(x: int, y: int) -> int:
        k = lit(x - cx, y - cy)
        return 5 if k > 0.85 else 4 if k > hi else 3 if k > lo else 2
    return f


def gem(d: Drawing, cx: float, cy: float, r: float) -> None:
    """A cabochon: dark rim at the bottom-right, a highlight at the top-left."""
    def tone(x: int, y: int) -> int:
        k, dist = lit(x - cx, y - cy), math.hypot(x - cx, y - cy)
        if dist < r * 0.45:
            return 3
        return 4 if k > 0.3 else (3 if k > -0.4 else 2)
    disc(d, cx, cy, r, "e", "gem", tone)
    d.put(round(cx - r * 0.45), round(cy - r * 0.45), "e", 5, "gem")


# ------------------------------------------------------------------ jewels

def ring() -> Drawing:
    """A finger ring seen at an angle, with a stone in a raised setting."""
    d = Drawing()
    cx, cy = 15.5, 19.0
    for y in range(2, 30):
        for x in range(2, 30):
            outer = ((x - cx) / 10.5) ** 2 + ((y - cy) / 8.0) ** 2
            inner = ((x - cx) / 7.0) ** 2 + ((y - cy + 1.2) / 4.6) ** 2
            if outer <= 1 and inner > 1:
                k = lit(x - cx, y - cy)
                back = y < cy - 1
                tone = (3 if k > 0.3 else 2) if back else (4 if k > 0.3 else 3 if k > -0.5 else 2)
                d.put(x, y, "m", tone, "band")
    disc(d, cx, 9.5, 5.2, "m", "setting", metal_tone(cx, 9.5))
    gem(d, cx, 9.5, 3.4)
    return d.dim_below(22)


def amulet() -> Drawing:
    """A medallion on a chain of links."""
    d = Drawing()
    for k in range(9):
        for side in (-1, 1):
            x = round(15.5 + side * (11 - k * 1.1))
            y = 3 + k * 1.3
            tone = 4 if k % 2 == 0 else 2
            d.put(x, round(y), "m", tone, "chain")
            d.put(x + (1 if side < 0 else -1), round(y) + 1, "m", tone, "chain")
    cx, cy = 15.5, 20.0
    disc(d, cx, cy, 8.2, "m", "rim", metal_tone(cx, cy), r_in=6.2)
    disc(d, cx, cy, 6.2, "m", "face", lambda x, y: 3 if lit(x - cx, y - cy) > -0.2 else 2)
    gem(d, cx, cy, 3.6)
    for y in (11, 12):
        for x in (15, 16):
            d.put(x, y, "m", 4 if y == 11 else 3, "bail")
    return d.dim_below(21)


def brooch() -> Drawing:
    """A penannular brooch: an open ring with knobbed ends and a long pin."""
    d = Drawing()
    cx, cy = 15.5, 14.5
    for y in range(2, 30):
        for x in range(2, 30):
            r = math.hypot(x - cx, y - cy)
            a = math.degrees(math.atan2(y - cy, x - cx))
            if 7.6 < r <= 11.2 and not 72 <= a <= 108:      # the gap at the bottom
                d.put(x, y, "m", metal_tone(cx, cy)(x, y), "ring")
    for gx in (12.2, 18.8):                                   # knobbed terminals
        disc(d, gx, 24.6, 2.0, "m", f"knob{gx}", metal_tone(gx, 24.6))
    for y in range(2, 30):                                    # the pin, hinged at the top
        x = 16 if y < 27 else 15
        d.put(x - 1, y, "m", 4, "pin")
        d.put(x, y, "m", 2, "pin")
    for a in (200, 340):
        gx = cx + 9.4 * math.cos(math.radians(a))
        gy = cy + 9.4 * math.sin(math.radians(a))
        disc(d, gx, gy, 1.6, "e", f"stone{a}", lambda x, y: 4)
    return d.dim_below(22)


# ------------------------------------------------------------------ bags

def bag_cloth() -> Drawing:
    """A drawstring pouch of cloth, gathered at the neck."""
    rows = [
        "................................",
        "................................",
        "................................",
        "................................",
        "............AA.BB.AA............",
        "...........AAABBBAAA............",
        "............AABBBAA.............",
        "............TTTTTTTT............",
        "...........TTTTTTTTtt...........",
        "............CCCCCCC..tt.........",
        "..........CCCCCCCCCCC.tt........",
        "........CCCCCCCCCCCCCCC.t.......",
        ".......CCCCCCCCCCCCCCCCC........",
        "......CCCCCCCCCCCCCCCCCCC.......",
        ".....CCCCCCCCCCCCCCCCCCCCC......",
        ".....CCCCCCCCCCCCCCCCCCCCC......",
        "....CCCCCCCCCCCCCCCCCCCCCCC.....",
        "....CCCCCCCCCCCCCCCCCCCCCCC.....",
        "....CCCCCCCCCCCCCCCCCCCCCCC.....",
        "....CCCCCCCCCCCCCCCCCCCCCCC.....",
        "....CCCCCCCCCCCCCCCCCCCCCCC.....",
        ".....CCCCCCCCCCCCCCCCCCCCC......",
        ".....CCCCCCCCCCCCCCCCCCCCC......",
        "......CCCCCCCCCCCCCCCCCCC.......",
        ".......CCCCCCCCCCCCCCCCC........",
        ".........CCCCCCCCCCCCC..........",
        "................................",
    ]
    legend = {"A": ("c", None), "B": ("c", None), "C": ("c", None), "T": ("t", None), "t": ("t", 3)}
    return Drawing(dim_y=22).grid(rows, legend)


def bag_leather() -> Drawing:
    """A leather scrip: a rounded flap with a buckle strap, a long shoulder strap."""
    rows = [
        "................................",
        "................................",
        "................................",
        "...........SSSSSSSSSSSS.........",
        ".........SS............SS.......",
        "........S................S......",
        ".......S..................S.....",
        "......S....................S....",
        "......S.BBBBBBBBBBBBBBBBBB.S....",
        "......SBBBBBBBBBBBBBBBBBBBBS....",
        ".....SFFFFFFFFFFFFFFFFFFFFFFS...",
        ".....SFFFFFFFFFFFFFFFFFFFFFFS...",
        ".....FFFFFFFFFFFFFFFFFFFFFFFF...",
        ".....FFFFFFFFFFFFFFFFFFFFFFFF...",
        ".....FFFFFFFFFFFFFFFFFFFFFFFF...",
        ".....BFFFFFFFFFFTTFFFFFFFFFFB...",
        ".....BBFFFFFFFFFTTFFFFFFFFFBB...",
        ".....BBBFFFFFFFFTTFFFFFFFFBBB...",
        ".....BBBBBFFFFFGGGGFFFFFBBBBB...",
        ".....BBBBBBBBBBGooGBBBBBBBBBB...",
        ".....BBBBBBBBBBGGGGBBBBBBBBBB...",
        ".....BBBBBBBBBBBBBBBBBBBBBBBB...",
        "......BBBBBBBBBBBBBBBBBBBBBB....",
        ".......BBBBBBBBBBBBBBBBBBBB.....",
        ".........bbbbbbbbbbbbbbbb.......",
        "................................",
    ]
    legend = {"S": ("t", None), "F": ("l", None), "B": ("l", None), "b": ("l", 1), "G": ("g", None),
              "o": ("g", 1), "T": ("t", None)}
    return Drawing(dim_y=20).grid(rows, legend)


def bag_goblin() -> Drawing:
    """A goblin peddler's pack: a big patched sack, a rolled blanket on top
    and a pan hanging at the side."""
    rows = [
        "................................",
        "................................",
        "................................",
        ".........RRRRRRRRRRRRRRR........",
        "........RRrRRRrRRRrRRRRRR.......",
        "........RRrRRRrRRRrRRRRRR.......",
        ".........RRRRRRRRRRRRRRR........",
        "..........SSSSSSSSSSSS..........",
        "........BBBBBBBBBBBBBBBB........",
        ".......BBBBBBBBBBBBBBBBBB.......",
        "......BBBBBBBBBBBBBBBBBBBB......",
        "......BBBBBPPPPPBBBBBBBBBB......",
        ".....BBBBBBPPPPPBBBBBBBBBBB.....",
        ".....BBBBBBPPPPPBBBBBBBBBBMM....",
        ".....BBBBBBPPPPPBBBBBBBBBMMMM...",
        ".....BBBBBBBBBBBBBBBBBBBMMMMMM..",
        ".....SSSSSSSSSSSSSSSSSSSMMMMMM..",
        ".....BBBBBBBBBBBBBBBBBBBMMMMMM..",
        ".....BBBBBBBBBBBBBBBQQQQBMMMM...",
        ".....BBBBBBBBBBBBBBBQQQQBBMM....",
        ".....BBBBBBBBBBBBBBBQQQQBBB.....",
        "......BBBBBBBBBBBBBBBBBBBB......",
        "......BBBBBBBBBBBBBBBBBBBB......",
        ".......BBBBBBBBBBBBBBBBBB.......",
        "........bbbbbbbbbbbbbbbb........",
        "................................",
    ]
    legend = {"R": ("r", None), "r": ("r", 2), "S": ("l", 1), "B": ("l", None), "b": ("l", 1),
              "P": ("r", None), "Q": ("r", None), "M": ("m", None)}
    return Drawing(dim_y=21).grid(rows, legend)


# ------------------------------------------------------------------ quiver

def quiver() -> Drawing:
    """A leather quiver on the diagonal, the fletchings of its arrows showing."""
    d = Drawing()
    for k, off in enumerate((-3, 1)):
        strip(d, 7, 18 + 3 * k, 1, "h", lambda i, j: 4, f"shaft{k}", offset=lambda s, off=off: off)
        area(d, lambda s, c, k=k, off=off: 15 + 3 * k <= s <= 24 + 3 * k and 0 <= abs(c - off + 0.5) <= 2.5,
             "f", lambda s, c, off=off: 4 if c < off else 2, f"fletch{k}")
    strip(d, -24, 8, lambda s: 4 if s > -20 else 3, "l", lambda i, j: 4 if i <= 1 else (3 if j >= 3 else 2), "body")
    for s0 in (-19, 4):
        strip(d, s0, s0 + 1, 4, "t", lambda i, j: 4 if i <= 1 else 2, f"band{s0}")
    strip(d, -26, -25, 3, "t", lambda i, j: 3 if i <= 1 else 1, "base")
    return d


JEWEL_METALS = {
    "copper": {"m": "copper", "e": "gear_green"},
    "silver": {"m": "gear_silver", "e": "gear_blue"},
    "gold": {"m": "gear_gold", "e": "gear_crimson"},
}


def write_all() -> int:
    count = 0
    for name, draw in (("ring", ring), ("amulet", amulet), ("brooch", brooch)):
        drawing = draw()
        for metal, ramps in JEWEL_METALS.items():
            save_icon(f"icon.jewel@{name}_{metal}", drawing, ramps)
            count += 1
    save_icon("icon.bag@cloth", bag_cloth(), {"c": "gear_linen", "t": "gear_tan"})
    save_icon("icon.bag@leather", bag_leather(), {"l": "gear_leather", "t": "gear_tan", "g": "gear_bronze"})
    save_icon("icon.bag@goblin", bag_goblin(), {"l": "gear_tan", "t": "gear_leather", "r": "gear_crimson",
                                                "m": "iron"})
    save_icon("icon.quiver", quiver(), {"l": "gear_leather", "t": "gear_tan", "h": "gear_ash", "f": "gear_crimson"})
    return count + 4
