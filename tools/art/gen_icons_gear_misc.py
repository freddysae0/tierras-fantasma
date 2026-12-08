"""The rest of catalog 5.3: bows, crossbows, staves, wands, fists, shields,
ammunition, totems, reliquaries and tomes. Used by gen_icons_gear.py."""

from __future__ import annotations

import math

from gen_icons_gear import Drawing, save_icon
from gen_icons_gear_weapons import area, at, cross, grip_strip, rod, strip, taper, thin_blade


def disc(d: Drawing, cx: float, cy: float, r: float, role: str, region: str, shade=None, r_in: float = -1) -> None:
    for y in range(2, 30):
        for x in range(2, 30):
            dist = math.hypot(x - cx, y - cy)
            if r_in < dist <= r:
                d.put(x, y, role, shade(x, y) if shade else None, region)


def line(d: Drawing, x0: int, y0: int, x1: int, y1: int, role: str, shade: int, region: str) -> None:
    steps = max(abs(x1 - x0), abs(y1 - y0), 1)
    for i in range(steps + 1):
        d.put(round(x0 + (x1 - x0) * i / steps), round(y0 + (y1 - y0) * i / steps), role, shade, region)


# ------------------------------------------------------------------ ranged

def bow() -> Drawing:
    """An English longbow: a tall stave bent toward the upper-left, horn nocks."""
    d = Drawing()
    bend = lambda s: -round(9 * (1 - (s / 26) ** 2))
    for s in range(-25, 26):   # the lower limb is a step darker: light comes from above
        lit_tone = 4 if s > -8 else 3
        strip(d, s, s, 2 if abs(s) <= 12 else 1, "h",
              lambda i, j, t=lit_tone: t if i <= 1 else t - 2, "stave", offset=bend)
    grip_strip_offset = lambda s: bend(s)
    for s in range(-3, 4):
        strip(d, s, s, 2, "l", lambda i, j, s=s: (4 if i <= 1 else 2) if s % 3 else (3 if i <= 1 else 1),
              "lgrip", offset=grip_strip_offset)
    for tip in (-26, -25, 25, 26):
        strip(d, tip, tip, 1, "n", lambda i, j: 4, "nock", offset=bend)
    # the string, straight from nock to nock, with no outline of its own
    for s in range(-24, 25):
        p = at(s, 0) or at(s, 1)
        if p:
            d.put(*p, "s", 3 if s > 0 else 2, "string")
    return d


def crossbow() -> Drawing:
    """A crossbow: wooden tiller, steel prod with its stirrup, string at the nut."""
    d = Drawing()
    strip(d, -24, 15, 2, "h", lambda i, j: 4 if i <= 1 else 2, "tiller")
    strip(d, -24, -21, 2, "h", lambda i, j: 3 if i <= 1 else 1, "butt")
    # trigger lever under the tiller
    area(d, lambda s, c: -13 <= s <= -12 and 2 <= c <= 6, "m", lambda s, c: 3, "lever")
    bend = lambda c: round(3 * (c / 11) ** 2)
    area(d, lambda s, c: -12 <= c <= 11 and 11 - bend(c) <= s <= 12 - bend(c), "m",
         lambda s, c: 4 if c < 0 else 3, "prod")
    # stirrup at the front
    area(d, lambda s, c: 15 <= s <= 20 and -3 <= c <= 2 and not (16 <= s <= 18 and -1 <= c <= 0), "m",
         lambda s, c: 4 if c < 0 else 2, "stirrup")
    # the string from the tips of the prod to the nut
    pt = lambda s, c: at(s, c) or at(s + 1, c)
    a, b, nut = pt(10 - bend(-12), -12), pt(10 - bend(11), 11), pt(1, -1)
    line(d, *a, *nut, "s", 4, "string")
    line(d, *b, *nut, "s", 4, "string")
    area(d, lambda s, c: 0 <= s <= 1 and -2 <= c <= 1, "m", lambda s, c: 5, "nut")
    return d


def staff() -> Drawing:
    """A walking staff with a knotted head, an iron band and a set stone."""
    d = Drawing()
    strip(d, -27, 15, 2, "h", lambda i, j: 4 if i <= 1 else 2, "shaft")
    strip(d, -27, -25, 2, "g", rod, "ferrule")
    strip(d, 12, 14, 3, "g", rod, "band")
    disc(d, 23.5, 7.5, 4.6, "h", "knob")
    disc(d, 23.5, 7.5, 2.2, "e", "stone")
    return d


def wand() -> Drawing:
    """A short wand: carved grip, tapering rod and a crystal tip."""
    d = Drawing()
    strip(d, -17, 12, lambda s: 2 if s < -6 else 1, "h", lambda i, j: 4 if i <= 1 else 2, "rod")
    grip_strip(d, -16, -8)
    strip(d, -19, -17, 2, "g", rod, "cap")
    strip(d, -7, -6, 3, "g", rod, "collar")
    strip(d, 13, 21, taper(21, 2, 5), "e", thin_blade, "crystal")
    return d


def fist() -> Drawing:
    """A clenched fist wrapped in bands, with metal plates over the knuckles."""
    d = Drawing()
    rows = [
        "................................",
        "................................",
        "................................",
        "........AAA..BBB..CCC..DD.......",
        ".......AAAAABBBBBCCCCCDDDD......",
        ".......MMMMMNNNNNOOOOOPPPP......",
        ".......MMMMMNNNNNOOOOOPPPP......",
        ".......AAAAABBBBBCCCCCDDDD......",
        ".......AAAAABBBBBCCCCCDDDD......",
        ".......AAAAABBBBBCCCCCDDDD......",
        "......TTTTTTTTTTTCCCCCDDDD......",
        ".....TTTTTTTTTTTTTCCCCDDDD......",
        ".....TTTTTTTTTTTTTTCCCDDDD......",
        "......TTTTTTTTTTTTTWWWWWWW......",
        ".......WWWWWWWWWWWWWWWWWWW......",
        ".......WWWWWWWWWWWWWWWWWWW......",
        "........WWWWWWWWWWWWWWWWW.......",
        ".........XXXXXXXXXXXXXXX........",
        ".........XXXXXXXXXXXXXXX........",
        ".........YYYYYYYYYYYYYYY........",
        ".........YYYYYYYYYYYYYYY........",
        ".........XXXXXXXXXXXXXXX........",
        ".........XXXXXXXXXXXXXXX........",
        "........LLLLLLLLLLLLLLLLL.......",
        "........LLLLLLLLLLLLLLLLL.......",
        "........LLLLLLLLLLLLLLLLL.......",
        "........LLLLLLLLLLLLLLLLL.......",
        "................................",
    ]
    legend = {k: ("c", None) for k in "ABCDTWXY"}
    legend.update({k: ("m", None) for k in "MNOP"})
    legend["L"] = ("l", None)
    return d.grid(rows, legend)


# ------------------------------------------------------------------ shields

def lit(dx: float, dy: float) -> float:
    """How much a surface facing (dx, dy) faces the light (top-left): -1 to 1."""
    n = math.hypot(dx, dy) or 1
    return -(dx + dy) / (n * math.sqrt(2))


def shield_round() -> Drawing:
    """A round wooden shield: painted planks, an iron rim and a boss."""
    d = Drawing()
    cx = cy = 15.5

    def rim(x, y):
        f = lit(x - cx, y - cy)
        return 5 if f > 0.85 else 4 if f > 0.2 else 3 if f > -0.4 else 2

    def field(x, y):
        f, r = lit(x - cx, y - cy), math.hypot(x - cx, y - cy)
        if r > 9.5 and f < -0.3:
            return 2
        return 4 if r > 9.5 and f > 0.5 else 3

    disc(d, cx, cy, 13.2, "m", "rim", rim, r_in=11.6)
    for y in range(4, 28):
        for x in range(4, 28):
            if math.hypot(x - cx, y - cy) <= 11.6:
                on = abs(x - cx) <= 1.5 or abs(y - cy) <= 1.5   # a cross through the boss
                d.put(x, y, "g" if on else "c", field(x, y), "device" if on else "field")
    disc(d, cx, cy, 3.8, "m", "boss", lambda x, y: 5 if (x - cx) + (y - cy) < -2.5 else
         (4 if (x - cx) + (y - cy) < 0 else (3 if (x - cx) + (y - cy) < 2.5 else 2)))
    return d


def shield_kite() -> Drawing:
    """A heater shield (14th century) with a chevron."""
    d = Drawing()
    shape = set()
    for y in range(3, 29):
        t = (y - 3) / 25
        half = 12.5 if t < 0.35 else 12.5 * math.cos((t - 0.35) / 0.65 * math.pi / 2) ** 0.8
        for x in range(32):
            if abs(x - 15.5) <= half:
                shape.add((x, y))
    for x, y in shape:
        edge = any((x + dx, y + dy) not in shape for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)))
        if edge:
            d.put(x, y, "m", 4 if y == 3 or (x < 15.5 and y < 20) else (3 if x < 15.5 else 2), "rim")
            continue
        v = abs(x - 15.5)
        top = 17 - v * 0.9
        on = 0 <= y - top <= 4           # chevron: a broad inverted V
        shade = 2 if x >= 23 or (x >= 18 and y >= 22) else (4 if x <= 8 and y <= 9 else 3)
        if on:
            shade = 4 if y - top < 2 and x < 22 else shade
        d.put(x, y, "g" if on else "c", shade, "device" if on else "field")
    return d


def shield_pavise() -> Drawing:
    """A pavise: a tall shield with a central ridge, painted with a cross."""
    d = Drawing()
    for y in range(3, 30):
        top = 3 + abs(15.5 - 0) * 0  # straight top with rounded corners
        for x in range(6, 26):
            corner = (y < 5 and (x < 8 or x > 23)) or (y > 27 and (x < 7 or x > 24))
            if corner:
                continue
            edge = y in (3, 29) or x in (6, 25) or (y == 4 and x in (7, 24)) or (y == 28 and x in (7, 24))
            ridge = 14 <= x <= 17
            if edge:
                d.put(x, y, "m", None, "rim")
            elif ridge:
                d.put(x, y, "c", 4 if x <= 15 else 2, "ridge")
            elif 9 <= y <= 12:
                d.put(x, y, "g", None, "device")
            else:
                d.put(x, y, "c", None, "field" + ("l" if x < 14 else "r"))
    return d


# ------------------------------------------------------------------ ammunition

def arrows() -> Drawing:
    d = Drawing()
    for k, off in enumerate((-6, 0, 6)):
        strip(d, -22 + k, 18 + k, 1, "h", lambda i, j: 4, f"shaft{k}", offset=lambda s, off=off: off)
        strip(d, 19 + k, 25 + k, taper(25 + k, 2, 4), "m", thin_blade, f"head{k}", offset=lambda s, off=off: off)
        area(d, lambda s, c, k=k, off=off: -24 + k <= s <= -15 + k and 1 <= abs(c - off + 0.5) <= 2.6 - (s + 24 - k) * 0.05,
             "f", lambda s, c, off=off: 3 if c < off else 1, f"fletch{k}")
    return d


def bolts() -> Drawing:
    d = Drawing()
    for k, off in enumerate((-5, 3)):
        strip(d, -14 + 2 * k, 12 + 2 * k, 1, "h", lambda i, j: 4, f"shaft{k}", offset=lambda s, off=off: off)
        strip(d, 13 + 2 * k, 20 + 2 * k, taper(20 + 2 * k, 2, 4), "m", lambda i, j: 4 if i <= 1 else 2,
              f"head{k}", offset=lambda s, off=off: off)
        area(d, lambda s, c, k=k, off=off: -16 + 2 * k <= s <= -10 + 2 * k and 1 <= abs(c - off + 0.5) <= 2.5,
             "l", lambda s, c, off=off: 4 if c < off else 2, f"vane{k}")
    return d


# ------------------------------------------------------------------ off-hand

def totem() -> Drawing:
    """A carved shaman's totem: a bird head on a short pole, feathers hanging."""
    d = Drawing()
    rows = [
        "................................",
        "................................",
        "................................",
        "............BBBBBB..............",
        "..........BBBBBBBBBB............",
        ".........BBBBBBBBBBBBBB.........",
        ".........BBeeBBBBBBBBBBBB.......",
        ".........BBeeBBBBBBBbbbbbbb.....",
        ".........BBBBBBBBBBbb...........",
        "..........BBBBBBBBB.............",
        "...........WWWWWWW..............",
        "..........FFWWWWWWWFF...........",
        ".........FF.FFFFFFF.FF..........",
        ".........F..FaaFaaF..F..........",
        ".........F..FFFFFFF..F..........",
        ".........f..FFFmFFF..f..........",
        ".........f..FFmmmFF..f..........",
        "............FFFFFFF.............",
        "............WWWWWWW.............",
        ".............PPPPP..............",
        ".............PPPPP..............",
        ".............PPPPP..............",
        ".............PPPPP..............",
        ".............PPPPP..............",
        ".............ppppp..............",
        ".............PPPPP..............",
        ".............PPPPP..............",
        ".............PPPPP..............",
        ".............ppppp..............",
        "................................",
    ]
    legend = {"B": ("h", None), "b": ("h", 2), "e": ("e", 5), "W": ("f", None), "F": ("h", None),
              "a": ("e", 4), "m": ("h", 1), "f": ("f", 3), "P": ("h", None), "p": ("h", 2)}
    return d.grid(rows, legend)


def relic() -> Drawing:
    """A reliquary casket (a chasse): pitched roof, a cross on the ridge, set stones."""
    d = Drawing()
    rows = [
        "................................",
        "................................",
        "................................",
        "...............X................",
        "..............XXX...............",
        "...............X................",
        "............RRRRRRRRRRR.........",
        "..........RRRRRRRRRRRRRRR.......",
        "........RRRRRRRRRRRRRRRRRRR.....",
        "......RRRRRRRRRRRRRRRRRRRRRRR...",
        "......rrrrrrrrrrrrrrrrrrrrrrr...",
        "......BBBBBBBBBBBBBBBBBBBBBBB...",
        "......BBEEBBBBBBBBBBBBBBEEBBB...",
        "......BBEEBBBBBBBBBBBBBBEEBBB...",
        "......BBBBBBBBBBBBBBBBBBBBBBB...",
        "......BBBBBBNNNNNNNNNBBBBBBBB...",
        "......BBBBBBNNNNGNNNNBBBBBBBB...",
        "......BBBBBBNNNGGGNNNBBBBBBBB...",
        "......BBBBBBNNNNGNNNNBBBBBBBB...",
        "......BBBBBBNNNNGNNNNBBBBBBBB...",
        "......BBBBBBNNNNNNNNNBBBBBBBB...",
        "......BBBBBBBBBBBBBBBBBBBBBBB...",
        "......BBEEBBBBBBBBBBBBBBEEBBB...",
        "......BBEEBBBBBBBBBBBBBBEEBBB...",
        "......BBBBBBBBBBBBBBBBBBBBBBB...",
        "......bbbbbbbbbbbbbbbbbbbbbbb...",
        ".....FFF.................FFF....",
        ".....FFF.................FFF....",
        "................................",
    ]
    legend = {"X": ("m", None), "R": ("m", None), "r": ("m", 1), "B": ("m", None), "b": ("m", 1),
              "E": ("e", None), "N": ("w", None), "G": ("m", 5), "F": ("m", None)}
    return d.grid(rows, legend)


def tome() -> Drawing:
    """A spellbook seen a little from the side: raised bands on the spine, metal
    corners, a medallion, the page block on the right and a clasp."""
    d = Drawing()
    rows = [
        "................................",
        "................................",
        "................................",
        ".........GGCCCCCCCCCCCGG........",
        "........SGCCCCCCCCCCCCCGQ.......",
        "........SCCCCCCCCCCCCCCCqq......",
        "........bCCCCCCCCCCCCCCCQQ......",
        "........SCCCCCCCCCCCCCCCqq......",
        "........SCCCCDDDDDDCCCCCQQ......",
        "........SCCCDDEEEEDDCCCCqq......",
        "........bCCCDEEEEEEDCCCCQQ......",
        "........SCCCDEEeeEEDCCCCqq......",
        "........SCCCDEeeeeEDCCLLLLL.....",
        "........SCCCDEeeeeEDCCLLLLL.....",
        "........bCCCDEEeeEEDCCCCQQ......",
        "........SCCCDEEEEEEDCCCCqq......",
        "........SCCCDDEEEEDDCCCCQQ......",
        "........SCCCCDDDDDDCCCCCqq......",
        "........bCCCCCCCCCCCCCCCQQ......",
        "........SCCCCCCCCCCCCCCCqq......",
        "........SCCCCCCCCCCCCCCCQQ......",
        "........SCCCCCCCCCCCCCCCqq......",
        "........bCCCCCCCCCCCCCCCQQ......",
        "........SGCCCCCCCCCCCCCGqq......",
        ".........GGCCCCCCCCCCCGGQQ......",
        "..........qqqqqqqqqqqqqqq.......",
        "...........sssssssssssss........",
        "................................",
    ]
    legend = {"G": ("g", None), "C": ("c", None), "S": ("c", 2), "b": ("c", 4), "D": ("g", None),
              "E": ("e", 3), "e": ("e", 5), "Q": ("p", 4), "q": ("p", 3), "L": ("g", None), "s": ("c", 1)}
    return d.grid(rows, legend)


# ------------------------------------------------------------------ variants

PALETTE_ITEMS = {
    # id: (drawing, {variant: {role: ramp}})
    "bow": (bow, {
        "yew": {"h": "gear_yew", "l": "gear_leather", "n": "gear_bone", "s": "gear_linen"},
        "ash": {"h": "gear_ash", "l": "gear_tan", "n": "gear_bone", "s": "gear_linen"},
        "veil": {"h": "gear_dark", "l": "gear_oxblood", "n": "veil", "s": "veil"},
    }),
    "crossbow": (crossbow, {
        "oak": {"h": "wood", "m": "iron", "s": "gear_linen"},
        "walnut": {"h": "gear_leather", "m": "gear_steel", "s": "gear_linen"},
        "veil": {"h": "gear_dark", "m": "veil", "s": "veil"},
    }),
    "staff": (staff, {
        "oak": {"h": "wood", "g": "iron", "e": "gear_silver"},
        "yew": {"h": "gear_yew", "g": "gear_bronze", "e": "gear_gold"},
        "veil": {"h": "gear_dark", "g": "gear_dark", "e": "veil"},
    }),
    "wand": (wand, {
        "oak": {"h": "wood", "g": "iron", "l": "gear_leather", "e": "gear_silver"},
        "bone": {"h": "gear_bone", "g": "gear_bronze", "l": "gear_tan", "e": "gear_gold"},
        "veil": {"h": "gear_dark", "g": "gear_dark", "l": "gear_oxblood", "e": "veil"},
    }),
    "fist": (fist, {
        "linen": {"c": "gear_linen", "m": "iron", "l": "gear_tan"},
        "leather": {"c": "gear_tan", "m": "gear_bronze", "l": "gear_leather"},
        "veil": {"c": "gear_dark", "m": "veil", "l": "gear_oxblood"},
    }),
    "totem": (totem, {
        "wood": {"h": "wood", "f": "gear_crimson", "e": "gear_gold"},
        "bone": {"h": "gear_bone", "f": "gear_tan", "e": "gear_crimson"},
        "veil": {"h": "gear_dark", "f": "veil", "e": "veil"},
    }),
    "relic": (relic, {
        "bronze": {"m": "gear_bronze", "e": "gear_crimson", "w": "gear_blue"},
        "silver": {"m": "gear_silver", "e": "gear_blue", "w": "gear_crimson"},
        "gold": {"m": "gear_gold", "e": "gear_crimson", "w": "gear_blue"},
    }),
    "tome": (tome, {
        "leather": {"c": "gear_leather", "g": "iron", "e": "gear_bone", "p": "gear_bone"},
        "crimson": {"c": "gear_crimson", "g": "gear_gold", "e": "gear_blue", "p": "gear_bone"},
        "veil": {"c": "gear_dark", "g": "gear_silver", "e": "veil", "p": "gear_bone"},
    }),
}

SHIELD_TONES = {
    "apprentice": {"c": "gear_ash", "g": "wood", "m": "iron"},
    "officer": {"c": "gear_blue", "g": "gear_linen", "m": "gear_steel"},
    "master": {"c": "gear_crimson", "g": "gear_gold", "m": "gear_gold"},
}
SHIELDS = {"round": shield_round, "kite": shield_kite, "pavise": shield_pavise}
AMMO = {"arrows": (arrows, {"h": "gear_ash", "m": "iron", "f": "gear_linen"}),
        "bolts": (bolts, {"h": "wood", "m": "iron", "l": "gear_leather"})}


def write_all() -> int:
    count = 0
    for name, (draw, variants) in PALETTE_ITEMS.items():
        drawing = draw()
        for variant, ramps in variants.items():
            save_icon(f"icon.{name}@{variant}", drawing, ramps)
            count += 1
    for shape, draw in SHIELDS.items():
        drawing = draw()
        for tone, ramps in SHIELD_TONES.items():
            save_icon(f"icon.shield@{shape}_{tone}", drawing, ramps)
            count += 1
    for name, (draw, ramps) in AMMO.items():
        save_icon(f"icon.ammo@{name}", draw(), ramps)
        count += 1
    return count
