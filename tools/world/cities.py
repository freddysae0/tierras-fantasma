"""The 8 capitals (docs/lore/razas.md). Each one has its own layout, limits and
heart: none is another one with the walls repainted."""
import math

from plan import Plan, around


GOODS = ["barrel", "crate_a", "crate_b", "sack_a", "sack_b"]


def homes(race, small=2, large=1):
    return [f"build_{race}_house_small"] * small + [f"build_{race}_house_large"] * large


def human():
    """Puerto Borondón: walls around the first camp, a square of the five crowns and an inner dock."""
    p = Plan("Puerto Borondón", 88, 80)
    walls = [(16, 6), (72, 6), (82, 16), (82, 62), (72, 72), (16, 72), (6, 62), (6, 16)]
    p.polygon("grass", walls)
    for line in ([(14, 24), (74, 24)], [(10, 56), (78, 56)]):
        p.path("cobble", line, 4)
    p.path("cobble", [(44, 6), (44, 72)], 6)
    p.path("cobble", [(6, 40), (82, 40)], 6)
    p.path("cobble", [(14, 24), (14, 56)], 4)
    p.path("cobble", [(76, 24), (76, 56)], 4)
    p.path("cobble", [(18, 69), (44, 69)], 3)
    p.disc("flagstone", 44, 40, 13, 12)
    p.disc("cobble", 44, 40, 11, 10)
    p.rect("dirt", 62, 45, 74, 53)                          # training yard
    p.rect("deck", 50, 58, 74, 70), p.rect("water_deep", 53, 61, 71, 69)   # the dock and its pier
    p.rect("deck", 61, 60, 64, 67)
    p.rect("moss", 64, 10, 76, 20)                          # graveyard
    p.wall("wall_stone", walls, 2)
    p.gate("cobble", 42, 4, 46, 8, (43, 6)), p.gate("cobble", 4, 38, 8, 42, (6, 39))
    p.gate("cobble", 80, 38, 84, 42, (81, 39)), p.gate("cobble", 42, 70, 46, 74, (43, 71))
    for x, y in ((17, 8), (71, 8), (81, 17), (81, 63), (71, 73), (17, 73), (7, 63), (7, 17), (40, 8), (47, 8), (40, 73), (47, 73)):
        p.object("tower_round", x + .5, y)

    p.build("keep_seal", 17, 21, "class_2")
    p.build("build_human_hall", 29, 21, "quest_1")
    p.build("build_human_tower", 38, 21, "class_7")
    p.build("build_human_temple", 55, 21, "class_5")
    p.build("build_human_shop", 20, 35, "vendor_1")
    p.build("build_human_inn", 28, 35, "inn")
    p.build("build_human_house_large", 62, 35, "bank")
    p.build("build_human_shop", 70, 35, "vendor_2")
    p.build("build_human_workshop", 20, 52, "prof_1")
    p.build("build_human_workshop", 28, 52, "prof_3")
    p.build("build_human_shop", 37, 52, "prof_4")
    p.build("build_human_workshop", 54, 52, "prof_5")
    for x, kind in ((20, "small"), (27, "large"), (35, "small")):
        p.build(f"build_human_house_{kind}", x, 67)
    p.build("build_human_house_small", 10, 52), p.build("build_human_house_small", 10, 34)
    p.build("stall_red", 37, 37, "vendor_3"), p.build("stall_blue", 50, 37, "vendor_4")
    p.object("fountain", 44, 40)
    p.object("forge", 32, 55), p.object("anvil", 33.5, 54.5), p.object("alchemy_table", 41, 55)
    p.object("loom", 59, 54), p.object("cart", 12, 45), p.object("haystack", 9.5, 46.5)
    p.object("boat", 57, 66), p.object("boat", 68, 65), p.object("weapon_rack", 73, 47)
    for x in (64, 67, 70):
        p.object("training_dummy", x + .5, 47.5)
    for i, flag in enumerate(("castile", "portugal", "aragon", "england", "france")):
        x, y = around(44, 40, 9.5, 200 + i * 35)
        p.object(f"flag_{flag}", x + .5, y + .5)
    for y in (12, 15, 18):
        for x in (66, 69, 72, 75):
            p.object(("gravestone_cross", "gravestone_round", "grave_cross")[(x + y) % 3], x + .5, y + .5)
    for x, y in ((40, 13), (48, 13), (40, 28), (48, 28), (40, 60), (48, 60), (24, 37), (64, 37), (24, 43), (64, 43), (52, 60), (72, 60)):
        p.object("lamp_post", x + .5, y + .5)
    p.object("signpost", 47.5, 9.5), p.object("notice_board", 38.5, 44.5), p.object("mailbox", 58.5, 36.5)
    for x, y in ((58, 59), (66, 59), (69, 59), (33, 37), (23, 53)):
        p.object("barrel", x + .5, y + .5), p.object("crate_a", x + 1.5, y + .5)

    for name, x, y in (("plaza", 43, 43), ("guard_1", 41, 10), ("guard_2", 46, 10), ("guard_3", 10, 37),
                       ("guard_4", 77, 37), ("guard_5", 41, 67), ("guard_6", 46, 67), ("flight", 13, 47),
                       ("graveyard", 70, 21), ("class_1", 66, 50), ("class_3", 71, 50), ("class_4", 55, 59),
                       ("class_10", 60, 23), ("class_8", 73, 27), ("class_6", 10, 58), ("class_9", 17, 45),
                       ("prof_2", 33, 58), ("prof_6", 58, 55), ("forge", 31, 56), ("anvil", 34, 55), ("alembic", 40, 56),
                       ("quest_2", 41, 46), ("quest_3", 51, 44), ("quest_4", 33, 39), ("quest_5", 62, 59), ("quest_6", 48, 15)):
        p.mark(name, x, y)
    p.fill(homes("human"), 30, {"grass"}, {"cobble"}, reach=9, side=0, lane="dirt")
    p.plots(5, {"grass"}, ["bush", "reeds"])
    p.spread(["stall_green", "stall_red"], 4, {"cobble", "flagstone"}, 2, (33, 29, 56, 50))
    p.things("bench", ((38, 33), (49, 33), (35, 44), (52, 41), (38, 49), (48, 49)))
    p.dress(GOODS + ["woodpile", "bench", "haystack", "sack_a"], .8, 80)
    p.lights("lamp_post", {"cobble"}, 8, 26)
    p.spread(["cart", "drying_rack", "loom", "workbench", "well"], 7, {"grass"}, 3)
    p.scatter(["tree_oak", "tree_birch", "bush", "bush"], 34, 8, 8, 80, 71, {"grass"}, 2.6)
    p.thin()
    return p


def dwarf():
    """Hondaveta: no walls, a mountain. Halls dug in the rock around the Great Hall."""
    p = Plan("Hondaveta", 88, 80)
    p.polygon("wall_cave", [(20, 4), (34, 2), (50, 3), (66, 2), (78, 10), (86, 24), (84, 40), (86, 56), (76, 70), (62, 76),
                            (44, 77), (26, 76), (10, 70), (2, 54), (4, 38), (2, 24), (10, 10)])
    halls = {"great": (44, 40, 16, 12), "forge": (20, 20, 14, 11), "temple": (46, 14, 9, 8), "inn": (70, 20, 11, 10),
             "vault": (74, 45, 9, 8), "barracks": (18, 57, 12, 10), "market": (64, 64, 14, 8)}
    for a, b in (("great", "forge"), ("great", "temple"), ("great", "inn"), ("great", "vault"), ("great", "barracks"),
                 ("great", "market"), ("forge", "temple"), ("barracks", "forge")):
        p.path("cave", [halls[a][:2], halls[b][:2]], 5)
    p.path("cave", [(44, 40), (42, 60), (44, 79)], 6)       # south gate
    p.path("cave", [(44, 40), (20, 39), (0, 41)], 6)        # west gate
    p.path("cave", [(70, 20), (80, 32), (87, 33)], 6)       # east gate, through the inn
    floors = {"great": "floor_stone", "forge": "basalt", "temple": "marble", "inn": "floor_wood", "vault": "brass",
              "barracks": "dirt", "market": "floor_stone"}
    for hall, (x, y, rx, ry) in halls.items():
        p.disc(floors[hall], x, y, rx, ry)
    p.disc("carpet", 44, 40, 8, 6), p.disc("floor_stone", 44, 40, 6.5, 4.6)
    p.path("lava", [(8, 17), (12, 19), (13, 24), (18, 28)], 2)    # the vein that feeds the forges
    p.path("basalt", [(10, 21), (16, 21)], 4)
    for mark, x, y in (("gate_1", 43, 75), ("gate_2", 4, 40), ("gate_3", 83, 32)):
        p.mark(mark, x, y)

    p.build("build_dwarf_hall", 44, 34, "quest_1")
    p.build("build_dwarf_workshop", 22, 16, "prof_3"), p.build("build_dwarf_workshop", 29, 21, "prof_1")
    p.build("build_dwarf_temple", 46, 12, "class_5")
    p.build("build_dwarf_inn", 70, 17, "inn")
    p.build("build_dwarf_house_large", 74, 43, "bank")
    p.build("build_dwarf_tower", 14, 54, "class_1"), p.build("build_dwarf_house_large", 22, 54, "class_3")
    p.build("build_dwarf_shop", 57, 62, "vendor_1"), p.build("build_dwarf_shop", 64, 62, "vendor_2")
    p.build("build_dwarf_shop", 71, 62, "prof_4")
    p.build("stall_red", 34, 40, "vendor_3"), p.build("stall_green", 53, 40, "vendor_4")
    p.object("smelter", 44, 41), p.object("forge", 18, 21), p.object("anvil", 20.5, 21.5), p.object("alchemy_table", 75, 65)
    p.object("jeweler_bench", 70, 50), p.object("workbench", 26, 26), p.object("weapon_rack", 11, 58), p.object("weapon_rack", 26, 60)
    for x in (13, 16, 19):
        p.object("training_dummy", x + .5, 63.5)
    for i in range(7):
        x, y = around(46, 15, 7.4, 20 + i * 23, 5.5)
        p.object("gravestone_old" if i % 2 else "gravestone_cross", x + .5, y + .5)
    for x, y in ((62, 24), (77, 24), (15, 14), (58, 68), (68, 69), (79, 47)):
        p.object("barrel", x + .5, y + .5), p.object("crate_b", x + 1.6, y + .7)
    p.object("banner_seal", 38.5, 36.5), p.object("banner_seal", 49.5, 36.5), p.object("notice_board", 40.5, 47.5)
    p.object("cart", 38, 65), p.object("mailbox", 76.5, 23.5), p.object("table", 64, 23), p.object("chair", 65.5, 22.5)

    for name, x, y in (("plaza", 43, 43), ("guard_1", 41, 72), ("guard_2", 45, 72), ("guard_3", 7, 38), ("guard_4", 7, 42),
                       ("guard_5", 78, 30), ("guard_6", 49, 45), ("flight", 41, 66), ("graveyard", 50, 17),
                       ("class_2", 42, 16), ("class_6", 32, 17), ("class_10", 24, 28), ("class_4", 70, 68), ("class_7", 77, 48),
                       ("class_8", 60, 68), ("class_9", 63, 27), ("prof_2", 65, 66), ("prof_5", 28, 25), ("prof_6", 71, 48),
                       ("forge", 17, 22), ("anvil", 20, 23), ("alembic", 74, 66), ("quest_2", 38, 45), ("quest_3", 75, 21),
                       ("quest_4", 24, 57), ("quest_5", 25, 11), ("quest_6", 53, 44)):
        p.mark(name, x, y)
    p.object("shrine_seal", 40, 11), p.object("shrine_seal", 52, 11)                   # the marble hall: a chapel with its people
    p.things("bench", ((42, 13), (48, 13), (42, 18), (45, 18), (52, 15)))
    p.things("torch", ((39, 15), (53, 13), (43, 20), (48, 20)))
    for x, y in ((63, 19), (76, 26), (68, 26), (72, 22), (66, 28)):                    # the wooden one: a tavern
        p.object("table", x, y), p.things("chair", ((x - 3, y - 1), (x + 1, y - 1)))
    p.things("cooking_pot", ((71, 26), (66, 21))), p.things("barrel", ((61, 17), (62, 16), (76, 16), (78, 18), (78, 24)))
    p.fill(homes("dwarf"), 26, {"floor_stone", "basalt", "dirt", "brass", "floor_wood"}, reach=99)
    p.spread(["stall_red", "stall_blue", "stall_green"], 6, {"floor_stone"}, 2)
    p.spread(["forge", "smelter", "workbench"], 4, {"basalt"}, 3)
    p.dress(GOODS + ["woodpile", "crate_a", "bench"], .85, 80)
    p.lights("torch", {"cave"}, 7, 34)
    p.lights("torch", {"floor_stone", "basalt", "dirt", "brass", "floor_wood"}, 9, 16)
    p.spread(["cart", "weapon_rack", "table", "jeweler_bench"], 6, {"floor_stone", "dirt", "brass", "basalt"}, 3)
    p.spread(["crate_a", "crate_b", "barrel", "chest_closed", "debris_a"], 26, {"floor_stone", "dirt", "brass", "basalt", "cave"}, 3)
    return p


def elf():
    """Tír na Ceo: rings of white stone between the trees, around the spring."""
    p = Plan("Tír na Ceo", 90, 86)
    cx, cy = 45, 43
    p.disc("moss", cx, cy, 43, 41)
    p.disc("grass", cx, cy, 34, 32)
    p.disc("white_stone", cx, cy, 30, 28, inner=.86)
    for a in (0, 90, 180, 270):
        p.path("white_stone", [(cx, cy), around(cx, cy, 45, a, 43)], 5)
    for a in (45, 135, 225, 315):
        p.path("white_stone", [(cx, cy), around(cx, cy, 28, a, 26)], 4)
    p.disc("marble", cx, cy, 12, 11)
    p.disc("water_shallow", cx, cy, 6, 5.5), p.disc("water_deep", cx, cy, 3, 2.6)
    for a in range(0, 360, 90):
        p.disc("wall_marble", cx, cy, 42, 40, inner=.955, start=a + 6, end=a + 84)
    for a in range(0, 360, 45):
        p.disc("wall_marble", cx, cy, 17, 16, inner=.92, start=a + 13, end=a + 32)
    for i, (x, y) in enumerate(((44, 3), (85, 42), (44, 81), (3, 42))):
        p.mark(f"gate_{i + 1}", x, y)

    p.build("build_elf_temple", 45, 19, "class_5", dx=-4)
    p.build("build_elf_hall", 29, 22, "quest_1"), p.build("build_elf_tower", 61, 22, "class_7")
    p.build("build_elf_inn", 68, 33, "inn"), p.build("build_elf_house_large", 20, 34, "bank")
    p.build("build_elf_shop", 23, 54, "vendor_1"), p.build("build_elf_shop", 66, 54, "vendor_2")
    p.build("build_elf_workshop", 31, 64, "prof_3"), p.build("build_elf_workshop", 59, 64, "prof_4")
    p.build("build_elf_house_small", 53, 72), p.build("build_elf_house_small", 36, 73)
    p.build("build_elf_house_small", 72, 63), p.build("build_elf_house_small", 16, 63)
    p.build("build_elf_house_large", 36, 11), p.build("build_elf_house_small", 55, 11)
    p.build("stall_green", 33, 38, "vendor_3"), p.build("stall_green", 56, 38, "vendor_4")
    p.object("shrine_seal", 45, 34), p.object("forge", 25, 67), p.object("anvil", 27.5, 67.5), p.object("alchemy_table", 65, 66)
    p.object("loom", 54, 67), p.object("drying_rack", 38, 67), p.object("weapon_rack", 76, 48)
    p.object("training_dummy", 79.5, 45.5), p.object("training_dummy", 79.5, 48.5)
    p.object("mailbox", 25.5, 35.5), p.object("notice_board", 38.5, 51.5), p.object("signpost", 48.5, 77.5)
    for a in range(22, 360, 45):
        x, y = around(cx, cy, 13.4, a, 12.4)
        p.object("lamp_post", x + .5, y + .5)
    for a in range(10, 360, 40):
        x, y = around(cx, cy, 32, a, 30)
        p.object("lamp_post", x + .5, y + .5)
    for x, y in ((40, 33), (50, 33), (37, 48), (53, 48)):
        p.object("bench", x + .5, y + .5)
    for x, y in ((11, 30), (13, 33), (10, 34), (13, 37), (9, 38)):
        p.object("gravestone_round", x + .5, y + .5)

    for name, x, y in (("plaza", 44, 51), ("guard_1", 42, 7), ("guard_2", 46, 7), ("guard_3", 80, 40), ("guard_4", 9, 44),
                       ("guard_5", 42, 77), ("guard_6", 46, 77), ("flight", 52, 78), ("graveyard", 11, 36),
                       ("class_1", 77, 45), ("class_2", 29, 44), ("class_3", 78, 51), ("class_4", 57, 13), ("class_6", 34, 53),
                       ("class_8", 13, 52), ("class_9", 57, 49), ("class_10", 50, 53), ("prof_1", 22, 67), ("prof_2", 62, 68),
                       ("prof_5", 38, 69), ("prof_6", 51, 65), ("forge", 24, 68), ("anvil", 27, 69), ("alembic", 64, 67),
                       ("quest_2", 38, 54), ("quest_3", 60, 44), ("quest_4", 73, 35), ("quest_5", 27, 37), ("quest_6", 50, 15)):
        p.mark(name, x, y)
    p.fill(homes("elf"), 18, {"grass", "moss"}, {"white_stone"}, lane="white_stone")
    p.spread(["stall_green", "stall_blue"], 5, {"marble", "white_stone"}, 2, (30, 30, 60, 58))
    p.plots(6, {"grass", "moss"}, ["bush"], "grass_dry", None)
    p.dress(["bush", "bush", "barrel", "bench", "sack_a", "crate_a"], .8, 60)
    p.lights("lamp_post", {"white_stone"}, 9, 14)
    p.things("bench", ((34, 41), (55, 41), (34, 45), (55, 45), (42, 58), (47, 58), (42, 28), (47, 28)))
    p.scatter(["tree_oak", "tree_oak", "tree_birch", "bush", "bush"], 100, 4, 4, 86, 82, {"moss", "grass"}, 2.8)
    return p


def gnome():
    """Alambique: a cogwheel of workshops turning around the great lens."""
    p = Plan("Alambique", 86, 84)
    cx, cy = 43, 42
    p.disc("wall_brass", cx, cy, 36, 35)
    for a in range(0, 360, 30):
        p.path("wall_brass", [(cx, cy), around(cx, cy, 39, a, 38)], 9)
    p.disc("cobble", cx, cy, 34.5, 33.5)
    for a in range(0, 360, 30):
        p.path("cobble", [(cx, cy), around(cx, cy, 37.5, a, 36.5)], 6)
    # A district between every two lanes, each with its own ground.
    quarters = ("brass", "grass", "floor_stone", "dirt", "grass", "brass", "white_stone", "grass", "floor_stone", "brass", "grass", "dirt")
    for i, ground in enumerate(quarters):
        p.disc(ground, cx, cy, 33.5, 32.5, inner=.7, start=i * 30 + 6, end=i * 30 + 24)
        p.path(ground, [around(cx, cy, 33, i * 30, 32), around(cx, cy, 36, i * 30, 35)], 4) if i % 3 else None
    p.disc("brass", cx, cy, 21, 20, inner=.93)
    for a in (45, 135, 225, 315):
        x, y = around(cx, cy, 15.5, a, 14.5)
        p.disc("grass", x, y, 3.4, 3)
    for a in range(15, 360, 30):
        p.path("brass", [around(cx, cy, 8, a), around(cx, cy, 20, a)], 1)
    p.disc("flagstone", cx, cy, 11, 10), p.disc("brass", cx, cy, 11, 10, inner=.88), p.disc("brass", cx, cy, 5, 4.5)
    for x, y, r in ((21, 24, 4.6), (16, 31, 3), (26, 17, 2.6)):         # hot springs
        p.disc("white_stone", x, y, r + 1.6), p.disc("water_shallow", x, y, r)
    for i, a in enumerate((90, 0, 180, 270)):
        x, y = around(cx, cy, 39, a, 38)
        p.path("cobble", [(cx, cy), around(cx, cy, 42, a, 41)], 5)
        p.mark(f"gate_{i + 1}", x, y)
        p.gates = i + 1

    p.build("build_gnome_tower", 43, 43)
    p.build("build_gnome_hall", 43, 20, "quest_1")
    p.build("build_gnome_inn", 63, 27, "inn"), p.build("build_gnome_house_large", 66, 38, "bank")
    p.build("build_gnome_workshop", 23, 41, "prof_3"), p.build("build_gnome_workshop", 14, 50, "prof_1")
    p.build("build_gnome_workshop", 23, 60, "prof_4"), p.build("build_gnome_workshop", 34, 67, "prof_5")
    p.build("build_gnome_workshop", 54, 67, "prof_6"), p.build("build_gnome_temple", 64, 58, "class_5")
    p.build("build_gnome_shop", 34, 31, "vendor_1"), p.build("build_gnome_shop", 52, 31, "vendor_2")
    p.build("build_gnome_house_small", 57, 16), p.build("build_gnome_house_small", 32, 14)
    p.build("build_gnome_house_small", 71, 50), p.build("build_gnome_tower", 72, 31)
    p.build("stall_red", 33, 50, "vendor_3"), p.build("stall_blue", 52, 50, "vendor_4")
    p.object("forge", 27, 45), p.object("anvil", 29.5, 44.5), p.object("smelter", 19, 45), p.object("alchemy_table", 28, 63)
    p.object("alchemy_table", 17, 63), p.object("workbench", 39, 70), p.object("jeweler_bench", 48, 70), p.object("scribe_desk", 60, 32)
    p.object("mailbox", 62.5, 39.5), p.object("notice_board", 39.5, 54.5), p.object("cart", 38, 74), p.object("weapon_rack", 66, 63)
    for a in range(15, 360, 30):
        x, y = around(cx, cy, 24, a, 23)
        p.object("lamp_post", x + .5, y + .5)
    for x, y in ((29, 57), (17, 53), (58, 70), (30, 70), (67, 28), (26, 42)):
        p.object("barrel", x + .5, y + .5), p.object("crate_a", x + 1.5, y + .7), p.object("sack_a", x + .6, y + 1.5)
    for x in (62, 64):
        p.object("training_dummy", x + .5, 65.5)
    for x, y in ((50, 13), (53, 12), (49, 10), (52, 15)):
        p.object("gravestone_round", x + .5, y + .5)

    for name, x, y in (("plaza", 42, 49), ("guard_1", 40, 76), ("guard_2", 45, 76), ("guard_3", 77, 39), ("guard_4", 8, 44),
                       ("guard_5", 40, 8), ("guard_6", 45, 8), ("flight", 47, 73), ("graveyard", 51, 17),
                       ("class_1", 67, 64), ("class_2", 60, 61), ("class_3", 71, 53), ("class_4", 32, 17), ("class_6", 24, 31),
                       ("class_7", 48, 43), ("class_8", 72, 33), ("class_9", 14, 37), ("class_10", 57, 45), ("prof_2", 25, 66),
                       ("forge", 26, 46), ("anvil", 29, 46), ("alembic", 27, 64), ("quest_2", 38, 56), ("quest_3", 58, 41),
                       ("quest_4", 65, 30), ("quest_5", 12, 54), ("quest_6", 47, 24)):
        p.mark(name, x, y)
    grounds = set(quarters)
    for box in ((7, 7, 37, 37), (49, 7, 79, 37), (7, 49, 37, 77), (49, 49, 79, 77)):      # the avenues stay open
        p.fill(homes("gnome", 3, 1), 8, grounds, box=box, side=0)
        p.fill(homes("gnome"), 5, grounds | {"cobble"}, box=box)
    p.spread(["smelter"], 8, grounds, 4)                # chimneys: the city smokes
    p.spread(["stall_red", "stall_blue", "stall_green"], 3, {"cobble", "flagstone"}, 3, (26, 26, 38, 60))
    p.spread(["stall_red", "stall_blue", "stall_green"], 3, {"cobble", "flagstone"}, 3, (48, 26, 60, 60))
    p.plots(4, {"grass"}, ["bush"], fence=None)
    p.dress(GOODS + ["crate_a", "woodpile", "anvil", "bench"], .85, 80)
    p.spread(["workbench", "alchemy_table", "scribe_desk", "cart"], 6, grounds, 3)
    p.lights("lamp_post", {"brass"}, 9, 22)
    p.things("bench", ((38, 39), (47, 39), (38, 46), (47, 46), (22, 29), (19, 36)))
    p.scatter(["tree_birch", "bush", "bush"], 40, 5, 5, 80, 78, {"grass"}, 2.2)
    p.thin()
    return p


def orc():
    """Gorthul: a star of basalt around the Breach through which they came, with a moat of fire."""
    p = Plan("Gorthul", 90, 86)
    cx, cy = 45, 43
    star = [around(cx, cy, 43 if i % 2 else 34, i * 22.5, 41 if i % 2 else 33) for i in range(16)]
    p.polygon("ash", star)
    for a in range(0, 360, 90):
        p.path("basalt", [(cx, cy), around(cx, cy, 44, a, 42)], 6)
    p.disc("basalt", cx, cy, 25, 24, inner=.84)
    p.disc("lava", cx, cy, 13, 12), p.disc("breach_ground", cx, cy, 9, 8)
    for a in range(0, 360, 90):
        p.path("basalt", [around(cx, cy, 7, a), around(cx, cy, 16, a)], 5)
    p.disc("dirt", 66, 61, 9, 7, over={"ash", "basalt"}), p.disc("bone", 66, 61, 9, 7, inner=.86, over={"dirt"})       # the arena
    p.wall("wall_basalt", star, 2.5)
    for i, (box, at) in enumerate((((42, 73, 48, 80), (44, 76)), ((42, 6, 48, 13), (44, 9)),
                                   ((8, 40, 15, 46), (10, 42)), ((75, 40, 82, 46), (79, 42)))):
        p.gate("basalt", *box, at)

    p.object("rift", 45.5, 43.5)
    for a in range(45, 360, 90):
        x, y = around(cx, cy, 7, a, 6)
        p.object("pylon", x + .5, y + .5)
    p.build("build_orc_hall", 34, 22, "quest_1"), p.build("keep_veil", 55, 21, "class_1")
    p.build("build_orc_inn", 69, 33, "inn"), p.build("build_orc_house_large", 69, 53, "bank", dx=-4)
    p.build("build_orc_workshop", 20, 34, "prof_3"), p.build("build_orc_workshop", 20, 54, "prof_1")
    p.build("build_orc_shop", 34, 61, "vendor_1"), p.build("build_orc_shop", 38, 68, "prof_4")
    p.build("build_orc_temple", 26, 66, "class_6"), p.build("build_orc_house_small", 52, 72)
    p.build("tent_veil", 60, 28, "class_3"), p.build("tent_veil", 44, 18), p.build("tent_veil", 27, 27, "class_10")
    p.build("stall_red", 58, 37, "vendor_2"), p.build("stall_red", 32, 52, "vendor_3"), p.build("stall_blue", 58, 50, "vendor_4")
    p.object("forge", 25, 38), p.object("anvil", 27.5, 37.5), p.object("alchemy_table", 43, 71), p.object("tanning_rack", 27, 58)
    p.object("smelter", 15, 57), p.object("weapon_rack", 74, 60), p.object("weapon_rack", 61, 24)
    for x, y in ((63, 60), (66, 63), (69, 60)):
        p.object("training_dummy", x + .5, y + .5)
    for a in range(22, 360, 45):
        x, y = around(cx, cy, 18, a, 17)
        p.object("torch", x + .5, y + .5)
    for x, y in ((38, 15), (51, 15), (17, 38), (17, 47), (72, 39), (72, 47), (41, 71), (49, 71)):
        p.object("banner_veil", x + .5, y + .5)
    for x, y in ((50, 26), (64, 36), (39, 63), (21, 45)):
        p.object("campfire", x + .5, y + .5)
    for x, y in ((56, 74), (59, 71), (57, 77), (60, 74)):
        p.object("grave_barrow", x + .5, y + .5)
    p.object("notice_board", 39.5, 60.5), p.object("mailbox", 62.5, 54.5), p.object("cart", 54, 76)

    for name, x, y in (("plaza", 44, 59), ("guard_1", 41, 70), ("guard_2", 48, 70), ("guard_3", 41, 15), ("guard_4", 48, 15),
                       ("guard_5", 16, 42), ("guard_6", 73, 42), ("flight", 51, 75), ("graveyard", 58, 73),
                       ("class_2", 54, 30), ("class_4", 75, 36), ("class_5", 29, 67), ("class_7", 40, 25), ("class_8", 38, 29),
                       ("class_9", 14, 48), ("prof_2", 41, 73), ("prof_5", 24, 58), ("prof_6", 24, 49),
                       ("forge", 24, 39), ("anvil", 27, 39), ("alembic", 43, 72), ("quest_2", 38, 58), ("quest_3", 52, 56),
                       ("quest_4", 73, 35), ("quest_5", 65, 57), ("quest_6", 44, 24)):
        p.mark(name, x, y)
    p.fill(homes("orc"), 22, {"ash"}, {"basalt"}, reach=8, side=0, behind=1)
    p.yards(4, {"ash"}), p.hearths(5, {"ash"})
    p.fill(["tent_veil", "tent_veil", "build_orc_house_small"], 16, {"ash"}, reach=99, side=0, behind=1)
    p.spread(["weapon_rack", "weapon_rack", "tanning_rack", "drying_rack"], 9, {"ash"}, 3)
    p.spread(["stall_red", "stall_blue"], 3, {"ash"}, 3, (26, 25, 64, 62))
    p.spread(["banner_veil"], 14, {"ash"}, 5)
    p.dress(GOODS + ["woodpile", "debris_b"], .75, 50)
    p.lights("torch", {"basalt"}, 9, 24)
    p.scatter(["rock_small", "debris_a", "debris_b", "tree_dead"], 30, 6, 6, 84, 80, {"ash"}, 3)
    p.thin()
    return p


def troll():
    """Sol Caído: the elders the sun turned to stone, in a circle, and the village at their feet."""
    p = Plan("Sol Caído", 90, 84)
    cx, cy = 45, 41
    p.disc("moss", cx, cy, 43, 40)
    for start, end in ((8, 62), (74, 118), (136, 172), (190, 236), (250, 292), (306, 352)):
        p.disc("wall_cave", cx, cy, 42, 39, inner=.91, start=start, end=end)     # ridges: the only wall
    trails = ([(45, 41), (58, 40), (70, 43), (89, 41)], [(45, 41), (33, 45), (20, 40), (0, 43)],
              [(45, 41), (52, 56), (62, 66), (70, 78)], [(45, 41), (36, 58), (26, 68), (22, 78)],
              [(45, 41), (42, 24), (36, 12), (32, 1)], [(45, 41), (56, 26), (62, 12), (66, 1)])
    for trail in trails:
        p.path("dirt", trail, 5)
    p.path("dirt", [(20, 40), (24, 26), (40, 18), (58, 20), (70, 30), (70, 43), (66, 58), (45, 66), (27, 58), (20, 40)], 4)
    p.disc("sand", cx, cy, 14, 13)
    for a in range(0, 360, 30):
        p.path("grass_dry", [around(cx, cy, 5, a), around(cx, cy, 11, a)], 2)     # the sun that caught them
    for a in range(15, 360, 30):
        x, y = around(cx, cy, 13, a, 12)
        p.rect("wall_stone", x, y, x + 1, y + 1)
    p.disc("mud", 73, 54, 7, 5.5), p.disc("water_shallow", 73, 54, 5.5, 4)
    for i, (x, y) in enumerate(((44, 72), (84, 40), (4, 42), (33, 4), (64, 5))):
        if i:
            p.mark(f"gate_{i}", x, y)

    p.object("shrine_veil", 45, 40)
    p.build("build_troll_hall", 45, 15, "quest_1", dx=3)
    p.build("build_troll_inn", 71, 26, "inn"), p.build("build_troll_house_large", 26, 21, "bank")
    p.build("build_troll_workshop", 17, 34, "prof_3"), p.build("build_troll_workshop", 17, 54, "prof_5")
    p.build("build_troll_shop", 59, 53, "vendor_1"), p.build("build_troll_shop", 57, 63, "prof_4", dx=-1)
    p.build("build_troll_temple", 33, 55, "class_9"), p.build("build_troll_house_small", 38, 72)
    p.build("build_troll_house_small", 52, 74), p.build("build_troll_house_small", 70, 63)
    p.build("build_troll_house_small", 77, 34), p.build("build_troll_house_small", 13, 26)
    p.build("stall_green", 29, 35, "vendor_2"), p.build("stall_green", 62, 35, "vendor_3"), p.build("stall_red", 28, 45, "vendor_4")
    p.object("forge", 13, 38), p.object("anvil", 15.5, 37.5), p.object("alchemy_table", 62, 65), p.object("tanning_rack", 22, 57)
    p.object("drying_rack", 12, 57), p.object("weapon_rack", 60, 11), p.object("mailbox", 30.5, 21.5), p.object("notice_board", 47.5, 57.5)
    p.object("training_dummy", 55.5, 12.5), p.object("training_dummy", 57.5, 14.5)
    for a in range(0, 360, 60):
        x, y = around(cx, cy, 9, a)
        p.object("campfire" if a % 120 else "torch", x + .5, y + .5)
    for x, y in ((40, 22), (60, 18), (22, 48), (67, 47), (48, 68), (30, 62), (76, 44), (10, 41), (36, 8), (62, 8)):
        p.object("torch", x + .5, y + .5)
    for x, y in ((20, 63), (17, 62), (19, 66), (15, 60)):
        p.object("grave_barrow", x + .5, y + .5)

    for name, x, y in (("plaza", 44, 49), ("guard_1", 80, 38), ("guard_2", 80, 42), ("guard_3", 8, 45), ("guard_4", 31, 8),
                       ("guard_5", 65, 9), ("guard_6", 68, 73), ("flight", 24, 73), ("graveyard", 21, 65),
                       ("class_1", 58, 11), ("class_2", 35, 15), ("class_3", 13, 48), ("class_4", 78, 36), ("class_5", 40, 57),
                       ("class_6", 47, 34), ("class_7", 21, 30), ("class_8", 70, 64), ("class_10", 40, 36),
                       ("prof_1", 22, 36), ("prof_2", 63, 67), ("prof_6", 14, 57), ("forge", 12, 39), ("anvil", 15, 39),
                       ("alembic", 61, 67), ("quest_2", 50, 59), ("quest_3", 66, 29), ("quest_4", 56, 45), ("quest_5", 30, 24),
                       ("quest_6", 43, 69)):
        p.mark(name, x, y)
    p.fill(homes("troll"), 20, {"moss"}, {"dirt"}, lane="dirt")
    p.spread(["stall_green", "stall_red"], 4, {"moss", "dirt"}, 3, (26, 22, 66, 62))
    p.spread(["drying_rack", "tanning_rack", "cart"], 7, {"moss"}, 4)
    p.dress(["woodpile", "woodpile", "barrel", "sack_a", "bush", "crate_b"], .8, 60)
    p.lights("torch", {"dirt"}, 10, 14)
    p.scatter(["reeds"], 8, 64, 46, 82, 62, {"mud"}, 1.4, 1)
    p.scatter(["tree_pine", "tree_pine", "tree_pine", "rock_large", "bush"], 100, 3, 3, 87, 81, {"moss"}, 2.8)
    return p


def goblin():
    """Las Siete: seven islands, seven masters and a toll on every bridge."""
    p = Plan("Las Siete", 96, 82)
    p.disc("sand", 48, 41, 47, 40), p.disc("water_shallow", 48, 41, 46, 39), p.disc("water_deep", 48, 41, 44.5, 37.5)
    centre = (48, 41)
    isles = [((18, 27), "cobble", 13, 10), ((48, 14), "white_stone", 13, 9), ((78, 27), "dirt", 13, 10),
             ((77, 57), "sand", 13, 9), ((48, 69), "flagstone", 13, 9), ((19, 57), "grass", 13, 9)]
    for i, (at, *_rest) in enumerate(isles):
        p.path("deck", [centre, at], 5)
        p.path("deck", [at, isles[(i + 1) % 6][0]], 4)
    for (x, y), out in ((isles[0][0], (0, 27)), (isles[2][0], (95, 27)), (isles[1][0], (48, 0)), (isles[4][0], (48, 81))):
        p.path("deck", [(x, y), out], 5)
    for (x, y), ground, rx, ry in isles + [(centre, "flagstone", 15, 11)]:
        p.disc("planks_ship", x, y, rx, ry), p.disc(ground, x, y, rx - 1.2, ry - 1.2)
    p.disc("brass", 48, 41, 6, 5, inner=.8)
    for i, (x, y) in enumerate(((2, 26), (93, 26), (47, 1), (47, 79))):
        p.mark(f"gate_{i + 1}", x, y)

    p.build("build_goblin_house_large", 48, 38, "bank")
    p.build("stall_red", 40, 41, "vendor_1"), p.build("stall_blue", 55, 41, "vendor_2")
    p.build("build_goblin_workshop", 18, 26, "prof_3"), p.build("build_goblin_house_small", 24, 24)
    p.build("build_goblin_hall", 48, 14, "quest_1")
    p.build("build_goblin_workshop", 75, 26, "prof_5"), p.build("build_goblin_house_small", 83, 25, "class_3")
    p.build("build_goblin_inn", 77, 56, "inn")
    p.build("build_goblin_shop", 43, 68, "vendor_3"), p.build("build_goblin_shop", 52, 68, "vendor_4")
    p.build("build_goblin_temple", 15, 56, "class_8"), p.build("build_goblin_tower", 24, 56, "class_7")
    p.object("forge", 13, 30), p.object("anvil", 15.5, 29.5), p.object("alchemy_table", 26, 60), p.object("tanning_rack", 80, 30)
    p.object("smelter", 24, 31), p.object("jeweler_bench", 40, 45), p.object("fountain", 48, 45), p.object("weapon_rack", 87, 27)
    p.object("training_dummy", 85.5, 29.5), p.object("mailbox", 53.5, 39.5), p.object("notice_board", 42.5, 47.5)
    for x, y in ((38, 36), (58, 36), (38, 46), (58, 46), (9, 24), (9, 30), (87, 24), (45, 6), (50, 6), (45, 75), (50, 75), (69, 59), (85, 59), (28, 58)):
        p.object("lamp_post", x + .5, y + .5)
    for x, y in ((28, 27), (9, 27), (69, 28), (87, 57), (69, 57), (39, 71), (57, 71), (39, 15), (57, 15), (56, 45), (37, 41)):
        p.object("crate_a", x + .5, y + .5), p.object("barrel", x + 1.4, y + .9), p.object("sack_b", x + .5, y + 1.4)
    for x, y in ((10, 60), (12, 62), (15, 61), (17, 63)):
        p.object("gravestone_old", x + .5, y + .5)

    for name, x, y in (("plaza", 47, 48), ("guard_1", 6, 25), ("guard_2", 6, 28), ("guard_3", 89, 25), ("guard_4", 46, 4),
                       ("guard_5", 46, 76), ("guard_6", 51, 48), ("flight", 79, 60), ("graveyard", 14, 63),
                       ("class_1", 84, 30), ("class_2", 55, 47), ("class_4", 57, 42), ("class_5", 20, 60), ("class_6", 82, 60),
                       ("class_9", 22, 62), ("class_10", 54, 17), ("prof_1", 21, 30), ("prof_2", 28, 60), ("prof_4", 24, 60),
                       ("prof_6", 41, 47), ("forge", 12, 31), ("anvil", 15, 31), ("alembic", 25, 62), ("quest_2", 44, 48),
                       ("quest_3", 41, 17), ("quest_4", 73, 60), ("quest_5", 71, 30), ("quest_6", 47, 72)):
        p.mark(name, x, y)
    for x0, y0, x1, y1, doors in ((30, 50, 41, 56, (34, 39)), (61, 37, 68, 43, (65,)), (27, 37, 34, 43, (30,))):
        p.rect("deck", x0, y0, x1, y1)                    # no room left on land: houses on piles
        for x in doors:
            p.build("build_goblin_house_small", x, y1 - 2)
    for (x, y), ground, rx, ry in isles + [(centre, "flagstone", 15, 11)]:
        box = (x - rx, y - ry, x + rx, y + ry)
        p.fill(homes("goblin"), 4, {ground}, box=box, side=0, behind=1)
        p.spread(["stall_red", "stall_blue", "stall_green"], 2, {ground}, 2, box)
        p.spread(["workbench", "cart", "table"], 1, {ground}, 2, box)
        p.spread(GOODS, 7, {ground}, 1.6, box)
    p.dress(GOODS + ["crate_a", "chest_closed"], .8, 60)
    p.lights("lamp_post", {"deck"}, 9, 16)
    p.moor(16)
    return p


def hull(p, x, y, length, beam, bow):
    """The shell of a stranded ship, lying east to west: bow = 1 points east."""
    half = beam / 2
    side = [(x - bow * length / 2, y - half * .7), (x + bow * length * .2, y - half), (x + bow * length / 2, y),
            (x + bow * length * .2, y + half), (x - bow * length / 2, y + half * .7)]
    side = [(round(a), round(b)) for a, b in side]
    p.polygon("planks_ship", side)
    p.wall("wall_ship", side, 1.6)


def undead():
    """Último Puerto: the plague ships that ran aground, tied together by planks over the mud."""
    p = Plan("Último Puerto", 92, 84)
    edge = [(14, 6), (46, 3), (78, 7), (88, 24), (86, 50), (76, 68), (60, 79), (30, 79), (12, 68), (4, 46), (5, 22)]
    p.polygon("mud", edge)
    p.path("ash", [(20, 14), (72, 14)], 14)
    p.disc("sand", 46, 73, 24, 10, over={"mud"}), p.disc("water_swamp", 46, 75, 20, 8, over={"sand"}), p.disc("water_deep", 46, 76, 16, 5, over={"water_swamp"})
    p.wall("wall_ship", edge, 2)
    for x, y in ((46, 3), (5, 40), (87, 40)):                       # what the storms took
        p.disc("mud", x, y, 4, 4)
    hull(p, 22, 33, 34, 15, -1), hull(p, 70, 33, 34, 15, 1), hull(p, 22, 57, 30, 13, 1), hull(p, 70, 57, 30, 13, -1)
    p.path("planks_ship", [(46, 2), (46, 66)], 6)
    p.path("planks_ship", [(3, 45), (89, 45)], 5)
    p.path("planks_ship", [(3, 40), (3, 45)], 5), p.path("planks_ship", [(89, 40), (89, 45)], 5)
    p.path("planks_ship", [(20, 40), (20, 57)], 5), p.path("planks_ship", [(72, 40), (72, 57)], 5)   # through the hulls
    p.path("planks_ship", [(30, 33), (62, 33)], 4)
    p.path("deck", [(46, 66), (46, 76)], 5)
    p.disc("flagstone", 46, 46, 11, 9)
    for i, (x, y) in enumerate(((45, 3), (4, 42), (87, 42))):
        p.mark(f"gate_{i + 1}", x, y)

    p.build("build_undead_hall", 23, 33, "quest_1"), p.build("build_undead_inn", 69, 33, "inn")
    p.build("build_undead_workshop", 24, 57, "prof_3"), p.build("build_undead_shop", 13, 56, "prof_4")
    p.build("build_undead_shop", 67, 56, "vendor_1"), p.build("build_undead_shop", 78, 56, "vendor_2")
    p.build("build_undead_temple", 46, 26, "class_5"), p.build("build_undead_house_large", 56, 41, "bank")
    p.build("build_undead_tower", 36, 41, "class_7"), p.build("build_undead_house_small", 12, 21), p.build("build_undead_house_small", 80, 21)
    p.build("build_undead_house_small", 34, 66), p.build("build_undead_house_small", 59, 66)
    p.build("stall_blue", 38, 50, "vendor_3"), p.build("stall_red", 54, 50, "vendor_4")
    p.object("well", 46, 46), p.object("forge", 29, 59), p.object("anvil", 27.5, 59.5), p.object("alchemy_table", 17, 59)
    p.object("scribe_desk", 62, 35), p.object("shipwreck", 30, 73), p.object("shipwreck", 65, 73), p.object("boat", 52, 75)
    p.object("notice_board", 41.5, 53.5), p.object("mailbox", 60.5, 42.5), p.object("training_dummy", 14.5, 35.5), p.object("cart", 82, 47)
    for row, y in enumerate((9, 12, 15, 18)):
        for x in range(20 + row % 2, 74, 4):
            if not 40 < x < 52 and (x * 7 + y) % 5:
                kind = ("gravestone_cross", "gravestone_old", "grave_cross", "grave_barrow", "gravestone_round")[(x + y) % 5]
                p.object(kind, x + .5, y + .5)
    for x, y in ((42, 8), (49, 8), (42, 20), (50, 20), (42, 34), (49, 34), (37, 46), (54, 45), (10, 42), (81, 42), (42, 60), (49, 60), (43, 68), (48, 68)):
        p.object("lamp_post" if y > 30 else "torch", x + .5, y + .5)
    for x, y in ((30, 47), (62, 47), (9, 36), (77, 36), (55, 57), (33, 57)):
        p.object("debris_a", x + .5, y + .5), p.object("barrel", x + 1.6, y + .6)

    for name, x, y in (("plaza", 45, 49), ("guard_1", 43, 6), ("guard_2", 47, 6), ("guard_3", 8, 44), ("guard_4", 83, 44),
                       ("guard_5", 40, 47), ("guard_6", 51, 47), ("flight", 51, 65), ("graveyard", 45, 13),
                       ("class_1", 14, 37), ("class_2", 41, 29), ("class_3", 78, 48), ("class_4", 45, 71), ("class_6", 12, 48),
                       ("class_8", 50, 29), ("class_9", 82, 24), ("class_10", 30, 30), ("prof_1", 21, 59), ("prof_2", 17, 60),
                       ("prof_5", 62, 59), ("prof_6", 63, 37), ("forge", 28, 61), ("anvil", 25, 60), ("alembic", 15, 60),
                       ("quest_2", 42, 55), ("quest_3", 76, 36), ("quest_4", 56, 53), ("quest_5", 34, 45), ("quest_6", 41, 63)):
        p.mark(name, x, y)
    p.spread(["shipwreck"], 5, {"sand", "water_swamp", "mud"}, 4, (18, 62, 74, 78), 400)
    p.fill(homes("undead"), 8, {"mud", "sand"}, box=(10, 60, 82, 76), reach=99)
    for box in ((6, 26, 38, 40), (54, 26, 86, 40), (8, 50, 36, 63), (56, 50, 84, 63)):          # inside the hulls
        p.fill(homes("undead"), 3, {"planks_ship"}, box=box, side=0, behind=1)
    p.fill(homes("undead"), 14, {"mud"}, {"planks_ship"}, reach=9, side=0)
    p.spread(["shipwreck"], 3, {"mud"}, 4)
    p.spread(["stall_blue", "stall_red"], 3, {"flagstone", "planks_ship"}, 3, (34, 38, 80, 62))
    p.dress(GOODS + ["debris_a", "debris_b", "woodpile"], .8, 70)
    p.lights("lamp_post", {"planks_ship"}, 9, 20)
    p.spread(["drying_rack", "cart", "table"], 6, {"mud"}, 3)
    p.scatter(["tree_dead", "rock_small", "reeds", "debris_c"], 44, 6, 6, 86, 78, {"mud", "sand"}, 2.8)
    p.thin()
    return p


CITIES = {f.__name__: f for f in (human, dwarf, elf, gnome, orc, troll, goblin, undead)}
