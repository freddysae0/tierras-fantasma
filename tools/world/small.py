"""Towns, hamlets, camps, dungeon entrances and places of the story. One plan
serves several places: the names in braces come from the style of each place
(STYLES, written to places.json)."""
from plan import Plan, around

STYLES = {
    "human": {"race": "human", "side": "seal", "road": "dirt", "plaza": "cobble", "wall": "wall_wood", "tree": "tree_oak"},
    "dwarf": {"race": "dwarf", "side": "seal", "road": "rock", "plaza": "flagstone", "wall": "wall_stone", "tree": "tree_pine"},
    "elf": {"race": "elf", "side": "seal", "road": "white_stone", "plaza": "marble", "wall": "wall_marble", "tree": "tree_birch"},
    "gnome": {"race": "gnome", "side": "seal", "road": "cobble", "plaza": "flagstone", "wall": "wall_brick", "tree": "tree_birch"},
    "orc": {"race": "orc", "side": "veil", "road": "ash", "plaza": "basalt", "wall": "wall_basalt", "tree": "tree_dead"},
    "troll": {"race": "troll", "side": "veil", "road": "dirt", "plaza": "sand", "wall": "wall_cave", "tree": "tree_pine"},
    "goblin": {"race": "goblin", "side": "veil", "road": "deck", "plaza": "cobble", "wall": "wall_wood", "tree": "tree_oak"},
    "undead": {"race": "undead", "side": "veil", "road": "mud", "plaza": "flagstone", "wall": "wall_ship", "tree": "tree_dead"},
    # Towns of nobody: the disputed lands and the ports.
    "free": {"race": "human", "side": "free", "road": "dirt", "plaza": "cobble", "wall": "wall_wood", "tree": "tree_oak"},
    # Ground of the places of the story and of the dungeon entrances.
    "green": {"ground": "dirt", "floor": "flagstone", "tree": "tree_oak", "wall": "wall_stone", "side": "seal"},
    "north": {"ground": "rock", "floor": "floor_stone", "tree": "tree_pine", "wall": "wall_stone", "side": "seal"},
    "coast": {"ground": "sand", "floor": "deck", "tree": "reeds", "wall": "wall_wood", "side": "seal"},
    "dead": {"ground": "ash", "floor": "bone", "tree": "tree_dead", "wall": "wall_basalt", "side": "seal"},
    "swamp": {"ground": "mud", "floor": "planks_ship", "tree": "tree_dead", "wall": "wall_wood", "side": "seal"},
    "south": {"ground": "sand", "floor": "white_stone", "tree": "cactus_scrub", "wall": "wall_brick", "side": "seal"},
    "dungeon_1": {"entrance": "entrance_ship", "ground": "sand", "decor": "barrel"},
    "dungeon_2": {"entrance": "entrance_mine", "ground": "rock", "decor": "crate_a"},
    "dungeon_3": {"entrance": "entrance_scriptorium", "ground": "flagstone", "decor": "debris_a"},
    "dungeon_4": {"entrance": "entrance_whale", "ground": "sand", "decor": "debris_b"},
    "dungeon_5": {"entrance": "entrance_ossuary", "ground": "ash", "decor": "gravestone_old"},
    "dungeon_6": {"entrance": "entrance_clock", "ground": "cobble", "decor": "debris_c"},
    "dungeon_7": {"entrance": "entrance_cathedral", "ground": "white_stone", "decor": "gravestone_cross"},
    "dungeon_8": {"entrance": "entrance_rift", "ground": "breach_ground", "decor": "pylon"},
}

GOODS = ["barrel", "crate_a", "crate_b", "sack_a", "sack_b", "woodpile", "bench"]
STREETS = {"{road}", "{plaza}"}


def live_in(p, houses, light, things, trees, stalls=2, plots=2):
    """Fills a settlement: rows of houses, stalls, gardens, light and trees."""
    p.fill(["build_{race}_house_small"] * 3 + ["build_{race}_house_large"], houses, {None}, STREETS, reach=7, side=0, lane="{road}")
    p.spread(["stall_red", "stall_blue", "stall_green"], stalls, STREETS, 2)
    p.plots(plots, {None}, ["bush", "reeds"])
    p.scatter(["bush", "reeds", "bush"], 5 * trees // 8, 2, 2, p.width - 3, p.height - 3, {"farmland"}, 1.4, 1)      # crops
    p.spread(["cart", "drying_rack", "workbench"], 3, {None}, 3)
    p.dress(GOODS, .85, things)
    p.lights(light, STREETS, 8, 14)
    p.scatter(["{tree}", "{tree}", "bush"], trees, 2, 2, p.width - 3, p.height - 3, {None}, 2.6)
    p.thin()
    return p


def town_cross():
    """Four gates and a square where the roads meet."""
    p = Plan("Pueblo del cruce", 54, 48, STYLES["human"])
    walls = [(8, 3), (45, 3), (50, 8), (50, 39), (45, 44), (8, 44), (3, 39), (3, 8)]
    p.path("{road}", [(26, 0), (26, 47)], 5), p.path("{road}", [(0, 25), (53, 25)], 5)
    p.path("{road}", [(10, 40), (42, 40)], 4)
    p.disc("{plaza}", 26, 25, 9, 8)
    p.wall("{wall}", walls, 1.5)
    for box, at in (((24, 1, 28, 5), (25, 3)), ((24, 42, 28, 46), (25, 43)), ((1, 23, 5, 27), (3, 24)), ((48, 23, 52, 27), (49, 24))):
        p.gate("{road}", *box, at)
    p.rect("farmland", 35, 7, 45, 13)
    p.build("build_{race}_inn", 13, 20, "inn"), p.build("build_{race}_shop", 38, 20, "vendor_1")
    p.build("build_{race}_workshop", 13, 37, "vendor_2"), p.build("build_{race}_house_large", 38, 37, "quest_2")
    p.build("build_{race}_house_small", 12, 10), p.build("build_{race}_house_small", 19, 11), p.build("build_{race}_house_small", 45, 21)
    p.build("build_{race}_house_small", 45, 36)
    p.object("well", 26, 24), p.object("notice_board", 21.5, 22.5), p.object("mailbox", 18.5, 21.5), p.object("cart", 9, 30)
    p.object("haystack", 7.5, 31.5), p.object("anvil", 9.5, 38.5), p.object("signpost", 29.5, 6.5)
    for x, y in ((22, 17), (30, 17), (22, 33), (30, 33), (8, 22), (43, 28)):
        p.object("lamp_post", x + .5, y + .5)
    for x, y in ((41, 21), (17, 38), (34, 38)):
        p.object("barrel", x + .5, y + .5), p.object("crate_a", x + 1.6, y + .7)
    p.object("banner_{side}", 23.5, 6.5), p.object("banner_{side}", 23.5, 41.5)
    for name, x, y in (("plaza", 25, 27), ("flight", 11, 28), ("guard_1", 28, 7), ("guard_2", 29, 41), ("quest_1", 22, 24),
                       ("quest_3", 30, 27), ("quest_4", 32, 9)):
        p.mark(name, x, y)
    return live_in(p, 12, "lamp_post", 40, 26)


def town_street():
    """One long street, with fields behind the houses. No walls: fences."""
    p = Plan("Pueblo de la calle larga", 62, 42, STYLES["human"])
    p.path("{road}", [(0, 21), (18, 22), (44, 20), (61, 21)], 6)
    p.path("{road}", [(14, 22), (14, 36), (46, 36), (46, 20)], 4)
    p.disc("{plaza}", 31, 21, 8, 6.5)
    p.rect("farmland", 18, 25, 26, 31), p.rect("farmland", 50, 27, 58, 34), p.rect("farmland", 3, 4, 10, 10)
    p.build("build_{race}_inn", 20, 16, "inn"), p.build("build_{race}_shop", 41, 15, "vendor_1"), p.build("build_{race}_workshop", 51, 15, "vendor_2")
    p.build("build_{race}_temple", 31, 13, "quest_2", dx=3), p.build("build_{race}_house_small", 12, 17), p.build("build_{race}_house_small", 6, 32)
    p.build("build_{race}_house_large", 36, 34), p.build("build_{race}_house_small", 28, 34), p.build("build_{race}_house_small", 47, 40)
    p.object("fountain", 31, 21), p.object("notice_board", 26.5, 19.5), p.object("mailbox", 25.5, 17.5), p.object("cart", 9, 27)
    p.object("haystack", 11.5, 26.5), p.object("haystack", 7.5, 25.5), p.object("anvil", 55.5, 16.5), p.object("woodpile", 57.5, 15.5)
    for y, x0, x1 in ((3, 2, 11), (11, 2, 11), (35, 50, 59), (32, 18, 26)):
        for x in range(x0, x1):
            p.object("fence_h", x + .5, y + .5)
    for x, y in ((6, 17), (24, 17), (37, 17), (47, 16), (58, 18), (17, 33), (43, 33)):
        p.object("lamp_post", x + .5, y + .5)
    p.object("banner_{side}", 3.5, 17.5), p.object("banner_{side}", 58.5, 16.5)
    for i, (x, y) in enumerate(((1, 20), (59, 20))):
        p.mark(f"gate_{i + 1}", x, y)
    for name, x, y in (("plaza", 30, 24), ("flight", 9, 23), ("guard_1", 4, 20), ("guard_2", 56, 21), ("quest_1", 27, 22),
                       ("quest_3", 36, 21), ("quest_4", 32, 36)):
        p.mark(name, x, y)
    return live_in(p, 14, "lamp_post", 44, 34)


def town_ring():
    """Houses in a circle, backs to the outside, like a wagon fort."""
    p = Plan("Pueblo en corro", 54, 50, STYLES["orc"])
    cx, cy = 27, 25
    for a in (90, 210, 330):
        p.path("{road}", [(cx, cy), around(cx, cy, 30, a, 27)], 5)
    p.disc("{road}", cx, cy, 17, 14, inner=.78), p.disc("{plaza}", cx, cy, 8, 7)
    for start, end in ((102, 200), (222, 318), (342, 438)):
        p.disc("{wall}", cx, cy, 25.5, 23.5, inner=.94, start=start, end=end)
    p.build("build_{race}_hall", 27, 10, "quest_2"), p.build("build_{race}_inn", 41, 20, "inn"), p.build("build_{race}_shop", 12, 21, "vendor_1")
    p.build("build_{race}_workshop", 12, 35, "vendor_2"), p.build("build_{race}_house_small", 41, 35), p.build("build_{race}_house_small", 35, 43)
    p.build("build_{race}_house_small", 18, 43), p.build("tent_{side}", 19, 14)
    p.object("campfire", 27.5, 25.5), p.object("notice_board", 21.5, 23.5), p.object("mailbox", 35.5, 21.5), p.object("cart", 34, 39)
    p.object("anvil", 8.5, 36.5), p.object("weapon_rack", 45, 28), p.object("training_dummy", 46.5, 30.5)
    for a in range(30, 390, 60):
        x, y = around(cx, cy, 11, a, 10)
        p.object("torch", x + .5, y + .5)
    p.object("banner_{side}", 21.5, 11.5), p.object("banner_{side}", 33.5, 11.5)
    for i, a in enumerate((90, 210, 330)):
        p.mark(f"gate_{i + 1}", *around(cx, cy, 24, a, 22))
    for name, x, y in (("plaza", 26, 28), ("flight", 30, 38), ("guard_1", 23, 43), ("guard_2", 43, 11), ("quest_1", 23, 27),
                       ("quest_3", 31, 26), ("quest_4", 42, 29)):
        p.mark(name, x, y)
    return live_in(p, 12, "torch", 40, 26)


def hamlet_well():
    """Four houses and a well."""
    p = Plan("Aldea del pozo", 32, 30, STYLES["human"])
    p.path("{road}", [(0, 16), (31, 15)], 4), p.path("{road}", [(16, 15), (15, 29)], 4), p.disc("{plaza}", 16, 15, 5, 4.5)
    p.rect("farmland", 21, 20, 29, 26)
    p.build("build_{race}_house_large", 8, 12, "quest_2"), p.build("build_{race}_shop", 23, 12, "vendor_1")
    p.build("build_{race}_house_small", 15, 8), p.build("build_{race}_house_small", 8, 25)
    p.object("well", 16, 14), p.object("haystack", 19.5, 22.5), p.object("woodpile", 12.5, 12.5), p.object("sack_a", 26.5, 12.5)
    p.object("torch", 11.5, 17.5), p.object("torch", 21.5, 17.5), p.object("signpost", 2.5, 13.5), p.object("banner_{side}", 28.5, 13.5)
    for x in range(20, 30):
        p.object("fence_h", x + .5, 27.5)
    for name, x, y in (("plaza", 15, 17), ("guard_1", 4, 16), ("guard_2", 27, 15), ("quest_1", 19, 16), ("quest_3", 16, 22),
                       ("gate_1", 1, 15), ("gate_2", 29, 14)):
        p.mark(name, x, y)
    return live_in(p, 5, "torch", 22, 16, 1, 1)


def hamlet_yard():
    """A farm that grew: houses on three sides of a yard."""
    p = Plan("Aldea del corral", 34, 28, STYLES["troll"])
    p.disc("{road}", 17, 16, 10, 7), p.path("{road}", [(17, 16), (17, 27)], 4), p.path("{road}", [(17, 16), (33, 18)], 4)
    p.build("build_{race}_workshop", 17, 9, "vendor_1"), p.build("build_{race}_house_small", 7, 13), p.build("build_{race}_house_large", 27, 12, "quest_2")
    p.build("build_{race}_house_small", 7, 22), p.build("tent_{side}", 26, 24)
    p.object("campfire", 17.5, 16.5), p.object("cart", 13, 13), p.object("haystack", 11.5, 21.5), p.object("sack_b", 20.5, 9.5)
    p.object("barrel", 21.5, 10.5), p.object("torch", 12.5, 18.5), p.object("torch", 22.5, 20.5), p.object("banner_{side}", 20.5, 24.5)
    for name, x, y in (("plaza", 16, 19), ("guard_1", 15, 24), ("guard_2", 29, 17), ("quest_1", 13, 16), ("quest_3", 21, 17),
                       ("gate_1", 16, 26), ("gate_2", 31, 17)):
        p.mark(name, x, y)
    return live_in(p, 5, "torch", 22, 16, 1, 1)


def camp():
    """A war camp: palisade, tents in line and the tower that watches the breach."""
    p = Plan("Campamento de guerra", 40, 36, STYLES["human"])
    walls = [(8, 3), (31, 3), (36, 8), (36, 27), (31, 32), (8, 32), (3, 27), (3, 8)]
    p.polygon("dirt", walls), p.wall("wall_wood", walls, 1.5)
    p.gate("dirt", 17, 30, 22, 34, (19, 31)), p.gate("dirt", 17, 1, 22, 5, (19, 3))
    p.build("keep_{side}", 19, 13, "quest_1"), p.build("tent_{side}", 9, 12, "vendor_1"), p.build("tent_{side}", 30, 12, "quest_2")
    p.build("tent_{side}", 9, 20, "inn"), p.build("tent_{side}", 30, 20), p.build("tent_{side}", 9, 27), p.build("tent_{side}", 30, 27, "quest_3")
    p.object("watchtower", 12, 7), p.object("watchtower", 28, 7), p.object("weapon_rack", 14, 20), p.object("cart", 25, 26)
    p.object("campfire", 19.5, 20.5), p.object("shrine_{side}", 25, 19), p.object("training_dummy", 14.5, 24.5), p.object("training_dummy", 16.5, 25.5)
    p.object("banner_{side}", 16.5, 29.5), p.object("banner_{side}", 23.5, 29.5), p.object("banner_{side}", 15.5, 14.5), p.object("banner_{side}", 24.5, 14.5)
    p.object("crate_a", 12.5, 13.5), p.object("barrel", 6.5, 13.5), p.object("torch", 13.5, 28.5), p.object("torch", 26.5, 29.5)
    p.object("mailbox", 12.5, 21.5)
    for name, x, y in (("plaza", 19, 23), ("guard_1", 17, 28), ("guard_2", 22, 28), ("flight", 24, 23)):
        p.mark(name, x, y)
    p.fill(["tent_{side}"], 5, {"dirt"}, side=0, behind=1)
    p.spread(["weapon_rack", "table", "stall_red", "cart"], 4, {"dirt"}, 2)
    p.dress(["barrel", "crate_a", "crate_b", "sack_a", "woodpile"], .9, 30)
    p.hearths(2, {"dirt"})
    p.lights("torch", {"dirt"}, 9, 8)
    p.scatter(["{tree}", "bush"], 6, 1, 1, 38, 34, {None}, 3)
    return p


def entrance():
    p = Plan("Entrada de mazmorra", 24, 22, STYLES["dungeon_1"])
    p.disc("{ground}", 12, 11, 10, 9), p.path("{ground}", [(12, 11), (12, 21)], 5)
    p.build("{entrance}", 11, 9, "entrance")
    for x, y in ((6, 10), (17, 10), (5, 13), (18, 14), (8, 17), (16, 17)):
        p.object("{decor}", x + .5, y + .5)
    p.object("torch", 7.5, 8.5), p.object("torch", 15.5, 8.5), p.object("signpost", 14.5, 18.5)
    for name, x, y in (("quest_1", 8, 14), ("spawn_1", 14, 15), ("spawn_2", 11, 18)):
        p.mark(name, x, y)
    return p


def site(name, width=24, height=22, style="green"):
    p = Plan(name, width, height, STYLES[style])
    p.disc("{ground}", width / 2, height / 2, width / 2 - 1, height / 2 - 1)
    return p


def spots(p, quest, *spawns, center=None):
    p.mark("center", *(center or (p.width // 2, p.height // 2)))
    p.mark("quest_1", *quest)
    for i, at in enumerate(spawns):
        p.mark(f"spawn_{i + 1}", *at)
    return p


def farm():
    p = site("Granja abandonada", 28, 24)
    p.rect("farmland", 15, 13, 23, 18)
    p.build("ruin_house", 9, 9), p.object("cart", 20, 9), p.object("haystack", 13.5, 7.5), p.object("debris_a", 12.5, 10.5), p.object("sack_a", 8.5, 10.5)
    for x in range(15, 24):
        p.object("fence_h", x + .5, 19.5)
    p.object("fence_post", 14.5, 13.5), p.object("woodpile", 5.5, 13.5)
    return spots(p, (9, 11), (6, 16), (18, 11), (21, 15), (12, 19), center=(13, 12))


def shipwreck():
    p = site("Naufragio", 28, 24, "coast")
    p.disc("water_shallow", 19, 7, 7, 4.5)
    p.object("shipwreck", 17, 9), p.object("boat", 8, 8), p.object("debris_b", 13.5, 10.5), p.object("debris_c", 20.5, 13.5)
    for x, y in ((11, 9), (15, 14), (22, 15), (7, 14)):
        p.object("barrel", x + .5, y + .5), p.object("crate_b", x + 1.6, y + .8)
    p.object("chest_open", 18.5, 10.5)
    return spots(p, (11, 12), (6, 11), (19, 15), (10, 18), (23, 12), center=(16, 12))


def mine():
    p = site("Bocamina", 26, 22, "north")
    p.polygon("wall_cave", [(4, 3), (21, 2), (24, 7), (20, 8), (15, 9), (9, 9), (3, 8)])
    p.rect("cave", 11, 6, 14, 9)
    p.object("cart", 17, 12), p.object("torch", 9.5, 9.5), p.object("torch", 15.5, 9.5), p.object("crate_a", 7.5, 11.5), p.object("workbench", 6, 15)
    for x, y in ((18, 15), (20, 12), (8, 17)):
        p.object("rock_large", x + .5, y + .5)
    return spots(p, (9, 13), (12, 8), (15, 15), (20, 15), (11, 18), center=(12, 11))


def circle():
    p = site("Círculo de piedras", 26, 24)
    for a in range(0, 360, 45):
        x, y = around(13, 12, 8, a, 7)
        p.rect("{wall}", x, y, x + 1, y + 1)
    p.disc("{floor}", 13.5, 12.5, 4, 3.5)
    p.object("ruin_arch", 13.5, 8.5), p.object("torch", 9.5, 11.5), p.object("torch", 17.5, 11.5)
    return spots(p, (13, 15), (10, 10), (16, 14), (13, 21), (3, 11), center=(13, 12))


def spring():
    p = site("Fuente", 24, 22)
    p.disc("{floor}", 12, 10, 7, 6), p.disc("water_shallow", 12, 9, 4.6, 3.6)
    p.object("bench", 6.5, 13.5), p.object("shrine_seal", 18, 8), p.object("reeds", 8.5, 5.5)
    for x, y in ((3, 7), (20, 14), (5, 17), (17, 3)):
        p.object("{tree}", x + .5, y + .5)
    return spots(p, (9, 15), (4, 10), (19, 11), (15, 18), (8, 18), center=(12, 13))


def graves():
    p = site("Cementerio olvidado", 28, 24, "dead")
    for y in (6, 10, 14):
        for x in range(6, 23, 4):
            p.object(("grave_barrow", "gravestone_old", "grave_cross")[(x + y) % 3], x + .5, y + .5)
    p.build("ruin_house", 13, 6), p.object("{tree}", 4.5, 11.5), p.object("{tree}", 23.5, 8.5), p.object("torch", 13.5, 17.5)
    return spots(p, (11, 17), (8, 12), (16, 12), (20, 16), (8, 18), center=(14, 8))


def campsite():
    p = site("Campamento abandonado", 24, 22)
    p.build("tent_{side}", 7, 8), p.build("tent_{side}", 17, 8), p.object("campfire", 12.5, 12.5), p.object("woodpile", 9.5, 11.5)
    p.object("cart", 18, 15), p.object("sack_a", 6.5, 14.5), p.object("chest_closed", 15.5, 9.5), p.object("crate_a", 5.5, 13.5)
    return spots(p, (12, 9), (7, 12), (15, 15), (10, 17), (17, 11), center=(12, 14))


def tower():
    p = site("Torre en ruinas", 24, 24, "north")
    p.disc("{floor}", 12, 11, 7, 6)
    p.disc("{wall}", 12, 11, 9, 8, inner=.86, start=150, end=250), p.disc("{wall}", 12, 11, 9, 8, inner=.86, start=290, end=350)
    p.build("ruin_tower", 11, 11), p.object("debris_a", 15.5, 9.5), p.object("debris_b", 8.5, 13.5), p.object("debris_c", 16.5, 14.5)
    p.object("chest_closed", 14.5, 12.5), p.object("torch", 9.5, 11.5)
    return spots(p, (11, 15), (6, 14), (17, 12), (18, 17), (9, 19), center=(12, 13))


def battlefield():
    p = site("Campo de batalla", 30, 24, "dead")
    p.object("weapon_rack", 8, 9), p.object("cart", 21, 10), p.object("banner_seal", 9.5, 13.5), p.object("banner_veil", 20.5, 14.5)
    for x, y in ((6, 12), (12, 7), (17, 6), (24, 13), (14, 17), (19, 18), (8, 16)):
        p.object(("debris_a", "debris_b", "debris_c", "grave_barrow")[(x + y) % 4], x + .5, y + .5)
    p.object("campfire", 15.5, 10.5)
    return spots(p, (12, 12), (9, 16), (20, 12), (11, 19), (22, 17), center=(15, 14))


def dock():
    p = site("Embarcadero hundido", 28, 24, "coast")
    p.disc("water_shallow", 14, 7, 11, 6.5), p.disc("water_deep", 14, 5, 7, 3)
    p.path("{floor}", [(14, 17), (14, 6)], 4), p.path("{floor}", [(8, 9), (14, 9)], 3)
    p.object("boat", 20, 10), p.object("lamp_post", 16.5, 6.5), p.object("crate_a", 9.5, 9.5), p.object("barrel", 17.5, 15.5), p.object("signpost", 11.5, 17.5)
    return spots(p, (17, 17), (13, 7), (7, 17), (21, 16), (14, 21), center=(13, 14))


def chapel():
    p = site("Capilla en ruinas", 26, 24)
    p.rect("{floor}", 7, 5, 18, 17)
    p.path("{wall}", [(6, 17), (6, 4), (19, 4), (19, 10)], 1.5), p.path("{wall}", [(19, 14), (19, 17)], 1.5)
    p.object("ruin_arch", 13, 18.5), p.object("shrine_{side}", 13, 7), p.object("bench", 9.5, 11.5), p.object("bench", 15.5, 11.5)
    p.object("bench", 9.5, 14.5), p.object("debris_a", 16.5, 14.5), p.object("torch", 9.5, 6.5), p.object("torch", 16.5, 6.5)
    return spots(p, (12, 9), (9, 9), (16, 9), (13, 15), (21, 12), center=(12, 12))


def rift():
    p = site("Grieta del Velo", 26, 24, "dead")
    p.disc("breach_ground", 13, 11, 7, 6), p.object("rift", 13.5, 10.5)
    for a in range(30, 390, 60):
        x, y = around(13, 11, 8.6, a, 7.4)
        p.object("pylon" if a % 120 == 30 else "debris_b", x + .5, y + .5)
    return spots(p, (13, 18), (9, 9), (17, 13), (8, 14), (17, 8), center=(13, 14))


def port(sea):
    """A quay with room for three ships. `sea`: which side the water is on, 'n' or 's'."""
    p = Plan("Puerto del " + ("norte" if sea == "n" else "sur"), 48, 40, STYLES["free"])
    at = (lambda y: y) if sea == "n" else (lambda y: 39 - y)      # drawn with the sea to the north
    box = lambda terrain, x0, y0, x1, y1: p.rect(terrain, x0, min(at(y0), at(y1)), x1, max(at(y0), at(y1)))
    box("water_deep", 0, 0, 47, 14), box("sand", 0, 15, 47, 17), box("deck", 2, 14, 45, 18)
    for x in (9, 24, 39):                                            # the jetties: a ship moors on the left of each, five tiles away (17)
        box("deck", x - 1, 5, x + 1, 14)
    p.path("{road}", [(24, at(18)), (24, at(39))], 5), p.path("{road}", [(5, at(27)), (43, at(27))], 4)
    p.disc("{plaza}", 24, at(25), 8, 5.5)
    houses = 24 if sea == "n" else 11
    for x, y in ((12, houses), (36, houses), (12, houses + 12), (36, houses + 12)):  # a port may be built on a corner of the beach
        p.disc("sand", x, y, 8, 5.5, over={None})
    p.build("build_{race}_inn", 12, houses, "inn"), p.build("build_{race}_shop", 36, houses, "vendor_1")
    p.build("build_{race}_workshop", 12, houses + 12, "vendor_2"), p.build("build_{race}_house_large", 36, houses + 12, "quest_2")
    p.object("mailbox", 17.5, at(26) + .5), p.object("notice_board", 30.5, at(23) + .5)
    for x in (4, 14, 29, 44):
        p.object("lamp_post", x + .5, at(17) + .5)
    for x, y in ((6, 16), (18, 16), (32, 16), (42, 16)):
        p.object("crate_a", x + .5, at(y) + .5), p.object("barrel", x + 1.6, at(y) + .5)
    p.object("rope_coil", 20.5, at(16) + .5), p.object("cart", 40, at(26))
    for i, x in enumerate((9, 24, 39)):
        p.mark(f"captain_{i + 1}", x, at(15))
        p.mark(f"pier_{i + 1}", x, at(7))
    for name, x, y in (("plaza", 24, 26), ("flight", 6, 27), ("guard_1", 20, 22), ("guard_2", 28, 22), ("quest_1", 21, 24), ("quest_3", 28, 25),
                       ("gate_1", 24, 37)):
        p.mark(name, x, at(y))
    return live_in(p, 4, "lamp_post", 26, 10, 1, 0)


def port_north():
    """A port with the sea to the north."""
    return port("n")


def port_south():
    """A port with the sea to the south."""
    return port("s")


TOWN = ["plaza", "inn", "mailbox", "flight", "vendor_1", "vendor_2", "guard_1", "guard_2", "quest_1", "quest_2", "quest_3", "quest_4"]
HAMLET = ["plaza", "vendor_1", "guard_1", "guard_2", "quest_1", "quest_2", "quest_3"]
CAMP = HAMLET + ["inn", "flight", "mailbox"]
SITE = ["center", "quest_1", "spawn_1", "spawn_2", "spawn_3", "spawn_4"]
PORT = ["plaza", "inn", "mailbox", "flight", "vendor_1", "vendor_2", "guard_1", "guard_2", "quest_1", "quest_2", "quest_3"] + [
    f"{k}_{i}" for k in ("captain", "pier") for i in (1, 2, 3)]
PLANS = {
    "port_north": (port_north, PORT), "port_south": (port_south, PORT),
    "town_cross": (town_cross, TOWN), "town_street": (town_street, TOWN), "town_ring": (town_ring, TOWN),
    "hamlet_well": (hamlet_well, HAMLET), "hamlet_yard": (hamlet_yard, HAMLET), "camp": (camp, CAMP), "entrance": (entrance, ["entrance"]),
}
PLANS.update({f"site_{f.__name__}": (f, SITE) for f in
              (farm, shipwreck, mine, circle, spring, graves, campsite, tower, battlefield, dock, chapel, rift)})
