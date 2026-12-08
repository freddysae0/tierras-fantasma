"""Village props (catalog section 3.5): containers, furniture and street pieces.

    python tools/art/gen_props_village.py

Writes art/sprites/props/<name>.sprite (several pieces per id go in a folder).
Everything that blocks the way has the tag "blocks" and a collision shape at
its base (the foot of the barrel, the stones of the well), never the top.
"""

from __future__ import annotations

import math

from gen_props_lib import (CLEAR, SHADOW, blob, compose, cylinder_level, ellipse, layer, line, mirror,
                           outline, poly, rect, rng_for, shade, shadow_ellipse, write)

FOLDER = "props"


# ------------------------------------------------------------------ barrel

def hoop(c, cx, y, rx, ry, name, thick=2):
    """A band around a vertical cylinder: it dips at the front (we see it from above)."""
    for x in range(int(cx - rx), int(cx + rx) + 1):
        t = (x + 0.5 - cx) / rx
        if abs(t) > 1:
            continue
        dy = round(ry * math.sqrt(1 - t * t))
        for k in range(thick):
            c.set(x, y + dy + k, shade(name, 1) if k == 0 and abs(t) < 0.55 and x < cx else name)


def barrel_body(w=32, h=32, x0=5, bw=22, ytop=8, ybot=29, wood="wood"):
    """Staves of a barrel: a cylinder that bulges a little in the middle."""
    c = layer(w, h)
    cx = x0 + bw / 2
    for y in range(ytop, ybot + 1):
        t = (y - ytop) / (ybot - ytop)
        bulge = round(1.2 * math.sin(math.pi * t))
        left, right = x0 + 1 - bulge, x0 + bw - 2 + bulge
        for x in range(left, right + 1):
            lv = cylinder_level(x, left, right - left + 1, [1, 2, 3, 4, 3, 3, 2, 2, 1])
            stave = (x - x0) % 5 == 0 and lv < 4
            c.set(x, y, f"{wood}.{max(1, lv - 1) if stave else lv}")
    # the bottom rim curves down at the front
    ellipse(c, cx, ybot - 1, bw / 2 - 1, 2.5, CLEAR)  # placeholder cleared below
    for x in range(x0, x0 + bw):
        t = (x + 0.5 - cx) / (bw / 2 - 1)
        if abs(t) <= 1:
            dy = round(2 * math.sqrt(1 - t * t))
            for yy in range(ybot - 3, ybot - 2 + dy + 1):
                if c.get(x, yy) == CLEAR:
                    lv = cylinder_level(x, x0, bw, [1, 2, 3, 4, 3, 3, 2, 2, 1])
                    c.set(x, yy, f"{wood}.{lv}")
    for x in range(c.width):  # nothing below the rim
        t = (x + 0.5 - cx) / (bw / 2 - 1)
        limit = ybot - 2 + (round(2 * math.sqrt(1 - t * t)) if abs(t) <= 1 else 0)
        for yy in range(limit + 1, h):
            c.set(x, yy, CLEAR)
    return c, cx


def barrel(state: str) -> Canvas:
    c = layer(32, 32)
    shadow_ellipse(c, 18.5, 28.5, 11, 3.5)
    body, cx = barrel_body()
    for y in (12, 21):
        hoop(body, cx, y, 10.5, 2.5, "iron.1")
    hoop(body, cx, 26, 10.5, 2.0, "iron.1")
    outline(body)
    compose(c, body)
    lid = layer(32, 32)
    ellipse(lid, cx, 8.5, 10, 4.5, "wood.3")
    outline(lid)
    if state == "closed":
        ellipse(lid, cx, 8.5, 8, 3.2, "wood.4")
        for y, x0, x1 in ((6, 11, 17), (8, 9, 14), (8, 18, 22), (10, 12, 19)):
            for x in range(x0, x1):
                lid.set(x, y, "wood.3")
        for x in range(11, 15):
            lid.set(x, 7, "wood.5")
    else:
        ellipse(lid, cx, 8.5, 8, 3.2, "wood.1")
        blob(lid, cx, 9.0, 7.5, 2.8, "prop_straw", 2, 5)  # full of grain
        for x, y in ((12, 8), (17, 9), (20, 8), (14, 10)):
            lid.set(x, y, "prop_straw.2")
        for x in range(int(cx - 8), int(cx + 8)):
            if lid.get(x, 5) == "wood.1":
                lid.set(x, 5, "wood.0")
    compose(c, lid)
    return c


# ------------------------------------------------------------------ crate

def box(c, x, y, w, d, h, wood="wood", braces="diag"):
    """A wooden box seen from above-front: top face (depth d) and front face (height h)."""
    b = layer(c.width, c.height)
    rect(b, x, y, w, d, f"{wood}.4")
    for yy in range(y + 2, y + d, 3):  # planks of the lid, with short gaps (not long lines)
        for xx in range(x + 1, x + w - 1):
            if (xx - x + yy) % 9 != 0:
                b.set(xx, yy, f"{wood}.3")
    rect(b, x, y + d, w, h, f"{wood}.3")
    for yy in range(y + d, y + d + h):  # frame of the front face
        b.set(x + 1, yy, f"{wood}.2"); b.set(x + w - 2, yy, f"{wood}.1")
    for xx in range(x, x + w):
        b.set(xx, y + d, f"{wood}.5" if xx < x + w - 2 else f"{wood}.4")  # lit front edge
        b.set(xx, y + d + 1, f"{wood}.2")
        b.set(xx, y + d + h - 2, f"{wood}.2")
    inner_w, inner_h = w - 4, h - 4
    if braces in ("diag", "x"):
        diagonals = [False, True] if braces == "x" else [False]
        for flip in diagonals:
            for i in range(inner_w):
                j = inner_w - 1 - i if flip else i
                yy = y + d + 2 + round(j * (inner_h - 3) / (inner_w - 1))
                b.set(x + 2 + i, yy, f"{wood}.4")
                b.set(x + 2 + i, yy + 1, f"{wood}.4")
                b.set(x + 2 + i, yy + 2, f"{wood}.1")
    else:  # horizontal planks with a gap
        for yy in range(y + d + 4, y + d + h - 2, 4):
            for xx in range(x + 2, x + w - 2):
                b.set(xx, yy, f"{wood}.2")
    outline(b)
    for xx in (x + 2, x + w - 3):  # nails at the corners of the lid
        b.set(xx, y + 1, "iron.3")
    compose(c, b)


def crate(seed: str) -> Canvas:
    c = layer(32, 32)
    if seed == "a":
        rect(c, 7, 17, 24, 13, SHADOW)
        box(c, 4, 7, 24, 8, 15, braces="diag")
    else:
        rect(c, 9, 19, 20, 11, SHADOW)
        box(c, 6, 9, 20, 7, 13, braces="x")
    return c


# ------------------------------------------------------------------ sack

def sack_shape(c, cx, ybot, w, h, tied=True, lying=False):
    s = layer(c.width, c.height)
    if lying:
        blob(s, cx, ybot - h / 2, w / 2, h / 2, "prop_burlap", 2, 5)
        for i in range(3):  # the tied end, to the right
            s.set(int(cx + w / 2) + i - 1, int(ybot - h / 2) - 1 + i % 2, "prop_burlap.3")
        outline(s)
        compose(c, s)
        return
    body_top = ybot - h + 5
    bh = (h - 5) / 2 + 0.5
    blob(s, cx, ybot - bh, w / 2, bh, "prop_burlap", 1, 5)
    if tied:  # neck and the folded mouth above it
        rect(s, int(cx) - 2, body_top - 2, 4, 3, "prop_burlap.3")
        poly(s, [(cx - 5, body_top - 6), (cx + 5, body_top - 6), (cx + 2, body_top - 2), (cx - 2, body_top - 2)], "prop_burlap.4")
        for x in range(int(cx) - 4, int(cx) + 4):
            s.set(x, body_top - 6, "prop_burlap.5" if x < cx else "prop_burlap.3")
        for x in range(int(cx) - 2, int(cx) + 3):
            s.set(x, body_top - 1, "dirt.1")  # the rope
            s.set(x, body_top, "prop_burlap.2")
    # folds: short creases from the neck, darker under the lit side
    for i in range(5):
        s.set(int(cx + 2 + i // 2), body_top + 2 + i, "prop_burlap.2")
    for i in range(3):
        s.set(int(cx - 3 - i // 2), body_top + 2 + i, "prop_burlap.3")
    outline(s)
    compose(c, s)


def sack(seed: str) -> Canvas:
    c = layer(32, 32)
    if seed == "a":
        shadow_ellipse(c, 18, 28.5, 10, 3)
        sack_shape(c, 15.5, 29, 18, 24)
    else:
        shadow_ellipse(c, 17, 28.5, 14, 3)
        sack_shape(c, 11.5, 25, 14, 20)
        sack_shape(c, 21.5, 26, 14, 21)
        sack_shape(c, 15, 30, 20, 9, lying=True)
    return c


# ------------------------------------------------------------------ chest

def chest(state: str) -> Canvas:
    c = layer(32, 32)
    shadow_ellipse(c, 17.5, 27.5, 13, 3)
    for xx in range(7, 30):
        for yy in range(24, 29):
            if c.get(xx, yy) == CLEAR:
                c.set(xx, yy, SHADOW)
    body = layer(32, 32)
    x, w = 5, 22
    if state == "closed":
        # lid: a low barrel vault, lit at the top
        rect(body, x, 9, w, 7, "wood.3")
        for yy, lv in ((9, 4), (10, 5), (11, 4), (12, 4), (13, 3), (14, 3), (15, 2)):
            for xx in range(x, x + w):
                body.set(xx, yy, f"wood.{lv}")
        body.set(x, 9, CLEAR); body.set(x + w - 1, 9, CLEAR)
        rect(body, x, 16, w, 10, "wood.2")
        for xx in range(x, x + w):
            body.set(xx, 16, "wood.1")
            body.set(xx, 17, "wood.3")
        for yy in range(19, 25, 3):
            for xx in range(x + 1, x + w - 1):
                if (xx + yy) % 11:
                    body.set(xx, yy, "wood.1")
        for bx in (x + 3, x + w - 5):  # iron straps over lid and body
            for yy in range(9, 26):
                body.set(bx, yy, "iron.3" if yy < 13 else "iron.2")
                body.set(bx + 1, yy, "iron.1")
        outline(body)
        compose(c, body)
        lock = layer(32, 32)
        rect(lock, 14, 15, 4, 5, "prop_gold.3")
        lock.set(14, 15, "prop_gold.4"); lock.set(15, 15, "prop_gold.5")
        lock.set(15, 17, "prop_gold.1"); lock.set(15, 18, "prop_gold.1")
        compose(c, lock)
    else:
        # lid swung back: we see its inside, standing up behind the box
        rect(body, x, 3, w, 9, "wood.2")
        for yy in range(4, 11, 3):
            for xx in range(x + 1, x + w - 1):
                body.set(xx, yy, "wood.1")
        for bx in (x + 3, x + w - 5):
            for yy in range(3, 12):
                body.set(bx, yy, "iron.2")
        rect(body, x, 12, w, 6, "wood.1")  # the open mouth, dark inside
        rect(body, x + 2, 13, w - 4, 4, "wood.0")
        for gx, gy in ((9, 14), (12, 13), (15, 14), (18, 13), (21, 14), (11, 15), (17, 15), (14, 15), (20, 15)):
            body.set(gx, gy, "prop_gold.3"); body.set(gx + 1, gy, "prop_gold.4")
        body.set(13, 13, "prop_gold.5"); body.set(19, 14, "prop_gold.5")
        rect(body, x, 18, w, 8, "wood.2")
        for xx in range(x, x + w):
            body.set(xx, 18, "wood.4")
            body.set(xx, 19, "wood.3")
        for yy in (21, 24):
            for xx in range(x + 1, x + w - 1):
                if (xx + yy) % 11:
                    body.set(xx, yy, "wood.1")
        for bx in (x + 3, x + w - 5):
            for yy in range(18, 26):
                body.set(bx, yy, "iron.2")
                body.set(bx + 1, yy, "iron.1")
        outline(body)
        compose(c, body)
    return c


# ------------------------------------------------------------------ write

def main() -> None:
    for state in ("closed", "open"):
        write(f"prop.barrel@{state}", [barrel(state)], FOLDER, f"barrel/{state}",
              tags=["blocks"], collision="circle 16,25,6")
        write(f"prop.chest@{state}", [chest(state)], FOLDER, f"chest/{state}",
              tags=["blocks"], collision="rect 5,18,22,8")
    for seed in ("a", "b"):
        write(f"prop.crate@{seed}", [crate(seed)], FOLDER, f"crate/{seed}",
              tags=["blocks"], collision="rect 5,16,22,12" if seed == "a" else "rect 7,17,18,10")
        write(f"prop.sack@{seed}", [sack(seed)], FOLDER, f"sack/{seed}",
              tags=["blocks"], collision="circle 16,24,6" if seed == "a" else "rect 5,20,22,9")


if __name__ == "__main__":
    main()
