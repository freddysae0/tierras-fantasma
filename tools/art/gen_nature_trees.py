"""Generator for the trees of catalog section 2.1 (nature.oak ... nature.log).

    python tools/art/gen_nature_trees.py   # rewrites art/sprites/nature/trees/*.sprite

A tree is a crown of leaf clumps over a trunk, with its cast shadow on the
ground. The crown is drawn with the leaf ramp and its top-facing lit parts
with a "cap" ramp of the same colors, so the seasons are palette variants:
autumn swaps both to the autumn ramp, snow swaps only the cap to snow.
Every tree blocks the way with a circle at the foot of the trunk.
"""

from __future__ import annotations

import math
import random
import zlib

from canvas import Canvas
from gen_nature_lib import (CLEAR, SHADOW, Blob, Style, Tier, index_of, name, outline, paint_over,
                            rng_for, save, shade, shadow_ellipse, thick_line, trunk)

SNOW = "nature_snow"


def seed_of(text: str) -> int:
    return zlib.crc32(text.encode()) % 1000


def crown_clumps(rng, cx, cy, rx, ry, size, count, seed, squash=0.86, bumps=0.22):
    """Leaf clumps spread inside an ellipse, sorted back (top) to front (bottom)."""
    clumps = []
    tries = 0
    while len(clumps) < count and tries < 5000:
        tries += 1
        a = rng.uniform(0, 2 * math.pi)
        d = math.sqrt(rng.random()) * 0.78
        x, y = cx + math.cos(a) * d * (rx - size * 0.7), cy + math.sin(a) * d * (ry - size * 0.7)
        if all((x - c.cx) ** 2 + (y - c.cy) ** 2 > (size * 0.95) ** 2 for c in clumps):
            r = size * rng.uniform(0.85, 1.1)
            clumps.append(Blob(x, y, r, r * squash, seed + len(clumps), bumps=bumps, lobe=4.5))
    # the rim: clumps on the outline of the crown so its edge is lumpy
    rim = max(8, int(2 * math.pi * (rx + ry) / 2 / (size * 1.25)))
    for k in range(rim):
        a = 2 * math.pi * k / rim + rng.uniform(-0.15, 0.15)
        x = cx + math.cos(a) * (rx - size * 0.8)
        y = cy + math.sin(a) * (ry - size * 0.8)
        r = size * rng.uniform(0.75, 0.95)
        clumps.append(Blob(x, y, r, r * squash, seed + 100 + k, bumps=bumps + 0.03, lobe=4.5))
    clumps.sort(key=lambda b: (b.cy, b.cx))
    # a body behind everything, so there are no holes between the clumps
    clumps.insert(0, Blob(cx, cy + ry * 0.05, rx * 0.8, ry * 0.8, seed + 999, bumps=0.12, lobe=6))
    return clumps


def leaf_crown(c: Canvas, crown, leaf, cap, size, count, seed_name, leafy=0.3, scale=4,
               squash=0.86, bumps=0.22, offset=0.0) -> None:
    cx, cy, rx, ry = crown
    clumps = crown_clumps(rng_for(seed_name), cx, cy, rx, ry, size, count, seed_of(seed_name), squash, bumps)
    style = Style(leaf, cap, leafy=leafy, global_shape=Blob(cx, cy, rx, ry), global_mix=0.55,
                  scale_w=scale, scale_h=scale, offset=offset)
    leaves = Canvas(c.width, c.height)
    shade(leaves, clumps, style, seed_of(seed_name))
    paint_over(c, leaves)


def ground(c: Canvas, x: float, y: float, rx: float, ry: float = 7.5) -> None:
    shadow_ellipse(c, x, y, rx, ry)


def collision_at(x: float, y: int, r: float) -> str:
    return f"circle {round(x)},{y},{max(3, round(r))}"


# ------------------------------------------------------------------ broadleaf trees

def broadleaf(sprite_id, path, w, h, crown, trunk_spec, leaf, cap, bark="wood", size=12, count=9,
              variants=None, leafy=0.3, branches=(), shadow_rx=None, mark_style="fissure", extra=None):
    cx, cy, rx, ry = crown
    tx, ttop, tbottom, thalf = trunk_spec
    c = Canvas(w, h)
    ground(c, tx + 3, tbottom - 2, shadow_rx or rx * 0.62)
    trunk(c, tx, ttop, tbottom, thalf, bark, seed=seed_of(sprite_id), mark_style=mark_style)
    for (x0, y0, x1, y1, w0, w1) in branches:
        thick_line(c, x0, y0, x1, y1, w0, w1, bark)
    outline(c, 0)
    leaf_crown(c, crown, leaf, cap, size, count, sprite_id, leafy)
    if extra:
        extra(c)
    save(sprite_id, path, [c], ["blocks"], variants, collision_at(tx, tbottom - 3, thalf + 1))


def oak():
    broadleaf("nature.oak", "trees/oak.sprite", 96, 128, (48, 44, 45, 40), (47, 72, 121, 6),
              "leaf", "nature_leafcap", size=13, count=10,
              variants={"autumn": {"leaf": "leaf_autumn", "nature_leafcap": "leaf_autumn"},
                        "snow": {"nature_leafcap": SNOW}},
              branches=((44, 82, 30, 70, 4, 2), (51, 80, 66, 68, 4, 2)))


def beech():
    """Taller oval crown and a smooth grey trunk."""
    broadleaf("nature.beech", "trees/beech.sprite", 96, 128, (48, 46, 40, 44), (48, 80, 121, 5),
              "nature_beech_leaf", "nature_beechcap", bark="nature_beech_bark", size=11, count=12,
              variants={"autumn": {"nature_beech_leaf": "nature_beech_autumn", "nature_beechcap": "nature_beech_autumn"},
                        "snow": {"nature_beechcap": SNOW}},
              branches=((46, 92, 34, 80, 3, 2), (50, 90, 62, 80, 3, 2)), mark_style="dots")


def yew():
    """Dark, dense and broad, down almost to the ground, on a short thick trunk."""
    broadleaf("nature.yew", "trees/yew.sprite", 96, 128, (48, 52, 45, 46), (48, 92, 121, 8),
              "nature_yew", "nature_yewcap", size=9, count=18,
              variants={"snow": {"nature_yewcap": SNOW}}, leafy=0.34, shadow_rx=32)


def mist_tree():
    """Otherworld tree of Hy-Brasil: a pale crown of mist puffs with trailing wisps."""
    broadleaf("nature.mist_tree", "trees/mist_tree.sprite", 96, 128, (48, 42, 44, 36), (48, 70, 121, 5),
              "nature_mist_leaf", None, bark="nature_mist_bark", size=12, count=10, leafy=0.36,
              branches=((46, 84, 28, 66, 4, 2), (50, 78, 70, 64, 4, 2), (47, 96, 36, 88, 3, 1)))


# ------------------------------------------------------------------ birch

def birch_trunk(c: Canvas, cx: float, top: int, bottom: int, half: float, seed: int) -> None:
    """White bark with short dark horizontal marks (never a continuous band)."""
    trunk(c, cx, top, bottom, half, "nature_birch", seed=seed, flare=3, marks=False)
    rng = random.Random(seed)
    y = top + 4
    while y < bottom - 3:
        length = rng.randint(2, 4)
        x = round(cx - half + rng.random() * (2 * half - length))
        for k in range(length):
            if c.get(x + k, y) not in (CLEAR, SHADOW, None):
                c.set(x + k, y, name("nature_birch", 0 if k else 1))
        y += rng.randint(3, 6)


def birch():
    c = Canvas(64, 128)
    ground(c, 34, 119, 20)
    birch_trunk(c, 31, 40, 121, 3.5, seed_of("birch"))
    thick_line(c, 30, 64, 20, 46, 2.5, 1.5, "nature_birch")
    thick_line(c, 32, 58, 44, 40, 2.5, 1.5, "nature_birch")
    outline(c, 0)
    leaf_crown(c, (32, 40, 28, 36), "nature_birch_leaf", "nature_birchcap", 8, 12, "nature.birch", leafy=0.32,
               bumps=0.3)
    save("nature.birch", "trees/birch.sprite", [c], ["blocks"],
         {"autumn": {"nature_birch_leaf": "nature_birch_autumn", "nature_birchcap": "nature_birch_autumn"},
          "snow": {"nature_birchcap": SNOW}}, collision_at(31, 118, 4))


# ------------------------------------------------------------------ conifers

def pine_tiers(cx: float, top: float, bottom: float, half: float, n: int, seed: int) -> list:
    """Drooping tiers from the top down; the upper ones hang over the lower ones."""
    tiers = []
    step = (bottom - top) / (n + 0.6)
    for i in range(n):
        t_top = top + i * step * 0.92
        t_bottom = top + (i + 1.6) * step
        t_half = half * (0.3 + 0.7 * (i + 1) / n)
        tiers.append(Tier(cx + (i % 2) * 0.5, t_top, t_bottom, t_half, teeth=3 + i, seed=seed + i,
                          droop=2 + i * 0.6))
    return tiers[::-1]  # bottom tier first: it is behind


def conifer(c: Canvas, cx, top, bottom, half, n, seed_name, ramp="nature_pine", cap="nature_pinecap"):
    tiers = pine_tiers(cx, top, bottom, half, n, seed_of(seed_name))
    style = Style(ramp, cap, leafy=0.3, scale_w=4, scale_h=3, gaps=False, cap_limit=0.05, offset=-0.12)
    layer = Canvas(c.width, c.height)
    owner = shade(layer, tiers, style, seed_of(seed_name))
    # the tips of each tier shade the tier below them
    for y in range(1, c.height):
        for x in range(c.width):
            i = owner[y][x]
            if i < 0:
                continue
            for dy in (1, 2, 3):
                if y - dy >= 0 and owner[y - dy][x] > i:
                    v = layer.get(x, y)
                    if v not in (CLEAR, SHADOW) and index_of(v) > 1:
                        layer.set(x, y, name(ramp, max(1, index_of(v) - (2 if dy < 3 else 1))))
                    break
    paint_over(c, layer)


def pine():
    c = Canvas(64, 128)
    ground(c, 35, 119, 22)
    trunk(c, 32, 92, 121, 4, "wood", seed=seed_of("pine"), flare=3)
    outline(c, 0)
    conifer(c, 32, 3, 104, 31, 6, "nature.pine")
    save("nature.pine", "trees/pine.sprite", [c], ["blocks"], {"snow": {"nature_pinecap": SNOW}},
         collision_at(32, 118, 5))


# ------------------------------------------------------------------ willow

def willow_strands(xs, top, short, long, seed_name):
    rng = rng_for(seed_name)
    strands = []
    for k, x in enumerate(xs):
        middle = 38 < x < 58
        length = rng.randint(*short) if middle else rng.randint(*long) - abs(x - 48) // 3
        y0 = top + abs(x - 48) * 0.15
        strands.append(Blob(x + rng.uniform(-1, 1), y0 + length / 2, 2.8, length / 2, k, bumps=0.25, lobe=2.5))
    rng.shuffle(strands)
    return strands


def willow():
    c = Canvas(96, 128)
    ground(c, 50, 118, 34)
    trunk(c, 48, 50, 121, 7, "wood", seed=seed_of("willow"), flare=5)
    thick_line(c, 46, 62, 30, 44, 4, 2, "wood")
    thick_line(c, 51, 60, 66, 42, 4, 2, "wood")
    outline(c, 0)
    # curtains of hanging leaves: narrow strands, shorter in the middle so the trunk shows
    style = Style("nature_willow", None, leafy=0.35, scale_w=3, scale_h=6, gaps=False, global_mix=0.0)
    back = Canvas(96, 128)
    shade(back, willow_strands(range(5, 93, 4), 30, (16, 24), (54, 70), "willow-back"), style, 11)
    paint_over(c, back)
    leaf_crown(c, (48, 28, 45, 25), "nature_willow", None, 10, 10, "nature.willow", leafy=0.3)
    front = Canvas(96, 128)
    shade(front, willow_strands((9, 19, 29, 67, 77, 87), 46, (10, 14), (30, 44), "willow-front"), style, 12)
    paint_over(c, front)
    save("nature.willow", "trees/willow.sprite", [c], ["blocks"],
         {"autumn": {"nature_willow": "nature_birch_autumn"}}, collision_at(48, 118, 7))


# ------------------------------------------------------------------ dragon tree

def rosette(c: Canvas, cx: float, cy: float, rx: float, ry: float, seed: float) -> None:
    """A dense tuft of sword-like leaves at the end of a dragon-tree branch."""
    ramp = "nature_dragon_leaf"
    for y in range(int(cy - ry - 3), int(cy + ry + 3)):
        for x in range(int(cx - rx - 3), int(cx + rx + 3)):
            dx, dy = (x + 0.5 - cx) / rx, (y + 0.5 - cy) / ry
            a = math.atan2(dy, dx)
            spikes = 0.75 + 0.35 * abs(math.cos(a * 7 + seed))
            d = math.hypot(dx, dy)
            if d > spikes:
                continue
            stripe = math.cos(a * 14 + seed)   # each leaf: a light edge and a dark edge
            value = -dy * 0.9 - dx * 0.35 + 0.3 * stripe - d * 0.3 + 0.25
            i = 5 if value > 0.75 else 4 if value > 0.35 else 3 if value > -0.05 else 2 if value > -0.45 else 1
            c.set(x, y, name(ramp, i))


def dragon_tree():
    c = Canvas(96, 128)
    ground(c, 50, 118, 32)
    bark = "nature_dragon_bark"
    trunk(c, 48, 76, 121, 7, bark, seed=seed_of("dragon"), flare=5, crown_shade=0, mark_style="dots", shift=-1)
    arms = [((47, 80), (30, 56)), ((49, 80), (66, 56)), ((30, 56), (16, 40)), ((30, 56), (36, 32)),
            ((66, 56), (60, 32)), ((66, 56), (80, 40)), ((48, 80), (48, 42))]
    for (x0, y0), (x1, y1) in arms:
        thick_line(c, x0, y0, x1, y1, 6 if y0 > 60 else 4.5, 4 if y0 > 60 else 3, bark)
    outline(c, 0)
    tufts = Canvas(96, 128)
    for k, (x, y, rx, ry) in enumerate(((16, 38, 15, 10), (80, 38, 15, 10), (34, 30, 15, 11), (62, 30, 15, 11),
                                        (48, 26, 16, 12), (48, 42, 13, 8))):
        rosette(tufts, x, y, rx, ry, k * 1.7)
    outline(tufts, 0)
    paint_over(c, tufts)
    save("nature.dragon_tree", "trees/dragon_tree.sprite", [c], ["blocks"], None, collision_at(48, 118, 8))


# ------------------------------------------------------------------ dead tree

def dead_tree():
    c = Canvas(64, 128)
    ground(c, 34, 119, 16, 6)
    wood = "nature_deadwood"
    trunk(c, 32, 56, 121, 4.5, wood, seed=seed_of("dead"), flare=4, crown_shade=0, shift=-1)
    rng = rng_for("dead-branches")

    def grow(x, y, angle, length, width, depth):
        x1 = max(3, min(60, x + math.cos(angle) * length))
        y1 = max(3, y + math.sin(angle) * length)
        thick_line(c, x, y, x1, y1, width, max(1, width * 0.6), wood)
        if depth == 0 or width < 1.3:
            return
        for side in (-1, 1):
            grow(x1, y1, angle + side * rng.uniform(0.35, 0.65), length * rng.uniform(0.62, 0.78),
                 width * 0.65, depth - 1)

    grow(32, 62, -math.pi / 2, 18, 7, 3)
    grow(31, 82, -math.pi / 2 - 0.9, 14, 4, 2)
    grow(33, 76, -math.pi / 2 + 0.85, 14, 4, 2)
    outline(c, 1)
    # cracks in the bark: in the breach variant they glow with the Veil
    for x, y, n in ((31, 96, 4), (33, 84, 3), (30, 108, 3), (32, 70, 3)):
        for k in range(n):
            if c.get(x + (k // 2), y + k) not in (CLEAR, SHADOW, None):
                c.set(x + (k // 2), y + k, name("nature_deadknot", 4 if k == 0 else 3))
    save("nature.dead_tree", "trees/dead_tree.sprite", [c], ["blocks"],
         {"breach": {wood: "nature_deadwood_breach", "nature_deadknot": "veil"}}, collision_at(32, 118, 5))


# ------------------------------------------------------------------ small pieces

def sapling_oak() -> Canvas:
    c = Canvas(32, 64)
    ground(c, 17, 59, 9, 4)
    trunk(c, 16, 36, 61, 1.5, "wood", seed=1, flare=1, marks=False, crown_shade=2)
    outline(c, 0)
    leaf_crown(c, (16, 24, 13, 15), "leaf", None, 6, 5, "sapling-oak", leafy=0.3, scale=3)
    return c


def sapling_pine() -> Canvas:
    c = Canvas(32, 64)
    ground(c, 17, 59, 9, 4)
    trunk(c, 16, 48, 61, 1.5, "wood", seed=2, flare=1, marks=False, crown_shade=2)
    outline(c, 0)
    conifer(c, 16, 6, 54, 14, 4, "sapling-pine")
    return c


def sapling_birch() -> Canvas:
    c = Canvas(32, 64)
    ground(c, 17, 59, 8, 4)
    trunk(c, 16, 30, 61, 1.5, "nature_birch", seed=3, flare=1, marks=False, crown_shade=2)
    for y in (36, 41, 47, 53):
        c.set(16 + (y % 2), y, name("nature_birch", 0))
    outline(c, 0)
    leaf_crown(c, (16, 22, 11, 16), "nature_birch_leaf", None, 5, 6, "sapling-birch", leafy=0.3, scale=3,
               bumps=0.3)
    return c


def stump(kind: str) -> Canvas:
    """A cut stump: the light cut face on top, bark around, roots at the foot."""
    bark = {"oak": "wood", "pine": "wood", "birch": "nature_birch"}[kind]
    c = Canvas(32, 32)
    ground(c, 17, 25, 12, 4)
    half = 8 if kind == "oak" else 7 if kind == "pine" else 6
    top, bottom = 13, 26
    trunk(c, 16, top, bottom, half, bark, seed=seed_of("stump" + kind), flare=3, crown_shade=0,
          marks=kind != "birch", mark_style="fissure", shift=-1 if kind == "birch" else 0)
    if kind == "birch":
        for x, y in ((12, 18), (17, 21), (14, 24), (19, 17)):
            c.set(x, y, name(bark, 0)); c.set(x + 1, y, name(bark, 0))
    outline(c, 0)
    face = "wood"
    for y in range(top - 5, top + 4):
        for x in range(16 - half - 1, 16 + half + 2):
            d = ((x + 0.5 - 16) / (half + 0.5)) ** 2 + ((y + 0.5 - top) / 4.0) ** 2
            if d <= 1:
                rim = d > 0.62
                lit = (x + 0.5 - 16) + (y + 0.5 - top) * 1.5 < 0
                c.set(x, y, name(face if not rim else bark, (4 if lit else 3) if not rim else 2))
    # a radial crack and a dark heart instead of rings (rings read as a target)
    c.set(16, top, name(face, 2)); c.set(17, top, name(face, 2))
    for k in range(1, half - 1):
        c.set(16 + k, top - (k // 3), name(face, 2))
    if kind == "pine":
        c.set(11, top + 6, name("bloom_yellow", 2)); c.set(11, top + 7, name("bloom_yellow", 1))  # resin
    outline(c, 0)
    return c


def log() -> Canvas:
    """A fallen trunk lying left to right; the top is the cap ramp (moss variant)."""
    c = Canvas(64, 32)
    shadow_ellipse(c, 34, 25, 28, 5)
    bark, top_ramp = "wood", "nature_logcap"
    x0, x1, cy, r = 8, 57, 17, 8
    rng = rng_for("log")
    for x in range(x0, x1 + 1):
        wobble = 1 if 30 < x < 40 else 0
        for y in range(cy - r + wobble, cy + r + 1):
            v = (y - cy) / r
            if v < -0.55:
                c.set(x, y, name(top_ramp, 4 if v < -0.8 else 3))
            elif v < -0.1:
                c.set(x, y, name(top_ramp, 3) if v < -0.35 and (x * 7) % 5 else name(bark, 3))
            elif v < 0.45:
                c.set(x, y, name(bark, 2))
            else:
                c.set(x, y, name(bark, 1))
    for _ in range(9):   # broken fissures along the bark
        x = rng.randrange(x0 + 4, x1 - 6)
        y = rng.randrange(cy - 3, cy + 6)
        for k in range(rng.randint(3, 6)):
            c.set(x + k, y + (1 if k > 3 else 0), name(bark, 1 if y < cy + 3 else 0))
    thick_line(c, 44, cy - 6, 48, cy - 11, 3, 2, bark)   # branch stub
    # the cut end on the left: an ellipse of light wood with a dark heart
    for y in range(cy - r, cy + r + 1):
        for x in range(x0 - 4, x0 + 4):
            d = ((x + 0.5 - x0) / 3.6) ** 2 + ((y + 0.5 - cy) / (r + 0.4)) ** 2
            if d <= 1:
                c.set(x, y, name("wood", 2 if d > 0.6 else 4 if y < cy else 3))
    c.set(x0 - 1, cy, name("wood", 1)); c.set(x0, cy, name("wood", 1)); c.set(x0, cy + 1, name("wood", 2))
    # broken end on the right: jagged splinters
    for y in range(cy - r, cy + r + 1):
        cut = x1 + (2 if (y * 5) % 7 < 3 else 0) - (1 if (y * 3) % 5 == 0 else 0)
        for x in range(x1, cut + 1):
            c.set(x, y, name(bark, 2 if y < cy else 1))
    outline(c, 0)
    return c


def main():
    oak(); beech(); yew(); mist_tree(); birch(); pine(); willow(); dragon_tree(); dead_tree()
    save("nature.sapling@oak", "trees/sapling@oak.sprite", [sapling_oak()])
    save("nature.sapling@pine", "trees/sapling@pine.sprite", [sapling_pine()])
    save("nature.sapling@birch", "trees/sapling@birch.sprite", [sapling_birch()])
    for kind in ("oak", "pine", "birch"):
        save(f"nature.stump@{kind}", f"trees/stump@{kind}.sprite", [stump(kind)], ["blocks"],
             collision=collision_at(16, 21, 7))
    save("nature.log", "trees/log.sprite", [log()], ["blocks"], {"moss": {"nature_logcap": "nature_moss"}},
         "rect 6,12,54,14")
    print("trees written")


if __name__ == "__main__":
    main()
