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


# ================================================================== v0.2 and later

def tufts(c: Canvas, rng, ramp: str, count: int, gap: int = 10) -> None:
    colors = {"h": f"{ramp}.4", "l": f"{ramp}.3", "d": f"{ramp}.1"}
    for x, y in scatter(rng, count, SIZE, min_gap=gap):
        c.stamp(x, y, rng.choice(GRASS_TUFTS), colors)


def soft_patches(c: Canvas, rng, name: str, count: int, rx=(6, 12), ry=(3, 6), gap=30, rough=0.4) -> None:
    for x, y in scatter(rng, count, SIZE, min_gap=gap):
        c.blob(x, y, rng.uniform(*rx), rng.uniform(*ry), name, rng, rough=rough)


def voronoi(c: Canvas, rng, sites_count: int, gap: int, ramp: str, fills=(2, 2, 2, 3, 1),
            crack_share: float = 1.0, crack: int = 0, light: int = 4, shade: int = 1, width: float = 1.6) -> None:
    """Slabs or stones from a seamless Voronoi diagram, lit from above."""
    sites = [(x, y, f"{ramp}.{rng.choice(fills)}") for x, y in scatter(rng, sites_count, SIZE, min_gap=gap)]
    pairs_rng = random.Random(rng.random())
    cracked = {frozenset((i, j)) for i in range(len(sites)) for j in range(i + 1, len(sites))
               if pairs_rng.random() < crack_share}
    owner = [[0] * SIZE for _ in range(SIZE)]
    for y in range(SIZE):
        for x in range(SIZE):
            d = sorted((wrap_distance(x, y, sx, sy), i) for i, (sx, sy, _) in enumerate(sites))
            owner[y][x] = d[0][1]
            if d[1][0] - d[0][0] < width and frozenset((d[0][1], d[1][1])) in cracked:
                c.set(x, y, f"{ramp}.{crack}")
            else:
                c.set(x, y, sites[d[0][1]][2])
    seam = f"{ramp}.{crack}"
    for y in range(SIZE):
        for x in range(SIZE):
            if c.get(x, y) == seam:
                continue
            if c.get(x, y - 1) == seam:
                c.set(x, y, f"{ramp}.{light}")
            elif c.get(x, y + 1) == seam:
                c.set(x, y, f"{ramp}.{shade}")


def grass_dry() -> Canvas:
    rng = rng_for("grass_dry")
    c = texture("grass_dry.2")
    tufts(c, rng, "grass_dry", 70, gap=7)
    for x, y in scatter(rng, 30, SIZE, min_gap=10):  # dry stalks
        c.stamp(x, y, ["h..", ".h.", ".lh", ".d."], {"h": "grass_dry.5", "l": "grass_dry.4", "d": "grass_dry.1"})
    for x, y in scatter(rng, 8, SIZE, min_gap=30):  # bare earth showing through
        c.blob(x, y, rng.uniform(3, 5), rng.uniform(1.5, 2.5), "grass_dry.1", rng, rough=0.4)
    return c


def moss() -> Canvas:
    rng = rng_for("moss")
    c = texture("moss.2")
    for x, y in scatter(rng, 26, SIZE, min_gap=18):  # cushions of moss, lit on top
        rx, ry = rng.uniform(4, 8), rng.uniform(2.5, 4)
        c.blob(x, y + 1, rx, ry, "moss.1", rng, rough=0.3)
        c.blob(x, y, rx - 0.5, ry - 0.5, "moss.3", rng, rough=0.3)
        c.blob(x - 1, y - 1, rx * 0.5, ry * 0.4, "moss.4", rng, rough=0.4)
    for x, y in scatter(rng, 20, SIZE, min_gap=12):  # lichen
        c.stamp(x, y, [".y.", "yoy"], {"y": "grass_dry.4", "o": "grass_dry.3"})
    return c


def mud() -> Canvas:
    rng = rng_for("mud")
    c = texture("mud.2")
    soft_patches(c, rng, "mud.1", 9, rx=(5, 10), ry=(2, 4), gap=28)
    for x, y in scatter(rng, 30, SIZE, min_gap=9):  # wet shine
        c.stamp(x, y, ["hh.", ".ll"], {"h": "mud.4", "l": "mud.3"})
    for x, y in scatter(rng, 6, SIZE, min_gap=36):  # small puddles
        c.blob(x, y, rng.uniform(3, 5), rng.uniform(1.5, 2.5), "swamp.1", rng, rough=0.2)
        c.set(x - 1, y - 1, "swamp.3")
    return c


def animated_liquid(name: str, ramp: str, deep_shades: tuple[int, int, int, int], extra=None) -> list[Canvas]:
    """Like water(): broken streaks plus waves that rise and break with their own phase."""
    rng = rng_for(name)
    base, high, bright, dark = (f"{ramp}.{i}" for i in deep_shades)
    streaks = []
    for x, y in scatter(rng, 26, SIZE, min_gap=14):
        streaks.append([(x + i, y) for i in range(rng.randint(6, 16)) if rng.random() < 0.8])
    waves = [(x, y, rng.randrange(4)) for x, y in scatter(rng, 50, SIZE, min_gap=12)]
    frames = []
    for f in range(4):
        c = texture(base)
        for streak in streaks:
            for x, y in streak:
                c.set(x, y, dark)
        for x, y, phase in waves:
            c.stamp(x, y, WAVE_PHASES[(phase + f) % 4], {"h": high, "w": bright, "d": dark})
        if extra:
            extra(c, f, rng_for(name + "-extra"))
        frames.append(c)
    return frames


def water_swamp() -> list[Canvas]:
    def scum(c, f, rng):
        for x, y in scatter(rng, 30, SIZE, min_gap=10):  # floating duckweed, drifting 1 px
            c.stamp(x + (f // 2), y, ["gg.", ".gG"], {"g": "swamp.4", "G": "swamp.5"})
    return animated_liquid("water_swamp", "swamp", (1, 2, 3, 0), scum)


def lava() -> list[Canvas]:
    def crust(c, f, rng):
        for x, y in scatter(rng, 16, SIZE, min_gap=24):  # floating plates of cooled rock
            rx, ry = rng.uniform(4, 8), rng.uniform(2, 4)
            c.blob(x + f // 2, y, rx, ry, "basalt.1", rng, rough=0.3)
            c.blob(x + f // 2 - 1, y - 1, rx - 1.5, ry - 1, "basalt.2", rng, rough=0.3)
        glow = [(x, y, rng.randrange(4)) for x, y in scatter(rng, 18, SIZE, min_gap=20)]
        for x, y, phase in glow:
            if (phase + f) % 4 < 2:
                c.stamp(x, y, [".w.", "wyw", ".w."], {"w": "lava.4", "y": "lava.5"})
    return animated_liquid("lava", "lava", (2, 3, 4, 1), crust)


def snow() -> Canvas:
    rng = rng_for("snow")
    c = texture("snow.4")
    for x, y in scatter(rng, 10, SIZE, min_gap=30):  # soft drifts: only a crescent of shade below
        rx, ry = rng.uniform(8, 14), rng.uniform(2, 3)
        c.blob(x, y + 1, rx, ry, "snow.3", rng, rough=0.25)
        c.blob(x, y, rx + 0.5, ry, "snow.4", rng, rough=0.25)
    for x, y in scatter(rng, 30, SIZE, min_gap=12):  # sparkles and little bumps
        c.stamp(x, y, ["w", "s"] if rng.random() < 0.5 else ["w"], {"w": "snow.5", "s": "snow.3"})
    for x, y in scatter(rng, 24, SIZE, min_gap=14):
        c.set(x, y, "snow.5")
    return c


def ice() -> Canvas:
    rng = rng_for("ice")
    c = texture("ice.3")
    for x, y in scatter(rng, 7, SIZE, min_gap=36):  # frosted patches
        c.blob(x, y, rng.uniform(12, 20), rng.uniform(3, 4), "ice.4", rng, rough=0.12)
    for _ in range(7):  # long cracks that fork, with a light edge above
        x, y = rng.randrange(SIZE), rng.randrange(SIZE)
        points = [(x, y)]
        for _ in range(rng.randint(4, 7)):
            x, y = x + rng.randint(4, 8), y + rng.choice([-1, 0, 0, 1, 2])
            points.append((x, y))
        c.line([(px, py - 1) for px, py in points], "ice.5")
        c.line(points, "ice.1")
        fx, fy = points[len(points) // 2]
        c.line([(fx, fy), (fx + 2, fy + 3), (fx + 3, fy + 6)], "ice.2")  # a short fork
    return c


def desert() -> Canvas:
    rng = rng_for("desert")
    c = texture("desert.3")
    soft_patches(c, rng, "desert.4", 6, rx=(10, 16), ry=(4, 7), gap=40, rough=0.35)
    for x, y in scatter(rng, 60, SIZE, min_gap=8):  # wind ripples: short, never long lines
        c.stamp(x, y, ["..hhh", "ss..."], {"h": "desert.4", "s": "desert.2"})
    return c


def ash() -> Canvas:
    rng = rng_for("ash")
    c = texture("ash.2")
    soft_patches(c, rng, "ash.1", 9, rx=(6, 11), ry=(3, 5), gap=30)
    soft_patches(c, rng, "ash.3", 9, rx=(4, 8), ry=(2, 4), gap=30)
    for x, y in scatter(rng, 40, SIZE, min_gap=8):
        c.stamp(x, y, ["hb", ".s"], {"h": "ash.4", "b": "ash.3", "s": "ash.1"})
    for x, y in scatter(rng, 6, SIZE, min_gap=40):  # an ember still glowing
        c.set(x, y, "lava.3")
    return c


def flagstone() -> Canvas:
    rng = rng_for("flagstone")
    c = texture("flagstone.2")
    voronoi(c, rng, 40, 14, "flagstone", fills=(2, 2, 3, 2, 1), crack=0, light=4, shade=1)
    return c


def planks(name: str, ramp: str, plank_h: int = 7, seams: str | None = None) -> Canvas:
    """Wooden boards for floors and decks (here planks are what we want)."""
    rng = rng_for(name)
    c = texture(f"{ramp}.2")
    for row in range(0, SIZE, plank_h):
        x = rng.randrange(SIZE)
        while x < SIZE * 2:
            length = rng.randint(20, 44)
            tone = rng.choice([2, 2, 2, 3])
            for xx in range(x, x + length):
                c.set(xx, row, seams or f"{ramp}.0")          # gap between boards
                c.set(xx, row + 1, f"{ramp}.{min(tone + 2, 5)}")  # lit top edge
                for yy in range(row + 2, row + plank_h - 1):
                    c.set(xx, yy, f"{ramp}.{tone}")
                c.set(xx, row + plank_h - 1, f"{ramp}.{max(tone - 1, 0)}")
            for yy in range(row, row + plank_h):
                c.set(x, yy, f"{ramp}.0")                    # board end
            for knot_x in (x + rng.randint(4, length - 4),):  # a knot or a nail
                c.set(knot_x, row + plank_h // 2, f"{ramp}.0")
                c.set(knot_x, row + plank_h // 2 - 1, f"{ramp}.{min(tone + 1, 5)}")
            x += length
    return c


def floor_stone() -> Canvas:
    rng = rng_for("floor_stone")
    c = texture("floor_stone.0")
    for ty in range(0, SIZE, 16):
        offset = 8 if (ty // 16) % 2 else 0
        for tx in range(0, SIZE, 16):
            tone = rng.choice([2, 2, 3, 1])
            for y in range(ty + 1, ty + 16):
                for x in range(tx + 1 + offset, tx + 16 + offset):
                    edge_top, edge_left = y == ty + 1, x == tx + 1 + offset
                    edge_bottom, edge_right = y == ty + 15, x == tx + 15 + offset
                    shade = (f"floor_stone.{min(tone + 1, 5)}" if edge_top or edge_left
                             else f"floor_stone.{max(tone - 1, 0)}" if edge_bottom or edge_right
                             else f"floor_stone.{tone}")
                    c.set(x, y, shade)
    for x, y in scatter(rng, 12, SIZE, min_gap=20):  # wear and chips
        c.stamp(x, y, ["d.", ".d"], {"d": "floor_stone.1"})
    return c


def cave() -> Canvas:
    rng = rng_for("cave")
    c = texture("cave.2")
    soft_patches(c, rng, "cave.1", 10, rx=(5, 10), ry=(3, 5), gap=28)
    soft_patches(c, rng, "cave.3", 8, rx=(4, 8), ry=(2, 4), gap=30)
    for x, y in scatter(rng, 40, SIZE, min_gap=8):
        c.stamp(x, y, ["hb.", "bbs"], {"h": "cave.4", "b": "cave.3", "s": "cave.0"})
    return c


def white_stone() -> Canvas:
    rng = rng_for("white_stone")
    c = texture("white_stone.1")
    for ty in range(0, SIZE, 16):  # large dressed slabs in running bond, elven precision
        offset = rng.randrange(4, 28)
        x = 0
        while x < SIZE:
            w = rng.choice([24, 32, 32, 40])
            for y in range(ty + 1, ty + 16):
                for xx in range(x + offset + 1, x + offset + w):
                    top, bottom = y == ty + 1, y == ty + 15
                    c.set(xx, y, "white_stone.4" if top else "white_stone.2" if bottom else "white_stone.3")
            x += w
    for x, y in scatter(rng, 8, SIZE, min_gap=30):  # faint carved knot
        c.stamp(x, y, [".a.", "a.a", ".a."], {"a": "white_stone.2"})
    return c


def basalt() -> Canvas:
    """Tops of basalt columns (Thule): near-hexagonal cells from a jittered grid."""
    rng = rng_for("basalt")
    c = texture("basalt.2")
    voronoi(c, rng, 64, 12, "basalt", fills=(2, 3, 2, 3), crack=0, light=4, shade=1, width=1.4)
    return c


def otherworld() -> Canvas:
    rng = rng_for("otherworld")
    c = texture("otherworld.1")
    soft_patches(c, rng, "otherworld.2", 10, rx=(6, 12), ry=(3, 6), gap=30)
    for _ in range(10):  # glowing veins
        x, y = rng.randrange(SIZE), rng.randrange(SIZE)
        points = [(x, y)]
        for _ in range(rng.randint(4, 7)):
            x, y = x + rng.randint(-3, 4), y + rng.randint(2, 4)
            points.append((x, y))
        c.line([(px + 1, py) for px, py in points], "otherworld.2")
        c.line(points, "otherworld.4")
    for x, y in scatter(rng, 20, SIZE, min_gap=14):
        c.set(x, y, "otherworld.5")
    return c


TERRAINS_LATER = {
    "grass_dry": grass_dry, "moss": moss, "mud": mud, "snow": snow, "ice": ice,
    "desert": desert, "ash": ash, "flagstone": flagstone,
    "floor_wood": lambda: planks("floor_wood", "floor_wood"),
    "floor_stone": floor_stone, "cave": cave, "white_stone": white_stone, "basalt": basalt,
    "planks_ship": lambda: planks("planks_ship", "ship_wood", plank_h=8, seams="basalt.0"),
    "otherworld": otherworld,
}
ANIMATED_LATER = {"water_swamp": water_swamp, "lava": lava}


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
    for name, draw in TERRAINS.items():
        from_pixels(f"terrain.{name}", "tile", [draw().rows()], ["seamless", "texture"]).save(OUT / f"{name}.sprite")
    for deep in (False, True):
        name = "water_deep" if deep else "water_shallow"
        frames = [f.rows() for f in water(deep)]
        from_pixels(f"terrain.{name}", "tile", frames, ["seamless", "texture"]).save(OUT / f"{name}.sprite")
    for name, draw in TERRAINS_LATER.items():
        from_pixels(f"terrain.{name}", "tile", [draw().rows()], ["seamless", "texture"]).save(OUT / f"{name}.sprite")
    for name, draw in ANIMATED_LATER.items():
        from_pixels(f"terrain.{name}", "tile", [f.rows() for f in draw()], ["seamless", "texture"]).save(OUT / f"{name}.sprite")
    total = len(TERRAINS) + 2 + len(TERRAINS_LATER) + len(ANIMATED_LATER)
    print(f"{total} textures written to {OUT.relative_to(REPO).as_posix()}")


if __name__ == "__main__":
    main()
