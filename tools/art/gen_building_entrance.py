"""The entrances of the eight dungeons (building.entrance@<name>, catalog 3.6).

Each one tells what waits inside: a plague ship run aground, a mine that
breathes, a drowned scriptorium, the mouth of a whale, a door of skulls, a
clock with a door in it, a cathedral with seven lights and a tear in the Veil.
The way in is always the darkest thing of the picture, in the middle, at the
foot. Called from gen_building.py.
"""

from __future__ import annotations

import math

from canvas import Canvas
from gen_build import S, masonry
from gen_building_lib import (Kit, compose, front_wing, gate, ground, ground_shadow, layer, opaque, outline, pole, prop, rect,
                              round_body, save, slanted, swap, tint, wall)
from gen_building_ornaments import boulder, clock_face, gear, mast, rose_window, skull
from gen_props_lib import blob, ellipse, flame, line, poly, rng_for

FOOTPRINT = (5, 3)
FRAMES = 4


def turn(f: int, phase: float = 0.0) -> float:
    return math.sin(2 * math.pi * (f / FRAMES + phase))


def rocks(c, cx, base, spots) -> None:
    for x, y, rx, ry in spots:
        boulder(c, cx + x, base + y, rx, ry)


def stone_block(name: str, ramp: str, tones=(2, 3, 3)) -> Canvas:
    block = Canvas(S, S, f"{ramp}.3")
    masonry(block, ramp, name, [8, 8, 8, 8], (9, 15), tones=tones, hi=4, lo=1, mortar=1)
    return block


# ------------------------------------------------------------------ 1. the ship

def ship(f: int):
    """The bow of a cog on the sand, with a hole in its side and a green lamp."""
    c, base, cx = ground(FOOTPRINT, 250)
    mast(c, cx + 34, base - 70, 168, span=40)
    hull = layer(c.width, c.height)
    for x in range(-84, 85):
        t = (x + 84) / 168
        sheer = base - 74 - round(46 * (1 - t) ** 2.4 + 20 * max(0.0, t - 0.72) ** 1.2 * 3)   # high bow, raised stern
        keel = base - round(26 * max(0.0, 0.34 - t) ** 1.3 * 4)
        for y in range(sheer, keel):
            v = (y - sheer) / max(1, keel - sheer)
            strake = int(v * 9)
            edge = v * 9 - strake
            seam = (x * 3 + strake * 29) % 47 == 0
            lv = 4 if edge < 0.16 else 1 if edge > 0.84 or seam else 3 if v < 0.5 else 2
            hull.set(cx + x, y, f"wood.{lv}")
        for k in range(5):                            # the rail
            hull.set(cx + x, sheer - k, f"bld_shipwood.{4 if k == 4 else 3 if k > 1 else 1}")
    outline(hull, -3)
    compose(c, hull)
    for x in (-52, 58):                               # the crew painted the cross of the plague
        for i in range(-9, 10):
            rect(c, cx + x + i, base - 72 + (i if x < 0 else -i), 3, 3, "prop_red.2")
            rect(c, cx + x + i, base - 72 - (i if x < 0 else -i), 3, 3, "prop_red.3")
    hole = layer(c.width, c.height)
    for x in range(-24, 25):
        t = abs(x) / 24
        top = base - 58 + round(16 * t * t) + (abs(x) * 7 % 9)
        for y in range(top, base - 1):
            hole.set(cx + x, y, "bld_gloom.0" if y < base - 14 else "bld_gloom.1")
    compose(c, hole)
    for x, h in ((-23, 34), (-15, 12), (14, 15), (22, 36)):   # broken ribs
        slanted(c, cx + x, base - h - 20, cx + x + (3 if x < 0 else -3), base - h + 6, "wood", 3)
    glow = 2 + (f % 2)
    ellipse(c, cx, base - 38, 5 + glow / 2, 5 + glow / 2, "bld_ghost.2")
    ellipse(c, cx, base - 38, 3, 3.5, "bld_ghost.4")
    line(c, [(cx, base - 54), (cx, base - 43)], "iron.2")
    for x in range(-22, 23, 4):                       # a plank to go up
        rect(c, cx + x, base - 6 + abs(x) // 8, 4, 8 - abs(x) // 8, f"bld_shipwood.{4 if x % 8 else 3}")
    for x, y in ((-80, 2), (74, 4), (-40, 5)):        # sand piled up against it
        blob(c, cx + x, base + y - 4, 16, 6, "sand", 1, 3)
    return c, base


# ------------------------------------------------------------------ 2. the mine

def mine(f: int):
    """A hill of rock that breathes firedamp through a timbered mouth."""
    c, base, cx = ground(FOOTPRINT, 190)
    rng = rng_for("mine-hill")
    stones = [(0, -62, 60, 52)]
    for row in range(7):                              # a heap of boulders, the far ones first
        y = -128 + row * 19
        half = 18 + row * 9
        for k in range(3 + row // 2):
            x = -half + 2 * half * k / (2 + row // 2) + rng.randint(-5, 5)
            stones.append((x, y, rng.randint(17, 25), rng.randint(14, 19)))
    for x, y, rx, ry in stones:
        part = layer(c.width, c.height)
        blob(part, cx + x, base + y + 4, rx, ry, "rock", 1, 4)
        for k in range(3):                            # cracks and a face or two, so it is rock and not balloons
            px, py = round(cx + x + rng.randint(-rx // 2, rx // 2)), round(base + y + rng.randint(-ry // 3, ry // 2))
            for i in range(rng.randint(4, 8)):
                if opaque(part.get(px + i // 2, py + i)):
                    part.set(px + i // 2, py + i, "rock.1")
                    tint(part, px + i // 2 - 1, py + i, 1)
        outline(part)
        compose(c, part)
    for x, y, n in ((-52, -60, 4), (44, -66, 5), (-8, -118, 3), (20, -92, 3), (-30, -92, 4)):   # the black silver
        for k in range(n):
            px, py = cx + x + k * 5, base + y + (k * 7) % 9
            poly(c, [(px, py - 4), (px + 3, py), (px, py + 4), (px - 3, py)], "bld_slate.5" if k % 2 else "iron.4")
            c.set(px + 1, py + 2, "iron.1")
    gate_y = base - 66
    rect(c, cx - 30, gate_y, 60, 66, "bld_gloom.0")
    rect(c, cx - 24, base - 16, 48, 16, "bld_gloom.1")
    for x0, x1 in ((-10, -16), (8, 14)):              # the rails
        line(c, [(cx + x0, base - 26), (cx + x1, base + 4)], "iron.3")
    for y, w in ((-20, 26), (-12, 32), (-3, 38)):
        rect(c, cx - w // 2, base + y, w, 3, "wood.2")
    for x0, x1 in ((-10, -16), (8, 14)):
        line(c, [(cx + x0, base - 26), (cx + x1, base + 4)], "iron.4")
    pole(c, cx - 38, gate_y - 2, base + 2, "wood", 10)
    pole(c, cx + 28, gate_y - 2, base + 2, "wood", 10)
    slanted(c, cx - 28, gate_y + 20, cx - 12, gate_y + 2, "wood", 5)
    slanted(c, cx + 23, gate_y + 20, cx + 7, gate_y + 2, "wood", 5)
    beam = layer(c.width, c.height)
    rect(beam, cx - 46, gate_y - 12, 92, 13, "wood.3")
    rect(beam, cx - 46, gate_y - 12, 92, 3, "wood.5")
    rect(beam, cx - 46, gate_y - 2, 92, 3, "wood.1")
    outline(beam)
    compose(c, beam)
    skull(c, cx, gate_y - 6, 1)
    for k in range(5):                                # what it breathes out
        t = ((k + f / FRAMES) / 5) % 1
        r = 5 + 7 * t
        x = cx - 16 + (k * 13) % 34 + 6 * math.sin(k + t * 3)
        ellipse(c, x, base - 26 - 58 * t, r, r * 0.6, f"swamp.{4 if t < 0.5 else 3}")
        ellipse(c, x - 1, base - 27 - 58 * t, r * 0.6, r * 0.32, f"swamp.{5 if t < 0.4 else 4}")
    lantern_iron(c, cx - 50, gate_y + 18, f)
    rocks(c, cx, base, ((-66, 2, 13, 9), (62, 3, 15, 10), (48, 6, 7, 5)))
    return c, base


def lantern_iron(c, x, y, f) -> None:
    rect(c, x - 4, y - 9, 9, 2, "iron.2")
    ellipse(c, x + 0.5, y, 4.5 + (f % 2) * 0.6, 6, "fire.3")
    ellipse(c, x + 0.5, y + 1, 2.4, 3.4, "fire.4")
    rect(c, x - 4, y + 6, 9, 3, "iron.2")
    for dx in (-4, 4):
        rect(c, x + dx, y - 8, 1, 15, "iron.1")


# ------------------------------------------------------------------ 3. the scriptorium

def scriptorium(f: int):
    """A library sunk to its first floor; its ink runs out of the door."""
    c, base, cx = ground(FOOTPRINT, 220)
    block = stone_block("scriptorium", "bld_whitestone")
    kit = type("Pale", (), {"pieces": dict(Kit.of("human").pieces, **{
        **{f"wall_{a}_{b}": block for a in ("left", "mid", "right") for b in ("base", "mid", "top")}})})
    slate = Kit.of("dwarf").pieces
    kit.pieces.update({k: slate[k] for k in slate if k.startswith("roof_")})
    front_wing(c, kit, cx, base, 124, 3, 58, 46, "tri", "bld_whitestone")
    for side in (-1, 1):                              # buttresses with a quill on top
        x = cx + side * 66
        part = layer(c.width, c.height)
        rect(part, x - 8, base - 104, 16, 104, "bld_whitestone.4")
        rect(part, x + 3, base - 104, 5, 104, "bld_whitestone.2")
        for y in range(base - 100, base, 12):
            rect(part, x - 8, y, 16, 1, "bld_whitestone.2")
        outline(part, -3)
        compose(c, part)
        quill(c, x, base - 104, side)
    book(c, cx, base - 98)
    gate(c, None, cx, base, 40, 58, "bld_whitestone", "wood", True, True)
    for x in range(-68, 69):                          # the ink, up to the first step
        t = abs(x) / 68
        y0 = base - round(9 * (1 - t ** 3)) - (1 if (x // 6 + f) % 3 == 0 else 0)
        for y in range(y0, base + round(8 * (1 - t * t))):
            lv = "terrain_ink.3" if y == y0 and (x + 3 * f) % 11 < 6 else "terrain_ink.1"
            c.set(cx + x, y, lv)
    for k, x in enumerate((-46, -28, 30, 48)):        # and drips out of the windows
        rect(c, cx + x - 5, base - 60, 11, 22, "bld_gloom.0")
        rect(c, cx + x - 5, base - 62, 11, 2, "bld_whitestone.5")
        rect(c, cx + x - 5, base - 38, 11, 2, "bld_whitestone.2")
        drop = 10 + (k * 7) % 12
        rect(c, cx + x - 2, base - 38, 3, drop, "terrain_ink.1")
        rect(c, cx + x + 2, base - 38, 2, drop // 2, "terrain_ink.2")
        c.set(cx + x - 1, base - 38 + drop + (f * 3 + k) % 9, "terrain_ink.2")
    for k in range(3):                                # loose sheets in the air
        x, y = cx - 40 + k * 38, base - 146 - k * 9 + round(3 * turn(f, k / 3))
        poly(c, [(x, y), (x + 11, y - 3), (x + 13, y + 7), (x + 2, y + 10)], "ui_parchment.4")
        line(c, [(x + 3, y + 3), (x + 9, y + 1)], "ui_parchment.1")
        line(c, [(x + 4, y + 6), (x + 10, y + 4)], "ui_parchment.1")
    return c, base


def quill(c, x, y, side) -> None:
    part = layer(c.width, c.height)
    for k in range(38):
        t = k / 38
        cxk = x + side * 12 * t * t
        w = 6 * math.sin(math.pi * min(1.0, t * 0.9 + 0.1)) if t > 0.22 else 1
        for i in range(round(-w), round(w) + 1):
            part.set(round(cxk) + i, y - k, f"prop_white.{4 if i < 0 else 3}" if (i + k) % 6 else "prop_white.2")
    outline(part, -2)
    compose(c, part)


def book(c, cx, y) -> None:
    part = layer(c.width, c.height)
    poly(part, [(cx - 24, y - 14), (cx, y - 9), (cx + 24, y - 14), (cx + 24, y + 13), (cx, y + 18), (cx - 24, y + 13)], "prop_blue.2")
    outline(part, -2)
    poly(part, [(cx - 21, y - 14), (cx, y - 9), (cx, y + 14), (cx - 21, y + 9)], "ui_parchment.5")
    poly(part, [(cx, y - 9), (cx + 21, y - 14), (cx + 21, y + 9), (cx, y + 14)], "ui_parchment.4")
    compose(c, part)
    for k in range(4):
        line(c, [(cx - 17, y - 8 + k * 5), (cx - 4, y - 5 + k * 5)], "ui_parchment.1")
    ellipse(c, cx + 11, y - 1, 6, 5, "terrain_ink.1")          # an island being rubbed out
    ellipse(c, cx + 10, y - 2, 3, 2, "prop_green.3")


# ------------------------------------------------------------------ 4. the whale

def whale(f: int):
    """Jasconius asleep on the shore with its mouth open. Trees grow on its back."""
    c, base, cx = ground(FOOTPRINT, 200)
    body = layer(c.width, c.height)
    for x in range(-90, 91):
        t = x / 90
        top = base - round(138 * max(0.0, 1 - abs(t) ** 2.5) ** 0.5)
        for y in range(top, base + 1):
            v = (y - top) / 138
            nx = t * 0.9
            lv = 4 if v < 0.10 + 0.05 * math.sin(x * 0.2) and t < 0.45 else 3 if v < 0.42 and nx < 0.5 else 2
            if nx > 0.72:
                lv -= 1
            body.set(cx + x, y, f"bld_slate.{lv}")
    outline(body, -3)
    compose(c, body)
    mouth_h = 72 + round(3 * turn(f))
    def lip(x):                                       # the arch of the upper jaw
        return base - 6 - round(mouth_h * math.sqrt(max(0.0, 1 - (x / 66) ** 2)))
    for x in range(-72, 73):                          # the lips
        t = x / 72
        y0 = base - 6 - round((mouth_h + 9) * math.sqrt(max(0.0, 1 - t * t)))
        for y in range(y0, base + 1):
            c.set(cx + x, y, f"bld_slate.{4 if y < y0 + 3 else 3 if x < 30 else 2}")
    for x in range(-65, 66):
        for y in range(lip(x), base + 1):
            c.set(cx + x, y, "terrain_flesh.0")
    for x in range(-46, 47):                          # the throat
        for y in range(base - 8 - round(48 * math.sqrt(1 - (x / 47) ** 2)), base - 8):
            c.set(cx + x, y, "bld_gloom.0")
    for x in range(-56, 57):                          # the tongue is the way in
        t = abs(x) / 56
        for y in range(base - 14 + round(9 * t * t), base + 7 - round(8 * t ** 3)):
            groove = abs(x) < 2
            c.set(cx + x, y, f"terrain_flesh.{2 if groove else 4 if y < base - 11 + 9 * t * t else 3}")
    for x in range(-60, 61, 6):                       # baleen above
        t = x / 66
        length = 10 + round(12 * (abs(t) ** 1.5)) + (x // 6 % 2) * 3
        for k in range(length):
            w = 2 if k < length - 4 else 1
            for i in range(w):
                c.set(cx + x + i, lip(x) + k, f"bld_bone.{4 if i == 0 and k < length - 3 else 2}")
    for side in (-1, 1):                              # eyes, almost closed
        x = cx + side * 74
        ellipse(c, x, base - 62, 8, 6, "bld_slate.1")
        ellipse(c, x, base - 60, 6, 3 if f != 2 else 1.6, "prop_gold.3")
        rect(c, x - 1, base - 62, 2, 4 if f != 2 else 2, "bld_gloom.0")
        rect(c, x - 8, base - 67, 16, 2, "bld_slate.4")
    for x, y, r in ((-52, -104, 5), (36, -116, 4), (58, -92, 6), (-20, -128, 4), (70, -40, 4)):   # barnacles
        ellipse(c, cx + x, base + y, r, r * 0.8, "bld_bone.2")
        ellipse(c, cx + x, base + y - 1, r - 2, r * 0.4, "bld_bone.0")
    for x, y in ((-30, 128), (4, 137), (24, 130)):     # the monks took it for an island
        blob(c, cx + x, base - y, 17, 8, "bld_moss", 2, 5)
    pole(c, cx - 7, base - 162, base - 140, "wood", 3)
    blob(c, cx - 6, base - 168, 16, 14, "leaf", 1, 5)
    pole(c, cx + 25, base - 152, base - 134, "wood", 2)
    blob(c, cx + 26, base - 156, 10, 9, "leaf", 1, 5)
    rocks(c, cx, base, ((-84, 4, 9, 6), (82, 4, 10, 7)))
    return c, base


# ------------------------------------------------------------------ 5. the ossuary

def ossuary(f: int):
    """A portal of skulls and long bones, with Death painted dancing on its lintel."""
    c, base, cx = ground(FOOTPRINT, 210)
    block = stone_block("ossuary", "bld_granite")
    part = layer(c.width, c.height)
    for x in range(-74, 74):
        t = abs(x + 0.5) / 74
        top = base - 138 + (0 if t < 0.55 else round((t - 0.55) * 80))
        for y in range(top, base):
            part.set(cx + x, y, block.get(x % S, (y - base) % S))
    outline(part, -2)
    compose(c, part)
    for row, y in enumerate(range(base - 8, base - 118, -14)):   # walls made of skulls
        for x in range(-66, 67, 13):
            px = cx + x + (6 if row % 2 else 0)
            if abs(px - cx) > 34 or y < base - 86:
                if abs(px - cx) < 70 and y > base - 116 + max(0, abs(px - cx) - 40):
                    small_skull(c, px, y)
    for k, y in ((0, base - 90), (1, base - 122)):    # shelves of long bones
        w = 66 - k * 14
        for x in range(-w, w, 11):
            long_bone(c, cx + x, y, 12)
    gate(c, None, cx, base, 44, 66, "bld_bone", "wood", False, True)
    skull(c, cx, base - 86, 3)
    for side in (-1, 1):
        x = cx + side * 56
        rect(c, x - 9, base - 22, 19, 22, "bld_granite.4")
        rect(c, x - 9, base - 22, 19, 2, "bld_granite.5")
        rect(c, x + 6, base - 20, 4, 20, "bld_granite.2")
        ellipse(c, x + 0.5, base - 24, 9, 4, "iron.2")
        flame(c, x + 0.5, base - 24, 17, 11, (f + (side > 0)) % FRAMES, r="bld_ghost")
    for side in (-1, 1):                              # two hooded figures hold hands over it
        dancer(c, cx + side * 40, base - 134, side, f)
    rect(c, cx - 5, base - 142, 11, 5, "iron.3")       # around a fire
    rect(c, cx - 5, base - 142, 11, 1, "iron.4")
    flame(c, cx + 0.5, base - 142, 20, 11, f, r="bld_ghost")
    return c, base


def small_skull(c, x, y) -> None:
    c.stamp(x - 5, y - 9, ["..lllll...", ".lllllmm..", "lllllmmmd.", "lkkllkkmd.", "lkkllkkmd.", ".llkklmd..", "..lmlmd...", "..kmkmk..."],
            {"l": "bld_bone.4", "m": "bld_bone.3", "d": "bld_bone.1", "k": "bld_gloom.0"})


def long_bone(c, x, y, w) -> None:
    rect(c, x, y, w, 3, "bld_bone.3")
    rect(c, x, y + 2, w, 1, "bld_bone.1")
    for dx in (0, w - 2):
        rect(c, x + dx, y - 1, 2, 5, "bld_bone.4")


def dancer(c, x, y, side, f) -> None:
    lift = f % 2 if side > 0 else (f + 1) % 2
    part = layer(c.width, c.height)
    poly(part, [(x, y - 40 - lift), (x + 8, y - 30 - lift), (x + 12, y), (x - 12, y), (x - 8, y - 30 - lift)], "bld_gloom.2")
    poly(part, [(x - 1, y - 36 - lift), (x - 7, y - 28), (x - 9, y - 2), (x - 5, y - 2)], "bld_basalt.3")
    hand = (x - side * 27, y - 27 - 2 * lift)             # the sleeve hangs from the arm
    poly(part, [(x - side * 4, y - 27 - lift), hand, (hand[0] + side * 2, hand[1] + 9), (x - side * 5, y - 13)], "bld_gloom.2")
    line(part, [(x - side * 5, y - 26 - lift), (hand[0] + side, hand[1] + 1)], "bld_basalt.3")
    outline(part, -1)
    compose(c, part)
    rect(c, hand[0] - (4 if side > 0 else 0), hand[1] + 2, 5, 3, "bld_bone.4")
    ellipse(c, x, y - 29 - lift, 4.5, 5, "bld_bone.4")
    rect(c, x - 3, y - 30 - lift, 2, 2, "bld_gloom.0")
    rect(c, x + 1, y - 30 - lift, 2, 2, "bld_gloom.0")


# ------------------------------------------------------------------ 6. the clock

def clock(f: int):
    """The face of a clock as big as a house: the door is under the six."""
    c, base, cx = ground(FOOTPRINT, 220)
    block = stone_block("clock", "bld_basalt")
    part = layer(c.width, c.height)
    rect(part, cx - 72, base - 62, 144, 62, "bld_basalt.3")
    for y in range(base - 62, base):
        for x in range(-72, 72):
            part.set(cx + x, y, block.get(x % S, (y - base) % S))
    outline(part, -2)
    compose(c, part)
    phase = f / FRAMES
    for x, y, r, way in ((-62, -132, 20, 1), (64, -128, 22, -1), (-74, -84, 13, -1), (76, -78, 14, 1), (48, -176, 12, 1), (-46, -178, 13, -1)):
        gear(c, cx + x, base + y, r, "bld_brass" if way > 0 else "copper", way * phase * 2 * math.pi / max(6, r))
    ellipse(c, cx, base - 118, 74, 74, "bld_brass.1")
    ring_part = layer(c.width, c.height)
    ellipse(ring_part, cx, base - 118, 71, 71, "bld_brass.3")
    ellipse(ring_part, cx, base - 118, 64, 64, "bld_brass.1")
    compose(c, ring_part)
    big_face(c, cx, base - 118, 62, f)
    rect(c, cx - 76, base - 66, 152, 7, "bld_brass.3")
    rect(c, cx - 76, base - 66, 152, 2, "bld_brass.4")
    rect(c, cx - 76, base - 60, 152, 2, "bld_brass.1")
    gate(c, None, cx, base, 40, 50, "bld_brass", "wood", False, True)
    swing = round(9 * turn(f))
    line(c, [(cx, base - 56), (cx + swing, base - 22)], "bld_brass.3")
    ellipse(c, cx + swing + 0.5, base - 20, 6, 6, "bld_brass.2")
    ellipse(c, cx + swing - 0.5, base - 21, 3.5, 3.5, "bld_brass.4")
    for side in (-1, 1):
        clock_face(c, cx + side * 48, base - 40, 7, (side * 1.2, side * 2.6))
        rect(c, cx + side * 48 - 9, base - 18, 18, 10, "bld_brass.2")
        rect(c, cx + side * 48 - 9, base - 18, 18, 2, "bld_brass.4")
    return c, base


def big_face(c, cx, cy, r, f) -> None:
    ellipse(c, cx, cy, r, r, "bld_plaster.4")
    ellipse(c, cx, cy, r - 14, r - 14, "bld_plaster.5")
    for k in range(60):
        a = k * math.pi / 30
        d = r - 3
        c.set(round(cx - 0.5 + d * math.sin(a)), round(cy - 0.5 - d * math.cos(a)), "bld_gloom.1")
    for k in range(12):                               # numerals as strokes
        a = k * math.pi / 6
        for i in range(8):
            d = r - 6 - i * 0.9
            for o in ((-2, 2) if k % 3 else (-3, 0, 3)):
                px, py = cx + d * math.sin(a) + o * math.cos(a), cy - d * math.cos(a) + o * math.sin(a)
                c.set(round(px - 0.5), round(py - 0.5), "bld_gloom.0")
    gear(c, cx, cy, 24, "bld_brass", f / FRAMES * 2 * math.pi / 24)
    for length, a, w in ((r * 0.84, f * math.pi / 30, 5), (r * 0.56, 2.2, 7)):
        part = layer(c.width, c.height)
        sx, sy = math.sin(a), -math.cos(a)
        poly(part, [(cx - sy * w / 2 - sx * 8, cy + sx * w / 2 - sy * 8), (cx + sx * length * 0.7 - sy * w * 0.7, cy + sy * length * 0.7 + sx * w * 0.7),
                    (cx + sx * length, cy + sy * length), (cx + sx * length * 0.7 + sy * w * 0.7, cy + sy * length * 0.7 - sx * w * 0.7),
                    (cx + sy * w / 2 - sx * 8, cy - sx * w / 2 - sy * 8)], "bld_basalt.2")
        outline(part, -1)
        compose(c, part)
    ellipse(c, cx, cy, 6, 6, "bld_brass.2")
    ellipse(c, cx - 0.5, cy - 0.5, 4, 4, "bld_brass.4")


# ------------------------------------------------------------------ 7. the cathedral

SINS = ("prop_red", "bloom_orange", "prop_gold", "prop_green", "bld_glass", "prop_blue", "veil")


def cathedral(f: int):
    """The Seventh City: a facade with seven lights, one for each bishop."""
    c, base, cx = ground(FOOTPRINT, 270)
    block = stone_block("cathedral", "bld_castle", (3, 3, 3))
    kit = type("Grey", (), {"pieces": dict(Kit.of("dwarf").pieces, **{
        f"wall_{a}_{b}": block for a in ("left", "mid", "right") for b in ("base", "mid", "top")})})
    front_wing(c, kit, cx, base, 92, 4, 64, 34, "tri", "bld_castle")
    for side in (-1, 1):                              # two towers; the right one lost its top
        x = cx + side * 60
        rows = 5 if side < 0 else 4
        part = layer(c.width, c.height)
        wall(part, kit, x - 20, base, 40, rows, shaded=False)
        for i in range(40):
            if side > 0:
                for y in range(base - rows * S, base - rows * S + 6 + (i // 7 * 5 % 13) + i // 3):
                    part.set(x - 20 + i, y, "clear")
        outline(part, -2)
        compose(c, part)
        for i in range(12):
            for y in range(base - rows * S + (0 if side < 0 else 30), base):
                tint(c, x + 8 + i, y, -1)
        for y in ((base - 134, base - 84) if side < 0 else (base - 84,)):
            lancet(c, x, y, 9, 30, "bld_gloom", 0)
        for y in (base - 48, base - 102):
            rect(c, x - 22, y, 44, 4, "bld_castle.4")
            rect(c, x - 22, y + 4, 44, 2, "bld_castle.1")
    spire = layer(c.width, c.height)
    top = base - 5 * S
    poly(spire, [(cx - 60, top - 62), (cx - 37, top + 2), (cx - 83, top + 2)], "bld_slate.3")
    poly(spire, [(cx - 60, top - 62), (cx - 37, top + 2), (cx - 56, top + 2)], "bld_slate.2")
    for y in range(top - 48, top, 9):
        half = (y - top + 62) * 23 // 64
        for x in range(-half, half):
            spire.set(cx - 60 + x, y, "bld_slate.1")
    outline(spire, -2)
    compose(c, spire)
    rect(c, cx - 61, top - 74, 3, 14, "prop_gold.3")
    rect(c, cx - 65, top - 70, 11, 3, "prop_gold.3")
    rose_window(c, cx, base - 116, 17, "bld_castle", tuple(f"{r}.3" for r in ("prop_red", "prop_blue", "prop_gold")))
    for k, r in enumerate(SINS):                      # the seven lights over the door
        x = cx - 36 + k * 12
        lancet(c, x, base - 70, 7, 18, r, 3 if (k + f) % 4 else 4)
    gate(c, None, cx, base, 38, 48, "bld_castle", "wood", True, True)
    for i, half in enumerate((30, 36)):
        rect(c, cx - half, base + i * 4, half * 2, 3, f"bld_castle.{5 - i}")
        rect(c, cx - half, base + i * 4 + 3, half * 2, 1, "bld_castle.1")
    vine = Kit.of("human").pieces["detail_vine"]
    for x, y in ((-86, -40), (54, -44), (60, -78)):
        compose(c, vine, cx + x, base + y)
    rocks(c, cx, base, ((74, 3, 10, 7), (58, 6, 7, 5)))
    return c, base


def lancet(c, x, y, w, h, r, lv) -> None:
    """A narrow pointed window, y is its top."""
    for j in range(-2, h + 1):
        half = (w / 2) * min(1.0, ((j + 1) / (w * 0.9)) ** 0.7) if j >= 0 else 0
        for i in range(-w // 2 - 1, w // 2 + 2):
            if abs(i) <= half and j < h:
                c.set(x + i, y + j, f"{r}.{lv - 1 if i == 0 and lv else lv}")
            elif abs(i) <= half + 1.6 or (j == h and abs(i) <= w / 2 + 1):
                c.set(x + i, y + j, f"bld_castle.{5 if i < 0 or j < 2 else 2}")


# ------------------------------------------------------------------ 8. the rift

def rift(f: int):
    """The Heart of the Veil: an arch half in each world, torn from top to bottom."""
    c, base, cx = ground(FOOTPRINT, 230)
    here, there = stone_block("rift", "bld_castle"), stone_block("rift", "otherworld", (1, 2, 2))
    part = layer(c.width, c.height)
    for x in range(-74, 74):
        for y in range(base - 176, base):
            out = math.hypot((x + 0.5) / 74, min(0, y - (base - 98)) / 76)
            inside = math.hypot((x + 0.5) / 44, min(0, y - (base - 92)) / 56)
            if out <= 1 and inside > 1:
                broken = x > 0 and (x > 26 and y < base - 152 + (x // 7 * 7 % 19))
                if not broken:
                    source = here if x < 0 else there
                    part.set(cx + x, y, source.get(x % S, (y - base) % S))
    outline(part, -2)
    compose(c, part)
    tear = prop("breach", "rift", f % 6)
    tear = swap(tear, {"breach_glow": "breach_veil"})
    for row in tear.cells[104:]:                      # without the light it leaves on the floor
        for i in range(len(row)):
            row[i] = "clear"
    big = layer(tear.width * 3 // 2, tear.height * 3 // 2)
    for y in range(big.height):
        for x in range(big.width):
            big.set(x, y, tear.get(x * 2 // 3, y * 2 // 3))
    compose(c, big, cx - big.width // 2, base - 152)
    for k in range(4):                                # stones that no longer weigh anything
        x = (66, 48, 80, 58)[k]
        y = (150, 172, 122, 188)[k] + round(3 * turn(f, k / 4))
        boulder_of(c, cx + x, base - y, 7 - k % 3, "otherworld")
    for side, ramp in ((-1, "bld_castle"), (1, "otherworld")):
        x = cx + side * 59
        rect(c, x - 19, base - 10, 38, 12, f"{ramp}.3")
        rect(c, x - 19, base - 10, 38, 2, f"{ramp}.5")
        rect(c, x - 19, base, 38, 2, f"{ramp}.1")
        for k in range(5):
            y = base - 34 - k * 15
            lit = (k + f) % 4 == 0
            c.stamp(x - 3, y, [".#.", "###", "#.#"], {"#": "breach_veil.5" if lit else "breach_veil.3" if side > 0 else "breach_seal.4"})
    compose(c, Kit.of("human").pieces["detail_vine"], cx - 82, base - 42)
    for x in range(-40, 41):                          # its light on the threshold
        half = round(7 * math.sqrt(1 - (x / 41) ** 2))
        for y in range(-half, half + 1):
            if not opaque(c.get(cx + x, base - 2 + y)):
                c.set(cx + x, base - 2 + y, f"breach_veil.{2 if abs(y) < half - 2 else 1}")
    return c, base


def boulder_of(c, x, y, r, ramp) -> None:
    part = layer(c.width, c.height)
    poly(part, [(x - r, y), (x - r / 2, y - r), (x + r * 0.7, y - r * 0.7), (x + r, y + r * 0.3), (x, y + r)], f"{ramp}.2")
    poly(part, [(x - r, y), (x - r / 2, y - r), (x + r * 0.7, y - r * 0.7), (x, y)], f"{ramp}.4")
    outline(part, -2)
    compose(c, part)


ENTRANCES = {"ship": ship, "mine": mine, "scriptorium": scriptorium, "whale": whale, "ossuary": ossuary, "clock": clock,
             "cathedral": cathedral, "rift": rift}


def main() -> int:
    for name, draw in ENTRANCES.items():
        frames = []
        for f in range(FRAMES):
            c, base = draw(f)
            ground_shadow(c, base)
            frames.append(c)
        save(f"building.entrance@{name}", frames, FOOTPRINT, f"entrance_{name}")
    return len(ENTRANCES)
