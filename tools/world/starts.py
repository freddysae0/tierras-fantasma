"""Where every race begins: one settlement per race around its start location,
with the theme of its prologue (docs/lore/historia.md). Smaller than a town,
always the same marks. The square is the tile where new players appear: nothing
stands in it. Half of the starts are on a beach, so the ground is painted under
everything and the gates look inland."""
import math

from plan import Plan, around
from small import STYLES

GOODS = ["barrel", "crate_a", "crate_b", "sack_a", "sack_b", "woodpile"]
STREETS = {"{road}", "{plaza}"}
SQUARE = 3.2  # tiles without objects around the point where players appear


def settle(p, over, houses, goods, light, trees, stalls=2, large=1, lit=12, box=None, reach=8):
    """What the hand did not draw: houses along the streets, goods, light and trees."""
    p.fill(["build_{race}_house_small"] * 3 + ["build_{race}_house_large"] * large, houses, over, STREETS, box=box, reach=reach, side=1, lane="{road}")
    p.spread(["stall_red", "stall_blue", "stall_green"], stalls, STREETS | over, 2, near(p, 14))
    p.dress(goods, .9, 34)
    p.lights(light, STREETS, 7, lit)
    p.scatter(trees, 46, 1, 1, p.width - 2, p.height - 2, over, 2.2, 1.8)
    p.thin()
    x, y = p.marks["plaza"]
    p.objects = [o for o in p.objects if math.hypot(o[1] - x, o[2] - y) >= SQUARE + max(p.footprint(o[0])) or o[0].startswith("build_")]
    return p


def near(p, reach):
    x, y = p.origin
    return max(1, x - reach), max(3, y - reach), min(p.width - 5, x + reach), min(p.height - 4, y + reach)


def marks(p, **at):
    for name, (x, y) in at.items():
        p.mark(name, x, y)


def human():
    """The landing camp: tents and boats on the beach, the first houses behind a palisade and the granary that somebody robs."""
    p = Plan("Campos del Desembarco", 52, 46, STYLES["human"])
    fence = [(3, 29), (3, 10), (9, 4), (43, 4), (48, 10), (48, 29)]
    p.polygon("grass", fence), p.disc("sand", 26, 34, 26, 9.5), p.rect("water_shallow", 12, 42, 46, 45)
    p.path("{road}", [(26, 34), (25, 0)], 4), p.path("{road}", [(0, 21), (26, 22), (43, 19)], 4), p.disc("{plaza}", 26, 33, 7, 5)
    p.rect("deck", 24, 38, 28, 45), p.rect("deck", 40, 37, 42, 45), p.rect("deck", 36, 42, 42, 44)
    p.wall("{wall}", fence, 1.5, closed=False)
    p.gate("{road}", 23, 2, 27, 6, (25, 3)), p.gate("{road}", 1, 19, 5, 23, (3, 20))
    p.rect("farmland", 8, 8, 15, 13), p.rect("farmland", 36, 8, 43, 12)
    marks(p, plaza=(26, 33), flight=(37, 37), guard_1=(22, 7), guard_2=(7, 24), class_1=(41, 26), quest_1=(22, 30), quest_4=(26, 41), quest_5=(9, 34), graveyard=(8, 15))
    p.build("build_{race}_inn", 14, 28, "inn"), p.build("build_{race}_shop", 35, 27, "vendor_1"), p.build("build_{race}_workshop", 32, 17, "vendor_2")
    p.build("build_{race}_house_large", 17, 17, "quest_2"), p.build("build_{race}_shop", 41, 17, "quest_3")
    for x, y in ((13, 35), (16, 39), (33, 40), (44, 34)):
        p.build("tent_{side}", x, y)
    for x, y in ((37, 17), (38, 18), (45, 17), (45, 18), (44, 19), (36, 16)):
        p.object("sack_a" if x % 2 else "sack_b", x + .5, y + .5)
    p.object("boat", 23, 44), p.object("boat", 31, 44), p.object("boat", 45, 44), p.object("well", 20, 24), p.object("notice_board", 31.5, 30.5)
    p.object("mailbox", 19.5, 28.5), p.object("campfire", 11.5, 38.5), p.object("bench", 9.5, 38.5), p.object("campfire", 39.5, 34.5)
    p.object("weapon_rack", 45, 25), p.object("training_dummy", 44.5, 27.5), p.object("training_dummy", 42.5, 29.5), p.object("anvil", 36.5, 18.5)
    for x, flag in ((19.5, "flag_castile"), (22.5, "flag_portugal"), (30.5, "flag_aragon")):
        p.object(flag, x, 38.5)
    for x, y in ((5, 13), (6.5, 17), (10, 16.5), (11.5, 15)):
        p.object("gravestone_cross", x + .5, y + .5)
    p.scatter(["reeds", "bush"], 12, 8, 8, 43, 13, {"farmland"}, 1.6, 1)
    return settle(p, {"grass"}, 9, GOODS + ["bench"], "lamp_post", ["tree_oak", "tree_oak", "bush"])


def dwarf():
    """The mouth of the mine: three galleries in the rock, carts full of ore on their way down and the furnaces."""
    p = Plan("Valle de los Fundidores", 50, 46, STYLES["dwarf"])
    p.polygon("grass_dry", [(3, 8), (46, 6), (48, 24), (44, 38), (30, 44), (8, 43), (2, 34)])
    p.polygon("wall_cave", [(1, 3), (12, 1), (30, 2), (47, 1), (48, 12), (41, 14), (36, 11), (28, 12), (22, 10), (14, 13), (5, 11)])
    p.path("{road}", [(32, 24), (32, 8)], 4), p.path("{road}", [(32, 16), (17, 17), (17, 8)], 4), p.path("{road}", [(32, 16), (43, 17), (43, 9)], 3)
    p.path("{road}", [(32, 25), (22, 34), (22, 45)], 4), p.path("{road}", [(0, 28), (14, 27), (32, 25)], 4), p.disc("{plaza}", 32, 24, 8, 5.5)
    for x, y in ((17, 7), (32, 6), (43, 8)):
        p.rect("cave", x - 1, y, x + 2, y + 5), p.object("torch", x - 1.5, y + 7.5), p.object("torch", x + 3.5, y + 7.5)
    marks(p, plaza=(32, 24), gate_1=(2, 27), gate_2=(22, 43), flight=(37, 28), guard_1=(5, 30), guard_2=(25, 40), class_1=(41, 24), quest_1=(27, 26),
          quest_4=(33, 11), quest_5=(17, 12), graveyard=(8, 38))
    p.build("build_{race}_inn", 16, 25, "inn"), p.build("build_{race}_shop", 41, 34, "vendor_1"), p.build("build_{race}_workshop", 25, 21, "vendor_2", dx=-1)
    p.build("build_{race}_house_large", 31, 35, "quest_2"), p.build("build_{race}_house_small", 9, 20, "quest_3")
    for x, y in ((35, 14), (21, 14), (39, 19), (30, 20)):
        p.object("cart", x, y)
    p.object("smelter", 23, 16), p.object("smelter", 26, 16), p.object("forge", 38, 23), p.object("anvil", 28.5, 22.5), p.object("anvil", 40.5, 21.5)
    for x, y in ((29, 13), (36.5, 13), (20.5, 11.5), (13, 14), (47, 15), (6, 13), (38.5, 15.5), (25, 13)):
        p.object("rock_large" if x % 2 else "rock_small", x + .5, y + .5)
    p.object("notice_board", 37.5, 21.5), p.object("mailbox", 21.5, 26.5), p.object("weapon_rack", 45, 23), p.object("training_dummy", 44.5, 26.5)
    for x, y in ((6, 36), (10.5, 36), (5.5, 40), (11, 40), (8, 41)):
        p.object("gravestone_round", x + .5, y + .5)
    p.object("banner_{side}", 19.5, 41.5), p.object("banner_{side}", 4.5, 24.5)
    return settle(p, {"grass_dry"}, 9, GOODS + ["rock_small"], "torch", ["tree_pine", "tree_pine", "rock_small", "bush"])


def elf():
    """The clearing of the First Mist: birches instead of walls, a spring and the ring of stones where they crossed."""
    p = Plan("Bosques de la Primera Niebla", 48, 48, STYLES["elf"])
    p.disc("grass", 24, 24, 24, 24), p.disc("moss", 24, 24, 15, 14)
    p.path("{road}", [(24, 27), (24, 14), (21, 0)], 3), p.path("{road}", [(24, 27), (36, 25), (47, 22)], 3), p.path("{road}", [(24, 27), (12, 30), (13, 39)], 3)
    p.path("{road}", [(24, 27), (30, 36), (38, 38)], 3), p.disc("{plaza}", 24, 27, 6, 5)
    p.disc("{plaza}", 37, 12, 6, 5.5), p.disc("grass", 37, 12, 4, 3.6), p.path("{road}", [(24, 15), (37, 12)], 3)
    for a in range(0, 360, 45):
        x, y = around(37, 12, 6.6, a, 6)
        if a not in (135, 180):
            p.rect("{wall}", x, y, x + 1, y + 1)
    p.disc("water_shallow", 11, 17, 5, 4)
    marks(p, plaza=(24, 27), gate_1=(21, 1), gate_2=(45, 21), flight=(34, 28), guard_1=(25, 3), guard_2=(42, 25), class_1=(26, 38), quest_1=(20, 24),
          quest_4=(37, 13), quest_5=(16, 19), graveyard=(7, 35))
    p.build("build_{race}_inn", 13, 28, "inn"), p.build("build_{race}_shop", 38, 35, "vendor_1"), p.build("build_{race}_workshop", 31, 23, "vendor_2")
    p.build("build_{race}_temple", 16, 11, "quest_2", dx=2), p.build("build_{race}_house_large", 14, 43, "quest_3")
    p.object("shrine_{side}", 37, 10), p.object("bench", 13.5, 22.5), p.object("bench", 8.5, 22.5), p.object("notice_board", 28.5, 24.5), p.object("mailbox", 18.5, 28.5)
    p.object("training_dummy", 29.5, 40.5), p.object("training_dummy", 23.5, 40.5), p.object("weapon_rack", 21, 39), p.object("loom", 36, 23)
    for x, y in ((4, 32), (9, 33.5), (4.5, 36), (9, 38)):
        p.object("grave_barrow", x + .5, y + .5)
    for a in range(0, 360, 11):  # the wood closes the clearing, except at the roads
        x, y = 24 + 21.6 * math.cos(math.radians(a)), 24 + 21.4 * math.sin(math.radians(a))
        if 1 < x < 46 and 1 < y < 46 and p.clear(x, y, 1.2, 3) and p.grid[int(y)][int(x)] == "grass" and p.grid[int(y)][int(x) + 1] == "grass":
            p.object("tree_birch", round(x, 1), round(y, 1))
    p.scatter(["reeds", "bush"], 7, 5, 11, 18, 23, {"moss", "grass"}, 1.5, 1)
    return settle(p, {"grass", "moss"}, 8, ["barrel", "sack_a", "bench", "bush"], "lamp_post", ["tree_birch", "tree_birch", "bush"], stalls=1)


def gnome():
    """The workshops: every yard with its chimney, and the automaton that draws coasts at night."""
    p = Plan("Talleres de Alambique", 50, 44, STYLES["gnome"])
    p.polygon("grass_dry", [(6, 4), (44, 2), (48, 8), (48, 38), (40, 42), (8, 40), (2, 32), (2, 10)])
    p.path("{road}", [(18, 22), (49, 20)], 4), p.path("{road}", [(29, 21), (30, 0)], 4), p.path("{road}", [(18, 22), (18, 36), (40, 36), (40, 20)], 3)
    p.path("{road}", [(18, 22), (12, 12), (29, 10)], 3), p.disc("{plaza}", 18, 22, 7, 6)
    for x0, y0, x1, y1 in ((34, 5, 46, 14), (22, 25, 34, 32), (4, 26, 12, 36), (42, 25, 47, 35)):
        p.rect("brass" if x0 != 4 else "dirt", x0, y0, x1, y1)
    p.path("{wall}", [(47, 16), (47, 4), (33, 4)], 1.5), p.path("{wall}", [(3, 24), (3, 37), (12, 40), (26, 41)], 1.5), p.path("{wall}", [(48, 25), (47, 38), (36, 41)], 1.5)
    marks(p, plaza=(18, 22), gate_1=(47, 19), gate_2=(29, 1), flight=(12, 25), guard_1=(44, 22), guard_2=(26, 5), class_1=(25, 17), quest_1=(22, 19),
          quest_4=(28, 29), quest_5=(8, 30), graveyard=(16, 38))
    p.build("build_{race}_inn", 8, 20, "inn"), p.build("build_{race}_shop", 35, 18, "vendor_1"), p.build("build_{race}_workshop", 40, 9, "vendor_2")
    p.build("build_{race}_workshop", 28, 27, "quest_2", dx=4), p.build("build_{race}_house_large", 20, 9, "quest_3")
    for x, y in ((35, 8), (45, 8), (36, 13), (24, 28), (33, 31), (6, 29), (45, 28), (45, 32), (11, 34)):
        p.object("smelter", x, y)
    p.object("workbench", 43, 13), p.object("jeweler_bench", 25, 32), p.object("scribe_desk", 30, 32), p.object("alchemy_table", 10, 28), p.object("workbench", 6, 34)
    p.object("anvil", 38.5, 11.5), p.object("anvil", 44.5, 33.5), p.object("mailbox", 13.5, 20.5), p.object("notice_board", 22.5, 25.5)
    p.object("training_dummy", 27.5, 15.5), p.object("training_dummy", 24.5, 14.5), p.object("banner_{side}", 45.5, 17.5), p.object("banner_{side}", 26.5, 2.5)
    for x, y in ((14, 38), (18.5, 38.5), (20, 38)):
        p.object("gravestone_round", x + .5, y + .5)
    return settle(p, {"grass_dry"}, 10, GOODS + ["bench"], "lamp_post", ["tree_birch", "bush", "bush"])


def orc():
    """The valley of the broken chains: the pens of the old masters thrown down, and a fire in each of them."""
    p = Plan("Valle de las Cadenas Rotas", 52, 46, STYLES["orc"])
    p.polygon("dirt", [(5, 6), (16, 2), (40, 3), (49, 12), (49, 34), (38, 43), (12, 43), (2, 34), (2, 14)])
    p.path("{road}", [(26, 21), (0, 23)], 4), p.path("{road}", [(26, 21), (28, 45)], 4), p.path("{road}", [(26, 21), (40, 13)], 4), p.path("{road}", [(27, 34), (42, 32)], 3)
    p.path("{road}", [(27, 34), (12, 35)], 3), p.disc("{plaza}", 26, 21, 7, 6)
    for x, y, start, end in ((12, 11, 200, 400), (43, 11, 230, 400), (43, 34, 300, 480), (11, 36, 40, 230)):  # broken pens
        p.disc("ash", x, y, 6.5, 5.5), p.disc("{wall}", x, y, 7.6, 6.6, inner=.86, start=start, end=end)
    marks(p, plaza=(26, 21), gate_1=(2, 22), gate_2=(28, 43), flight=(21, 27), guard_1=(5, 25), guard_2=(31, 40), class_1=(38, 21), quest_1=(30, 17),
          quest_4=(15, 11), quest_5=(42, 35), graveyard=(8, 38))
    p.build("build_{race}_inn", 15, 20, "inn"), p.build("build_{race}_shop", 38, 30, "vendor_1"), p.build("build_{race}_workshop", 23, 13, "vendor_2")
    p.build("build_{race}_hall", 32, 10, "quest_2", dx=2), p.build("build_{race}_house_large", 19, 34, "quest_3")
    for x, y in ((12, 10), (42, 11), (43, 37), (35, 25)):
        p.object("campfire", x + .5, y + .5), p.object("bench", x - 1.4, y + .8), p.object("woodpile", x + 2.4, y + .6)
    for x, y in ((9, 8), (15, 9), (45, 8), (40, 7), (46, 36), (40, 37), (13, 40), (6, 35)):
        p.object(("debris_a", "debris_b", "debris_c")[(x + y) % 3], x + .5, y + .5)
    for x, y in ((6, 18), (44, 17), (32, 32)):
        p.build("tent_{side}", x, y)
    p.object("weapon_rack", 42, 21), p.object("weapon_rack", 43, 24), p.object("training_dummy", 39.5, 24.5), p.object("training_dummy", 41.5, 18.5)
    p.object("notice_board", 21.5, 17.5), p.object("mailbox", 20.5, 20.5), p.object("cooking_pot", 32.5, 23.5), p.object("anvil", 26.5, 13.5)
    for x, y in ((4, 20), (25, 41), (32, 42), (19, 16), (34, 18), (37, 13)):
        p.object("banner_{side}", x + .5, y + .5)
    for x, y in ((10, 40), (6, 40), (11, 37)):
        p.object("grave_barrow", x + .5, y + .5)
    return settle(p, {"dirt"}, 9, GOODS + ["debris_a"], "torch", ["tree_dead", "rock_small", "tree_dead", "bush"])


def troll():
    """A pine wood by the sea where an ancestor of stone has begun to walk, very slowly, towards the water."""
    p = Plan("Pinares de Buss", 50, 46, STYLES["troll"])
    p.polygon("grass", [(6, 3), (36, 2), (47, 8), (48, 22), (43, 34), (32, 42), (14, 43), (2, 36), (2, 10)])
    p.path("{road}", [(30, 28), (30, 14), (24, 0)], 4), p.path("{road}", [(30, 28), (16, 26), (0, 28)], 4), p.path("{road}", [(30, 28), (24, 38), (12, 38)], 3)
    p.path("{road}", [(30, 16), (42, 15)], 3), p.disc("{plaza}", 30, 28, 6, 5)
    p.disc("sand", 41, 27, 7, 8)
    # Seen from above: the head, the shoulders and an arm that points at the sea.
    p.disc("wall_cave", 38, 21.5, 2.6, 2.4), p.disc("wall_cave", 39.5, 26, 4.2, 3), p.path("wall_cave", [(41, 27), (44, 31)], 2.2)
    marks(p, plaza=(30, 28), gate_1=(24, 1), gate_2=(2, 27), flight=(33, 34), guard_1=(20, 4), guard_2=(6, 30), class_1=(15, 32), quest_1=(26, 31),
          quest_4=(35, 28), quest_5=(41, 16), graveyard=(8, 38))
    p.build("build_{race}_inn", 18, 24, "inn"), p.build("build_{race}_shop", 23, 36, "vendor_1", dx=1), p.build("build_{race}_workshop", 21, 13, "vendor_2")
    p.build("build_{race}_house_large", 36, 12, "quest_2"), p.build("build_{race}_house_small", 9, 25, "quest_3")
    p.object("shrine_{side}", 44, 24), p.object("campfire", 38.5, 31.5), p.object("rock_large", 34.5, 23.5), p.object("rock_large", 44.5, 33.5), p.object("rock_small", 36.5, 30.5)
    p.object("drying_rack", 12, 21), p.object("tanning_rack", 27, 35), p.object("notice_board", 26.5, 25.5), p.object("mailbox", 23.5, 24.5), p.object("cooking_pot", 13.5, 36.5)
    p.object("training_dummy", 13.5, 34.5), p.object("training_dummy", 18.5, 33.5), p.object("weapon_rack", 11, 33), p.object("cart", 26, 18)
    for x, y in ((25, 15), (26.5, 14), (33, 19), (28, 10)):
        p.object("woodpile", x + .5, y + .5)
    for x, y in ((5, 36), (9, 36), (6, 40), (10, 40)):
        p.object("grave_barrow", x + .5, y + .5)
    p.object("banner_{side}", 21.5, 2.5), p.object("banner_{side}", 4.5, 25.5)
    settle(p, {"grass"}, 9, GOODS, "torch", ["tree_pine", "tree_pine", "tree_pine", "bush"])
    p.scatter(["tree_pine"], 40, 1, 1, 48, 44, {"grass"}, 1.8, 1.8)
    p.thin()
    return p


def goblin():
    """The docks of the First City: more goods than houses, three piers and somebody who sells you a map."""
    p = Plan("Muelles de la Primera Ciudad", 54, 48, STYLES["goblin"])
    p.disc("sand", 27, 34, 27, 14), p.disc("water_shallow", 27, 35, 25, 12), p.disc("water_deep", 27, 36, 22, 9.5)
    p.polygon("dirt", [(5, 6), (24, 2), (46, 4), (51, 12), (51, 25), (3, 25), (2, 12)])
    p.path("{road}", [(1, 24), (52, 24)], 5), p.path("{road}", [(27, 20), (27, 0)], 4), p.path("{road}", [(0, 12), (27, 12), (48, 13)], 3)
    for x, y in ((10, 38), (27, 42), (43, 38)):
        p.rect("deck", x - 2, 24, x + 2, y)
    p.rect("deck", 21, 38, 33, 42), p.rect("deck", 37, 34, 45, 38), p.disc("{plaza}", 27, 20, 7, 5)
    marks(p, plaza=(27, 20), gate_1=(27, 1), gate_2=(1, 11), flight=(33, 21), guard_1=(24, 4), guard_2=(4, 14), class_1=(46, 16), quest_1=(23, 22),
          quest_4=(27, 38), quest_5=(42, 35), graveyard=(6, 19))
    p.build("build_{race}_inn", 15, 20, "inn"), p.build("build_{race}_shop", 38, 20, "vendor_1"), p.build("build_{race}_shop", 20, 9, "vendor_2")
    p.build("build_{race}_house_large", 36, 10, "quest_2"), p.build("build_{race}_tower", 45, 10, "quest_3", dx=-1)
    for x, y in ((8, 28), (11, 33), (25, 28), (29, 33), (24, 41), (31, 41), (41, 28), (44, 33), (39, 37), (9, 37)):
        p.object("crate_a", x + .5, y + .5), p.object("crate_b", x + 1.4, y + .9), p.object("barrel" if x % 2 else "sack_a", x + .6, y + 1.5)
    for x, y in ((14, 33), (20, 33), (34, 34), (17, 38), (35, 42)):
        p.object("boat", x, y)
    p.object("stall_red", 20.5, 26), p.object("stall_green", 34.5, 26), p.object("stall_blue", 47.5, 26), p.build("build_{race}_house_small", 43, 21), p.object("cart", 23, 15), p.object("cart", 31, 14)
    p.object("notice_board", 31.5, 17.5), p.object("mailbox", 20.5, 20.5), p.object("scribe_desk", 40, 13), p.object("table", 11, 14)
    p.object("training_dummy", 48.5, 18.5), p.object("training_dummy", 49.5, 15.5), p.object("banner_{side}", 30.5, 3.5), p.object("banner_{side}", 2.5, 8.5)
    for x, y in ((4, 17), (8, 17), (4, 21)):
        p.object("gravestone_old", x + .5, y + .5)
    return settle(p, {"dirt"}, 9, GOODS + ["chest_closed"], "lamp_post", ["bush", "tree_oak", "crate_a", "barrel"], stalls=3)


def undead():
    """The graveyards by the wrecks: nobody remembers their name, so the stones are blank."""
    p = Plan("Cementerios de Último Puerto", 50, 46, STYLES["undead"])
    p.polygon("moss", [(5, 4), (34, 2), (46, 8), (47, 24), (40, 36), (26, 43), (8, 42), (2, 32), (2, 10)])
    p.disc("sand", 40, 34, 10, 9), p.disc("sand", 30, 40, 12, 5)
    p.path("{road}", [(28, 26), (26, 0)], 4), p.path("{road}", [(28, 26), (0, 24)], 4), p.path("{road}", [(28, 26), (38, 34)], 3), p.path("{road}", [(27, 13), (42, 14)], 3)
    p.disc("{plaza}", 28, 26, 6, 5)
    p.rect("grass_dry", 5, 6, 20, 14), p.path("{road}", [(13, 6), (13, 23)], 3)
    marks(p, plaza=(28, 26), gate_1=(26, 1), gate_2=(1, 23), flight=(23, 29), guard_1=(23, 4), guard_2=(5, 26), class_1=(12, 32), quest_1=(24, 22),
          quest_4=(37, 32), quest_5=(29, 37), graveyard=(13, 12))
    p.build("build_{race}_inn", 36, 22, "inn"), p.build("build_{race}_shop", 18, 21, "vendor_1"), p.build("build_{race}_workshop", 34, 11, "vendor_2")
    p.build("build_{race}_temple", 20, 37, "quest_2"), p.build("build_{race}_house_small", 43, 12, "quest_3")
    for y in (7, 9.6, 12.2):
        for i, x in enumerate((6, 8.5, 10.6, 16, 18.2)):
            p.object(("gravestone_old", "gravestone_cross", "grave_cross", "gravestone_round", "grave_barrow")[(i + int(y)) % 5], x + .5, y + .8)
    for x in list(range(5, 11)) + list(range(16, 21)):
        p.object("fence_h", x + .5, 14.6), p.object("fence_h", x + .5, 5.4)
    p.object("shipwreck", 42, 31), p.object("shipwreck", 34, 40), p.object("boat", 43, 37), p.object("shrine_{side}", 28, 17)
    for x, y in ((39, 35), (32, 36), (44, 32), (37, 40), (28, 41), (45, 34)):
        p.object(("debris_b", "debris_c", "barrel")[(x + y) % 3], x + .5, y + .5)
    p.object("notice_board", 32.5, 23.5), p.object("mailbox", 31.5, 21.5), p.object("bench", 25.5, 30.5), p.object("cart", 9, 21)
    p.object("training_dummy", 10.5, 34.5), p.object("training_dummy", 14.5, 34.5), p.object("weapon_rack", 9, 32), p.object("torch", 11.5, 15.5), p.object("torch", 15.5, 15.5)
    p.object("banner_{side}", 29.5, 3.5), p.object("banner_{side}", 3.5, 20.5)
    return settle(p, {"moss"}, 9, ["barrel", "crate_a", "sack_b", "debris_a", "woodpile"], "torch", ["tree_dead", "tree_dead", "bush"])


MARKS = (["plaza", "inn", "mailbox", "vendor_1", "vendor_2", "class_1", "flight", "guard_1", "guard_2", "gate_1", "gate_2", "graveyard"]
         + [f"quest_{i}" for i in range(1, 6)])
STARTS = {f.__name__: f for f in (human, dwarf, elf, gnome, orc, troll, goblin, undead)}
