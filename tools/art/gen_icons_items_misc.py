"""Icons of catalog section 5.5: profession tools, coins, key, quest items,
battle trophies and junk. Engine and ramps: gen_icons_items.py."""

from __future__ import annotations

import math

from gen_icons_items import Icon, arc, ellipse, glyph, line, poly, rect, ring, rotate
from gen_icons_items_materials import facets, leaf, swaps


def handle(i: Icon, a, b, w: float = 2.6, ramp: str = "it_wood") -> None:
    i.add(line([a, b], w), ramp, levels=(2, 3, 4, 4), reach=1, bias=0.5)


# ---------------------------------------------------------------- tools

def tool_pickaxe() -> Icon:
    i = Icon()
    handle(i, (6, 27), (20, 10), 3.2)
    head = arc(22, 25, 17, 212, 290, 4) | poly([(6, 15), (3, 18), (8, 13)]) | poly([(24, 6), (29, 5), (26, 9)])
    i.add(head, "it_iron", levels=(2, 3, 4, 5), reach=1, bias=0.6)
    i.add(rect(17, 9, 4, 4), "it_leather", levels=(2, 3, 3, 4), reach=1)
    return i


def tool_sickle() -> Icon:
    i = Icon()
    handle(i, (5, 28), (11, 20), 3.6)
    blade = ellipse(18, 13, 10, 9) - ellipse(20, 15, 7.5, 7) - rect(0, 15, 12, 20)
    i.add(blade, "it_steel", levels=(2, 3, 4, 5), reach=1, bias=0.6)
    i.add(rect(10, 18, 4, 3), "it_bronze", levels=(2, 3, 4, 4), reach=1)
    return i


def tool_skinning_knife() -> Icon:
    i = Icon()
    handle(i, (5, 27), (12, 20), 4)
    i.add(poly([(11, 19), (14, 22), (26, 10), (27, 4), (21, 7)]), "it_steel", levels=(2, 3, 4, 5), reach=1, bias=0.6)
    i.add(line([(10, 18), (15, 23)], 2), "it_bronze", levels=(2, 3, 4, 4), reach=1)
    i.paint(line([(22, 8), (14, 19)]), "it_steel.5")
    return i


def tool_smith_hammer() -> Icon:
    i = Icon()
    handle(i, (6, 27), (18, 13), 3)
    head = rotate(rect(12, 4, 15, 8), 19.5, 8, -40)
    i.add(head, "it_iron", levels=(1, 2, 3, 4), reach=2, bias=0.6)
    return i


def tool_mortar() -> Icon:
    i = Icon()
    i.add(line([(15, 15), (25, 4)], 3.6) | ellipse(25, 4.5, 2.6), "it_wood", levels=(2, 3, 4, 5), reach=1)
    i.add(ellipse(16, 19, 11, 8) - rect(0, 0, 32, 15), "it_stone", levels=(1, 2, 3, 4), reach=2, bias=0.5)
    i.add(ellipse(16, 16, 11, 3.5), "it_stone", levels=(2, 3, 4, 4), reach=1)
    i.add(ellipse(16, 16, 8, 2), "it_leaf", levels=(2, 3, 3, 3), outline=False)
    i.add(rect(11, 26, 10, 2), "it_stone", levels=(1, 2, 2, 2), reach=1)
    return i


def tool_needle() -> Icon:
    i = Icon()
    i.add(arc(13, 14, 7, 100, 330, 1.6), "it_wool", levels=(3, 4, 4, 5), reach=1)
    i.add(line([(6, 27), (25, 5)], 2.2), "it_silver", levels=(2, 3, 4, 5), reach=1)
    i.add(ellipse(24, 6, 2.2), "it_silver", levels=(3, 4, 5, 5), reach=1)
    i.px(24, 6, "clear")
    return i


def tool_loupe() -> Icon:
    i = Icon()
    handle(i, (6, 27), (14, 19), 3.6)
    i.add(ellipse(20, 12, 8.5), "it_gold", levels=(2, 3, 4, 5), reach=1)
    i.add(ellipse(20, 12, 6), "it_glass", levels=(2, 3, 4, 5), reach=2, bias=0.7)
    i.paint(arc(19, 11, 3.5, 190, 260, 1), "it_white.5")
    return i


def tool_quill() -> Icon:
    i = Icon()
    vane = poly([(7, 24), (12, 15), (20, 7), (27, 3), (24, 11), (16, 19)])
    i.add(vane, "it_white", levels=(2, 3, 4, 5), reach=2, bias=0.5)
    i.paint(line([(6, 28), (25, 5)]), "it_bone.2")
    for k in range(3):
        i.paint(line([(12 + k * 4, 18 - k * 4), (15 + k * 4, 18 - k * 4)]), "it_white.2")
    i.add(line([(4, 29), (7, 25)], 1.6), "it_bone", levels=(1, 2, 3, 3), reach=1)
    return i


def tool_wrench() -> Icon:
    i = Icon()
    i.add(line([(7, 26), (19, 13)], 3.6), "it_iron", levels=(2, 3, 4, 4), reach=1, bias=0.5)
    head = ellipse(22, 10, 6.5) - poly([(22, 10), (28, 2), (31, 7)]) - ellipse(23, 9, 2.2)
    i.add(head, "it_iron", levels=(1, 2, 3, 4), reach=2, bias=0.6)
    i.add(ellipse(7, 26, 3), "it_iron", levels=(1, 2, 3, 4), reach=1)
    i.add(ellipse(7, 26, 1.2), "it_iron", flat=0, outline=False)
    return i


def tool_fishing_rod() -> Icon:
    i = Icon()
    i.add(arc(26, 30, 22, 205, 268, 2), "it_wood", levels=(2, 3, 4, 4), reach=1)
    i.add(line([(4, 27), (8, 23)], 3.4), "it_leather", levels=(2, 3, 3, 4), reach=1)
    i.add(line([(25, 8), (26, 20)], 1), "it_white", flat=3, outline=False)
    i.add(ellipse(26, 21, 2.2), "it_red", levels=(3, 4, 4, 5), reach=1)
    i.add(arc(25, 26, 2.2, -40, 180, 1.2), "it_steel", flat=3, outline=False)
    return i


def tool_pan() -> Icon:
    i = Icon()
    i.add(line([(19, 15), (29, 5)], 3), "it_wood", levels=(2, 3, 4, 4), reach=1)
    i.add(ellipse(13, 19, 10, 8), "it_iron", levels=(1, 2, 3, 4), reach=2, bias=0.5)
    i.add(ellipse(13, 18, 7.5, 5.5), "it_iron", levels=(1, 1, 2, 2), reach=1, outline=False)
    i.add(ellipse(12, 18, 3, 2.4), "it_cream", levels=(3, 4, 4, 5), reach=1, outline=False)
    i.add(ellipse(12.5, 18.5, 1.3), "it_cheese", flat=4, outline=False)
    return i


# ---------------------------------------------------------------- coins and keys

def coin(i: Icon, cx: float, cy: float, metal: str, face: bool = True) -> None:
    i.add(ellipse(cx, cy + 1, 6.5, 4.5), metal, flat=1)
    i.add(ellipse(cx, cy, 6.5, 4.5), metal, levels=(2, 3, 4, 5), reach=1, bias=0.5)
    if face:
        i.add(ellipse(cx, cy, 4, 2.6), metal, levels=(2, 2, 3, 4), reach=1, outline=False, inner=False)


def coins(metal: str) -> Icon:
    i = Icon()
    coin_stack(i, 10, 25, 5, metal)
    coin_stack(i, 21, 26, 3, metal)
    # one coin standing, face to us
    i.add(ellipse(17, 12, 6.5, 6.5), metal, levels=(2, 3, 4, 5), reach=2, bias=0.5)
    i.add(ellipse(17, 12, 4, 4), metal, levels=(2, 3, 3, 4), reach=1, outline=False, inner=False)
    i.paint(glyph(16, 10, ["##", "#.", "##"]), f"{metal}.1")
    return i


def purse() -> Icon:
    i = Icon()
    i.add(ellipse(16, 20, 10, 8.5), "it_leather", levels=(1, 2, 3, 4), reach=2, bias=0.5)
    i.add(poly([(10, 12), (22, 12), (25, 6), (20, 9), (16, 6), (12, 9), (7, 6)]), "it_leather",
          levels=(2, 3, 4, 4), reach=1)
    i.add(rect(9, 11, 14, 2), "it_red", levels=(2, 3, 3, 4), reach=1)
    for x, y in ((14, 6), (19, 7)):
        i.add(ellipse(x, y, 2.4, 1.8), "it_gold", levels=(3, 4, 5, 5), reach=1)
    return i


def key() -> Icon:
    i = Icon()
    i.add(ring(9, 9, 6, 2.6), "it_bronze", levels=(2, 3, 4, 5), reach=1)
    i.add(line([(12, 12), (25, 25)], 3.2), "it_bronze", levels=(2, 3, 4, 5), reach=1)
    i.add(poly([(19, 24), (23, 28), (20, 30), (16, 26)]) | poly([(23, 20), (27, 24), (25, 26), (21, 22)]),
          "it_bronze", levels=(2, 3, 3, 4), reach=1)
    return i


# ---------------------------------------------------------------- quest items and trophies

def sealed_letter() -> Icon:
    i = Icon()
    env = poly([(4, 9), (28, 7), (28, 24), (4, 26)])
    i.add(env, "it_paper", levels=(2, 3, 4, 4), reach=2, bias=0.4)
    i.paint(line([(4, 9), (16, 18), (28, 7)]), "it_paper.2")
    i.add(ellipse(16, 18, 4, 3.6), "it_red", levels=(1, 2, 3, 4), reach=1)
    i.add(poly([(14, 20), (13, 26), (15, 24)]) | poly([(18, 20), (19, 26), (17, 24)]), "it_red",
          levels=(2, 3, 3, 3), reach=1)
    return i


def relic() -> Icon:
    i = Icon()
    # a small golden reliquary: a casket with a pitched lid and a stone
    i.add(rect(6, 15, 20, 12), "it_gold", levels=(1, 2, 3, 4), reach=2, bias=0.5)
    i.add(poly([(5, 15), (9, 8), (23, 8), (27, 15)]), "it_gold", levels=(2, 3, 4, 5), reach=1)
    i.add(ellipse(16, 20.5, 2.6), "it_ruby", levels=(2, 3, 4, 5), reach=1)
    for x in (8, 23):
        i.add(rect(x, 16, 1, 10), "it_gold", flat=1, outline=False)
    i.add(rect(15, 4, 2, 4) | rect(14, 5, 4, 1), "it_gold", levels=(3, 4, 4, 5), reach=1)
    return i


def tooth(big: bool = True) -> Icon:
    i = Icon()
    # a curved fang: wide root at the top, tip bending to the left
    s = 1.0 if big else 0.72
    pts = [(10, 5), (22, 5), (21, 12), (18, 19), (13, 26), (12, 20), (12, 13)]
    pts = [(16 + (x - 16) * s, 5 + (y - 5) * s + (1 - s) * 8) for x, y in pts]
    i.add(poly(pts), "it_bone", levels=(2, 3, 4, 5), reach=2, bias=0.6)
    i.add(rect(int(10 + 6 * (1 - s)), int(4 + (1 - s) * 8), int(12 * s) + 1, 3), "it_bone", levels=(1, 2, 2, 3),
          reach=1)
    if not big:
        i.paint(line([(16, 12), (18, 15)]), "it_bone.1")
    return i


def bone(big: bool = True) -> Icon:
    i = Icon()
    a, b = ((7, 25), (25, 7)) if big else ((10, 23), (23, 10))
    w = 3.6 if big else 2.8
    knob = 2.8 if big else 2.2
    shape = line([a, b], w)
    for (x, y), (dx, dy) in ((a, (-1, 1)), (b, (1, -1))):
        shape |= ellipse(x + dx * 0.5 - 1.6, y + dy * 0.5, knob) | ellipse(x + dx * 0.5 + 1.6, y + dy * 0.5 + 0.5, knob)
    i.add(shape, "it_bone", levels=(2, 3, 4, 5), reach=1, bias=0.6)
    if not big:
        i.paint(line([(16, 17), (17, 15)]), "it_bone.1")
    return i


def lock_of_hair() -> Icon:
    i = Icon()
    hair = line([(9, 5), (12, 12), (14, 18), (13, 24), (16, 28)], 4) | line([(14, 5), (16, 12), (17, 18), (19, 25),
                                                                        (22, 28)], 4)
    i.add(hair, "it_hair_red", levels=(2, 3, 4, 5), reach=1, bias=0.5)
    i.paint(line([(11, 8), (14, 17)]) | line([(16, 9), (18, 19)]), "it_hair_red.2")
    i.add(rect(11, 13, 9, 3), "it_c_mage", levels=(3, 4, 4, 5), reach=1)
    return i


def trophy(shard: str = "it_blue") -> Icon:
    i = Icon()
    i.add(ellipse(16, 25, 10, 3.5), "it_stone", levels=(1, 2, 3, 3), reach=1)
    facets(i, shard, [
        ([(10, 25), (8, 14), (14, 3), (20, 9), (24, 6), (23, 25)], 2),
        ([(10, 25), (8, 14), (14, 3), (15, 25)], 4),
        ([(15, 25), (14, 3), (20, 9), (19, 25)], 3),
    ])
    i.paint(line([(13, 7), (11, 15)]), f"{shard}.5")
    return i


def junk_pot() -> Icon:
    i = Icon()
    i.add(poly([(6, 14), (14, 12), (16, 22), (8, 26), (4, 20)]), "it_clay", levels=(1, 2, 3, 4), reach=2, bias=0.5)
    i.add(poly([(17, 9), (25, 8), (27, 17), (20, 19)]), "it_clay", levels=(1, 2, 3, 4), reach=1, bias=0.5)
    i.add(poly([(18, 22), (26, 21), (25, 27), (19, 27)]), "it_clay", levels=(1, 2, 3, 3), reach=1)
    i.paint(line([(7, 16), (13, 14)]), "it_clay.4")
    return i


def junk_rag() -> Icon:
    i = Icon()
    rag = poly([(5, 12), (11, 8), (17, 11), (24, 7), (27, 14), (25, 20), (28, 25), (19, 27), (13, 24), (6, 26),
                (8, 19)])
    i.add(rag, "it_linen", levels=(1, 2, 3, 3), reach=2, bias=0.5)
    i.add(ellipse(18, 18, 4, 3), "it_stew", levels=(2, 3, 3, 3), reach=1, outline=False, inner=False)
    i.paint(line([(9, 14), (16, 15)]) | line([(12, 21), (22, 22)]), "it_linen.1")
    return i


# ---------------------------------------------------------------- build

def coin_stack(i: Icon, cx: int, base_y: int, n: int, metal: str) -> None:
    """A stack of coins: one solid shape, rims painted in, the top face lit."""
    rx, ry = 6, 2.5
    top_y = base_y - (n - 1) * 2
    shape = rect(cx - rx, top_y, rx * 2 + 1, base_y - top_y + 1) | ellipse(cx + 0.5, top_y + 0.5, rx + 0.5, ry) \
        | ellipse(cx + 0.5, base_y + 0.5, rx + 0.5, ry)
    i.add(shape, metal, levels=(2, 2, 3, 3), reach=1, bias=0.2)
    for k in range(n - 1):
        y = base_y - k * 2
        i.paint(line([(cx - rx + 1, y), (cx + rx - 1, y)]), f"{metal}.1")
    i.add(ellipse(cx + 0.5, top_y + 0.5, rx - 0.5, ry - 0.6), metal, levels=(3, 4, 4, 5), reach=1, outline=False,
          inner=False)


def build(writer, only=""):
    def want(sprite_id):
        return sprite_id.startswith(only) or only.startswith(sprite_id)

    if want("icon.tool"):
        for name, fn in (("pickaxe", tool_pickaxe), ("sickle", tool_sickle), ("skinning_knife", tool_skinning_knife),
                         ("smith_hammer", tool_smith_hammer), ("mortar", tool_mortar), ("needle", tool_needle),
                         ("loupe", tool_loupe), ("quill", tool_quill), ("wrench", tool_wrench),
                         ("fishing_rod", tool_fishing_rod), ("pan", tool_pan)):
            writer.save(f"icon.tool@{name}", fn())
    if want("icon.coin"):
        writer.save("icon.coin@copper", coins("it_copper"))
        writer.save("icon.coin@silver", coins("it_silver"))
        writer.save("icon.coin@gold", coins("it_gold"))
        writer.save("icon.coin@purse", purse())
    if want("icon.key"):
        writer.save("icon.key", key())
    if want("icon.quest_item"):
        writer.save("icon.quest_item@sealed_letter", sealed_letter())
        writer.save("icon.quest_item@relic", relic())
        writer.save("icon.quest_item@tooth", tooth(True))
        writer.save("icon.quest_item@bone", bone(True))
        writer.save("icon.quest_item@lock_of_hair", lock_of_hair())
    if want("icon.trophy"):
        writer.save("icon.trophy", trophy("it_blue"), {"veil": {"it_blue": "it_veil"}})
    if want("icon.junk"):
        writer.save("icon.junk@broken_pot", junk_pot())
        writer.save("icon.junk@bone", bone(False))
        writer.save("icon.junk@tooth", tooth(False))
        writer.save("icon.junk@rag", junk_rag())
