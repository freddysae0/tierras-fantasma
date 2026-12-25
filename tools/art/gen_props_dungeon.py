"""What furnishes the eight dungeons (catalog section 3.7).

    python tools/art/gen_props_dungeon.py

Writes art/sprites/props/dungeon/. Same rules as the other props
(gen_props_lib.py): 60 degree view, light from above and a bit from the left,
a dark rim of each material and a shadow on the ground. The big ones have a
footprint in shared/data/world_objects.json (ids 500-699).
"""

from __future__ import annotations

import math

from gen_building_ornaments import gear, torn_sail
from gen_building_lib import pole, slanted
from gen_props_lib import (SHADOW, blob, compose, cylinder_level, ellipse, flame, layer, line, outline, planks, poly, rect,
                           rng_for, shade, shadow_ellipse, write)

FOLDER = "props/dungeon"
FRAMES = 4


def turn(f: int, phase: float = 0.0) -> float:
    return math.sin(2 * math.pi * (f / FRAMES + phase))


def solid(c, draw, darken: int | None = -2) -> None:
    """Draw a part on its own layer, give it its dark rim and put it on the piece."""
    part = layer(c.width, c.height)
    draw(part)
    outline(part, darken)
    compose(c, part)


def column(c, cx, base, r, h, ramp, flute=0, bands=()) -> None:
    """A round shaft, lit a bit from the left."""
    part = layer(c.width, c.height)
    for i in range(-r, r):
        t = (i + 0.5) / r
        lift = r * 0.3 * (1 - math.sqrt(1 - t * t))
        lv = cylinder_level(i, -r, 2 * r, [2, 4, 4, 3, 3, 2, 1])
        if flute and (i + 100) % flute == 0:
            lv = max(1, lv - 1)
        for v in range(h):
            step = 1 if v in bands else -1 if v + 1 in bands else 0
            part.set(cx + i, round(base - v - lift), shade(f"{ramp}.{min(4, lv)}", step))
    outline(part, -2)
    compose(c, part)


def slab(c, cx, y, w, h, ramp, top=5) -> None:
    """A block seen from above: its lit top and its front."""
    def draw(p):
        rect(p, cx - w // 2, y, w, h, f"{ramp}.{top}")
        rect(p, cx - w // 2, y + h // 2, w, h - h // 2, f"{ramp}.{top - 2}")
        rect(p, cx - w // 2, y + h // 2, w, 1, f"{ramp}.{top - 1}")
    solid(c, draw)


# ------------------------------------------------------------------ 1. the ship

def ship_mast():
    c = layer(128, 192)
    shadow_ellipse(c, 68, 180, 22, 7)
    for x in (12, 116):
        line(c, [(64, 22), (x, 176)], "prop_burlap.2")
        line(c, [(65, 22), (x + 1, 176)], "prop_burlap.3")
    column(c, 64, 182, 7, 176, "bld_shipwood")
    solid(c, lambda p: rect(p, 14, 40, 100, 6, "bld_shipwood.4"))
    rect(c, 15, 44, 98, 1, "bld_shipwood.2")
    torn_sail(c, 20, 47, 88, 84)
    for y in (100, 140, 160):
        rect(c, 56, y, 16, 3, "prop_burlap.4")
        rect(c, 56, y + 2, 16, 1, "prop_burlap.1")
    solid(c, lambda p: ellipse(p, 64, 180, 13, 6, "bld_shipwood.4"))
    return c


def capstan():
    c = layer(64, 64)
    shadow_ellipse(c, 34, 52, 24, 8)
    for x0, y0, x1, y1 in ((32, 26, 5, 34), (32, 26, 59, 34), (32, 26, 14, 14), (32, 26, 50, 14)):
        slanted(c, x0, y0, x1, y1, "wood", 4)
    column(c, 32, 54, 14, 26, "wood", 6)
    for y in (36, 40, 44):
        for i in range(-13, 14):
            c.set(32 + i, y + 6 - round(4 * (1 - math.sqrt(1 - (i / 14) ** 2))), f"prop_burlap.{4 if i < 3 else 2}")
            c.set(32 + i, y + 7 - round(4 * (1 - math.sqrt(1 - (i / 14) ** 2))), "prop_burlap.1")
    solid(c, lambda p: ellipse(p, 32, 26, 16, 7, "wood.4"))
    ellipse(c, 32, 25, 11, 4, "wood.5")
    ellipse(c, 32, 25, 4, 1.8, "iron.2")
    return c


def hammock():
    c = layer(64, 48)
    shadow_ellipse(c, 33, 42, 24, 4)
    for x in (4, 56):
        pole(c, x, 8, 43, "bld_shipwood", 4)
    def cloth(p):
        for i in range(48):
            t = i / 47
            dip = 9 * 4 * t * (1 - t)
            for j in range(round(5 + 12 * math.sin(math.pi * t))):
                p.set(8 + i, round(9 + dip) + j, f"bld_sail.{4 if j < 6 else 2}")
    solid(c, cloth)
    line(c, [(6, 10), (12, 16)], "prop_burlap.3")
    line(c, [(58, 10), (52, 16)], "prop_burlap.3")
    return c


def rope_coil():
    c = layer(32, 32)
    shadow_ellipse(c, 18, 24, 12, 5)
    for k in range(4):
        solid(c, lambda p, k=k: ellipse(p, 16, 23 - k * 3, 12 - k * 0.5, 6, f"prop_burlap.{(1, 2, 3, 4)[k]}"))
    ellipse(c, 16, 14, 6, 2.6, "prop_burlap.0")
    line(c, [(25, 20), (29, 25), (26, 28)], "prop_burlap.2")
    return c


def ship_lantern(f):
    c = layer(32, 64)
    shadow_ellipse(c, 17, 59, 8, 3)
    pole(c, 14, 20, 60, "bld_shipwood", 4)
    solid(c, lambda p: rect(p, 7, 19, 18, 3, "bld_shipwood.4"))
    solid(c, lambda p: poly(p, [(16, 1), (24, 8), (8, 8)], "iron.3"))
    solid(c, lambda p: rect(p, 9, 8, 14, 11, "bld_ghost.2"))
    ellipse(c, 16, 14, 3.5 + (f % 2), 4 + (f % 2) * 0.6, "bld_ghost.3")
    ellipse(c, 16, 14.5, 2, 2.6, "bld_ghost.4")
    for x in (12, 19):
        rect(c, x, 8, 1, 11, "iron.1")
    return c


# ------------------------------------------------------------------ 2. the mine

def mine_frame():
    c = layer(96, 96)
    for x in (4, 82):
        shadow_ellipse(c, x + 7, 90, 9, 3)
        solid(c, lambda p, x=x: planks(p, x, 16, 10, 74, "wood", False, 3, 5, f"mine{x}"))
    for x0, x1 in ((14, 30), (78, 62)):
        slanted(c, x0, 38, x1, 20, "wood", 5)
    def beam(p):
        rect(p, 0, 8, 96, 12, "wood.3")
        rect(p, 0, 8, 96, 3, "wood.5")
        rect(p, 0, 17, 96, 3, "wood.1")
        for x in (9, 87):
            rect(p, x - 1, 12, 3, 3, "iron.3")
    solid(c, beam)
    line(c, [(48, 20), (48, 28)], "iron.2")
    solid(c, lambda p: rect(p, 44, 28, 9, 10, "fire.3"))
    rect(c, 47, 31, 3, 5, "fire.4")
    rect(c, 43, 27, 11, 2, "iron.2")
    return c


def mine_cart():
    c = layer(64, 64)
    shadow_ellipse(c, 34, 54, 26, 6)
    for k, (x, y, r) in enumerate(((20, 22, 9), (34, 18, 10), (46, 23, 8), (28, 27, 8), (40, 28, 8))):
        solid(c, lambda p, x=x, y=y, r=r, k=k: blob(p, x, y, r, r * 0.75, "bld_slate" if k % 2 else "iron", 1, 4))
    def tub(p):
        poly(p, [(6, 26), (58, 26), (52, 50), (12, 50)], "iron.2")
        poly(p, [(6, 26), (58, 26), (57, 30), (7, 30)], "iron.4")
        for x in (18, 32, 45):
            rect(p, x, 30, 2, 20, "iron.1")
            p.set(x, 33, "iron.4")
            p.set(x, 46, "iron.4")
    solid(c, tub)
    for x in (17, 47):
        solid(c, lambda p, x=x: ellipse(p, x, 52, 6.5, 6.5, "iron.3"))
        ellipse(c, x, 52, 3, 3, "iron.1")
    return c


def canary_cage():
    c = layer(32, 64)
    shadow_ellipse(c, 17, 59, 8, 3)
    pole(c, 6, 6, 60, "wood", 3)
    solid(c, lambda p: rect(p, 6, 5, 14, 3, "wood.4"))
    line(c, [(18, 8), (18, 14)], "iron.3")
    for y in range(15, 34):
        half = 8 if y > 21 else round(math.sqrt(max(0, 64 - (21 - y) ** 2 * 1.6)))
        for x in range(-half, half + 1):
            edge = abs(x) == half or (x + 8) % 4 == 0 or y == 33
            if edge:
                c.set(18 + x, y, "iron.4" if x < 2 else "iron.3")
    solid(c, lambda p: ellipse(p, 18, 27, 3.6, 3, "bloom_yellow.2"), -1)
    c.set(20, 26, "bld_gloom.0")
    rect(c, 9, 34, 19, 2, "iron.2")
    return c


def gas_vent(f):
    c = layer(32, 48)
    for x, y, r in ((8, 42, 5), (24, 42, 6), (16, 45, 7)):
        solid(c, lambda p, x=x, y=y, r=r: blob(p, x, y - 2, r, r * 0.6, "cave", 1, 5))
    ellipse(c, 16, 39, 7, 3, "bld_gloom.0")
    for k in range(4):
        t = ((k + f / FRAMES) / 4) % 1
        r = 3 + 4 * t
        x = 16 + 5 * math.sin(k * 2 + t * 4)
        ellipse(c, x, 38 - 28 * t, r, r * 0.7, f"swamp.{4 if t < 0.6 else 3}")
        ellipse(c, x - 1, 37 - 28 * t, r * 0.5, r * 0.35, "swamp.5")
    return c


# ------------------------------------------------------------------ 3. the scriptorium

BOOKS = ("prop_red", "prop_blue", "prop_green", "prop_gold", "prop_burlap")


def bookshelf():
    c = layer(96, 112)
    rng = rng_for("bookshelf")
    rect(c, 6, 100, 88, 7, SHADOW)
    def case(p):
        rect(p, 3, 8, 90, 96, "wood.2")
        rect(p, 3, 8, 90, 9, "wood.4")
        rect(p, 3, 8, 90, 2, "wood.5")
        rect(p, 3, 99, 90, 5, "wood.1")
    solid(c, case)
    for shelf in range(4):
        y = 20 + shelf * 20
        rect(c, 8, y, 80, 17, "bld_gloom.1")
        x = 9
        while x < 85:
            w, h = rng.randint(3, 6), rng.randint(10, 15)
            if rng.random() < 0.14:                    # a gap: someone took it away
                x += w + 3
                continue
            ramp = rng.choice(BOOKS)
            w = min(w, 87 - x)
            rect(c, x, y + 17 - h, w, h, f"{ramp}.3")
            rect(c, x, y + 17 - h, 1, h, f"{ramp}.4")
            rect(c, x + w - 1, y + 17 - h, 1, h, f"{ramp}.1")
            if h > 12 and w > 3:
                rect(c, x + 1, y + 20 - h, w - 2, 2, "prop_gold.4")
            x += w
        rect(c, 6, y + 17, 84, 3, "wood.3")
        rect(c, 6, y + 19, 84, 1, "wood.1")
    return c


def lectern():
    c = layer(32, 64)
    shadow_ellipse(c, 18, 58, 10, 3)
    pole(c, 13, 26, 56, "wood", 6)
    slab(c, 16, 53, 18, 7, "wood", 4)
    solid(c, lambda p: poly(p, [(4, 16), (28, 16), (30, 28), (2, 28)], "wood.3"))
    solid(c, lambda p: poly(p, [(5, 13), (16, 16), (27, 13), (29, 24), (16, 27), (3, 24)], "ui_parchment.5"))
    line(c, [(16, 16), (16, 26)], "ui_parchment.2")
    for k in range(3):
        line(c, [(7, 17 + k * 3), (13, 18 + k * 3)], "ui_parchment.1")
        line(c, [(19, 18 + k * 3), (25, 17 + k * 3)], "ui_parchment.1")
    return c


def candelabra(f):
    c = layer(32, 64)
    shadow_ellipse(c, 17, 59, 9, 3)
    pole(c, 15, 18, 58, "bld_brass", 3)
    for x in (7, 23):
        line(c, [(16, 30), (x, 26), (x, 20)], "bld_brass.2")
        line(c, [(16, 29), (x, 25)], "bld_brass.4")
    solid(c, lambda p: ellipse(p, 16.5, 58, 8, 3, "bld_brass.3"))
    for k, (x, y) in enumerate(((7, 20), (16, 16), (24, 20))):
        rect(c, x - 2, y, 5, 2, "bld_brass.3")
        rect(c, x - 1, y - 6, 3, 6, "prop_white.4")
        c.set(x + 1, y - 4, "prop_white.2")
        flame(c, x + 0.5, y - 7, 6, 4, (f + k) % FRAMES)
    return c


def ink_cauldron(f):
    c = layer(64, 64)
    shadow_ellipse(c, 34, 54, 24, 7)
    solid(c, lambda p: blob(p, 32, 38, 25, 18, "iron", 0, 3))
    solid(c, lambda p: ellipse(p, 32, 26, 25, 9, "iron.3"))
    ellipse(c, 32, 26.5, 21, 6.5, "terrain_ink.1")
    for k in range(4):
        a = k * 1.7 + 0.5
        x, y = 32 + 13 * math.cos(a), 26 + 3.4 * math.sin(a)
        r = (1.2, 2.2, 3.0, 0)[(f + k) % 4]
        if r:
            ellipse(c, x, y, r, r * 0.7, "terrain_ink.3")
            c.set(round(x) - 1, round(y) - 1, "terrain_ink.5")
    for x, n in ((12, 14), (40, 20), (50, 10)):
        rect(c, x, 31, 3, n, "terrain_ink.1")
        c.set(x, 32, "terrain_ink.3")
    return c


def map_table():
    c = layer(96, 64)
    rect(c, 8, 44, 86, 14, SHADOW)
    for x in (6, 84):
        pole(c, x, 38, 58, "wood", 6)
    solid(c, lambda p: planks(p, 2, 14, 92, 28, "wood", True, 3, 6, "map"))
    solid(c, lambda p: rect(p, 2, 42, 92, 5, "wood.2"))
    solid(c, lambda p: poly(p, [(12, 17), (80, 15), (83, 38), (10, 39)], "ui_parchment.4"))
    for cx, cy, rx, ry in ((30, 26, 9, 5), (52, 31, 6, 3), (66, 23, 7, 4)):
        ellipse(c, cx, cy, rx, ry, "ui_parchment.1")
        ellipse(c, cx, cy, rx - 1.4, ry - 1.4, "prop_green.4")
    line(c, [(18, 34), (30, 26), (52, 31), (66, 23)], "prop_red.3")
    ellipse(c, 74, 33, 5, 3, "terrain_ink.1")           # what has been rubbed out
    solid(c, lambda p: rect(p, 84, 17, 6, 8, "bld_glass.1"))
    slanted(c, 87, 16, 92, 4, "prop_white", 2)
    return c


# ------------------------------------------------------------------ 4. the whale

def whale_rib():
    c = layer(96, 144)
    shadow_ellipse(c, 20, 136, 14, 4)
    def bone(p):
        for k in range(150):
            t = k / 149
            x = 16 + 62 * t ** 1.7
            y = 134 - 126 * math.sin(t * math.pi * 0.56)
            r = 8.5 - 5.5 * t
            ellipse(p, x, y, r, r, "bld_bone.3")
        for k in range(150):
            t = k / 149
            x, y = 16 + 62 * t ** 1.7, 134 - 126 * math.sin(t * math.pi * 0.56)
            r = 8.5 - 5.5 * t
            ellipse(p, x - r * 0.35, y - r * 0.3, r * 0.45, r * 0.45, "bld_bone.4")
            ellipse(p, x + r * 0.55, y + r * 0.35, r * 0.4, r * 0.4, "bld_bone.2")
    solid(c, bone)
    solid(c, lambda p: blob(p, 17, 132, 15, 7, "terrain_flesh", 1, 5))
    return c


def acid_pustule(f):
    c = layer(32, 32)
    r = 9 + turn(f) * 1.4
    solid(c, lambda p: ellipse(p, 16, 23, 14, 7, "terrain_flesh.3"))
    solid(c, lambda p: blob(p, 16, 18, r, r * 0.9, "terrain_acid", 2, 5))
    c.set(12, 13, "terrain_acid.5")
    if f == 1:
        ellipse(c, 24, 8, 2, 2, "terrain_acid.4")
    return c


def small_skull(c, x, y, s=1) -> None:
    for j, row in enumerate(["..lllll..", ".lllllmm.", "lllllmmmd", "lkkllkkmd", "lkkllkkmd", ".llkklmd.", "..lmlmd.."]):
        for i, ch in enumerate(row):
            if ch != ".":
                rect(c, x + i * s, y + j * s, s, s, {"l": "bld_bone.4", "m": "bld_bone.3", "d": "bld_bone.1", "k": "bld_gloom.0"}[ch])


def bone_pile():
    c = layer(64, 48)
    rng = rng_for("bones")
    shadow_ellipse(c, 33, 40, 26, 6)
    for k in range(20):
        row = k // 5
        a = rng.uniform(-0.6, 0.6)
        x, y = 32 + rng.uniform(-22 + row * 4, 22 - row * 4), 40 - row * 6 + rng.uniform(-1, 2)
        dx, dy = 8 * math.cos(a), 8 * math.sin(a)
        def bone(p, x=x, y=y, dx=dx, dy=dy):
            for o in (0, 1):
                line(p, [(round(x - dx), round(y - dy) + o), (round(x + dx), round(y + dy) + o)], f"bld_bone.{4 - o}")
            for s in (-1, 1):
                ellipse(p, x + s * dx, y + s * dy + 0.5, 2, 2.4, "bld_bone.4")
        solid(c, bone)
    small_skull(c, 28, 10)
    small_skull(c, 12, 30)
    small_skull(c, 44, 27)
    return c


# ------------------------------------------------------------------ 5. the dance

def sarcophagus():
    c = layer(64, 96)
    rect(c, 9, 24, 52, 66, SHADOW)
    def chest(p):
        rect(p, 6, 20, 50, 66, "prop_stone.2")
        rect(p, 6, 66, 50, 20, "prop_stone.2")
        for x in range(8, 54, 12):
            rect(p, x + 1, 72, 9, 11, "prop_stone.1")
            rect(p, x + 1, 82, 9, 1, "prop_stone.3")
    solid(c, chest)
    def lid(p):
        rect(p, 3, 8, 56, 58, "prop_stone.4")
        rect(p, 3, 8, 56, 2, "prop_stone.5")
        rect(p, 3, 62, 56, 6, "prop_stone.3")
        rect(p, 8, 13, 46, 44, "prop_stone.3")
    solid(c, lid)
    def knight(p):                                       # the one who sleeps on it
        ellipse(p, 31, 20, 6, 6, "prop_stone.5")
        poly(p, [(23, 27), (39, 27), (42, 56), (20, 56)], "prop_stone.4")
        rect(p, 29, 28, 4, 27, "prop_stone.5")
        rect(p, 23, 32, 16, 3, "prop_stone.5")
    solid(c, knight)
    return c


def skull_pile():
    c = layer(32, 32)
    shadow_ellipse(c, 17, 27, 14, 4)
    for x, y in ((1, 20), (11, 21), (21, 20), (6, 13), (16, 13), (11, 6)):
        small_skull(c, x, y)
    return c


def ghost_brazier(f, ramp="bld_ghost"):
    c = layer(32, 64)
    shadow_ellipse(c, 17, 59, 10, 3)
    for x0, x1 in ((11, 7), (21, 25), (16, 16)):
        slanted(c, x0 - 1, 40, x1 - 1, 60, "iron", 2)
    solid(c, lambda p: ellipse(p, 16, 38, 12, 6, "iron.2"))
    ellipse(c, 16, 35, 10, 3.4, f"{ramp}.1")
    flame(c, 16, 36, 24, 14, f, r=ramp)
    return c


def bone_column():
    c = layer(64, 128)
    shadow_ellipse(c, 36, 116, 24, 7)
    column(c, 32, 118, 18, 92, "bld_granite")
    for row in range(9):
        y = 100 - row * 10
        for k in range(4):
            x = 15 + k * 10 - (5 if row % 2 else 0)
            if 11 <= x <= 44:
                small_skull(c, x, y - round(4 * abs(x - 28) / 18))
    slab(c, 32, 110, 48, 12, "bld_granite", 4)
    slab(c, 32, 14, 48, 14, "bld_granite", 5)
    return c


# ------------------------------------------------------------------ 6. the clock

def great_gear(f):
    c = layer(96, 96)
    shadow_ellipse(c, 50, 88, 34, 5)
    for x in (12, 76):
        pole(c, x, 46, 90, "iron", 7)
    gear(c, 48, 46, 38, "bld_brass", f / FRAMES * 2 * math.pi / 38)
    solid(c, lambda p: ellipse(p, 48, 46, 9, 9, "copper.3"))
    ellipse(c, 47, 45, 4, 4, "copper.5")
    solid(c, lambda p: rect(p, 8, 84, 80, 7, "iron.2"))
    rect(c, 9, 85, 78, 2, "iron.4")
    return c


def pendulum(f):
    c = layer(64, 128)
    x = 32 + round(15 * turn(f))
    shadow_ellipse(c, x + 1, 119, 13, 4)
    slab(c, 32, 2, 40, 10, "bld_brass", 4)
    for o in (0, 1, 2):
        line(c, [(31 + o, 12), (x - 1 + o, 88)], f"bld_brass.{(4, 3, 1)[o]}")
    solid(c, lambda p: ellipse(p, x, 98, 15, 15, "bld_brass.2"))
    ellipse(c, x - 1, 97, 11.5, 11.5, "bld_brass.3")
    ellipse(c, x - 4, 93, 5, 4, "bld_brass.4")
    return c


def brass_column():
    c = layer(64, 128)
    shadow_ellipse(c, 36, 116, 24, 7)
    column(c, 32, 116, 14, 96, "bld_brass", 0, (24, 25, 70, 71))
    for k in range(8):                                    # a copper pipe goes around it
        y = 100 - k * 11
        for i in range(-14, 15):
            yy = y - round(i * 0.4) + round(4 * math.sqrt(1 - (i / 15) ** 2))
            rect(c, 32 + i, yy, 1, 3, f"copper.{4 if i < -3 else 2 if i > 7 else 3}")
            c.set(32 + i, yy + 3, "copper.1")
    slab(c, 32, 108, 44, 13, "bld_brass", 4)
    slab(c, 32, 14, 44, 13, "bld_brass", 4)
    return c


def bronze_bell():
    c = layer(64, 96)
    shadow_ellipse(c, 34, 88, 26, 5)
    for x in (4, 54):
        pole(c, x, 10, 90, "wood", 6)
    solid(c, lambda p: rect(p, 1, 6, 62, 9, "wood.3"))
    rect(c, 2, 7, 60, 2, "wood.5")
    solid(c, lambda p: rect(p, 28, 15, 8, 6, "iron.3"))
    def bell(p):
        for y in range(20, 68):
            t = (y - 20) / 48
            half = 9 + 5 * math.sin(t * 1.4) + (12 * (t - 0.6) ** 1.6 * 2.6 if t > 0.6 else 0)
            for i in range(-round(half), round(half) + 1):
                p.set(32 + i, y, f"copper.{cylinder_level(i, -round(half), 2 * round(half) + 1, [2, 4, 5, 3, 3, 2, 1])}")
    solid(c, bell)
    for y in (30, 58):
        rect(c, 22, y, 21, 2, "copper.1")
    solid(c, lambda p: ellipse(p, 32, 72, 4, 5, "iron.2"))
    return c


# ------------------------------------------------------------------ 7. the seventh city

def pew():
    c = layer(96, 48)
    rect(c, 6, 32, 88, 12, SHADOW)
    solid(c, lambda p: planks(p, 5, 6, 86, 18, "wood", True, 3, 6, "pew"))
    rect(c, 5, 6, 86, 2, "wood.5")
    solid(c, lambda p: rect(p, 5, 24, 86, 8, "wood.4"))
    solid(c, lambda p: rect(p, 5, 31, 86, 8, "wood.2"))
    for x in (2, 86):
        solid(c, lambda p, x=x: poly(p, [(x, 4), (x + 8, 4), (x + 8, 42), (x, 42)], "wood.3"))
        rect(c, x + 1, 5, 2, 36, "wood.4")
    return c


def high_altar():
    c = layer(96, 96)
    rect(c, 6, 78, 90, 12, SHADOW)
    slab(c, 48, 78, 92, 12, "terrain_marble", 5)
    def block(p):
        rect(p, 10, 44, 76, 36, "terrain_marble.3")
        rect(p, 10, 44, 76, 10, "terrain_marble.5")
        for x in range(16, 80, 16):
            rect(p, x, 58, 11, 18, "terrain_marble.2")
            rect(p, x + 1, 59, 9, 16, "terrain_marble.4")
    solid(c, block)
    def cloth(p):
        rect(p, 34, 44, 28, 32, "terrain_carpet.3")
        rect(p, 34, 44, 28, 9, "terrain_carpet.4")
        rect(p, 34, 73, 28, 3, "prop_gold.3")
    solid(c, cloth)
    solid(c, lambda p: (rect(p, 45, 6, 6, 38, "prop_gold.3"), rect(p, 35, 15, 26, 6, "prop_gold.3")))
    rect(c, 46, 7, 2, 36, "prop_gold.5")
    rect(c, 36, 16, 24, 2, "prop_gold.5")
    for x in (18, 28, 67, 77):
        rect(c, x, 34, 4, 12, "prop_white.4")
        rect(c, x + 3, 35, 1, 11, "prop_white.2")
        ellipse(c, x + 2, 30, 2, 4, "fire.4")
    return c


def candle_rack(f):
    c = layer(64, 48)
    shadow_ellipse(c, 33, 42, 26, 4)
    for k, y in ((0, 18), (1, 28)):
        solid(c, lambda p, y=y, k=k: rect(p, 8 - 4 * k, y, 48 + 8 * k, 4, "iron.3"))
        for i in range(6 + k):
            x = 12 - 4 * k + i * 8
            h = 5 + (i * 5 + k * 3) % 5
            rect(c, x, y - h, 3, h, ("prop_red.3", "prop_white.4")[(i + k) % 2])
            if (i * 3 + k) % 5:
                flame(c, x + 1.5, y - h, 5, 3.4, (f + i) % FRAMES)
    for x in (8, 53):
        pole(c, x, 32, 44, "iron", 3)
    return c


def marble_column(broken=False):
    c = layer(64, 64 if broken else 128)
    base = c.height - 12
    shadow_ellipse(c, 36, base + 2, 24, 7)
    h = 34 if broken else 94
    column(c, 32, base, 15, h, "terrain_marble", 5)
    if broken:
        top = base - h
        for i in range(-16, 16):
            for y in range(0, top + 3 + (i // 5 * 7 % 9)):
                c.set(32 + i, y, "clear")
        solid(c, lambda p: poly(p, [(48, base + 6), (54, base - 4), (62, base), (60, base + 8)], "terrain_marble.2"))
        solid(c, lambda p: poly(p, [(3, base + 6), (7, base - 3), (14, base + 1), (12, base + 7)], "terrain_marble.2"))
    else:
        slab(c, 32, 12, 46, 14, "terrain_marble", 5)
        for x in (12, 45):
            solid(c, lambda p, x=x: ellipse(p, x + 3.5, 28, 5, 4, "terrain_marble.4"))
    slab(c, 32, base - 6, 44, 13, "terrain_marble", 3 if broken else 5)
    return c


def bishop_statue():
    c = layer(64, 128)
    shadow_ellipse(c, 36, 116, 25, 7)
    slab(c, 32, 92, 46, 28, "prop_stone", 5)
    def robe(p):
        poly(p, [(24, 42), (40, 42), (46, 92), (18, 92)], "prop_stone.4")
        poly(p, [(35, 42), (40, 42), (46, 92), (36, 92)], "prop_stone.2")
        for x in (24, 30):
            line(p, [(x + 2, 56), (x - 2, 91)], "prop_stone.3")
    solid(c, robe)
    solid(c, lambda p: poly(p, [(30, 44), (34, 44), (36, 80), (28, 80)], "prop_stone.5"))
    solid(c, lambda p: ellipse(p, 32, 35, 7, 8, "prop_stone.4"))
    solid(c, lambda p: poly(p, [(32, 8), (41, 20), (39, 31), (25, 31), (23, 20)], "prop_stone.5"))   # the mitre
    rect(c, 31, 13, 2, 17, "prop_stone.3")
    rect(c, 26, 34, 12, 3, "prop_stone.1")                 # nobody carved his eyes
    pole(c, 49, 24, 92, "prop_stone", 3)
    for k in range(20):
        a = k / 19 * 4.4
        rect(c, round(49 + 6 * math.cos(a)) - 5, round(22 - 7 * math.sin(a)), 3, 3, "prop_stone.4")
    for x, y in ((20, 60), (40, 74), (30, 100)):
        line(c, [(x, y), (x + 3, y + 5), (x + 1, y + 9)], "prop_stone.1")
    return c


# ------------------------------------------------------------------ 8. the heart of the Veil

def crystal(c, x, base, w, h, lean, ramp, glow) -> None:
    def draw(p):
        poly(p, [(x - w / 2, base), (x - w / 2 + lean * 0.7, base - h * 0.72), (x + lean, base - h), (x + lean * 0.8, base)], f"{ramp}.{3 + glow}")
        poly(p, [(x + lean, base - h), (x + w / 2 + lean * 0.7, base - h * 0.66), (x + w / 2, base), (x + lean * 0.4, base)], f"{ramp}.2")
    solid(c, draw)
    line(c, [(round(x + lean), base - h + 3), (round(x + lean * 0.5), base - 4)], f"{ramp}.5")


def veil_crystal(f):
    c = layer(64, 96)
    ellipse(c, 32, 84, 28, 8, "breach_veil.0")
    ellipse(c, 32, 84, 22 + turn(f) * 2, 6, "breach_veil.1")
    glow = 1 if f in (1, 2) else 0
    for x, w, h, lean in ((18, 13, 44, -8), (47, 13, 50, 9), (32, 18, 74, 1), (24, 11, 28, -3), (42, 10, 24, 3)):
        crystal(c, x, 86, w, h, lean, "breach_veil", glow)
    for k in range(3):
        c.set(10 + k * 21, 30 + (k * 17 + f * 5) % 40, "breach_veil.5")
    return c


def veil_heart(f):
    """Half of it beats in each world."""
    c = layer(96, 128)
    beat = (0, 3, 5, 2)[f]
    ellipse(c, 48, 114, 40, 11, "breach_veil.0")
    ellipse(c, 48, 114, 28 + beat, 7, "breach_veil.1")
    for k in range(6):                                     # the veins that hold it
        a = -2.7 + k * 0.92
        x1, y1 = 48 + 44 * math.cos(a), 58 + 50 * math.sin(a)
        ramp = "otherworld" if x1 > 48 else "terrain_flesh"
        points = [(48, 58), (round((48 + x1) / 2 + 5 * (-1) ** k), round((58 + y1) / 2)), (round(x1), round(y1))]
        for o in range(3):
            line(c, [(x + o, y) for x, y in points], f"{ramp}.{(4, 3, 1)[o]}")
    def heart(p):
        size = 26 + beat
        for y in range(16, 112):
            for x in range(8, 90):
                u, v = (x - 48) / size, (58 - y) / size
                if (u * u + v * v - 0.62) ** 3 - 1.15 * u * u * v ** 3 <= 0:
                    d = -0.6 * u + 0.8 * v
                    lv = 4 if d > 0.42 else 3 if d > -0.1 else 2 if d > -0.55 else 1
                    p.set(x, y, f"{'terrain_flesh' if x < 48 else 'otherworld'}.{lv}")
    solid(c, heart)
    points = [(48, 34), (45, 46), (51, 56), (46, 68), (50, 78), (48, 88)]
    for o, lv in ((-1, 3), (2, 3), (0, 5), (1, 4)):
        line(c, [(x + o, y) for x, y in points], f"breach_veil.{lv}")
    return c


def veil_mirror(f):
    c = layer(64, 96)
    shadow_ellipse(c, 34, 88, 20, 5)
    slab(c, 32, 80, 36, 11, "prop_stone", 3)
    solid(c, lambda p: ellipse(p, 32, 42, 26, 38, "bld_brass.3"))
    ellipse(c, 32, 42, 21, 33, "bld_brass.1")
    ellipse(c, 32, 42, 20, 32, "otherworld.1")
    for y in range(10, 38):                                # the sky it reflects
        half = round(20 * math.sqrt(max(0.0, 1 - ((y + 0.5 - 42) / 32) ** 2)))
        rect(c, 32 - half, y, 2 * half, 1, "otherworld.2")
    for k in range(5):
        y = 16 + (k * 12 + f * 3) % 54
        half = round(17 * math.sqrt(max(0.0, 1 - ((y - 42) / 32) ** 2)))
        for x in range(-half, half):
            if (x + k * 5) % 13 < 9:
                c.set(32 + x, y + round(2 * math.sin(x / 5 + f * 1.57)), f"otherworld.{3 if y < 40 else 2}")
    line(c, [(20, 28), (27, 18)], "otherworld.5")
    line(c, [(21, 33), (31, 19)], "otherworld.4")
    for a in range(0, 360, 45):
        ellipse(c, 32 + 23.5 * math.cos(math.radians(a)), 42 + 35.5 * math.sin(math.radians(a)), 2, 2, "bld_brass.4")
    return c


# ------------------------------------------------------------------ any of them

def cobweb():
    c = layer(32, 32)
    spokes = [(1, 30), (10, 29), (20, 23), (27, 13), (30, 1)]
    for x, y in spokes:
        line(c, [(1, 1), (x // 2, y // 2)], "prop_white.4")
        line(c, [(x // 2, y // 2), (x, y)], "prop_white.2")
    for t in (0.35, 0.62, 0.9):
        points = [(round(1 + (x - 1) * t), round(1 + (y - 1) * t)) for x, y in spokes]
        for (x0, y0), (x1, y1) in zip(points, points[1:]):
            mid = (round((x0 + x1) / 2 - 1), round((y0 + y1) / 2 - 1))
            line(c, [(x0, y0), mid, (x1, y1)], "prop_white.4" if y0 < 16 else "prop_white.2")
    return c


def chains():
    c = layer(32, 64)
    for x, n in ((9, 9), (22, 7)):
        for k in range(n):
            y = 2 + k * 6
            if k % 2:
                rect(c, x, y, 2, 7, "iron.3")
                rect(c, x + 1, y, 1, 7, "iron.1")
            else:
                for i, j in ((0, 0), (1, 0), (2, 0), (-1, 1), (3, 1), (-1, 2), (3, 2), (-1, 3), (3, 3), (-1, 4), (3, 4), (0, 5), (1, 5), (2, 5)):
                    c.set(x + i, y + j, f"iron.{4 if i < 1 else 2}")
        solid(c, lambda p, x=x, n=n: ellipse(p, x + 1, 6 + n * 6, 5, 3.6, "iron.2"))
        ellipse(c, x + 1, 6 + n * 6, 2.6, 1.6, "bld_gloom.0")
    return c


def dungeon_exit(f):
    """The way out: a ring of standing light, the colour of day."""
    c = layer(64, 96)
    ellipse(c, 32, 84, 27, 8, "breach_glow.1")
    ellipse(c, 32, 84, 21 + turn(f) * 2, 5.5, "breach_glow.3")
    for y in range(12, 86):
        v = (y - 48) / 37
        half = 20 * math.sqrt(max(0.0, 1 - v * v))
        for x in range(-round(half), round(half) + 1):
            d = abs(x) / max(1.0, half)
            wave = math.sin(y / 5 + f * 1.571 + abs(x) / 4)
            lv = 2 if d > 0.9 else 3 if d > 0.68 else 4 if d > 0.38 or wave < -0.2 else 5
            c.set(32 + x, y, f"breach_glow.{lv}")
    for k in range(5):
        c.stamp(8 + (k * 23) % 48, 8 + (k * 31 + (FRAMES - f) * 6) % 70, ["s", "s"], {"s": "breach_glow.5"})
    return c


STILL = {
    # name: (drawing, collision)
    "ship_mast": (ship_mast, "rect 48,170,32,16"), "capstan": (capstan, "rect 10,38,44,20"), "hammock": (hammock, "rect 4,36,56,8"),
    "rope_coil": (rope_coil, "circle 16,22,8"), "mine_frame": (mine_frame, "rect 2,84,14,8; rect 80,84,14,8"),
    "mine_cart": (mine_cart, "rect 8,40,48,18"), "canary_cage": (canary_cage, "circle 8,59,2"), "bookshelf": (bookshelf, "rect 3,86,90,20"),
    "lectern": (lectern, "rect 7,52,18,8"), "map_table": (map_table, "rect 2,38,92,20"), "whale_rib": (whale_rib, "rect 4,124,28,14"),
    "bone_pile": (bone_pile, "rect 8,26,48,18"), "sarcophagus": (sarcophagus, "rect 4,20,54,68"), "skull_pile": (skull_pile, "circle 16,23,7"),
    "bone_column": (bone_column, "rect 8,102,48,20"), "brass_column": (brass_column, "rect 10,102,44,19"),
    "bronze_bell": (bronze_bell, "rect 4,76,56,14"), "pew": (pew, "rect 2,24,92,18"), "high_altar": (high_altar, "rect 2,70,92,20"),
    "marble_column": (marble_column, "rect 9,102,46,20"), "column_broken": (lambda: marble_column(True), "rect 9,40,46,18"),
    "bishop_statue": (bishop_statue, "rect 9,100,46,20"), "cobweb": (cobweb, ""), "chains": (chains, ""),
}
MOVING = {
    "ship_lantern": (ship_lantern, "circle 16,59,3"), "gas_vent": (gas_vent, "rect 4,36,24,10"), "candelabra": (candelabra, "circle 16,58,5"),
    "ink_cauldron": (ink_cauldron, "rect 8,38,48,18"), "acid_pustule": (acid_pustule, "circle 16,22,8"),
    "ghost_brazier": (ghost_brazier, "circle 16,58,5"), "great_gear": (great_gear, "rect 8,72,80,19"),
    "pendulum": (pendulum, "circle 32,112,8"), "candle_rack": (candle_rack, "rect 5,34,54,10"),
    "veil_crystal": (veil_crystal, "rect 8,72,48,18"), "veil_heart": (veil_heart, "rect 12,100,72,22"),
    "veil_mirror": (veil_mirror, "rect 14,76,36,15"), "dungeon_exit": (dungeon_exit, "rect 10,78,44,12"),
}


def main() -> None:
    for name, (draw, shape) in STILL.items():
        write(f"prop.{name}", [draw()], FOLDER, name, tags=("blocks",) if shape else (), collision=shape)
    for name, (draw, shape) in MOVING.items():
        write(f"prop.{name}", [draw(f) for f in range(FRAMES)], FOLDER, name, tags=("blocks",), collision=shape)
    print(f"{len(STILL) + len(MOVING)} dungeon props written to art/sprites/{FOLDER}")


if __name__ == "__main__":
    main()
