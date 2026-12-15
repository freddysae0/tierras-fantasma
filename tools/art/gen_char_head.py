"""Character pieces that follow the head (catalog section 7).

    python tools/art/gen_char_head.py   # rewrites art/sprites/char/<piece>.sprite

Dwarf beards, gnome ears and nose, goblin ears, troll and orc tusks, troll
hair, the undead head and the plague marks. Each one is a universal LPC sheet
(832 x 1344, all six animations, see gen_char_lib.py); skin is painted with the LPC light-skin
colors (char_skin_lpc) so the palette-swap shader gives it the race's color.

All glyph coordinates are in the 64 x 64 cell. Reference points of the LPC
human head (bob 0): front, x 21-42 and y 15-35, eyes at y 29-31 (x 26-29 and
34-37), chin at y 35; left-facing, x 23-41, face edge at x 24, eye at x 29-32,
ear at x 35-38. The LPC orc head sits lower and wider (y 17-37).
"""

from __future__ import annotations

import math

from gen_char_dwarf import drop
from gen_char_lib import BACK, FRONT, LEFT, Glyph, Sheet, merge, near_arm, resolve, shift, sym
from sprite import REPO, from_pixels

OUT = REPO / "art" / "sprites" / "char"

INK = "char_ink.0"
SKIN = "char_skin_lpc"
SKIN_OUT = "char_skin_lpc.0"
SKIN_COLORS = {"o": SKIN_OUT, "1": "char_skin_lpc.1", "2": "char_skin_lpc.2", "3": "char_skin_lpc.3",
               "4": "char_skin_lpc.4", "5": "char_skin_lpc_glint.0"}


def save(sprite_id: str, sheet: Sheet, name: str) -> None:
    from_pixels(sprite_id, "character", [sheet.rows()]).save(OUT / f"{name}.sprite")


# ---------------------------------------------------------------- dwarf beards

# Beards and troll hair are painted in the LPC hair base colors (the "orange"
# hair of the generator): the client swaps them for the player's hair color,
# the same way it recolors the LPC hair styles.
HAIR = "char_hair_lpc"
HAIR_OUTLINE = "char_hair_lpc.0"

BEARD_FRONT_TOP = [
    "##.........",
    "###........",
    "###........",
    "###........",
    "####.......",
    ".####...###",
    ".##########",
    "..#########",
]
BEARD_FRONT_LOW = {
    "short": [
        "..#######oo",
        "...########",
        "....#######",
        ".....######",
        "......#####",
        "........###",
    ],
    "long": [
        "..#######oo",
        "...########",
        "...########",
        "....#######",
        "....#######",
        ".....######",
        ".....######",
        "......#####",
        "......#####",
        ".......####",
        "........###",
        ".........##",
        "..........#",
    ],
    "forked": [
        "..#######oo",
        "...########",
        "...########",
        "....#######",
        "....#######",
        ".....######",
        ".....######",
        "......#####",
        "......####.",
        "......####.",
        ".......###.",
        ".......##..",
        "........#..",
    ],
    "braided": [
        "..#######oo",
        "...########",
        "....#######",
        ".....######",
        "......#####",
        "........###",
],
}

BEARD_SIDE_TOP = [
    "...........####",
    "...........####",
    "...........####",
    "...........####",
    "..........#####",
    ".#####....#####",
    "##############.",
    "#############..",
]
BEARD_SIDE_LOW = {
    "short": [
        "#oo#######...",
        "##########...",
        ".########....",
        "..######.....",
        "...####......",
    ],
    "long": [
        "#oo#######...",
        "##########...",
        ".#########...",
        ".########....",
        ".########....",
        "..#######....",
        "..######.....",
        "..######.....",
        "...#####.....",
        "...####......",
        "....###......",
        "....##.......",
        ".....#.......",
    ],
    "forked": [
        "#oo#######...",
        "##########...",
        ".#########...",
        ".########....",
        ".########....",
        "..#######....",
        "..######.....",
        "..##.###.....",
        "..##..##.....",
        "..##...#.....",
        "...#.........",
    ],
    "braided": [
        "#oo#######...",
        "##########...",
        ".########....",
        "..######.....",
        "..#####......",
        "...##........",
],
}

BEARD_BACK = Glyph(20, 28, [
    ".##..................##.",
    ".##..................##.",
    "###..................###",
    "###..................###",
    ".##..................##.",
])

BEARD_COLORS = {"g": "char_gold.3", "G": "char_gold.4", "k": "char_gold.1",
                "a": "char_hair_lpc.2", "b": "char_hair_lpc.3", "c": "char_hair_lpc.4", "o": "char_hair_lpc.0"}

# The braid hangs under the beard: twisted strands, a gold ring and a tuft.
BRAID = [
    "occo",
    "obco",
    "obbo",
    "oaao",
    "occo",
    "oGGo",
    "okko",
    "occo",
    "obco",
    "obbo",
    "oaao",
    ".oo.",
]
BRAID_FRONT = Glyph(30, 40, BRAID)
BRAID_SIDE = Glyph(24, 37, BRAID)


def beard(style: str) -> Sheet:
    front = sym(21, 26, BEARD_FRONT_TOP + BEARD_FRONT_LOW[style])
    side = Glyph(22, 26, BEARD_SIDE_TOP + BEARD_SIDE_LOW[style])
    back = BEARD_BACK
    if style == "short":
        back = Glyph(20, 28, BEARD_BACK.rows[:4])
    by_dir = {}
    for row, glyph in ((FRONT, front), (LEFT, side), (BACK, back)):
        pixels = glyph.pixels()
        if style == "braided" and row != BACK:
            pixels.update((BRAID_FRONT if row == FRONT else BRAID_SIDE).pixels())
        by_dir[row] = resolve(pixels, HAIR, HAIR_OUTLINE, BEARD_COLORS, style="hair", levels=(2, 3, 4, 5))
    return Sheet().head_piece(by_dir, hide_lying=True, drop=drop)


# ---------------------------------------------------------------- gnome

GNOME_EAR_FRONT = Glyph(13, 20, [
    "oo.......",
    "o4oo.....",
    "o433oo...",
    ".o4323oo.",
    ".o43223oo",
    ".o432223o",
    "..o43223o",
    "..o4323o.",
    "...o433o.",
    "....oo3o.",
    "......oo.",
])
GNOME_EAR_BACK = Glyph(13, 20, [
    "oo.......",
    "o4oo.....",
    "o443oo...",
    ".o4433oo.",
    ".o44333oo",
    ".o443333o",
    "..o44333o",
    "..o4433o.",
    "...o443o.",
    "....oo3o.",
    "......oo.",
])
GNOME_EAR_SIDE = Glyph(33, 18, [
    "..........oo",
    "........oo4o",
    "......oo443o",
    ".....o44323o",
    "....o443223o",
    "...o4432223o",
    "..o44322223o",
    "..o4322223o.",
    "..o432223o..",
    "..o43223o...",
    "..o4323o....",
    "...o33o.....",
    "....oo......",
])

GNOME_NOSE_FRONT = Glyph(29, 30, [
    "..44..",
    ".4554.",
    "344443",
    "234432",
    "123321",
    ".1111.",
])
GNOME_NOSE_SIDE = Glyph(20, 28, [
    "...oo.",
    "..o44o",
    ".o4543",
    "o44433",
    "o43332",
    "o33222",
    ".oo2o.",
])


def mirrored_pair(glyph: Glyph) -> dict:
    return merge(glyph, glyph.mirrored())


def gnome_ears() -> Sheet:
    by_dir = {
        FRONT: resolve(mirrored_pair(GNOME_EAR_FRONT), SKIN, SKIN_OUT, SKIN_COLORS),
        BACK: resolve(mirrored_pair(GNOME_EAR_BACK), SKIN, SKIN_OUT, SKIN_COLORS),
        LEFT: resolve(GNOME_EAR_SIDE.pixels(), SKIN, SKIN_OUT, SKIN_COLORS),
    }
    return Sheet().head_piece(by_dir)


def gnome_nose() -> Sheet:
    by_dir = {
        FRONT: resolve(GNOME_NOSE_FRONT.pixels(), SKIN, SKIN_OUT, SKIN_COLORS, clean_all=True),
        BACK: {},
        LEFT: resolve(GNOME_NOSE_SIDE.pixels(), SKIN, SKIN_OUT, SKIN_COLORS),
    }
    return Sheet().head_piece(by_dir)


# ---------------------------------------------------------------- goblin ears

GOBLIN_EAR_FRONT = Glyph(8, 21, [
    "###...........",
    "######........",
    ".#########....",
    "..###2222####.",
    "..###22222####",
    "...##########.",
    ".....#######..",
    ".........###..",
])
GOBLIN_EAR_SIDE = Glyph(34, 21, [
    "............###",
    ".........######",
    "......########.",
    "...#####222##..",
    ".####22222##...",
    "####2222###....",
    "#########......",
    ".######........",
    "..###..........",
])


def fit(by_dir: dict, moves: dict) -> dict:
    """Move each direction's drawing (dx, dy) to fit a head of another shape."""
    return {row: shift(pixels, *moves.get(row, (0, 0))) for row, pixels in by_dir.items()}


# The LPC goblin head already has pointed ears: ours are longer and sit over them.
GOBLIN_FIT = {FRONT: (-1, 0), BACK: (-1, 0), LEFT: (5, 0)}


def goblin_ears() -> Sheet:
    by_dir = {
        FRONT: resolve(mirrored_pair(GOBLIN_EAR_FRONT), SKIN, SKIN_OUT, SKIN_COLORS, levels=(2, 3, 4, 4)),
        BACK: resolve(mirrored_pair(Glyph(8, 21, [r.replace("2", "#") for r in GOBLIN_EAR_FRONT.rows])),
                      SKIN, SKIN_OUT, SKIN_COLORS, levels=(2, 3, 4, 4)),
        LEFT: resolve(GOBLIN_EAR_SIDE.pixels(), SKIN, SKIN_OUT, SKIN_COLORS, levels=(2, 3, 4, 4)),
    }
    for row in (FRONT, BACK):  # each ear moves outward on its own side
        dx, dy = GOBLIN_FIT[row]
        by_dir[row] = {(x + (dx if x < 32 else -dx), y + dy): n for (x, y), n in by_dir[row].items()}
    by_dir[LEFT] = shift(by_dir[LEFT], *GOBLIN_FIT[LEFT])
    return Sheet().head_piece(by_dir, template="goblin")


# ---------------------------------------------------------------- tusks

BONE = {"o": INK, "a": "char_bone.1", "b": "char_bone.2", "c": "char_bone.3", "d": "char_bone.4"}

# Troll: long thin tusks that curve up and out from the lower jaw (human head).
TROLL_TUSK_FRONT = Glyph(24, 28, [
    "oo....",
    "odo...",
    "oddo..",
    ".occo.",
    "..occo",
    "..obbo",
    "...oo.",
])
TROLL_TUSK_SIDE = Glyph(21, 27, [
    "oo...",
    "odo..",
    "oddo.",
    ".occo",
    ".obbo",
    "..oo.",
])

# Orc: big, thick lower tusks on the LPC orc head (mouth at y 33).
ORC_TUSK_FRONT = Glyph(23, 27, [
    ".oo...",
    "odco..",
    "odcbo.",
    "ocdbo.",
    ".ocbbo",
    ".ocbao",
    "..obao",
    "...oo.",
])
ORC_TUSK_SIDE = Glyph(21, 28, [
    ".oo...",
    "odco..",
    "odcbo.",
    ".ocbbo",
    ".ocbao",
    "..obao",
    "...oo.",
])


# The LPC troll head is wider and lower than the human one, with a snout:
# the tusks rise from the corners of its lower jaw.
TROLL_TUSK_FIT = {FRONT: (-2, 1), LEFT: (0, 4)}


def tusks(front: Glyph, side: Glyph, template: str, moves: dict | None = None) -> Sheet:
    by_dir = {
        FRONT: resolve(mirrored_pair(front), "char_bone", INK, BONE),
        BACK: {},
        LEFT: resolve(side.pixels(), "char_bone", INK, BONE),
    }
    if moves:
        # each tusk moves outward on its own side
        front_px = {}
        for (x, y), n in by_dir[FRONT].items():
            dx, dy = moves[FRONT]
            front_px[(x + (dx if x < 32 else -dx), y + dy)] = n
        by_dir[FRONT] = front_px
        by_dir[LEFT] = shift(by_dir[LEFT], *moves[LEFT])
    return Sheet().head_piece(by_dir, template=template)


# ---------------------------------------------------------------- undead head

# A whole head (it replaces the LPC head: the LPC zombie head can't be used,
# its licence is CC-BY-SA/GPL only). Skin in the LPC skin colors, so the swap
# shader paints it with char_skin_undead; sunken sockets with a dim glow, a
# rotten nose and bare teeth.
UNDEAD = dict(SKIN_COLORS, e="char_ink.0", g="char_gold.4", t="char_bone.2", T="char_bone.3",
              p="char_plague.2", s="char_plague.1")

UNDEAD_FRONT_TOP = [
    ".......oooo",
    ".....oo4444",
    "....o444444",
    "...o4444444",
    "...o3444444",
    "..o34444444",
    "..o34444444",
    "..o33444444",
    "..o23444444",
    "..o23344444",
    ".o223333333",
    "o3222oooo33",
    "o321oeeee33",
    "o321oegee32",
    "o321oeeee22",
    ".o21ooooo22",
]
UNDEAD_FRONT_LOW = {
    "male": [
        "..o1122221e",
        "...o1122211",
        "...o1oooooo",
        "...o1TTttTT",
        "....ooooooo",
    ],
    "female": [
        "..o11222221",
        "...o1122221",
        "....o112222",
        "....o1ooopp",
        ".....oooooo",
    ],
}
UNDEAD_BACK = [
    ".......oooo",
    ".....oo4444",
    "....o444444",
    "...o4444444",
    "...o3444444",
    "..o34444444",
    "..o33444444",
    "..o33444444",
    "..o23344444",
    "..o22334444",
    ".o222333333",
    "o3222233333",
    "o3122223333",
    "o3112222222",
    "o2112222222",
    ".o211222222",
    "..o11122222",
    "...o1111111",
    "....o111111",
    ".....oooooo",
]
UNDEAD_SIDE_TOP = [
    "......ooooooo......",
    "....oo4444444oo....",
    "...o44444444444o...",
    "..o4444444444444o..",
    "..o44444444444434o.",
    ".o444444444444433o.",
    ".o344444444444333o.",
    "o3344444444443323o.",
    "o3334444444433223o.",
    "o2233444444332223o.",
    "o2223333333332223o.",
    "o2222ooooo3333223o.",
    "o222oeeeee3333223o.",
    "o222oegeee3332223o.",
    "o122oeeeee3322222o.",
    ".o12ooooo332222221o",
]
UNDEAD_SIDE_LOW = {
    "male": [
        "oe11222222222221o..",
        ".o112222222221oo...",
        "..oTTtto11111o.....",
        "..oooooo1111o......",
        "........oooo.......",
    ],
    "female": [
        "oe11222222222221o..",
        ".o112222222221oo...",
        "..opp1111111o......",
        "...ooo11111o.......",
        "......oooo.........",
    ],
}
UNDEAD_EAR_SIDE = Glyph(35, 26, ["oo..", "o32o", "o21o", "o21o", "o11o", ".oo."])
UNDEAD_EAR_FRONT = Glyph(20, 26, ["oo", "32", "21", "oo"])

# Details that break the symmetry: a torn cheek with the teeth showing
# (male), stitches across the scalp, a scar on the back of the head.
UNDEAD_EXTRA = {
    "male": {
        FRONT: [Glyph(35, 31, ["oeeo", "eTTe", "oeeo"]), Glyph(26, 18, ["s.s.s", "sssss", "s.s.s"])],
        LEFT: [Glyph(28, 18, ["s.s.s", "sssss", "s.s.s"]), Glyph(30, 31, ["oeeo", "eTTe"])],
        BACK: [Glyph(30, 20, ["s.s", "sss", "s.s", "sss", "s.s"])],
    },
    "female": {
        FRONT: [Glyph(34, 18, ["s.s", "sss", "s.s"]), Glyph(25, 33, ["s", "s"])],
        LEFT: [Glyph(31, 18, ["s.s", "sss", "s.s"])],
        BACK: [Glyph(33, 22, ["s.s.s", "sssss", "s.s.s"])],
    },
}


def undead_head(sex: str) -> Sheet:
    front = sym(21, 15, UNDEAD_FRONT_TOP + UNDEAD_FRONT_LOW[sex]).pixels()
    front.update(merge(UNDEAD_EAR_FRONT, UNDEAD_EAR_FRONT.mirrored()))
    back = sym(21, 15, UNDEAD_BACK).pixels()
    back.update(merge(UNDEAD_EAR_FRONT, UNDEAD_EAR_FRONT.mirrored()))
    side = Glyph(23, 15, UNDEAD_SIDE_TOP + UNDEAD_SIDE_LOW[sex]).pixels()
    side.update(UNDEAD_EAR_SIDE.pixels())
    by_dir = {}
    for row, pixels in ((FRONT, front), (BACK, back), (LEFT, side)):
        for glyph in UNDEAD_EXTRA[sex][row]:
            pixels.update(glyph.pixels())
        by_dir[row] = resolve(pixels, SKIN, SKIN_OUT, UNDEAD)
    return Sheet().head_piece(by_dir, template="female" if sex == "female" else "male")


# ---------------------------------------------------------------- troll hair


TROLL_HAIR = {
    # A tall crest from the forehead to the nape, in spikes.
    "crest": {
        FRONT: Glyph(28, 4, [
            "..#..#..",
            ".##.###.",
            ".######.",
            "########",
            ".######.",
            ".######.",
            ".######.",
            ".######.",
            ".######.",
            ".######.",
            ".######.",
            "..####..",
            "..####..",
        ]),
        BACK: Glyph(28, 4, [
            "..#..#..",
            ".##.###.",
            ".######.",
            "########",
            ".######.",
            ".######.",
            ".######.",
            ".######.",
            ".######.",
            ".######.",
            ".######.",
            ".######.",
            ".######.",
            ".######.",
            ".######.",
            ".######.",
            ".######.",
            ".######.",
            ".######.",
            "..####..",
            "..####..",
            "..####..",
            "..####..",
            "...##...",
        ]),
    },
    # A long mane: a cap on the skull, locks framing the face, a mass down the back.
    "mane": {
        FRONT: sym(18, 12, [
            "......#####",
            "....#######",
            "...########",
            "..#########",
            ".##########",
            ".##########",
            "###########",
            "#####.#..#.",
            "####.......",
            "####.......",
            "####.......",
            "####.......",
            "####.......",
            "####.......",
            "####.......",
            "#####......",
            "#####......",
            "#####......",
            ".####......",
            ".####......",
            ".####......",
            ".####......",
            "..###......",
            "..###......",
            "..###......",
            "...##......",
            "...#.......",
        ]),
        LEFT: Glyph(22, 12, [
            "........#######.......",
            "......###########.....",
            ".....##############...",
            "....################..",
            "...##################.",
            "..###################.",
            "..#.#..##############.",
            "..........###########.",
            "...........##########.",
            "............##########",
            "............##########",
            "............##########",
            "............##########",
            ".............#########",
            ".............#########",
            ".............#########",
            "..............########",
            "..............########",
            "..............########",
            "..............#######.",
            "...............######.",
            "...............######.",
            "...............#####..",
            "...............#####..",
            "................####..",
            "................###...",
            "................##....",
            "................#.....",
        ]),
        BACK: sym(18, 12, [
            "......#####",
            "....#######",
            "...########",
            "..#########",
            ".##########",
            ".##########",
            "###########",
            "###########",
            "###########",
            "###########",
            "###########",
            "###########",
            "###########",
            "###########",
            "###########",
            "###########",
            "###########",
            ".##########",
            ".##########",
            ".##########",
            "..#########",
            "..#########",
            "..#########",
            "...########",
            "...##.#####",
            "...#..##.##",
            "......#...#",
        ]),
    },
}


def radial_hair(cx: float, cy: float, r0: float, cap: tuple[float, float, float], spikes: list[tuple[float, float, float]],
                sweep: float = 0.0) -> Glyph:
    """Hair that grows out of the skull, as a glyph: a cap from angle cap[0]
    to cap[1] (degrees from straight up, positive to the viewer's right),
    cap[2] px thick, plus spikes (angle, length, half width in degrees) that
    bend by `sweep` degrees per px (swept back)."""
    rows = []
    for y in range(64):
        row = ""
        for x in range(64):
            dx, dy = x - cx, y - cy
            r = math.hypot(dx, dy)
            a = math.degrees(math.atan2(dx, -dy))
            hit = cap[0] <= a <= cap[1] and r0 - 2.5 <= r <= r0 + cap[2]
            for angle, length, half in spikes:
                t = (r - r0) / length
                if -0.3 <= t <= 1 and abs(a - (angle + sweep * (r - r0))) <= half * (1 - max(t, 0)):
                    hit = True
            row += "#" if hit else "."
        rows.append(row)
    return Glyph(0, 0, rows)


# The LPC troll head: top at y 17 (2 px lower than the human head), 30 px wide.
TROLL_HAIR_FIT = {FRONT: (0, 2), BACK: (0, 2), LEFT: (1, 2)}


def troll_hair(style: str) -> Sheet:
    glyphs = dict(TROLL_HAIR.get(style, {}))
    if style == "crest":
        # the side view follows the skull, from the forehead over the top to the nape
        glyphs[LEFT] = radial_hair(32.5, 25.5, 10.5, (-35, 125, 6), [(a, 10 - abs(a - 10) / 12, 16) for a in range(-25, 80, 18)],
                                   sweep=1.5)
    if style == "spikes":
        front = radial_hair(31.5, 25.5, 10.5, (-62, 62, 3), [(a, 9, 15) for a in (-50, -17, 17, 50)])
        glyphs = {FRONT: front, BACK: front,
                  LEFT: radial_hair(32.5, 25.5, 10.5, (-50, 110, 3), [(a, 9, 15) for a in (-25, 10, 45, 80)], sweep=2.5)}
    by_dir = {row: resolve(glyph.pixels(), HAIR, HAIR_OUTLINE, style="hair", levels=(2, 3, 4, 5)) for row, glyph in glyphs.items()}
    # hair hanging down the back must not cover the near arm in the side rows
    clip = near_arm if style == "mane" else None
    return Sheet().head_piece(fit(by_dir, TROLL_HAIR_FIT), clip, template="troll", hide_lying=True)


# ---------------------------------------------------------------- plague marks

PLAGUE = {"p": "char_plague.1", "q": "char_plague.2", "y": "char_plague.4", "o": "char_plague.0"}
SORE = [".pp.", "pyyp", ".pp."]
BUBO = ["qp", "pp"]
BLOTCH = [".qq..", "qpyyq", ".qqpq"]


def marks(spots: list[tuple[list[str], int, int]]) -> dict:
    pixels = {}
    for rows, x, y in spots:
        pixels.update(Glyph(x, y, rows).pixels())
    return {p: PLAGUE[c] for p, c in pixels.items()}


PLAGUE_MARKS = {
    # face and neck
    "face": {
        FRONT: [(SORE, 22, 31), (BLOTCH, 33, 19), (BUBO, 28, 34), (BUBO, 35, 33)],
        LEFT: [(SORE, 26, 32), (BUBO, 33, 34), (BLOTCH, 31, 19)],
        BACK: [(BLOTCH, 27, 32), (SORE, 35, 22), (BUBO, 33, 34)],
    },
    # chest, armpits and back
    "body": {
        FRONT: [(SORE, 24, 37), (SORE, 36, 37), (BLOTCH, 29, 42), (BUBO, 34, 46)],
        LEFT: [(SORE, 26, 39), (BLOTCH, 27, 44)],
        BACK: [(BLOTCH, 25, 39), (SORE, 35, 38), (BLOTCH, 33, 45)],
    },
}


def plague_marks(kind: str) -> Sheet:
    return Sheet().head_piece({row: marks(spots) for row, spots in PLAGUE_MARKS[kind].items()})


# ---------------------------------------------------------------- main

def main() -> None:
    pieces = []
    for style in ("braided", "long", "forked", "short"):
        pieces.append((f"char.beard_dwarf@{style}", beard(style), f"beard_dwarf@{style}"))
    pieces.append(("char.ears_gnome", gnome_ears(), "ears_gnome"))
    pieces.append(("char.nose_gnome", gnome_nose(), "nose_gnome"))
    pieces.append(("char.ears_goblin", goblin_ears(), "ears_goblin"))
    pieces.append(("char.tusks_troll", tusks(TROLL_TUSK_FRONT, TROLL_TUSK_SIDE, "troll", TROLL_TUSK_FIT), "tusks_troll"))
    pieces.append(("char.tusks_orc", tusks(ORC_TUSK_FRONT, ORC_TUSK_SIDE, "orc"), "tusks_orc"))
    for sex in ("male", "female"):
        pieces.append((f"char.head_undead@{sex}", undead_head(sex), f"head_undead@{sex}"))
    for style in ("crest", "mane", "spikes"):
        pieces.append((f"char.hair_troll@{style}", troll_hair(style), f"hair_troll@{style}"))
    for kind in ("face", "body"):
        pieces.append((f"char.plague_marks@{kind}", plague_marks(kind), f"plague_marks@{kind}"))
    for sprite_id, sheet, name in pieces:
        save(sprite_id, sheet, name)
    print(f"{len(pieces)} head pieces written to {OUT.relative_to(REPO).as_posix()}")


if __name__ == "__main__":
    main()
