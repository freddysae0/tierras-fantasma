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

The inside of A and B is copied from their calm base tile (@0), so a
transition sits seamlessly next to plain terrain. On the border, A gets a
dark side where it faces down (light comes from above) and a light lip
elsewhere, and B gets a cast shadow under A.
"""

from __future__ import annotations

import math
import random
import zlib
from dataclasses import dataclass

from sprite import REPO, Sprite, from_pixels

BASE = REPO / "art" / "sprites" / "terrain"
OUT = BASE / "t"
SIZE = 32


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
]


# ------------------------------------------------------------------ textures

def base_frames(terrain: str) -> list[list[list[str]]]:
    """Palette names of the calm base tile, one grid per animation frame."""
    path = BASE / f"{terrain}@0.sprite"
    if not path.exists():
        path = BASE / f"{terrain}.sprite"  # animated terrains (water) have a single file
    sprite = Sprite.load(path)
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
    m = mask(index, noise)

    def is_a(x, y):
        return m[y % SIZE][x % SIZE] if 0 <= x < SIZE and 0 <= y < SIZE else _outside(index, x, y, noise)

    frames = []
    count = max(len(a_frames), len(b_frames))
    for f in range(count):
        a, b = a_frames[f % len(a_frames)], b_frames[f % len(b_frames)]
        grid = [[a[y][x] if m[y][x] else b[y][x] for x in range(SIZE)] for y in range(SIZE)]
        for y in range(SIZE):
            for x in range(SIZE):
                if m[y][x]:
                    # A: dark side when B is just below (1 or 2 px), light lip elsewhere
                    for depth, color in enumerate(pair.a_dark, start=1):
                        if not is_a(x, y + depth) and all(is_a(x, y + d) for d in range(0, depth)):
                            grid[y][x] = color
                            break
                    else:
                        if pair.a_light and (not is_a(x, y - 1) or not is_a(x - 1, y) or not is_a(x + 1, y)):
                            grid[y][x] = pair.a_light
                elif pair.fringe and _blade(x, y) and (is_a(x, y - 1) or is_a(x - 1, y) or is_a(x + 1, y)):
                    grid[y][x] = pair.fringe  # a blade of grass over the edge
                else:
                    if pair.b_shadow and is_a(x, y - 1):
                        grid[y][x] = pair.b_shadow
                    elif pair.b_edge and (is_a(x - 1, y) or is_a(x + 1, y) or is_a(x, y + 1)):
                        grid[y][x] = pair.b_edge
        frames.append(grid)
    return frames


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


# ------------------------------------------------------------------ write

def main() -> None:
    written = 0
    for pair in PAIRS:
        seed = zlib.crc32(pair.id.encode())
        coarse, fine = PeriodicNoise(seed, 8), PeriodicNoise(seed + 1, 4)

        def noise(x, y):
            return coarse(x, y) * 0.75 + fine(x, y) * 0.25

        a_frames, b_frames = base_frames(pair.upper), base_frames(pair.lower)
        for index in range(16):
            frames = paint(pair, index, a_frames, b_frames, noise)
            sprite = from_pixels(f"terrain.t.{pair.id}@{index}", "tile", frames, ["transition"])
            sprite.save(OUT / pair.id / f"{index:02d}.sprite")
            written += 1
    print(f"{written} sprites written to {OUT.relative_to(REPO).as_posix()}")


if __name__ == "__main__":
    main()
