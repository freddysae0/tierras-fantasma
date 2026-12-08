"""Icons of catalog section 5.2: consumables (potions, elixirs, poisons, Breach
oils, food, bandages, scrolls, map, glyphs, siege engines, traps, spyglass).
Engine and ramps: gen_icons_items.py."""

from __future__ import annotations

import math

from gen_icons_items import Icon, arc, ellipse, glyph, line, outline_of, poly, rect, ring, rotate, shift
from gen_icons_items_materials import facets, leaf, swaps


def tiers(liquid: str, names: dict[str, str]) -> dict[str, dict[str, str]]:
    """minor (the base), normal and major: a richer liquid and a nobler band."""
    return {
        "normal": {liquid: names["normal"], "it_copper": "it_silver"},
        "major": {liquid: names["major"], "it_copper": "it_gold"},
    }


# ---------------------------------------------------------------- bottles

def flask_round(liquid: str) -> Icon:
    """Round-bellied flask: glass, liquid in the lower part, metal band, cork."""
    i = Icon()
    belly = ellipse(16, 20, 9.5, 8.5)
    neck = rect(13, 6, 6, 8)
    i.add(belly | neck, "it_glass", levels=(2, 3, 4, 4), reach=2, bias=0.5)
    i.add(belly & {(x, y) for x in range(32) for y in range(17, 32)}, liquid, levels=(1, 2, 3, 4), reach=2,
          bias=0.3, outline=False)
    i.add(rect(12, 11, 8, 2), "it_copper", levels=(2, 3, 4, 5), reach=1)
    i.add(rect(13, 2, 6, 4), "it_wood", levels=(2, 3, 4, 5), reach=1)
    i.paint(line([(10, 15), (9, 18)]), "it_glass.5")
    i.px(14, 8, "it_glass.5")
    i.paint(line([(11, 21), (12, 23)]), f"{liquid}.5")
    return i


def flask_cone(liquid: str) -> Icon:
    """Conical flask (wide foot, narrow neck): the energy potions."""
    i = Icon()
    body = poly([(13, 11), (19, 11), (27, 26), (25, 28), (7, 28), (5, 26)])
    neck = rect(13, 5, 6, 7)
    i.add(body | neck, "it_glass", levels=(2, 3, 4, 4), reach=2, bias=0.5)
    i.add(body & {(x, y) for x in range(32) for y in range(18, 32)}, liquid, levels=(1, 2, 3, 4), reach=2,
          bias=0.3, outline=False)
    i.add(rect(12, 9, 8, 2), "it_copper", levels=(2, 3, 4, 5), reach=1)
    i.add(rect(13, 2, 6, 3), "it_wood", levels=(2, 3, 4, 5), reach=1)
    i.paint(line([(12, 14), (9, 20)]), "it_glass.5")
    i.paint(line([(9, 23), (8, 25)]), f"{liquid}.5")
    return i


def elixir(liquid: str = "it_attack") -> Icon:
    """Tall thin vial with a wax seal over the cork."""
    i = Icon()
    body = rect(11, 9, 10, 18) | ellipse(16, 26, 5, 2.5)
    i.add(body, "it_glass", levels=(2, 3, 4, 4), reach=2, bias=0.5)
    i.add(body & {(x, y) for x in range(32) for y in range(14, 32)}, liquid, levels=(1, 2, 3, 4), reach=2,
          bias=0.3, outline=False)
    i.add(rect(12, 6, 8, 3), "it_glass", levels=(2, 3, 4, 4), reach=1)
    i.add(ellipse(16, 4.5, 5, 2.5), liquid, levels=(2, 3, 4, 5), reach=1)
    i.paint(line([(13, 11), (13, 24)]), "it_glass.5")
    i.paint(line([(19, 16), (19, 22)]), f"{liquid}.2")
    return i


def poison(liquid: str = "it_poison_green") -> Icon:
    """Small squat bottle, a drop running down its side."""
    i = Icon()
    body = poly([(8, 14), (24, 14), (26, 27), (6, 27)])
    i.add(body | rect(13, 8, 6, 6), "it_glass", levels=(2, 3, 4, 4), reach=2, bias=0.5)
    i.add(body & {(x, y) for x in range(32) for y in range(17, 32)}, liquid, levels=(1, 1, 2, 3), reach=1,
          outline=False)
    i.add(rect(12, 4, 8, 4), "it_wood", levels=(2, 3, 4, 5), reach=1)
    i.add(line([(21, 7), (23, 11)], 2) | ellipse(23.5, 12.5, 1.8), liquid, levels=(3, 4, 4, 5), reach=1)
    # a tiny skull on a paper label
    i.add(rect(11, 18, 10, 7), "it_paper", levels=(2, 3, 3, 3), reach=1)
    i.paint(glyph(14, 19, ["###.", "#.#.", "###.", ".#.."]) | {(15, 19)}, "it_paper.0")
    i.px(15, 20, "it_paper.0")
    i.paint(line([(9, 16), (8, 21)]), "it_glass.5")
    return i


def oil_seal(liquid: str = "it_seal_oil_minor") -> Icon:
    """Flat flask of sealing oil with the silver sigil of the Seal."""
    i = Icon()
    body = poly([(7, 12), (25, 12), (27, 16), (27, 26), (25, 28), (7, 28), (5, 26), (5, 16)])
    i.add(body | rect(13, 6, 6, 6), "it_glass", levels=(2, 3, 4, 4), reach=2, bias=0.5)
    i.add(body & {(x, y) for x in range(32) for y in range(16, 32)}, liquid, levels=(1, 2, 3, 4), reach=2,
          outline=False)
    i.add(rect(12, 9, 8, 2), "it_copper", levels=(2, 3, 4, 5), reach=1)
    i.add(rect(13, 3, 6, 3), "it_wood", levels=(2, 3, 4, 5), reach=1)
    # the Seal: a closed circle with a bar across
    i.add(ring(16.5, 21.5, 4.5, 2.5), "it_silver", levels=(3, 4, 4, 5), reach=1)
    i.add(rect(14, 21, 5, 1), "it_silver", flat=4, outline=False)
    i.paint(line([(7, 15), (7, 19)]), "it_glass.5")
    return i


def oil_widen(liquid: str = "it_widen_oil_minor") -> Icon:
    """Crooked flask of widening oil, a rift mark on it and a wisp coming out."""
    i = Icon()
    body = poly([(8, 13), (22, 11), (26, 17), (25, 27), (7, 28), (5, 19)])
    i.add(body | poly([(12, 5), (18, 4), (19, 12), (13, 13)]), "it_glass", levels=(2, 3, 4, 4), reach=2, bias=0.5)
    i.add(body & {(x, y) for x in range(32) for y in range(17, 32)}, liquid, levels=(1, 2, 3, 4), reach=2,
          outline=False)
    i.add(rect(12, 9, 8, 2), "it_copper", levels=(2, 3, 4, 5), reach=1)
    # the rift: a jagged tear in a broken circle
    i.add(arc(16, 22, 4.5, 60, 330, 1.6), "it_veil_glow", levels=(3, 4, 4, 5), reach=1)
    i.paint(line([(16, 18), (15, 21), (17, 23), (16, 26)]), "it_veil_glow.5")
    i.add(arc(19, 4, 4, 150, 300, 1.4), "it_veil_glow", levels=(3, 4, 5, 5), outline=False)
    i.paint(line([(8, 16), (7, 21)]), "it_glass.5")
    return i


# ---------------------------------------------------------------- food

def food_bread() -> Icon:
    i = Icon()
    loaf = ellipse(16, 18, 12, 8)
    i.add(loaf, "it_bread", levels=(1, 2, 3, 4), reach=2, bias=0.5)
    for x in (10, 15, 20):
        i.paint(line([(x, 13), (x + 3, 17)]), "it_bread.2")
        i.paint(line([(x + 1, 13), (x + 3, 16)]), "it_cream.4")
    return i


def bowl(i: Icon, food: str, wood: str = "it_wood") -> None:
    i.add(ellipse(16, 18, 12, 9) - rect(0, 0, 32, 16), wood, levels=(1, 2, 3, 4), reach=2, bias=0.5)
    i.add(ellipse(16, 16, 12, 4.5), wood, levels=(2, 3, 3, 4), reach=1)
    i.add(ellipse(16, 16, 10, 3.2), food, levels=(1, 2, 3, 4), reach=1, outline=False, bias=0.5)


def food_stew() -> Icon:
    i = Icon()
    bowl(i, "it_stew")
    for x, y, c in ((12, 15, "it_root.4"), (18, 16, "it_meat.3"), (15, 17, "it_leaf.4"), (20, 15, "it_root.4")):
        i.px(x, y, c)
        i.px(x + 1, y, c)
    for x in (12, 17, 21):
        i.add(line([(x, 10), (x - 1, 8), (x, 6), (x - 1, 4)]), "it_white", flat=4, outline=False)
    return i


def food_pottage() -> Icon:
    i = Icon()
    bowl(i, "it_soup", "it_clay")
    i.add(line([(19, 15), (26, 5)], 2), "it_wood", levels=(2, 3, 4, 4), reach=1)
    for x, y in ((11, 16), (14, 15), (16, 17)):
        i.px(x, y, "it_soup.5")
    return i


def food_grilled_fish() -> Icon:
    i = Icon()
    i.add(line([(4, 26), (27, 5)], 1.6), "it_wood", levels=(2, 3, 4, 4), reach=1)
    b = rotate(ellipse(16, 16, 10, 4.5), 16, 16, -42)
    i.add(rotate(poly([(6, 16), (1, 11), (3, 16), (1, 21)]), 16, 16, -42), "it_crust", levels=(1, 2, 3, 3), reach=1)
    i.add(b, "it_crust", levels=(1, 2, 3, 4), reach=2, bias=0.5)
    for k in range(3):
        i.paint(rotate(line([(12 + k * 4, 13), (12 + k * 4, 19)]), 16, 16, -42) & b, "it_crust.1")
    return i


def food_empanada() -> Icon:
    i = Icon()
    # a half-moon pasty with a crimped edge
    pie = ellipse(16, 25, 13, 15) - rect(0, 25, 32, 10)
    i.add(pie, "it_crust", levels=(1, 2, 3, 4), reach=3, bias=0.5)
    edge = set()
    for k in range(9):
        a = math.radians(180 + k * 22.5)
        edge |= ellipse(16 + 12 * math.cos(a), 24.5 + 14 * math.sin(a), 1.9)
    i.add(edge - rect(0, 26, 32, 10), "it_crust", levels=(2, 3, 4, 4), reach=1)
    i.paint(line([(11, 17), (13, 18)]) | line([(17, 15), (19, 16)]) | line([(20, 20), (22, 21)]), "it_crust.2")
    return i


def food_cheese() -> Icon:
    i = Icon()
    facets(i, "it_cheese", [
        ([(4, 18), (24, 9), (28, 13), (28, 24), (6, 26), (4, 22)], 2),
        ([(4, 18), (24, 9), (28, 13), (8, 21)], 4),
        ([(4, 18), (8, 21), (8, 26), (4, 22)], 3),
    ])
    i.add(poly([(8, 21), (28, 13), (28, 24), (8, 26)]), "it_cheese", flat=3, inner=False)
    for x, y, r in ((13, 22, 1.5), (21, 19, 2), (24, 23, 1.2)):
        i.add(ellipse(x, y, r), "it_cheese", flat=1, outline=False, inner=False)
    return i


def mug(i: Icon, drink: str, ramp: str = "it_wood") -> None:
    body = rect(8, 9, 14, 18)
    i.add(ring(23, 18, 5, 2.6, 6, 3.4) - rect(0, 0, 22, 32), ramp, levels=(1, 2, 3, 3), reach=1)
    i.add(body, ramp, levels=(1, 2, 3, 4), reach=2, bias=0.4)
    i.add(rect(8, 13, 14, 2) | rect(8, 22, 14, 2), "it_iron", levels=(1, 2, 3, 4), reach=1)
    i.add(ellipse(15, 8.5, 7.5, 3), "it_cream", levels=(3, 4, 4, 5), reach=1)
    i.add(ellipse(15, 9, 5, 1.6), drink, levels=(3, 4, 4, 4), outline=False, inner=False)


def food_cider() -> Icon:
    i = Icon()
    mug(i, "it_cider", "it_clay")
    i.add(ellipse(24, 26, 4, 3.5), "it_berryred", levels=(2, 3, 4, 5), reach=1)
    i.add(line([(24, 22), (25, 20)]), "it_wood", flat=2, outline=False)
    return i


def food_mead() -> Icon:
    i = Icon()
    # a drinking horn, brim full
    horn = line([(5, 26), (8, 19), (14, 12), (22, 8)], 4.2) | ellipse(24, 8.5, 5, 5.5)
    i.add(horn, "it_bone", levels=(1, 2, 3, 4), reach=1, bias=0.5)
    i.add(line([(11, 11), (15, 16)], 2.2), "it_gold", levels=(2, 3, 4, 5), reach=1)
    i.add(ellipse(24.5, 8, 3.4, 4), "it_mead", levels=(3, 4, 4, 5), outline=False, inner=False)
    return i


def food_roast() -> Icon:
    i = Icon()
    i.add(line([(19, 13), (27, 5)], 3) | ellipse(27, 4.5, 2.2) | ellipse(28.5, 6, 2.2), "it_bone",
          levels=(2, 3, 4, 5), reach=1)
    i.add(ellipse(13, 19, 9.5, 8.5) | ellipse(19, 13, 4.5), "it_crust", levels=(1, 2, 3, 4), reach=2, bias=0.5)
    i.paint(line([(8, 16), (12, 14)]) | line([(9, 21), (14, 18)]), "it_crust.4")
    return i


def food_cake() -> Icon:
    i = Icon()
    facets(i, "it_crust", [
        ([(4, 16), (22, 9), (28, 14), (28, 24), (6, 27), (4, 23)], 2),
        ([(4, 23), (28, 17), (28, 24), (6, 27)], 3),
    ])
    i.add(poly([(4, 16), (22, 9), (28, 14), (8, 20)]) | poly([(4, 16), (8, 20), (8, 22), (4, 19)]), "it_cream",
          levels=(2, 3, 4, 5), reach=1, bias=0.5)
    i.add(rect(4, 20, 24, 2) & poly([(4, 16), (22, 9), (28, 14), (28, 24), (6, 27), (4, 23)]), "it_berryred",
          flat=3, inner=False, outline=True)
    for x, y in ((12, 13), (18, 12), (22, 14)):
        i.add(ellipse(x + 0.5, y + 0.5, 1.6), "it_berryred", levels=(3, 4, 4, 5), reach=1)
    return i


# ---------------------------------------------------------------- first aid

def bandage(cloth: str) -> Icon:
    i = Icon()
    roll = ellipse(13, 15, 8, 9)
    i.add(poly([(15, 21), (27, 20), (28, 24), (25, 27), (15, 26)]), cloth, levels=(1, 2, 3, 4), reach=1)
    i.add(roll, cloth, levels=(1, 2, 3, 4), reach=2, bias=0.5)
    i.add(ellipse(13, 15, 4, 4.5), cloth, levels=(2, 3, 4, 5), reach=1)
    i.add(ellipse(13.5, 15.5, 1.5, 1.8), cloth, flat=1, outline=False)
    i.paint(line([(19, 22), (26, 21)]), f"{cloth}.4")
    return i


def salve() -> Icon:
    i = Icon()
    i.add(ellipse(16, 20, 11, 6) | rect(5, 16, 22, 5), "it_clay", levels=(1, 2, 3, 3), reach=2, bias=0.6)
    i.add(ellipse(16, 15.5, 11, 4.5), "it_clay", levels=(2, 3, 4, 4), reach=1)
    i.add(ellipse(16, 15.5, 8.5, 3), "it_nature", levels=(2, 3, 4, 5), reach=1, outline=False)
    i.add(leaf(22, 8, 8, 4, -40), "it_leaf", levels=(2, 3, 4, 5), reach=1)
    return i


# ---------------------------------------------------------------- writing and maps

def scroll(school: str = "it_arcane") -> Icon:
    i = Icon()
    body = rotate(rect(7, 12, 18, 8), 16, 16, -35)
    i.add(body, "it_paper", levels=(2, 3, 4, 4), reach=2, bias=0.5)
    for cx, cy in ((8.5, 22.5), (23.5, 9.5)):
        i.add(rotate(ellipse(cx, cy, 2.6, 5), cx, cy, -35), "it_paper", levels=(1, 2, 3, 4), reach=1)
    i.add(rotate(rect(14, 11, 3, 10), 16, 16, -35), school, levels=(2, 3, 4, 4), reach=1)
    i.add(ellipse(17.5, 19.5, 3), school, levels=(2, 3, 4, 5), reach=1)
    i.px(16, 18, f"{school}.5")
    return i


def zone_map() -> Icon:
    i = Icon()
    sheet = poly([(4, 8), (11, 6), (18, 9), (27, 6), (28, 24), (20, 27), (12, 24), (5, 26)])
    i.add(sheet, "it_paper", levels=(2, 3, 4, 4), reach=1, bias=0.4)
    i.add(poly([(11, 6), (18, 9), (19, 26), (12, 24)]), "it_paper", flat=2, outline=False, inner=False)
    i.add(ellipse(10, 17, 4, 5) | ellipse(22, 13, 4, 3.5), "it_leaf", levels=(2, 3, 3, 4), reach=1, outline=False,
          inner=False)
    i.paint(line([(8, 22), (12, 18), (16, 19), (21, 15)]), "it_red.2")
    i.paint(line([(20, 19), (24, 23)]) | line([(24, 19), (20, 23)]), "it_red.3")
    return i


def glyph_icon(color: str = "it_c_warrior") -> Icon:
    """A rune stone with the glowing glyph of a class (the color tells which)."""
    i = Icon()
    stone = poly([(9, 4), (23, 4), (27, 10), (26, 25), (19, 28), (8, 27), (5, 20), (6, 9)])
    i.add(stone, "it_stone", levels=(1, 2, 3, 4), reach=2, bias=0.5)
    rune = line([(16, 8), (16, 24)], 2.6) | line([(16, 13), (11, 8)], 2.6) | line([(16, 13), (21, 8)], 2.6) \
        | line([(16, 18), (11, 23)], 2.6) | line([(16, 18), (21, 23)], 2.6)
    i.add(rune, color, levels=(4, 5, 5, 5), reach=1)
    return i


# ---------------------------------------------------------------- engineering

def wheel(i: Icon, cx: int, cy: int, r: float = 4) -> None:
    i.add(ellipse(cx + 0.5, cy + 0.5, r), "it_wood", levels=(1, 2, 3, 4), reach=1)
    i.add(ellipse(cx + 0.5, cy + 0.5, 1.4), "it_iron", flat=3, outline=False)


def siege_ram() -> Icon:
    i = Icon()
    i.add(poly([(5, 20), (25, 14), (27, 18), (7, 24)]), "it_wood", levels=(1, 2, 3, 4), reach=1)
    i.add(line([(5, 16), (24, 10)], 4.4), "it_wood", levels=(2, 3, 4, 4), reach=1, bias=0.5)
    i.add(poly([(23, 7), (29, 6), (29, 13), (24, 13)]), "it_iron", levels=(2, 3, 4, 5), reach=1)
    for x, y in ((8, 24), (21, 21)):
        wheel(i, x, y)
    return i


def siege_mangonel() -> Icon:
    i = Icon()
    i.add(ellipse(7, 4.5, 3.6), "it_stone", levels=(2, 3, 4, 5), reach=1)
    i.add(line([(20, 17), (8, 7)], 2.6), "it_wood", levels=(2, 3, 4, 5), reach=1)
    i.add(poly([(16, 22), (19, 13), (21, 13), (23, 22)]), "it_wood", levels=(1, 2, 3, 3), reach=1)
    i.add(rect(5, 21, 22, 4), "it_wood", levels=(1, 2, 2, 3), reach=1)
    for x, y in ((8, 26), (23, 26)):
        wheel(i, x, y, 3)
    return i


def siege_bombard() -> Icon:
    i = Icon()
    i.add(poly([(4, 22), (24, 18), (26, 24), (6, 27)]), "it_wood", levels=(1, 2, 3, 4), reach=1)
    barrel = rotate(rect(5, 11, 20, 8), 15, 15, -18)
    i.add(barrel, "it_iron", levels=(1, 2, 3, 4), reach=2, bias=0.6)
    for x in (9, 15, 21):
        i.add(rotate(rect(x, 10, 2, 10), 15, 15, -18), "it_iron", levels=(2, 3, 4, 5), reach=1)
    i.add(rotate(ellipse(25, 15, 2.5, 4.5), 25, 15, -18), "it_iron", flat=0)
    return i


def trap_jaw() -> Icon:
    i = Icon()
    # a jaw trap set open, seen from the front: two thick curved jaws rising
    # from the base like a wide "U", big bright teeth along their inner edge
    i.add(rect(3, 23, 26, 4), "it_iron", levels=(1, 2, 3, 3), reach=1)
    i.add(line([(27, 25), (30, 29)], 1.8), "it_iron", flat=2)
    jaws = ring(16, 11, 14, 9.5, 14, 9.5) - rect(0, 0, 32, 8) - rect(0, 23, 32, 10)
    i.add(jaws, "it_steel", levels=(2, 3, 4, 5), reach=2, bias=0.6)
    teeth = set()
    for y in (9, 13, 17):
        dx = 9.5 * (1 - ((y - 11) / 12) ** 2) ** 0.5
        for side in (-1, 1):
            bx = 16 + side * (dx - 0.5)
            teeth |= poly([(bx, y - 1.8), (bx - side * 4.5, y + 0.5), (bx, y + 2)])
    i.add(teeth, "it_silver", levels=(4, 4, 5, 5), reach=1, outline=False)
    i.add(ellipse(16, 22, 4, 1.8), "it_bronze", levels=(3, 4, 4, 5), reach=1)
    return i


def trap_caltrops() -> Icon:
    i = Icon()
    for cx, cy in ((10, 11), (22, 10), (11, 23), (22, 22)):
        spikes = set()
        for a in (-90, 30, 150):
            r = math.radians(a)
            spikes |= poly([(cx - 3 * math.sin(r), cy + 3 * math.cos(r)), (cx + 8.5 * math.cos(r), cy + 8.5 * math.sin(r)),
                            (cx + 3 * math.sin(r), cy - 3 * math.cos(r))])
        spikes |= ellipse(cx + 0.5, cy + 0.5, 2.4)
        i.add(spikes, "it_steel", levels=(3, 4, 4, 5), reach=1)
    return i


def trap_padlock() -> Icon:
    i = Icon()
    i.add(ring(16, 12, 7, 4.2, 7, 4.4) - rect(0, 13, 32, 20), "it_steel", levels=(2, 3, 4, 5), reach=1)
    body = rect(7, 13, 18, 14)
    i.add(body, "it_bronze", levels=(1, 2, 3, 4), reach=2, bias=0.5)
    i.add(ellipse(16, 18.5, 1.8) | rect(15, 19, 2, 4), "it_bronze", flat=0, outline=False)
    return i


def spyglass() -> Icon:
    i = Icon()
    parts = [((5, 26), (12, 19), 7, "it_bronze"), ((12, 19), (19, 12), 5.4, "it_leather_light"),
             ((19, 12), (26, 5), 4.2, "it_bronze")]
    for a, b, w, ramp in parts:
        i.add(line([a, b], w), ramp, levels=(2, 3, 4, 5), reach=1, bias=0.6)
    i.add(rotate(ellipse(6, 25, 2, 4), 6, 25, 45), "it_glass", levels=(2, 3, 3, 4), reach=1)
    i.paint(line([(20, 9), (24, 5)]), "it_bronze.5")
    return i


# ---------------------------------------------------------------- build

CLASSES = ["warrior", "paladin", "hunter", "rogue", "priest", "shaman", "mage", "warlock", "druid", "monk"]


def build(writer, only=""):
    def want(sprite_id):
        return sprite_id.startswith(only) or only.startswith(sprite_id)

    if want("icon.potion_health"):
        writer.save("icon.potion_health", flask_round("it_heal_minor"),
                    tiers("it_heal_minor", {"normal": "it_heal", "major": "it_heal_major"}))
    if want("icon.potion_energy"):
        writer.save("icon.potion_energy", flask_cone("it_energy_minor"),
                    tiers("it_energy_minor", {"normal": "it_energy", "major": "it_energy_major"}))
    if want("icon.elixir"):
        writer.save("icon.elixir", elixir("it_attack"),
                    swaps("it_attack", {"defense": "it_defense", "speed": "it_speed", "gathering": "it_gather"}))
    if want("icon.poison"):
        writer.save("icon.poison", poison("it_poison_green"),
                    swaps("it_poison_green", {"purple": "it_poison_purple", "amber": "it_poison_amber"}))
    if want("icon.oil_seal"):
        writer.save("icon.oil_seal", oil_seal("it_seal_oil_minor"),
                    tiers("it_seal_oil_minor", {"normal": "it_seal_oil", "major": "it_seal_oil_major"}))
    if want("icon.oil_widen"):
        writer.save("icon.oil_widen", oil_widen("it_widen_oil_minor"),
                    tiers("it_widen_oil_minor", {"normal": "it_widen_oil", "major": "it_widen_oil_major"}))
    if want("icon.food"):
        for name, fn in (("bread", food_bread), ("stew", food_stew), ("grilled_fish", food_grilled_fish),
                         ("empanada", food_empanada), ("cheese", food_cheese), ("cider", food_cider),
                         ("mead", food_mead), ("pottage", food_pottage), ("roast", food_roast), ("cake", food_cake)):
            writer.save(f"icon.food@{name}", fn())
    if want("icon.bandage"):
        writer.save("icon.bandage@linen", bandage("it_linen"))
        writer.save("icon.bandage@wool", bandage("it_fur_grey"))
        writer.save("icon.bandage@silk", bandage("it_pearl"))
        writer.save("icon.bandage@salve", salve())
    if want("icon.scroll"):
        writer.save("icon.scroll", scroll("it_arcane"),
                    swaps("it_arcane", {"fire": "it_fire", "frost": "it_frost", "holy": "it_holy",
                                        "shadow": "it_shadow"}))
    if want("icon.map"):
        writer.save("icon.map", zone_map())
    if want("icon.glyph"):
        writer.save("icon.glyph", glyph_icon("it_c_warrior"),
                    swaps("it_c_warrior", {c: f"it_c_{c}" for c in CLASSES[1:]}))
    if want("icon.siege"):
        writer.save("icon.siege@ram", siege_ram())
        writer.save("icon.siege@mangonel", siege_mangonel())
        writer.save("icon.siege@bombard", siege_bombard())
    if want("icon.trap"):
        writer.save("icon.trap@jaw_trap", trap_jaw())
        writer.save("icon.trap@caltrops", trap_caltrops())
        writer.save("icon.trap@padlock", trap_padlock())
    if want("icon.spyglass"):
        writer.save("icon.spyglass", spyglass())
