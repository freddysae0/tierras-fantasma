"""Profession stations (catalog section 3.5): where each craft is worked.

    python tools/art/gen_props_craft.py

Writes art/sprites/props/. Animated stations (forge, alchemy table, smelter,
cooking pot) loop over 4 frames at about 6 fps.
"""

from __future__ import annotations

import math

from gen_props_lib import (CLEAR, SHADOW, blob, compose, ellipse, flame, layer, line, outline, planks,
                           poly, post, rect, rng_for, shade, shadow_ellipse, smoke_puff, write)
from gen_props_street import stone_ring
from gen_props_yard import legs

FOLDER = "props"


def bench_top(c, x, y, w, d, h, seed, r="wood"):
    """A work table: planked top (depth d), front apron (h), legs at the corners."""
    rect(c, x + 4, y + d + h - 1, w, 12, SHADOW)
    legs(c, (x + 2, x + w - 6), y + d, y + d + h + 8, 4, r)
    top = layer(c.width, c.height)
    planks(top, x, y, w, d, r, True, 4, 5, seed)
    rect(top, x, y + d, w, h, f"{r}.2")
    for xx in range(x, x + w):
        top.set(xx, y + d, f"{r}.3")
    outline(top)
    compose(c, top)
    legs(c, (x + 1, x + w - 5), y + d + h - 1, y + d + h + 10, 4, r)


def stone_block(c, x, y, w, d, h, r="prop_stone", seed="block"):
    """A block of masonry: lit top face, front face of stone courses."""
    rng = rng_for(seed)
    b = layer(c.width, c.height)
    rect(b, x, y, w, d, f"{r}.4")
    rect(b, x, y + d, w, h, f"{r}.3")
    for yy in range(y + d, y + d + h):
        row = (yy - y - d) // 5
        for xx in range(x, x + w):
            if (yy - y - d) % 5 == 4 or (xx - x + row * 4 + rng.randrange(0, 1)) % 9 == 0:
                b.set(xx, yy, f"{r}.2")
        b.set(x + w - 1, yy, f"{r}.2")
    for xx in range(x, x + w):
        b.set(xx, y, f"{r}.5")
    outline(b)
    compose(c, b)


def gear(c, cx, cy, r, teeth, ramp_name="iron", phase=0.0):
    g = layer(c.width, c.height)
    ellipse(g, cx, cy, r, r, f"{ramp_name}.3")
    for k in range(teeth):
        a = phase + 2 * math.pi * k / teeth
        for d in (r, r + 1):
            g.set(int(cx + d * math.cos(a)), int(cy + d * math.sin(a)), f"{ramp_name}.3")
    for x in range(int(cx - r - 2), int(cx + r + 2)):
        for y in range(int(cy - r - 2), int(cy + r + 2)):
            if g.get(x, y) == f"{ramp_name}.3" and x + y < cx + cy - 1:
                g.set(x, y, f"{ramp_name}.4")
    outline(g)
    ellipse(g, cx, cy, max(1.2, r * 0.35), max(1.2, r * 0.35), f"{ramp_name}.1")
    compose(c, g)


# ------------------------------------------------------------------ smithing

def anvil():
    c = layer(32, 32)
    shadow_ellipse(c, 18, 28, 11, 3)
    stump = layer(32, 32)
    rect(stump, 9, 18, 14, 10, "wood.3")
    for y in range(18, 28):
        stump.set(9, y, "wood.4"); stump.set(10, y, "wood.4")
        stump.set(21, y, "wood.2"); stump.set(22, y, "wood.2")
        if y % 4 == 1:
            stump.set(15, y, "wood.2"); stump.set(15, y + 1, "wood.2")
    ellipse(stump, 16, 28, 7, 1.8, "wood.3")
    outline(stump)
    compose(c, stump)
    a = layer(32, 32)
    poly(a, [(2, 9), (8, 8), (8, 13), (5, 12)], "iron.3")        # the horn
    rect(a, 8, 8, 18, 5, "iron.4")                                # the face
    rect(a, 8, 8, 18, 2, "iron.5")
    rect(a, 22, 8, 4, 2, "iron.4")
    rect(a, 8, 13, 18, 2, "iron.2")
    rect(a, 12, 15, 9, 2, "iron.2")                               # waist
    rect(a, 10, 17, 13, 3, "iron.3")                              # foot
    rect(a, 10, 17, 13, 1, "iron.4")
    outline(a)
    compose(c, a)
    hammer = layer(32, 32)
    line(hammer, [(18, 7), (25, 3)], "wood.3")
    rect(hammer, 16, 5, 4, 3, "iron.3")
    hammer.set(16, 5, "iron.4")
    outline(hammer)
    compose(c, hammer)
    return c


def forge(f: int):
    c = layer(64, 64)
    rect(c, 10, 54, 52, 7, SHADOW)
    # the hood and chimney at the back
    stone_block(c, 14, 2, 26, 3, 22, seed="hood")
    hood = layer(64, 64)
    poly(hood, [(8, 26), (14, 14), (40, 14), (46, 26)], "prop_stone.3")
    for y in range(14, 27):
        for x in range(8, 47):
            if hood.get(x, y) == "prop_stone.3" and (y - 14) % 4 == 3:
                hood.set(x, y, "prop_stone.2")
    outline(hood)
    compose(c, hood)
    stone_block(c, 6, 26, 42, 10, 20, seed="hearth")
    coals = layer(64, 64)
    rect(coals, 10, 28, 34, 6, "prop_stone.1")
    rng = rng_for("coals")
    for x in range(11, 43):
        for y in range(29, 34):
            heat = (x * 7 + y * 13 + f * 5) % 9
            coals.set(x, y, "fire.3" if heat < 2 else "fire.2" if heat < 5 else "fire.1" if heat < 7 else "prop_stone.1")
    compose(c, coals)
    fl = layer(64, 64)
    flame(fl, 22, 31, 8, 7, f)
    flame(fl, 32, 31, 10, 8, (f + 2) % 4)
    compose(c, fl)
    mouth = layer(64, 64)  # the glowing opening in the front of the hearth
    rect(mouth, 20, 40, 14, 6, "prop_stone.1")
    rect(mouth, 21, 41, 12, 5, "fire.2" if f % 2 else "fire.1")
    rect(mouth, 23, 43, 8, 3, "fire.3" if f % 2 else "fire.2")
    compose(c, mouth)
    bellows = layer(64, 64)  # leather bellows on the right: a wedge that opens and closes
    open_ = [5, 3, 1, 3][f]
    nozzle_y = 38
    top_pts = [(49, nozzle_y - 1), (62, nozzle_y - 1 - open_)]
    poly(bellows, [(47, nozzle_y - 1), (62, nozzle_y - 2 - open_), (62, nozzle_y + 4), (47, nozzle_y + 1)], "prop_burlap.2")
    for x in range(48, 62):  # the folds of the leather
        if (x - 48) % 4 == 1:
            for y in range(nozzle_y - open_, nozzle_y + 4):
                if bellows.get(x, y) == "prop_burlap.2":
                    bellows.set(x, y, "prop_burlap.1")
    line(bellows, [(48, nozzle_y - 2), (62, nozzle_y - 3 - open_)], "wood.4")   # the top board
    line(bellows, [(48, nozzle_y + 2), (62, nozzle_y + 5)], "wood.2")           # the bottom board
    line(bellows, [(62, nozzle_y - 3 - open_), (62, nozzle_y - 8 - open_)], "wood.3")  # the handle
    rect(bellows, 45, nozzle_y - 1, 3, 2, "iron.3")                             # the nozzle
    outline(bellows)
    compose(c, bellows)
    tools = layer(64, 64)
    line(tools, [(9, 46), (9, 58)], "iron.3")                   # tongs leaning
    line(tools, [(11, 46), (10, 58)], "iron.2")
    compose(c, tools)
    for k in range(2):  # sparks above the coals
        x, y = 20 + (f * 7 + k * 11) % 16, 20 - (f + k * 2) % 5
        if c.get(x, y) in (CLEAR, SHADOW):
            c.set(x, y, "fire.4")
    return c


def smelter(f: int):
    """A bloomery furnace: a tapering stone tower with a fire mouth and a tap."""
    c = layer(64, 96)
    shadow_ellipse(c, 36, 88, 26, 6)
    tower = layer(64, 96)
    for y in range(10, 88):
        u = (y - 10) / 77
        half = 9 + 13 * u ** 0.8
        for x in range(math.floor(32 - half), math.ceil(32 + half)):
            t = (x + 0.5 - 32) / half
            lv = 4 if t < -0.55 else 3 if t < 0.25 else 2
            row = (y - 10) // 6
            if (y - 10) % 6 == 5 or (x + row * 5) % 10 == 0:
                lv = max(1, lv - 1)
            tower.set(x, y, f"prop_stone.{lv}")
    ellipse(tower, 32, 10, 9, 3, "prop_stone.4")                 # the rim at the top
    outline(tower)
    ellipse(tower, 32, 10, 6.5, 1.8, "fire.3" if f % 2 else "fire.2")
    compose(c, tower)
    mouth = layer(64, 96)
    poly(mouth, [(23, 84), (23, 70), (32, 64), (41, 70), (41, 84)], "prop_stone.1")
    poly(mouth, [(25, 84), (25, 71), (32, 66), (39, 71), (39, 84)], "fire.1")
    glow = [2, 3, 2, 1][f]
    poly(mouth, [(27, 84), (27, 73), (32, 69), (37, 73), (37, 84)], f"fire.{glow + 1}")
    compose(c, mouth)
    fl = layer(64, 96)
    flame(fl, 32, 83, 10, 8, f)
    compose(c, fl)
    tap = layer(64, 96)  # molten slag running out to the side
    rect(tap, 42, 82, 10, 3, "prop_stone.2")
    for x in range(43, 52):
        tap.set(x, 83, "fire.4" if (x + f) % 3 else "fire.3")
    outline(tap, only={"prop_stone"})
    compose(c, tap)
    for k in range(3):  # sparks and heat leaving the top
        x, y = 28 + (k * 5 + f * 3) % 9, 4 - (f + k) % 4
        if c.get(x, y) in (CLEAR, SHADOW):
            c.set(x, y, "fire.4" if k else "fire.5")
    ore = layer(64, 96)  # a basket of ore beside it
    blob(ore, 12, 84, 7, 4, "prop_straw", 1, 4)
    for x, y in ((9, 80), (12, 79), (15, 80), (11, 81)):
        blob(ore, x, y, 1.8, 1.4, "copper", 1, 4)
    outline(ore)
    compose(c, ore)
    return c


# ------------------------------------------------------------------ alchemy and cooking

def alchemy_table(f: int):
    c = layer(64, 64)
    bench_top(c, 4, 26, 56, 14, 6, "alchemy")
    things = layer(64, 64)
    # the alembic: a round flask over a small burner, a tube to a receiving bottle
    rect(things, 14, 30, 8, 3, "copper.2")                     # burner
    flame(things, 18, 29, 4, 4, f)
    blob(things, 18, 22, 6, 6, "bloom_white", 1, 3)             # glass
    ellipse(things, 18, 24, 4.5, 3, "leaf.3")                   # green liquid
    ellipse(things, 17, 23.5, 3, 1.5, "leaf.4")
    rect(things, 16, 12, 4, 6, "bloom_white.2")                 # neck
    line(things, [(20, 13), (30, 18), (33, 24)], "copper.3")    # the tube
    line(things, [(20, 12), (30, 17), (34, 24)], "copper.4")
    rect(things, 32, 24, 6, 8, "bloom_white.2")                 # receiver
    rect(things, 32, 28, 6, 4, "leaf.3")
    if f % 2 == 0:
        things.set(34, 27, "leaf.4")                            # a drop falls in
    for k in range(3):  # bubbles rising in the flask
        y = 25 - (f + k * 2) % 6
        x = 16 + k * 2
        things.set(x, y, "leaf.5")
    # bottles of other colors
    for x, col in ((44, "flower"), (50, "bloom_blue")):
        rect(things, x, 26, 4, 6, f"{col}.2")
        rect(things, x + 1, 23, 2, 3, "bloom_white.2")
        things.set(x, 27, f"{col}.3"); things.set(x, 28, f"{col}.3")
        things.set(x + 1, 22, "wood.2")
    # a mortar and an open book
    rect(things, 6, 32, 14, 5, "prop_white.4")
    rect(things, 12, 32, 2, 5, "prop_white.2")
    for y in (33, 35):
        for x in (7, 8, 9, 15, 16, 17):
            things.set(x, y, "prop_white.2")
    outline(things, only={"iron", "bloom_white", "copper", "flower", "bloom_blue", "bloom_yellow", "prop_stone", "prop_white"})
    compose(c, things)
    for k in range(2):  # vapour from the flask
        y = 9 - (f + k * 2) % 5
        c.set(18 + k, y, "bloom_white.3")
    return c


def cooking_pot(f: int):
    c = layer(32, 32)
    shadow_ellipse(c, 17, 28, 11, 3)
    tripod = layer(32, 32)
    for x0, x1 in ((16, 5), (16, 27)):
        line(tripod, [(x0, 3), (x1, 28)], "wood.3")
    line(tripod, [(16, 3), (16, 10)], "wood.3")
    outline(tripod)
    compose(c, tripod)
    fl = layer(32, 32)
    flame(fl, 16, 28, 6, 9, f)
    flame(fl, 11.5, 28, 4, 4, (f + 1) % 4)
    flame(fl, 20.5, 28, 4, 4, (f + 3) % 4)
    compose(c, fl)
    pot = layer(32, 32)
    blob(pot, 16, 17, 9, 7, "iron", 1, 4)
    rect(pot, 7, 10, 18, 7, CLEAR)
    blob(pot, 16, 17, 9, 7, "iron", 1, 4)
    ellipse(pot, 16, 11, 9, 3, "iron.3")
    outline(pot)
    ellipse(pot, 16, 11.5, 7, 2, "copper.2")                    # the stew
    ellipse(pot, 15, 11, 4, 1, "copper.3")
    bubble = [(13, 11), (18, 12), (16, 10), (20, 11)][f]
    pot.set(*bubble, "copper.5")
    line(pot, [(8, 10), (16, 4), (24, 10)], "iron.2")            # the handle on its hook
    compose(c, pot)
    for k in range(2):  # steam
        x, y = 12 + k * 6 + (f + k) % 2, 6 - (f + k) % 4
        if c.get(x, y) == CLEAR:
            c.set(x, y, "prop_white.4")
            if c.get(x, y - 1) == CLEAR:
                c.set(x, y - 1, "prop_white.3")
    return c


# ------------------------------------------------------------------ herbs, hides, cloth

def drying_rack():
    c = layer(64, 64)
    rect(c, 8, 56, 52, 5, SHADOW)
    frame = layer(64, 64)
    for x0, x1 in ((5, 11), (17, 11), (46, 52), (58, 52)):  # two A-frames of poles
        for k in range(3):
            line(frame, [(x0 + k, 58), (x1 + k, 7)], "wood.4" if k == 0 else "wood.3" if k == 1 else "wood.2")
    for y in (11, 30):
        rect(frame, 8, y, 50, 3, "wood.3")
        rect(frame, 8, y, 50, 1, "wood.4")
    outline(frame)
    compose(c, frame)
    herbs = layer(64, 64)
    bundles = [(16, 14, "leaf"), (24, 14, "veil"), (32, 14, "leaf"), (40, 14, "veil"), (48, 14, "leaf"),
               (20, 33, "veil"), (28, 33, "leaf"), (36, 33, "veil"), (44, 33, "leaf")]
    for x, y, col in bundles:  # bunches hung upside down: tied stems fanning out into leaves
        rect(herbs, x, y, 2, 2, "prop_burlap.3")
        for row in range(10):
            half = 1 + row * 0.45
            for xx in range(math.floor(x + 1 - half), math.ceil(x + 1 + half)):
                t = (xx + 0.5 - (x + 1)) / half
                lv = 4 if t < -0.3 else 3 if t < 0.35 else 2
                if row == 9 and xx % 2:
                    continue  # ragged tips
                herbs.set(xx, y + 2 + row, f"{col}.{lv}")
        for dx, dy in ((-4, 7), (4, 9)):  # a sprig sticking out
            herbs.set(x + 1 + dx, y + dy, f"{col}.3")
        rect(herbs, x - 1, y + 2, 4, 1, "prop_burlap.2")
    outline(herbs)
    compose(c, herbs)
    basket = layer(64, 64)
    blob(basket, 32, 54, 8, 4, "prop_straw", 1, 3)
    blob(basket, 31, 51, 5, 2, "leaf", 2, 4)
    outline(basket)
    compose(c, basket)
    return c


def tanning_rack():
    c = layer(64, 64)
    rect(c, 10, 55, 50, 6, SHADOW)
    post(c, 6, 6, 58, 4, "wood")
    post(c, 54, 6, 58, 4, "wood")
    bars = layer(64, 64)
    for y in (8, 48):
        rect(bars, 4, y, 56, 3, "wood.3")
        rect(bars, 4, y, 56, 1, "wood.4")
    outline(bars)
    compose(c, bars)
    hide = layer(64, 64)
    pts = [(16, 14), (24, 13), (32, 15), (40, 13), (48, 14), (50, 22), (47, 30), (50, 38), (46, 44),
           (38, 43), (32, 45), (26, 43), (18, 44), (14, 38), (17, 30), (14, 22)]
    poly(hide, pts, "dirt.4")
    for y in range(12, 46):
        for x in range(13, 51):
            if hide.get(x, y) == "dirt.4":
                t = (x - 32) / 18
                if t > 0.45 or y > 40:
                    hide.set(x, y, "dirt.3")
                if t < -0.5 and y < 30:
                    hide.set(x, y, "dirt.5")
    outline(hide, darken=-2)
    compose(c, hide)
    cords = layer(64, 64)
    for (x, y) in pts[::2]:  # cords from the edge of the hide to the frame
        tx = 9 if x < 22 else 54 if x > 42 else x
        ty = 10 if y < 20 else 48 if y > 40 else y
        line(cords, [(x, y), (tx, ty)], "prop_burlap.4")
    compose(c, cords)
    knife = layer(64, 64)  # a scraping knife on the ground
    rect(knife, 24, 56, 12, 2, "iron.4")
    rect(knife, 36, 56, 5, 2, "wood.3")
    outline(knife)
    compose(c, knife)
    return c


def loom():
    c = layer(64, 64)
    rect(c, 10, 55, 50, 6, SHADOW)
    post(c, 6, 4, 58, 4, "wood")
    post(c, 54, 4, 58, 4, "wood")
    beams = layer(64, 64)
    for y, lv in ((6, 4), (24, 3), (40, 3), (50, 2)):
        rect(beams, 4, y, 56, 3, f"wood.{lv}")
        rect(beams, 4, y, 56, 1, f"wood.{min(5, lv + 1)}")
    outline(beams)
    compose(c, beams)
    threads = layer(64, 64)
    for x in range(12, 53, 2):  # the warp, from the top beam down to the cloth
        for y in range(9, 24):
            threads.set(x, y, "prop_white.4" if x % 4 else "prop_white.3")
        for y in range(27, 33):
            threads.set(x, y, "prop_white.3")
    compose(c, threads)
    cloth = layer(64, 64)  # the woven cloth, striped, rolling onto the beam
    rect(cloth, 11, 33, 43, 7, "prop_blue.3")
    for y in range(33, 40):
        for x in range(11, 54):
            if y in (35, 36):
                cloth.set(x, y, "prop_white.4")
            elif x % 2 == y % 2:
                cloth.set(x, y, "prop_blue.4" if y < 37 else "prop_blue.2")
    outline(cloth)
    compose(c, cloth)
    shuttle = layer(64, 64)
    poly(shuttle, [(22, 30), (34, 29), (36, 30), (34, 31), (22, 31)], "wood.4")
    outline(shuttle)
    compose(c, shuttle)
    return c


# ------------------------------------------------------------------ fine crafts

def jeweler_bench():
    c = layer(64, 64)
    bench_top(c, 4, 24, 56, 16, 6, "jeweler")
    things = layer(64, 64)
    rect(things, 10, 27, 16, 8, "prop_red.1")                  # a velvet tray of gems
    rect(things, 10, 27, 16, 1, "prop_red.2")
    for x, y, col in ((12, 29, "prop_blue"), (16, 30, "flower"), (20, 29, "prop_blue"), (23, 31, "prop_gold"),
                      (13, 32, "flower"), (18, 33, "prop_blue")):
        things.set(x, y, f"{col}.4"); things.set(x + 1, y, f"{col}.3"); things.set(x, y + 1, f"{col}.2")
        things.set(x, y, f"{col}.5" if col == "prop_white" else f"{col}.4")
    rect(things, 30, 26, 6, 3, "iron.3")                        # a tiny anvil
    rect(things, 32, 29, 2, 3, "iron.2")
    rect(things, 31, 32, 4, 2, "iron.3")
    ellipse(things, 44, 22, 5, 5, "prop_gold.3")               # magnifying lens on a stand
    ellipse(things, 44, 22, 3.5, 3.5, "bloom_white.2")
    things.set(43, 21, "bloom_white.3"); things.set(42, 20, "bloom_white.3")
    line(things, [(44, 27), (46, 34)], "prop_gold.2")
    rect(things, 43, 34, 7, 2, "wood.2")
    for x, y in ((52, 28), (54, 30)):                          # rings
        ellipse(things, x, y, 1.6, 1.2, "prop_gold.4")
        things.set(x, y, "prop_gold.2")
    outline(things, only={"iron", "prop_gold", "prop_red", "wood"})
    compose(c, things)
    return c


def scribe_desk():
    c = layer(64, 64)
    rect(c, 12, 54, 46, 6, SHADOW)
    legs(c, (12, 46), 34, 56, 4)
    desk = layer(64, 64)
    poly(desk, [(8, 18), (54, 18), (56, 34), (6, 34)], "wood.3")  # a slanted writing board
    for y in range(18, 34):
        for x in range(6, 57):
            if desk.get(x, y) == "wood.3" and y < 22:
                desk.set(x, y, "wood.4")
    rect(desk, 6, 34, 50, 4, "wood.2")
    rect(desk, 6, 34, 50, 1, "wood.3")
    outline(desk)
    compose(c, desk)
    book = layer(64, 64)  # an illuminated manuscript, open
    poly(book, [(14, 20), (30, 21), (30, 33), (12, 32)], "prop_white.4")
    poly(book, [(32, 21), (48, 20), (50, 32), (32, 33)], "prop_white.4")
    for y in range(23, 32, 2):
        for x in range(16, 29):
            if (x + y) % 9:
                book.set(x, y, "prop_white.2")
        for x in range(34, 47):
            if (x + y) % 7:
                book.set(x, y, "prop_white.2")
    rect(book, 16, 23, 4, 4, "prop_red.3")                     # an initial in red and gold
    book.set(17, 24, "prop_gold.4"); book.set(18, 25, "prop_gold.4")
    rect(book, 30, 21, 2, 12, "prop_white.2")
    outline(book, darken=-2)
    compose(c, book)
    ink = layer(64, 64)
    rect(ink, 50, 12, 5, 5, "prop_sable.2")
    rect(ink, 50, 12, 5, 1, "prop_sable.3")
    line(ink, [(53, 12), (58, 3)], "prop_white.4")             # quill
    line(ink, [(54, 11), (59, 3)], "prop_white.3")
    outline(ink, only={"prop_sable"})
    compose(c, ink)
    candle = layer(64, 64)
    rect(candle, 8, 10, 3, 8, "prop_white.4")
    outline(candle, darken=-1)
    compose(c, candle)
    fl = layer(64, 64)
    flame(fl, 9.5, 9, 4, 3, 1)
    compose(c, fl)
    return c


def workbench():
    c = layer(64, 64)
    bench_top(c, 4, 24, 56, 16, 6, "workbench")
    things = layer(64, 64)
    compose(c, things)
    gear(c, 16, 28, 5, 8, "iron")
    gear(c, 26, 32, 3.5, 6, "copper", 0.3)
    gear(c, 44, 26, 4, 7, "copper", 0.1)
    tools = layer(64, 64)
    rect(tools, 32, 27, 8, 2, "wood.4")                         # hammer
    rect(tools, 38, 25, 3, 6, "iron.3")
    line(tools, [(46, 34), (54, 30)], "iron.4")                 # wrench
    rect(tools, 53, 28, 3, 3, "iron.3")
    tools.set(54, 29, CLEAR)
    rect(tools, 6, 22, 7, 5, "iron.2")                          # a vise on the edge
    rect(tools, 6, 22, 7, 1, "iron.4")
    outline(tools)
    compose(c, tools)
    plans = layer(64, 64)  # a rolled-up plan
    rect(plans, 30, 34, 12, 3, "prop_white.4")
    rect(plans, 30, 34, 12, 1, "prop_white.5")
    plans.set(30, 36, "prop_blue.3"); plans.set(41, 36, "prop_blue.3")
    outline(plans, darken=-2)
    compose(c, plans)
    return c


# ------------------------------------------------------------------ write

def main() -> None:
    write("prop.anvil", [anvil()], FOLDER, "anvil", tags=["blocks"], collision="rect 9,20,14,8")
    write("prop.forge", [forge(f) for f in range(4)], FOLDER, "forge", tags=["blocks"], collision="rect 6,38,56,18")
    write("prop.smelter", [smelter(f) for f in range(4)], FOLDER, "smelter", tags=["blocks"],
          collision="rect 10,70,44,18")
    write("prop.alchemy_table", [alchemy_table(f) for f in range(4)], FOLDER, "alchemy_table", tags=["blocks"],
          collision="rect 4,40,56,14")
    write("prop.cooking_pot", [cooking_pot(f) for f in range(4)], FOLDER, "cooking_pot", tags=["blocks"],
          collision="circle 16,22,7")
    write("prop.drying_rack", [drying_rack()], FOLDER, "drying_rack", tags=["blocks"], collision="rect 6,50,54,8")
    write("prop.tanning_rack", [tanning_rack()], FOLDER, "tanning_rack", tags=["blocks"], collision="rect 6,52,52,7")
    write("prop.loom", [loom()], FOLDER, "loom", tags=["blocks"], collision="rect 6,50,52,9")
    write("prop.jeweler_bench", [jeweler_bench()], FOLDER, "jeweler_bench", tags=["blocks"], collision="rect 4,40,56,14")
    write("prop.scribe_desk", [scribe_desk()], FOLDER, "scribe_desk", tags=["blocks"], collision="rect 8,40,48,16")
    write("prop.workbench", [workbench()], FOLDER, "workbench", tags=["blocks"], collision="rect 4,40,56,14")


if __name__ == "__main__":
    main()
