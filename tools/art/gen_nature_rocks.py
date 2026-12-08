"""Generator for the rocks of catalog section 2.3 (nature.rock_* , standing stones, troll stones).

    python tools/art/gen_nature_rocks.py   # rewrites art/sprites/nature/rocks/*.sprite

A rock is a rough ellipse cut into flat facets (each facet takes one band of
the ramp) with a few cracks along the facet borders. Its top-facing facets
use the "cap" ramp, so the materials are palette variants: granite (base),
sandstone and basalt swap both ramps, snow swaps only the cap.
Medium and big rocks, standing stones and troll stones block the way.
"""

from __future__ import annotations

import math

from canvas import Canvas
from gen_nature_lib import (CLEAR, Blob, Facets, Style, facet_seeds, hash01, index_of, name, outline,
                            paint_over, ramp_of, rng_for, save, shade, shadow_ellipse)

BODY, CAP = "rock", "nature_rockcap"
MATERIALS = {
    "sandstone": {BODY: "nature_sandstone", CAP: "nature_sandstone"},
    "basalt": {BODY: "nature_basalt", CAP: "nature_basalt"},
    "snow": {CAP: "nature_snow"},
}


def rock_layer(w: int, h: int, blobs: list[Blob], seed_name: str, facets_per_blob: int = 6,
               cracks: float = 0.45, cap: str | None = CAP, ramp: str = BODY, edge: int = 0,
               gaps: bool = True) -> Canvas:
    """Faceted rocks: later blobs in front. Cracks follow some facet borders."""
    rng = rng_for(seed_name)
    shapes = []
    for b in blobs:
        box = (int(b.cx - b.rx), int(b.cy - b.ry), int(b.cx + b.rx), int(b.cy + b.ry))
        count = max(3, int(facets_per_blob * (b.rx * b.ry) / 80) if facets_per_blob > 0 else 3)
        seeds = facet_seeds(rng, b, box, min(count, 14))
        seeds.append((b.cx - b.rx * 0.3, b.cy - b.ry * 0.45))   # always a lit top facet
        shapes.append(Facets(b, seeds))
    layer = Canvas(w, h)
    style = Style(ramp, cap, gaps=gaps, cap_limit=-0.35, outline=edge,
                  bands=((-0.1, 1), (0.3, 2), (0.6, 3), (0.85, 4), (9.0, 5)))
    owner = shade(layer, shapes, style, rng.randrange(1000))
    # cracks: a dark line on the lower/right side of some facet borders
    for y in range(h - 1):
        for x in range(w - 1):
            i = owner[y][x]
            if i < 0 or owner[y + 1][x] != i or owner[y][x + 1] != i:
                continue
            f = shapes[i]
            here, below, right = f.cell(x, y), f.cell(x, y + 1), f.cell(x + 1, y)
            for other in (below, right):
                if other != here and hash01(i, min(here, other), max(here, other)) < cracks:
                    v = layer.get(x, y)
                    if index_of(v) > 1:
                        layer.set(x, y, name(ramp, 1))
                    nxt = layer.get(x + (other == right), y + (other == below))
                    if index_of(nxt) >= 2 and index_of(nxt) < 5:   # the lit lip of the crack
                        layer.set(x + (other == right), y + (other == below),
                                  name(ramp_of(nxt), index_of(nxt) + 1))
                    break
    return layer


def rock_blob(cx, cy, rx, ry, seed, flat=0.55) -> Blob:
    return Blob(cx, cy, rx, ry, seed, bumps=0.08, lobe=7, flat_bottom=flat)


# ------------------------------------------------------------------ loose rocks

def rock_small(seed: int) -> Canvas:
    c = Canvas(32, 32)
    sets = [((13, 15, 7, 5.5), (22, 19, 5, 4), (8, 20, 3.5, 3)),
            ((16, 16, 8, 6), (25, 20, 4, 3)),
            ((9, 17, 5, 4), (18, 14, 6, 5), (23, 20, 4.5, 3.5), (13, 21, 3, 2.5))][seed]
    for x, y, rx, ry in sets:
        shadow_ellipse(c, x + 1.5, y + ry * 0.55, rx + 0.5, 2)
    blobs = [rock_blob(x, y, rx, ry, seed * 10 + k) for k, (x, y, rx, ry) in enumerate(sorted(sets, key=lambda s: s[1]))]
    paint_over(c, rock_layer(32, 32, blobs, f"rock_small{seed}", facets_per_blob=10, cracks=0.2,
                                edge=1, gaps=False))
    return c


def rock_medium(seed: int) -> Canvas:
    c = Canvas(32, 32)
    shadow_ellipse(c, 18, 26, 13, 3.5)
    blobs = [rock_blob(16, 19, 13, 10, seed, flat=0.75)]
    if seed == 1:
        blobs = [rock_blob(13, 18, 10, 9, 5, flat=0.85), rock_blob(22, 22, 7, 5, 6, flat=0.8)]
    paint_over(c, rock_layer(32, 32, blobs, f"rock_medium{seed}"))
    return c


def rock_big(seed: int) -> Canvas:
    c = Canvas(64, 64)
    shadow_ellipse(c, 36, 54, 28, 6)
    if seed == 0:
        blobs = [rock_blob(31, 34, 26, 22, 1, flat=0.88), rock_blob(52, 50, 8, 6, 2, flat=0.7)]
    else:
        blobs = [rock_blob(24, 36, 20, 19, 3, flat=0.85), rock_blob(42, 32, 17, 20, 4, flat=0.95),
                 rock_blob(12, 51, 7, 5, 5, flat=0.7)]
    paint_over(c, rock_layer(64, 64, blobs, f"rock_big{seed}", facets_per_blob=7))
    return c


# ------------------------------------------------------------------ standing stones

def lichen(c: Canvas, spots, ramp="nature_moss") -> None:
    for x, y in spots:
        c.stamp(x, y, [".ll", "lmm", ".m."], {"l": f"{ramp}.4", "m": f"{ramp}.3"})


def standing_stone(seed: int) -> Canvas:
    c = Canvas(32, 64)
    shadow_ellipse(c, 18, 58, 12, 4)
    if seed == 0:     # a tall menhir with ogham notches along its edge
        blobs = [Blob(16, 34, 9, 26, 1, bumps=0.06, lobe=8, flat_bottom=0.92)]
    elif seed == 1:   # a leaning stone
        blobs = [Blob(17, 38, 10, 21, 2, bumps=0.06, lobe=8, flat_bottom=0.9)]
    else:             # two stones of a circle, side by side
        blobs = [Blob(11, 40, 7, 18, 3, bumps=0.05, lobe=8, flat_bottom=0.9),
                 Blob(23, 46, 7, 12, 4, bumps=0.05, lobe=8, flat_bottom=0.85)]
    layer = rock_layer(32, 64, blobs, f"standing{seed}", facets_per_blob=4, cracks=0.3)
    if seed == 1:     # shear the stone so it leans to the right
        leaned = Canvas(32, 64)
        for y in range(64):
            for x in range(32):
                v = layer.get(x, y)
                if v != CLEAR:
                    leaned.set(x + round((58 - y) * 0.12), y, v)
        layer = leaned
    if seed == 0:
        for k, y in enumerate(range(16, 50, 5)):
            for dx in range(1 + k % 3):
                layer.set(9 + dx, y, "rock.1"); layer.set(9 + dx, y + 1, "rock.4")
    lichen(layer, [((13, 20), (17, 44)), ((19, 30), (12, 46)), ((10, 38),)][seed])
    paint_over(c, layer)
    return c


# ------------------------------------------------------------------ troll stones

TROLL_FACE = [            # brow ridge, sunken eyes, a big bulbous nose, wide mouth with tusks
    "..hhhhhhh..",
    ".hmmmmmmmh.",
    "dddddmddddd",
    ".oo.hnm.oo.",
    ".do.hnm.od.",
    "...hnnmm...",
    "..hnnnmmd..",
    ".d.ddddd.d.",
    ".dw.....wd.",
    "..ddddddd..",
]


def moss_in_cracks(layer: Canvas, seed: int, skip: tuple[int, int, int, int]) -> None:
    """Moss grows in some cracks of the body, below the head (never over the face)."""
    x0, y0, x1, y1 = skip
    for y in range(1, layer.height - 1):
        for x in range(1, layer.width - 1):
            if y < y1:     # the head and face stay clean
                continue
            if layer.get(x, y) != "rock.1" or hash01(seed, x, y) > 0.2:
                continue
            if any(layer.get(x + dx, y + dy) in (CLEAR, None) for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                continue   # a crack inside the stone, not the outline
            near = [layer.get(x + dx, y + dy) for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))]
            if sum(n.startswith("rock.") and int(n[-1]) >= 2 for n in near) < 2:
                continue   # inside a dark facet, not a thin crack line
            layer.set(x, y, "nature_moss.2")
            if layer.get(x, y - 1) not in (CLEAR, None, "rock.0", "rock.1"):
                layer.set(x, y - 1, "nature_moss.3")


def troll(seed: int) -> Canvas:
    """A troll turned to stone by the sun of Sol Caído: rough body parts as faceted blobs."""
    c = Canvas(64, 96)
    shadow_ellipse(c, 34, 88, 27, 6)
    B = lambda cx, cy, rx, ry, k, flat=9.0: Blob(cx, cy, rx, ry, seed * 20 + k, bumps=0.07, lobe=7, flat_bottom=flat)
    if seed == 0:     # crouching, knuckles on the ground
        parts = [B(34, 57, 22, 24, 1, 1.25), B(14, 76, 6, 13, 2, 0.95), B(52, 77, 6, 12, 3, 0.95),
                 B(30, 31, 12, 11, 9)]
        face = (25, 26)
    elif seed == 1:   # standing, an arm raised against the sunrise
        parts = [B(26, 82, 6, 9, 1, 0.75), B(40, 82, 6, 9, 2, 0.75), B(33, 60, 15, 18, 3),
                 B(45, 46, 7, 8, 4), B(50, 30, 5, 12, 8), B(17, 58, 5, 13, 5), B(31, 34, 11, 10, 6)]
        face = (26, 29)
    else:             # sitting, knees up and head on its hand
        parts = [B(32, 74, 24, 13, 1, 0.95), B(28, 54, 14, 16, 2), B(46, 62, 8, 10, 3),
                 B(42, 42, 6, 9, 4), B(30, 32, 11, 10, 5)]
        face = (25, 27)
    layer = rock_layer(64, 96, parts, f"troll{seed}", facets_per_blob=4, cracks=0.35)
    fx, fy = face
    moss_in_cracks(layer, seed, (fx, fy, fx + 11, fy + 10))
    layer.stamp(fx, fy, TROLL_FACE, {"h": "rock.4", "m": "rock.3", "n": "rock.5", "d": "rock.1",
                                     "o": "rock.0", "w": "rock.5"})
    lichen(layer, [(28, 48), (40, 52), (20, 62), (44, 68)][: 3 + seed % 2])
    paint_over(c, layer)
    return c


def main():
    for seed in range(3):
        save(f"nature.rock_small@{seed}", f"rocks/rock_small@{seed}.sprite", [rock_small(seed)], variants=MATERIALS)
    for seed in range(2):
        save(f"nature.rock_medium@{seed}", f"rocks/rock_medium@{seed}.sprite", [rock_medium(seed)], ["blocks"],
             MATERIALS, "circle 16,23,8")
        save(f"nature.rock_big@{seed}", f"rocks/rock_big@{seed}.sprite", [rock_big(seed)], ["blocks"],
             MATERIALS, "circle 32,44,18")
    for seed in range(3):
        save(f"nature.standing_stone@{seed}", f"rocks/standing_stone@{seed}.sprite", [standing_stone(seed)],
             ["blocks"], collision="circle 16,55,7")
        save(f"nature.troll_stone@{seed}", f"rocks/troll_stone@{seed}.sprite", [troll(seed)], ["blocks"],
             collision="rect 12,74,42,16")
    print("rocks written")


if __name__ == "__main__":
    main()
