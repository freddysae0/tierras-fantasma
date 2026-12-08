"""Character pieces worn on the body or held in the hand (catalog section 7).

    python tools/art/gen_char_body.py   # rewrites art/sprites/char/<piece>.sprite

Faction tabards and cloaks, the military-order cross, dwarf runes, the hand
weapons the LPC generator lacks (shaman staff, totem, reliquary) and the
race skin swatches. Each sheet follows the universal LPC layout (gen_char_lib.py).

Reference points of the LPC male body (bob 0): front, shoulders at y 32-35,
torso between the arms at x 24-39 down to the hips (y 49), arms at x 17-23 and
40-46; left-facing, torso at x 25-43 with the near arm swinging from the
shoulder (36, 37) to the hand. Every other cell of the universal sheet is
reached by moving the drawing with the head (gen_char_lpc.py).
"""

from __future__ import annotations

import json

import math

from gen_char_lib import (BACK, FRONT, LEFT, RIGHT, SWAY_FRONT, SWAY_SIDE, Glyph, Sheet, complete, is_walk,
                          near_arm, resolve, sym, uncover, upside_down)
from gen_char_lpc import SHOULDER, poses
from sprite import PALETTE_DIR, REPO, from_pixels

OUT = REPO / "art" / "sprites" / "char"
INK = "char_ink.0"
HEM_Y = 48  # cloth below this line sways with the legs


def save(sprite_id: str, sheet: Sheet, name: str, variants=None) -> None:
    from_pixels(sprite_id, "character", [sheet.rows()], variants=variants).save(OUT / f"{name}.sprite")


def body_piece(by_direction: dict[int, dict], sway: bool = False, clip_arm: bool = False,
               template: str = "male") -> Sheet:
    """A piece that follows the torso (it moves with the head), optionally with
    the hem swaying in the walk and leaving the near arm uncovered in side views."""
    by_direction = complete(by_direction)
    sheet = Sheet()
    for (row, frame), pose in poses(template).items():
        pixels = by_direction[pose.direction]
        if sway and is_walk(row):
            dx = (SWAY_SIDE if pose.direction in (LEFT, RIGHT) else SWAY_FRONT)[frame]
            if pose.direction == RIGHT:
                dx = -dx
            pixels = {(x + (dx if y >= HEM_Y else 0), y): n for (x, y), n in pixels.items()}
        if pose.flipped or pose.lying:
            pixels = upside_down(pixels)  # lying on the back: the body is above the head
        sheet.put(row, frame, pixels, dy=pose.dy, dx=pose.dx,
                  clip=uncover(pose, near_arm(row, frame, pose) if clip_arm else None, head=False))
    return sheet


# ---------------------------------------------------------------- tabards

TABARD_FRONT = [
    ".###...",
    ".###...",
    ".####..",
    "#######",
    "#######",
    "#######",
    "#######",
    "#######",
    "#######",
    "#######",
    "#######",
    "#######",
    "#######",
    "#######",
    "#######",
    "#######",
    "#######",
    "#######",
    "#######",
    "ggggggg",
    ".......",
]
TABARD_SIDE = Glyph(25, 34, [
    ".###..........##.",
    "####.........###.",
    "####.........###.",
    "####.........###.",
    "####.........###.",
    "####.........###.",
    "####.........###.",
    "####.........###.",
    "####.........###.",
    "####.........###.",
    "####.........###.",
    "####.........###.",
    "####.........###.",
    "####.........###.",
    "#####.......####.",
    "################.",
    "################.",
    "################.",
    "gggggggggggggggg.",
])

# The emblems: the Seal is a wax seal (a gold ring with a boss), the Veil a
# pale open eye on the purple field.
EMBLEMS = {
    "seal": ["..gg..", ".gkkg.", "gkGGkg", "gkGGkg", ".gkkg.", "..gg.."],
    "veil": ["..ww..", ".wvvw.", "wvwwvw", "wvwwvw", ".wvvw.", "..ww.."],
}
TABARD_RAMP = {"seal": "char_seal_cloth", "veil": "char_veil_cloth"}
TRIM = {"seal": "char_gold.3", "veil": "char_gold.2"}


def tabard(faction: str) -> Sheet:
    colors = {"g": TRIM[faction], "G": "char_gold.4", "k": "char_gold.1",
              "w": "veil.5", "v": "veil.3"}
    emblem = EMBLEMS[faction]
    by_dir = {}
    for row in (FRONT, BACK):
        pixels = sym(25, 33, TABARD_FRONT).pixels()
        pixels.update(Glyph(29, 38 if row == FRONT else 37, emblem).pixels())
        by_dir[row] = resolve(pixels, TABARD_RAMP[faction], INK, colors, style="cloth")
    by_dir[LEFT] = resolve(TABARD_SIDE.pixels(), TABARD_RAMP[faction], INK, colors, style="cloth")
    return body_piece(by_dir, sway=True, clip_arm=True)


# ---------------------------------------------------------------- cloaks

CLOAK_BACK = [
    ".......#######",
    ".....#########",
    "...###########",
    "..############",
    ".#############",
    ".#############",
    "##############",
    "##############",
    "##############",
    "##############",
    "##############",
    "##############",
    "##############",
    "##############",
    "##############",
    "##############",
    "##############",
    "##############",
    "##############",
    "##############",
    "##############",
    "##############",
    "##############",
    "##############",
    ".#############",
    "ggggggggggggg.",
]
# From the front: a mantle over the shoulders, the clasp, and the cloak
# showing behind, beyond the arms.
CLOAK_FRONT = [
    ".........##########",
    "........#######....",
    "......#######......",
    ".....######........",
    "....#####..........",
    "...####............",
    "..####.............",
    ".####..............",
    ".###...............",
    ".###...............",
    ".###...............",
    ".###...............",
    ".###...............",
    ".###...............",
    ".###...............",
    ".###...............",
    "####...............",
    "####...............",
    "####...............",
    "####...............",
    "####...............",
    "####...............",
    "####...............",
    "####...............",
    "####...............",
    "gggg...............",
]
CLOAK_SIDE = Glyph(30, 32, [
    "...######.......",
    "..#########.....",
    ".###########....",
    "....#########...",
    "......#######...",
    ".......#######..",
    ".......#######..",
    ".......#######..",
    "........#######.",
    "........#######.",
    "........#######.",
    "........#######.",
    "........########",
    "........########",
    "........########",
    "........########",
    "........########",
    "........########",
    "........########",
    "........########",
    "........########",
    "........########",
    "........########",
    "........########",
    "........########",
    "........gggggggg",
])
CLASP = Glyph(30, 33, ["oGGo", "GggG", "oGGo"])


def cloak(faction: str) -> Sheet:
    colors = {"g": TRIM[faction], "G": "char_gold.4", "o": "char_gold.1"}
    ramp = TABARD_RAMP[faction]
    front = sym(13, 32, CLOAK_FRONT).pixels()
    front.update(CLASP.pixels())
    by_dir = {
        BACK: resolve(sym(18, 32, CLOAK_BACK).pixels(), ramp, INK, colors, style="cloth"),
        FRONT: resolve(front, ramp, INK, colors, style="cloth"),
        LEFT: resolve(CLOAK_SIDE.pixels(), ramp, INK, colors, style="cloth"),
    }
    return body_piece(by_dir, sway=True, clip_arm=True)


# ---------------------------------------------------------------- order cross

CROSS = [
    "...oo...",
    "..oRro..",
    "..oRro..",
    "ooRRrroo",
    "oRRRrrdo",
    "ooRrrdoo",
    "..oRdo..",
    "..oRdo..",
    "..oRdo..",
    "...oo...",
]
CROSS_BACK = [
    "....oo....",
    "...oRro...",
    "...oRro...",
    "...oRro...",
    "oooRRrrooo",
    "oRRRRrrrdo",
    "oooRrrdooo",
    "...oRdo...",
    "...oRdo...",
    "...oRdo...",
    "...oRdo...",
    "....oo....",
]
CROSS_SIDE = Glyph(25, 37, [
    ".oo.",
    "oRro",
    "oRro",
    "Rrro",
    "Rrdo",
    "oRdo",
    "oRdo",
    "oRdo",
    ".oo.",
])
CROSS_RAMP = "char_cross_red"


def order_cross() -> Sheet:
    colors = {"o": f"{CROSS_RAMP}.0", "d": f"{CROSS_RAMP}.1", "r": f"{CROSS_RAMP}.2", "R": f"{CROSS_RAMP}.3"}
    by_dir = {
        FRONT: resolve(Glyph(28, 37, CROSS).pixels(), CROSS_RAMP, INK, colors),
        BACK: resolve(Glyph(27, 37, CROSS_BACK).pixels(), CROSS_RAMP, INK, colors),
        LEFT: resolve(CROSS_SIDE.pixels(), CROSS_RAMP, INK, colors),
    }
    return body_piece(by_dir, clip_arm=True)


# ---------------------------------------------------------------- dwarf runes

# Engraved runes that glow: a bright stroke with its dark cut beside it.
RUNES = [
    ["c..", "cck", "c.c", "c.k", "c.."],
    [".c.", "ckc", "c.c", "kck", ".c."],
    ["c.c", "ckc", ".c.", ".ck", ".c."],
    ["cc.", "c.c", "cck", "c.c", "c.k"],
]


def runes_dwarf() -> Sheet:
    colors = {"c": "char_rune.4", "k": "char_rune.1"}

    def band(x0: int, y: int, indices: list[int], gap: int = 4) -> dict:
        pixels = {}
        for i, index in enumerate(indices):
            pixels.update(Glyph(x0 + i * gap, y, RUNES[index]).pixels())
        return {p: colors[c] for p, c in pixels.items()}

    by_dir = {
        FRONT: band(26, 40, [0, 1, 3]) | band(21, 36, [2], 0) | band(40, 36, [2], 0),
        BACK: band(24, 38, [1, 2, 0, 3]),
        LEFT: band(26, 40, [3], 0),
    }
    return body_piece(by_dir, clip_arm=True)


# ---------------------------------------------------------------- hand weapons

WEAPON = {"o": INK, "w": "char_wood.2", "W": "char_wood.3", "L": "char_wood.4", "d": "char_wood.1",
          "f": "char_feather.2", "F": "char_feather.3", "r": "char_feather.1",
          "b": "char_bone.3", "B": "char_bone.4", "g": "char_gold.2", "G": "char_gold.3", "H": "char_gold.4",
          "k": "char_gold.1", "e": "char_ink.0", "c": "char_rune.3"}

# Shaman staff: a gnarled pole with a ring, a fang and feathers at the top.
STAFF_TOP = [
    "..oooo..",
    ".oWLLWo.",
    "oWo..oWo",
    "oWo..oWo",
    ".oWLWWo.",
    "o.oWwo.o",
    "foowwoof",
    "Fo.oWo.F",
    "fo.oWo.f",
    "Fo.oWo.o",
    "o..oWo..",
]
STAFF_POLE = ["oWwo"]
STAFF_FOOT = ["oWwo", ".oo."]

# Totem: a carved post with a face and painted wings, held low.
TOTEM = [
    "oo......oo",
    "oFoo..ooFo",
    "ofFFooFFfo",
    ".ooFWLFoo.",
    "..oWLLWo..",
    "..oeWWeo..",
    "..oWWWWo..",
    "..obbbbo..",
    "..oWwwWo..",
    "..offffo..",
    "..oWLWwo..",
    "..oeWWeo..",
    "..oWwwwo..",
    "..offffo..",
    "...oWwo...",
    "...oWwo...",
    "...oWwo...",
    "...oWwo...",
    "...oWwo...",
    "...oWwo...",
    "...oWwo...",
    "...oWwo...",
    "...oWwo...",
    "...oWwo...",
    "...oWwo...",
    "...oWwo...",
    "....oo....",
]
# Reliquary: a little gold shrine hanging from a chain, with a bone relic.
RELIQUARY = [
    "...k...",
    "...g...",
    "..oHo..",
    ".oHGHo.",
    "..oGo..",
    ".oGGGo.",
    "oHGbBGo",
    "oGbBbgo",
    "oGbbbgo",
    "ogggkgo",
    ".ooooo.",
]


def shaft(hx: int, hy: int, ux: float, uy: float, start: int, end: int) -> dict:
    """A wooden pole 2 px thick along (ux, uy) from `start` to `end` px past
    the hand, with its outline."""
    core = {}
    px, py = -uy, ux  # the second pixel row of the pole
    for i in range(start * 2, end * 2 + 1):
        t = i / 2
        x, y = hx + ux * t, hy + uy * t
        core[(round(x), round(y))] = "W"
        core[(round(x + px), round(y + py))] = "w"
    out = {}
    for (x, y) in core:
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                if (x + dx, y + dy) not in core:
                    out[(x + dx, y + dy)] = "o"
    out.update(core)
    return out


def staff_pixels(hx: int, hy: int, ux: float = 0.0, uy: float = -1.0, reach: float = 1.0) -> dict:
    """Upright (ux, uy = 0, -1) or along the arm in the strikes."""
    if (ux, uy) == (0.0, -1.0):
        # 40 px above the hand and 10 below; a raised hand grips it lower
        # down, so the top always stays inside the cell
        top = max(1, hy - 40)
        pixels = Glyph(hx - 3, top, STAFF_TOP).pixels()
        for y in range(top + 11, min(top + 50, 62)):
            pixels.update(Glyph(hx - 1, y, STAFF_POLE).pixels())
        pixels.update(Glyph(hx - 1, min(top + 50, 62), STAFF_FOOT).pixels())
        return pixels
    pixels = shaft(hx, hy, ux, uy, round(-10 * reach), round(28 * reach))
    tx, ty = hx + ux * (28 * reach + 5), hy + uy * (28 * reach + 5)
    pixels.update(Glyph(round(tx) - 3, round(ty) - 5, STAFF_TOP).pixels())
    return pixels


def totem_pixels(hx: int, hy: int, ux: float = 0.0, uy: float = -1.0, reach: float = 1.0) -> dict:
    if (ux, uy) == (0.0, -1.0):
        return Glyph(hx - 5, max(1, hy - 21), TOTEM).pixels()
    pixels = shaft(hx, hy, ux, uy, round(-4 * reach), round(12 * reach))
    tx, ty = hx + ux * (12 * reach + 6), hy + uy * (12 * reach + 6)
    pixels.update(Glyph(round(tx) - 5, round(ty) - 7, TOTEM[:14]).pixels())
    return pixels


def reliquary_pixels(hx: int, hy: int, ux: float = 0.0, uy: float = -1.0, reach: float = 1.0) -> dict:
    return Glyph(hx - 3, hy + 1, RELIQUARY).pixels()  # it always hangs from its chain


def fist(hx: int, hy: int):
    """The hand closes over the shaft: those pixels stay the body's."""
    return lambda x, y: hx - 1 <= x <= hx + 2 and hy - 2 <= y <= hy + 1



def weapon(draw, grip: bool = True, template: str = "male") -> Sheet:
    """A hand weapon in every cell: upright, except in the strikes, where it
    points along the arm (from the shoulder through the hand): always in the
    thrust unless the arm hangs straight down, and in the slash only when the
    arm is stretched out (the wind-up frames keep it upright)."""
    sheet = Sheet()
    for (row, frame), pose in poses(template).items():
        if pose.hand is None:
            continue  # lying on the ground: the weapon is dropped
        hx, hy = pose.hand
        ux, uy = 0.0, -1.0
        thrust, slash = 4 <= row < 8, 12 <= row < 16
        if thrust or slash:
            sx, sy = SHOULDER[pose.direction]
            sy += pose.dy
            n = math.hypot(hx - sx, hy - sy)
            if n >= 3:
                vx, vy = (hx - sx) / n, (hy - sy) / n
                if (thrust and vy < 0.6) or (slash and n >= 11 and vy < 0.5):
                    ux, uy = vx, vy
        # a tilted weapon is shortened until nothing sticks out of the cell
        for reach in (1.0, 0.9, 0.8, 0.7, 0.6, 0.5, 0.4, 0.3):
            raw = draw(hx, hy, ux, uy, reach)
            if all(0 <= x < 64 and 0 <= y < 64 for x, y in raw):
                break
        pixels = resolve(raw, "char_wood", INK, WEAPON, clean_all=True)
        sheet.put(row, frame, pixels, clip=fist(hx, hy) if grip else None)
    return sheet


# ---------------------------------------------------------------- race skins

RACES = ("orc", "troll", "undead", "gnome", "goblin", "elf")


def race_swatch(race: str) -> list[list[str]]:
    """96 x 16: the six colors of the race's skin ramp, in the order of the
    LPC source colors (outline first), 16 px each."""
    rows = []
    for _y in range(16):
        rows.append([f"char_skin_{race}.{i // 16}" for i in range(96)])
    return rows


def check_swap_table() -> None:
    data = json.loads((PALETTE_DIR / "char.json").read_text(encoding="utf-8"))
    for target in data["swap"]["targets"]:
        if len(data["ramps"][target]) != len(data["swap"]["source"]):
            raise ValueError(f"{target} needs one color per LPC source color")


# ---------------------------------------------------------------- main

def main() -> None:
    check_swap_table()
    count = 0
    for faction in ("seal", "veil"):
        save(f"char.tabard_faction@{faction}", tabard(faction), f"tabard_faction@{faction}")
        save(f"char.cloak_faction@{faction}", cloak(faction), f"cloak_faction@{faction}")
        count += 2
    save("char.order_cross", order_cross(), "order_cross",
         variants={"green": {CROSS_RAMP: "char_cross_green"}, "white": {CROSS_RAMP: "char_cross_white"}})
    save("char.runes_dwarf", runes_dwarf(), "runes_dwarf")
    save("char.weapon_overlay@staff", weapon(staff_pixels), "weapon_overlay@staff")
    save("char.weapon_overlay@totem", weapon(totem_pixels), "weapon_overlay@totem")
    save("char.weapon_overlay@reliquary", weapon(reliquary_pixels, grip=False), "weapon_overlay@reliquary")
    count += 5
    for race in RACES:
        from_pixels(f"char.race_skins@{race}", "character", [race_swatch(race)]).save(OUT / f"race_skins@{race}.sprite")
        count += 1
    print(f"{count} body pieces and swatches written to {OUT.relative_to(REPO).as_posix()}")


if __name__ == "__main__":
    main()
