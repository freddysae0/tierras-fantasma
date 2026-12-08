"""Generator for the base terrain tiles (catalog section 1.1).

    python tools/art/gen_terrain.py      # rewrites art/sprites/terrain/*.sprite

Each terrain gets 4 tiles: @0 is the calm one (centre almost plain, as the LPC
guide asks) and @1..@3 add detail to break the repetition. Water is one sprite
with 4 animation frames. Everything is drawn with palette names and a fixed
seed, so running it again gives exactly the same files.
"""

from __future__ import annotations

import random
import zlib

from canvas import Canvas, scatter
from sprite import REPO, from_pixels

OUT = REPO / "art" / "sprites" / "terrain"
SIZE = 32


def rng_for(name: str) -> random.Random:
    return random.Random(zlib.crc32(name.encode()))


def tile(fill: str) -> Canvas:
    return Canvas(SIZE, SIZE, fill, wrap=True)


# ------------------------------------------------------------------ grass

GRASS_TUFTS = [
    ["l...l", ".l.l.", "..d.."],
    ["h.l", ".l.", ".d."],
    [".h..", "l.l.", ".d.l", "...d"],
]
GRASS_COLORS = {"h": "grass.4", "l": "grass.3", "d": "grass.1"}
FLOWER = [".w.", "wyw", ".w."]


def grass(variant: int) -> Canvas:
    rng = rng_for(f"grass{variant}")
    c = tile("grass.2")
    counts = [4, 9, 7, 6][variant]
    for x, y in scatter(rng, counts, SIZE, min_gap=7, avoid_center=(variant == 0)):
        c.stamp(x, y, rng.choice(GRASS_TUFTS), GRASS_COLORS)
    if variant == 2:  # a few white wild flowers
        for x, y in scatter(rng, 3, SIZE, min_gap=9):
            c.stamp(x, y, FLOWER, {"w": "bloom_white.2", "y": "bloom_yellow.2"})
    if variant == 3:  # a clump of darker, denser grass
        c.blob(16, 17, 7, 5, "grass.1", rng, rough=0.35)
        c.blob(15, 16, 5.5, 3.5, "grass.2", rng, rough=0.3)
        for x, y in scatter(rng, 5, 12, min_gap=3):
            c.stamp(10 + x, 12 + y // 2, rng.choice(GRASS_TUFTS[:2]), GRASS_COLORS)
    return c


# ------------------------------------------------------------------ dirt and sand

PEBBLE = ["hb.", "bbs", ".ss"]
CLOD = [".hh.", "hbbs", ".ss."]  # a lump of packed earth, like the LPC dirt


def dirt(variant: int) -> Canvas:
    rng = rng_for(f"dirt{variant}")
    c = tile("dirt.3")
    for x, y in scatter(rng, [2, 3, 3, 3][variant], SIZE, min_gap=12):
        c.blob(x, y, rng.uniform(3, 5), rng.uniform(2, 3), "dirt.4", rng)
    for x, y in scatter(rng, [3, 7, 3, 4][variant], SIZE, min_gap=6, avoid_center=(variant == 0)):
        c.stamp(x, y, CLOD, {"h": "dirt.5", "b": "dirt.4", "s": "dirt.2"})
    if variant == 1:  # one real stone
        c.stamp(rng.randrange(SIZE), rng.randrange(SIZE), PEBBLE, {"h": "rock.4", "b": "rock.3", "s": "dirt.2"})
    if variant == 2:  # a dry crack
        x, y = rng.randrange(SIZE), rng.randrange(SIZE)
        c.line([(x, y), (x + 4, y + 2), (x + 7, y + 1), (x + 10, y + 4)], "dirt.1")
        c.line([(x, y + 1), (x + 4, y + 3), (x + 7, y + 2), (x + 10, y + 5)], "dirt.4")
    if variant == 3:  # a tuft of grass growing on the path
        c.stamp(rng.randrange(SIZE), rng.randrange(SIZE), GRASS_TUFTS[0], GRASS_COLORS)
        c.stamp(rng.randrange(SIZE), rng.randrange(SIZE), GRASS_TUFTS[1], GRASS_COLORS)
    return c


RIPPLE = [".hhh.", "s...s"]


def sand(variant: int) -> Canvas:
    rng = rng_for(f"sand{variant}")
    c = tile("sand.3")
    ripples = [3, 8, 4, 4][variant]
    for x, y in scatter(rng, ripples, SIZE, min_gap=7, avoid_center=(variant == 0)):
        c.stamp(x, y, RIPPLE, {"h": "sand.4", "s": "sand.2"})
    if variant == 2:  # a shell
        x, y = rng.randrange(SIZE), rng.randrange(SIZE)
        c.stamp(x, y, [".ww.", "wbbw", ".ss."], {"w": "bloom_white.2", "b": "flower.4", "s": "sand.1"})
    if variant == 3:
        for x, y in scatter(rng, 3, SIZE, min_gap=8):
            c.stamp(x, y, PEBBLE, {"h": "rock.4", "b": "rock.3", "s": "sand.1"})
    return c


# ------------------------------------------------------------------ water (animated)

# A small wave that rises, breaks and fades: one shape per animation frame.
WAVE_PHASES = [
    ["..hh..", ".d..d."],
    [".hhhh.", "dd..dd"],
    ["hhwwhh", ".dddd."],
    ["h....h", "......"],
]


def water(deep: bool) -> list[Canvas]:
    name = "deep" if deep else "shallow"
    rng = rng_for(f"water_{name}")
    base, high, bright, dark = (("water.1", "water.2", "water.3", "water.0") if deep
                                else ("water.3", "water.4", "water.5", "water.2"))
    waves = [(x, y, rng.randrange(4)) for x, y in scatter(rng, 6, SIZE, min_gap=10)]
    sparkles = scatter(rng, 3, SIZE, min_gap=10)
    frames = []
    for f in range(4):
        c = tile(base)
        for x, y, phase in waves:
            c.stamp(x, y, WAVE_PHASES[(phase + f) % 4], {"h": high, "w": bright, "d": dark})
        if not deep:
            sx, sy = sparkles[f % len(sparkles)]
            c.set(sx, sy, "water.5")
        frames.append(c)
    return frames


# ------------------------------------------------------------------ rock

def rock(variant: int) -> Canvas:
    rng = rng_for(f"rock{variant}")
    c = tile("rock.3")
    for x, y in scatter(rng, [2, 4, 3, 4][variant], SIZE, min_gap=10):
        c.blob(x, y, rng.uniform(3, 6), rng.uniform(2, 4), "rock.2", rng)
        c.blob(x - 1, y - 1, rng.uniform(2, 4), rng.uniform(1.5, 2.5), "rock.3", rng)
    cracks = [1, 3, 4, 2][variant]
    for _ in range(cracks):
        x, y = rng.randrange(SIZE), rng.randrange(SIZE)
        points = [(x, y)]
        for _ in range(rng.randint(2, 4)):
            x, y = x + rng.randint(2, 4), y + rng.randint(-2, 2)
            points.append((x, y))
        c.line([(px, py - 1) for px, py in points], "rock.4")
        c.line(points, "rock.1")
    return c


# ------------------------------------------------------------------ cobble (pattern)

def cobble(variant: int) -> Canvas:
    rng = rng_for(f"cobble{variant}")
    c = tile("rock.1")  # mortar
    row_y = 0
    for row in range(4):
        x = rng.randrange(8) + row * 3
        start = x
        while x < start + SIZE:
            w = rng.choice([7, 8, 9]) if x + 11 < start + SIZE else start + SIZE - x
            fill = "rock.3" if rng.random() < 0.75 else "rock.2"
            for yy in range(row_y + 1, row_y + 8):
                for xx in range(x + 1, x + w):
                    top, left = yy == row_y + 1, xx == x + 1
                    bottom, right = yy == row_y + 7, xx == x + w - 1
                    if (top or bottom) and (left or right):
                        continue  # rounded corners show the mortar
                    shade = "rock.4" if top or left else "rock.2" if bottom or right else fill
                    if shade == "rock.2" and fill == "rock.2":
                        shade = "rock.1" if bottom else "rock.2"
                    c.set(xx, yy, shade)
            x += w
        row_y += 8
    if variant == 2:  # moss between the stones
        for x, y in scatter(rng, 4, SIZE, min_gap=7):
            for dx in range(3):
                if c.get(x + dx, y) == "rock.1":
                    c.set(x + dx, y, "grass.1")
    if variant == 3:  # a cracked stone
        x, y = rng.randrange(SIZE), rng.randrange(4) * 8 + 3
        c.line([(x, y), (x + 2, y + 1), (x + 3, y + 3)], "rock.1")
    return c


# ------------------------------------------------------------------ farmland (pattern)

def farmland(variant: int) -> Canvas:
    rng = rng_for(f"farmland{variant}")
    c = tile("dirt.2")
    for y in range(SIZE):
        band = y % 8
        name = {0: "dirt.4", 1: "dirt.3", 2: "dirt.3", 3: "dirt.3", 4: "dirt.2", 5: "dirt.1", 6: "dirt.1", 7: "dirt.2"}[band]
        for x in range(SIZE):
            c.set(x, y, name)
    for x, y in scatter(rng, 6, SIZE, min_gap=5):  # clods on the ridges
        yy = (y // 8) * 8 + 1
        c.stamp(x, yy, ["hb", "bs"], {"h": "dirt.5", "b": "dirt.4", "s": "dirt.2"})
    if variant >= 2:  # young sprouts
        for x, y in scatter(rng, [0, 0, 6, 10][variant], SIZE, min_gap=4):
            yy = (y // 8) * 8 + 1
            c.stamp(x, yy, ["l.l", ".l.", ".d."], {"l": "grass.4", "d": "grass.2"})
    return c


# ------------------------------------------------------------------ breach ground

def breach_ground(variant: int) -> Canvas:
    rng = rng_for(f"breach{variant}")
    c = tile("dirt.1")
    for x, y in scatter(rng, 3, SIZE, min_gap=12):
        c.blob(x, y, rng.uniform(3, 6), rng.uniform(2, 4), "dirt.2", rng)
    cracks = [1, 2, 3, 2][variant]
    for _ in range(cracks):
        x, y = rng.randrange(SIZE), rng.randrange(SIZE)
        points = [(x, y)]
        for _ in range(rng.randint(3, 4)):
            x, y = x + rng.choice([-2, 2, 3]), y + rng.randint(2, 3)  # jagged, mostly downwards
            points.append((x, y))
        c.line([(px - 1, py) for px, py in points], "dirt.0")
        c.line([(px + 1, py) for px, py in points], "veil.2")
        c.line(points, "veil.3")
        mid = points[len(points) // 2]
        c.set(*mid, "veil.4")  # the brightest point, where the light leaks most
    if variant == 3:  # a glowing shard
        x, y = rng.randrange(SIZE), rng.randrange(SIZE)
        c.stamp(x, y, [".h.", "hfb", ".b."], {"h": "veil.5", "f": "veil.4", "b": "veil.2"})
    return c


# ------------------------------------------------------------------ write

TERRAINS = {
    "grass": (grass, True),
    "dirt": (dirt, True),
    "sand": (sand, True),
    "rock": (rock, True),
    "cobble": (cobble, False),
    "farmland": (farmland, False),
    "breach_ground": (breach_ground, True),
}


def main() -> None:
    written = 0
    for name, (draw, calm_first) in TERRAINS.items():
        for variant in range(4):
            tags = ["seamless"] + (["base"] if calm_first and variant == 0 else [])
            sprite = from_pixels(f"terrain.{name}@{variant}", "tile", [draw(variant).rows()], tags)
            sprite.save(OUT / f"{name}@{variant}.sprite")
            written += 1
    for deep in (False, True):
        name = "water_deep" if deep else "water_shallow"
        frames = [f.rows() for f in water(deep)]
        from_pixels(f"terrain.{name}", "tile", frames, ["seamless"]).save(OUT / f"{name}.sprite")
        written += 1
    print(f"{written} sprites written to {OUT.relative_to(REPO).as_posix()}")


if __name__ == "__main__":
    main()
