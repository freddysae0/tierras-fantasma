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

from gen_props_lib import CLEAR, SHADOW, compose, layer, lit_level, outline, rect, rng_for, write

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
    if "n" in sides or "s" in sides:
        # a run going north-south: the two rails seen from above and a little from
        # the side, as one wide board with a lit top and a shaded side face
        a = 0 if "n" in sides else 10
        b = S if "s" in sides else 12
        for y in range(a, b):
            for x, lv in ((13, 5), (14, 4), (15, 4), (16, 3), (17, 2), (18, 1)):
                f.set(x, y, f"wood.{lv}")
            if y % 16 == 3:  # the end of one board and the start of the next
                for x in range(13, 18):
                    f.set(x, y, "wood.2")
            if y % 16 == 4:
                for x in range(13, 17):
                    f.set(x, y, "wood.5")
    for y0, lit in ((11, True), (17, False)):  # two rails running east-west
        a = 0 if "w" in sides else px0
        b = S if "e" in sides else px1 + 1
        if a == px0 and b == px1 + 1:
            continue
        for x in range(a, b):
            f.set(x, y0, "wood.5" if lit else "wood.4")
            f.set(x, y0 + 1, "wood.3" if lit else "wood.2")
            f.set(x, y0 + 2, "wood.1")
    vertical = "n" in sides or "s" in sides
    p0, p1 = (px0 - 1, px1 + 2) if vertical else (px0, px1)  # in a north-south run the post stands proud
    for y in range(7 if vertical else 8, 26):  # the post
        for x in range(p0, p1 + 1):
            lv = 4 if x == p0 else 2 if x == p1 else 3
            f.set(x, y, f"wood.{lv}")
    for x in range(p0, p1 + 1):  # its cap
        f.set(x, 7 if vertical else 8, "wood.5")
        f.set(x, 8 if vertical else 9, "wood.4" if x < p1 else "wood.3")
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


def _stone_map() -> list[list[tuple[int, float, float]]]:
    """A 32 x 32 map of rounded field stones of mixed sizes, no courses.

    Seeded points with a radius each; a pixel belongs to the nearest stone (distance
    measured in radii, wrapping every 32 px so neighbouring pieces match). Where two
    stones meet, or none reaches, there is a dark joint. Each cell keeps the stone's
    index and the pixel's position on it (-1..1), to shade it like a lit dome.
    """
    rng = rng_for("field-stones")
    stones = []
    tries = 0
    while len(stones) < 16 and tries < 4000:
        tries += 1
        x, y, r = rng.uniform(0, S), rng.uniform(0, S), rng.uniform(3.4, 6.0)
        if all(min(abs(x - a), S - abs(x - a)) ** 2 + min(abs(y - b), S - abs(y - b)) ** 2 > (r + q - 1.6) ** 2
               for a, b, q in stones):
            stones.append((x, y, r))
    grid = []
    for y in range(S):
        row = []
        for x in range(S):
            best = []
            for i, (sx, sy, r) in enumerate(stones):
                dx = (x + 0.5 - sx + S / 2) % S - S / 2
                dy = (y + 0.5 - sy + S / 2) % S - S / 2
                best.append((math.hypot(dx, dy) / r, i, dx / r, dy / r))
            best.sort()
            d1, i, nx, ny = best[0]
            d2 = best[1][0]
            if d1 > 1.0 or d2 - d1 < 0.16:
                row.append((-1, 0.0, 0.0))
            else:
                row.append((i, nx, ny))
        grid.append(row)
    return grid


STONES = _stone_map()


def stone_color(x: int, y: int, lo: int, hi: int) -> str:
    """Joint, moss or a shade of stone at (x, y), repeating every 32 px."""
    i, nx, ny = STONES[y % S][x % S]
    if i < 0:
        return f"prop_stone.{max(0, lo - 1)}"
    if i % 6 == 0 and ny < -0.25 and nx < 0.5:
        return "leaf.3" if ny < -0.55 else "leaf.2"     # moss on the top of a few stones
    return f"prop_stone.{lit_level(nx, ny, lo, hi)}"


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
                w.set(x, yy, stone_color(x, yy + 13, 2, 3))
    for (x, y) in cells:  # the top, lifted by the wall's height
        yy = y - WALL_H
        w.set(x, yy, stone_color(x, y, 3, 5))
    outline(w)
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
