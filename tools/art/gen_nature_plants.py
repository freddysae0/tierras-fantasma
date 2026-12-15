"""Generator for the bushes, plants and small decoration of catalog section 2.2.

    python tools/art/gen_nature_plants.py   # rewrites art/sprites/nature/plants/*.sprite

Each piece is a 32 x 32 object (the big bush is 64 x 64) with a small cast
shadow. Pieces with "3 seed" are three drawings from the same recipe with a
different seed (`id@0`, `id@1`, `id@2`); seasons and flower colours are
palette variants inside the sprite. Only the big bush blocks the way.
"""

from __future__ import annotations

import math

from canvas import Canvas
from gen_nature_lib import (CLEAR, SHADOW, Blob, Style, bend, despeckle, leaf, name, outline, paint_over, rng_for,
                            save, shade, shadow_ellipse, stroke, thick_line)
from gen_nature_trees import leaf_crown

SEASONS = {"autumn": {"leaf": "leaf_autumn", "nature_leafcap": "leaf_autumn"},
           "snow": {"nature_leafcap": "nature_snow"}}


def piece(size: int = 32) -> Canvas:
    return Canvas(size, size)


# ------------------------------------------------------------------ bushes

def bush(seed: int) -> Canvas:
    c = piece()
    rx, ry = [(12, 9), (13, 10), (11, 10)][seed]
    shadow_ellipse(c, 17, 27, rx, 3.5)
    leaf_crown(c, (16, 27 - ry, rx, ry), "leaf", "nature_leafcap", 5.5, 4, f"bush{seed}", leafy=0.3, scale=3)
    return c


def bush_big() -> Canvas:
    c = piece(64)
    shadow_ellipse(c, 34, 55, 27, 6)
    leaf_crown(c, (32, 35, 29, 23), "leaf", "nature_leafcap", 9, 7, "bush_big", leafy=0.3)
    return c


def berry_bush(ripe: bool) -> Canvas:
    c = piece()
    shadow_ellipse(c, 17, 27, 13, 3.5)
    leaf_crown(c, (16, 17, 13, 10), "leaf", None, 5.5, 5, "berry_bush", leafy=0.35, scale=3, offset=-0.18,
               bumps=0.32)
    rng = rng_for("berries")
    spots = [(7, 12), (13, 9), (20, 11), (24, 16), (10, 18), (17, 16), (21, 21), (8, 23), (14, 22)]
    for x, y in spots:
        if ripe:
            for dx, dy in ((0, 0), (2, 1), (1, 2))[: rng.randint(2, 3)]:
                c.stamp(x + dx, y + dy, ["hh", "dd"], {"h": "nature_nightshade.5", "d": "nature_nightshade.2"})
        elif rng.random() < 0.35:   # a few berries still green
            c.stamp(x, y, ["hh", "dd"], {"h": "leaf.5", "d": "leaf.3"})
    return c


# ------------------------------------------------------------------ grasses

def blades(c: Canvas, seed_name: str, count: int, ramp: str, heights: tuple[int, int], sway: float = 0.0,
           base: int = 28, spread: tuple[int, int] = (6, 26), broken: bool = False) -> None:
    """Grass blades from the ground up: dark foot, lit tip. Back blades first, darker."""
    rng = rng_for(seed_name)
    specs = sorted((rng.uniform(*spread), rng.randint(*heights), rng.uniform(-3.5, 3.5), rng.random())
                   for _ in range(count))
    specs.sort(key=lambda s: s[3])  # random depth order
    for k, (x, h, lean, depth) in enumerate(specs):
        back = depth < 0.4
        tip = 3 if back else 4
        if not back and depth > 0.8:
            tip = 5
        foot = base - (1 if back else 0)
        pts = bend(x, foot, x + lean, foot - h, sway * (h / max(heights)) + (lean * 0.3))
        if broken and depth > 0.85:   # a dry blade folded halfway
            mid = pts[2]
            pts = pts[:3] + [(mid[0] + 3 * (1 if lean > 0 else -1), mid[1] + 2)]
        stroke(c, pts, [name(ramp, 1), name(ramp, 2 if back else 3), name(ramp, tip)])
        lower = pts[: len(pts) // 2 + 1]
        stroke(c, [(px - 1, py) for px, py in lower], [name(ramp, 1), name(ramp, 2)])


def tall_grass(seed: int, frame: int) -> Canvas:
    c = piece()
    shadow_ellipse(c, 16, 28, 11, 2.5)
    blades(c, f"tall_grass{seed}", 11 + seed, "grass", (12, 22), sway=2.2 if frame else 0.0)
    return c


def dead_grass(seed: int) -> Canvas:
    c = piece()
    shadow_ellipse(c, 16, 28, 10, 2.5)
    blades(c, f"dead_grass{seed}", 10 + seed, "nature_drygrass", (7, 15), sway=1.5, broken=True)
    return c


def reeds(seed: int) -> Canvas:
    c = piece()
    shadow_ellipse(c, 16, 29, 9, 2)
    rng = rng_for(f"reeds{seed}")
    blades(c, f"reed-leaves{seed}", 6, "leaf", (10, 16), sway=3, base=29, spread=(8, 24))
    for k in range(3 + seed % 2):   # stems with a brown head
        x = 9 + k * 5 + rng.randint(-1, 1)
        top = rng.randint(3, 9)
        stroke(c, [(x, 29), (x + rng.uniform(-1, 1), top)], ["leaf.1", "leaf.2", "leaf.3"])
        c.stamp(x - 1, top + 2, ["hd", "bd", "bd", "bd", "bd", "ad"],
                {"h": "wood.4", "b": "wood.3", "d": "wood.1", "a": "wood.2"})
        c.set(x - 1, top, "leaf.3"); c.set(x - 1, top + 1, "leaf.2")
    return c


# ------------------------------------------------------------------ flowers and small plants

def flowers() -> Canvas:
    c = piece()
    shadow_ellipse(c, 16, 27, 11, 3)
    for k, (x, a) in enumerate(((10, -2.3), (13, -1.9), (19, -1.2), (22, -0.8), (16, -1.6), (8, -2.7), (24, -0.4))):
        leaf(c, x, 27, a, 7, 3, "leaf", 4, 3, 2)
    outline(c, 1)
    despeckle(c)
    heads = ((9, 13), (15, 9), (21, 12), (12, 18), (19, 18), (25, 17), (6, 19))
    for x, y in heads:
        stroke(c, [(x + 1, y + 2), (x + 1, 26)], ["leaf.2", "leaf.1"])
    for x, y in heads:
        c.stamp(x, y - 1, [".t.", "pcp", ".d."], {"t": "bloom_white.3", "p": "bloom_white.2",
                                                    "c": "bloom_yellow.1", "d": "bloom_white.1"})
    return c


def water_lily(seed: int) -> Canvas:
    c = piece()
    rng = rng_for(f"lily{seed}")
    pads = [((10, 12, 7, 4.5), (20, 21, 6, 4), (24, 9, 4.5, 3)),
            ((15, 16, 8, 5), (6, 24, 4.5, 3)),
            ((9, 20, 6, 4), (21, 14, 7, 4.5), (12, 8, 4, 3), (24, 25, 4, 2.5))][seed]
    for cx, cy, rx, ry in pads:
        notch = rng.uniform(0, 2 * math.pi)
        for y in range(int(cy - ry - 1), int(cy + ry + 2)):
            for x in range(int(cx - rx - 1), int(cx + rx + 2)):
                dx, dy = (x + 0.5 - cx) / rx, (y + 0.5 - cy) / ry
                if dx * dx + dy * dy > 1:
                    continue
                a = math.atan2(dy, dx)
                if abs((a - notch + math.pi) % (2 * math.pi) - math.pi) < 0.32 and dx * dx + dy * dy > 0.04:
                    continue
                v = -dx * 0.5 - dy * 0.8
                c.set(x, y, name("leaf", 4 if v > 0.45 else 3 if v > -0.35 else 2))
        outline(c, 1)
    if seed != 1:
        x, y = (pads[0][0] - 2, pads[0][1] - 3)
        c.stamp(x, y, [".t.t.", "tptpt", "ppyp.", ".ddd."],
                {"t": "bloom_white.3", "p": "flower.3", "y": "bloom_yellow.2", "d": "flower.2"})
    return c


def mushroom(c: Canvas, x: int, base: int, w: int, cap: str, spots: bool = False, dim: bool = False) -> None:
    """One mushroom: a stem and a domed cap lit from the top-left (`dim`: one step darker)."""
    d = 1 if dim else 0
    stem_h = max(2, w // 2)
    sw = max(2, w // 3)
    sx = x + (w - sw) // 2
    for yy in range(base - stem_h, base + 1):
        for xx in range(sx, sx + sw):
            c.set(xx, yy, name("sand", (3 if xx == sx else 2 if xx < sx + sw - 1 else 1) - d))
    top = base - stem_h - max(2, w // 2)
    rx, ry = w / 2, max(2, w // 2) + 0.5
    for yy in range(top, base - stem_h + 1):
        for xx in range(x, x + w):
            dx = (xx + 0.5 - (x + rx)) / rx
            dy = (yy + 0.5 - (base - stem_h + 0.5)) / ry
            if dx * dx + dy * dy <= 1 and dy <= 0:
                v = -dx * 0.6 - dy * 0.9
                i = 4 if v > 0.8 else 3 if v > 0.35 else 2
                if yy == base - stem_h:
                    i = 1
                c.set(xx, yy, name(cap, i - d))
    if spots and w >= 5:
        c.set(x + w // 3, top + 1, "bloom_white.3")
        c.set(x + 2 * w // 3, top + 2, "bloom_white.3")


def mushrooms(seed: int) -> Canvas:
    c = piece()
    shadow_ellipse(c, 16, 26, 10, 3)
    if seed == 0:
        for x, base, w in ((7, 25, 8), (16, 26, 6), (21, 24, 5)):
            mushroom(c, x, base, w, "nature_mushcap")
    elif seed == 1:
        for x, base, w in ((8, 24, 9), (18, 26, 7), (5, 27, 4)):
            mushroom(c, x, base, w, "flower", spots=True)
    else:
        c.stamp(6, 24, ["..mmmmmmmmmmm...", ".mlllmmlllmmmm..", "mmmmmmmmmmmmmmm."],
                {"m": "nature_moss.2", "l": "nature_moss.3"})
        for x, base, w in ((7, 24, 4), (11, 23, 5), (16, 24, 4), (20, 23, 4)):
            mushroom(c, x, base, w, "nature_mushcap")
    outline(c, 0)
    return c


def fern(seed: int) -> Canvas:
    c = piece()
    shadow_ellipse(c, 16, 27, 11, 3)
    rng = rng_for(f"fern{seed}")
    angles = [-2.75 + k * 2.2 / (5 + seed) + rng.uniform(-0.1, 0.1) for k in range(6 + seed)]
    fronds = sorted(((a, rng.uniform(12, 15)) for a in angles), key=lambda f: -abs(f[0] + 1.57))
    for k, (a, length) in enumerate(fronds):
        back = k < 2
        x0, y0 = 16, 26
        pts = []
        for s in range(int(length) + 1):
            t = s / length
            droop = t * t * 2.5  # the tip of the frond arches down
            pts.append((x0 + math.cos(a) * s, y0 + math.sin(a) * s + droop))
        stroke(c, pts, ["leaf.1", "leaf.2"] if back else ["leaf.1", "leaf.2", "leaf.3"])
        for s in range(2, len(pts) - 1, 3):
            px, py = pts[s]
            size = max(1, int(3.5 * (1 - s / len(pts))) + 1)
            nx, ny = -math.sin(a), math.cos(a)
            for side, shade_i in ((1, 3 if back else 4), (-1, 2 if back else 3)):
                for q in range(1, size + 1):
                    c.set(round(px + nx * q * side - 0.5), round(py + ny * q * side + q * 0.4 - 0.5),
                          name("leaf", shade_i))
    return c


def cactus_shrub(seed: int) -> Canvas:
    """Thorny steppe scrub: a dark tangle with small grey-green leaf tufts and pale thorns."""
    c = piece()
    shadow_ellipse(c, 16, 27, 11, 3)
    rng = rng_for(f"scrub{seed}")
    if seed == 2:   # a sparse broom of thorny stems
        for k in range(9):
            x0 = 12 + k
            x1 = 16 + (k - 4) * 2.6 + rng.uniform(-1, 1)
            y1 = rng.randint(5, 12) + abs(k - 4)
            stroke(c, bend(x0, 27, x1, y1, rng.uniform(-2, 2), 3), ["nature_scrub.1", "nature_scrub.2", "nature_scrub.3"])
            c.stamp(round(x1) - 1, y1 - 1, ["hl", "lm"], {"h": "nature_scrub.5", "l": "nature_scrub.4",
                                                         "m": "nature_scrub.3"})
            c.set(round(x1) + 1, y1 + 3, "sand.4")
        return c
    core = Canvas(32, 32)
    shade(core, [Blob(16, 19, 11, 8, seed, bumps=0.35, lobe=3)], Style("nature_scrub", leafy=0.2, scale_w=4,
                                                                       scale_h=4, offset=-0.2), seed)
    paint_over(c, core)
    for k in range(7):
        a = -math.pi + 0.3 + k * (math.pi - 0.6) / 6 + rng.uniform(-0.15, 0.15)
        x1, y1 = 16 + math.cos(a) * 13, 25 + math.sin(a) * 12
        stroke(c, [(16, 26), ((16 + x1) / 2, (26 + y1) / 2 + 1), (x1, y1)], ["nature_scrub.1", "nature_scrub.2"])
        c.set(round(x1 - 0.5), round(y1 - 1.5), "sand.4")      # thorn at the tip
    for x, y in ((9, 15), (15, 12), (21, 14), (12, 20), (19, 19), (24, 19)):
        c.stamp(x, y, [".h", "lm"], {"h": "nature_scrub.5", "l": "nature_scrub.4", "m": "nature_scrub.3"})
        if seed == 1:
            c.set(x + 1, y - 1, "bloom_yellow.3"); c.set(x + 2, y - 1, "bloom_yellow.3")
    despeckle(c)
    return c


# ------------------------------------------------------------------ otherworld, snow, bones, beach

def crystal(c: Canvas, x: float, base: int, w: int, h: int, lean: float, ramp: str = "veil") -> None:
    """A crystal prism: lit left face, dark right face, bright pointed tip."""
    tip = max(2, round(w * 0.9))
    for yy in range(base - h - tip, base + 1):
        rise = base - yy
        cx = x + lean * rise
        half = w / 2 if rise <= h else w / 2 * (1 - (rise - h) / tip)
        for xx in range(math.floor(cx - half), math.ceil(cx + half)):
            u = (xx + 0.5 - cx) / max(half, 0.5)
            if abs(u) > 1.01:
                continue
            i = 4 if u < -0.15 else 2
            if rise > h:
                i = 5 if u < 0.2 else 3
            c.set(xx, yy, name(ramp, i))


def breach_crystal(seed: int) -> Canvas:
    c = piece()
    shadow_ellipse(c, 16, 27, 11, 3)
    sets = [((14, 26, 5, 12, -0.15), (20, 27, 4, 7, 0.25), (9, 27, 3, 5, -0.4)),
            ((16, 26, 6, 15, 0.0), (10, 27, 3, 6, -0.35), (22, 27, 3, 4, 0.4)),
            ((11, 26, 4, 9, -0.25), (18, 26, 5, 11, 0.12), (24, 27, 3, 6, 0.35), (6, 27, 2, 3, -0.5))][seed]
    for spec in sorted(sets, key=lambda s: s[3]):
        crystal(c, *spec)
    outline(c, 1)
    c.stamp(5, 26, ["..ab....ab.ab..ba.", ".aabb.dd.abbb.bba.", "..dd......dd...d.."],
            {"a": "rock.3", "b": "rock.2", "d": "dirt.0"})
    return c


def snowdrift(seed: int) -> Canvas:
    c = piece()
    shadow_ellipse(c, 17, 27, 13, 3)
    rng = rng_for(f"drift{seed}")
    if seed == 1:
        thick_line(c, 20, 20, 25, 9, 2, 1, "wood")
        stroke(c, [(23, 13), (27, 11)], ["wood.2"])
    if seed == 2:
        c.stamp(19, 17, [".hb.", "hbbs", "bbss"], {"h": "rock.4", "b": "rock.3", "s": "rock.2"})
    blobs = [Blob(rng.uniform(12, 20), 22 - k * 3, rng.uniform(10, 13) - k * 3, rng.uniform(8, 9) - k * 2, k,
                  bumps=0.1, lobe=6) for k in range(2 + seed % 2)]
    for b in blobs:
        b.cx = max(b.cx, 1 + b.rx * 1.1)
        b.flat_bottom = (27 - b.cy) / b.ry
    layer = Canvas(32, 32)
    shade(layer, sorted(blobs, key=lambda b: b.cy), Style("nature_snow", gaps=True, offset=-0.3, outline=None), seed)
    for y in range(32):   # outline the lower edge only: the top of the snow stays bright
        for x in range(32):
            v = layer.get(x, y)
            if v != CLEAR and layer.get(x, y + 1) in (CLEAR, None):
                layer.set(x, y, "nature_snow.0")
            elif v != CLEAR and (layer.get(x + 1, y) == CLEAR or layer.get(x - 1, y) == CLEAR) and y > 21:
                layer.set(x, y, "nature_snow.1")
    paint_over(c, layer)
    return c


def bone(c: Canvas, x0, y0, x1, y1) -> None:
    thick_line(c, x0, y0, x1, y1, 2, 2, "nature_bone")
    for x, y in ((x0, y0), (x1, y1)):
        c.stamp(round(x) - 1, round(y) - 1, ["hm", "md"], {"h": "nature_bone.5", "m": "nature_bone.3",
                                                         "d": "nature_bone.2"})


SKULL = [
    "oo............oo",
    "hho..........ohh",
    ".hhho......ohhd.",
    "...ohowwwwmohd..",
    "....owwwwwmmo...",
    "....oeewwmeeo...",
    "....oeewwmeeo...",
    ".....owwwmmo....",
    ".....owmmmdo....",
    "......owmdo.....",
    "......odedo.....",
    ".......ooo......",
]


def bones(seed: int) -> Canvas:
    c = piece()
    shadow_ellipse(c, 16, 26, 12, 3)
    colors = {"o": "nature_bone.1", "h": "nature_bone.4", "d": "nature_bone.2", "w": "nature_bone.5",
              "m": "nature_bone.3", "e": "nature_bone.0"}
    if seed == 0:
        c.stamp(8, 12, SKULL, colors)
        bone(c, 4, 25, 11, 23)
    elif seed == 1:   # a rib cage
        stroke(c, [(5, 16), (27, 15)], ["nature_bone.4", "nature_bone.3"])
        for k, x in enumerate(range(8, 26, 4)):
            stroke(c, bend(x, 16, x - 1, 25, 3, 3), ["nature_bone.4", "nature_bone.3", "nature_bone.2"])
            stroke(c, bend(x + 1, 15, x + 2, 9, 2, 3), ["nature_bone.5", "nature_bone.4"])
        outline(c, 1)
    else:
        bone(c, 5, 19, 19, 9)
        bone(c, 8, 9, 24, 18)
        c.stamp(19, 19, [".oooo.", "owwwmo", "oewemo", "owwmdo", ".omdo."], colors)
    return c


def shells(seed: int) -> Canvas:
    c = piece()
    shadow_ellipse(c, 16, 25, 11, 3)
    scallop = ["..ooo..", ".ohwho.", "ohwhwho", "ohwhwho", "ohwhwho", ".odddo.", "..odo.."]
    fan = {"o": "flower.2", "w": "flower.4", "h": "flower.3", "m": "flower.2", "d": "flower.1"}
    conch = [".oo..", "owmo.", "owmmo", ".omdo", "..oo."]
    cc = {"o": "nature_bone.1", "w": "nature_bone.5", "m": "nature_bone.3", "d": "nature_bone.2"}
    star = ["...o...", "..ohh..", "oohhhoo", ".ohhho.", "..hhh..", ".oh.ho.", ".o...o."]
    sc = {"o": "fire.1", "h": "fire.3", "c": "fire.4"}
    weed = {"g": "nature_moss.2", "l": "nature_moss.3", "d": "nature_moss.1"}
    if seed == 0:
        c.stamp(7, 17, scallop, fan)
        c.stamp(18, 20, conch, cc)
        c.stamp(14, 23, ["ww.", "wmd"], {"w": "nature_bone.4", "m": "nature_bone.3", "d": "nature_bone.1"})
    elif seed == 1:
        c.stamp(12, 17, star, sc)
        c.stamp(5, 22, [".hb.", "hbbs", ".ss."], {"h": "rock.4", "b": "rock.3", "s": "rock.1"})
        c.stamp(23, 21, ["hb.", "bbs"], {"h": "rock.4", "b": "rock.3", "s": "rock.1"})
    else:
        c.stamp(4, 17, ["..ll...ll....", ".llg..llg..l.", "llgg.llgg.llg", "lggd.lggd.lgg",
                        "ggdd.ggdd.ggd", ".gddgggddggd.", ".gdddgddddgd.", "..dddddddddd."], weed)
        c.stamp(19, 18, scallop, fan)
    return c


def main():
    for seed in range(3):
        save(f"nature.bush@{seed}", f"plants/bush@{seed}.sprite", [bush(seed)], variants=SEASONS)
    save("nature.bush_big", "plants/bush_big.sprite", [bush_big()], ["blocks"], SEASONS, "circle 32,48,12")
    save("nature.berry_bush@ripe", "plants/berry_bush@ripe.sprite", [berry_bush(True)])
    save("nature.berry_bush@empty", "plants/berry_bush@empty.sprite", [berry_bush(False)])
    save("nature.flowers", "plants/flowers.sprite", [flowers()],
         variants={"yellow": {"bloom_white": "bloom_yellow"}, "blue": {"bloom_white": "bloom_blue"},
                   "red": {"bloom_white": "flower"}})
    recipes = {"tall_grass": None, "reeds": reeds, "water_lily": water_lily, "mushrooms": mushrooms,
               "fern": fern, "cactus_shrub": cactus_shrub, "dead_grass": dead_grass,
               "breach_crystal": breach_crystal, "snowdrift": snowdrift, "bones": bones, "shells": shells}
    for kind, recipe in recipes.items():
        for seed in range(3):
            frames = [tall_grass(seed, 0), tall_grass(seed, 1)] if recipe is None else [recipe(seed)]
            save(f"nature.{kind}@{seed}", f"plants/{kind}@{seed}.sprite", frames)
    print("plants written")


if __name__ == "__main__":
    main()
