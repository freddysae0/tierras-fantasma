"""Generator for the terrain pieces drawn over the ground (catalog section 1.3):
the dirt cliff, the wooden bridge and the path marks.

    python tools/art/gen_terrain_props.py

All are 32 x 32 overlays: transparent where the terrain below should show.

The cliff (terrain.cliff_dirt) is a raised plateau of grass. Seen from above
at about 60 degrees, its north, west and east edges are thin lips, and its
south edge shows an earth wall one tile high. Pieces, by name:

    edge_n edge_s edge_w edge_e              plateau tiles on a straight edge
    edge_nw edge_ne edge_sw edge_se          outer corners of the plateau
    inner_nw inner_ne inner_sw inner_se      inner corners (the low ground is diagonal)
    face_left face_mid_a face_mid_b face_right   the earth wall, under the south edge
    face_inner_left face_inner_right         the wall where the cliff turns inwards
    ramp_top ramp_face                       a slope down the cliff

The wall pieces use the same overhang and ledges along x (noise that repeats
every 32 px), so any of them can sit next to any other.
"""

from __future__ import annotations

import math
import random
import zlib

from canvas import Canvas
from gen_transitions import PeriodicNoise
from sprite import REPO, from_pixels

OUT = REPO / "art" / "sprites" / "terrain"
S = 32
CLEAR = "clear"


def rng_for(name: str) -> random.Random:
    return random.Random(zlib.crc32(name.encode()))


def overlay() -> Canvas:
    return Canvas(S, S, CLEAR)


# ------------------------------------------------------------------ cliff: plateau edges

def lip(c: Canvas, side: str, start: int = 0, end: int = S) -> None:
    """The edge of the plateau on one side, from `start` to `end` along it."""
    for i in range(start, end):
        if side == "n":    # back edge: a glimpse of the drop, then the lit grass edge
            c.set(i, 0, "dirt.1"); c.set(i, 1, "grass.1")
            if i % 7 != 3:
                c.set(i, 2, "grass.3")
        elif side == "w":  # lit side: a sliver of earth wall, then the grass edge
            c.set(0, i, "dirt.2"); c.set(1, i, "dirt.3"); c.set(2, i, "grass.1")
            if i % 6 != 2:
                c.set(3, i, "grass.3")
        elif side == "e":  # side in shade: a darker sliver of wall
            c.set(S - 1, i, "dirt.0"); c.set(S - 2, i, "dirt.1"); c.set(S - 3, i, "grass.1")
        elif side == "s":  # front edge, right above the wall: catches the light
            if i % 5 != 1:
                c.set(i, S - 2, "grass.3")
            c.set(i, S - 1, "grass.3" if i % 3 else "grass.4")


def edge(sides: str) -> Canvas:
    c = overlay()
    for side in sides:
        lip(c, side)
    for corner, (x, y) in {"nw": (0, 0), "ne": (S - 1, 0)}.items():
        if set(corner) <= set(sides):
            c.set(x, y, CLEAR)  # round off the outer corner
    return c


def inner(corner: str) -> Canvas:
    """Inner corner: the plateau goes on everywhere but the low ground touches one corner."""
    c = overlay()
    v, h = corner[0], corner[1]
    near = (0, 4) if h == "w" else (S - 4, S)
    lip(c, v, *near)
    lip(c, h, *((0, 4) if v == "n" else (S - 4, S)))
    return c


# ------------------------------------------------------------------ cliff: the earth wall

NOISE = PeriodicNoise(zlib.crc32(b"cliff"), 8)
NOISE_FINE = PeriodicNoise(zlib.crc32(b"cliff-fine"), 4)


def overhang_depth(x: int) -> int:
    return 6 + round(NOISE(x, 0) * 2)


def ledge_y(x: int, base: int) -> int:
    return base + round(NOISE_FINE(x, base) * 1.4)


def wall(seed: str) -> Canvas:
    """A full-width piece of earth wall under the grass overhang.

    Vertical fissures (not horizontal bands, which read as a log), stones and
    hanging roots. The overhang and the foot follow noise that repeats every
    32 px, so every wall piece fits next to any other.
    """
    rng = rng_for(seed)
    c = Canvas(S, S, "dirt.2")
    for x in range(S):
        o = overhang_depth(x)
        for y in range(o):
            c.set(x, y, "grass.2" if y > 0 else "grass.3")
        c.set(x, o - 1, "grass.1")              # underside of the grass overhang
        c.set(x, o, "dirt.1")                    # shadow right under it
        if NOISE_FINE(x, 5) > 0.35:
            c.set(x, o, "grass.1")               # a tuft hanging over the edge
            c.set(x, o + 1, "dirt.1")
        c.set(x, S - 3, "dirt.1")
        c.set(x, S - 2, "dirt.1")
        c.set(x, S - 1, "dirt.0")                # foot of the wall
    for _ in range(rng.randint(3, 4)):           # vertical fissures, lit on their left
        x = rng.randrange(3, S - 3)
        y = overhang_depth(x) + rng.randint(2, 5)
        for i in range(rng.randint(6, 12)):
            xx = x + (1 if i % 5 == 4 else 0)
            if y + i < S - 3:
                c.set(xx - 1, y + i, "dirt.3")
                c.set(xx, y + i, "dirt.1")
    for _ in range(rng.randint(2, 3)):           # stones in the wall, away from the sides
        x, y = rng.randrange(3, S - 6), rng.randrange(12, S - 7)
        c.stamp(x, y, [".hb.", "hbbs", ".ss."], {"h": "rock.4", "b": "rock.3", "s": "dirt.1"})
    for _ in range(rng.randint(1, 2)):           # roots hanging under the grass
        x = rng.randrange(3, S - 3)
        y = overhang_depth(x) + 1
        for i in range(rng.randint(3, 6)):
            c.set(x + (i // 2) % 2, y + i, "wood.1")
    return c


def cut_side(c: Canvas, side: str, seed: str) -> None:
    """End of the wall: transparent outside a rounded, irregular side."""
    rng = rng_for(seed)
    for y in range(S):
        width = 4 + round(NOISE_FINE(0, y) * 1.5) + (2 if y < 4 else 0) + (1 if y > S - 4 else 0)
        width += rng.choice([0, 0, 1])
        for i in range(width):
            x = i if side == "left" else S - 1 - i
            c.set(x, y, CLEAR)
        x = width if side == "left" else S - 1 - width
        c.set(x, y, "dirt.1" if side == "left" else "dirt.0")
        if y < overhang_depth(x):
            c.set(x, y, "grass.1")


def shade_side(c: Canvas, side: str) -> None:
    """Where the cliff turns inwards, the part that sticks out casts a shadow."""
    for y in range(S):
        for i in range(6):
            x = i if side == "left" else S - 1 - i
            here = c.get(x, y)
            if here in ("dirt.2", "dirt.3") and (i < 3 or (x + y) % 2 == 0 and i < 5):
                c.set(x, y, "dirt.1")


def ramp_top() -> Canvas:
    c = edge("s")
    for y in range(S - 6, S):
        for x in range(7, S - 7):
            c.set(x, y, "dirt.4" if y == S - 6 else "dirt.3")
        c.set(6, y, "grass.1"); c.set(S - 7, y, "grass.1")
    return c


def ramp_face() -> Canvas:
    c = wall("ramp_face")
    for y in range(S):
        for x in range(7, S - 7):
            step = (y + 1) % 6
            c.set(x, y, "dirt.4" if step == 0 else "dirt.2" if step == 1 else "dirt.3")
        c.set(6, y, "dirt.1"); c.set(S - 7, y, "dirt.0")  # sides of the cut
    return c


def cliff_pieces() -> dict[str, Canvas]:
    pieces = {f"edge_{s}": edge(s) for s in ("n", "s", "w", "e")}
    pieces |= {f"edge_{c}": edge(c) for c in ("nw", "ne", "sw", "se")}
    pieces |= {f"inner_{c}": inner(c) for c in ("nw", "ne", "sw", "se")}
    left, right = wall("face_left"), wall("face_right")
    cut_side(left, "left", "face_left")
    cut_side(right, "right", "face_right")
    inner_left, inner_right = wall("face_inner_left"), wall("face_inner_right")
    shade_side(inner_left, "left")
    shade_side(inner_right, "right")
    pieces |= {
        "face_left": left, "face_mid_a": wall("face_mid_a"), "face_mid_b": wall("face_mid_b"),
        "face_right": right, "face_inner_left": inner_left, "face_inner_right": inner_right,
        "ramp_top": ramp_top(), "ramp_face": ramp_face(),
    }
    return pieces


# ------------------------------------------------------------------ wooden bridge

def bridge(direction: str, part: str) -> Canvas:
    """Horizontal bridges cross from west to east; vertical ones, north to south.
    part: start, mid or end. Planks run across the way; rails on both sides;
    the deck casts a shadow on the water below it."""
    c = overlay()

    def put(u, v, name):  # u along the bridge, v across it
        if direction == "h":
            c.set(u, v, name)
        else:
            c.set(v, u, name)

    lo, hi = 7, 24  # the deck across the way
    for u in range(S):
        for v in range(lo, hi + 1):
            gap = u % 5 == 4
            name = "wood.1" if gap else "wood.4" if u % 5 == 0 else "wood.3"
            if v in (lo, hi):
                name = "wood.1"
            put(u, v, name)
        for rail_v, lit in ((lo - 3, True), (hi + 1, False)):  # rails
            put(u, rail_v, "wood.4" if lit else "wood.3")
            put(u, rail_v + 1, "wood.2")
            put(u, rail_v + 2, "wood.1")
        put(u, hi + 4, "shadow")  # shadow of the deck on the water
        put(u, hi + 5, "shadow")
    posts = {"start": [1, 16], "mid": [14], "end": [14, 29]}[part]
    for p in posts:
        for v0 in (lo - 5, hi):
            for du in range(3):
                for dv in range(5):
                    name = "wood.4" if dv == 0 else "wood.1" if du == 2 else "wood.2"
                    put(p + du, v0 + dv, name)
    if part in ("start", "end"):  # the land end of the deck is a little worn
        u = 0 if part == "start" else S - 1
        for v in range(lo, hi + 1):
            put(u, v, "wood.1")
    return c


# ------------------------------------------------------------------ path marks

def path_marks() -> dict[str, Canvas]:
    """Ground decals for paths. Marks are dents: dark at the top, light at the bottom."""
    marks: dict[str, Canvas] = {}

    def dent(c, x, y, w, h):
        for dx in range(w):
            c.set(x + dx, y, "dirt.1")
            for dy in range(1, h - 1):
                c.set(x + dx, y + dy, "dirt.2")
            c.set(x + dx, y + h - 1, "dirt.4")

    c = overlay()
    for i, (x, y) in enumerate([(9, 26), (17, 21), (10, 15), (18, 10), (11, 4)]):
        dent(c, x, y, 3, 4)
    marks["footprints_v"] = c
    c = overlay()
    for x, y in [(2, 12), (8, 17), (14, 12), (20, 17), (26, 12)]:
        dent(c, x, y, 4, 3)
    marks["footprints_h"] = c
    c = overlay()
    for x, y in [(6, 5), (18, 9), (7, 19), (19, 23)]:  # hooves: a U open at the top
        c.stamp(x, y, ["d..d", "d..d", ".dd.", ".ll."], {"d": "dirt.1", "l": "dirt.4"})
    marks["hoofprints"] = c
    for name, horizontal in (("ruts_h", True), ("ruts_v", False)):
        c = overlay()
        rng = rng_for(name)
        for track in (8, 20):
            breaks = {rng.randrange(S) for _ in range(3)}
            for i in range(S):
                if i in breaks:
                    continue  # the rut fades where the ground is harder
                for d, color in enumerate(["dirt.1", "dirt.2", "dirt.2", "dirt.4"]):
                    if horizontal:
                        c.set(i, track + d, color)
                    else:
                        c.set(track + d, i, "dirt.1" if d == 0 else color)
        marks[name] = c
    c = overlay()
    for track in (9, 21):
        for i in range(S):
            for d, color in enumerate(["dirt.1", "dirt.2", "dirt.4"]):
                c.set(i, track + d, color)
                if not (9 <= i <= 11 or 21 <= i <= 23):
                    c.set(track + d, i, color)
    marks["ruts_cross"] = c
    return marks


# ------------------------------------------------------------------ other cliffs, by recolouring

# The other cliffs share the dirt cliff's drawing; only the materials change.
# Each map says which palette name replaces which (grass = the top, dirt = the wall).
CLIFF_MATERIALS = {
    "cliff_rock": {**{f"grass.{i}": f"rock.{min(i + 1, 5)}" for i in range(6)},
                   **{f"dirt.{i}": f"rock.{i}" for i in range(6)},
                   "wood.1": "rock.1", "rock.3": "rock.4", "rock.4": "rock.5"},
    "cliff_snow": {**{f"grass.{i}": f"snow.{min(i + 1, 5)}" for i in range(6)},
                   **{f"dirt.{i}": f"rock.{i}" for i in range(6)},
                   "wood.1": "snow.2", "rock.3": "snow.3", "rock.4": "snow.4"},
    "cliff_basalt": {**{f"grass.{i}": f"ash.{min(i + 1, 5)}" for i in range(6)},
                     **{f"dirt.{i}": f"basalt.{i}" for i in range(6)},
                     "wood.1": "lava.2", "rock.3": "basalt.4", "rock.4": "basalt.5"},
    "cliff_cave": {**{f"grass.{i}": f"cave.{i}" for i in range(6)},
                   **{f"dirt.{i}": f"cave.{min(i + 1, 5)}" for i in range(6)},
                   "wood.1": "cave.0", "rock.3": "cave.4", "rock.4": "cave.5"},
}


def recolour(canvas: Canvas, mapping: dict[str, str]) -> Canvas:
    out = canvas.copy()
    out.cells = [[mapping.get(name, name) for name in row] for row in out.cells]
    return out


# ------------------------------------------------------------------ waterfall (animated)

def falling_water(x: int, y: int, f: int, strands: list[tuple[str, int, int]]) -> str:
    """The colour of the falling water. It moves down 8 px per frame and repeats
    every 32 px, so it runs on from one tile to the next and the loop has no jump."""
    shade, phase, length = strands[x]
    return shade if (y - f * 8 + phase) % 32 < length else "water.2"


def waterfall(part: str) -> list[list[list[str]]]:
    """head (the river going over the edge), body (falling water) and foot (foam
    on the pool). The water fills the tile from side to side, and the pattern
    wraps around, so a fall may be as many tiles wide as needed."""
    rng = rng_for("waterfall")
    strands: list[tuple[str, int, int]] = []       # one per column; some are two or three columns wide
    while len(strands) < S:
        shade = rng.choice(["water.1", "water.3", "water.3", "water.4", "water.4", "water.5"])
        phase, length = rng.randrange(32), rng.randrange(8, 20)
        for i in range(rng.choice((1, 2, 2, 3))):
            strands.append((shade, phase + rng.randint(-3, 3), length))
    strands = strands[:S]
    lip = [4 + round(1.2 * math.sin(x / S * math.tau * 2) + 0.8 * math.sin(x / S * math.tau * 5)) for x in range(S)]
    # foam: heaps where the water lands, and flecks that drift away on the pool
    puffs = [(i * S / 9 + rng.uniform(-1.2, 1.2), 23.5 + (-1) ** i * rng.uniform(0.5, 2.5), rng.uniform(2.4, 4.6),
              rng.randrange(4)) for i in range(9)]
    puffs += [(x, rng.uniform(28.5, 30), rng.uniform(1.2, 1.9), rng.randrange(4)) for x in (3, 11, 18, 28)]
    frames = []
    for f in range(4):
        c = overlay()
        for x in range(S):
            for y in range(S if part != "foot" else 24):
                c.set(x, y, falling_water(x, y, f, strands))
            if part == "head":
                for y in range(lip[x]):
                    c.set(x, y, "water.3")
                c.set(x, lip[x], "water.4")
                c.set(x, lip[x] + 1, "water.5")     # the edge where it tips over
        if part == "foot":
            # rings on the pool, opening away from the fall
            for x in range(S):
                y = 29 + round(1.3 * math.sin(x / S * math.tau * 2 + 1)) + f % 2
                if (x + f * 2) % 16 < 9 and y < S:
                    c.set(x, y, "water.4")
            for layer, (grow, name) in enumerate(((0.9, "water.5"), (0.0, "bloom_white.2"), (-1.3, "bloom_white.3"))):
                for px, py, r, beat in puffs:
                    r, py = r + grow + (0.5 if (f + beat) % 4 < 2 else -0.2), py - (f + beat) % 4 * 0.6
                    if layer == 2:
                        px, py = px - 0.5, py - 0.6       # lit from above, a little from the left
                    for y in range(int(py - r), int(py + r) + 2):
                        for x in range(int(px - r) - 1, int(px + r) + 2):
                            if y < S and (x + 0.5 - px) ** 2 + (y + 0.5 - py) ** 2 <= r * r:
                                c.set(x % S, y, name)
        frames.append(c.rows())
    return frames


# ------------------------------------------------------------------ stone stairs

def stairs(kind: str) -> Canvas:
    """32 x 64 flights of steps up a cliff face: single, or the left/right half
    of a wide flight. Each step: lit tread on top, darker riser below."""
    c = Canvas(S, 64, CLEAR)
    left = 3 if kind in ("single", "wide_left") else 0
    right = S - 4 if kind in ("single", "wide_right") else S
    for y in range(64):
        step = y % 8
        for x in range(left, right):
            name = "flagstone.4" if step == 0 else "flagstone.3" if step < 3 else "flagstone.2" if step < 7 else "flagstone.0"
            c.set(x, y, name)
    if kind in ("single", "wide_left"):
        for y in range(64):
            c.set(left - 1, y, "flagstone.0"); c.set(left - 2, y, "flagstone.1"); c.set(left - 3, y, "flagstone.2")
    if kind in ("single", "wide_right"):
        for y in range(64):
            c.set(right, y, "flagstone.0"); c.set(right + 1, y, "flagstone.0"); c.set(right + 2, y, "flagstone.1")
    return c


STONE_BRIDGE = {"wood.1": "flagstone.0", "wood.2": "flagstone.1", "wood.3": "flagstone.2", "wood.4": "flagstone.4"}


# ------------------------------------------------------------------ write

def main() -> None:
    count = 0
    for name, canvas in cliff_pieces().items():
        from_pixels(f"terrain.cliff_dirt@{name}", "tile", [canvas.rows()], ["overlay"]).save(OUT / "cliff_dirt" / f"{name}.sprite")
        count += 1
    dirt_cliff = cliff_pieces()
    for material, mapping in CLIFF_MATERIALS.items():
        for name, canvas in dirt_cliff.items():
            from_pixels(f"terrain.{material}@{name}", "tile", [recolour(canvas, mapping).rows()], ["overlay"]).save(OUT / material / f"{name}.sprite")
            count += 1
    for direction in ("h", "v"):
        for part in ("start", "mid", "end"):
            sprite = from_pixels(f"terrain.bridge_wood@{direction}_{part}", "tile", [bridge(direction, part).rows()], ["overlay"])
            sprite.save(OUT / "bridge_wood" / f"{direction}_{part}.sprite")
            stone = from_pixels(f"terrain.bridge_stone@{direction}_{part}", "tile", [recolour(bridge(direction, part), STONE_BRIDGE).rows()], ["overlay"])
            stone.save(OUT / "bridge_stone" / f"{direction}_{part}.sprite")
            count += 2
    for part in ("head", "body", "foot"):
        from_pixels(f"terrain.waterfall@{part}", "tile", waterfall(part), ["overlay"]).save(OUT / "waterfall" / f"{part}.sprite")
        count += 1
    for kind in ("single", "wide_left", "wide_right"):
        from_pixels(f"terrain.stairs_stone@{kind}", "object", [stairs(kind).rows()], ["ground-decal"]).save(OUT / "stairs_stone" / f"{kind}.sprite")
        count += 1
    for name, canvas in path_marks().items():
        from_pixels(f"terrain.path_decal@{name}", "object", [canvas.rows()], ["ground-decal"]).save(OUT / "path_decal" / f"{name}.sprite")
        count += 1
    print(f"{count} sprites written")


if __name__ == "__main__":
    main()
