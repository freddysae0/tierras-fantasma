"""Generator for the base terrain textures (catalog section 1.1).

    python tools/art/gen_terrain.py      # rewrites art/sprites/terrain/*.sprite

Each terrain is ONE seamless texture of 128 x 128 px (4 x 4 tiles of 32 px).
The world uses the tile at (x mod 4, y mod 4) of it, so the drawing repeats
every 128 px instead of every tile, and there is no grid to spot. Small details
that would still look repeated (flowers, stones, tufts) are not part of the
texture: they are ground decals (gen_decals.py) that the world scatters freely.

Water is animated: 4 frames of the whole texture. Everything is drawn with
palette names and a fixed seed, so running it again gives the same files.
"""

from __future__ import annotations

import math
import random
import zlib

from canvas import Canvas, scatter
from sprite import REPO, from_pixels

OUT = REPO / "art" / "sprites" / "terrain"
SIZE = 128          # texture size: 4 x 4 tiles
TILE = 32


def rng_for(name: str) -> random.Random:
    return random.Random(zlib.crc32(name.encode()))


def texture(fill: str) -> Canvas:
    return Canvas(SIZE, SIZE, fill, wrap=True)


def wrap_distance(x0, y0, x1, y1) -> float:
    dx = min(abs(x0 - x1), SIZE - abs(x0 - x1))
    dy = min(abs(y0 - y1), SIZE - abs(y0 - y1))
    return math.hypot(dx, dy)


# ------------------------------------------------------------------ grass

GRASS_TUFTS = [
    ["l...l", ".l.l.", "..d.."],
    ["h.l", ".l.", ".d."],
    [".h..", "l.l.", ".d.l", "...d"],
]
GRASS_COLORS = {"h": "grass.4", "l": "grass.3", "d": "grass.1"}


def grass() -> Canvas:
    rng = rng_for("grass")
    c = texture("grass.2")
    # A few wide, soft patches of slightly lighter grass: variation you feel
    # at a distance, too large and too soft to read as a repeated shape.
    for x, y in scatter(rng, 3, SIZE, min_gap=40):
        radius = rng.uniform(10, 16)
        for _ in range(22):
            # denser in the middle, thinning out: no visible outline
            angle, r = rng.uniform(0, 6.283), radius * math.sqrt(rng.random()) * rng.uniform(0.6, 1)
            c.stamp(round(x + r * math.cos(angle)), round(y + r * math.sin(angle) * 0.7), rng.choice(GRASS_TUFTS), GRASS_COLORS)
    for x, y in scatter(rng, 40, SIZE, min_gap=10):
        c.stamp(x, y, rng.choice(GRASS_TUFTS), GRASS_COLORS)
    return c


# ------------------------------------------------------------------ dirt and sand

PEBBLE = ["hb.", "bbs", ".ss"]
CLOD = [".hh.", "hbbs", ".ss."]
RIPPLE = [".hhh.", "s...s"]


def dirt() -> Canvas:
    rng = rng_for("dirt")
    c = texture("dirt.3")
    for x, y in scatter(rng, 12, SIZE, min_gap=26):
        c.blob(x, y, rng.uniform(5, 11), rng.uniform(3, 6), "dirt.4", rng)
    for x, y in scatter(rng, 9, SIZE, min_gap=30):  # darker, trodden patches
        c.blob(x, y, rng.uniform(4, 8), rng.uniform(2, 4), "dirt.2", rng, rough=0.4)
    for x, y in scatter(rng, 40, SIZE, min_gap=8):
        c.stamp(x, y, CLOD, {"h": "dirt.5", "b": "dirt.4", "s": "dirt.2"})
    return c


def sand() -> Canvas:
    rng = rng_for("sand")
    c = texture("sand.3")
    for x, y in scatter(rng, 5, SIZE, min_gap=40):  # damp, slightly darker sand
        c.blob(x, y, rng.uniform(7, 12), rng.uniform(3, 6), "sand.2", rng, rough=0.45)
    for x, y in scatter(rng, 45, SIZE, min_gap=9):
        c.stamp(x, y, RIPPLE, {"h": "sand.4", "s": "sand.2"})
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
    # Currents: long, broken streaks of a darker shade, so the surface is not uniform.
    streaks = []
    for x, y in scatter(rng, 26, SIZE, min_gap=14):
        length = rng.randint(6, 16)
        streaks.append([(x + i, y) for i in range(length) if rng.random() < 0.8])
    # Every wave has its own phase, so they never rise all at once.
    waves = [(x, y, rng.randrange(4)) for x, y in scatter(rng, 60, SIZE, min_gap=11)]
    sparkles = [(x, y, rng.randrange(4)) for x, y in scatter(rng, 14, SIZE, min_gap=20)]
    frames = []
    for f in range(4):
        c = texture(base)
        for streak in streaks:
            for x, y in streak:
                c.set(x, y, "water.0" if deep else "water.2")
        for x, y, phase in waves:
            c.stamp(x, y, WAVE_PHASES[(phase + f) % 4], {"h": high, "w": bright, "d": dark})
        if not deep:
            for x, y, phase in sparkles:
                if (phase + f) % 4 == 0:
                    c.set(x, y, "water.5")
        frames.append(c)
    return frames


# ------------------------------------------------------------------ rock: slabs

def rock() -> Canvas:
    """Granite in slabs: cells of a seamless Voronoi diagram, each slab lit from
    above (light top edge), with dark cracks between slabs."""
    rng = rng_for("rock")
    sites = [(x, y, rng.choice(["rock.3", "rock.3", "rock.3", "rock.2"])) for x, y in scatter(rng, 26, SIZE, min_gap=18)]
    # Only about half the borders between neighbouring slabs are real cracks:
    # the rest merge into bigger, irregular rocks instead of a paved pattern.
    pairs_rng = rng_for("rock-cracks")
    cracked = {frozenset((i, j)) for i in range(len(sites)) for j in range(i + 1, len(sites)) if pairs_rng.random() < 0.5}
    c = texture("rock.3")
    nearest = [[0] * SIZE for _ in range(SIZE)]
    for y in range(SIZE):
        for x in range(SIZE):
            d = sorted((wrap_distance(x, y, sx, sy), i) for i, (sx, sy, _) in enumerate(sites))
            nearest[y][x] = d[0][1]
            if d[1][0] - d[0][0] < 1.6 and frozenset((d[0][1], d[1][1])) in cracked:
                c.set(x, y, "rock.1")  # crack between two slabs
            else:
                c.set(x, y, sites[d[0][1]][2])
    for y in range(SIZE):
        for x in range(SIZE):
            here = c.get(x, y)
            if here == "rock.1":
                continue
            if c.get(x, y - 1) == "rock.1" or c.get(x, y - 2) == "rock.1" and nearest[y][x] != nearest[(y - 2) % SIZE][x]:
                c.set(x, y, "rock.4")  # top edge of the slab catches the light
            elif c.get(x, y + 1) == "rock.1":
                c.set(x, y, "rock.2")  # bottom edge in shade
    for x, y in scatter(rng, 10, SIZE, min_gap=24):  # small fissures inside slabs
        points = [(x, y)]
        for _ in range(rng.randint(2, 3)):
            x, y = x + rng.randint(2, 4), y + rng.randint(-1, 2)
            points.append((x, y))
        if all(c.get(px, py) in ("rock.3", "rock.2") for px, py in points):
            c.line([(px, py - 1) for px, py in points], "rock.4")
            c.line(points, "rock.1")
    return c


# ------------------------------------------------------------------ cobble (pattern)

def cobble() -> Canvas:
    rng = rng_for("cobble")
    c = texture("rock.1")  # mortar
    rows = SIZE // 8
    for row in range(rows):
        row_y = row * 8
        start = rng.randrange(10)
        x = start
        while x < start + SIZE:
            w = rng.choice([7, 8, 9, 10]) if x + 14 < start + SIZE else start + SIZE - x
            fill = rng.choice(["rock.3", "rock.3", "rock.3", "rock.2", "rock.4"])
            for yy in range(row_y + 1, row_y + 8):
                for xx in range(x + 1, x + w):
                    top, left = yy == row_y + 1, xx == x + 1
                    bottom, right = yy == row_y + 7, xx == x + w - 1
                    if (top or bottom) and (left or right):
                        continue  # rounded corners show the mortar
                    if top or left:
                        shade = "rock.5" if fill == "rock.4" else "rock.4"
                    elif bottom or right:
                        shade = "rock.1" if fill == "rock.2" else "rock.2"
                    else:
                        shade = fill
                    c.set(xx, yy, shade)
            x += w
    for x, y in scatter(rng, 14, SIZE, min_gap=14):  # moss in the mortar
        for dx in range(rng.randint(2, 5)):
            if c.get(x + dx, y) == "rock.1":
                c.set(x + dx, y, "grass.1")
    return c


# ------------------------------------------------------------------ farmland

def farmland() -> Canvas:
    """Tilled soil: rows of short, separate mounds of earth on dark soil.

    History (see odd/tasks/assets-del-juego.md): continuous bands read first as
    a striped flag, then as wooden planks and as wood grain. Any continuous
    line does. Rows of short mounds with gaps read as tilled earth, and their
    random lengths keep the texture from repeating inside its 128 px.
    """
    rng = rng_for("farmland")
    c = texture("dirt.2")
    for row in range(0, SIZE, 8):
        x = rng.randrange(8)
        end = x + SIZE
        while x < end - 4:
            length = min(rng.randint(4, 8), end - x - 1)
            dy = rng.choice([0, 0, 0, 1])  # a mound a pixel lower now and then
            y = row + 2 + dy
            for i in range(length):
                if 0 < i < length - 1:
                    c.set(x + i, y, "dirt.4" if rng.random() < 0.85 else "dirt.3")  # lit top
                c.set(x + i, y + 1, "dirt.3")
                c.set(x + i, y + 2, "dirt.3")
                if 0 < i < length - 1:
                    c.set(x + i, y + 3, "dirt.1")  # shade under the mound
            x += length + rng.randint(1, 3)
    for x, y in scatter(rng, 30, SIZE, min_gap=10):  # small clods in the furrows
        c.stamp(x, y, ["hs"], {"h": "dirt.3", "s": "dirt.1"})
    return c


# ------------------------------------------------------------------ breach ground

def breach_ground() -> Canvas:
    rng = rng_for("breach")
    c = texture("dirt.1")
    for x, y in scatter(rng, 12, SIZE, min_gap=26):
        c.blob(x, y, rng.uniform(4, 9), rng.uniform(2, 5), "dirt.2", rng, rough=0.35)
    for x, y in scatter(rng, 14, SIZE, min_gap=22):
        points = [(x, y)]
        for _ in range(rng.randint(3, 5)):
            x, y = x + rng.choice([-2, 2, 3]), y + rng.randint(2, 3)  # jagged, mostly downwards
            points.append((x, y))
        c.line([(px - 1, py) for px, py in points], "dirt.0")
        c.line([(px + 1, py) for px, py in points], "veil.2")
        c.line(points, "veil.3")
        c.set(*points[len(points) // 2], "veil.4")  # where the light leaks most
    return c


# ------------------------------------------------------------------ write

TERRAINS = {
    "grass": grass,
    "dirt": dirt,
    "sand": sand,
    "rock": rock,
    "cobble": cobble,
    "farmland": farmland,
    "breach_ground": breach_ground,
}


def main() -> None:
    for old in OUT.glob("*.sprite"):
        old.unlink()  # the old 32 px variants (@0..@3) are replaced by textures
    for name, draw in TERRAINS.items():
        from_pixels(f"terrain.{name}", "tile", [draw().rows()], ["seamless", "texture"]).save(OUT / f"{name}.sprite")
    for deep in (False, True):
        name = "water_deep" if deep else "water_shallow"
        frames = [f.rows() for f in water(deep)]
        from_pixels(f"terrain.{name}", "tile", frames, ["seamless", "texture"]).save(OUT / f"{name}.sprite")
    print(f"{len(TERRAINS) + 2} textures written to {OUT.relative_to(REPO).as_posix()}")


if __name__ == "__main__":
    main()
