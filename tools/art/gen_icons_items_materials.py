"""Icons of catalog section 5.1: materials (ores, bars, stones, gems, herbs,
leather, cloth, wood, fish, meat...). Engine and ramps: gen_icons_items.py."""

from __future__ import annotations

from gen_icons_items import (Icon, ellipse, line, poly, rect, ring, rotate, shift, glyph, grow,
                             outline_of, arc)


def facets(icon: Icon, ramp: str, faces: list[tuple[list[tuple[float, float]], int]]) -> None:
    """A faceted solid (rock, ingot, gem): each face is a flat tone; the
    outline goes around the whole solid only."""
    for points, tone in faces:
        icon.add(poly(points), ramp, flat=tone, inner=False)


def swaps(base_ramp: str, names: dict[str, str], extra: dict[str, dict[str, str]] | None = None):
    out = {}
    for name, ramp in names.items():
        out[name] = {base_ramp: ramp}
        if extra and name in extra:
            out[name].update(extra[name])
    return out


# ---------------------------------------------------------------- shared bits

def leaf(cx: float, cy: float, length: float, width: float, angle: float) -> set:
    """A pointed leaf centred on (cx, cy), `angle` in degrees (0 = right)."""
    return rotate(ellipse(cx, cy, length / 2, width / 2), cx, cy, angle)


def cuboid(i: Icon, ramp: str, x: int, y: int, w: int, h: int, d: int, tones=(4, 3, 2)) -> None:
    """A block seen from above and the front: top face, front face, right side."""
    facets(i, ramp, [
        ([(x, y + d), (x + d, y), (x + w + d, y), (x + w + d, y + h), (x + w, y + h + d), (x, y + h + d)], tones[2]),
        ([(x, y + d), (x + d, y), (x + w + d, y), (x + w, y + d)], tones[0]),
        ([(x, y + d), (x + w, y + d), (x + w, y + h + d), (x, y + h + d)], tones[1]),
    ])


def twine(i: Icon, x: int, y: int, ramp: str = "it_linen") -> None:
    i.add(rect(x, y, 5, 2), ramp, levels=(2, 3, 4, 4), reach=1)


# ---------------------------------------------------------------- ore and bars

def ore(metal: str = "it_copper", rock: str = "it_ore_rock") -> Icon:
    i = Icon()
    # a broken chunk of rock: lit top face, front faces in light and shade
    facets(i, rock, [
        ([(4, 15), (10, 6), (20, 4), (27, 9), (28, 19), (24, 27), (11, 28), (4, 23)], 2),
        ([(4, 15), (10, 6), (20, 4), (27, 9), (18, 13), (8, 16)], 4),
        ([(4, 15), (8, 16), (18, 13), (17, 27), (11, 28), (4, 23)], 3),
    ])
    # nuggets of metal growing out of the faces
    for pts in ([(9, 10), (13, 8), (15, 11), (12, 14), (8, 13)],
                [(18, 7), (22, 6), (23, 9), (19, 11)],
                [(8, 19), (12, 18), (13, 22), (9, 24)],
                [(19, 16), (24, 15), (25, 20), (21, 23), (18, 21)],
                [(14, 15), (16, 14), (17, 17), (14, 18)]):
        i.add(poly(pts) | set(pts), metal, levels=(1, 2, 3, 4), reach=1, bias=0.7, glint=0.75)
    for x, y in ((10, 10), (19, 7), (9, 19), (20, 16)):
        i.px(x, y, f"{metal}.5")
    return i


def ore_veil() -> Icon:
    i = ore("it_veilmetal", "it_ore_rock")
    # crystals of the Other World growing out of the rock
    facets(i, "it_veil_glow", [
        ([(12, 9), (14, 2), (18, 5), (17, 12)], 3),
        ([(12, 9), (14, 2), (15, 4), (15, 11)], 4),
        ([(19, 10), (23, 3), (26, 6), (23, 12)], 3),
        ([(19, 10), (23, 3), (23, 11)], 4),
    ])
    i.px(14, 4, "it_veil_glow.5")
    i.px(23, 5, "it_veil_glow.5")
    return i


def bar(metal: str = "it_copper") -> Icon:
    i = Icon()
    # an ingot seen from the front and above: narrow top, wide foot
    facets(i, metal, [
        ([(4, 22), (8, 13), (24, 13), (28, 22), (26, 25), (6, 25)], 2),   # body
        ([(8, 13), (24, 13), (21, 17), (11, 17)], 4),                      # top face
        ([(4, 22), (8, 13), (11, 17), (9, 23)], 3),                        # left slope (lit)
        ([(9, 23), (11, 17), (21, 17), (23, 23)], 3),                      # front face
        ([(6, 25), (4, 22), (9, 23), (23, 23), (28, 22), (26, 25)], 1),    # base
    ])
    i.paint(line([(10, 14), (17, 14)]), f"{metal}.5")
    i.paint(line([(12, 18), (14, 18)]), f"{metal}.4")
    i.px(6, 21, f"{metal}.4")
    return i


def bar_veil() -> Icon:
    i = bar("it_veilmetal")
    # a glowing seam of the Other World across the front
    i.paint(line([(12, 21), (15, 19), (18, 21), (20, 19)]), "it_veil_glow.4")
    i.px(15, 19, "it_veil_glow.5")
    return i


# ---------------------------------------------------------------- stone and gems

def stone_rough() -> Icon:
    i = Icon()
    facets(i, "it_stone", [
        ([(5, 17), (9, 9), (17, 6), (25, 9), (28, 17), (25, 25), (13, 27), (6, 24)], 2),
        ([(5, 17), (9, 9), (17, 6), (25, 9), (19, 14), (10, 17)], 4),
        ([(5, 17), (10, 17), (19, 14), (20, 26), (13, 27), (6, 24)], 3),
    ])
    i.paint(line([(12, 20), (14, 22)]), "it_stone.2")
    i.paint(line([(21, 18), (23, 21)]), "it_stone.1")
    return i


def stone_cut() -> Icon:
    i = Icon()
    cuboid(i, "it_stone", 5, 9, 17, 11, 5)
    i.paint(line([(6, 19), (21, 19)]), "it_stone.2")
    i.paint(line([(9, 11), (21, 11)]), "it_stone.5")
    return i


def stone_block() -> Icon:
    i = Icon()
    cuboid(i, "it_stone", 3, 9, 20, 15, 6, tones=(3, 2, 1))
    # chisel marks and an iron lifting ring on top
    i.add(ring(15, 11, 3.2, 1.6, 1.8, 0.8), "it_iron", levels=(2, 3, 4, 5), reach=1)
    for x, y in ((6, 19), (10, 23), (14, 18), (18, 24), (8, 26)):
        i.px(x, y, "it_stone.1")
    i.paint(line([(4, 16), (22, 16)]), "it_stone.3")
    return i


def gem_rough(gem: str = "it_ruby") -> Icon:
    i = Icon()
    facets(i, "it_ore_rock", [
        ([(5, 25), (9, 22), (23, 21), (28, 25), (24, 28), (8, 28)], 1),
        ([(5, 25), (9, 22), (23, 21), (28, 25)], 2),
    ])
    # three raw crystals: lit left face, dark right face
    for (bx, by, top, w) in ((7, 25, 10, 6), (13, 24, 3, 8), (21, 24, 8, 6)):
        mid = bx + w // 2
        facets(i, gem, [
            ([(bx, by), (bx, top + 3), (mid, top), (bx + w, top + 3), (bx + w, by)], 2),
            ([(bx, by), (bx, top + 3), (mid, top), (mid, by)], 3),
            ([(bx, top + 3), (mid, top), (bx + w, top + 3), (mid, top + 4)], 4),
        ])
        i.px(bx + 1, top + 3, f"{gem}.5")
        i.px(mid, top + 1, f"{gem}.5")
    return i


def gem_cut(gem: str = "it_ruby") -> Icon:
    i = Icon()
    # a round brilliant seen from above at an angle: crown on top, pavilion below
    facets(i, gem, [
        ([(9, 10), (13, 6), (19, 6), (23, 10), (26, 14), (16, 27), (6, 14)], 2),
        ([(6, 14), (9, 10), (13, 6), (19, 6), (23, 10), (26, 14)], 4),
        ([(11, 11), (21, 11), (19, 14), (13, 14)], 5),            # table
        ([(6, 14), (11, 11), (13, 14)], 3),
        ([(26, 14), (21, 11), (19, 14)], 3),
        ([(6, 14), (13, 14), (16, 27)], 3),                       # lit pavilion facet
        ([(26, 14), (19, 14), (16, 27)], 1),
    ])
    i.paint(line([(13, 14), (16, 26)]), f"{gem}.2")
    i.px(14, 8, f"{gem}.5")
    return i


GEMS = {"sapphire": "it_sapphire", "emerald": "it_emerald", "amethyst": "it_amethyst",
        "topaz": "it_topaz", "pearl": "it_pearl"}


# ---------------------------------------------------------------- herbs

def sprig(i: Icon, stem_ramp: str, leaves: list[tuple], leaf_ramp: str, stem=((9, 27), (16, 17), (22, 7)),
          levels=(2, 3, 4, 5)):
    i.add(line(list(stem), 1.6), stem_ramp, levels=(1, 2, 2, 3), reach=1)
    for cx, cy, ln, wd, ang in leaves:
        i.add(leaf(cx, cy, ln, wd, ang), leaf_ramp, levels=levels, reach=1, bias=0.5)


def herb_sage() -> Icon:
    i = Icon()
    sprig(i, "it_leaf_grey", [(10, 21, 11, 5, -150), (20, 21, 11, 5, -30), (11, 13, 10, 5, -135),
                              (22, 12, 10, 5, -45), (17, 6, 9, 4.6, -85), (16, 17, 7, 4, -95)], "it_leaf_grey",
          stem=((10, 28), (15, 18), (17, 6)))
    twine(i, 8, 25)
    return i


def herb_rue() -> Icon:
    i = Icon()
    sprig(i, "it_leaf", [(10, 20, 8, 5, -160), (20, 22, 8, 5, -20), (11, 13, 8, 5, -150),
                         (21, 15, 8, 5, -30), (15, 9, 7, 5, -110)], "it_leaf_grey", stem=((10, 28), (15, 17), (18, 8)))
    dots(i, ((16, 4), (19, 5), (22, 7), (13, 5), (18, 2), (24, 10)), "it_flower_yellow")
    twine(i, 8, 25)
    return i


def herb_yarrow() -> Icon:
    i = Icon()
    sprig(i, "it_leaf", [(11, 22, 10, 3, -140), (20, 20, 10, 3, -40), (12, 16, 9, 3, -150), (19, 14, 8, 3, -35)],
          "it_leaf", stem=((10, 28), (14, 18), (16, 11)))
    i.add(line([(16, 11), (10, 8)]) | line([(16, 11), (22, 7)]) | line([(16, 11), (16, 7)]), "it_leaf", flat=2)
    i.add(ellipse(16, 6.5, 10, 4.2), "it_flower_white", levels=(2, 3, 4, 5), reach=1, bias=0.6)
    for x in range(9, 24, 3):
        i.px(x, 5 + (x % 2), "it_flower_white.5")
    twine(i, 8, 25)
    return i


def herb_wormwood() -> Icon:
    i = Icon()
    stem = ((9, 28), (15, 17), (20, 4))
    plant = set()
    for k, (x, y) in enumerate(((12, 22), (14, 17), (16, 13), (18, 9), (19, 5))):
        n = 7 - k * 0.8
        for side in (-1, 1):
            for j in range(3):
                plant |= leaf(x + side * (2 + j * n / 3), y - 1 - j + (j == 2), 4.5, 3, -90 + side * 50)
    plant |= line(list(stem), 2)
    i.add(plant, "it_leaf_grey", levels=(2, 3, 4, 5), reach=1, bias=0.8)
    i.paint(line(list(stem)) - outline_of(plant), "it_leaf_grey.2")
    twine(i, 8, 25)
    return i


def herb_vervain() -> Icon:
    i = Icon()
    i.add(leaf(18, 22, 10, 4, -35) | leaf(8, 22, 9, 4, -145), "it_leaf", levels=(1, 2, 3, 4), reach=1)
    for stem in (((11, 28), (13, 15), (12, 4)), ((12, 28), (18, 15), (22, 5)), ((11, 28), (8, 17), (5, 8))):
        i.add(line(list(stem), 1.4), "it_leaf", levels=(1, 2, 2, 3), reach=1)
        tip = stem[-1]
        i.add(line([tip, (tip[0] + (stem[1][0] - tip[0]) * 0.5, tip[1] + 7)], 3), "it_flower_violet",
              levels=(3, 4, 4, 5), reach=1, bias=0.8)
    twine(i, 9, 25)
    return i


def herb_henbane() -> Icon:
    i = Icon()
    sprig(i, "it_leaf", [(9, 21, 12, 6, -150), (22, 21, 12, 6, -30), (11, 15, 8, 4, -160)], "it_leaf_grey",
          stem=((15, 28), (15, 18), (16, 13)))
    i.add(ellipse(16, 9.5, 7.5, 6.5), "it_flower_yellow", levels=(2, 3, 4, 5), reach=2, bias=0.4)
    i.add(ellipse(16, 10, 2.8, 2.4), "it_flower_violet", levels=(1, 1, 2, 2), reach=1, outline=False)
    for a, b in (((12, 6), (14, 8)), ((20, 6), (18, 8)), ((11, 12), (13, 11)), ((21, 12), (19, 11))):
        i.paint(line([a, b]), "it_flower_violet.2")
    return i


def herb_belladonna() -> Icon:
    i = Icon()
    i.add(poly([(5, 4), (12, 3), (12, 11), (6, 12)]) | poly([(19, 2), (25, 4), (23, 10), (18, 9)]),
          "it_flower_violet", levels=(2, 3, 4, 5), reach=1)
    sprig(i, "it_leaf", [(10, 19, 12, 6, -140), (22, 18, 12, 6, -35), (17, 25, 10, 5, -10)], "it_leaf",
          stem=((10, 28), (15, 18), (16, 10)), levels=(1, 2, 3, 4))
    for x, y in ((13, 12), (17, 11), (15, 15), (19, 15)):
        i.add(ellipse(x + 0.5, y + 0.5, 2.3), "it_berry", levels=(1, 2, 3, 3), reach=1)
        i.px(x - 1, y - 1, "it_berry.5")
    return i


def herb_mandrake() -> Icon:
    i = Icon()
    # the forked root that looks like a little man, with its leaf tuft
    i.add(leaf(10, 7, 10, 4, -130) | leaf(21, 7, 10, 4, -50) | leaf(16, 5, 9, 4, -90), "it_leaf",
          levels=(1, 2, 3, 4), reach=1)
    body = ellipse(16, 15, 5, 5.5) | line([(14, 19), (11, 27)], 3) | line([(18, 19), (21, 27)], 3) \
        | line([(12, 14), (7, 19)], 2.4) | line([(20, 14), (25, 18)], 2.4)
    i.add(body, "it_root", levels=(1, 2, 3, 4), reach=2, bias=0.4)
    i.px(14, 13, "it_root.1")
    i.px(18, 13, "it_root.1")
    i.paint(line([(15, 17), (17, 17)]), "it_root.1")
    return i


def herb_veil_lily() -> Icon:
    i = Icon()
    i.add(line([(10, 28), (14, 20), (16, 15)]), "it_otherworld", flat=2)
    i.add(leaf(10, 22, 10, 3.4, -120) | leaf(19, 24, 9, 3, -45), "it_otherworld", levels=(1, 2, 3, 4), reach=1)
    for pts in ([(16, 15), (8, 9), (12, 4), (16, 10)], [(16, 15), (24, 9), (20, 4), (16, 10)],
                [(16, 15), (13, 3), (16, 1), (19, 3)]):
        i.add(poly(pts), "it_veil_glow", levels=(2, 3, 4, 5), reach=1, bias=0.5)
    i.add(ellipse(16.5, 12.5, 1.5), "it_otherworld", levels=(4, 5, 5, 5), outline=False)
    for x, y in ((6, 4), (26, 6), (24, 15)):
        i.px(x, y, "it_veil_glow.5")
    return i


def herb_mist_moss() -> Icon:
    i = Icon()
    # a bumpy clump of grey-green moss with pale tips, and soft mist drifting over it
    clump = ellipse(16, 21, 12, 6.5)
    for cx, cy, r in ((8, 17, 4.5), (13, 14, 5), (19, 13, 5.5), (24, 17, 4.5)):
        clump |= ellipse(cx, cy, r)
    i.add(clump, "it_leaf_grey", levels=(1, 2, 3, 4), reach=2, bias=0.6)
    for x, y in ((8, 14), (12, 11), (17, 10), (21, 10), (25, 14), (14, 18), (20, 19), (10, 21), (23, 22)):
        i.px(x, y, "it_leaf_grey.5")
        i.px(x + 1, y, "it_leaf_grey.4")
    for cx, cy, rx in ((10, 6, 6), (22, 8, 5), (6, 16, 3.5)):
        i.add(ellipse(cx, cy, rx, 1.6), "it_mist", flat=4, outline=False, inner=False)
        i.add(ellipse(cx - 1, cy - 0.5, rx * 0.6, 0.8), "it_mist", flat=5, outline=False, inner=False)
    return i


def herb_ash_bloom() -> Icon:
    import math
    i = Icon()
    i.add(line([(12, 28), (15, 19), (16, 15)], 1.6), "it_ash", levels=(1, 2, 2, 3), reach=1)
    i.add(leaf(10, 22, 10, 4, -140) | leaf(21, 23, 9, 4, -40), "it_ash", levels=(2, 3, 4, 5), reach=1)
    for ang in range(-90, 270, 60):
        a = math.radians(ang)
        i.add(leaf(16 + 5 * math.cos(a), 10 + 4.5 * math.sin(a), 8, 5, ang), "it_fur_grey", levels=(3, 4, 4, 5),
              reach=1, bias=0.5)
    i.add(ellipse(16.5, 10.5, 3.2), "it_ember", levels=(3, 4, 5, 5), reach=1)
    for x, y in ((9, 4), (24, 3), (26, 12)):
        i.px(x, y, "it_ember.5")
    return i


def herb_mushroom() -> Icon:
    i = Icon()
    for cx, cy, r, h in ((11, 13, 6.5, 9), (21, 17, 5, 7), (16, 22, 4, 5)):
        i.add(rect(cx - 1, cy, 3, h), "it_bone", levels=(2, 3, 4, 4), reach=1)
        cap = ellipse(cx + 0.5, cy + 0.5, r, r * 0.7) - rect(cx - 8, cy + 2, 16, 8)
        i.add(cap, "it_mushroom", levels=(1, 2, 3, 4), reach=1, bias=0.6, glint=0.6)
    for x, y in ((9, 9), (13, 10), (20, 14), (16, 19)):
        i.px(x, y, "it_cream.5")
    return i


# ---------------------------------------------------------------- hides, cloth, thread

HIDE = [(6, 9), (10, 6), (13, 8), (19, 8), (22, 5), (26, 9), (24, 14), (26, 20), (23, 26), (19, 23),
        (13, 23), (9, 27), (6, 21), (8, 15)]


def leather(ramp: str, thick: int = 0, fur: bool = False) -> Icon:
    i = Icon()
    if thick:
        i.add(shift(poly(HIDE), 1, thick), ramp, flat=1)
    i.add(poly(HIDE), ramp, levels=(2, 3, 3, 4), reach=3, bias=0.5)
    if fur:
        for k, (x, y) in enumerate(((10, 11), (16, 10), (21, 12), (12, 17), (18, 16), (14, 21), (20, 20))):
            i.paint(line([(x, y), (x + 2, y + 1)]), f"{ramp}.{1 + k % 2}")
        for x, y in HIDE[::2]:
            i.px(x, y, f"{ramp}.2")
    else:
        i.paint(line([(11, 13), (20, 12)]), f"{ramp}.4")
        i.paint(line([(12, 19), (18, 19)]), f"{ramp}.2")
    return i


def scale() -> Icon:
    i = Icon()
    # three big scales in a fan, each with a ridge down the middle
    for ang, ramp_levels in ((-28, (1, 2, 3, 4)), (28, (1, 2, 3, 4)), (0, (2, 3, 4, 5))):
        s = poly([(16, 4), (22, 12), (21, 20), (16, 24), (11, 20), (10, 12)])
        s = rotate(s, 16, 26, ang)
        i.add(s, "it_fish_trout", levels=ramp_levels, reach=2, bias=0.5)
        i.paint(rotate(line([(16, 7), (16, 21)]), 16, 26, ang) & s, "it_fish_trout.2")
    return i


def cloth() -> Icon:
    i = Icon()
    # a stack of folded cloth
    for k, y in enumerate((19, 13, 7)):
        i.add(poly([(5, y + 3), (8, y), (25, y), (28, y + 3), (28, y + 6), (5, y + 6)]), "it_linen",
              levels=(1, 2, 3, 4), reach=1, bias=0.6)
    i.paint(line([(9, 10), (24, 10)]), "it_linen.5")
    i.paint(line([(9, 16), (24, 16)]), "it_linen.4")
    return i


def bolt() -> Icon:
    i = Icon()
    # a roll of cloth lying across: the body and the spiral end
    i.add(poly([(9, 7), (25, 7), (25, 23), (9, 23)]) | ellipse(25, 15, 4, 8), "it_linen", levels=(1, 2, 3, 4),
          reach=3, bias=0.5)
    i.add(ellipse(9, 15, 5, 8), "it_linen", levels=(2, 3, 4, 4), reach=1)
    i.add(ellipse(9.5, 15.5, 1.6, 3), "it_linen", flat=1, outline=False, inner=False)
    i.add(poly([(23, 22), (28, 24), (27, 28), (20, 26)]), "it_linen", levels=(2, 3, 3, 4), reach=1)
    i.paint(line([(13, 9), (22, 9)]), "it_linen.5")
    return i


def thread() -> Icon:
    i = Icon()
    i.add(rect(9, 5, 14, 4) | rect(9, 23, 14, 4), "it_wood", levels=(1, 2, 3, 4), reach=1)
    i.add(rect(11, 9, 10, 14), "it_wool", levels=(1, 2, 3, 4), reach=2, bias=0.4)
    for y in range(10, 22, 3):
        i.paint(line([(12, y), (19, y + 1)]), "it_wool.4")
    i.add(line([(21, 20), (25, 24), (27, 23)]), "it_wool", flat=3)
    return i


# ---------------------------------------------------------------- smelting, alchemy, writing

def flux() -> Icon:
    i = Icon()
    # a wooden scoop with a heap of white powder (borax)
    i.add(poly([(4, 21), (24, 18), (26, 25), (8, 28)]) | line([(24, 21), (29, 19)], 2.4), "it_wood",
          levels=(1, 2, 3, 4), reach=1)
    i.add(ellipse(14, 18, 9, 6) - rect(0, 22, 32, 10), "it_flux", levels=(2, 3, 4, 5), reach=2, bias=0.5)
    return i


def charcoal() -> Icon:
    i = Icon()
    for a, b in (((6, 24), (22, 18)), ((9, 15), (26, 21)), ((8, 19), (19, 10))):
        i.add(line([a, b], 4.4), "it_coal", levels=(2, 3, 4, 5), reach=1, bias=0.4)
    for x, y in ((12, 21), (20, 19), (14, 14)):
        i.px(x, y, "it_ember.4")
    i.px(21, 19, "it_ember.5")
    return i


def vial() -> Icon:
    i = Icon()
    i.add(ellipse(16, 21, 7, 6.5) | rect(13, 8, 6, 10), "it_glass", levels=(1, 1, 2, 3), reach=2, bias=0.8)
    i.add(rect(12, 7, 8, 2), "it_glass", levels=(2, 3, 4, 4), reach=1)
    i.add(rect(13, 3, 6, 4), "it_wood", levels=(2, 3, 4, 5), reach=1)
    i.paint(line([(11, 18), (11, 21)]), "it_glass.5")
    i.paint(line([(14, 9), (14, 14)]), "it_glass.5")
    return i


def parchment_blank() -> Icon:
    i = Icon()
    i.add(poly([(7, 6), (25, 6), (25, 26), (7, 26)]), "it_paper", levels=(2, 3, 4, 4), reach=2, bias=0.3)
    i.add(ellipse(16, 6, 11, 2.5) | ellipse(16, 26, 11, 2.5), "it_paper", levels=(1, 2, 3, 4), reach=1)
    i.add(ellipse(5.5, 6.5, 2, 2.5) | ellipse(26.5, 26.5, 2, 2.5), "it_wood", levels=(1, 2, 3, 4), reach=1)
    return i


def ink() -> Icon:
    i = Icon()
    # an inkwell with a quill standing in it
    i.add(line([(15, 15), (24, 3)], 1.4), "it_bone", flat=3)
    i.add(poly([(17, 11), (22, 2), (27, 1), (25, 6), (20, 13)]), "it_white", levels=(2, 3, 4, 5), reach=1, bias=0.6)
    i.add(ellipse(15, 22, 9, 6) | rect(7, 17, 17, 6), "it_clay", levels=(1, 2, 3, 3), reach=2, bias=0.7)
    i.add(rect(11, 14, 9, 3), "it_clay", levels=(2, 3, 4, 4), reach=1)
    i.add(rect(12, 14, 7, 1), "it_coal", flat=1, outline=False)
    i.paint(line([(9, 19), (9, 22)]), "it_clay.4")
    return i


def gears() -> Icon:
    i = Icon()
    i.add(cog(12, 12, 7, 10, 8), "it_bronze", levels=(2, 3, 4, 5), reach=2, bias=0.5)
    i.add(ring(12, 12, 4.6, 2.5), "it_bronze", flat=2, outline=False, inner=False)
    i.add(cog(22, 22, 5, 7.5, 7, 10), "it_iron", levels=(2, 3, 4, 5), reach=2, bias=0.5)
    i.add(ring(22, 22, 3.2, 1.8), "it_iron", flat=2, outline=False, inner=False)
    return i


def springs() -> Icon:
    i = Icon()
    # a coil spring standing up: the turns are slanted ovals in one shape
    coil = set()
    for k in range(6):
        coil |= rotate(ellipse(16, 9.5 + k * 3, 7, 2), 16, 9.5 + k * 3, -8)
    i.add(coil, "it_steel", levels=(2, 3, 4, 5), reach=1, bias=0.6)
    for k in range(6):
        i.paint(rotate(line([(11, 10 + k * 3), (21, 10 + k * 3)]), 16, 10 + k * 3, -8) & coil, "it_steel.1")
    i.add(line([(16, 6), (16, 3), (19, 2)], 1.6) | line([(16, 26), (16, 29), (13, 29)], 1.6), "it_steel",
          levels=(2, 3, 4, 4), reach=1)
    return i


def gunpowder() -> Icon:
    i = Icon()
    # a small keg and a heap of black powder
    i.add(ellipse(13, 14, 8, 9) - rect(0, 0, 32, 6), "it_wood", levels=(1, 2, 3, 4), reach=2, bias=0.5)
    i.add(rect(5, 10, 16, 2) | rect(5, 18, 16, 2), "it_iron", levels=(1, 2, 3, 3), reach=1)
    i.add(ellipse(13, 6.5, 6, 2), "it_wood", levels=(2, 3, 3, 4), reach=1)
    i.add(ellipse(21, 25, 7, 3.6), "it_coal", levels=(1, 2, 3, 4), reach=1, bias=0.6)
    return i


def wood_log() -> Icon:
    i = Icon()
    i.add(poly([(5, 14), (22, 6), (27, 15), (10, 24)]) | ellipse(7.5, 19, 4, 5.5), "it_wood",
          levels=(1, 2, 3, 3), reach=2, bias=0.4)
    i.add(ellipse(24.5, 10.5, 4, 5.5), "it_root", levels=(2, 3, 4, 4), reach=1)
    i.px(24, 10, "it_root.2")
    i.paint(line([(9, 16), (20, 11)]), "it_wood.1")
    i.paint(line([(12, 20), (19, 17)]), "it_wood.1")
    return i


def wood_plank() -> Icon:
    i = Icon()
    for dy in (7, 0):
        i.add(poly([(3, 18 + dy), (24, 7 + dy), (29, 10 + dy), (8, 22 + dy)]), "it_root",
              levels=(1, 2, 3, 4), reach=1, bias=0.5)
    i.paint(line([(9, 18), (23, 11)]), "it_root.2")
    i.paint(line([(9, 25), (23, 18)]), "it_root.2")
    return i


def essence_veil() -> Icon:
    i = Icon()
    flame = poly([(16, 3), (22, 13), (23, 20), (16, 27), (9, 20), (10, 13)])
    i.add(flame, "it_veil", levels=(2, 3, 4, 4), reach=2, bias=0.4)
    i.add(poly([(16, 10), (19, 17), (16, 23), (13, 17)]), "it_veil_glow", levels=(3, 4, 5, 5), reach=1,
          outline=False)
    for x, y in ((7, 8), (25, 9), (25, 24), (6, 23)):
        i.px(x, y, "it_veil_glow.5")
    return i


# ---------------------------------------------------------------- fish and meat

def fish(body: str, slim: float = 1.0, belly: str | None = None, spots: str | None = None,
         band: str | None = None, fin: str | None = None) -> Icon:
    i = Icon()
    # drawn lying flat, head to the right, then turned so the head points up-right
    ang = -32
    cx, cy = 16, 16

    def turn(m):
        return rotate(m, cx, cy, ang)

    b = ellipse(18, 16, 10.5, 4.6 * slim)
    tail = poly([(9, 16), (3, 10), (5, 16), (3, 22)])
    fins = poly([(14, 12), (19, 8 - slim), (22, 12)]) | poly([(15, 19), (18, 23), (20, 19)])
    i.add(turn(tail | fins), fin or body, levels=(1, 2, 3, 3), reach=1)
    bm = turn(b)
    i.add(bm, body, levels=(1, 2, 3, 4), reach=2, bias=0.6)
    if belly:
        i.add(turn(ellipse(18, 18.5, 8, 1.8 * slim)) & bm, belly, levels=(2, 3, 3, 4), reach=1,
              outline=False, inner=False)
    if band:
        i.paint(turn(line([(10, 16), (26, 16)])) & bm, f"{band}.3")
    if spots:
        i.paint(turn({(13, 14), (17, 13), (21, 14), (15, 17), (19, 16)}), spots)
    eye = turn({(24, 15)})
    for x, y in eye:
        i.px(x, y, "it_white.5")
        i.px(x + 1, y, f"{body}.0")
    i.paint(turn(line([(22, 13), (22, 19)])) & bm, f"{body}.2")
    return i


def fish_eel() -> Icon:
    i = Icon()
    pts = [(4, 26), (9, 22), (14, 23), (18, 18), (16, 12), (20, 8), (26, 6)]
    i.add(line(pts, 4.6), "it_fish_eel", levels=(2, 3, 4, 5), reach=1, bias=0.6)
    i.px(25, 5, "it_white.5")
    return i


def fish_veil() -> Icon:
    i = fish("it_otherworld", 1.1, belly="it_veil_glow", fin="it_veil_glow")
    for x, y in ((4, 9), (27, 22), (9, 6)):
        i.px(x, y, "it_veil_glow.5")
    return i


def meat_venison() -> Icon:
    i = Icon()
    steak = ellipse(15, 16, 11, 8)
    i.add(steak, "it_fat", levels=(1, 2, 3, 4), reach=1)
    i.add(ellipse(15, 16, 9, 6), "it_meat", levels=(1, 2, 3, 4), reach=2, bias=0.5, outline=False)
    i.paint(line([(10, 14), (13, 17), (18, 15)]), "it_fat.4")
    i.px(9, 12, "it_meat.5")
    return i


def meat_boar() -> Icon:
    i = Icon()
    # a haunch with its bone
    i.add(line([(19, 13), (27, 5)], 3) | ellipse(27, 4.5, 2.2) | ellipse(28.5, 6, 2.2), "it_bone",
          levels=(2, 3, 4, 5), reach=1)
    i.add(ellipse(13, 19, 9, 8) | ellipse(19, 13, 4.5), "it_meat", levels=(1, 2, 3, 4), reach=2, bias=0.5)
    i.add(ellipse(10, 22, 4, 3), "it_fat", levels=(2, 3, 4, 4), reach=1, outline=False)
    i.px(9, 15, "it_meat.5")
    return i


def meat_wolf() -> Icon:
    i = Icon()
    # a rack of lean dark ribs
    i.add(poly([(5, 12), (24, 7), (27, 20), (8, 25)]), "it_blood", levels=(1, 2, 3, 4), reach=2, bias=0.5)
    for k in range(4):
        x = 9 + k * 4
        i.add(line([(x, 11 - k), (x + 2, 23 - k)], 1.6), "it_bone", levels=(2, 3, 4, 4), reach=1)
    return i


METALS_ORE = {"tin": "it_tin", "iron": "it_iron", "silver": "it_silver", "coal": "it_coal", "gold": "it_gold"}
METALS_BAR = {"tin": "it_tin", "bronze": "it_bronze", "iron": "it_iron", "steel": "it_steel",
              "silver": "it_silver", "gold": "it_gold"}


def dots(i: Icon, points, ramp: str, r: float = 1.5, levels=(3, 4, 4, 5)):
    """Tiny flowers or berries: no outline, they read by color."""
    for x, y in points:
        i.add(ellipse(x + 0.5, y + 0.5, r), ramp, levels=levels, reach=1, outline=False, inner=False)


def cog(cx: float, cy: float, r_in: float, r_out: float, teeth: int, rot: float = 0) -> set:
    """A cog wheel outline: flat-topped teeth around a disc, with a hole."""
    import math
    pts = []
    for k in range(teeth):
        base = math.radians(rot + 360 * k / teeth)
        step = math.radians(360 / teeth)
        for frac, r in ((0.0, r_in), (0.18, r_out), (0.5, r_out), (0.68, r_in)):
            a = base + frac * step
            pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    return poly(pts) - ellipse(cx, cy, r_in * 0.35)


def build(writer, only=""):
    def want(sprite_id):
        return sprite_id.startswith(only) or only.startswith(sprite_id)

    if want("icon.ore"):
        writer.save("icon.ore", ore(), swaps("it_copper", METALS_ORE, {"coal": {"it_ore_rock": "it_stone"}}))
        writer.save("icon.ore_veil", ore_veil())
    if want("icon.bar"):
        writer.save("icon.bar", bar(), swaps("it_copper", METALS_BAR))
        writer.save("icon.bar_veil", bar_veil())
    if want("icon.stone"):
        writer.save("icon.stone@rough", stone_rough())
        writer.save("icon.stone@cut", stone_cut())
        writer.save("icon.stone@block", stone_block())
    if want("icon.gem"):
        writer.save("icon.gem_rough", gem_rough(), swaps("it_ruby", GEMS))
        writer.save("icon.gem_cut", gem_cut(), swaps("it_ruby", GEMS))
    if want("icon.herb"):
        for name, fn in (("sage", herb_sage), ("rue", herb_rue), ("yarrow", herb_yarrow),
                         ("wormwood", herb_wormwood), ("vervain", herb_vervain), ("henbane", herb_henbane),
                         ("belladonna", herb_belladonna), ("mandrake", herb_mandrake),
                         ("veil_lily", herb_veil_lily), ("mist_moss", herb_mist_moss),
                         ("ash_bloom", herb_ash_bloom), ("mushroom", herb_mushroom)):
            writer.save(f"icon.herb@{name}", fn())
    if want("icon.leather"):
        writer.save("icon.leather@thin", leather("it_leather_light"))
        writer.save("icon.leather@medium", leather("it_leather", 1))
        writer.save("icon.leather@thick", leather("it_leather", 2))
        writer.save("icon.leather@fur", leather("it_fur", 1, fur=True))
    if want("icon.scale"):
        writer.save("icon.scale", scale())
    cloths = {"wool": "it_wool", "silk": "it_silk", "veil": "it_veilcloth"}
    if want("icon.cloth"):
        writer.save("icon.cloth", cloth(), swaps("it_linen", cloths))
    if want("icon.bolt"):
        writer.save("icon.bolt", bolt(), swaps("it_linen", cloths))
    if want("icon.thread"):
        writer.save("icon.thread", thread())
    if want("icon.flux"):
        writer.save("icon.flux@flux", flux())
        writer.save("icon.flux@charcoal", charcoal())
    if want("icon.vial"):
        writer.save("icon.vial", vial())
    if want("icon.parchment"):
        writer.save("icon.parchment@blank", parchment_blank())
        writer.save("icon.parchment@ink", ink())
    if want("icon.gear"):
        writer.save("icon.gear@gears", gears())
        writer.save("icon.gear@springs", springs())
        writer.save("icon.gear@gunpowder", gunpowder())
    if want("icon.wood"):
        writer.save("icon.wood@log", wood_log())
        writer.save("icon.wood@plank", wood_plank())
    if want("icon.essence_veil"):
        writer.save("icon.essence_veil", essence_veil())
    if want("icon.fish"):
        writer.save("icon.fish@herring", fish("it_fish_silver", 0.8, belly="it_white"))
        writer.save("icon.fish@cod", fish("it_fish_olive", 1.25, belly="it_cream", spots="it_fish_olive.2"))
        writer.save("icon.fish@salmon", fish("it_fish_silver", 1.05, belly="it_fish_salmon"))
        writer.save("icon.fish@trout", fish("it_fish_trout", 1.0, spots="it_fish_trout.1", band="it_fish_salmon"))
        writer.save("icon.fish@eel", fish_eel())
        writer.save("icon.fish@veil", fish_veil())
    if want("icon.meat"):
        writer.save("icon.meat@venison", meat_venison())
        writer.save("icon.meat@boar", meat_boar())
        writer.save("icon.meat@wolf", meat_wolf())
