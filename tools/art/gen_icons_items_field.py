"""Distinct silhouettes for field equipment, supplies and salvage (section 5.5)."""

from gen_icons_items import Icon, arc, ellipse, line, poly, rect, ring


def sling(braided=False):
    i = Icon()
    cord = "it_linen" if braided else "it_leather_light"
    i.add(line([(5, 6), (7, 17), (13, 23), (20, 23), (25, 16), (25, 5)], 2)
          | ring(5, 6, 3, 1.6), cord, reach=1)
    i.add(ellipse(16, 22, 8, 5), "it_leather")
    i.add(ellipse(16, 19, 5, 4), "it_stone")
    i.paint(line([(5, 9), (6, 15)]), cord + ".5")
    i.paint(line([(25, 5), (25, 15)]), cord + ".5")
    for x in range(12, 22, 2):
        i.px(x, 25, cord + ".4")
    return i


def bracer(hardened=False):
    i = Icon()
    i.add(poly([(6, 6), (26, 6), (23, 26), (10, 26)]), "it_leather")
    for x in (11, 16, 21):
        i.add(line([(x, 7), (x, 24)], 2), "it_leather_light", reach=1)
    trim = "it_bronze" if hardened else "it_wood"
    for y, pad in [(5, 0), (23, 3)]:
        i.add(rect(5 + pad, y, 22 - 2*pad, 4), trim, reach=1)
        for x in (8 + pad, 23 - pad):
            i.px(x, y + 1, "it_bone.5")
    return i


def palisade():
    """Pointed stakes of different heights, lashed side by side with two ropes."""
    i = Icon()
    for x, top in [(2, 6), (9, 2), (16, 4), (23, 7)]:
        i.add(poly([(x, top + 6), (x + 3.5, top), (x + 7, top + 6), (x + 7, 30), (x, 30)]),
              "it_wood", reach=2)
        i.paint(rect(x + 2, top + 5, 2, 24 - top), "it_wood.4")
        i.paint(rect(x + 2, top + 4, 1, 8), "it_wood.5")
    for y in (15, 23):
        i.add(rect(2, y, 28, 3), "it_linen", reach=1)
        i.paint(rect(3, y, 26, 1), "it_linen.3")
        i.paint(rect(3, y + 1, 26, 1), "it_linen.2")
        for x in (8, 15, 22):
            i.paint(rect(x, y, 1, 2), "it_linen.0")
    return i


def banner(faction):
    """The Seal: blue swallowtail, steel pole and the closed ring. The Veil:
    torn purple cloth, wooden pole with a horn and the rift."""
    seal = faction == "seal"
    pole = "it_steel" if seal else "it_wood"
    i = Icon()
    i.add(rect(4, 5, 3, 25), pole, reach=1)
    i.add(rect(3, 5, 26, 3), pole, reach=1)
    if seal:
        i.add(ellipse(5.5, 3.5, 2.5), "it_silver", reach=1)
        cloth = poly([(9, 7), (28, 7), (28, 28), (18.5, 21), (9, 28)])
        i.add(cloth, "it_blue", reach=2)
        i.add(ring(18.5, 14.5, 5.5, 3.3) | rect(14, 14, 9, 2), "it_silver",
              levels=(4, 4, 5, 5), reach=1, outline=False, inner=False)
    else:
        i.add(poly([(3, 6), (4, 2), (10, 0), (7, 3), (7, 6)]), "it_bone", reach=1)
        cloth = poly([(9, 7), (28, 7), (28, 22), (25, 28), (22, 21), (19, 26),
                      (16, 22), (12, 29), (9, 20)])
        i.add(cloth, "it_veil", reach=2)
        i.add(poly([(19, 8), (23, 13), (21, 15), (23, 17), (18, 23), (16, 17),
                    (14, 15), (17, 13), (15, 10)]), "it_veil_glow",
              levels=(3, 4, 4, 5), reach=1, outline=False, inner=False)
        i.add(poly([(19, 10), (21, 13), (19, 15), (21, 17), (18, 21), (18, 17),
                    (16, 15), (18, 13)]), "it_otherworld", flat=5, outline=False, inner=False)
    return i


def build(writer, only=""):
    if not ("icon.field".startswith(only) or only.startswith("icon.field")):
        return

    def save(name, icon):
        writer.save("icon.field@" + name, icon)

    save("sling", sling())
    save("braided_sling", sling(True))
    save("bracer", bracer())
    save("boiled_bracer", bracer(True))

    i = Icon()
    i.add(line([(5, 5), (26, 26)]), "it_linen")
    i.add(arc(5, 26, 21, 270, 360, 2.5), "it_wood", reach=1)
    i.add(line([(17, 9), (22, 14)], 3), "it_leather_light", reach=1)
    save("shortbow", i)

    i = Icon()
    for x, y in [(4, 20), (5, 26), (12, 27)]:
        i.add(line([(x, y), (x+13, y-13)], 2), "it_wood", reach=1)
        i.add(poly([(x+10, y-14), (x+17, y-17), (x+14, y-10)]), "it_steel")
    i.add(line([(9, 14), (17, 22)], 3), "it_red", reach=1)
    save("javelins", i)

    i = Icon()
    i.add(line([(5, 27), (15, 7)], 3), "it_wood")
    for x, y in [(15, 7), (19, 5), (23, 7), (24, 11)]:
        i.add(ring(x, y, 2.1, 0.8), "it_steel", reach=1)
    i.add(ellipse(22, 19, 6) | line([(15, 19), (29, 19)], 2)
          | line([(22, 13), (22, 26)], 2), "it_iron")
    i.px(20, 16, "it_steel.5")
    save("flail", i)

    i = Icon()
    i.add(line([(4, 27), (22, 9)], 2.6), "it_wood")
    i.add(poly([(10, 5), (19, 10), (28, 3), (22, 12), (28, 15),
                (26, 22), (17, 13), (10, 11)]), "it_steel", reach=2)
    i.add(rect(17, 9, 5, 5), "it_bronze", reach=1)
    save("halberd", i)

    i = Icon()
    i.add(ellipse(15, 19, 10, 9) | rect(11, 8, 9, 11) | rect(10, 4, 11, 3), "it_linen")
    i.add(rect(10, 7, 11, 2), "it_red", reach=1)
    save("linen_bag", i)

    i = Icon()
    i.add(ring(16, 11, 10, 8, 8, 6), "it_leather")
    i.add(rect(4, 11, 24, 16), "it_leather")
    i.add(poly([(4, 10), (28, 10), (28, 16), (16, 21), (4, 16)]), "it_leather_light")
    i.add(rect(14, 17, 5, 6), "it_bronze", reach=1)
    save("satchel", i)

    i = Icon()
    i.add(ring(15, 15, 12, 10, 9, 7), "it_leather", reach=1)
    i.add(ellipse(14, 19, 9, 9) | line([(15, 16), (21, 6)], 7), "it_leather_light")
    i.add(line([(18, 4), (25, 8)], 3), "it_wood")
    i.add(ellipse(14, 20, 3) | poly([(14, 14), (17, 20), (11, 20)]), "it_water")
    save("waterskin", i)

    i = Icon()
    i.add(poly([(6, 16), (13, 5), (22, 6), (26, 17), (21, 25), (10, 27)]), "it_gold")
    i.add(ellipse(16, 17, 5, 4), "it_copper", outline=False)
    i.paint(line([(10, 14), (14, 8), (18, 8)]), "it_bone.5")
    save("amber", i)

    i = Icon()
    i.add(poly([(3, 24), (8, 19), (14, 14), (18, 16), (28, 24), (23, 26), (10, 26)]), "it_ash")
    for x, y in [(9, 13), (15, 5), (19, 10), (23, 18), (13, 20)]:
        i.add(ellipse(x, y, 1.4), "it_veil", reach=1)
        i.px(x, y, "it_veil.5")
        i.px(x, y - 1, "it_veil.4")
    save("ashes", i)

    i = Icon()
    i.add(rect(10, 5, 12, 8) - rect(12, 7, 8, 6), "it_iron")
    i.add(rect(3, 12, 26, 14), "it_wood")
    i.add(rect(3, 10, 26, 6), "it_wool")
    for x in (6, 23):
        i.add(rect(x, 11, 3, 15), "it_iron", reach=1)
    i.add(rect(14, 15, 5, 5), "it_bronze", reach=1)
    save("toolbox", i)

    i = Icon()
    i.add(rect(5, 7, 22, 18) - rect(9, 11, 14, 10) - rect(18, 6, 4, 6), "it_iron")
    i.add(line([(7, 16), (19, 14)], 2), "it_steel", reach=1)
    save("buckle", i)

    i = Icon()
    i.add((ring(16, 15, 12, 7) - rect(1, 15, 30, 16))
          | rect(4, 14, 5, 13) | rect(23, 14, 5, 10), "it_iron")
    for x, y in [(6, 21), (6, 15), (9, 9), (16, 5), (23, 9), (25, 15), (25, 20)]:
        i.px(x, y, "it_iron.0")
        i.px(x, y + 1, "it_iron.5")
    save("horseshoe", i)

    i = Icon()
    i.add(ellipse(16, 16, 11) - rect(21, 3, 9, 10), "it_silver")
    i.add(line([(11, 15), (20, 15)], 3) | rect(14, 10, 3, 13), "it_iron")
    save("clipped_coin", i)

    i = Icon()
    i.add(line([(4, 8), (13, 16), (25, 20), (28, 25)], 2), "it_linen")
    i.add(ellipse(15, 15, 9) - poly([(14, 4), (19, 14), (16, 17), (21, 26),
          (17, 26), (12, 16), (15, 13), (11, 4)]), "it_wool")
    i.add(ellipse(10, 13, 2), "it_wood")
    save("bead", i)

    i = Icon()
    i.add(ellipse(16, 21, 11, 7), "it_wood")
    i.add(ellipse(16, 17, 11, 5), "it_bronze")
    i.add(ellipse(16, 16, 8, 3), "it_linen")
    i.add(line([(17, 15), (25, 5)], 3), "it_wood")
    i.add(poly([(15, 14), (8, 12), (5, 6), (12, 7)]), "it_leaf")
    save("bark_salve", i)

    save("palisade", palisade())
    save("banner_seal", banner("seal"))
    save("banner_veil", banner("veil"))
