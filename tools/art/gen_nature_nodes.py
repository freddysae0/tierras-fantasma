"""Generator for the gathering nodes of catalog section 2.4 (node.*).

    python tools/art/gen_nature_nodes.py   # rewrites art/sprites/nature/nodes/*.sprite

Every node has two drawings: `id@full` (it can be gathered) and the state
shown while it respawns, `id@depleted` (veins) or `id@picked` (plants).
The two states share the same base, so the change reads at a glance:
an ore vein is a rock with nuggets that become empty sockets; a herb loses
its flowers and tall stems and keeps cut stubs. The fishing spot is a
4-frame ripple on the water. Veins block the way (the rock stays).
"""

from __future__ import annotations

import math

from canvas import Canvas
from gen_nature_lib import (CLEAR, Blob, Style, bend, despeckle, leaf, name, outline, paint_over, rng_for,
                            save, shade, shadow_ellipse, stroke)
from gen_nature_plants import blades, crystal, mushroom
from gen_nature_rocks import rock_blob, rock_layer
from gen_nature_trees import leaf_crown

VEIN_COLLISION = "circle 16,22,8"
NUGGET_SPOTS = ((8, 15), (15, 12), (21, 10), (14, 20))
VEIN_BANDS = (((4, 20), (10, 17), (17, 15), (23, 12), (28, 13)), ((11, 23), (17, 22), (22, 23)))


def vein_rock(ramp: str = "rock", seed_name: str = "vein") -> Canvas:
    c = Canvas(32, 32)
    shadow_ellipse(c, 17, 26, 13, 3.5)
    paint_over(c, rock_layer(32, 32, [rock_blob(16, 18, 13, 10, 7, flat=0.8)], seed_name, cap=None, ramp=ramp))
    return c


def bands(c: Canvas, rows: list[str], glints: str | None = None) -> None:
    """The vein: broken diagonal bands across the rock, one colour per pixel row
    (lit top, dark bottom). `glints`: pairs of shiny pixels along the top row."""
    marks = Canvas(32, 32)
    for points in VEIN_BANDS:
        for dy, colour in enumerate(rows):
            stroke(marks, [(x, y + dy) for x, y in points], [colour])
        if glints:
            for x, y in points[1:-1]:
                marks.set(round(x) - 1, round(y) - 1, glints)
                marks.set(round(x), round(y) - 1, glints)
    for y in range(32):   # only on the rock, never past its outline
        for x in range(32):
            here = c.get(x, y)
            if marks.get(x, y) != CLEAR and here not in (CLEAR, "shadow") and not here.endswith(".0"):
                c.set(x, y, marks.get(x, y))


NUGGET = [".hh.", "hggd", "hmmd", ".dd."]
SOCKET = [".oo.", "o00o", "o00m", ".mm."]
TIN_SPOTS = ((6, 14), (12, 19), (19, 11), (22, 19), (12, 10))


def nuggets(c: Canvas, ore: str, spots=NUGGET_SPOTS) -> None:
    """Chunks of ore set in the rock along the vein: lit top-left, dark under, a glint."""
    bands(c, [f"{ore}.3", f"{ore}.1"])
    for x, y in spots:
        c.stamp(x, y, NUGGET, {"h": f"{ore}.4", "g": f"{ore}.5", "m": f"{ore}.3", "d": f"{ore}.1"})


def coal_seams(c: Canvas) -> None:
    """Coal: thick glossy black seams with shiny streaks and big lumps."""
    bands(c, ["nature_coal.2", "nature_coal.1", "nature_coal.0"], glints="nature_coal.5")
    for x, y in NUGGET_SPOTS:
        c.stamp(x, y, NUGGET, {"h": "nature_coal.3", "g": "nature_coal.5", "m": "nature_coal.1",
                               "d": "nature_coal.0"})


def tin_crystals(c: Canvas) -> None:
    """Tin: no long vein, but scattered clusters of dull grey-green crystals."""
    for k, (x, y) in enumerate(TIN_SPOTS):
        c.stamp(x, y, [".hh.", "hnmd", "hmmd", ".dd."] if k % 2 else [".h..", "hnm.", "hmmd", ".ddd"],
                {"h": "nature_tin.5", "n": "nature_tin.4", "m": "nature_tin.3", "d": "nature_tin.0"})


def silver_vein(c: Canvas) -> None:
    """Silver: bright white-blue vein and nuggets that sparkle."""
    bands(c, ["nature_silver.4", "nature_silver.2"])
    for x, y in NUGGET_SPOTS:
        c.stamp(x, y, NUGGET, {"h": "nature_silver.5", "g": "nature_silver.5", "m": "nature_silver.3",
                               "d": "nature_silver.1"})
    for x, y in ((9, 10), (23, 15), (16, 20)):    # sparkles
        c.stamp(x, y, [".s.", "sSs", ".s."], {"s": "nature_silver.4", "S": "nature_silver.5"})


def sockets(c: Canvas, ore: str, spots=NUGGET_SPOTS, rock: str = "rock", scar: bool = True,
            crumbs: int = 3) -> None:
    """Where the ore was: empty hollows on a dull scar of bare rock, and a few crumbs at the foot."""
    if scar:
        bands(c, [f"{rock}.2", f"{rock}.1"])
    for x, y in spots:
        c.stamp(x, y, SOCKET, {"o": f"{rock}.1", "0": f"{rock}.0", "m": f"{rock}.4"})
    for x, y in ((6, 27), (25, 27), (21, 28))[:crumbs]:
        c.stamp(x, y, ["hm", "md"], {"h": f"{ore}.4", "m": f"{ore}.2", "d": f"{ore}.1"})


def vein(ore: str, full: bool, rock: str = "rock") -> Canvas:
    c = vein_rock(rock, f"vein-{ore}")
    if ore == "nature_coal":
        if full:
            coal_seams(c)
        else:   # mined out: mostly bare rock, a couple of hollows and crumbs
            sockets(c, ore, spots=NUGGET_SPOTS[:2], scar=False, crumbs=2)
    elif ore == "nature_tin":
        if full:
            tin_crystals(c)
        else:
            sockets(c, ore, spots=TIN_SPOTS[:3], scar=False)
    elif ore == "nature_silver" and full:
        silver_vein(c)
    elif full:
        nuggets(c, ore)
    else:
        sockets(c, ore, rock=rock)
    return c


def quarry(full: bool) -> Canvas:
    """A quarry face: a boulder with flat cut faces and a cut block at its foot;
    when depleted, only a low heap of rubble is left."""
    c = Canvas(32, 32)
    shadow_ellipse(c, 17, 26, 13, 3.5)
    if full:
        paint_over(c, rock_layer(32, 32, [rock_blob(15, 17, 12, 11, 3, flat=0.8)], "quarry", cap=None))
        c.stamp(7, 10, ["hhhhhhhhh", "hmmmmmmmd", "hmmmmmmmd", "hmmmmmmmd", "ddddddddd"],
                {"h": "rock.5", "m": "rock.4", "d": "rock.2"})                       # a cut face
        for x in (9, 12, 15):
            c.set(x, 12, "rock.3")                                                  # chisel marks
        c.stamp(18, 20, ["hhhhhhhho", "hmmmmmmdo", "hmmmmmmdo", "ddddddddo", "ooooooooo"],
                {"h": "rock.5", "m": "rock.3", "d": "rock.2", "o": "rock.1"})        # a cut block
    else:
        blobs = [rock_blob(x, y, rx, ry, k, flat=0.7) for k, (x, y, rx, ry) in
                 enumerate(((11, 23, 6, 4), (20, 22, 7, 4.5), (15, 25, 5, 3), (25, 25, 3.5, 2.5)))]
        paint_over(c, rock_layer(32, 32, blobs, "quarry-rubble", cap=None, facets_per_blob=10, edge=1, gaps=False))
    return c


def geode(full: bool) -> Canvas:
    c = Canvas(32, 32)
    shadow_ellipse(c, 17, 26, 13, 3.5)
    paint_over(c, rock_layer(32, 32, [rock_blob(16, 18, 13, 10, 9, flat=0.8)], "geode", cap=None))
    for y in range(11, 23):   # the open hollow
        for x in range(6, 27):
            d = ((x + 0.5 - 16) / 8.5) ** 2 + ((y + 0.5 - 17) / 5.5) ** 2
            if d <= 1:
                c.set(x, y, "rock.0" if y < 15 else "rock.1" if d > 0.6 else "nature_amethyst.0")
    for x in range(9, 24):
        c.set(x, 22, "rock.4")    # the lit lower lip
    if full:
        for spec in ((12, 20, 3, 4, -0.3), (16, 20, 4, 6, 0.0), (20, 20, 3, 4, 0.3), (14, 21, 2, 2, -0.5),
                     (19, 21, 2, 2, 0.5)):
            crystal(c, *spec, ramp="nature_amethyst")
    else:
        for x in (12, 15, 18, 21):
            c.stamp(x, 19, ["hd", "md"], {"h": "nature_amethyst.3", "m": "nature_amethyst.2",
                                          "d": "nature_amethyst.1"})
    return c


def veil_vein(full: bool) -> Canvas:
    c = vein_rock("nature_basalt", "vein-veil")
    if full:
        for x, y in ((8, 16), (9, 17), (10, 17), (11, 18), (20, 13), (21, 14), (21, 15), (22, 16), (14, 21), (15, 21)):
            c.set(x, y, "veil.3")
        for spec in ((12, 16, 3, 5, -0.3), (17, 14, 4, 6, 0.1), (23, 19, 3, 4, 0.4)):
            crystal(c, *spec, ramp="veil")
    else:
        for x, y in ((8, 16), (9, 17), (10, 17), (11, 18), (20, 13), (21, 14), (21, 15), (22, 16)):
            c.set(x, y, "veil.1")
        for x, y in ((11, 14), (17, 12), (22, 18)):
            c.stamp(x, y, [".oo.", "o00o", "o00m", ".mm."], {"o": "nature_basalt.1", "0": "nature_basalt.0",
                                                           "m": "nature_basalt.4"})
    return c


# ------------------------------------------------------------------ herbs

def base(c: Canvas) -> None:
    shadow_ellipse(c, 16, 27, 10, 2.5)


def cut_stems(c: Canvas, xs, ramp: str, height: int = 4) -> None:
    for x in xs:
        stroke(c, [(x, 27), (x, 27 - height)], [f"{ramp}.1", f"{ramp}.2"])
        c.set(round(x - 0.5), 27 - height - 1, f"{ramp}.4")   # the pale cut end


def rosette_leaves(c: Canvas, ramp: str, n: int, length: float, width: float, spread=(-2.9, -0.25),
                   cy: int = 27, lit=4, mid=3, dark=2) -> None:
    """Leaves fanned out from the foot of the plant. Each leaf gets its own
    outline, upright ones behind and sideways ones in front, so they read as
    separate leaves and not as one lump."""
    angles = [spread[0] + (spread[1] - spread[0]) * k / max(1, n - 1) for k in range(n)]
    for k, a in sorted(enumerate(angles), key=lambda e: abs(e[1] + math.pi / 2)):
        one = Canvas(32, 32)
        leaf(one, 16 + math.cos(a) * 1.5, cy, a, length * (0.8 + 0.25 * math.sin(k * 2.3)), width, ramp,
             lit, mid, dark)
        outline(one, 1)
        paint_over(c, one)
    despeckle(c)


def sage(full: bool) -> Canvas:
    c = Canvas(32, 32); base(c)
    rosette_leaves(c, "nature_sage", 11 if full else 6, 11 if full else 7, 5)
    outline(c, 1); despeckle(c)
    if full:
        for x, top in ((11, 6), (16, 4), (21, 7)):
            stroke(c, [(x, 20), (x, top)], ["nature_sage.2", "nature_sage.3"])
            for y in range(top, top + 9, 2):
                c.stamp(x - 2, y, ["pq"], {"p": "nature_lilac.4", "q": "nature_lilac.2"})
                c.stamp(x, y + 1, ["pq"], {"p": "nature_lilac.3", "q": "nature_lilac.2"})
    else:
        cut_stems(c, (12, 16, 20), "nature_sage", 6)
    return c


def rue(full: bool) -> Canvas:
    c = Canvas(32, 32); base(c)
    ry = 8 if full else 5
    leaf_crown(c, (16, 27 - ry, 11 if full else 8, ry), "nature_rue", None, 4, 5, "rue" + str(full), leafy=0.3,
               scale=3, bumps=0.35)
    if full:
        for x, y in ((9, 10), (15, 7), (21, 9), (12, 14), (19, 13)):
            c.stamp(x, y, [".y.", "yoy", ".y."], {"y": "bloom_yellow.3", "o": "bloom_yellow.1"})
    else:
        cut_stems(c, (11, 16, 21), "nature_rue", 7)
    return c


def yarrow(full: bool) -> Canvas:
    c = Canvas(32, 32); base(c)
    blades(c, "yarrow-leaves", 9, "leaf", (6, 10), sway=1.5)
    if full:
        for x, top in ((10, 8), (17, 5), (23, 9)):
            stroke(c, [(x, 26), (x - 1, top + 2)], ["leaf.1", "leaf.2"])
            c.stamp(x - 3, top - 1, [".whw.", "wwwww", ".ddd."],
                    {"w": "bloom_white.2", "h": "bloom_white.3", "d": "bloom_white.1"})
    else:
        cut_stems(c, (10, 17, 23), "leaf", 6)
    return c


MARIGOLD = ["..hhh..", ".hmhmh.", "hmdddmh", "hhdcdhm", "mhdddmm", ".mmhmm.", "..ddd.."]


def marigold(full: bool) -> Canvas:
    """Big round orange heads on leafy stems, as in its icon."""
    c = Canvas(32, 32); base(c)
    rosette_leaves(c, "leaf", 7, 9, 5)
    if full:
        for x, top in ((7, 8), (24, 9), (16, 3)):
            stroke(c, [(16 + (x - 16) * 0.3, 25), (x, top + 5)], ["leaf.1", "leaf.2"])
            c.stamp(x - 3, top, MARIGOLD, {"h": "bloom_orange.3", "m": "bloom_orange.2", "d": "bloom_orange.1",
                                           "c": "bloom_orange.0"})
            c.set(x - 1, top, "bloom_orange.4")
    else:
        cut_stems(c, (13, 16, 19), "leaf", 8)
    return c


def wormwood(full: bool) -> Canvas:
    c = Canvas(32, 32); base(c)
    rng = rng_for("wormwood")
    for k in range(9 if full else 6):
        x = 9 + k * 1.8
        h = rng.randint(14, 20) if full else rng.randint(4, 6)
        pts = bend(x, 27, x + rng.uniform(-3, 3), 27 - h, rng.uniform(-1.5, 1.5))
        stroke(c, pts, ["nature_wormwood.1", "nature_wormwood.3", "nature_wormwood.4"])
        for s, (px, py) in enumerate(pts[1:-1]):
            c.set(round(px - 1.5), round(py - 0.5), "nature_wormwood.4")
            c.set(round(px + 0.5), round(py + 0.5), "nature_wormwood.2")
        if full:
            tx, ty = pts[-1]
            c.set(round(tx - 0.5), round(ty - 1.5), "bloom_yellow.2")
            c.set(round(tx - 0.5), round(ty - 2.5), "bloom_yellow.3")
        else:
            c.set(round(pts[-1][0] - 0.5), round(pts[-1][1] - 1.5), "nature_wormwood.5")
    return c


def vervain(full: bool) -> Canvas:
    c = Canvas(32, 32); base(c)
    rosette_leaves(c, "leaf", 6, 6, 3, spread=(-2.8, -0.35))
    outline(c, 1); despeckle(c)
    if full:
        for (x0, x1, top) in ((15, 9, 6), (16, 16, 3), (17, 23, 6), (16, 12, 11), (16, 20, 10)):
            stroke(c, [(x0, 25), (x1, top + 4)], ["leaf.1", "leaf.2"])
            c.stamp(x1 - 1, top, ["p", "q", "p", "q"], {"p": "nature_lilac.4", "q": "nature_lilac.2"})
    else:
        cut_stems(c, (14, 16, 18), "leaf", 5)
    return c


def henbane(full: bool) -> Canvas:
    c = Canvas(32, 32); base(c)
    rosette_leaves(c, "nature_sage", 8 if full else 5, 12 if full else 8, 6, spread=(-2.9, -0.25))
    outline(c, 1); despeckle(c)
    if full:
        for x, y in ((9, 9), (15, 6), (20, 10), (13, 13)):
            stroke(c, [(16, 24), (x + 2, y + 2)], ["leaf.1", "leaf.2"])
        for x, y in ((9, 9), (15, 6), (20, 10), (13, 13)):
            c.stamp(x, y, [".ccc.", "cpvpc", ".ccc."], {"c": "bloom_yellow.3", "p": "bloom_white.2",
                                                        "v": "nature_lilac.0"})
    else:
        cut_stems(c, (13, 18), "nature_sage", 6)
    return c


def belladonna(full: bool) -> Canvas:
    c = Canvas(32, 32); base(c)
    rosette_leaves(c, "nature_yew", 9 if full else 5, 13 if full else 7, 6, lit=5, mid=4, dark=3)
    outline(c, 1); despeckle(c)
    if full:
        stroke(c, [(16, 24), (17, 9)], ["nature_yew.2", "nature_yew.3"])
        for x, y in ((9, 15), (13, 12), (20, 13), (22, 18), (11, 20)):
            c.stamp(x, y, ["hh", "dd"], {"h": "nature_nightshade.5", "d": "nature_nightshade.2"})
        c.stamp(16, 6, [".p.", "ppd", "pdd"], {"p": "nature_lilac.3", "d": "nature_lilac.1"})
    else:
        cut_stems(c, (13, 19), "nature_yew", 6)
    return c


def mandrake(full: bool) -> Canvas:
    c = Canvas(32, 32); base(c)
    if full:
        for k in range(8):
            a = -math.pi + k * math.pi / 7
            leaf(c, 16, 21, a, 11, 5, "leaf", 4, 3, 2)
        for k in range(3):   # leaves towards the viewer, lying on the ground
            leaf(c, 16, 21, 0.6 + k * 0.95, 8, 5, "leaf", 3, 2, 1)
        outline(c, 1); despeckle(c)
        c.stamp(13, 17, [".pp.", "pqqp", ".rr."], {"p": "nature_lilac.4", "q": "nature_lilac.2", "r": "sand.3"})
    else:   # pulled out: a hole in the earth and a heap of soil
        for y in range(18, 27):
            for x in range(6, 27):
                d = ((x + 0.5 - 16) / 9) ** 2 + ((y + 0.5 - 22) / 4) ** 2
                if d <= 1:
                    c.set(x, y, "dirt.2" if d > 0.55 else "dirt.0" if y < 22 else "dirt.1")
        c.stamp(19, 16, [".hh.", "hmmm", "mmdd"], {"h": "dirt.4", "m": "dirt.3", "d": "dirt.2"})
        leaf(c, 7, 24, -2.6, 6, 3, "leaf", 4, 3, 2)
        leaf(c, 24, 25, -0.4, 5, 3, "leaf", 4, 3, 2)
        outline(c, 1)
    return c


def veil_lily(full: bool) -> Canvas:
    c = Canvas(32, 32); base(c)
    blades(c, "lily-leaves", 7, "nature_dragon_leaf", (8, 13) if full else (6, 9), sway=2, spread=(6, 25))
    if full:
        stroke(c, [(16, 26), (15, 9)], ["nature_dragon_leaf.1", "nature_dragon_leaf.3"])
        c.stamp(10, 2, ["h.....h", "hh...hh", ".hfwfh.", ".ffwff.", "..fbf..", "..bbb..", "...b..."],
                {"h": "veil.5", "f": "veil.4", "w": "bloom_white.3", "b": "veil.2"})
    else:
        cut_stems(c, (16,), "nature_dragon_leaf", 9)
    return c


def mist_moss(full: bool) -> Canvas:
    c = Canvas(32, 32); base(c)
    if full:
        blobs = [Blob(16, 20, 11, 7, 1, bumps=0.3, lobe=3), Blob(11, 16, 6, 5, 2, bumps=0.3, lobe=3),
                 Blob(21, 15, 6, 5, 3, bumps=0.3, lobe=3)]
    else:   # scraped off: bare earth with a few tufts left
        for y in range(20, 27):
            for x in range(6, 27):
                d = ((x + 0.5 - 16) / 10) ** 2 + ((y + 0.5 - 23.5) / 3.5) ** 2
                if d <= 1:
                    c.set(x, y, "dirt.1" if d > 0.6 else "dirt.2")
        blobs = [Blob(10, 22, 3, 2, 4, bumps=0.3, lobe=3), Blob(20, 23, 3.5, 2, 5, bumps=0.3, lobe=3)]
    layer = Canvas(32, 32)
    shade(layer, sorted(blobs, key=lambda b: b.cy), Style("nature_mist_leaf", leafy=0.35, scale_w=3, scale_h=3,
                                                          offset=0.0 if full else -0.2), 5)
    paint_over(c, layer)
    if full:
        for x, y in ((9, 15), (14, 13), (20, 14), (24, 17), (17, 17)):
            c.set(x, y, "bloom_white.3"); c.set(x, y + 1, "nature_mist_leaf.4")
    return c


def ash_bloom(full: bool) -> Canvas:
    c = Canvas(32, 32); base(c)
    rosette_leaves(c, "nature_ash", 6, 8, 4, spread=(-2.8, -0.35), lit=5, mid=4, dark=3)
    outline(c, 1); despeckle(c)
    if full:
        for x, top in ((11, 9), (19, 6)):
            stroke(c, [(x + 2, 26), (x + 2, top + 4)], ["nature_ash.1", "nature_ash.3"])
            c.stamp(x - 1, top - 1, [".p.p.", "ppcpp", ".pep.", "..p.."],
                    {"p": "nature_ash.4", "c": "fire.4", "e": "fire.2"})
    else:
        cut_stems(c, (13, 21), "nature_ash", 6)
        c.set(12, 20, "fire.2")   # an ember still glowing on a cut stem
    return c


def mushroom_ring(full: bool) -> Canvas:
    c = Canvas(32, 32)
    shadow_ellipse(c, 16, 19, 13, 6)
    for k in range(8):
        a = math.pi + k * 2 * math.pi / 8
        x, y = 16 + math.cos(a) * 11, 15 + math.sin(a) * 6
        if full:
            mushroom(c, round(x) - 2, round(y) + 2, 5 if math.sin(a) < 0.1 else 4, "nature_mushcap",
                     dim=math.sin(a) > 0.1)   # the near ones stand in the shade of the ring
        else:
            c.stamp(round(x) - 1, round(y), ["hm", "md"], {"h": "sand.3", "m": "sand.2", "d": "sand.1"})
    outline(c, 0)
    return c


def flax(full: bool) -> Canvas:
    c = Canvas(32, 32); base(c)
    rng = rng_for("flax")
    for k in range(10):
        x = 8 + k * 1.7
        h = rng.randint(14, 21) if full else rng.randint(3, 5)
        ramp = "leaf" if full else "nature_drygrass"
        pts = bend(x, 27, x + rng.uniform(-2.5, 2.5), 27 - h, rng.uniform(-1, 1), 3)
        stroke(c, pts, [f"{ramp}.1", f"{ramp}.2", f"{ramp}.3"])
        if full:
            tx, ty = pts[-1]
            c.stamp(round(tx) - 1, round(ty) - 2, [".a.", "aca", ".b."] if k % 2 else ["ab", "bb"],
                    {"a": "bloom_blue.3", "b": "bloom_blue.2", "c": "bloom_white.3"})
        else:
            c.set(round(pts[-1][0] - 0.5), round(pts[-1][1] - 1.5), "nature_drygrass.5")
    return c


def fishing_spot(frame: int) -> Canvas:
    """Rings of broken ripples that grow, a dark fish turning below and a splash."""
    c = Canvas(32, 32)
    r = 4 + frame * 2.6
    for k in range(int(2 * math.pi * r)):
        a = k / r
        if math.sin(a * 3 + frame) < -0.5:   # broken arcs, not a closed ring
            continue
        x, y = 16 + math.cos(a) * r, 16 + math.sin(a) * r * 0.55
        c.set(round(x - 0.5), round(y - 0.5), "water.5" if math.sin(a) < 0 else "water.3")
    r2 = max(2.0, r - 5)
    for k in range(int(2 * math.pi * r2)):
        a = k / r2
        x, y = 16 + math.cos(a) * r2, 16 + math.sin(a) * r2 * 0.55
        if math.sin(a) < 0.2:
            c.set(round(x - 0.5), round(y - 0.5), "water.4")
    fx = 11 + frame * 3
    c.stamp(fx, 18, ["..ddd..d", ".ddddddd", "..ddd..d"], {"d": "water.0"})
    if frame in (1, 2):
        c.stamp(14 + frame, 9 - frame, [".h.", "h.h", ".m."], {"h": "water.5", "m": "water.4"})
    return c


HERBS = {"sage": sage, "rue": rue, "yarrow": yarrow, "marigold": marigold, "wormwood": wormwood, "vervain": vervain,
         "henbane": henbane, "belladonna": belladonna, "mandrake": mandrake, "veil_lily": veil_lily,
         "mist_moss": mist_moss, "ash_bloom": ash_bloom}


def main():
    ores = {"ore_copper": "copper", "ore_tin": "nature_tin", "ore_iron": "nature_rust",
            "ore_silver": "nature_silver", "ore_coal": "nature_coal"}
    for node, ore in ores.items():
        save(f"node.{node}@full", f"nodes/{node}@full.sprite", [vein(ore, True)], ["blocks"], collision=VEIN_COLLISION)
        save(f"node.{node}@depleted", f"nodes/{node}@depleted.sprite", [vein(ore, False)], ["blocks"],
             collision=VEIN_COLLISION)
    for node, recipe in (("stone", quarry), ("gem_cluster", geode), ("ore_veil", veil_vein)):
        save(f"node.{node}@full", f"nodes/{node}@full.sprite", [recipe(True)], ["blocks"], collision=VEIN_COLLISION)
        save(f"node.{node}@depleted", f"nodes/{node}@depleted.sprite", [recipe(False)], ["blocks"],
             collision=VEIN_COLLISION)
    plants = {f"herb_{k}": v for k, v in HERBS.items()} | {"mushroom_ring": mushroom_ring, "cotton": flax}
    for node, recipe in plants.items():
        save(f"node.{node}@full", f"nodes/{node}@full.sprite", [recipe(True)])
        save(f"node.{node}@picked", f"nodes/{node}@picked.sprite", [recipe(False)])
    save("node.fishing_spot", "nodes/fishing_spot.sprite", [fishing_spot(f) for f in range(4)])
    print("nodes written")


if __name__ == "__main__":
    main()
