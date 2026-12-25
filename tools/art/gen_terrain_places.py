"""Generator of the terrains of towns and dungeons (catalog section 1.5).

    python tools/art/gen_terrain_places.py     # then gen_transitions.py for their edges

FLOORS (terrain.deck, flesh, parchment, ink, acid, bone, brass, marble,
carpet and void): seamless 128 x 128 textures, like the rest (gen_terrain.py).

WALLS (terrain.wall_*). Terrain lives on the corners of the tiles, and a wall
one corner thick blocks the two tiles that touch it. So a wall is drawn over
the ground, around its corners, with height:

    cap    the top you would see from above: 13 px at each side of the line and
           from 13 px above it to 2 px below
    face   the front, 26 px under the cap, wherever nothing of the wall follows

It never reaches the tiles you can stand on, so it needs no sorting with the
characters. terrain.wall_<x> is the cap when the four corners are wall, and
terrain.w.wall_<x>@<mask> (TL + 2·TR + 4·BL + 8·BR, 1 to 14) the wall over a
transparent ground, both as 4 x 4 tiles.
"""

from __future__ import annotations

import math
from functools import lru_cache

from canvas import Canvas, scatter
from gen_terrain import OUT, SIZE, animated_liquid, planks, rng_for, soft_patches, texture, voronoi
from sprite import REPO, from_pixels

TILE = 32
HALF = 13        # half the width of the cap
LIP = 2          # how far under the line the cap ends
HEIGHT = 26      # of the face
FALL = 4         # shadow on the ground


# ------------------------------------------------------------------ floors

def flesh() -> Canvas:
    rng = rng_for("flesh")
    c = texture("terrain_flesh.2")
    soft_patches(c, rng, "terrain_flesh.1", 8, rx=(6, 11), ry=(3, 5), gap=30)
    soft_patches(c, rng, "terrain_flesh.3", 9, rx=(5, 10), ry=(2, 4), gap=28)
    for x, y in scatter(rng, 26, SIZE, min_gap=15):       # folds: a lit ridge over a dark crease
        length, bend = rng.randint(8, 18), rng.uniform(-3, 3)
        for i in range(length):
            yy = y + round(bend * math.sin(i / length * math.pi))
            c.set(x + i, yy, "terrain_flesh.4" if 2 < i < length - 3 else "terrain_flesh.3")
            c.set(x + i, yy + 1, "terrain_flesh.1")
    for _ in range(5):                                    # veins
        x, y = rng.randrange(SIZE), rng.randrange(SIZE)
        points = [(x, y)]
        for _ in range(6):
            x, y = x + rng.randint(3, 7), y + rng.randint(-4, 5)
            points.append((x, y))
        c.line(points, "terrain_flesh.0")
    return c


def parchment() -> Canvas:
    rng = rng_for("parchment")
    c = texture("terrain_parchment.3")
    soft_patches(c, rng, "terrain_parchment.4", 8, rx=(9, 16), ry=(5, 9), gap=36, rough=0.3)
    soft_patches(c, rng, "terrain_parchment.2", 5, rx=(4, 8), ry=(3, 5), gap=40, rough=0.3)
    for x, y in scatter(rng, 5, SIZE, min_gap=44):        # old coasts, half rubbed out
        points = []
        rx, ry = rng.uniform(9, 14), rng.uniform(6, 9)
        for k in range(17):
            a = k * math.pi / 8
            points.append((round(x + rx * math.cos(a) + rng.uniform(-1.5, 1.5)), round(y + ry * math.sin(a) + rng.uniform(-1.5, 1.5))))
        points[-1] = points[0]
        for a, b in list(zip(points, points[1:]))[: rng.randint(9, 16)]:
            c.line([a, b], "terrain_parchment.1")
    for x, y in scatter(rng, 16, SIZE, min_gap=20):       # words nobody reads any more
        for i in range(rng.randint(5, 11)):
            if i % 4 != 3:
                c.set(x + i, y + (i * 7 % 3 == 0), "terrain_parchment.1")
    return c


def ink() -> list[Canvas]:
    return animated_liquid("ink", "terrain_ink", (1, 2, 4, 0))


def acid() -> list[Canvas]:
    def bubbles(c, f, rng):
        for x, y in scatter(rng, 26, SIZE, min_gap=16):
            phase = (rng.randrange(4) + f) % 4
            glyph = ([".l.", "lbl", ".l."], [".ll.", "lwbl", "lbbl", ".ll."], ["l..l", "....", "l..l"], [])[phase]
            c.stamp(x, y, glyph, {"l": "terrain_acid.4", "b": "terrain_acid.2", "w": "terrain_acid.5"})
    return animated_liquid("acid", "terrain_acid", (2, 3, 4, 1), bubbles)


def bone() -> Canvas:
    rng = rng_for("bone")
    c = texture("terrain_bone.2")
    glyphs = (["ll.....ll", "lmmmmmmml", "dd.....dd"], ["l.....", "mll...", ".mmll.", "...mml", "....d."], [".lll.", "lmmml", "lkmkl", ".mmm."],
              [".....l", "...llm", ".llmm.", "lmm...", ".d...."])
    for x, y in scatter(rng, 120, SIZE, min_gap=8):
        dark = rng.random() < 0.45
        c.stamp(x, y, rng.choice(glyphs), {"l": f"terrain_bone.{3 if dark else 4}", "m": f"terrain_bone.{2 if dark else 3}",
                                           "d": "terrain_bone.1", "k": "terrain_bone.0"})
    return c


def brass() -> Canvas:
    rng = rng_for("brass")
    c = texture("terrain_brass.2")
    for ty in range(0, SIZE, TILE):
        for tx in range(0, SIZE, TILE):
            tone = rng.choice([2, 2, 3])
            for y in range(TILE):
                for x in range(TILE):
                    lv = 0 if y == TILE - 1 or x == TILE - 1 else 4 if y == 0 or x == 0 else tone
                    c.set(tx + x, ty + y, f"terrain_brass.{lv}")
            for x, y in ((3, 3), (27, 3), (3, 27), (27, 27)):
                c.stamp(tx + x - 1, ty + y - 1, ["hh", "hd"], {"h": "terrain_brass.5", "d": "terrain_brass.1"})
            if (tx // TILE + ty // TILE) % 2:             # half of the plates are engraved
                for k in range(32):
                    a = k * math.pi / 16
                    c.set(round(tx + 15.5 + 9 * math.cos(a)), round(ty + 15.5 + 9 * math.sin(a)), "terrain_brass.1")
                    if k % 4 == 0:
                        c.line([(round(tx + 15.5 + 6 * math.cos(a)), round(ty + 15.5 + 6 * math.sin(a))),
                                (round(tx + 15.5 + 8 * math.cos(a)), round(ty + 15.5 + 8 * math.sin(a)))], "terrain_brass.1")
    return c


def marble() -> Canvas:
    rng = rng_for("marble")
    c = texture("terrain_marble.4")
    for ty in range(0, SIZE, TILE):
        for tx in range(0, SIZE, TILE):
            light = (tx // TILE + ty // TILE) % 2 == 0
            tone = 4 if light else 2
            for y in range(TILE):
                for x in range(TILE):
                    edge = y == TILE - 1 or x == TILE - 1
                    c.set(tx + x, ty + y, f"terrain_marble.{tone - 1 if edge else tone + 1 if y == 0 else tone}")
            for _ in range(2):                            # veins
                x, y = tx + rng.randint(3, 12), ty + rng.randint(4, 24)
                for _ in range(rng.randint(8, 16)):
                    if tx < x < tx + TILE - 2 and ty < y < ty + TILE - 2:
                        c.set(x, y, f"terrain_marble.{tone - 1}")
                    x, y = x + 1, y + rng.choice((-1, 0, 0, 1))
    return c


def carpet() -> Canvas:
    c = texture("terrain_carpet.2")
    diamond = ["...h...", "..hmh..", ".hm.mh.", "hm.g.mh", ".dm.md.", "..dmd..", "...d..."]
    for ty in range(0, SIZE, 16):
        for tx in range(0, SIZE, 16):
            shift = 8 if (ty // 16) % 2 else 0
            c.stamp(tx + shift + 1, ty + 4, diamond, {"h": "terrain_carpet.3", "m": "terrain_carpet.1", "d": "terrain_carpet.1", "g": "prop_gold.3"})
    return c


FLOORS = {"flesh": flesh, "parchment": parchment, "bone": bone, "brass": brass, "marble": marble, "carpet": carpet,
          "deck": lambda: planks("deck", "terrain_deck", plank_h=8, seams="terrain_deck.0")}
LIQUIDS = {"ink": ink, "acid": acid}


# ------------------------------------------------------------------ walls: what they are made of
# Each material gives face(x, v) (v = 0 under the cap, HEIGHT - 1 on the ground)
# and cap(x, y), for x, y in the 128 px sheet; both repeat with it.

def rows_of_blocks(ramp: str, course: int, block: int, light=4, tones=(2, 3, 3), mortar=1, seed="wall"):
    rng = rng_for(seed)
    tone = [[rng.choice(tones) for _ in range(SIZE // block)] for _ in range(HEIGHT // course + 1)]

    def face(x: int, v: int) -> str:
        row = v // course
        xx = (x + (block // 2 if row % 2 else 0)) % SIZE
        t = tone[row][xx // block]
        if v % course == course - 1 or xx % block == block - 1:
            return f"{ramp}.{mortar}"
        if v % course == 0 or xx % block == 0:
            return f"{ramp}.{min(light, t + 1)}"
        return f"{ramp}.{t}"
    return face


def flat_cap(ramp: str, lv: int, spots: int = 26, seed: str = "cap", spot: int | None = None):
    c = texture(f"{ramp}.{lv}")
    rng = rng_for(seed)
    for x, y in scatter(rng, spots, SIZE, min_gap=14):
        c.stamp(x, y, ["hh.", ".ss"], {"h": f"{ramp}.{lv + 1}", "s": f"{ramp}.{spot if spot is not None else max(0, lv - 1)}"})
    return lambda x, y: c.get(x, y)


def logs_face(x: int, v: int) -> str:
    i, n = x % 8, x // 8 % 16
    if v < (2, 0, 3, 1)[n % 4] and i in (0, 1, 6, 7):      # sharpened tips
        return "wood.1"
    if (v + n * 5) % 19 == 0 and 2 < i < 6:
        return "wood.1"
    if v in (8, 9, 19, 20) and i < 7:                        # the ropes that hold them
        return "prop_burlap.3" if v in (8, 19) else "prop_burlap.1"
    return f"wood.{(1, 3, 4, 4, 3, 3, 2, 0)[i]}"


def logs_cap(x: int, y: int) -> str:
    d = math.hypot(x % 8 - 3.5, y % 8 - 3.5)
    return "wood.0" if d > 3.9 else "wood.2" if d > 2.9 else "wood.4" if d > 1.2 else "wood.3"


def planks_face(x: int, v: int) -> str:
    if x % 32 < 5:                                           # the ribs of the ship
        return f"terrain_deck.{(1, 4, 3, 3, 0)[x % 32]}"
    row = v // 6
    if v % 6 == 5 or (x + row * 21) % 64 == 9:
        return "terrain_deck.0"
    if (x + row * 21) % 64 in (7, 11) and v % 6 == 2:
        return "iron.3"
    return f"terrain_deck.{3 if v % 6 == 0 else 2 if row % 2 else 1 if row == 3 else 2}"


def rock_face(ramp: str, seed: str, lo: int = 0):
    c = texture(f"{ramp}.2")
    voronoi(c, rng_for(seed), 70, 9, ramp, fills=(lo + 2, lo + 2, lo + 1, lo + 3), crack=lo, light=min(5, lo + 4), shade=lo + 1, width=1.3)
    return lambda x, v: c.get(x, v)


def flesh_face(x: int, v: int) -> str:
    wave = math.sin(x * 2 * math.pi / 16) + 0.6 * math.sin(x * 2 * math.pi / 64 + v * 0.12)
    if v > HEIGHT - 5 + wave:
        return "terrain_flesh.1"
    if (x * 5 + 3) % 32 == 0 and 5 < v < 19:
        return "terrain_flesh.0"
    return f"terrain_flesh.{4 if wave > 0.95 else 3 if wave > 0.1 else 2 if wave > -0.9 else 1}"


def marble_face(x: int, v: int) -> str:
    i = x % 32
    if v < 4:
        return f"terrain_marble.{(5, 4, 3, 1)[v]}"
    if v > HEIGHT - 5:
        return f"terrain_marble.{(4, 3, 2, 1)[v - HEIGHT + 4]}"
    if i < 9:                                                # a pilaster every tile
        return f"terrain_marble.{(1, 5, 4, 3, 4, 3, 4, 2, 1)[i]}"
    if i in (11, 29) or v in (6, HEIGHT - 7):
        return "terrain_marble.2"
    return "terrain_marble.3"


def basalt_face(x: int, v: int) -> str:
    edges = (0, 7, 15, 21, 32, 40, 46, 55, 64, 71, 80, 87, 96, 105, 111, 120, 128)
    k = next(i for i in range(16) if edges[i] <= x % 128 < edges[i + 1])
    i, w = x % 128 - edges[k], edges[k + 1] - edges[k]
    if i == w - 1 or v < (k * 5) % 4:
        return "basalt.0"
    if (v + k * 7) % 17 == 0:
        return "basalt.1"
    return f"basalt.{4 if i == 0 else 3 if i < w // 2 else 2}"


def brass_face(x: int, v: int) -> str:
    i = x % 32
    if v in (0, 1, HEIGHT - 2, HEIGHT - 1):
        return f"bld_brass.{4 if v == 0 else 3 if v == HEIGHT - 2 else 1}"
    if 12 <= v <= 16:                                        # a pipe runs along it
        return f"copper.{(1, 4, 5, 3, 1)[v - 12]}" if i not in (15, 16, 17) else f"bld_brass.{(1, 4, 3, 3, 1)[v - 12]}"
    if i in (0, 31):
        return "bld_brass.0" if i == 31 else "bld_brass.3"
    if (i % 10 == 4) and v in (5, 21):
        return "bld_brass.4"
    return "bld_brass.2" if v < 12 else "bld_brass.1"


class Wall:
    def __init__(self, face, cap, rim: str, dark: str, wobble: float = 0.0, merlons: str = ""):
        self.face, self.cap, self.rim, self.dark = face, cap, rim, dark
        self.wobble = wobble        # px that the outline of a natural wall moves
        self.merlons = merlons      # ramp of the battlements


WALLS = {
    "wall_stone": Wall(rows_of_blocks("bld_castle", 6, 16, seed="wall-stone"), flat_cap("bld_castle", 3, 30, "cap-stone"), "bld_castle.4",
                       "bld_castle.0", merlons="bld_castle"),
    "wall_wood": Wall(logs_face, logs_cap, "wood.4", "wood.0"),
    "wall_cave": Wall(rock_face("cave", "wall-cave", 1), flat_cap("cave", 0, 20, "cap-cave", 0), "cave.5", "cave.0", 3.2),
    "wall_ship": Wall(planks_face, flat_cap("terrain_deck", 0, 14, "cap-ship", 0), "terrain_deck.4", "terrain_deck.0"),
    "wall_flesh": Wall(flesh_face, flat_cap("terrain_flesh", 0, 24, "cap-flesh", 0), "terrain_flesh.5", "terrain_flesh.0", 3.0),
    "wall_brick": Wall(rows_of_blocks("bld_brick", 4, 8, seed="wall-brick"), flat_cap("bld_brick", 0, 14, "cap-brick", 0), "bld_brick.4", "bld_brick.0"),
    "wall_marble": Wall(marble_face, flat_cap("terrain_marble", 1, 18, "cap-marble"), "terrain_marble.5", "terrain_marble.0"),
    "wall_basalt": Wall(basalt_face, flat_cap("basalt", 0, 22, "cap-basalt", 0), "basalt.5", "basalt.0", 1.2),
    "wall_brass": Wall(brass_face, flat_cap("bld_brass", 0, 16, "cap-brass", 0), "bld_brass.4", "bld_brass.0"),
}


# ------------------------------------------------------------------ walls: their shape

@lru_cache(None)
def wobble_at(x: int, y: int) -> float:
    """Smooth and equal every 128 px, so neighbouring tiles meet."""
    k = 2 * math.pi / SIZE
    return (math.sin(5 * k * x + 3 * k * y) + math.sin(9 * k * y - 4 * k * x + 1) + 0.7 * math.sin(17 * k * x + 13 * k * y + 2)) / 2.7


def in_cap(mask: int, x: int, y: int, off: float) -> bool:
    """Whether pixel (x, y) of a tile is on top of the wall. x and y may be a bit outside."""
    tl, tr, bl, br = mask & 1, mask >> 1 & 1, mask >> 2 & 1, mask >> 3 & 1
    if mask == 15:
        return True
    left, right = x + 0.5 < HALF + off, x + 0.5 > TILE - HALF - off
    top, bottom = y + 0.5 < LIP + off, y + 0.5 > TILE - HALF - off
    return bool((top and (tl and (left or tr) or tr and right)) or (bottom and (bl and (left or br) or br and right))
                or (left and tl and bl) or (right and tr and br))


def wall_tile(wall: Wall, mask: int, cx: int, cy: int) -> list[list[str]]:
    """One tile of the sheet; (cx, cy) are the pixels of its corner in the sheet."""
    def cap(x, y):
        return in_cap(mask, x, y, wall.wobble * wobble_at(cx + x, cy + y) if wall.wobble else 0.0)

    def goes_down(x):                                      # a wall seen from its end, not along
        return mask & 5 == 5 if x < TILE // 2 else mask & 10 == 10

    def merlon(x, y, below):
        """The battlements, along the near edge of the wall and at both sides of one that goes down."""
        if below < 9:
            if (cx + x) % 16 >= 10:
                return 1 if below > 6 else 2
            return 2 if (cx + x) % 16 == 9 else 5 if below > 5 else 4 if below > 1 else 1
        edge = min(HALF - 1 - x if x < TILE // 2 else x - TILE + HALF, 99)
        if goes_down(x) and edge < 5:
            row = (cy + y) % 16
            return 1 if row >= 11 else 2 if row == 10 or edge == 4 else 5 if row == 0 else 4
        return None

    grid = [["clear"] * TILE for _ in range(TILE)]
    for x in range(TILE):
        last = None          # how many rows ago the cap ended in this column
        for y in range(TILE):
            if cap(x, y):
                last = 0
                name = wall.cap(cx + x, cy + y)
                below = next((d for d in range(1, 9) if y + d < TILE and not cap(x, y + d)), 9)
                if below == 9 and mask != 15 and mask & 12 and y >= TILE - HALF and not goes_down(x):
                    below = min(9, TILE + LIP - y)        # it ends in the tile below
                if wall.merlons and mask != 15 and merlon(x, y, below) is not None:
                    name = f"{wall.merlons}.{merlon(x, y, below)}"
                elif below <= 2:
                    name = wall.rim if below == 2 else wall.dark
                elif not cap(x, y - 1) or not cap(x - 1, y) and x > 0 or not cap(x + 1, y) and x < TILE - 1:
                    name = wall.rim if not cap(x, y - 1) and y > 0 or x > 0 and not cap(x - 1, y) else wall.dark if y > 0 or x < TILE - 1 and not cap(x + 1, y) else name
                grid[y][x] = name
            elif last is not None and last < HEIGHT:
                name = wall.face(cx + x, last)
                last += 1
                grid[y][x] = name
            elif last is not None and last < HEIGHT + FALL:
                last += 1
                grid[y][x] = "shadow"
    for y in range(TILE):                                 # and to its right
        for x in range(TILE - 1, 0, -1):
            if grid[y][x] == "clear" and any(x - d >= 0 and grid[y][x - d] not in ("clear", "shadow") for d in range(1, FALL + 1)):
                grid[y][x] = "shadow"
    return grid


def wall_sheet(wall: Wall, mask: int) -> list[list[str]]:
    sheet = [["clear"] * SIZE for _ in range(SIZE)]
    for cy in range(0, SIZE, TILE):
        for cx in range(0, SIZE, TILE):
            for y, row in enumerate(wall_tile(wall, mask, cx, cy)):
                sheet[cy + y][cx:cx + TILE] = row
    return sheet


# ------------------------------------------------------------------ write

def main() -> None:
    for name, draw in FLOORS.items():
        from_pixels(f"terrain.{name}", "tile", [draw().rows()], ["seamless", "texture"]).save(OUT / f"{name}.sprite")
    for name, draw in LIQUIDS.items():
        from_pixels(f"terrain.{name}", "tile", [f.rows() for f in draw()], ["seamless", "texture"]).save(OUT / f"{name}.sprite")
    from_pixels("terrain.void", "tile", [texture("terrain_void.0").rows()], ["seamless", "texture", "void"]).save(OUT / "void.sprite")
    for name, wall in WALLS.items():
        from_pixels(f"terrain.{name}", "tile", [wall_sheet(wall, 15)], ["seamless", "texture"]).save(OUT / f"{name}.sprite")
        for mask in range(1, 15):
            from_pixels(f"terrain.w.{name}@{mask}", "tile", [wall_sheet(wall, mask)], ["overlay", "texture"]).save(OUT / "w" / name / f"{mask:02d}.sprite")
    print(f"{len(FLOORS) + len(LIQUIDS) + 1} floors and {len(WALLS)} walls written to {OUT.relative_to(REPO).as_posix()}")


if __name__ == "__main__":
    main()
