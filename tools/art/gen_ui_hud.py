"""Interface pieces of the game screen (catalog section 6): portrait rings,
unit frames, action bar, bag and equipment slots, minimap, menu bar, target
ring, battle timer, Breach markers and realm list icons.

The layout follows WoW (round portraits, action bar at the bottom, round
minimap at the top right), the art is ours: dark wood, brass and iron, a
"lantern for the souls" on the action bar and a portolan compass on the
minimap. Run through tools/art/gen_ui.py.
"""

from __future__ import annotations

import math

from canvas import Canvas
from gen_ui_frames import ICONS_7, glyph_on, profile_frame
from gen_ui_lib import (B, CLEAR, I, OUTLINE, P, R, SHADOW, W, bevel, box, clear_disc, disc, fill,
                        lit, mirror_x, outline_shape, paste, rivet, ring, round_corners, save,
                        small_rivet, stamp, wood_panel)


def band_shade(ramp, hi=4, mid=3, lo=2, inner_lo=1):
    """Shading of a metal ring: dark outline at both edges, the outer half lit by
    the direction it faces, the inner half (a bevel that faces the centre) lit the
    other way round."""
    def shade(angle: float, t: float):
        if t < 0.14 or t > 0.86:
            return OUTLINE
        light = lit(angle)
        if t >= 0.5:
            return ramp(hi) if light > 0.35 else ramp(lo) if light < -0.35 else ramp(mid)
        light = -light
        return ramp(mid) if light > 0.35 else ramp(inner_lo) if light < -0.35 else ramp(lo)
    return shade


def rivets_on_ring(c: Canvas, cx: float, cy: float, r: float, count: int, start: float = 0, ramp=B) -> None:
    for k in range(count):
        a = math.radians(start + k * 360 / count)
        rivet(c, round(cx + r * math.cos(a)) - 1, round(cy + r * math.sin(a)) - 1, ramp)


# ------------------------------------------------------------------ portraits

def portrait_base(cx, cy, r_out, r_in, ramp, rivet_ramp, rivet_count) -> Canvas:
    c = Canvas(64, 64)
    ring(c, cx, cy, r_out, r_in, band_shade(ramp))
    rivets_on_ring(c, cx, cy, (r_out + r_in) / 2, rivet_count, 22.5, rivet_ramp)
    return c


DRAGON_HEAD = """
.......oo....oo.........
......oHo...oHo.........
.....oHSo..oHSo.........
....ooSSooooSSooooo.....
...oHHHSSSSSSSSSSSSoo...
..oHSSSSSSSoeEoSSSSSMo..
.oHSSSSSSSSoooSSSSSSMMo.
oHSSSSSSSSSSSSSSSSSSMMMo
oSSMMMMMMSSSSSSSSSSSMMMo
.oWoWoWooMMSSSSSSSSMMMo.
..o.o.o..oMMSSSSSSMMMo..
.oWoWoWo.oMMMSSSSMMMo...
..odddddddMMMMSSMMMo....
...ooooooooooddddoo.....
""".split()


def stone_colors() -> dict[str, str]:
    return {"o": R(0), "H": R(5), "S": R(4), "M": R(3), "d": R(2), "e": "fire.1", "E": "fire.4", "W": P(5)}


def portrait_ring() -> None:
    meta = lambda cx, cy, r: {"portrait_center": [cx, cy], "portrait_radius": r}
    c = portrait_base(32, 32, 31.5, 24, B, B, 8)
    save("ui.portrait_ring@player", [c], file_name="portrait_ring@player", **meta(32, 32, 24))
    c = portrait_base(32, 32, 31.5, 24, I, B, 8)
    save("ui.portrait_ring@target", [c], file_name="portrait_ring@target", **meta(32, 32, 24))
    c = portrait_base(32, 32, 21.5, 16, I, I, 4)
    save("ui.portrait_ring@party", [c], file_name="portrait_ring@party", **meta(32, 32, 16))
    # elite: the ring is a stone dragon biting its own tail (an ouroboros), with a
    # crest of spikes and two small wings
    c = Canvas(64, 64)
    paste(c, stone_wing(47, 16, [(53, 0), (63, 2), (63, 14)]), 0, 0)
    paste(c, stone_wing(16, 16, [(10, 0), (0, 2), (0, 14)]), 0, 0)
    cx, cy = 32, 34
    for angle in range(195, 346, 15):           # dorsal spikes on the upper half
        a = math.radians(angle)
        base_l = (cx + 27 * math.cos(a - 0.12), cy + 27 * math.sin(a - 0.12))
        base_r = (cx + 27 * math.cos(a + 0.12), cy + 27 * math.sin(a + 0.12))
        tip = (cx + 31.5 * math.cos(a), cy + 31.5 * math.sin(a))
        base_l, base_r, tip = [(round(px - 0.5), round(py - 0.5)) for px, py in (base_l, base_r, tip)]
        spike = Canvas(64, 64)
        spike.line([base_l, tip], R(4))
        spike.line([base_r, tip], R(2))
        spike.line([((base_l[0] + base_r[0]) // 2, (base_l[1] + base_r[1]) // 2), tip], R(3))
        outline_shape(spike, R(0))
        paste(c, spike, 0, 0)

    def scales(angle: float, t: float):
        if t < 0.12 or t > 0.9:
            return R(0)
        light = lit(angle) if t >= 0.5 else -lit(angle)
        if t >= 0.5 and (angle % 18) < 3:
            return R(2)                           # the edge of a scale
        return R(5) if light > 0.55 else R(4) if light > -0.1 else R(3) if light > -0.6 else R(2)
    ring(c, cx, cy, 28.5, 22, scales)
    stamp(c, 20, 0, DRAGON_HEAD, stone_colors())
    save("ui.portrait_ring@elite", [c], file_name="portrait_ring@elite", **meta(cx, cy, 22))


def stone_wing(sx: int, sy: int, tips: list[tuple[int, int]]) -> Canvas:
    """A small bat wing of stone: bones from the shoulder to the tips and a dark
    membrane between them with scalloped edges."""
    w = Canvas(64, 64)

    def inside(px, py, a, b, cpt):
        def side(p, q, r):
            return (q[0] - p[0]) * (r[1] - p[1]) - (q[1] - p[1]) * (r[0] - p[0])
        d1, d2, d3 = side(a, b, (px, py)), side(b, cpt, (px, py)), side(cpt, a, (px, py))
        return not ((d1 < 0 or d2 < 0 or d3 < 0) and (d1 > 0 or d2 > 0 or d3 > 0))

    for y in range(64):
        for x in range(64):
            for a, b in zip(tips, tips[1:]):
                if inside(x + 0.5, y + 0.5, (sx, sy), a, b):
                    mx, my = (a[0] + b[0]) / 2, (a[1] + b[1]) / 2
                    vx, vy = mx - sx, my - sy
                    n = math.hypot(vx, vy)
                    ccx, ccy = mx + vx / n * 2, my + vy / n * 2
                    rr = math.hypot(a[0] - b[0], a[1] - b[1]) * 0.4
                    if math.hypot(x + 0.5 - ccx, y + 0.5 - ccy) > rr:
                        w.set(x, y, R(1))
    for tx, ty in tips:
        w.line([(sx, sy), (tx, ty)], R(4))
    outline_shape(w, R(0))
    return w


# ------------------------------------------------------------------ unit frames

def bar_hole(c: Canvas, x0: int, y0: int, w: int, h: int = 8) -> None:
    """Where a bar (ui.bar) goes: the bar back, so the plate reads finished alone."""
    fill(c, x0, y0, x0 + w - 1, y0 + h - 1, W(1))
    box(c, x0, y0, x0 + w - 1, y0 + h - 1, OUTLINE)
    for x in range(x0 + 1, x0 + w - 1):
        c.set(x, y0 + 1, W(0))
        c.set(x, y0 + h - 2, W(2))


def plate(w: int, h: int, trim, seed: int) -> Canvas:
    c = Canvas(w, h)
    fill(c, 0, 0, w - 1, h - 1, W(3))
    wood_panel(c, 3, 3, w - 4, h - 4, 3, seed)
    box(c, 0, 0, w - 1, h - 1, OUTLINE)
    bevel(c, 1, 1, w - 2, h - 2, trim(4), trim(1))
    box(c, 2, 2, w - 3, h - 3, OUTLINE)
    round_corners(c, 0, 0, w - 1, h - 1, 2)
    return c


def unit_frame() -> None:
    # player: the portrait ring covers the left end (x < 24)
    c = plate(128, 48, B, 1)
    fill(c, 22, 4, 123, 15, W(0))           # name strip
    for x in range(22, 124):
        c.set(x, 16, W(2))
    bar_hole(c, 22, 19, 102)                 # health
    bar_hole(c, 22, 29, 102)                 # energy
    for x, y in ((118, 39), (24, 39)):
        rivet(c, x, y)
    for x in range(30, 116):
        if x % 6 == 0:
            c.set(x, 40, W(2)); c.set(x + 1, 40, W(2))
    save("ui.unit_frame@player", [c], file_name="unit_frame@player",
         name_rect=[24, 4, 98, 12], health_rect=[22, 19, 102, 8], energy_rect=[22, 29, 102, 8],
         ring_offset=[-40, -8])
    # target: mirrored, the portrait sits at the right end
    c = plate(128, 48, I, 2)
    fill(c, 4, 4, 105, 15, W(0))
    for x in range(4, 106):
        c.set(x, 16, W(2))
    bar_hole(c, 4, 19, 102)
    bar_hole(c, 4, 29, 102)
    for x, y in ((6, 39), (100, 39)):
        rivet(c, x, y)
    for x in range(12, 98):
        if x % 6 == 0:
            c.set(x, 40, W(2)); c.set(x + 1, 40, W(2))
    save("ui.unit_frame@target", [c], file_name="unit_frame@target",
         name_rect=[6, 4, 98, 12], health_rect=[4, 19, 102, 8], energy_rect=[4, 29, 102, 8],
         ring_offset=[104, -8])
    # party: lower plate for the small ring (radius 16)
    c = Canvas(128, 48)
    paste(c, plate(112, 36, I, 3), 0, 0)
    fill(c, 22, 4, 107, 14, W(0))
    bar_hole(c, 22, 17, 86, 7)
    bar_hole(c, 22, 25, 86, 7)
    save("ui.unit_frame@party", [c], file_name="unit_frame@party",
         name_rect=[24, 3, 82, 12], health_rect=[22, 17, 86, 7], energy_rect=[22, 25, 86, 7],
         plate_size=[112, 36], ring_offset=[-32, -14])


# ------------------------------------------------------------------ action bar

SLOT_PROFILE = [(OUTLINE, OUTLINE), (I(3), I(1)), (I(2), I(1)), (OUTLINE, OUTLINE)]


def slot_rim(size: int, profile, inner: str) -> Canvas:
    c = profile_frame(size, size, profile, inner)
    round_corners(c, 0, 0, size - 1, size - 1, 1)
    return c


def action_slot() -> None:
    # empty: the hole with its dark bottom
    c = slot_rim(40, SLOT_PROFILE, W(1))
    for x in range(4, 36):
        c.set(x, 4, W(0))
        c.set(x, 5, W(0))
    for y in range(4, 36):
        c.set(4, y, W(0))
    for x, y in ((1, 1), (37, 1), (1, 37), (37, 37)):
        small_rivet(c, x, y)
    save("ui.action_slot@empty", [c], file_name="action_slot@empty", icon_rect=[4, 4, 32, 32])
    # hover: a brass rim with a glow line inside, drawn over the icon
    c = slot_rim(40, [(OUTLINE, OUTLINE), (B(5), B(3)), (B(4), B(3)), (B(5), B(4))], CLEAR)
    for x, y in ((1, 1), (37, 1), (1, 37), (37, 37)):
        small_rivet(c, x, y)
    save("ui.action_slot@hover", [c], file_name="action_slot@hover", icon_rect=[4, 4, 32, 32], overlay=True)
    # pressed: the bevel turns round (sunken) and the icon edge darkens
    c = slot_rim(40, [(OUTLINE, OUTLINE), (I(1), I(3)), (B(2), B(4)), (OUTLINE, OUTLINE), (SHADOW, CLEAR)], CLEAR)
    for x, y in ((1, 1), (37, 1), (1, 37), (37, 37)):
        small_rivet(c, x, y)
    save("ui.action_slot@pressed", [c], file_name="action_slot@pressed", icon_rect=[4, 4, 32, 32], overlay=True)
    # cooldown: the hole veiled with the shadow colour (60 %), drawn over the icon
    c = slot_rim(40, SLOT_PROFILE, SHADOW)
    for x, y in ((1, 1), (37, 1), (1, 37), (37, 37)):
        small_rivet(c, x, y)
    save("ui.action_slot@cooldown", [c], file_name="action_slot@cooldown", icon_rect=[4, 4, 32, 32], overlay=True)


def beam(c: Canvas, x0: int, x1: int, seed: int) -> None:
    """The wooden beam behind the slots: iron bands top and bottom, 48 px high (y 16-63)."""
    for x in range(x0, x1 + 1):
        for y, name in ((16, OUTLINE), (17, I(3)), (18, I(2)), (19, OUTLINE),
                        (60, OUTLINE), (61, I(2)), (62, I(1)), (63, OUTLINE)):
            c.set(x, y, name)
    fill(c, x0, 20, x1, 59, W(2))
    # planks: broken grain strokes that repeat every 64 px (the centre piece tiles)
    for i, y in enumerate(range(23, 58, 4)):
        x = (i * 23 + seed * 7) % 64
        for k in range(64):
            px = (x + k) % 64
            if x0 <= px <= x1 and ((k + i * 5) % 16) < 6:
                c.set(px, y, W(1) if i % 2 else W(3))
    for x in range(x0, x1 + 1):
        c.set(x, 20, W(1))
        c.set(x, 59, W(1))


def action_bar() -> None:
    # centre: repeats horizontally under the slots
    c = Canvas(64, 64)
    beam(c, 0, 63, 3)
    for x in (6, 38):
        small_rivet(c, x, 17)
        small_rivet(c, x, 61)
    save("ui.action_bar@center", [c], file_name="action_bar@center", tile_x=True, slot_band=[0, 20, 64, 40])
    # left end: a post with a lantern for the souls (pale ghost light)
    c = Canvas(64, 64)
    beam(c, 36, 63, 3)
    for x in (44,):
        small_rivet(c, x, 17)
        small_rivet(c, x, 61)
    # post
    fill(c, 26, 6, 37, 63, W(3))
    box(c, 26, 6, 37, 63, OUTLINE)
    for y in range(7, 63):
        c.set(27, y, W(4))
        c.set(36, y, W(1))
        c.set(35, y, W(2))
    for y0 in (14, 54):                        # iron straps on the post
        fill(c, 25, y0, 38, y0 + 3, I(2))
        box(c, 25, y0, 38, y0 + 3, OUTLINE)
        for x in range(26, 38):
            c.set(x, y0 + 1, I(3))
        small_rivet(c, 30, y0 + 1, I)
    # finial
    stamp(c, 24, 0, "....oooooo.... ...oBBBBbbo... ..oBBbbbbbbo.. ..oooooooooo..",
          {"o": OUTLINE, "B": B(4), "b": B(2)})
    stamp(c, 25, 4, "oBBbbbbbbbbo", {"o": OUTLINE, "B": B(4), "b": B(2)})
    # bracket arm and lantern
    for x in range(10, 27):
        c.set(x, 9, OUTLINE)
        c.set(x, 10, I(3))
        c.set(x, 11, OUTLINE)
    lantern = """
......oo......
.....oIIo.....
....ooooo o...
..oooooooooo..
.oIIIIIIIIIIo.
.oioooooooooo.
.oiogglGGgoio.
.oiogllGGgoio.
.oioglLLLgoio.
.oioglLLLgoio.
.oiogllLlgoio.
.oioggllggoio.
.oiogggggg oio.
.oioooooooooo.
.oIIIIIIIIIIo.
..oiiiiiiiio..
...oooooooo...
.....oiio.....
......oo......
""".split()
    lantern = [row.replace(" ", "") for row in lantern]
    lantern = [row.ljust(14, ".")[:14] for row in lantern]
    stamp(c, 11, 11, lantern, {"o": OUTLINE, "I": I(3), "i": I(1), "g": "water.2", "l": "water.4",
                               "G": "water.5", "L": "seal.4"})
    save("ui.action_bar@left", [c], file_name="action_bar@left", slot_band=[0, 20, 64, 40])
    save("ui.action_bar@right", [mirror_x(c)], file_name="action_bar@right", slot_band=[0, 20, 64, 40])


# ------------------------------------------------------------------ bags and equipment

def item_slot(silhouette: list[str] | None = None) -> Canvas:
    c = slot_rim(36, [(OUTLINE, OUTLINE), (W(3), W(1))], W(1))
    for x in range(2, 34):
        c.set(x, 2, W(0))
    for y in range(2, 34):
        c.set(2, y, W(0))
    if silhouette:
        w, h = len(silhouette[0]), len(silhouette)
        x0, y0 = (36 - w) // 2 + 1, (36 - h) // 2 + 1
        stamp(c, x0, y0, silhouette, {"#": W(3), "+": W(4)})
        # top edge of the silhouette catches the light
        for y in range(h):
            for x in range(w):
                if silhouette[y][x] == "#" and (y == 0 or silhouette[y - 1][x] != "#"):
                    c.set(x0 + x, y0 + y, W(4))
    return c


SILHOUETTES = {
    "bag": "....####.... ...#....#... ..########.. .##########. ############ ############ "
           "#####..##### #####..##### ############ ############ .##########. ..########..",
    "head": ".....####..... ...########... ..##########.. .############. .############. "
            ".###......###. .##.##..##.##. .##.##..##.##. .##..#..#..##. .##........##. "
            "..##......##.. ...###..###...",
    "shoulders": "..####......####.. .######....######. ########..######## ########..######## "
                 "########..######## .######....######. ..#..#......#..#..",
    "chest": ".###......###. #####....##### ############## ############## .############. "
             ".############. ..##########.. ..##########.. ..##########.. ...########...",
    "hands": "...#.#.#.... ..##.#.#.#.. ..##.#.#.#.. ..#########. #.#########. ##########.. "
             ".#########.. ..#######... ..#######... ..#######...",
    "legs": "############ ############ #####..##### ####....#### ####....#### ####....#### "
            "####....#### ####....#### .###....###. .###....###.",
    "feet": "...#####.... ...#####.... ...#####.... ...#####.... ...#####.... ...######... "
            "...########. ..########## ..##########",
    "waist": "############## ############## #####....##### #####.##.##### #####....##### "
             "############## ##############",
    "back": "....######.... ...########... ..##########.. ..##########.. .############. "
            ".############. .############. ############## ############## ##.##.##.##.##",
    "main_hand": "...........## ..........### .........###. ........###.. .......###... "
                 "......###.... ..#..###..... ..#.###...... ...###....... ..###.#...... "
                 ".##....#..... ##...........",
    "off_hand": "############ ############ ############ ############ ############ "
                ".##########. .##########. ..########.. ...######... ....####....",
    "ranged": "#.##...... #..##..... #...##.... #....##... #....##... #....##... #....##... "
              "#...##.... #..##..... #.##......",
    "ring": "...##... ..####.. .######. ##....## ##....## ##....## .##..##. ..####..",
    "neck": "##........## .##......##. ..##....##.. ...##..##... ....####.... ...######... "
            "..########.. ..########.. ...######...",
}


def bag_slot() -> None:
    save("ui.bag_slot@item", [item_slot()], file_name="bag_slot@item", icon_rect=[2, 2, 32, 32])
    save("ui.bag_slot@bag", [item_slot(SILHOUETTES["bag"].split())], file_name="bag_slot@bag",
         icon_rect=[2, 2, 32, 32])


EQUIP_PATTERNS = {
    "head": """
.....########.....
...############...
..##############..
.################.
.################.
##################
##################
##################
####..........####
####..........####
##################
######.#..#.######
######.#..#.######
##################
.################.
.################.
..##############..
...############...
""",
    "shoulders": """
...######....######...
.#########..#########.
###########.##########
##########..##########
##########..##########
##########..##########
......................
##########..##########
.#########..#########.
......................
.########....########.
..######......######..
""",
    "chest": """
#####..........#####
######........######
#######......#######
####################
####################
####################
#########..#########
####################
.##################.
.########..########.
..################..
..################..
...######..######...
...##############...
......................
..################..
.##################.
""",
    "hands": """
....##.##.##......
....##.##.##.##...
....##.##.##.##...
....##.##.##.##...
....##.##.##.##...
....###########...
##..###########...
###.###########...
.###.##########...
..#############...
...############...
....##########....
....##########....
.....########.....
....##########....
....##########....
""",
    "legs": """
################
################
#######..#######
######....######
######....######
######....######
######....######
######....######
######....######
######....######
######....######
######....######
######....######
######....######
######....######
######....######
######....######
######....######
######....######
""",
    "feet": """
....########......
....########......
....########......
...##########.....
...##########.....
....########......
....########......
....########......
....#########.....
....##########....
....############..
...##############.
..################
..################
..################
""",
    "waist": """
......................
######################
######################
########......########
########.####.########
########.####.########
########......########
######################
######################
...#####..............
...#####..............
...#####..............
....###...............
""",
    "back": """
.......######.......
......########......
.....##########.....
.....##########.....
......########......
...##############...
..################..
..################..
..####.######.####..
.#####.######.#####.
.#####.######.#####.
.####.########.####.
####.##########.####
####.##########.####
###.############.###
####################
""",
}


def drawn_silhouettes() -> dict[str, list[str]]:
    """The equipment shapes that are easier to draw with lines than to type."""
    def rows(c: Canvas) -> list[str]:
        return ["".join("#" if n != CLEAR else "." for n in row) for row in c.cells]

    out = {}
    c = Canvas(22, 22)                                  # sword, point up-right
    for start, end in (((6, 15), (20, 1)), ((7, 15), (21, 1)), ((7, 14), (20, 1)), ((7, 16), (21, 2))):
        c.line([start, end], "#")                       # blade, 3 px wide
    for d in (0, 1):
        c.line([(2 + d, 12), (9 + d, 19)], "#")         # cross guard
    for d in (0, 1):
        c.line([(4 + d, 17), (1 + d, 20)], "#")         # grip
    fill(c, 0, 20, 1, 21, "#")
    out["main_hand"] = rows(c)
    c = Canvas(18, 21)                                  # heater shield with a boss
    for y in range(21):
        for x in range(18):
            u, v = (x + 0.5 - 9) / 9, (y + 0.5) / 21
            if v < 0.42 or abs(u) <= math.sqrt(max(0, 1 - ((v - 0.42) / 0.6) ** 2)):
                c.set(x, y, "#")
    for y in range(2, 13):
        c.set(8, y, CLEAR) if y not in (6, 7, 8) else None
    for x in range(3, 15):
        c.set(x, 7, CLEAR) if x not in (7, 8, 9) else None
    out["off_hand"] = rows(c)
    c = Canvas(16, 22)                                  # bow and string
    for y in range(22):
        for x in range(16):
            d = math.hypot(x + 0.5 - 1, (y + 0.5 - 11) * 1.0)
            if 11.6 <= d <= 13.6 and x >= 4:
                c.set(x, y, "#")
    for y in range(1, 21):
        c.set(4, y, "#")
    out["ranged"] = rows(c)
    c = Canvas(18, 20)                                  # ring with a gem on top
    for y in range(20):
        for x in range(18):
            d = math.hypot(x + 0.5 - 9, (y + 0.5 - 12.5) * 1.1)
            if 4.4 <= d <= 7.4:
                c.set(x, y, "#")
    stamp(c, 5, 0, "..####.. .######. ######## .######. ..####..", {"#": "#"})
    out["ring"] = rows(c)
    c = Canvas(20, 21)                                  # amulet on a chain
    for d in (0, 1):
        c.line([(1 + d, 0), (9 + d, 10)], "#")
        c.line([(18 - d, 0), (10 - d, 10)], "#")
    disc(c, 10, 15.5, 5.2, "#")
    disc(c, 10, 15.5, 2.2, CLEAR)
    out["neck"] = rows(c)
    return out


def equip_slot() -> None:
    shapes = {name: text.split() for name, text in EQUIP_PATTERNS.items()}
    shapes.update(drawn_silhouettes())
    for name in ("head", "shoulders", "chest", "hands", "legs", "feet", "waist", "back",
                 "main_hand", "off_hand", "ranged", "ring", "neck"):
        rows = shapes[name]
        width = max(len(r) for r in rows)
        save(f"ui.equip_slot@{name}", [item_slot([r.ljust(width, ".") for r in rows])],
             file_name=f"equip_slot@{name}", icon_rect=[2, 2, 32, 32])


# ------------------------------------------------------------------ minimap

def minimap_ring() -> None:
    cx, cy, r_out, r_in = 80, 84, 75.5, 63
    c = Canvas(160, 160)
    # iron outer band and a brass inner band with compass ticks
    ring(c, cx, cy, r_out, 68.5, band_shade(I))
    ring(c, cx, cy, 69.5, r_in, band_shade(B, 4, 3, 2, 2))
    for k in range(32):
        a = math.radians(k * 360 / 32 - 90)
        length = 3 if k % 8 == 0 else 2 if k % 4 == 0 else 1
        for step in range(length):
            rr = r_in + 1 + step
            x, y = round(cx + rr * math.cos(a) - 0.5), round(cy + rr * math.sin(a) - 0.5)
            c.set(x, y, OUTLINE)
    rivets_on_ring(c, cx, cy, 72, 12, 15, B)
    # zone name plate on top, with the north mark under it
    plate_c = Canvas(124, 18)
    fill(plate_c, 0, 0, 123, 17, W(1))
    box(plate_c, 0, 0, 123, 17, OUTLINE)
    bevel(plate_c, 1, 1, 122, 16, B(4), B(1))
    box(plate_c, 2, 2, 121, 15, OUTLINE)
    fill(plate_c, 3, 3, 120, 14, W(1))
    round_corners(plate_c, 0, 0, 123, 17, 2)
    for x in (4, 117):
        small_rivet(plate_c, x, 7)
    paste(c, plate_c, 18, 0)
    north = ["...oo...", "..oHHo..", ".oHHSSo.", "oHHSSSSo", ".ooSSoo.", "..oSSo..", "..oSSo..", "...oo..."]
    stamp(c, 76, 17, north, {"o": OUTLINE, "H": B(5), "S": B(3)})
    save("ui.minimap_ring@ring", [c], file_name="minimap_ring@ring", map_center=[cx, cy], map_radius=r_in,
         zone_text_rect=[26, 3, 108, 12], buttons={"zoom": [12, 134], "map": [2, 108], "calendar": [134, 140]})
    icons = {
        "zoom": ".###.. #...#. #...#. #...#. .####. ....##",
        "map": "#.#.#. ###### #.#.## ###### #.#.#. ######",
        "calendar": "..##.. .####. .####. .####. ###### ..##..",
    }
    for name, icon in icons.items():
        for state in ("normal", "hover", "pressed"):
            b = Canvas(16, 16)
            face = {"normal": 3, "hover": 4, "pressed": 2}[state]
            ring(b, 8, 8, 7.6, 0, lambda a, t, f=face: OUTLINE if t > 0.86 else
                 (B(f + 1) if lit(a) > 0.3 and t > 0.55 else B(f - 1) if lit(a) < -0.3 and t > 0.55 else B(f)))
            off = 1 if state == "pressed" else 0
            stamp(b, 5 + off, 5 + off, icon.split(), {"#": W(0)})
            save(f"ui.minimap_ring@{name}_{state}", [b], file_name=f"minimap_ring@{name}_{state}")


# ------------------------------------------------------------------ menu bar

MENU_ICONS = {
    "character": "....####.... ...######... ..########.. ..##.##.##.. ..########.. ...######... "
                 "....####.... ..########.. .##########. ############ ############",
    "spells": "............ .####..####. #....##....# #.##.##.##.# #....##....# #.##.##.##.# "
              "#....##....# #.##.##.##.# #....##....# .####..####. .....##.....",
    "professions": "..######.... .########... .########... ..######.... ....##...... ....##...... "
                   "....##...... ....##...... ....##...... ....##...... ....##......",
    "quests": "..########.. .#........#. .#...##...#. .#...##...#. .#...##...#. .#...##...#. "
              ".#........#. .#...##...#. .#........#. ..########..",
    "faction": "##.......... ########.... ##########.. ##########.. ########.... ##.......... "
               "##.......... ##.......... ##.......... ##.......... ##..........",
    "map": ".....#..... ....###.... ....###.... ...#...#... .##.....##. ###..#..### .##.....##. "
           "...#...#... ....###.... ....###.... .....#.....",
    "bags": "....####.... ...#....#... ..########.. .####..####. #####..##### ############ "
            "############ ############ .##########. ..########..",
    "options": "....##.... .#.####.#. .########. ..##..##.. ###....### ###....### ..##..##.. "
               ".########. .#.####.#. ....##....",
}


def menu_bar() -> None:
    for name, icon in MENU_ICONS.items():
        rows = icon.split()
        for state in ("normal", "hover"):
            c = Canvas(24, 24, W(2) if state == "normal" else W(3))
            box(c, 0, 0, 23, 23, OUTLINE)
            bevel(c, 1, 1, 22, 22, B(4) if state == "normal" else B(5), B(1) if state == "normal" else B(3))
            box(c, 2, 2, 21, 21, OUTLINE)
            for x in range(3, 21):
                c.set(x, 3, W(3) if state == "normal" else W(4))
            round_corners(c, 0, 0, 23, 23, 1)
            x0, y0 = (24 - len(rows[0])) // 2, (24 - len(rows)) // 2
            glyph_on(c, x0, y0, icon, P(4) if state == "normal" else P(5), W(0))
            save(f"ui.menu_bar@{name}_{state}", [c], file_name=f"menu_bar@{name}_{state}")


# ------------------------------------------------------------------ markers

def target_ring() -> None:
    """Selection ellipse on the ground. From the outside in: a dark edge (reads on
    snow and sand), the coloured band with four bright dashes that turn, a pale
    line (reads on grass and dirt) and a dark inner edge."""
    f = lambda i: f"ui_friendly.{i}"
    rx, ry = 31.0, 15.0
    frames = []
    for frame in range(4):
        c = Canvas(64, 32)
        for y in range(32):
            for x in range(64):
                px, py = x + 0.5 - 32, y + 0.5 - 16
                d = math.hypot(px / rx, py / ry)
                if d > 1 or d == 0:
                    continue
                a = math.atan2(py, px)
                r_dir = 1 / math.hypot(math.cos(a) / rx, math.sin(a) / ry)
                t = (1 - d) * r_dir                  # pixels in from the outer edge
                bright = (math.degrees(a) - frame * 22.5) % 90 < 40
                if t < 1.0:
                    c.set(x, y, f(0))
                elif t < 2.9:
                    c.set(x, y, f(3) if bright else f(2))
                elif t < 3.9:
                    c.set(x, y, "ui_font.1" if bright else f(3))
                elif t < 4.9:
                    c.set(x, y, f(0))
        frames.append(c)
    variants = {"neutral": {"ui_friendly": "ui_neutral"}, "hostile": {"ui_friendly": "ui_hostile"}}
    save("ui.target_ring", frames, variants=variants, fps=6,
         reaction={"ui.target_ring": "amistoso", "@neutral": "neutral", "@hostile": "hostil"})


def battle_timer() -> None:
    """A bronze bell with a clock face: four marks, one battle every 6 hours."""
    c = Canvas(64, 64)
    cx, cy = 32, 36

    def half_width(y: int) -> float:
        if y < 14:
            return math.sqrt(max(0.0, 64 - (14 - y) ** 2)) * 1.2   # the dome
        return 9.6 + (y - 14) * 0.28 + max(0, y - 46) ** 2 * 0.12  # body and flared lip

    for y in range(6, 56):
        hw = half_width(y)
        for x in range(64):
            u = (x + 0.5 - 32) / max(hw, 0.1)
            if abs(u) <= 1:
                name = B(5) if -0.62 < u < -0.38 else B(4) if u < -0.1 else B(3) if u < 0.45 else B(2)
                c.set(x, y, name)
    for x in range(64):                         # the lip: a light rim and a dark underside
        if c.get(x, 53) not in (None, CLEAR):
            c.set(x, 53, B(4))
            c.set(x, 54, B(3))
            c.set(x, 55, B(1))
    for x in range(20, 45):                     # a raised band around the shoulder
        if c.get(x, 17) not in (None, CLEAR):
            c.set(x, 17, B(1))
            c.set(x, 18, B(4) if x < 34 else B(3))
    stamp(c, 28, 0, "..oooo.. .oBBbbo. oBo..obo oBo..obo .oBBbbo.", {"o": OUTLINE, "B": B(4), "b": B(2)})
    outline_shape(c, OUTLINE)
    disc(c, cx, cy, 10.5, OUTLINE)
    disc(c, cx, cy, 9.5, P(4))
    ring(c, cx, cy, 9.5, 7.5, lambda a, t: P(5) if lit(a) > 0.2 else P(3) if lit(a) < -0.2 else P(4))
    for ax, ay in ((0, -1), (1, 0), (0, 1), (-1, 0)):
        for k in (6, 7, 8):
            c.set(cx - 1 + (ax * k if ax >= 0 else ax * k + 1), cy - 1 + (ay * k if ay >= 0 else ay * k + 1), W(1))
    for k in range(12):
        if k % 3:
            a = math.radians(k * 30)
            c.set(round(cx - 0.5 + 7.5 * math.cos(a)), round(cy - 0.5 + 7.5 * math.sin(a)), P(1))
    save("ui.battle_timer@bell", [c], file_name="battle_timer@bell", pivot=[cx, cy])
    hand = Canvas(64, 64)
    stamp(hand, cx - 3, cy - 8, "..o.. .oHo. .oHo. oHHHo .oSo. .oSo. .oSo. .oSo. oSSSo .ooo.",
          {"o": W(0), "H": "ui_blood.3", "S": W(2)})
    save("ui.battle_timer@hand", [hand], file_name="battle_timer@hand", pivot=[cx - 0.5, cy],
         note="rota alrededor de pivot; apunta arriba en 0 grados")


def breach_status() -> None:
    tear = ["...h...", "..hl...", "..hlv..", "...lv..", "..hlv..", ".hlv...", ".hlv...", "..lv...",
            "..hlv..", "...lv..", "..hlv..", "..lv...", "...v..."]
    looks = {
        "neutral": (I, ("rock", 2, 3), ("veil", 3, 5, 2)),
        "seal": (B, ("seal", 1, 2), ("seal", 3, 4, 2)),
        "veil": (I, ("veil", 1, 2), ("veil", 4, 5, 3)),
        "contested": (B, ("seal", 1, 2), ("fire", 3, 5, 2)),
    }
    for name, (rim, (face, f0, f1), (tr, t0, t1, t2)) in looks.items():
        c = Canvas(32, 32)
        disc(c, 16, 16, 13.5, f"{face}.{f0}")
        if name == "contested":
            for y in range(32):
                for x in range(16, 32):
                    if c.cells[y][x] != CLEAR:
                        c.set(x, y, "veil.1")
        ring(c, 16, 16, 13.5, 11.5, lambda a, t, f=face, f1=f1: f"{f}.{f1}" if lit(a) > 0.3 else None)
        ring(c, 16, 16, 15.5, 13.5, band_shade(rim))
        stamp(c, 13, 9, tear, {"h": f"{tr}.{t1}", "l": f"{tr}.{t0}", "v": f"{tr}.{t2}"})
        save(f"ui.breach_status@{name}", [c], file_name=f"breach_status@{name}")


def realm_list() -> None:
    def bars(levels: int, ramp: str, top: int, mid: int) -> Canvas:
        c = Canvas(16, 16)
        for i, height in enumerate((5, 8, 11)):
            x0 = 2 + i * 4
            y0 = 14 - height
            full = i < levels
            fill(c, x0, y0, x0 + 3, 14, OUTLINE)
            fill(c, x0 + 1, y0 + 1, x0 + 2, 13, f"{ramp}.{mid}" if full else W(1))
            if full:
                c.set(x0 + 1, y0 + 1, f"{ramp}.{top}")
                c.set(x0 + 2, y0 + 1, f"{ramp}.{top}")
        return c
    save("ui.realm_list@low", [bars(1, "ui_friendly", 3, 2)], file_name="realm_list@low")
    save("ui.realm_list@medium", [bars(2, "ui_neutral", 3, 2)], file_name="realm_list@medium")
    save("ui.realm_list@high", [bars(3, "fire", 4, 2)], file_name="realm_list@high")
    save("ui.realm_list@full", [bars(3, "ui_hostile", 3, 2)], file_name="realm_list@full")
    c = Canvas(16, 16)
    star = "......o...... .....oHo..... .....oHo..... ....oHSSo.... oooooHSSooooo .oHHHHSSSSSo. " \
           "..oHHSSSSSo.. ...oSSSSSo... ..oSSSooSSo.. ..oSoo..oSo.. .oSo.....oSo. .oo.......oo."
    stamp(c, 1, 2, star.split(), {"o": OUTLINE, "H": B(5), "S": B(3)})
    save("ui.realm_list@recommended", [c], file_name="realm_list@recommended")


def generate() -> None:
    portrait_ring()
    unit_frame()
    action_slot()
    action_bar()
    bag_slot()
    equip_slot()
    minimap_ring()
    menu_bar()
    target_ring()
    battle_timer()
    breach_status()
    realm_list()
