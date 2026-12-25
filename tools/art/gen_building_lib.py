"""Parts to put whole buildings together (gen_building.py, gen_building_entrance.py).

A building is one picture made with the 32 px pieces of its style
(gen_build.py): walls of any width, roofs of any outline cut from the slope
texture, front wings, round towers, cones and domes. Everything is drawn with
palette names, like the rest of the pipeline.

Coordinates are pixels of the picture. `base` is the first row under the wall:
the line where the building touches the ground.
"""

from __future__ import annotations

import math

from canvas import Canvas
from gen_build import CLEAR, S, make_pieces
from gen_build_seal import SEAL
from gen_build_style import top_index
from gen_build_veil import VEIL
from gen_props_lib import SHADOW, layer, opaque, ramp, rect, shade
from sprite import REPO, Sprite, from_pixels

OUT = REPO / "art" / "sprites" / "building"
STYLES = {style.name: style for style in SEAL + VEIL}
MARGIN = 16   # room at each side for eaves, signs and the shadow
FOOT = 12     # room under the base for the step and the shadow


# ------------------------------------------------------------------ layers

def compose(dst: Canvas, src: Canvas, ox: int = 0, oy: int = 0) -> None:
    """gen_props_lib.compose for big, mostly empty layers."""
    empty = [CLEAR] * src.width
    for y, row in enumerate(src.cells):
        if row == empty or not 0 <= y + oy < dst.height:
            continue
        for x, name in enumerate(row):
            if name != CLEAR and not (name == SHADOW and opaque(dst.get(x + ox, y + oy))):
                dst.set(x + ox, y + oy, name)


def outline(c: Canvas, darken: int | None = None, only: set[str] | None = None) -> None:
    """gen_props_lib.outline for big, mostly empty layers."""
    empty = [CLEAR] * c.width
    rim = []
    for y, row in enumerate(c.cells):
        if row == empty:
            continue
        for x, name in enumerate(row):
            if opaque(name) and (not only or ramp(name) in only) and not all(
                    opaque(c.get(x + dx, y + dy)) for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                rim.append((x, y, name))
    for x, y, name in rim:
        c.set(x, y, f"{ramp(name)}.0" if darken is None else shade(name, darken))


# ------------------------------------------------------------------ pieces of a style

class Kit:
    """The pieces of a race, and the same doors and windows without the wall behind."""

    _all: dict[str, "Kit"] = {}

    def __init__(self, race: str):
        self.style = STYLES[race]
        self.race = race
        self.pieces = make_pieces(self.style)
        self.pieces.update(self.style.extra_roofs())
        self.roles = self.style.roles

    @classmethod
    def of(cls, race: str) -> "Kit":
        if race not in cls._all:
            cls._all[race] = Kit(race)
        return cls._all[race]

    def loose(self, piece: str, over: str) -> Canvas:
        """A piece without the wall texture around it, to put it at any place."""
        c, wall = self.pieces[piece].copy(), self.pieces[over]
        todo = [(x, y) for x in range(S) for y in range(S) if x in (0, S - 1) or y in (0, S - 1)]
        seen = set()
        while todo:
            x, y = todo.pop()
            if (x, y) in seen or not (0 <= x < S and 0 <= y < S) or c.get(x, y) != wall.get(x, y):
                continue
            seen.add((x, y))
            todo += [(x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)]
        for x, y in seen:
            c.set(x, y, CLEAR)
        return c


def prop(folder: str, name: str, frame: int = 0) -> Canvas:
    """A finished prop, to put it next to the building."""
    sprite = Sprite.load(REPO / "art" / "sprites" / folder / f"{name}.sprite")
    c = Canvas(sprite.width, sprite.height)
    c.cells = [[sprite.legend[ch] for ch in row] for row in sprite.frames[frame]]
    return c


def tint(c: Canvas, x: int, y: int, step: int) -> None:
    name = c.get(x, y)
    if opaque(name):
        c.set(x, y, shade(name, step))


def swap(c: Canvas, ramps: dict[str, str]) -> Canvas:
    """Change whole ramps, keeping the index inside the new one."""
    out = c.copy()
    for row in out.cells:
        for i, name in enumerate(row):
            old, dot, index = name.partition(".")
            if dot and old in ramps:
                row[i] = f"{ramps[old]}.{min(int(index), top_index(ramps[old]))}"
    return out


# ------------------------------------------------------------------ walls

def wall(c: Canvas, kit: Kit, x: int, base: int, w: int, rows: int, shaded: bool = True, storeys: tuple = ()) -> None:
    """A front wall `w` px wide and `rows` tiles high. `storeys`: rows (from the
    bottom) that repeat the band of the top of the wall, between two floors."""
    for r in range(rows):
        row = "base" if r == 0 else "top" if (r == rows - 1 and rows > 2) or r in storeys else "mid"
        left, mid, right = (kit.pieces[f"wall_{side}_{row}"] for side in ("left", "mid", "right"))
        y0 = base - (r + 1) * S
        for i in range(w):
            source, sx = (left, i) if i < 8 else (right, S - (w - i)) if i >= w - 8 else (mid, i % S)
            for j in range(S):
                c.set(x + i, y0 + j, source.get(sx, j))
    if shaded:
        for i in range(w):
            for j, step in enumerate((-2, -2, -1, -1)):
                tint(c, x + i, base - rows * S + j, step)


def shade_column(c: Canvas, x: int, y0: int, y1: int, w: int = 5) -> None:
    """The shade that a part in front casts on the wall to its right."""
    for y in range(y0, y1):
        for i in range(w):
            tint(c, x + i, y, -1 if i else -2)


def put(c: Canvas, kit: Kit, piece: str, x: int, y: int, over: str = "wall_mid_mid") -> None:
    compose(c, kit.loose(piece, over), x, y)


def door(c: Canvas, kit: Kit, cx: int, base: int, open_: bool = False, step: bool = True) -> None:
    state = "open" if open_ else "closed"
    put(c, kit, f"door_top_{state}", cx - 16, base - 64)
    put(c, kit, f"door_{state}", cx - 16, base - 32, "wall_mid_base")
    if step:
        compose(c, kit.pieces["step"], cx - 16, base)


GLOW = {"bld_gloom": "bloom_yellow", "bld_glass": "bloom_yellow"}


def window(c: Canvas, kit: Kit, cx: int, y: int, kind: str = "a", lit: bool = False) -> None:
    piece = kit.loose(f"window_{kind}", "wall_mid_mid")
    if lit:
        piece = swap(piece, GLOW)
    compose(c, piece, cx - 16, y)


def gate(c: Canvas, kit: Kit, cx: int, base: int, w: int, h: int, frame: str, wood: str, pointed: bool = False,
         open_: bool = False) -> None:
    """A big double door with a stone or wooden frame."""
    def inside(x: float, y: int, grow: int) -> bool:
        half, top = w / 2 + grow, base - h - grow
        spring = top + half * (1.25 if pointed else 0.8)
        if abs(x) > half or y < top:
            return False
        if y >= spring:
            return True
        u = (spring - y) / (spring - top)
        return abs(x) <= half * ((1 - u ** 1.5) if pointed else math.sqrt(max(0.0, 1 - u * u)))

    for y in range(base - h - 6, base):
        for i in range(-w // 2 - 6, w // 2 + 6):
            x = i + 0.5
            if inside(x, y, 0):
                if open_:
                    name = "bld_gloom.0" if y < base - 10 else "bld_gloom.1"
                else:
                    plank = (i + 100) % 7
                    name = f"{wood}.{1 if plank == 0 else 4 if plank == 1 else 3}"
                    if i in (-1, 0):
                        name = f"{wood}.0"
                    if (base - y) % 18 in (6, 7):
                        name = "iron.3" if (base - y) % 18 == 7 else "iron.1"
                if not inside(x, y - 3, 0):
                    name = shade(name, -1)
                c.set(cx + i, y, name)
            elif inside(x, y, 5):
                edge = not inside(x, y, 4)
                joint = (y - base) % 10 == 0
                c.set(cx + i, y, f"{frame}.{1 if edge else 2 if joint else 4 if x < 0 or y < base - h else 3}")


# ------------------------------------------------------------------ roofs

def roof_texel(kit: Kit, x: int, y: int, variant: str = "") -> str:
    return kit.pieces[f"{variant}roof_slope_mid"].get(x % S, y % S)


def flat_roof(c: Canvas, kit: Kit, x: int, bottom: int, w: int, rows: int, variant: str = "") -> None:
    """The plain roof of the template, ridge along the front, any width."""
    for r in range(rows):
        row = "eave" if r == 0 else "ridge" if r == rows - 1 else "slope"
        left, mid, right = (kit.pieces[f"{variant}roof_{row}_{side}"] for side in ("left", "mid", "right"))
        for i in range(w):
            source, sx = (left, i) if i < 8 else (right, S - (w - i)) if i >= w - 8 else (mid, i % S)
            for j in range(S):
                name = source.get(sx, j)
                if name != CLEAR:
                    c.set(x + i, bottom - (r + 1) * S + j, name)


def shaped_roof(c: Canvas, kit: Kit, x: int, bottom: int, w: int, profile, variant: str = "", eave: bool = True,
                ridge: str | None = None, sag: float = 0.0) -> None:
    """A roof whose outline is `profile(t)`: its height in pixels at t = 0..1
    across. `ridge`: ramp of the band that follows the top."""
    part = layer(c.width, c.height)
    eave_piece = kit.pieces[f"{variant}roof_eave_mid"]
    tops = [round(profile((i + 0.5) / w)) for i in range(w)]
    for i, h in enumerate(tops):
        drop = round(sag * (1 - (2 * (i + 0.5) / w - 1) ** 2))
        for v in range(h):   # height above the eave
            y = bottom - 1 - v
            if eave and v < 10:
                name = eave_piece.get(i % S, S - 1 - v)
                if name == CLEAR:
                    continue
            else:
                name = roof_texel(kit, i, S - 1 - v + drop, variant)
            part.set(x + i, y, name)
    if ridge:
        for i, h in enumerate(tops):
            if h > 6:
                for d, lv in enumerate((4, 3, 1)):
                    part.set(x + i, bottom - h + d, f"{ridge}.{lv}")
    outline(part, -2)
    compose(c, part)


GABLES = {
    "tri": lambda t: max(0.0, 1 - abs(t)),
    "ogive": lambda t: max(0.0, 1 - abs(t)) ** 1.45,
    "round": lambda t: math.sqrt(max(0.0, 1 - t * t)),
    "hull": lambda t: max(0.0, 1 - abs(t) ** 1.9),
}


def front_wing(c: Canvas, kit: Kit, cx: int, base: int, w: int, rows: int, rise: int, depth: int, shape: str = "tri",
               trim: str = "wood", variant: str = "", over: int = 5) -> int:
    """A part of the building that looks at the front: its wall, its gable and
    its roof going back. Returns the y of the top of the gable."""
    g = GABLES[shape]
    x0 = cx - w // 2
    eaves = base - rows * S
    half = w / 2 + over
    part = layer(c.width, c.height)
    for i in range(-round(half), round(half)):
        t = (i + 0.5) / half
        rake = eaves + 4 - round(rise * g(t))
        for d in range(depth):
            y = rake - 1 - d
            along = abs(i) * (1.25 if shape != "round" else 1.0) + (0 if shape != "round" else abs(t) ** 3 * 20)
            name = roof_texel(kit, d, round(along) + 4, variant)
            part.set(cx + i, y, shade(name, -1) if i >= 0 else name)
    outline(part, -2)
    compose(c, part)
    wall(c, kit, x0, base, w, rows, shaded=False)
    texture = kit.pieces["wall_mid_mid"]
    for i in range(-(w // 2), w // 2):
        rake = eaves + 4 - round(rise * g((i + 0.5) / half))
        for y in range(rake, eaves):
            c.set(cx + i, y, texture.get((i + w // 2) % S, (y - eaves) % S))
        for d in range(5, 9):
            if rake + d < base:
                tint(c, cx + i, rake + d, -1)
    for i in range(-round(half), round(half)):   # the board along the edge of the roof
        rake = eaves + 4 - round(rise * g((i + 0.5) / half))
        after = eaves + 4 - round(rise * g((i + 1.5) / half))
        before = eaves + 4 - round(rise * g((i - 0.5) / half))
        low = max(rake + 5, before, after)
        for y in range(rake, low):
            lv = 4 if y == rake else 1 if y >= low - 1 else 3 if i < 0 else 2
            c.set(cx + i, y, f"{trim}.{lv}")
        tint(c, cx + i, rake - 1, -2)
    return eaves + 4 - rise


def cone(c: Canvas, kit: Kit, cx: int, bottom: int, r: int, h: int, power: float = 1.0, flat: bool = False,
         variant: str = "", ramps: dict | None = None) -> None:
    """A pointed roof on a tower; power > 1 curves it in like a spire, < 1 out."""
    part = layer(c.width, c.height)
    ry = 0 if flat else r * 0.28
    for i in range(-r, r):
        t = (i + 0.5) / r
        curve = ry * math.sqrt(1 - t * t)
        for y in range(bottom - h, round(bottom + curve)):
            v = (y - (bottom - h)) / h
            half = r * min(1.0, max(0.0, v)) ** power
            if abs(i + 0.5) > half and y < bottom:
                continue
            u = 0 if half < 1 else (i + 0.5) / max(half, abs(i + 0.5))
            name = roof_texel(kit, round(math.asin(max(-1, min(1, u))) * r * 0.75) + 64, round(y - curve - bottom) - 1, variant)
            step = 1 if u < -0.35 and u > -0.75 else -1 if u > 0.35 else 0
            if u > 0.75:
                step = -2
            part.set(cx + i, y, shade(name, step))
    outline(part, -2)
    compose(c, swap(part, ramps) if ramps else part)


def dome(c: Canvas, kit: Kit, cx: int, bottom: int, rx: int, h: int, variant: str = "") -> None:
    part = layer(c.width, c.height)
    ry = rx * 0.22
    for i in range(-rx, rx):
        t = (i + 0.5) / rx
        curve = ry * math.sqrt(1 - t * t)
        top = bottom - h * math.sqrt(1 - t * t)
        for y in range(round(top), round(bottom + curve)):
            v = (bottom - y) / h
            ring = math.sqrt(max(0.02, 1 - min(0.98, max(0.0, v)) ** 2))
            u = max(-1.0, min(1.0, t / ring))
            name = roof_texel(kit, round(math.asin(u) * rx * 0.8) + 64, round((y - curve - bottom) * 1.1), variant)
            step = 1 if u < -0.2 and v > 0.35 else -1 if u > 0.4 else 0
            part.set(cx + i, y, shade(name, -2 if u > 0.8 else step))
    outline(part, -2)
    compose(c, part)


def round_body(c: Canvas, kit: Kit, cx: int, base: int, r: int, h: int, foot: bool = True) -> None:
    """The wall of a round tower: the texture closes towards the sides."""
    mid, bottom = kit.pieces["wall_mid_mid"], kit.pieces["wall_mid_base"]
    part = layer(c.width, c.height)
    ry = r * 0.26
    for i in range(-r, r):
        t = (i + 0.5) / r
        lift = ry * (1 - math.sqrt(1 - t * t))
        tx = round(math.asin(t) * r * 0.9) + 64
        for v in range(h):
            source = bottom if foot and v < S else mid
            name = source.get(tx % S, S - 1 - v % S)
            step = 1 if -0.7 < t < -0.35 else -1 if t > 0.4 or t < -0.88 else 0
            if t > 0.78:
                step = -2
            if v >= h - 5:
                step -= 1
            part.set(cx + i, round(base - 1 - v - lift), shade(name, step))
    outline(part, -1)
    compose(c, part)


def battlements(c: Canvas, x: int, y: int, w: int, ramp: str, merlon: int = 8, h: int = 8) -> None:
    """A parapet on top of a square tower: y is its lower edge."""
    part = layer(c.width, c.height)
    rect(part, x, y - 7, w, 7, f"{ramp}.3")
    for i in range(0, w - merlon // 2, merlon + merlon // 2 + 1):
        width = min(merlon, w - i)
        rect(part, x + i, y - 7 - h, width, h, f"{ramp}.3")
        rect(part, x + i, y - 7 - h, width, 2, f"{ramp}.5")
        rect(part, x + i + width - 2, y - 5 - h, 2, h - 2, f"{ramp}.2")
    rect(part, x, y - 2, w, 2, f"{ramp}.1")
    outline(part, -2)
    compose(c, part)


# ------------------------------------------------------------------ details

def pole(c: Canvas, x: int, y0: int, y1: int, ramp: str, w: int = 3) -> None:
    for y in range(y0, y1):
        for i in range(w):
            c.set(x + i, y, f"{ramp}.{4 if i == 0 else 1 if i == w - 1 else 3}")


def slanted(c: Canvas, x0: int, y0: int, x1: int, y1: int, ramp: str, w: int = 3) -> None:
    n = max(abs(x1 - x0), abs(y1 - y0), 1)
    for k in range(n + 1):
        x, y = round(x0 + (x1 - x0) * k / n), round(y0 + (y1 - y0) * k / n)
        for i in range(w):
            c.set(x + i, y, f"{ramp}.{4 if i == 0 else 1 if i == w - 1 else 3}")


def pennant(c: Canvas, x: int, y: int, ramp: str, length: int = 16, h: int = 9, left: bool = False) -> None:
    for i in range(length):
        half = h * (1 - i / length) / 2
        wave = round(math.sin(i / 3) * 1.2)
        for j in range(round(-half), round(half) + 1):
            lv = 1 if abs(j) >= half - 0.5 else 3 if wave >= 0 else 2
            c.set(x + (-i if left else i), y + h // 2 + j + wave, f"{ramp}.{lv}")


def banner(c: Canvas, x: int, y: int, w: int, h: int, ramp: str, emblem: str = "prop_gold.4") -> None:
    """A long cloth hanging on a wall, with two tails and an emblem."""
    rect(c, x - 2, y - 2, w + 4, 2, "wood.2")
    for i in range(w):
        tail = h - (4 if abs(i - (w - 1) / 2) < w / 4 else 0)
        for j in range(tail):
            lv = 1 if i in (0, w - 1) or j >= tail - 1 else 2 if i % 5 == 3 else 3
            c.set(x + i, y + j, f"{ramp}.{lv}")
    mid, cy = x + w // 2, y + h // 3
    for d in range(4):
        for i in range(-3 + d, 3 - d + (w % 2)):
            c.set(mid + i, cy - d, emblem)
            c.set(mid + i, cy + d, emblem)


GLYPHS = {
    "mug": [".wwwww...", "wwwwwww..", ".aaaaa...", ".aybyahh.", ".aybya.h.", ".aybya.h.", ".aybyahh.", ".aybya...", ".aaaaa..."],
    "hammer": [".sssssss.", "sSSSSSSSs", "sSSSSSSSs", ".sssbsss.", "....b....", "....b....", "....b....", "....b....", "....b...."],
    "bag": ["...bbb...", "....r....", "...bbb...", "..byyyb..", ".byyyyyb.", ".byyoyyb.", ".byyyyyb.", ".byyyyyb.", "..bbbbb.."],
}
GLYPH_COLORS = {"w": "prop_white.4", "a": "wood.1", "y": "prop_gold.4", "b": "wood.1", "h": "wood.1", "o": "prop_gold.2",
                "s": "iron.1", "S": "iron.4", "r": "prop_red.3"}


def signboard(c: Canvas, x: int, y: int, glyph: str, frame: str, board: str, left: bool = False) -> None:
    """A big hanging sign that says what the house is. (x, y): the wall end of its arm."""
    side = -1 if left else 1
    for i in range(22):
        c.set(x + side * i, y, "iron.2")
        c.set(x + side * i, y + 1, "iron.0")
    bx = x + (-21 if left else 4)
    for k in (3, 13):
        c.set(bx + k, y + 2, "iron.2")
        c.set(bx + k, y + 3, "iron.1")
    rect(c, bx, y + 4, 18, 16, f"{frame}.1")
    rect(c, bx + 1, y + 5, 16, 14, f"{frame}.3")
    rect(c, bx + 2, y + 6, 14, 12, board)
    c.stamp(bx + 5, y + 7, GLYPHS[glyph], GLYPH_COLORS)


def awning(c: Canvas, x: int, y: int, w: int, h: int, cloth: str, plain: str, stripe: int = 8) -> None:
    """A striped awning over the counter of a shop."""
    part = layer(c.width, c.height)
    for i in range(w):
        ramp = cloth if (i // stripe) % 2 == 0 else plain
        for j in range(h):
            slant = i + round((j - h) * (0.5 - i / w) * 0.5)
            if 0 <= slant < w:
                lv = 4 if j < 3 else 3 if j < h - 7 else 2
                part.set(x + i, y + j, f"{ramp}.{min(lv, top_index(ramp))}")
        scallop = (0, 1, 2, 3, 3, 2, 1, 0)[(i * 8 // stripe) % 8]
        for j in range(h, h + 2 + scallop):
            part.set(x + i, y + j, f"{ramp}.{2 if j < h + 1 + scallop else 1}")
    outline(part, -2)
    compose(c, part)
    for i in range(w):
        for j in range(h + 6, h + 12):
            tint(c, x + i, y + j, -1)


def counter(c: Canvas, x: int, base: int, w: int, ramp: str, goods: tuple = ("prop_red", "prop_green", "prop_gold", "prop_blue")) -> None:
    """A shop counter with things to sell on it."""
    part = layer(c.width, c.height)
    rect(part, x, base - 22, w, 6, f"{ramp}.4")
    rect(part, x, base - 16, w, 16, f"{ramp}.2")
    for i in range(0, w, 8):
        rect(part, x + i, base - 16, 1, 16, f"{ramp}.1")
    outline(part, -2)
    for k, cx in enumerate(range(x + 7, x + w - 5, 11)):
        r = goods[k % len(goods)]
        for dx, dy, lv in ((0, 0, 3), (4, 0, 2), (2, -3, 4)):
            rect(part, cx + dx - 2, base - 24 + dy, 4, 4, f"{r}.{lv}")
            part.set(cx + dx + 1, base - 21 + dy, f"{r}.1")
    compose(c, part)


def ground_shadow(c: Canvas, base: int, reach: int = 24) -> None:
    """The shadow on the ground: a strip to the right and under the building."""
    spots = [(x + d, y + min(d, 3)) for y in range(base - reach, c.height) for x in range(c.width)
             if opaque(c.get(x, y)) for d in (2, 5)]
    for x, y in spots:
        if 0 <= x < c.width and 0 <= y < c.height and c.get(x, y) == CLEAR:
            c.set(x, y, SHADOW)


# ------------------------------------------------------------------ canvas and file

def ground(footprint: tuple[int, int], height: int) -> tuple[Canvas, int, int]:
    """(canvas, base, centre x) for a footprint in tiles and a height in pixels."""
    h = -(-(height + FOOT) // 16) * 16
    c = layer(footprint[0] * S + 2 * MARGIN, h)
    return c, h - FOOT, c.width // 2


def trim_top(frames: list[Canvas]) -> list[Canvas]:
    """Take away empty rows over the building, 16 at a time."""
    while all(name == CLEAR for c in frames for row in c.cells[:16] for name in row) and frames[0].height > 32:
        for c in frames:
            c.cells = c.cells[16:]
            c.height -= 16
    return frames


def calm(c: Canvas, most: float = 0.07) -> None:
    """Where small tiles are cut at an angle, single pixels are left all over:
    each one takes the color of the one at its left, until few remain."""
    rows = c.cells
    lonely = [(x, y) for y in range(1, c.height - 1) for x in range(1, c.width - 1)
              if rows[y][x] not in ("clear", "shadow")
              and all(n not in ("clear", "shadow", rows[y][x]) for n in (rows[y - 1][x], rows[y + 1][x], rows[y][x - 1], rows[y][x + 1]))]
    total = sum(n not in ("clear", "shadow") for row in rows for n in row)
    for x, y in lonely[::2] if len(lonely) > most * total else []:
        rows[y][x] = rows[y][x - 1]


def save(sprite_id: str, frames: list[Canvas], footprint: tuple[int, int] | None, path: str, shape: str = "") -> None:
    """`footprint` in tiles: its base is FOOT px over the bottom of the picture."""
    frames = trim_top(frames)
    for frame in frames:
        calm(frame)
    if footprint:
        w, d = footprint[0] * S, footprint[1] * S
        base = frames[0].height - FOOT
        depth = min(d, base)
        shape = f"rect {(frames[0].width - w) // 2},{base - depth},{w},{depth}"
    colors = {n for c in frames for row in c.cells for n in row}
    if len(colors) > 76:
        raise ValueError(f"{sprite_id}: {len(colors)} colors")
    from_pixels(sprite_id, "building", [c.rows() for c in frames], ["blocks"] if shape else [], collision=shape).save(OUT / f"{path}.sprite")
