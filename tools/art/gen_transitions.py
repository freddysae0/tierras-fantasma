"""Generator for the terrain transitions (catalog section 1.2).

    python tools/art/gen_transitions.py      # rewrites art/sprites/terrain/t/*.sprite

Godot's terrain sets in "match corners" mode pick a tile by what is in each of
its 4 corners. With two terrains (A on top of B) there are 16 combinations:

    index = TL + 2*TR + 4*BL + 8*BR      (1 = that corner is terrain A)

so tile @0 is all B, tile @15 is all A, and tile @1 has A only in the
top-left corner. For every pixel we blend the 4 corners (smoothly) and add a
little noise; where the result passes 0.5 the pixel is A. The noise repeats
every 32 px and the blend at an edge depends only on that edge's 2 corners,
so any two tiles that share an edge join without a step.

Terrains are 128 x 128 textures (4 x 4 tiles) and the world uses the part
at (x mod 4, y mod 4). So each transition is also a 128 x 128 sheet: the same
corner shape in all 16 cells, each cell filled with its own part of the A and
B textures. Whatever cell the world picks, the inside continues the plain
terrain next to it. On the border, A gets a dark side where it faces down
(light comes from above) and a light lip elsewhere, and B gets a cast shadow.
"""

from __future__ import annotations

import math
import random
import zlib
from dataclasses import dataclass

from sprite import REPO, Sprite, from_pixels

BASE = REPO / "art" / "sprites" / "terrain"
OUT = BASE / "t"
SIZE = 32       # one tile
SHEET = 128     # one texture: 4 x 4 tiles


@dataclass
class Pair:
    upper: str            # terrain A (drawn on top)
    lower: str            # terrain B
    a_dark: list[str]     # A's side facing down, from the edge inwards (1 or 2 px)
    a_light: str | None   # A's lip on the other sides
    b_shadow: str | None  # B right under A
    b_edge: str | None = None  # B next to A on the other sides
    fringe: str | None = None  # blades of A that stick out over B (grass)
    name: str | None = None    # catalog id when it is not "<upper>_<lower>"
    straight: bool = False     # a floor somebody laid: no ragged edge

    @property
    def id(self) -> str:
        return self.name or f"{self.upper}_{self.lower}"


PAIRS = [
    Pair("grass", "dirt", ["grass.1"], "grass.3", "dirt.2", fringe="grass.1"),
    Pair("grass", "sand", ["grass.1"], "grass.3", "sand.1", fringe="grass.1"),
    Pair("sand", "water_shallow", ["sand.1"], "sand.4", "water.2", "water.4"),
    Pair("water_shallow", "water_deep", ["water.4"], "water.4", "water.0", name="water_shallow_deep"),
    Pair("grass", "rock", ["grass.1"], "grass.3", "rock.1", fringe="grass.1"),
    Pair("grass", "cobble", ["grass.1"], "grass.3", "rock.1", fringe="grass.1"),
    Pair("grass", "farmland", ["grass.1"], "grass.3", "dirt.1", fringe="grass.1"),
    Pair("grass", "breach_ground", ["grass.1"], "grass.3", "dirt.0", fringe="grass.1", name="grass_breach"),
    Pair("grass", "water_shallow", ["dirt.3", "dirt.1"], "grass.3", "water.2", "water.4"),
    # v0.2
    Pair("grass", "grass_dry", ["grass.1"], "grass.3", "grass_dry.1", fringe="grass.1"),
    Pair("grass", "moss", ["grass.1"], "grass.3", "moss.1", fringe="grass.1"),
    Pair("grass", "mud", ["grass.1"], "grass.3", "mud.0", fringe="grass.1"),
    Pair("mud", "water_swamp", ["mud.1"], "mud.3", "swamp.0", "swamp.3"),
    Pair("snow", "grass", ["snow.3"], "snow.5", "grass.1"),
    Pair("snow", "rock", ["snow.3"], "snow.5", "rock.1"),
    Pair("snow", "moss", ["snow.3"], "snow.5", "moss.1"),
    Pair("ice", "water_deep", ["ice.2"], "ice.5", "water.0", "water.3"),
    Pair("grass_dry", "desert", ["grass_dry.1"], "grass_dry.4", "desert.2", fringe="grass_dry.1"),
    Pair("desert", "rock", ["desert.2"], "desert.4", "rock.1"),
    Pair("ash", "rock", ["ash.1"], "ash.3", "rock.1"),
    Pair("ash", "lava", ["basalt.1", "basalt.0"], "ash.3", "lava.1", "lava.4"),
    Pair("moss", "rock", ["moss.1"], "moss.3", "rock.1"),
    Pair("grass", "flagstone", ["grass.1"], "grass.3", "flagstone.0", fringe="grass.1"),
    Pair("dirt", "cobble", ["dirt.2"], "dirt.4", "rock.1"),
    Pair("cave", "rock", ["cave.1"], "cave.3", "rock.1"),
    # v0.3
    Pair("grass", "white_stone", ["grass.1"], "grass.3", "white_stone.1", fringe="grass.1"),
    Pair("ash", "basalt", ["ash.1"], "ash.3", "basalt.0"),
    Pair("sand", "planks_ship", ["sand.1"], "sand.4", "ship_wood.0"),
    # later
    Pair("breach_ground", "otherworld", ["dirt.0"], "veil.3", "otherworld.0", "otherworld.4", name="breach_otherworld"),
    # towns and dungeons
    Pair("carpet", "marble", ["prop_gold.2", "prop_gold.4"], "prop_gold.3", "terrain_marble.1", straight=True),
    Pair("carpet", "floor_stone", ["prop_gold.2", "prop_gold.4"], "prop_gold.3", "floor_stone.0", straight=True),
    Pair("carpet", "floor_wood", ["prop_gold.2", "prop_gold.4"], "prop_gold.3", "floor_wood.0", straight=True),
    Pair("carpet", "flagstone", ["prop_gold.2", "prop_gold.4"], "prop_gold.3", "flagstone.0", straight=True),
    Pair("parchment", "ink", ["terrain_parchment.0", "terrain_parchment.1"], "terrain_parchment.5", "terrain_ink.0", "terrain_ink.3"),
    Pair("parchment", "floor_wood", ["terrain_parchment.1"], "terrain_parchment.5", "floor_wood.0"),
    Pair("flesh", "acid", ["terrain_flesh.0", "terrain_flesh.1"], "terrain_flesh.4", "terrain_acid.1", "terrain_acid.5"),
    Pair("bone", "cave", ["terrain_bone.1"], "terrain_bone.5", "cave.0"),
    Pair("bone", "flesh", ["terrain_bone.1"], "terrain_bone.5", "terrain_flesh.0"),
    Pair("brass", "basalt", ["terrain_brass.0", "terrain_brass.1"], "terrain_brass.5", "basalt.0", straight=True),
    Pair("marble", "flagstone", ["terrain_marble.1"], "terrain_marble.5", "flagstone.0", straight=True),
    Pair("marble", "water_shallow", ["terrain_marble.1", "terrain_marble.0"], "terrain_marble.5", "water.1", "water.4", straight=True),
    Pair("deck", "water_deep", ["terrain_deck.1", "terrain_deck.0"], "terrain_deck.5", "water.0", straight=True),
    Pair("grass", "marble", ["grass.1"], "grass.3", "terrain_marble.1", fringe="grass.1"),
]


# ------------------------------------------------------------------ textures

def base_frames(terrain: str) -> list[list[list[str]]]:
    """Palette names of the terrain texture (128 x 128), one grid per animation frame."""
    sprite = Sprite.load(BASE / f"{terrain}.sprite")
    return [[[sprite.legend[c] for c in row] for row in rows] for rows in sprite.frames]


# ------------------------------------------------------------------ the A/B mask

class PeriodicNoise:
    """Smooth value noise that repeats every SIZE pixels in x and y."""

    def __init__(self, seed: int, cell: int):
        self.cell = cell
        self.n = SIZE // cell
        rng = random.Random(seed)
        self.grid = [[rng.uniform(-1, 1) for _ in range(self.n)] for _ in range(self.n)]

    def __call__(self, x: float, y: float) -> float:
        gx, gy = x / self.cell, y / self.cell
        x0, y0 = math.floor(gx), math.floor(gy)
        tx, ty = smooth(gx - x0), smooth(gy - y0)
        g = self.grid
        n = self.n

        def at(i, j):
            return g[j % n][i % n]

        top = at(x0, y0) + (at(x0 + 1, y0) - at(x0, y0)) * tx
        bottom = at(x0, y0 + 1) + (at(x0 + 1, y0 + 1) - at(x0, y0 + 1)) * tx
        return top + (bottom - top) * ty


def smooth(t: float) -> float:
    return t * t * (3 - 2 * t)


def corners_of(index: int) -> tuple[int, int, int, int]:
    """(TL, TR, BL, BR) for a tile index."""
    return index & 1, (index >> 1) & 1, (index >> 2) & 1, (index >> 3) & 1


def mask(index: int, noise) -> list[list[bool]]:
    return [[mask_pixel(index, x, y, noise) for x in range(SIZE)] for y in range(SIZE)]


def mask_pixel(index: int, x: int, y: int, noise) -> bool:
    """True where the pixel is terrain A."""
    tl, tr, bl, br = corners_of(index)
    u, v = smooth((x + 0.5) / SIZE), smooth((y + 0.5) / SIZE)
    blend = (tl * (1 - u) + tr * u) * (1 - v) + (bl * (1 - u) + br * u) * v
    # noise only where the blend is undecided, so pure corners stay pure
    weight = 1 - abs(blend - 0.5) * 2
    return blend + noise(x, y) * weight * 0.45 > 0.5


# ------------------------------------------------------------------ painting

def paint(pair: Pair, index: int, a_frames, b_frames, noise) -> list[list[list[str]]]:
    """A 128 x 128 sheet: the corner shape `index` in each of the 4 x 4 cells."""
    m = mask(index, noise)

    def is_a(x, y):
        return m[y][x] if 0 <= x < SIZE and 0 <= y < SIZE else _outside(index, x, y, noise)

    frames = []
    for f in range(max(len(a_frames), len(b_frames))):
        a, b = a_frames[f % len(a_frames)], b_frames[f % len(b_frames)]
        sheet = [[""] * SHEET for _ in range(SHEET)]
        for cy in range(0, SHEET, SIZE):
            for cx in range(0, SHEET, SIZE):
                for y in range(SIZE):
                    for x in range(SIZE):
                        sheet[cy + y][cx + x] = _pixel(pair, is_a, x, y, a[cy + y][cx + x], b[cy + y][cx + x])
        frames.append(sheet)
    return frames


def _pixel(pair: Pair, is_a, x: int, y: int, a_color: str, b_color: str) -> str:
    if is_a(x, y):
        # A: dark side when B is just below (1 or 2 px), light lip elsewhere
        for depth, color in enumerate(pair.a_dark, start=1):
            if not is_a(x, y + depth) and all(is_a(x, y + d) for d in range(depth)):
                return color
        if pair.a_light and (not is_a(x, y - 1) or not is_a(x - 1, y) or not is_a(x + 1, y)):
            return pair.a_light
        return a_color
    if pair.fringe and _blade(x, y) and (is_a(x, y - 1) or is_a(x - 1, y) or is_a(x + 1, y)):
        return pair.fringe  # a blade of grass over the edge
    if pair.b_shadow and is_a(x, y - 1):
        return pair.b_shadow
    if pair.b_edge and (is_a(x - 1, y) or is_a(x + 1, y) or is_a(x, y + 1)):
        return pair.b_edge
    return b_color


def _blade(x: int, y: int) -> bool:
    """Fixed, sparse pattern of spots where a blade of A sticks out (about 1 in 4)."""
    return (x * 7 + y * 13) % 4 == 0 and (x * 3 + y) % 3 != 0


def _outside(index: int, x: int, y: int, noise) -> bool:
    """Is a pixel just outside the tile terrain A? Look at the neighbour tile that
    continues this edge: it shares the 2 corners of that edge and repeats the
    others, which gives the same mask along the shared border."""
    tl, tr, bl, br = corners_of(index)
    if y >= SIZE:
        tl, tr = bl, br
    elif y < 0:
        bl, br = tl, tr
    if x >= SIZE:
        tl, bl = tr, br
    elif x < 0:
        tr, br = tl, bl
    neighbour = tl + 2 * tr + 4 * bl + 8 * br
    return mask_pixel(neighbour, x % SIZE, y % SIZE, noise)


# ------------------------------------------------------------------ shore foam

def foam(index: int, noise) -> list[list[list[str]]]:
    """Animated foam over the water along a sand shore (terrain.foam@index).

    It follows the same shape as terrain.t.sand_water_shallow@index, so it is
    drawn on top of it. The foam line breaks on the shore and slides back out
    over 4 frames; the rest of the tile is transparent.
    """
    m = mask(index, noise)

    def is_a(x, y):
        return m[y][x] if 0 <= x < SIZE and 0 <= y < SIZE else _outside(index, x, y, noise)

    distance = [[0] * SIZE for _ in range(SIZE)]
    for y in range(SIZE):
        for x in range(SIZE):
            if m[y][x]:
                continue
            for d in range(1, 5):
                ring = [(x + dx, y + dy) for dx in range(-d, d + 1) for dy in range(-d, d + 1)
                        if max(abs(dx), abs(dy)) == d]
                if any(is_a(px, py) for px, py in ring):
                    distance[y][x] = d
                    break
    frames = []
    for f in range(4):
        line = [1, 2, 3, 2][f]  # how far from the sand the foam line is
        grid = [["clear"] * SIZE for _ in range(SIZE)]
        for y in range(SIZE):
            for x in range(SIZE):
                d = distance[y][x]
                if not d:
                    continue
                if d == line and (x * 5 + y * 3 + f) % 7 != 0:
                    grid[y][x] = "bloom_white.3" if (x + y + f) % 3 else "water.5"
                elif d < line and (x * 3 + y * 7) % 5 == 0:
                    grid[y][x] = "water.5"  # what the wave leaves behind
        frames.append(grid)
    return frames


# ------------------------------------------------------------------ write

def main() -> None:
    written = 0
    for pair in PAIRS:
        seed = zlib.crc32(pair.id.encode())
        coarse, fine = PeriodicNoise(seed, 8), PeriodicNoise(seed + 1, 4)

        def noise(x, y, straight=pair.straight):
            return 0.0 if straight else coarse(x, y) * 0.75 + fine(x, y) * 0.25

        a_frames, b_frames = base_frames(pair.upper), base_frames(pair.lower)
        for index in range(16):
            frames = paint(pair, index, a_frames, b_frames, noise)
            sprite = from_pixels(f"terrain.t.{pair.id}@{index}", "tile", frames, ["transition", "texture"])
            sprite.save(OUT / pair.id / f"{index:02d}.sprite")
            written += 1
    shore = next(p for p in PAIRS if p.id == "sand_water_shallow")
    seed = zlib.crc32(shore.id.encode())
    coarse, fine = PeriodicNoise(seed, 8), PeriodicNoise(seed + 1, 4)
    for index in range(1, 15):  # 0 is all water and 15 all sand: no shore, no foam
        frames = foam(index, lambda x, y: coarse(x, y) * 0.75 + fine(x, y) * 0.25)
        from_pixels(f"terrain.foam@{index}", "tile", frames, ["overlay"]).save(OUT.parent / "foam" / f"{index:02d}.sprite")
        written += 1
    print(f"{written} sprites written to {OUT.relative_to(REPO).as_posix()}")


if __name__ == "__main__":
    main()
