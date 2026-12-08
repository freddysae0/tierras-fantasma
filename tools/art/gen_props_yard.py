"""Furniture, farmyard, graveyard, coast and shrine props (catalog section 3.5).

    python tools/art/gen_props_yard.py

Writes art/sprites/props/. All seen from above at about 60 degrees: top faces
lit, front faces in half shade, a cast shadow down and to the right.
"""

from __future__ import annotations

import math

from gen_props_lib import (CLEAR, SHADOW, blob, compose, ellipse, flame, layer, line, outline, planks,
                           poly, post, rect, rng_for, shade, shadow_ellipse, write)

FOLDER = "props"


def legs(c, xs, y0, y1, w=3, r="wood"):
    for x in xs:
        post(c, x, y0, y1, w, r, cap=False)


# ------------------------------------------------------------------ furniture

def bench():
    c = layer(64, 32)
    rect(c, 8, 22, 54, 7, SHADOW)
    legs(c, (9, 51), 12, 21)                      # back legs, half hidden
    seat = layer(64, 32)
    planks(seat, 4, 10, 56, 7, "wood", True, 4, 4, "bench")
    rect(seat, 4, 17, 56, 3, "wood.2")
    for x in range(4, 60):
        seat.set(x, 17, "wood.3")
    outline(seat)
    compose(c, seat)
    legs(c, (7, 53), 19, 27, 4)
    return c


def table():
    c = layer(64, 64)
    rect(c, 8, 44, 54, 14, SHADOW)
    legs(c, (8, 52), 30, 46, 4)                   # back legs
    top = layer(64, 64)
    planks(top, 3, 18, 58, 22, "wood", True, 4, 5, "table")
    rect(top, 3, 40, 58, 4, "wood.2")
    for x in range(3, 61):
        top.set(x, 40, "wood.3")
    outline(top)
    compose(c, top)
    legs(c, (6, 54), 43, 56, 4)
    things = layer(64, 64)
    # a jug, a wooden bowl, a loaf of bread and a mug
    rect(things, 14, 20, 6, 9, "copper.3")
    for y in range(20, 29):
        things.set(14, y, "copper.4"); things.set(19, y, "copper.2")
    ellipse(things, 17, 20, 3, 1.4, "copper.4")
    things.set(20, 23, "copper.2"); things.set(21, 24, "copper.2"); things.set(20, 26, "copper.2")
    ellipse(things, 32, 28, 6, 3, "wood.2")
    ellipse(things, 32, 27.5, 4.5, 1.8, "prop_straw.4")
    blob(things, 45, 27, 6, 3.5, "prop_straw", 1, 5)
    for x in (42, 45, 48):
        things.set(x, 26, "prop_straw.2")
    rect(things, 24, 33, 4, 5, "wood.3")
    for y in range(33, 38):
        things.set(24, y, "wood.4")
    ellipse(things, 26, 33, 2, 1, "wood.1")
    outline(things)
    compose(c, things)
    return c


def stool():
    c = layer(32, 32)
    shadow_ellipse(c, 18, 27, 9, 3)
    lg = layer(32, 32)
    for (x0, x1) in ((10, 7), (21, 24), (16, 16)):
        line(lg, [(x0, 16), (x1, 27)], "wood.2")
        line(lg, [(x0 + 1, 16), (x1 + 1, 27)], "wood.3")
    rect(lg, 9, 22, 15, 1, "wood.2")                     # rung
    outline(lg)
    compose(c, lg)
    seat = layer(32, 32)
    ellipse(seat, 16, 14, 9, 4.5, "wood.2")
    ellipse(seat, 16, 13, 8.5, 3.6, "wood.4")
    ellipse(seat, 14.5, 12.5, 4, 1.5, "wood.5")
    outline(seat)
    compose(c, seat)
    return c


def bed():
    c = layer(32, 64)
    rect(c, 7, 12, 24, 50, SHADOW)
    frame = layer(32, 64)
    rect(frame, 3, 6, 26, 52, "wood.2")
    rect(frame, 3, 6, 26, 6, "wood.3")                   # headboard
    for x in range(3, 29):
        frame.set(x, 6, "wood.4")
    rect(frame, 3, 54, 26, 4, "wood.3")                  # foot board
    outline(frame)
    compose(c, frame)
    mattress = layer(32, 64)
    rect(mattress, 5, 12, 22, 42, "prop_straw.3")
    for y in range(12, 54):
        mattress.set(5, y, "prop_straw.4")
        if y % 5 == 2:  # tufts of straw poking out
            mattress.set(26, y, "prop_straw.4")
    blob(mattress, 16, 17, 8, 4, "prop_white", 2, 5)     # pillow
    rect(mattress, 5, 26, 22, 28, "prop_red.2")          # wool blanket
    for y in range(26, 54):
        for x in range(5, 27):
            lv = 3 if x < 12 else 2
            if (y - 26) % 7 == 0:
                lv = 4 if x < 12 else 3
            mattress.set(x, y, f"prop_red.{lv}")
    for x in range(5, 27):
        mattress.set(x, 26, "prop_red.4")
        mattress.set(x, 27, "prop_white.4")              # the folded sheet
    outline(mattress)
    compose(c, mattress)
    return c


# ------------------------------------------------------------------ farmyard

def haystack():
    c = layer(32, 32)
    shadow_ellipse(c, 18, 27, 13, 4)
    h = layer(32, 32)
    blob(h, 16, 18, 13, 10, "prop_straw", 1, 5)
    rect(h, 3, 18, 26, 9, CLEAR)
    for y in range(18, 28):  # straight-ish sides down to the ground
        u = (y - 18) / 9
        half = 13 - u * 1.2
        for x in range(math.floor(16 - half), math.ceil(16 + half)):
            t = (x + 0.5 - 16) / half
            lv = 4 if t < -0.4 else 3 if t < 0.3 else 2
            h.set(x, y, f"prop_straw.{lv}")
    rng = rng_for("hay")
    for _ in range(14):  # combed strands, short strokes
        x, y = rng.randrange(6, 26), rng.randrange(10, 25)
        if h.get(x, y) not in (CLEAR, None) and h.get(x, y + 2) not in (CLEAR, None):
            lv = int(h.get(x, y).split(".")[1])
            h.set(x, y, f"prop_straw.{max(1, lv - 1)}")
            h.set(x, y + 1, f"prop_straw.{max(1, lv - 1)}")
    for x in range(4, 28):  # a band of rope
        y = 21 + round(2 * math.sqrt(max(0, 1 - ((x + 0.5 - 16) / 12.5) ** 2)))
        h.set(x, y, "prop_burlap.2")
    outline(h)
    compose(c, h)
    return c


def woodpile():
    c = layer(64, 32)
    rect(c, 8, 24, 54, 6, SHADOW)
    pile = layer(64, 32)
    rect(pile, 4, 10, 54, 16, "wood.2")                  # bark of the logs behind the ends
    outline(pile)
    compose(c, pile)
    ends = layer(64, 32)
    rows = [(24, 0, 8), (17, 3, 7), (10, 6, 6)]
    for y, xoff, n in rows:
        for k in range(n):
            x = 7 + xoff + k * 7
            ellipse(ends, x, y, 3.5, 3.5, "wood.1")
            ellipse(ends, x - 0.5, y - 0.5, 2.5, 2.5, "wood.4")
            ends.set(int(x) - 2, int(y) - 2, "wood.5")
            ends.set(int(x) - 1, int(y) - 1, "wood.3")
    compose(c, ends)
    return c


def training_dummy():
    c = layer(32, 64)
    shadow_ellipse(c, 17.5, 61, 6, 2)
    post(c, 14, 30, 61, 4, "wood")
    arms = layer(32, 64)
    rect(arms, 3, 26, 26, 3, "wood.3")
    rect(arms, 3, 26, 26, 1, "wood.4")
    outline(arms)
    compose(c, arms)
    body = layer(32, 64)
    blob(body, 16, 34, 8, 11, "prop_straw", 1, 5)       # straw body
    for y in (28, 34, 40):  # rope bindings
        for x in range(8, 25):
            if body.get(x, y) != CLEAR:
                body.set(x, y, "prop_burlap.2")
    outline(body)
    compose(c, body)
    target = layer(32, 64)
    ellipse(target, 16, 34, 4, 4, "prop_red.3")
    ellipse(target, 16, 34, 2.4, 2.4, "prop_white.4")
    target.set(15, 33, "prop_red.3"); target.set(16, 33, "prop_red.3")
    compose(c, target)
    head = layer(32, 64)
    blob(head, 16, 17, 6, 6, "prop_burlap", 1, 5)
    for x in range(12, 21):
        head.set(x, 22, "prop_burlap.2")
    head.set(14, 16, "prop_burlap.1"); head.set(18, 16, "prop_burlap.1")  # stitched eyes
    head.set(14, 17, "prop_burlap.1"); head.set(18, 17, "prop_burlap.1")
    outline(head)
    compose(c, head)
    return c


def weapon_rack():
    c = layer(64, 64)
    rect(c, 8, 54, 54, 6, SHADOW)
    rack = layer(64, 64)
    for x in (5, 56):
        rect(rack, x, 14, 4, 44, "wood.3")
        for y in range(14, 58):
            rack.set(x, y, "wood.4")
    rect(rack, 5, 18, 55, 3, "wood.3")
    rect(rack, 5, 18, 55, 1, "wood.4")
    rect(rack, 5, 48, 55, 4, "wood.2")
    rect(rack, 5, 48, 55, 1, "wood.4")
    outline(rack)
    compose(c, rack)
    arms = layer(64, 64)
    for x in (13, 22):  # spears
        rect(arms, x, 8, 2, 42, "wood.3")
        for y in range(8, 50):
            arms.set(x, y, "wood.4")
        poly(arms, [(x - 1, 9), (x + 1, 1), (x + 3, 9)], "iron.4")
        arms.set(x + 1, 3, "iron.5")
    for x in (32, 40):  # swords, point down
        rect(arms, x, 12, 3, 4, "wood.2")              # grip
        rect(arms, x - 2, 16, 7, 2, "iron.3")          # guard
        ellipse(arms, x + 1.5, 11, 1.5, 1.5, "prop_gold.4")
        rect(arms, x, 18, 3, 28, "iron.4")
        for y in range(18, 46):
            arms.set(x + 2, y, "iron.2")
            arms.set(x + 1, y, "iron.5" if y % 9 < 5 else "iron.4")
        arms.set(x + 1, 46, "iron.3")
    outline(arms)
    compose(c, arms)
    shield = layer(64, 64)  # a round shield leaning on the right
    blob(shield, 50, 36, 7, 8, "prop_blue", 1, 4)
    outline(shield)
    ellipse(shield, 50, 36, 2, 2, "iron.4")
    shield.set(49, 35, "iron.5")
    for y in range(30, 43):
        if shield.get(50, y) not in (CLEAR, "iron.4", "iron.5"):
            shield.set(50, y, "prop_white.4")
    compose(c, shield)
    return c


# ------------------------------------------------------------------ graveyard

def gravestone(kind: str):
    c = layer(32, 32)
    shadow_ellipse(c, 18, 27, 10, 3)
    mound = layer(32, 32)
    blob(mound, 16, 26, 11, 3.5, "dirt", 1, 4)
    outline(mound)
    compose(c, mound)
    s = layer(32, 32)
    if kind == "round":
        rect(s, 9, 9, 14, 17, "prop_stone.3")
        ellipse(s, 16, 9, 7, 6, "prop_stone.3")
        for y in range(3, 26):
            for x in range(9, 23):
                if s.get(x, y) == "prop_stone.3":
                    if x < 11:
                        s.set(x, y, "prop_stone.4")
                    elif x > 20:
                        s.set(x, y, "prop_stone.2")
        ellipse(s, 15, 7, 4, 2, "prop_stone.4")
        outline(s)
        rect(s, 15, 10, 2, 10, "prop_stone.1")          # carved cross
        rect(s, 12, 13, 8, 2, "prop_stone.1")
        rect(s, 15, 10, 1, 10, "prop_stone.2")
    elif kind == "cross":
        rect(s, 13, 4, 6, 22, "prop_stone.3")
        rect(s, 7, 9, 18, 6, "prop_stone.3")
        for y in range(4, 26):
            s.set(13, y, "prop_stone.4")
        for x in range(7, 25):
            s.set(x, 9, "prop_stone.4")
        for y in range(9, 15):
            s.set(24, y, "prop_stone.2")
        for y in range(15, 26):
            s.set(18, y, "prop_stone.2")
        outline(s)
        ellipse(s, 16, 12, 2.5, 2.5, "prop_stone.2")   # a ring at the crossing
        ellipse(s, 16, 12, 1.2, 1.2, "prop_stone.3")
    else:  # old: tilted, cracked and mossy
        poly(s, [(9, 10), (20, 7), (24, 26), (12, 26)], "prop_stone.3")
        poly(s, [(9, 10), (20, 7), (21, 10), (10, 13)], "prop_stone.4")
        for y in range(8, 26):
            for x in range(9, 25):
                if s.get(x, y) == "prop_stone.3" and x > 20 + (y - 8) // 5:
                    s.set(x, y, "prop_stone.2")
        outline(s)
        line(s, [(17, 9), (15, 14), (18, 18), (16, 22)], "prop_stone.1")  # crack
        for x, y in ((11, 21), (12, 22), (13, 23), (12, 24), (13, 25), (21, 24), (22, 25), (14, 24)):
            s.set(x, y, "moss.3" if False else "leaf.2")
        s.set(11, 20, "leaf.3"); s.set(12, 21, "leaf.3")
    compose(c, s)
    return c


def grave_cross(kind: str):
    c = layer(32, 64)
    if kind == "cross":
        shadow_ellipse(c, 18, 58, 12, 4)
        mound = layer(32, 64)
        blob(mound, 16, 55, 12, 5, "dirt", 0, 3)
        outline(mound)
        compose(c, mound)
        post(c, 13, 10, 54, 6, "wood")
        bar = layer(32, 64)
        rect(bar, 4, 19, 24, 6, "wood.4")
        rect(bar, 4, 19, 24, 2, "wood.5")
        rect(bar, 4, 24, 24, 1, "wood.3")
        outline(bar)
        compose(c, bar)
        cloth = layer(32, 64)  # a plague rag tied to the cross
        line(cloth, [(16, 25), (17, 29), (16, 33)], "prop_white.3")
        line(cloth, [(17, 25), (18, 29), (17, 33)], "prop_white.4")
        outline(cloth, darken=-2)
        compose(c, cloth)
        flowers = layer(32, 64)
        for x, y, r in ((9, 53, "bloom_blue"), (21, 55, "bloom_blue")):
            flowers.set(x, y + 1, "leaf.2")
            flowers.set(x, y, f"{r}.2"); flowers.set(x + 1, y, f"{r}.3")
        compose(c, flowers)
    else:  # a plague barrow: a long mound of earth with stones and a small cross
        shadow_ellipse(c, 18, 56, 14, 6)
        mound = layer(32, 64)
        blob(mound, 16, 42, 13, 16, "dirt", 0, 4)
        rect(mound, 3, 47, 27, 11, CLEAR)
        for y in range(47, 56):
            for x in range(3, 30):
                t = (x + 0.5 - 16) / 13
                if abs(t) <= 1:
                    mound.set(x, y, "dirt.2" if t < -0.3 else "dirt.1" if t < 0.4 else "dirt.0")
        outline(mound)
        compose(c, mound)
        stones = layer(32, 64)
        for x, y in ((9, 40), (20, 36), (14, 46), (24, 47)):
            blob(stones, x, y, 3.0, 2.2, "rock", 0, 3)
        outline(stones)
        compose(c, stones)
        post(c, 14, 6, 32, 5, "wood")
        bar = layer(32, 64)
        rect(bar, 9, 12, 15, 4, "wood.4")
        rect(bar, 9, 12, 15, 1, "wood.5")
        outline(bar)
        compose(c, bar)
        grass = layer(32, 64)
        for x, y in ((5, 52), (26, 50), (8, 44), (23, 40)):
            grass.set(x, y, "grass.4"); grass.set(x + 1, y - 1, "grass.3")
        compose(c, grass)
    return c


# ------------------------------------------------------------------ coast

def boat():
    """A rowing boat pulled up on the beach, bow to the north.

    Seen from above: the lit gunwale all round, the inside of the hull with its
    ribs and seats, and the outer planks showing below the gunwale at the stern.
    """
    c = layer(64, 96)
    shadow_ellipse(c, 36, 82, 20, 9)
    widths = {}
    for y in range(4, 84):
        u = (y - 4) / 79
        if u < 0.5:    # the bow: an ogive, pointed at the top
            half = 17 * math.sin(math.pi / 2 * u / 0.5) ** 0.9
        else:          # towards the flat stern, a little narrower
            half = 17 - (u - 0.5) * 8
        widths[y] = half
    shell = layer(64, 96)  # the outer planks, seen below the gunwale
    for y, half in widths.items():
        for x in range(math.floor(32 - half), math.ceil(32 + half)):
            for dy in range(5):
                t = (x + 0.5 - 32) / max(1.0, half)
                shell.set(x, y + dy, "wood.2" if t < 0.3 else "wood.1")
    for y in range(84, 89):                          # strakes on the transom
        for x in range(18, 47):
            if shell.get(x, y) != CLEAR and (y - 84) % 3 == 2:
                shell.set(x, y, "wood.1")
    outline(shell)
    compose(c, shell)
    hull = layer(64, 96)
    for y, half in widths.items():
        for x in range(math.floor(32 - half), math.ceil(32 + half)):
            hull.set(x, y, "wood.4")
    for y, half in widths.items():
        inner = half - 2.5
        if inner < 1:
            continue
        for x in range(math.floor(32 - inner), math.ceil(32 + inner)):
            t = (x + 0.5 - 32) / inner
            hull.set(x, y, "wood.1" if t < -0.55 else "wood.3" if t < 0.35 else "wood.2")
    for y in range(12, 82, 6):  # ribs across the inside
        for x in range(16, 49):
            if hull.get(x, y) in ("wood.1", "wood.2", "wood.3"):
                hull.set(x, y, "wood.4" if x < 32 else "wood.3")
    for y, half in widths.items():  # the gunwale catches the light on the left
        hull.set(math.floor(32 - half) + 1, y, "wood.5")
    outline(hull)
    compose(c, hull)
    seats = layer(64, 96)
    for y in (30, 52, 72):
        half = widths[y] - 2
        rect(seats, int(32 - half), y, int(2 * half), 4, "wood.4")
        rect(seats, int(32 - half), y, int(2 * half), 1, "wood.5")
        rect(seats, int(32 - half), y + 3, int(2 * half), 1, "wood.2")
    outline(seats)
    compose(c, seats)
    oars = layer(64, 96)
    for x0, x1 in ((25, 29), (39, 35)):  # two oars stowed along the boat
        line(oars, [(x0, 20), (x1, 64)], "wood.4")
        line(oars, [(x0 + 1, 20), (x1 + 1, 64)], "wood.3")
        poly(oars, [(x1 - 1, 62), (x1 + 3, 62), (x1 + 3, 76), (x1 + 1, 78), (x1 - 1, 76)], "wood.4")
    outline(oars)
    compose(c, oars)
    rope = layer(64, 96)
    for x, y in [(32, 4), (31, 2), (29, 1), (27, 1), (26, 3), (25, 5)]:
        rope.set(x, y, "prop_burlap.3")
    compose(c, rope)
    return c


def shipwreck():
    """A plague ship run aground: the hull broken open, ribs showing, a snapped mast."""
    c = layer(128, 96)
    shadow_ellipse(c, 68, 84, 56, 9)
    hull = layer(128, 96)
    # the hull seen from the side, bow to the left, half buried in the sand
    for x in range(6, 124):
        u = (x - 6) / 117
        deck = 44 - 14 * (1 - u) ** 3 - 16 * max(0.0, (u - 0.82) / 0.18) ** 1.5 + 4 * math.sin(math.pi * u)
        keel = 80 - 44 * (1 - u) ** 2.5 - 6 * max(0.0, (u - 0.85) / 0.15)
        for y in range(int(deck), int(keel)):
            v = (y - deck) / max(1, keel - deck)
            lv = 3 if v < 0.3 else 2 if v < 0.7 else 1
            if (y - int(deck)) % 6 == 5:
                lv = max(0, lv - 1)                   # the seams between strakes
            hull.set(x, y, f"wood.{lv}")
        hull.set(x, int(deck), "wood.4")
        hull.set(x, int(deck) + 1, "wood.4" if u > 0.82 else "wood.3")
    # a hole broken in the side: the ribs show against the dark inside
    for y in range(50, 76):
        for x in range(56, 96):
            dx, dy = (x - 76) / 20, (y - 63) / 13
            if dx * dx + dy * dy < 1 - 0.18 * math.sin(x * 1.3 + y * 0.7):
                hull.set(x, y, "wood.0")
    for x in range(60, 94, 6):
        for y in range(50, 76):
            if hull.get(x, y) == "wood.0":
                hull.set(x, y, "wood.3"); hull.set(x + 1, y, "wood.2")
    outline(hull)
    compose(c, hull)
    mast = layer(128, 96)
    line(mast, [(50, 40), (38, 6)], "wood.3")
    line(mast, [(51, 40), (39, 6)], "wood.4")
    line(mast, [(52, 40), (40, 6)], "wood.2")
    for x, y in ((38, 6), (39, 7), (40, 5), (41, 6)):
        mast.set(x, y, "wood.4")                         # splintered top
    outline(mast)
    compose(c, mast)
    sail = layer(128, 96)  # a torn sail hanging from the yard
    line(sail, [(30, 16), (58, 24)], "wood.3")
    poly(sail, [(32, 17), (57, 24), (55, 36), (49, 31), (45, 38), (38, 30), (33, 33)], "prop_white.3")
    for y in range(17, 39):
        for x in range(32, 58):
            if sail.get(x, y) == "prop_white.3" and (x - 32) % 7 < 3:
                sail.set(x, y, "prop_white.2")
    outline(sail)
    compose(c, sail)
    marks = layer(128, 96)  # the red cross the plague ships carried
    for i in range(-3, 4):
        marks.set(100 + i, 58, "prop_red.2"); marks.set(100, 58 + i, "prop_red.2")
    compose(c, marks)
    seaweed = layer(128, 96)
    for x in range(10, 120, 9):
        for k in range(3):
            seaweed.set(x + k % 2, 79 - k, "leaf.1" if k else "leaf.2")
    compose(c, seaweed)
    return c


# ------------------------------------------------------------------ shrines

def shrine_seal():
    """An altar of the Seal: a stone table with a white cloth, a reliquary and candles."""
    c = layer(64, 64)
    rect(c, 10, 50, 52, 9, SHADOW)
    step = layer(64, 64)
    rect(step, 4, 48, 56, 10, "prop_stone.2")
    planks(step, 4, 44, 56, 6, "prop_stone", True, 4, 3, "shrine-step")
    outline(step)
    compose(c, step)
    altar = layer(64, 64)
    rect(altar, 10, 30, 44, 16, "prop_stone.3")
    for y in range(30, 46):
        altar.set(10, y, "prop_stone.4")
        altar.set(53, y, "prop_stone.2")
    rect(altar, 8, 24, 48, 7, "prop_stone.4")
    rect(altar, 8, 24, 48, 1, "prop_stone.5")
    outline(altar)
    compose(c, altar)
    cloth = layer(64, 64)
    rect(cloth, 20, 24, 24, 7, "prop_white.5")
    rect(cloth, 20, 31, 24, 9, "prop_white.4")
    for x in range(20, 44, 4):
        cloth.set(x + 3, 39, CLEAR)
    for y in range(31, 39):
        cloth.set(43, y, "prop_white.3")
    ellipse(cloth, 32, 35, 3, 3, "breach_seal.2")           # the seal, stitched in blue
    ellipse(cloth, 32, 35, 1.6, 1.6, "prop_white.4")
    outline(cloth, darken=-2)
    compose(c, cloth)
    relic = layer(64, 64)  # a gilded reliquary with a little roof
    rect(relic, 26, 13, 12, 11, "prop_gold.3")
    for y in range(13, 24):
        relic.set(26, y, "prop_gold.4"); relic.set(37, y, "prop_gold.2")
    poly(relic, [(24, 14), (32, 7), (40, 14)], "prop_gold.4")
    rect(relic, 30, 16, 4, 5, "breach_seal.3")
    relic.set(32, 4, "prop_gold.5"); relic.set(32, 5, "prop_gold.4"); relic.set(31, 5, "prop_gold.4"); relic.set(33, 5, "prop_gold.4")
    outline(relic)
    compose(c, relic)
    for x, h in ((13, 9), (18, 6), (46, 6), (51, 9)):  # candles
        cand = layer(64, 64)
        rect(cand, x, 24 - h, 3, h, "prop_white.4")
        cand.set(x, 24 - h, "prop_white.5")
        outline(cand, darken=-1)
        compose(c, cand)
        fl = layer(64, 64)
        flame(fl, x + 1.5, 23 - h, 4, 3, x % 4)
        compose(c, fl)
    return c


def shrine_veil():
    """A spirit shrine of the Veil: standing stones, a bowl of purple fire, bones and offerings."""
    c = layer(64, 64)
    shadow_ellipse(c, 34, 54, 27, 6)
    stones = layer(64, 64)
    for x, h, w in ((10, 30, 9), (46, 34, 10)):
        poly(stones, [(x, 54), (x + 1, 54 - h + 4), (x + w // 2, 54 - h), (x + w - 1, 54 - h + 5), (x + w, 54)], "basalt.3" if False else "prop_stone.2")
        for y in range(54 - h, 54):
            for xx in range(x, x + w + 1):
                if stones.get(xx, y) == "prop_stone.2" and xx < x + 3:
                    stones.set(xx, y, "prop_stone.3")
    outline(stones)
    for x, y in ((13, 34), (13, 40), (49, 30), (50, 38)):  # glowing spirit marks
        stones.set(x, y, "breach_veil.4"); stones.set(x + 1, y, "breach_veil.3")
        stones.set(x, y + 1, "breach_veil.3")
    compose(c, stones)
    bowl = layer(64, 64)
    rect(bowl, 26, 44, 12, 9, "prop_stone.2")             # pedestal
    for y in range(44, 53):
        bowl.set(26, y, "prop_stone.3")
    ellipse(bowl, 32, 41, 11, 4, "copper.2")
    ellipse(bowl, 32, 40, 9, 2.5, "copper.1")
    for x in range(22, 42):
        if bowl.get(x, 42) == "copper.2" and x < 30:
            bowl.set(x, 42, "copper.3")
    outline(bowl)
    compose(c, bowl)
    fire = layer(64, 64)
    flame(fire, 32, 40, 14, 12, 0, r="breach_veil")
    flame(fire, 28, 40, 7, 5, 2, r="breach_veil")
    flame(fire, 36.5, 40, 8, 5, 1, r="breach_veil")
    compose(c, fire)
    offerings = layer(64, 64)
    blob(offerings, 19, 52, 3.5, 3, "prop_white", 1, 4)   # a skull
    offerings.set(18, 52, "prop_white.1"); offerings.set(20, 52, "prop_white.1")
    for x in range(40, 47):                               # a long bone
        offerings.set(x, 54, "prop_white.4"); offerings.set(x, 55, "prop_white.2")
    for x, y in ((40, 53), (40, 56), (46, 53), (46, 56)):
        offerings.set(x, y, "prop_white.3")
    for x, y in ((24, 56), (27, 57)):                     # little cups of offerings
        rect(offerings, x, y, 3, 2, "copper.3")
    outline(offerings)
    compose(c, offerings)
    for x, y in ((24, 20), (40, 14), (30, 10), (36, 24)):  # spirit motes
        c.set(x, y, "breach_veil.5"); c.set(x, y + 1, "breach_veil.3")
    return c


# ------------------------------------------------------------------ write

def main() -> None:
    write("prop.bench", [bench()], FOLDER, "bench", tags=["blocks"], collision="rect 6,12,52,10")
    write("prop.table", [table()], FOLDER, "table", tags=["blocks"], collision="rect 5,36,54,16")
    write("prop.chair", [stool()], FOLDER, "chair", tags=["blocks"], collision="circle 16,22,6")
    write("prop.bed", [bed()], FOLDER, "bed", tags=["blocks"], collision="rect 3,10,26,48")
    write("prop.haystack", [haystack()], FOLDER, "haystack", tags=["blocks"], collision="circle 16,21,8")
    write("prop.woodpile", [woodpile()], FOLDER, "woodpile", tags=["blocks"], collision="rect 4,12,54,16")
    write("prop.training_dummy", [training_dummy()], FOLDER, "training_dummy", tags=["blocks"],
          collision="circle 16,59,3")
    write("prop.weapon_rack", [weapon_rack()], FOLDER, "weapon_rack", tags=["blocks"],
          collision="rect 5,48,55,9")
    for kind in ("round", "cross", "old"):
        write(f"prop.gravestone@{kind}", [gravestone(kind)], FOLDER, f"gravestone/{kind}", tags=["blocks"],
              collision="rect 9,20,14,6")
    write("prop.grave_cross@cross", [grave_cross("cross")], FOLDER, "grave_cross/cross", tags=["blocks"],
          collision="circle 16,54,3")
    write("prop.grave_cross@barrow", [grave_cross("barrow")], FOLDER, "grave_cross/barrow", tags=["blocks"],
          collision="rect 4,40,25,16")
    write("prop.boat", [boat()], FOLDER, "boat", tags=["blocks"], collision="rect 16,30,32,56")
    write("prop.shipwreck", [shipwreck()], FOLDER, "shipwreck", tags=["blocks"], collision="rect 8,60,112,22")
    write("prop.shrine_seal", [shrine_seal()], FOLDER, "shrine_seal", tags=["blocks"], collision="rect 6,40,52,17")
    write("prop.shrine_veil", [shrine_veil()], FOLDER, "shrine_veil", tags=["blocks"], collision="rect 10,44,46,12")


if __name__ == "__main__":
    main()
