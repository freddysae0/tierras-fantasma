"""Generator for the ground decals (catalog section 1.3, terrain.decal_*).

    python tools/art/gen_decals.py      # rewrites art/sprites/terrain/decal/*.sprite

Decals are the small details of the ground (tufts, flowers, pebbles, shells,
cracks). They are not baked into the terrain textures: the world scatters
them with the seed at free positions, not aligned to the tile grid, so the
same flower never appears at the same spot of every tile. Each one is 16 x 16
with a transparent background and is drawn here from small text patterns.
"""

from __future__ import annotations

from canvas import Canvas
from sprite import REPO, from_pixels

OUT = REPO / "art" / "sprites" / "terrain" / "decal"

# Each decal: (text pattern, colors). The pattern is centred on a 16 x 16 canvas.
GRASS = {"h": "grass.4", "l": "grass.3", "d": "grass.1", "m": "grass.2"}
DECALS: dict[str, list[tuple[list[str], dict[str, str]]]] = {
    "grass": [
        (["l...l...", ".l.l..l.", "..d..l.l", ".....d.."], GRASS),                      # double tuft
        ([".h.h.", "hlhlh", ".ldl.", "..d.."], GRASS),                                   # clover
        (["h..h..h", ".l.l.l.", "l.ldl.l", ".d.d.d."], GRASS),                           # tall tuft
        ([".w.....", "wyw..w.", ".w..wyw", ".l...w.", ".d...l.", ".....d."],
         {"w": "bloom_white.2", "y": "bloom_yellow.2", "l": "grass.3", "d": "grass.1"}),  # white flowers
        ([".y...", "yoy..", ".y.y.", ".l.yo", ".d.l.", "...d."],
         {"y": "bloom_yellow.2", "o": "bloom_yellow.1", "l": "grass.3", "d": "grass.1"}),  # yellow flowers
        ([".b...b.", "bab.bab", ".b...b.", ".l...l.", ".d...d."],
         {"b": "bloom_blue.2", "a": "bloom_blue.3", "l": "grass.3", "d": "grass.1"}),     # blue flowers
        ([".hb.", "hbbs", ".sd."], {"h": "rock.4", "b": "rock.3", "s": "rock.2", "d": "grass.1"}),  # stone in the grass
        ([".rr.", "rwrr", "rrrr", ".ss.", ".dd."],
         {"r": "flower.2", "w": "bloom_white.3", "s": "bloom_white.1", "d": "grass.1"}),  # mushroom
    ],
    "dirt": [
        (["hb.", "bbs", ".ss"], {"h": "rock.4", "b": "rock.3", "s": "dirt.2"}),          # pebble
        (["hb..hb.", "bbs.bbs", ".ss..ss", "..hb...", "..bbs..", "...ss.."],
         {"h": "rock.4", "b": "rock.3", "s": "dirt.2"}),                                 # pebbles
        ([".hhb..", "hbbbbs", "bbbbss", ".ssss."], {"h": "rock.4", "b": "rock.3", "s": "rock.2"}),  # stone
        (["d.....", ".d..d.", "..dd..", "..d.d.", ".d...d"], {"d": "dirt.1"}),            # crack
        (["..ww..", ".wbbw.", "wbbbbw", ".wbbw."], {"w": "dirt.2", "b": "water.2"}),       # puddle
        (["r.....", ".rr...", "...rrr", "..r..."], {"r": "wood.2"}),                      # root
    ],
    "sand": [
        ([".ww.", "wbbw", ".ss."], {"w": "bloom_white.2", "b": "flower.4", "s": "sand.1"}),  # shell
        (["..o..", ".ooo.", "ooooo", ".o.o."], {"o": "flower.3"}),                         # starfish
        (["g..g.", ".gg.g", "g.gg.", ".g..."], {"g": "leaf.1"}),                           # seaweed
        (["hb.", "bbs", ".ss"], {"h": "rock.4", "b": "rock.3", "s": "sand.1"}),           # pebble
        (["ww...", ".s.ww", "....s"], {"w": "bloom_white.3", "s": "sand.1"}),             # bits of shell
    ],
    "rock": [
        ([".mm..", "mmlm.", ".mmmm", "..mm."], {"m": "grass.1", "l": "grass.2"}),          # moss
        ([".yy.", "yyoy", ".oo."], {"y": "bloom_yellow.1", "o": "bloom_yellow.0"}),        # lichen
        (["h....", "dh...", ".dhh.", "..ddh", "....d"], {"h": "rock.4", "d": "rock.1"}),   # crack
        (["hb.hb", "bbsbb", ".ss.s"], {"h": "rock.5", "b": "rock.4", "s": "rock.2"}),     # gravel
    ],
    "snow": [
        (["f..f..", ".....f", "f..f..", "....f."], {"f": "snow.2"}),                       # footprints
        (["hhh", "bbb", ".b.", ".b.", ".s."], {"h": "ice.5", "b": "ice.4", "s": "ice.2"}),  # icicle shard
        (["w..", ".ww", "..w", ".w."], {"w": "wood.1"}),                                  # twig
        ([".hh.", "hsss"], {"h": "snow.5", "s": "snow.2"}),                              # lump
    ],
    "swamp": [
        (["g.g", "g.g", "gdg", ".d."], {"g": "swamp.4", "d": "swamp.1"}),                # small reeds
        (["o..", "..o", ".o."], {"o": "swamp.5"}),                                       # bubbles
        ([".ll.", "llll", ".dd."], {"l": "swamp.3", "d": "swamp.1"}),                     # leaf
        (["mm.m", ".mmm", "..m."], {"m": "mud.3"}),                                      # mud clot
    ],
    "ash": [
        (["e.", ".r", "e."], {"e": "lava.4", "r": "lava.3"}),                            # embers
        ([".hb.", "hbbs", ".ss."], {"h": "ash.5", "b": "ash.4", "s": "ash.1"}),          # pumice
        (["d...", ".dr.", "..d.", "...d"], {"d": "ash.0", "r": "lava.2"}),                # smoking crack
        (["a.a", ".a.", "a.a"], {"a": "ash.4"}),                                          # ash flakes
    ],
    "breach": [
        ([".h.", "hfb", ".b.", ".s."], {"h": "veil.5", "f": "veil.4", "b": "veil.2", "s": "dirt.0"}),   # shard
        (["..h..", ".hfb.", "hffbb", ".bbs.", "..s.."], {"h": "veil.5", "f": "veil.4", "b": "veil.2", "s": "dirt.0"}),  # crystal
        (["a.a..", ".a.a.", "a..a.", ".a..a"], {"a": "rock.2"}),                           # ash
    ],
}


def main() -> None:
    written = 0
    for group, decals in DECALS.items():
        for index, (pattern, colors) in enumerate(decals):
            c = Canvas(16, 16)
            x = (16 - max(len(r) for r in pattern)) // 2
            y = (16 - len(pattern)) // 2
            c.stamp(x, y, pattern, colors)
            sprite = from_pixels(f"terrain.decal_{group}@{index}", "object", [c.rows()], ["ground-decal"])
            sprite.save(OUT / f"{group}@{index}.sprite")
            written += 1
    print(f"{written} decals written to {OUT.relative_to(REPO).as_posix()}")


if __name__ == "__main__":
    main()
