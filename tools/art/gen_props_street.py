"""Street props (catalog section 3.5): lights, fire, signs, the well, the fountain,
the cart, market stalls, chimney smoke and the banners of the colonist kingdoms.

    python tools/art/gen_props_street.py

Writes art/sprites/props/. Animated pieces loop (4 frames at about 6 fps; the
smoke, 6 frames).

The kingdom banners (prop.flag_kingdom) carry the royal arms as they were in
1347, simplified to pixel art:
    castile   Crown of Castile (Alfonso XI): quarterly, gules a castle or /
              argent a lion rampant purpure
    portugal  Afonso IV: argent, five escutcheons azure in cross, each with
              silver bezants, a bordure gules with castles or
    aragon    Crown of Aragon (Pedro IV): or, four pallets gules
    england   Edward III (since 1340): quarterly, France ancient (azure semé
              of lis or) / gules three lions passant guardant or
    france    Philip VI: France ancient, azure semé of fleurs-de-lis or
"""

from __future__ import annotations

import math

from gen_props_lib import (CLEAR, SHADOW, blob, compose, ellipse, flame, layer, line, outline, planks,
                           poly, post, rect, rng_for, shade, shadow_ellipse, smoke_puff, write)

FOLDER = "props"


# ------------------------------------------------------------------ fire and light

def torch(f: int):
    c = layer(32, 64)
    shadow_ellipse(c, 17.5, 61, 4, 1.6)
    post(c, 14, 20, 61, 4, "wood")
    cup = layer(32, 64)
    poly(cup, [(10, 14), (22, 14), (20, 22), (12, 22)], "iron.2")
    rect(cup, 10, 14, 12, 2, "iron.3")
    for y in range(15, 22):
        cup.set(12 + (y - 15) // 4, y, "iron.4")
    rect(cup, 11, 17, 10, 1, "iron.1")
    outline(cup)
    compose(c, cup)
    fl = layer(32, 64)
    flame(fl, 16, 14, 12, 9, f)
    compose(c, fl)
    return c


def campfire(state: str, f: int = 0):
    c = layer(32, 32)
    shadow_ellipse(c, 16.5, 24, 12, 4)
    ring = layer(32, 32)
    for k in range(5):  # a ring of stones, the back half
        a = math.pi * (1.0 + k / 4)
        blob(ring, 16 + 11 * math.cos(a), 21 + 4.5 * math.sin(a), 3.2, 2.6, "rock", 2, 5)
    outline(ring)
    logs = layer(32, 32)
    for (x0, y0, x1, y1) in ((8, 25, 22, 19), (24, 25, 10, 19), (11, 24, 23, 24)):
        line(logs, [(x0, y0), (x1, y1)], "wood.2")
        line(logs, [(x0, y0 - 1), (x1, y1 - 1)], "wood.3")
        line(logs, [(x0, y0 + 1), (x1, y1 + 1)], "wood.1")
    for x, y in ((8, 24), (24, 24)):
        logs.set(x, y, "wood.4")
    if state == "unlit":
        rect(logs, 14, 20, 4, 2, "rock.3")  # cold ash where the fire was
        rect(logs, 15, 20, 2, 1, "rock.4")
    outline(logs)
    compose(c, ring)
    compose(c, logs)
    if state == "lit":
        fl = layer(32, 32)
        flame(fl, 16, 22, 13, 11, f)
        flame(fl, 12, 23, 6, 5, (f + 2) % 4)
        flame(fl, 20.5, 23, 7, 5, (f + 1) % 4)
        compose(c, fl)
        for k in range(2):
            x = 13 + (f * 3 + k * 5) % 8
            y = 6 - (f + k) % 3
            if c.get(x, y) == CLEAR:
                c.set(x, y, "fire.4")
    # front stones go over the logs
    front = layer(32, 32)
    for k in range(4):
        a = math.pi * (0.12 + 0.76 * k / 3)
        blob(front, 16 + 11 * math.cos(a), 22 + 4.5 * math.sin(a), 3.4, 2.6, "rock", 2, 4)
    outline(front)
    compose(c, front)
    c.cells = c.cells[3:] + [[CLEAR] * 32 for _ in range(3)]  # sit it a little higher in the tile
    return c


def lamp_post(f: int):
    c = layer(32, 64)
    shadow_ellipse(c, 17.5, 61, 5, 1.8)
    base = layer(32, 64)
    rect(base, 12, 55, 8, 6, "iron.2")
    rect(base, 12, 55, 8, 1, "iron.3")
    rect(base, 13, 52, 6, 3, "iron.2")
    outline(base)
    compose(c, base)
    post(c, 15, 20, 52, 3, "iron")
    arm = layer(32, 64)
    rect(arm, 11, 18, 10, 2, "iron.2")
    rect(arm, 11, 18, 10, 1, "iron.3")
    outline(arm)
    compose(c, arm)
    lamp = layer(32, 64)
    poly(lamp, [(10, 7), (22, 7), (16, 2)], "iron.2")          # the little roof
    rect(lamp, 11, 7, 10, 10, "iron.1")                          # the cage
    rect(lamp, 12, 8, 8, 8, "fire.4")                            # the glass, lit
    glow = [4, 5, 4, 3][f]
    rect(lamp, 13, 9, 6, 6, f"fire.{glow}")
    rect(lamp, 15, 10, 2, 4 - (f == 3), "fire.5")
    for y in range(8, 16):
        lamp.set(16, y, "iron.1")                                # the frame bar
    rect(lamp, 10, 16, 12, 2, "iron.2")
    lamp.set(16, 1, "iron.3")
    outline(lamp, only={"iron"})
    compose(c, lamp)
    return c


def chimney_smoke(f: int):
    """Soft puffs leave the chimney at the bottom, swell, drift to the right and
    dissolve near the top. Each puff is a few overlapping lumps whose layout turns
    as it rises; everything depends on the height alone, so frame 5 leads into 0."""
    c = layer(32, 64)
    n = 5
    rng = rng_for("smoke-holes")
    holes = [[rng.random() for _ in range(16)] for _ in range(32)]
    for k in reversed(range(n)):
        u = (k + f / 6) / n                       # 0 at the chimney, 1 at the top
        cy = 60 - u * 50
        cx = 13 + 4 * math.sin(u * 2.6) + u * 7
        r = 2.2 + 4.2 * math.sin(math.pi * min(u, 0.8) / 1.6)
        p = layer(32, 64)
        for j in range(4):                        # the lumps of one puff
            a = u * 3.5 + j * 1.9
            lx = cx + r * 0.55 * math.cos(a)
            ly = cy + r * 0.4 * math.sin(a) - (j == 0) * r * 0.3
            lr = r * (0.75 if j else 0.9)
            lo, hi = (3, 5) if u < 0.45 else (2, 5) if u < 0.75 else (2, 4)
            blob(p, lx, ly, lr, lr * 0.85, "rock", lo, hi)
        if u > 0.6:  # dissolving: whole 2 x 2 chunks drop out, more and more
            gone = (u - 0.6) / 0.4
            for y in range(0, 64, 2):
                for x in range(0, 32, 2):
                    if holes[y // 2][x // 2] < gone * 1.1:
                        for dy in range(2):
                            for dx in range(2):
                                p.set(x + dx, y + dy, CLEAR)
        compose(c, p)
    return c


# ------------------------------------------------------------------ signs

def signpost():
    c = layer(32, 64)
    shadow_ellipse(c, 17.5, 61, 4, 1.6)
    post(c, 14, 6, 61, 4, "wood")
    boards = layer(32, 64)
    poly(boards, [(4, 12), (24, 12), (29, 16), (24, 20), (4, 20)], "wood.4")   # pointing east
    poly(boards, [(28, 25), (8, 25), (3, 29), (8, 33), (28, 33)], "wood.3")    # pointing west
    poly(boards, [(6, 39), (25, 39), (29, 43), (25, 47), (6, 47)], "wood.3")
    outline(boards)
    for y, x0, x1 in ((16, 7, 21), (29, 10, 25), (43, 9, 23)):  # carved letters, short marks
        for x in range(x0, x1, 3):
            boards.set(x, y, "wood.1"); boards.set(x + 1, y, "wood.1")
    for y in (13, 26, 40):
        for x in range(6, 24):
            if boards.get(x, y) in ("wood.4", "wood.3"):
                boards.set(x, y, "wood.5")
    compose(c, boards)
    nail = layer(32, 64)
    for y in (16, 29, 43):
        nail.set(15, y, "iron.3")
    compose(c, nail)
    return c


def notice_board():
    c = layer(64, 64)
    rect(c, 10, 57, 48, 4, SHADOW)
    post(c, 8, 14, 60, 4, "wood")
    post(c, 52, 14, 60, 4, "wood")
    board = layer(64, 64)
    planks(board, 6, 16, 52, 30, "wood", horizontal=True, base=2, gap=6, seed="notice")
    outline(board)
    cap = layer(64, 64)  # a little shingled cap keeps the rain off the notices
    planks(cap, 3, 9, 58, 6, "wood", True, 4, 3, "notice-cap")
    rect(cap, 3, 15, 58, 2, "wood.2")
    outline(cap)
    compose(board, cap)
    rect(board, 6, 46, 52, 2, "wood.3")
    outline(board)
    compose(c, board)
    papers = layer(64, 64)
    rng = rng_for("notices")
    for (x, y, w, h) in ((10, 20, 11, 13), (24, 19, 9, 11), (36, 21, 12, 15), (50, 20, 6, 9), (22, 33, 12, 10), (11, 36, 8, 7)):
        rect(papers, x, y, w, h, "prop_white.4")
        rect(papers, x, y, w, 1, "prop_white.5")
        for yy in range(y + 2, y + h - 1, 2):  # lines of writing
            for xx in range(x + 1, x + w - 1 - rng.randrange(0, 3)):
                papers.set(xx, yy, "prop_white.2")
        papers.set(x + w // 2, y, "prop_red.3")  # a red pin
        for yy in range(y, y + h):
            papers.set(x + w - 1, yy, "prop_white.3")
    compose(c, papers)
    return c


def mailbox():
    c = layer(32, 64)
    shadow_ellipse(c, 17.5, 61, 5, 1.8)
    post(c, 14, 28, 61, 4, "wood")
    box = layer(32, 64)
    rect(box, 6, 12, 20, 18, "wood.3")
    poly(box, [(5, 13), (16, 5), (27, 13)], "prop_red.3")       # little roof
    for x in range(6, 26):
        y = 13 - round((10 - abs(x - 16)) * 8 / 10)
        box.set(x, y, "prop_red.4")
    for y in range(13, 30):
        box.set(6, y, "wood.4"); box.set(25, y, "wood.2")
    rect(box, 9, 16, 14, 2, "wood.0")                             # the slot
    rect(box, 9, 18, 14, 1, "wood.4")
    outline(box)
    compose(c, box)
    emblem = layer(32, 64)  # the guild's mark: a sealed letter
    rect(emblem, 11, 21, 10, 7, "prop_white.4")
    line(emblem, [(11, 21), (16, 25), (20, 21)], "prop_white.2")
    emblem.set(16, 25, "prop_red.3"); emblem.set(15, 25, "prop_red.3")
    outline(emblem, darken=-2)
    compose(c, emblem)
    return c


# ------------------------------------------------------------------ well, fountain, cart

def stone_ring(c, cx, cy, rx, ry, height, ramp_name="prop_stone", seed="ring"):
    """A round stone wall seen from above: its top rim and the stones of its front face."""
    rng = rng_for(seed)
    wall = layer(c.width, c.height)
    for y in range(int(cy - ry) - 1, int(cy + ry + height) + 2):
        for x in range(int(cx - rx) - 1, int(cx + rx) + 2):
            u = (x + 0.5 - cx) / rx
            if abs(u) > 1:
                continue
            top_y = cy - ry * math.sqrt(1 - u * u)
            bottom_y = cy + ry * math.sqrt(1 - u * u)
            if top_y <= y + 0.5 <= bottom_y + height:
                wall.set(x, y, f"{ramp_name}.3")
    # front face: courses of stones, lit on the left
    for x in range(int(cx - rx), int(cx + rx) + 1):
        u = (x + 0.5 - cx) / rx
        if abs(u) > 1:
            continue
        bottom_y = cy + ry * math.sqrt(1 - u * u)
        lv = 3 if u < -0.3 else 2 if u < 0.5 else 1
        for y in range(int(bottom_y) + 1, int(bottom_y + height) + 1):
            row = int(y - bottom_y)
            joint = (x + (row // 4) * 3) % 6 == 0 or row % 4 == 0
            wall.set(x, y, f"{ramp_name}.{max(0, lv - 1) if joint else lv}")
    outline(wall)
    return wall


def well():
    c = layer(64, 64)
    shadow_ellipse(c, 34, 57, 24, 5)
    # back posts behind the ring
    post(c, 11, 8, 40, 4, "wood")
    post(c, 49, 8, 40, 4, "wood")
    ring = stone_ring(c, 32, 38, 21, 8, 12, seed="well")
    ellipse(ring, 32, 38, 17, 5.5, "prop_stone.4")   # the lit rim
    ellipse(ring, 32, 38.5, 14.5, 4.2, "water.1")    # the dark water deep inside
    ellipse(ring, 32, 39.5, 10, 2.4, "water.2")
    for x in range(22, 28):
        ring.set(x, 39, "water.2")
    compose(c, ring)
    roof = layer(64, 64)
    poly(roof, [(3, 13), (32, 1), (61, 13), (57, 16), (7, 16)], "prop_straw.3")
    for y in range(1, 17):
        for x in range(3, 62):
            if roof.get(x, y) == "prop_straw.3":      # thatch: lit ridge, combed strands
                lv = 3 if (x * 3 + y) % 7 else 2
                if y <= 2 + abs(x - 32) * 12 // 29 + 1:
                    lv = 5 if x < 32 else 4
                elif y >= 14:
                    lv = 2
                roof.set(x, y, f"prop_straw.{lv}")
    outline(roof)
    compose(c, roof)
    winch = layer(64, 64)
    rect(winch, 12, 18, 40, 3, "wood.3")
    rect(winch, 12, 18, 40, 1, "wood.4")
    outline(winch)
    for y in range(21, 30):
        winch.set(32, y, "prop_burlap.2")                  # rope down to the bucket
    compose(c, winch)
    bucket = layer(64, 64)
    rect(bucket, 29, 29, 7, 6, "wood.3")
    rect(bucket, 29, 29, 7, 1, "wood.4")
    rect(bucket, 29, 31, 7, 1, "iron.2")
    outline(bucket)
    compose(c, bucket)
    return c


def fountain(f: int):
    c = layer(64, 64)
    shadow_ellipse(c, 34, 56, 27, 6)
    basin = stone_ring(c, 32, 40, 27, 10, 8, seed="fountain")
    ellipse(basin, 32, 40, 24, 8, "prop_stone.4")
    ellipse(basin, 32, 40.5, 21, 6.5, "water.2")
    ellipse(basin, 32, 41, 17, 4.5, "water.3")
    rng = rng_for("fountain-ripples")
    for k in range(5):  # ripples where the water falls, moving outwards
        rr = 4 + ((k * 4 + int(f * 3.5)) % 14)  # 4 frames move a ripple 14 px: the loop closes
        a = rng.uniform(0, 2 * math.pi)
        for i in range(4):
            x = int(32 + rr * math.cos(a + i * 0.15))
            y = int(41 + rr * 0.32 * math.sin(a + i * 0.15))
            if basin.get(x, y) in ("water.2", "water.3"):
                basin.set(x, y, "water.5" if i in (1, 2) else "water.4")
    compose(c, basin)
    col = layer(64, 64)
    rect(col, 29, 18, 7, 24, "prop_stone.3")
    for y in range(18, 42):
        col.set(29, y, "prop_stone.4"); col.set(30, y, "prop_stone.4")
        col.set(35, y, "prop_stone.2")
    ellipse(col, 32.5, 18, 8, 3, "prop_stone.4")       # the top bowl
    ellipse(col, 32.5, 17.5, 6, 1.8, "water.3")
    outline(col)
    compose(c, col)
    water = layer(64, 64)
    for side in (-1, 1):  # two arcs of water falling from the bowl
        for i in range(16):
            x = 32.5 + side * (5 + i * 0.75)
            y = 17 + (i * i) * 0.09 + i * 0.6
            lv = 5 if (i + f * 2 * (1 if side > 0 else 1)) % 4 == 0 else 4
            water.set(int(x), int(y), f"water.{lv}")
            water.set(int(x), int(y) + 1, "water.3")
    for k in range(3):  # the jet at the top
        y = 9 + k * 2 + (f % 2)
        water.set(32, y, "water.5"); water.set(33, y, "water.4")
    water.set(32, 7 + f % 2, "water.5")
    compose(c, water)
    return c


def wheel(c, cx, cy, r, spokes=6, ramp_name="wood"):
    w = layer(c.width, c.height)
    ellipse(w, cx, cy, r, r, f"{ramp_name}.2")
    ellipse(w, cx, cy, r - 2, r - 2, CLEAR)
    for k in range(spokes):
        a = math.pi * k / (spokes / 2)
        line(w, [(round(cx - 0.5), round(cy - 0.5)), (round(cx - 0.5 + (r - 1.5) * math.cos(a)), round(cy - 0.5 + (r - 1.5) * math.sin(a)))], f"{ramp_name}.3")
    ellipse(w, cx, cy, 1.6, 1.6, "iron.3")
    for x in range(int(cx - r), int(cx + r) + 1):  # lit upper rim
        for y in range(int(cy - r), int(cy)):
            if w.get(x, y) == f"{ramp_name}.2" and x < cx + 2:
                w.set(x, y, f"{ramp_name}.4")
    outline(w)
    compose(c, w)


def cart():
    c = layer(64, 64)
    shadow_ellipse(c, 34, 54, 26, 5)
    body = layer(64, 64)
    # the bed of the cart: a box open at the top, loaded with sacks
    rect(body, 8, 20, 42, 6, "wood.2")        # inside back wall
    planks(body, 8, 26, 42, 10, "wood", True, 2, 5, "cart-floor")
    rect(body, 8, 36, 42, 12, "wood.3")       # front side board
    for x in range(8, 50):
        body.set(x, 36, "wood.5"); body.set(x, 37, "wood.4")
    for y in (41, 45):
        for x in range(9, 49):
            if (x + y) % 13:
                body.set(x, y, "wood.2")
    rect(body, 7, 20, 2, 28, "wood.3")
    rect(body, 49, 20, 2, 28, "wood.2")
    outline(body)
    compose(c, body)
    load = layer(64, 64)
    blob(load, 18, 29, 7, 6, "prop_burlap", 1, 5)
    blob(load, 30, 28, 7, 6.5, "prop_burlap", 1, 5)
    blob(load, 40, 30, 6, 5, "prop_straw", 1, 5)
    outline(load)
    compose(c, load)
    front = layer(64, 64)
    rect(front, 8, 36, 42, 12, "wood.3")
    for x in range(8, 50):
        front.set(x, 36, "wood.5"); front.set(x, 37, "wood.4")
    for y in (41, 45):
        for x in range(9, 49):
            if (x + y) % 13:
                front.set(x, y, "wood.2")
    outline(front)
    compose(c, front)
    handles = layer(64, 64)
    for y in (38, 44):
        rect(handles, 50, y, 12, 2, "wood.3")
        rect(handles, 50, y, 12, 1, "wood.4")
    outline(handles)
    compose(c, handles)
    wheel(c, 18, 48, 9)
    wheel(c, 40, 48, 9)
    return c


# ------------------------------------------------------------------ market stall

def market_stall():
    c = layer(96, 64)
    rect(c, 10, 52, 82, 9, SHADOW)
    for x in (8, 84):  # back posts
        post(c, x, 10, 50, 3, "wood")
    counter = layer(96, 64)
    planks(counter, 6, 34, 84, 10, "wood", True, 3, 5, "stall-top")
    rect(counter, 6, 44, 84, 13, "wood.2")
    for x in range(6, 90):
        counter.set(x, 44, "wood.4")
    for x in range(10, 90, 12):
        for y in range(46, 57):
            counter.set(x, y, "wood.1")
    outline(counter)
    compose(c, counter)
    goods = layer(96, 64)
    for i, (x, r) in enumerate(((16, "leaf"), (28, "flower"), (40, "bloom_yellow"), (54, "leaf"), (66, "flower"), (78, "bloom_yellow"))):
        # baskets of produce: cabbages, apples, pears
        ellipse(goods, x, 39, 5, 2.5, "prop_straw.2")
        for k, (dx, dy) in enumerate(((-2, -1), (1, -1), (-0.5, -2.5), (2.5, 0))):
            hi = 4 if r != "bloom_yellow" else 3
            blob(goods, x + dx, 37 + dy, 1.8, 1.6, r, 1, hi)
    outline(goods, only={"prop_straw"})
    compose(c, goods)
    for x in (6, 87):  # front posts
        post(c, x, 10, 58, 3, "wood")
    awning = layer(96, 64)
    poly(awning, [(2, 14), (12, 3), (84, 3), (94, 14)], "prop_red.3")
    for y in range(3, 15):
        for x in range(2, 95):
            if awning.get(x, y) != CLEAR:
                stripe = ((x - 2) // 8) % 2
                lv = (4 if y < 7 else 3) if stripe == 0 else (5 if y < 7 else 4)
                awning.set(x, y, f"prop_red.{lv}" if stripe == 0 else f"prop_white.{lv}")
    for x in range(2, 95):  # scalloped hem
        depth = 2 if (x - 2) % 8 in (2, 3, 4, 5) else 1
        for y in range(15, 15 + depth):
            stripe = ((x - 2) // 8) % 2
            awning.set(x, y, "prop_red.2" if stripe == 0 else "prop_white.2")
    outline(awning)
    compose(c, awning)
    return c


# ------------------------------------------------------------------ kingdom banners

def lion_rampant(c, x, y, tint, tongue="prop_red.3"):
    """A tiny lion rampant (facing left, as heraldry demands): 7 x 9 px."""
    glyph = [
        "..xx...",
        ".xxxx..",
        "xx.xx..",
        "...xxx.",
        "..xxxxx",
        "x.xxx.x",
        ".xxxx..",
        "..x.x..",
        ".xx.xx.",
    ]
    c.stamp(x, y, glyph, {"x": tint})
    c.set(x + 1, y + 2, tongue)


def lion_passant(c, x, y, tint):
    """Lion passant guardant: walking, head to the viewer: 8 x 4 px."""
    glyph = [
        "xx.....x",
        "xxxxxxx.",
        ".xxxxxx.",
        ".x.x.x.x",
    ]
    c.stamp(x, y, glyph, {"x": tint})


def castle(c, x, y, tint, door):
    """A castle of three towers, 7 x 7 px."""
    glyph = [
        "x.x.x.x",
        "xxx.xxx",
        "xxxxxxx",
        ".xxxxx.",
        ".xxdxx.",
        ".xxdxx.",
        "xxxxxxx",
    ]
    c.stamp(x, y, glyph, {"x": tint, "d": door})


def lis(c, x, y, tint):
    """A fleur-de-lis, 3 x 4 px."""
    c.stamp(x, y, [".x.", "xxx", ".x.", "x.x"], {"x": tint})


def flag(kingdom: str):
    c = layer(32, 64)
    shadow_ellipse(c, 7.5, 61, 4, 1.6)
    post(c, 5, 4, 61, 3, "wood")
    top = layer(32, 64)
    ellipse(top, 6.5, 3, 2.5, 2.5, "prop_gold.4")
    top.set(5, 2, "prop_gold.5")
    rect(top, 5, 7, 24, 2, "wood.3")  # crossbar
    outline(top)
    compose(c, top)
    x0, y0, w, h = 8, 9, 20, 30
    b = layer(32, 64)
    if kingdom == "castile":
        for qy in range(2):
            for qx in range(2):
                gules = (qx + qy) % 2 == 0
                rect(b, x0 + qx * 10, y0 + qy * 15, 10, 15, "prop_red.3" if gules else "prop_white.4")
                if gules:
                    castle(b, x0 + qx * 10 + 1, y0 + qy * 15 + 4, "prop_gold.4", "prop_blue.2")
                else:
                    lion_rampant(b, x0 + qx * 10 + 1, y0 + qy * 15 + 3, "veil.2")
    elif kingdom == "portugal":
        rect(b, x0, y0, w, h, "prop_red.3")
        rect(b, x0 + 3, y0 + 3, w - 6, h - 6, "prop_white.4")
        for yy in range(y0, y0 + h, 5):  # castles on the bordure
            for xx in (x0, x0 + w - 3):
                b.stamp(xx, yy + 1, ["x.x", "xxx", "xxx"], {"x": "prop_gold.4"})
        for xx in range(x0 + 4, x0 + w - 4, 5):
            b.stamp(xx, y0, ["x.x", "xxx", "..."], {"x": "prop_gold.4"})
        cx, cy = x0 + 10, y0 + 15
        for dx, dy in ((0, -7), (-5, 0), (0, 0), (5, 0), (0, 7)):  # five escutcheons in cross
            b.stamp(cx + dx - 2, cy + dy - 3, ["xxxx", "xwxx", "xxwx", "xwxx", ".xx."],
                    {"x": "prop_blue.2", "w": "prop_white.5"})
    elif kingdom == "aragon":
        rect(b, x0, y0, w, h, "prop_gold.4")
        for k in range(4):  # four pallets gules
            rect(b, x0 + 2 + k * 5, y0, 2, h, "prop_red.3")
    elif kingdom == "england":
        for qy in range(2):
            for qx in range(2):
                france = (qx + qy) % 2 == 0
                qx0, qy0 = x0 + qx * 10, y0 + qy * 15
                rect(b, qx0, qy0, 10, 15, "prop_blue.3" if france else "prop_red.3")
                if france:
                    for k, (dx, dy) in enumerate(((1, 1), (6, 1), (3, 6), (1, 10), (6, 10))):
                        lis(b, qx0 + dx, qy0 + dy, "prop_gold.4")
                else:
                    for k in range(3):
                        lion_passant(b, qx0 + 1, qy0 + 1 + k * 5, "prop_gold.4")
    elif kingdom == "france":
        rect(b, x0, y0, w, h, "prop_blue.3")
        for row, yy in enumerate(range(y0 + 1, y0 + h - 3, 6)):
            for xx in range(x0 + (1 if row % 2 == 0 else 4), x0 + w - 2, 6):
                lis(b, xx, yy, "prop_gold.4")
    # the cloth hangs: lit along the crossbar, a fold in shadow, a fringe at the bottom
    for x in range(x0, x0 + w):
        name = b.get(x, y0)
        if name and name != CLEAR:
            b.set(x, y0, shade(name, 1))
    for y in range(y0, y0 + h):
        for x in (x0 + 13, x0 + 14):
            name = b.get(x, y)
            if name and name != CLEAR and (x == x0 + 14 or y % 3 == 0):
                b.set(x, y, shade(name, -1))
    for x in range(x0, x0 + w):
        b.set(x, y0 + h, "prop_gold.3" if x % 2 == 0 else "prop_gold.2")
    outline(b, darken=-2)
    compose(c, b)
    return c


# ------------------------------------------------------------------ write

def main() -> None:
    write("prop.torch", [torch(f) for f in range(4)], FOLDER, "torch", tags=["blocks"], collision="circle 16,60,2")
    write("prop.campfire@lit", [campfire("lit", f) for f in range(4)], FOLDER, "campfire/lit",
          tags=["blocks"], collision="circle 16,19,7")
    write("prop.campfire@unlit", [campfire("unlit")], FOLDER, "campfire/unlit",
          tags=["blocks"], collision="circle 16,19,7")
    write("prop.lamp_post", [lamp_post(f) for f in range(4)], FOLDER, "lamp_post", tags=["blocks"],
          collision="rect 12,56,8,5")
    write("prop.chimney_smoke", [chimney_smoke(f) for f in range(6)], FOLDER, "chimney_smoke", kind="fx")
    write("prop.signpost", [signpost()], FOLDER, "signpost", tags=["blocks"], collision="circle 16,60,2")
    write("prop.notice_board", [notice_board()], FOLDER, "notice_board", tags=["blocks"],
          collision="rect 8,56,48,5")
    write("prop.mailbox", [mailbox()], FOLDER, "mailbox", tags=["blocks"], collision="circle 16,60,2")
    write("prop.well", [well()], FOLDER, "well", tags=["blocks"], collision="rect 11,36,42,16")
    write("prop.fountain", [fountain(f) for f in range(4)], FOLDER, "fountain", tags=["blocks"],
          collision="rect 5,36,54,16")
    write("prop.cart", [cart()], FOLDER, "cart", tags=["blocks"], collision="rect 7,40,46,16")
    write("prop.market_stall", [market_stall()], FOLDER, "market_stall", tags=["blocks"],
          collision="rect 6,44,84,14",
          variants={"blue": {"prop_red": "prop_blue"}, "green": {"prop_red": "prop_green"}})
    for kingdom in ("castile", "portugal", "aragon", "england", "france"):
        write(f"prop.flag_kingdom@{kingdom}", [flag(kingdom)], FOLDER, f"flag_kingdom/{kingdom}",
              tags=["blocks"], collision="circle 6,60,2")


if __name__ == "__main__":
    main()
