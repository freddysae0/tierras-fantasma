"""Autotile props (catalog section 3.5): wooden fence, dry stone wall and wooden dock.

    python tools/art/gen_props_autotile.py

Each one has 16 pieces of 32 x 32, chosen by which of the 4 neighbours (north,
east, south, west) is the same prop. The piece name says which sides connect:

    post                     no neighbour: a lone post / block / platform
    end_n end_e end_s end_w  one neighbour: the piece ends here, open to that side
    straight_h straight_v    east + west / north + south
    corner_ne corner_nw      two neighbours at a right angle (corner_ne joins
    corner_se corner_sw      north and east, and so on)
    tee_n tee_e tee_s tee_w  three neighbours: named by the side that is NOT
                             joined (tee_n joins east, south and west)
    cross                    all four

Lookup in code: mask = N + 2*E + 4*S + 8*W (1 = that neighbour is the same
prop) and PIECES[mask] gives the name. Every piece draws the same pattern at
the same place along an edge, so any two pieces that join fit without a seam.

Fence and wall block the way (collision: the post plus one box per joined arm,
so a corner does not block its inner gap). The dock is a walkable overlay
drawn over water: no collision.
"""

from __future__ import annotations

import math

from gen_props_lib import CLEAR, SHADOW, compose, layer, outline, rect, rng_for, write

FOLDER = "props"
S = 32
SIDES = "nesw"
PIECES = {}
for mask in range(16):
    joined = "".join(s for i, s in enumerate(SIDES) if mask & (1 << i))
    if not joined:
        name = "post"
    elif len(joined) == 1:
        name = f"end_{joined}"
    elif joined in ("ew",):
        name = "straight_h"
    elif joined in ("ns",):
        name = "straight_v"
    elif len(joined) == 2:
        name = "corner_" + {"ne": "ne", "nw": "nw", "es": "se", "sw": "sw"}[joined]
    elif len(joined) == 3:
        name = "tee_" + next(s for s in SIDES if s not in joined)
    else:
        name = "cross"
    PIECES[mask] = name


def joined_sides(mask: int) -> set[str]:
    return {s for i, s in enumerate(SIDES) if mask & (1 << i)}


def collision_box(sides: set[str], x0: int, x1: int, y0: int, y1: int) -> str:
    """The centre (x0..x1, y0..y1) plus one box per joined arm reaching its edge."""
    shapes = [(x0, y0, x1 - x0, y1 - y0)]
    if "w" in sides:
        shapes.append((0, y0, x0, y1 - y0))
    if "e" in sides:
        shapes.append((x1, y0, S - x1, y1 - y0))
    if "n" in sides:
        shapes.append((x0, 0, x1 - x0, y0))
    if "s" in sides:
        shapes.append((x0, y1, x1 - x0, S - y1))
    return "; ".join(f"rect {x},{y},{w},{h}" for x, y, w, h in shapes)


# ------------------------------------------------------------------ wooden fence

def fence_wood(sides: set[str]):
    c = layer(S, S)
    px0, px1 = 13, 17            # the post, x 13..17, from y 8 to the ground at y 25
    # shadows on the ground first
    if "w" in sides or "e" in sides:
        a = 0 if "w" in sides else 15
        b = S if "e" in sides else 19
        rect(c, a, 25, b - a, 2, SHADOW)
    if "n" in sides or "s" in sides:
        a = 0 if "n" in sides else 14
        b = S if "s" in sides else 26
        rect(c, 18, a, 2, b - a, SHADOW)
    rect(c, 15, 24, 5, 3, SHADOW)
    f = layer(S, S)
    if "n" in sides or "s" in sides:  # a run going north-south: we see the rails from above
        a = 0 if "n" in sides else 10
        b = S if "s" in sides else 12
        for y in range(a, b):
            f.set(14, y, "wood.4"); f.set(15, y, "wood.3"); f.set(16, y, "wood.2")
            if y % 8 == 3:  # the end of one board and the start of the next
                f.set(15, y, "wood.2")
    for y0, lit in ((11, True), (17, False)):  # two rails running east-west
        a = 0 if "w" in sides else px0
        b = S if "e" in sides else px1 + 1
        if a == px0 and b == px1 + 1:
            continue
        for x in range(a, b):
            f.set(x, y0, "wood.5" if lit else "wood.4")
            f.set(x, y0 + 1, "wood.3" if lit else "wood.2")
            f.set(x, y0 + 2, "wood.1")
    for y in range(8, 26):  # the post
        for x in range(px0, px1 + 1):
            lv = 4 if x == px0 else 2 if x == px1 else 3
            f.set(x, y, f"wood.{lv}")
    for x in range(px0, px1 + 1):
        f.set(x, 8, "wood.5")
    outline(f)
    compose(c, f)
    return c


# ------------------------------------------------------------------ dry stone wall

WALL_H = 7                      # height of the wall's front face


def wall_footprint(sides: set[str]):
    """Ground cells the wall stands on, extended beyond the tile where it continues."""
    cells = set()
    x0, x1, y0, y1 = 9, 23, 17, 28          # the centre block
    for y in range(y0, y1):
        for x in range(x0, x1):
            cells.add((x, y))
    if "w" in sides:
        cells |= {(x, y) for x in range(-4, x0) for y in range(y0, y1)}
    if "e" in sides:
        cells |= {(x, y) for x in range(x1, S + 4) for y in range(y0, y1)}
    if "n" in sides:
        cells |= {(x, y) for x in range(x0, x1) for y in range(-12, y0)}
    if "s" in sides:
        cells |= {(x, y) for x in range(x0, x1) for y in range(y1, S + 12)}
    return cells


def _stone_map() -> list[list[int]]:
    """A 32 x 32 map of dry stones: 0 = joint, 1 = stone, 2 = lit top-left of a stone.

    Courses of uneven height and stones of uneven width, built with a fixed seed;
    it repeats every 32 px, so neighbouring pieces match.
    """
    rng = rng_for("dry-stone")
    grid = [[1] * S for _ in range(S)]
    y = 0
    while y < S:
        h = rng.choice([3, 4, 4, 5]) if S - y > 5 else S - y
        x = rng.randrange(0, 6)
        while x < S + 6:
            w = rng.choice([4, 5, 6, 7, 8])
            for yy in range(y, y + h):
                grid[yy % S][(x + w - 1) % S] = 0        # vertical joint
            grid[(y) % S][(x) % S] = 2                    # a lit corner on each stone
            grid[(y) % S][(x + 1) % S] = 2
            x += w
        for xx in range(S):
            grid[(y + h - 1) % S][xx] = 0                 # horizontal joint
        y += h
    return grid


STONES = _stone_map()


def stone_joint(x: int, y: int) -> bool:
    return STONES[y % S][x % S] == 0


def stone_lit(x: int, y: int) -> bool:
    return STONES[y % S][x % S] == 2


def fence_stone(sides: set[str]):
    c = layer(S, S)
    cells = wall_footprint(sides)
    for (x, y) in cells:  # cast shadow, down and to the right
        for dx, dy in ((2, 1), (3, 2)):
            if (x + dx, y + dy) not in cells:
                c.set(x + dx, y + dy, SHADOW)
    w = layer(S, S)
    for (x, y) in cells:  # front faces: under each ground cell that has no cell below
        if (x, y + 1) not in cells:
            for k in range(WALL_H):
                yy = y - k
                lv = 2 if not stone_joint(x, yy + 3) else 1
                if x % S == 22 and "e" not in sides:
                    lv = 1
                w.set(x, yy, f"prop_stone.{lv}")
    for (x, y) in cells:  # the top, lifted by the wall's height
        yy = y - WALL_H
        lv = 2 if stone_joint(x, y) else 5 if stone_lit(x, y) else 4
        w.set(x, yy, f"prop_stone.{lv}")
    outline(w)
    for (x, y) in cells:  # the north rim of the top catches the light
        if (x, y - 1) not in cells and (x - 1, y) in cells and (x + 1, y) in cells:
            w.set(x, y - WALL_H, "prop_stone.5")
    compose(c, w)
    return c


# ------------------------------------------------------------------ wooden dock

def dock(sides: set[str]):
    """Planks over the water, running north-south. Open sides show a beam;
    the south side shows the front of the deck and two piles going into the water."""
    c = layer(S, S)
    left = 0 if "w" in sides else 3
    right = S if "e" in sides else S - 3
    top = 0 if "n" in sides else 3
    bottom = S if "s" in sides else S - 7
    d = layer(S, S)
    for y in range(top, bottom):
        for x in range(left, right):
            board = x // 5
            gap = x % 5 == 4
            joint = (y + board * 13) % 32 == 0
            lv = 1 if gap or joint else 4 if x % 5 == 0 else 3
            d.set(x, y, f"wood.{lv}")
            if not gap and (y + board * 7) % 32 == 9:
                d.set(x, y, "wood.2")      # a nail line across the board
    if "n" not in sides:
        for x in range(left, right):
            d.set(x, top, "wood.5")
    if "w" not in sides:
        for y in range(top, bottom):
            d.set(left, y, "wood.4"); d.set(left + 1, y, "wood.5")
    if "e" not in sides:
        for y in range(top, bottom):
            d.set(right - 1, y, "wood.1"); d.set(right - 2, y, "wood.2")
    if "s" not in sides:
        for x in range(left, right):  # the front of the deck
            d.set(x, bottom, "wood.3"); d.set(x, bottom + 1, "wood.2"); d.set(x, bottom + 2, "wood.1")
        for px in (left + 2, right - 5):  # piles into the water
            for y in range(bottom + 3, S - 1):
                d.set(px, y, "wood.3"); d.set(px + 1, y, "wood.2"); d.set(px + 2, y, "wood.1")
    if "e" not in sides:  # shadow of the deck on the water, to the right
        for y in range(top + 2, min(S, bottom + 4)):
            for x in range(right, min(S, right + 2)):
                c.set(x, y, SHADOW)
    outline(d)
    compose(c, d)
    return c


# ------------------------------------------------------------------ write

def main() -> None:
    for mask, name in PIECES.items():
        sides = joined_sides(mask)
        write(f"prop.fence_wood@{name}", [fence_wood(sides)], FOLDER, f"fence_wood/{name}", tags=["blocks"],
              collision=collision_box(sides, 13, 18, 20, 26))
        write(f"prop.fence_stone@{name}", [fence_stone(sides)], FOLDER, f"fence_stone/{name}", tags=["blocks"],
              collision=collision_box(sides, 9, 23, 17, 28))
        write(f"prop.dock@{name}", [dock(sides)], FOLDER, f"dock/{name}", kind="tile", tags=["overlay"])


if __name__ == "__main__":
    main()
