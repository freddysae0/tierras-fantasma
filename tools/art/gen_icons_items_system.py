"""Icons of catalog section 5.6, second part: class emblems, profession
emblems, faction emblems, status effects, stats and map markers. The race
portraits are in gen_icons_items_portraits.py. Engine and ramps:
gen_icons_items.py.

Emblems are medallions (a metal rim around a disc), so they never look like
an item or a skill: dark disc in the class color for the classes, parchment
disc for the professions.
"""

from __future__ import annotations

import math

from gen_icons_items import Icon, arc, ellipse, glyph, line, outline_of, poly, rect, ring, rotate, shift
from gen_icons_items_materials import cog, facets, leaf
from gen_icons_items_skills import (arrow_shape, axe_shape, bolt_shape, cloud_shape, dagger_shape, drop_shape,
                                    finger_gaps, flame_shape, glow, hammer_shape, hand_shape, heart_shape, shield_shape, star_shape,
                                    sword_shape, sym, totem_shape, turn)


def medallion(disc: str, rim: str = "it_bronze") -> Icon:
    i = Icon()
    i.add(ellipse(16, 16, 14.5), rim, levels=(2, 3, 4, 5), reach=1, bias=0.5, ground=True)
    i.add(ellipse(16, 16, 12), disc, levels=(1, 2, 2, 3), reach=3, bias=0.6, ground=True, outline=False)
    return i


# ---------------------------------------------------------------- class emblems

def bow_shape(cx: float = 16) -> tuple:
    limb = arc(cx + 9, 16, 13, 125, 235, 2.6)
    string = line([(cx + 1.5, 5), (cx + 1.5, 27)])
    return limb, string


def emblem(cls: str) -> Icon:
    color = f"it_c_{cls}"
    i = medallion(color)
    if cls == "warrior":
        blade, hilt = sword_shape(22, 16, 5)
        head, haft = axe_shape()
        sym(i, turn(haft, -40), "it_wood")
        sym(i, turn(head, -40), "it_steel")
        sym(i, turn(blade, 40), "it_steel")
        sym(i, turn(hilt, 40), "it_bronze")
    elif cls == "paladin":
        glow(i, star_shape(16, 11, 10, 3.5, 8, -90), "it_holy", 4)
        head, haft = hammer_shape()
        sym(i, haft, "it_wood")
        sym(i, head, "it_silver", reach=2)
    elif cls == "hunter":
        limb, string = bow_shape(10)
        glow(i, string, "it_white", 4)
        sym(i, limb, "it_wood", levels=(2, 3, 4, 4))
        shaft, head, fl = arrow_shape(9, 16, 26, 16)
        sym(i, fl, "it_white")
        sym(i, shaft, "it_wood")
        sym(i, head, "it_steel")
    elif cls == "rogue":
        # one long dagger, point down, and a drop on its tip
        blade = poly([(11, 10), (21, 10), (16, 27)])
        sym(i, blade, "it_silver", levels=(3, 4, 4, 5), reach=2)
        i.paint(line([(16, 12), (16, 23)]), "it_silver.2")
        sym(i, rect(8, 8, 17, 3), "it_bronze", levels=(2, 3, 4, 5))
        sym(i, rect(14, 3, 5, 5), "it_leather_light", levels=(2, 3, 4, 4))
    elif cls == "priest":
        glow(i, star_shape(16, 16, 11, 4, 8, -90), "it_holy", 4)
        sym(i, ellipse(16, 16, 5), "it_holy", levels=(3, 4, 5, 5))
        glow(i, ellipse(15, 15, 1.6), "it_white", 5)
    elif cls == "shaman":
        sym(i, totem_shape(16), "it_wood", levels=(2, 3, 4, 4), reach=2)
        i.paint(rect(13, 14, 2, 2) | rect(18, 14, 2, 2) | rect(13, 20, 7, 1), "it_wood.0")
    elif cls == "mage":
        sym(i, line([(9, 26), (20, 10)], 2.2), "it_wood", levels=(2, 3, 4, 4))
        sym(i, star_shape(21.5, 9.5, 7, 2.4, 4, -90), "it_arcane", levels=(3, 4, 5, 5))
        glow(i, ellipse(21.5, 9.5, 1.4), "it_white", 5)
    elif cls == "warlock":
        sym(i, flame_shape(16, 26, 18, 8), "it_fel", levels=(2, 3, 4, 5), reach=2)
        sym(i, poly([(8, 12), (6, 4), (11, 10)]) | poly([(24, 12), (26, 4), (21, 10)]), "it_bone", levels=(3, 4, 4, 5))
    elif cls == "druid":
        sym(i, leaf(14, 14, 18, 10, -55), "it_leaf", levels=(2, 3, 4, 5), reach=2)
        i.paint(line([(9, 21), (19, 7)]), "it_leaf.1")
        sym(i, ellipse(21, 22, 3.4, 4), "it_root", levels=(2, 3, 4, 4))
        sym(i, ellipse(21, 19, 3.6, 1.8), "it_wood", levels=(1, 2, 3, 3))
    elif cls == "monk":
        beads = set()
        for k in range(12):
            a = math.radians(k * 30)
            beads |= ellipse(16 + 10 * math.cos(a), 16 + 10 * math.sin(a), 1.7)
        sym(i, beads, "it_jade", levels=(3, 4, 4, 5))
        sym(i, hand_shape(15, 17), "it_skin_human", reach=2)
        finger_gaps(i, 15, 17, "it_skin_human")
    return i


CLASSES = ["warrior", "paladin", "hunter", "rogue", "priest", "shaman", "mage", "warlock", "druid", "monk"]


# ---------------------------------------------------------------- profession emblems

def profession(name: str) -> Icon:
    i = medallion("it_paper", "it_bronze")
    if name == "mining":
        facets(i, "it_ore_rock", [([(8, 24), (12, 19), (20, 18), (25, 23), (22, 27), (10, 27)], 2),
                                  ([(8, 24), (12, 19), (20, 18), (25, 23)], 3)])
        sym(i, ellipse(17, 22, 2.4), "it_copper", levels=(3, 4, 5, 5))
        sym(i, line([(9, 21), (20, 8)], 2.2), "it_wood", levels=(2, 3, 4, 4))
        sym(i, arc(24, 21, 13, 210, 285, 3), "it_iron", levels=(2, 3, 4, 5))
    elif name == "herbalism":
        sym(i, line([(12, 26), (16, 17), (18, 7)], 1.6), "it_leaf", levels=(2, 3, 3, 3))
        for cx, cy, a in ((12, 20, -150), (21, 20, -30), (12, 13, -135), (22, 12, -45)):
            sym(i, leaf(cx, cy, 8, 4.6, a), "it_leaf", levels=(2, 3, 4, 5))
        sym(i, ellipse(18.5, 6.5, 2.4), "it_flower_violet", levels=(3, 4, 4, 5))
    elif name == "skinning":
        sym(i, poly([(8, 9), (12, 7), (20, 8), (24, 7), (23, 15), (25, 23), (16, 22), (9, 25), (9, 16)]), "it_leather",
            levels=(2, 3, 3, 4), reach=2)
        sym(i, poly([(12, 21), (14, 23), (24, 12), (25, 7), (20, 10)]), "it_steel", levels=(3, 4, 4, 5))
        sym(i, line([(8, 26), (12, 22)], 3), "it_wood", levels=(2, 3, 4, 4))
    elif name == "blacksmithing":
        anvil = poly([(5, 15), (24, 15), (27, 13), (27, 17), (22, 19), (20, 24), (23, 27), (9, 27), (12, 24),
                      (10, 19), (5, 18)])
        sym(i, anvil, "it_iron", levels=(2, 3, 4, 5), reach=2)
        sym(i, line([(10, 13), (20, 4)], 2.2), "it_wood", levels=(2, 3, 4, 4))
        sym(i, turn(rect(16, 3, 8, 5), -42, 20, 5.5), "it_steel", levels=(2, 3, 4, 5))
    elif name == "leatherworking":
        hide = poly([(7, 8), (12, 6), (20, 8), (25, 6), (24, 14), (26, 22), (19, 21), (12, 25), (7, 22), (9, 15)])
        sym(i, hide, "it_leather_light", levels=(2, 3, 3, 4), reach=2)
        for k in range(5):
            i.paint(line([(11 + k * 3, 12), (12 + k * 3, 13)]), "it_leather_light.1")
        sym(i, line([(10, 26), (22, 15)], 1.6), "it_steel", levels=(3, 4, 4, 5))
        sym(i, line([(7, 28), (10, 25)], 3), "it_wood", levels=(2, 3, 4, 4))
    elif name == "tailoring":
        sym(i, rect(9, 8, 10, 3) | rect(9, 21, 10, 3), "it_wood", levels=(2, 3, 4, 4))
        sym(i, rect(10, 11, 8, 10), "it_wool", levels=(2, 3, 4, 5), reach=2)
        sym(i, line([(15, 26), (26, 7)], 1.6), "it_silver", levels=(3, 4, 5, 5))
        glow(i, arc(22, 17, 5, -80, 120, 1), "it_wool", 3)
    elif name == "alchemy":
        body = ellipse(16, 20, 8, 7.5) | rect(13, 8, 6, 7)
        sym(i, body, "it_glass", levels=(3, 4, 4, 5), reach=2)
        sym(i, ellipse(16, 21, 6, 5) & body, "it_heal", levels=(2, 3, 4, 5), outline=False)
        sym(i, rect(12, 6, 8, 3), "it_wood")
        for x, y in ((14, 18), (18, 20), (16, 4)):
            glow(i, {(x, y)}, "it_white", 5)
    elif name == "jewelcrafting":
        facets(i, "it_emerald", [
            ([(9, 12), (13, 7), (19, 7), (23, 12), (16, 26)], 2),
            ([(9, 12), (13, 7), (19, 7), (23, 12)], 4),
            ([(12, 12), (20, 12), (18, 9), (14, 9)], 5),
            ([(9, 12), (14, 12), (16, 26)], 3),
        ])
    elif name == "inscription":
        sym(i, ellipse(13, 22, 6, 4) | rect(7, 18, 13, 5), "it_clay", levels=(1, 2, 3, 3), reach=2)
        sym(i, rect(10, 16, 7, 2), "it_clay", levels=(2, 3, 4, 4))
        sym(i, poly([(15, 15), (21, 6), (26, 4), (24, 9), (18, 17)]), "it_white", levels=(2, 3, 4, 5))
        sym(i, line([(13, 18), (16, 14)], 1.2), "it_bone", levels=(2, 2, 3, 3))
    elif name == "engineering":
        sym(i, cog(13, 13, 5.5, 8, 7), "it_bronze", reach=2)
        sym(i, ring(13, 13, 3, 1.6), "it_bronze", levels=(1, 1, 2, 2), outline=False)
        sym(i, line([(15, 25), (24, 16)], 3), "it_iron", levels=(2, 3, 4, 4))
        sym(i, ellipse(25, 14, 3.6) - poly([(25, 14), (30, 9), (31, 13)]), "it_iron", levels=(2, 3, 4, 5))
    elif name == "cooking":
        sym(i, ellipse(16, 20, 10, 7) - rect(0, 0, 32, 17), "it_iron", levels=(1, 2, 3, 4), reach=2)
        sym(i, ellipse(16, 17, 10, 3), "it_iron", levels=(2, 3, 3, 4))
        sym(i, ellipse(16, 17, 8, 2), "it_stew", levels=(3, 4, 4, 4), outline=False)
        for x in (12, 17, 21):
            glow(i, line([(x, 13), (x - 1, 10), (x, 7)]), "it_white", 4)
    elif name == "fishing":
        b = turn(ellipse(17, 16, 9, 4.2), -30)
        sym(i, turn(poly([(9, 16), (4, 11), (5, 16), (4, 21)]), -30), "it_fish_silver", levels=(2, 3, 3, 4))
        sym(i, b, "it_fish_silver", levels=(2, 3, 4, 5), reach=2)
        glow(i, turn({(23, 15)}, -30), "it_fish_silver", 0)
        sym(i, arc(22, 25, 2.6, -30, 200, 1.4) | line([(24, 24), (24, 18)]), "it_steel", levels=(3, 4, 4, 5))
    elif name == "first_aid":
        sym(i, poly([(15, 21), (26, 20), (27, 24), (24, 27), (15, 26)]), "it_linen", levels=(2, 3, 3, 4))
        sym(i, ellipse(13, 16, 7, 8), "it_linen", levels=(2, 3, 4, 4), reach=2)
        sym(i, ellipse(13, 16, 3.4, 4), "it_linen", levels=(3, 4, 4, 5))
        sym(i, leaf(22, 9, 8, 4, -40), "it_leaf", levels=(2, 3, 4, 5))
    return i


PROFESSIONS = ["mining", "herbalism", "skinning", "blacksmithing", "leatherworking", "tailoring", "alchemy",
               "jewelcrafting", "inscription", "engineering", "cooking", "fishing", "first_aid"]


# ---------------------------------------------------------------- factions

def faction(which: str, size: int) -> Icon:
    """The Seal: a closed ring barred across, on blue. The Veil: a rift torn
    through a hanging cloth, on purple. 32 or 64 px (same drawing, scaled)."""
    s = size / 32
    i = Icon(size)

    def P(pts):
        return [(x * s, y * s) for x, y in pts]

    shield = poly(P([(3, 4), (16, 2), (29, 4), (29, 16), (16, 30), (3, 16)]))
    if which == "seal":
        i.add(shield, "it_silver", levels=(2, 3, 4, 5), reach=max(1, int(s)), ground=True)
        inner = poly(P([(5.5, 6), (16, 4.5), (26.5, 6), (26.5, 16), (16, 27), (5.5, 16)]))
        i.add(inner, "it_blue", levels=(1, 2, 3, 3), reach=int(3 * s), bias=0.6, ground=True, outline=False)
        r = 7 * s
        sym_mask = ring(16 * s, 14 * s, r, r - 2.4 * s) | rect(int(11 * s), int(13 * s), int(11 * s), max(2, int(2.4 * s)))
        i.add(sym_mask, "it_silver", levels=(3, 4, 4, 5), reach=max(1, int(s)))
        if size >= 64:
            for x, y in ((9, 8), (23, 8), (16, 24)):
                i.add(ellipse(x * s, y * s, 1.3 * s), "it_silver", levels=(3, 4, 5, 5), reach=1)
            i.add(ellipse(16 * s, 14 * s, 1.6 * s), "it_holy", flat=5, outline=False, inner=False)
    else:
        i.add(shield, "it_veilmetal", levels=(1, 2, 3, 4), reach=max(1, int(s)), ground=True)
        inner = poly(P([(5.5, 6), (16, 4.5), (26.5, 6), (26.5, 16), (16, 27), (5.5, 16)]))
        i.add(inner, "it_veil", levels=(1, 2, 2, 3), reach=int(3 * s), bias=0.6, ground=True, outline=False)
        rift = poly(P([(16, 6), (19, 11), (17, 13), (20, 17), (16, 24), (15, 18), (12, 16), (15, 12), (13, 9)]))
        i.add(rift, "it_veil_glow", levels=(3, 4, 5, 5), reach=max(1, int(s)))
        i.add(poly(P([(16, 9), (17.5, 12), (16, 14), (18, 17), (16, 21), (15, 16), (14, 15)])), "it_otherworld",
              flat=5, outline=False, inner=False)
        if size >= 64:
            for x, y in ((9, 9), (24, 11), (10, 18), (22, 20)):
                i.add(star_shape(x * s, y * s, 2.2 * s, 0.8 * s, 4), "it_veil_glow", flat=5, outline=False, inner=False)
    return i


# ---------------------------------------------------------------- status effects (16 x 16)

GOOD, BAD = "it_good", "it_bad"


def small_tile(color: str) -> Icon:
    i = Icon(16)
    i.add(rect(1, 1, 14, 14) - {(1, 1), (14, 1), (1, 14), (14, 14)}, color, flat=2, ground=True)
    i.add(rect(2, 2, 12, 4) - {(2, 2), (13, 2)}, color, flat=3, ground=True, outline=False, inner=False)
    i.add(rect(2, 11, 12, 3) - {(2, 13), (13, 13)}, color, flat=1, ground=True, outline=False, inner=False)
    return i


def s16(i: Icon, mask, ramp: str, levels=(3, 4, 4, 5)) -> None:
    i.add({(x, y) for x, y in mask if 2 <= x <= 13 and 2 <= y <= 13}, ramp, levels=levels, reach=1, bias=0.6)


def buff(name: str) -> Icon:
    if name == "blessing":
        i = small_tile(GOOD)
        s16(i, ring(8, 8, 5, 3), "it_holy", (4, 4, 5, 5))
        i.paint({(8, 8)}, "it_holy.5")
    elif name == "poison":
        i = small_tile(BAD)
        s16(i, drop_shape(8, 9.5, 3.2), "it_poison_green")
    elif name == "bleed":
        i = small_tile(BAD)
        s16(i, drop_shape(6, 10, 2.6) | drop_shape(11, 8, 2), "it_heal")
    elif name == "stun":
        i = small_tile(BAD)
        for x, y in ((5, 6), (11, 5), (8, 11)):
            s16(i, star_shape(x, y, 3, 1.1, 4), "it_holy", (4, 5, 5, 5))
    elif name == "fear":
        i = small_tile(BAD)
        s16(i, ellipse(8, 7, 4.5) | rect(4, 7, 9, 5) | {(4, 12), (6, 12), (8, 12), (10, 12), (12, 12)}, "it_mist")
        i.paint({(6, 6), (6, 7), (9, 6), (9, 7), (7, 9), (8, 9), (7, 10), (8, 10)}, "it_shadow.1")
    elif name == "sleep":
        i = small_tile(BAD)
        i.add(glyph(3, 3, ["#####", "...#.", "..#..", ".#...", "#####"]), "it_white", flat=5, outline=False,
              inner=False)
        i.add(glyph(9, 9, ["####", "..#.", ".#..", "####"]), "it_white", flat=4, outline=False, inner=False)
    elif name == "invisible":
        i = small_tile(GOOD)
        figure = ellipse(8, 5, 2.4) | poly([(4, 13), (5.5, 8), (10.5, 8), (12, 13)])
        i.add(figure, "it_mist", levels=(2, 3, 3, 4), reach=1, outline=False, inner=False)
        i.paint(outline_of(figure), "it_white.4")
    elif name == "shield":
        i = small_tile(GOOD)
        s16(i, shield_shape(8, 8, 5, 6), "it_silver", (2, 3, 4, 5))
    elif name == "regeneration":
        i = small_tile(GOOD)
        s16(i, heart_shape(8, 8.5, 4), "it_nature", (2, 3, 4, 5))
        i.paint({(8, 6), (7, 7), (9, 7), (8, 7), (8, 8)}, "it_nature.5")
    elif name == "fury":
        i = small_tile(GOOD)
        s16(i, flame_shape(8, 14, 12, 5.5), "it_fire", (2, 3, 4, 5))
    elif name == "slow":
        i = small_tile(BAD)
        s16(i, rect(4, 3, 8, 2) | rect(4, 11, 8, 2), "it_wood", (2, 3, 4, 4))
        s16(i, poly([(5, 5), (11, 5), (8, 8)]) | poly([(8, 8), (11, 11), (5, 11)]), "it_glass", (3, 4, 4, 5))
        i.paint({(8, 7), (7, 10), (8, 10), (9, 10)}, "it_flux.4")
    elif name == "food":
        i = small_tile(GOOD)
        s16(i, ellipse(7, 9, 4, 3.6) | ellipse(9, 7, 2), "it_crust", (2, 3, 4, 5))
        s16(i, line([(10, 6), (13, 3)], 1.6) | {(13, 2), (14, 3)}, "it_bone", (3, 4, 4, 5))
    return i


BUFFS = ["blessing", "poison", "bleed", "stun", "fear", "sleep", "invisible", "shield", "regeneration", "fury",
         "slow", "food"]


# ---------------------------------------------------------------- stats (16 x 16)

def plain16(mask, ramp: str, levels=(2, 3, 4, 5)) -> Icon:
    i = Icon(16)
    i.add(mask, ramp, levels=levels, reach=1, bias=0.6)
    return i


def stat(name: str) -> Icon:
    if name == "attack":
        # a bright sword, point up-right: wide steel blade, gold guard, grip
        i = Icon(16)
        i.add(poly([(4, 10), (12, 2), (14, 2), (14, 4), (6, 12)]), "it_silver", levels=(3, 4, 5, 5), reach=1, bias=0.6)
        i.add(line([(3, 9), (7, 13)], 2), "it_gold", levels=(3, 4, 4, 5), reach=1)
        i.add(line([(2, 14), (4, 12)], 2), "it_leather_light", levels=(2, 3, 3, 3), reach=1)
        return i
    if name == "defense":
        return plain16(shield_shape(8, 7.5, 6, 6.5), "it_silver")
    if name == "energy":
        return plain16(poly([(8, 1), (13, 1), (9, 6), (13, 6), (4, 15), (6, 8), (3, 8)]), "it_gather", (3, 4, 5, 5))
    if name == "experience":
        return plain16(star_shape(8, 8.5, 7, 3, 5, -90), "it_gold", (3, 4, 4, 5))
    if name == "health":
        return plain16(heart_shape(8, 8, 5.2), "it_heal", (2, 3, 4, 5))
    raise KeyError(name)


STATS = ["attack", "defense", "energy", "experience", "health"]


# ---------------------------------------------------------------- map markers (16 x 16)

def marker(name: str) -> Icon:
    if name == "player":
        return plain16(poly([(8, 1.5), (14, 14), (8, 10.5), (2, 14)]), "it_gold", (3, 4, 4, 5))
    if name == "group":
        i = Icon(16)
        i.add(ellipse(8, 8, 6), "it_blue", levels=(3, 4, 4, 5), reach=1)
        i.add(ellipse(8, 8, 3.2), "it_white", levels=(4, 4, 5, 5), reach=1, outline=False)
        return i
    if name in ("breach_seal", "breach_veil"):
        ramp = "it_blue" if name == "breach_seal" else "it_veil_glow"
        i = Icon(16)
        i.add(poly([(8, 1), (12, 6), (10, 8), (12, 11), (8, 15), (4, 10), (6, 8), (4, 5)]), ramp,
              levels=(2, 3, 4, 5), reach=1)
        i.add(poly([(8, 4), (9.5, 7), (8, 9), (9, 11), (8, 13), (7, 9), (6.5, 7)]), "it_white", flat=5, outline=False,
              inner=False)
        return i
    if name == "city":
        i = Icon(16)
        tower = rect(3, 5, 10, 9) | rect(3, 3, 2, 2) | rect(7, 3, 2, 2) | rect(11, 3, 2, 2)
        i.add(tower, "it_stone", levels=(2, 3, 4, 5), reach=1)
        i.add(rect(7, 9, 2, 5), "it_wood", flat=1, outline=False)
        return i
    if name == "vendor":
        i = Icon(16)
        i.add(ellipse(8, 10, 5.5, 4.5) | poly([(5, 6), (11, 6), (13, 3), (3, 3)]), "it_leather", levels=(2, 3, 4, 5),
              reach=1)
        i.add(ellipse(8, 10, 2, 1.6), "it_gold", levels=(4, 4, 5, 5), reach=1, outline=False)
        return i
    if name == "trainer":
        i = Icon(16)
        i.add(poly([(1, 5), (8, 7), (15, 5), (15, 13), (8, 15), (1, 13)]), "it_paper", levels=(2, 3, 4, 5), reach=1)
        i.paint(line([(8, 7), (8, 14)]), "it_paper.1")
        return i
    if name == "mine":
        i = Icon(16)
        i.add(line([(3, 14), (10, 6)], 2.2), "it_wood", levels=(3, 4, 4, 4), reach=1)
        i.add(arc(13, 14, 10, 210, 290, 3), "it_steel", levels=(3, 4, 4, 5), reach=1)
        return i
    if name == "herb":
        i = Icon(16)
        i.add(leaf(8, 7, 12, 7, -60), "it_leaf", levels=(3, 4, 4, 5), reach=1)
        i.paint(line([(4, 13), (11, 3)]), "it_leaf.2")
        return i
    if name == "quest":
        i = Icon(16)
        i.add(rect(6, 1, 4, 9) | rect(6, 11, 4, 3), "it_gold", levels=(3, 4, 4, 5), reach=1)
        return i
    raise KeyError(name)


MARKERS = ["player", "group", "breach_seal", "breach_veil", "city", "vendor", "trainer", "mine", "herb", "quest"]


def build(writer, only=""):
    def want(sprite_id):
        return sprite_id.startswith(only) or only.startswith(sprite_id)

    if want("icon.class"):
        for cls in CLASSES:
            writer.save(f"icon.class@{cls}", emblem(cls))
    if want("icon.profession"):
        for name in PROFESSIONS:
            writer.save(f"icon.profession@{name}", profession(name))
    if want("icon.faction"):
        writer.save("icon.faction@seal", faction("seal", 32))
        writer.save("icon.faction@veil", faction("veil", 32))
        writer.save("icon.faction@seal_large", faction("seal", 64))
        writer.save("icon.faction@veil_large", faction("veil", 64))
    if want("icon.buff"):
        for name in BUFFS:
            writer.save(f"icon.buff@{name}", buff(name))
    if want("icon.stat"):
        for name in STATS:
            writer.save(f"icon.stat@{name}", stat(name))
    if want("icon.map_marker"):
        for name in MARKERS:
            writer.save(f"icon.map_marker@{name}", marker(name))
