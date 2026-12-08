"""Generator for the modular buildings (catalog sections 3.1 and 3.2).

    python tools/art/gen_build.py

Writes art/sprites/build/<style>/<piece>.sprite for the 9 race styles, plus
the red-tile roof of the human style (build.human@tile@<roof piece>), and
calls gen_build_fort.py for the fortifications (section 3.3).

THE TEMPLATE (the same 42 pieces, positions and sizes in every style)
---------------------------------------------------------------------
Every piece is a 32 x 32 tile; the id is build.<style>@<piece>. A house is a
grid of pieces, `left` column + any number of `mid` columns + `right` column,
built from the bottom up:

    roof_ridge_left   roof_ridge_mid   ... roof_ridge_right    top of the roof (transparent above the ridge)
    roof_slope_left   roof_slope_mid   ... roof_slope_right    repeat for a deeper roof (0 or more rows)
    roof_eave_left    roof_eave_mid    ... roof_eave_right     lower edge of the roof, over the wall
    wall_left_top     wall_mid_top     ... wall_right_top      top of the wall, in the shade of the eave
    wall_left_mid     wall_mid_mid     ... wall_right_mid      repeat for a taller wall (0 or more rows)
    wall_left_base    wall_mid_base    ... wall_right_base     foot of the wall, on the ground
                      step                                     on the ground cell in front of the door

    with a door, the column of the door reads, from the bottom up:
        step, door_closed (or door_open), door_top_closed (or door_top_open), wall_mid_top...

Every texture repeats every 32 px across and down, so any mid piece fits
next to any other and rows stack in any number.

Pieces that take the place of another one in the grid:
    door_closed, door_open      instead of a wall_mid_base (the door stands on the ground)
    door_top_closed, door_top_open  instead of the wall_mid_mid right above the door: the
                                upper half of the doorway (arch or lintel), so a door is two
                                tiles tall, taller than an LPC character
    window_a, window_b          instead of a wall_mid_mid or wall_mid_top (two designs)
    wall_corner_left/right      instead of a wall_mid_* where a wing of the building sticks out
                                to the left / right: the wing casts its shade on this wall
    gable_left/mid/right        a front gable, 3 pieces wide, instead of 3 roof_eave_* pieces

Overlays (transparent around, drawn on top of the piece in the same cell):
    chimney                     over any roof_slope_* or roof_ridge_* (the smoke is an effect, fx.*)
    sign                        hanging sign, empty (the profession icon goes on it), over a wall
    detail_beam                 a beam or the style's equivalent (pipe, pole), over a wall
    detail_vine                 climbing plant from the ground, over a wall_*_base or _mid
    detail_crack                cracks and wear, over a wall
    detail_torch                wall torch (or the style's lamp), over a wall

Interiors (a room's back wall, cooler and with less contrast, LPC rule):
    inner_wall_left/mid/right   upper part of the back wall, with the ceiling beam at the top
    inner_base_left/mid/right   lower part, the skirting that meets the floor

Collision (free movement, the server computes it): wall, corner, closed door
(both halves), window, eave, slope, gable and interior pieces are tagged
`blocks` with `collision: rect 0,0,32,32`. The ridge row does not block
(characters can walk behind the top of the roof); the open door (both halves),
the step and the overlays do not.

Each style only says which materials it is made of and how its own details
look; the layout above is shared by all of them. The base class is in
gen_build_style.py, the styles in gen_build_seal.py (human, dwarf, elf, gnome)
and gen_build_veil.py (orc, troll, goblin, undead).

"""

from __future__ import annotations

import random
import zlib

from canvas import Canvas
from sprite import REPO, from_pixels

OUT = REPO / "art" / "sprites" / "build"
S = 32
CLEAR = "clear"
MAX_TILE_COLORS = 12

WALL_PIECES = [f"wall_{col}_{row}" for row in ("top", "mid", "base") for col in ("left", "mid", "right")]
ROOF_PIECES = [f"roof_{row}_{col}" for row in ("eave", "slope", "ridge") for col in ("left", "mid", "right")]
PIECES = (
    WALL_PIECES
    + ["wall_corner_left", "wall_corner_right", "door_closed", "door_open", "door_top_closed", "door_top_open",
       "window_a", "window_b"]
    + ROOF_PIECES
    + ["gable_left", "gable_mid", "gable_right", "chimney", "step", "sign",
       "detail_beam", "detail_vine", "detail_crack", "detail_torch"]
    + [f"inner_wall_{c}" for c in ("left", "mid", "right")]
    + [f"inner_base_{c}" for c in ("left", "mid", "right")]
)
assert len(PIECES) == 42

NOT_BLOCKING = {"roof_ridge_left", "roof_ridge_mid", "roof_ridge_right", "door_open", "door_top_open", "chimney", "step",
                "sign", "detail_beam", "detail_vine", "detail_crack", "detail_torch"}


# ------------------------------------------------------------------ small drawing helpers

def h01(*key) -> float:
    """A stable pseudo-random number in [0, 1) for a key (same key, same number)."""
    return zlib.crc32("/".join(map(str, key)).encode()) / 2 ** 32


def rng_for(*key) -> random.Random:
    return random.Random(zlib.crc32("/".join(map(str, key)).encode()))


def blank() -> Canvas:
    return Canvas(S, S, CLEAR)


def fill(c: Canvas, x0: int, y0: int, x1: int, y1: int, name: str) -> None:
    """Fill the rectangle from (x0, y0) to (x1, y1), both included."""
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            c.set(x, y, name)


def hline(c: Canvas, x0: int, x1: int, y: int, name: str) -> None:
    fill(c, x0, y, x1, y, name)


def vline(c: Canvas, x: int, y0: int, y1: int, name: str) -> None:
    fill(c, x, y0, x, y1, name)


def mirror(c: Canvas) -> Canvas:
    """Left-right mirror (for right-hand pieces drawn as their left twin)."""
    out = blank()
    for y in range(S):
        for x in range(S):
            out.set(S - 1 - x, y, c.get(x, y))
    return out


def recolor(c: Canvas, swaps: dict[str, str]) -> Canvas:
    """Swap whole ramps: {'bld_thatch': 'bld_terracotta'}."""
    out = c.copy()
    for y in range(c.height):
        for x in range(c.width):
            name = c.get(x, y)
            ramp, dot, index = name.partition(".")
            if dot and ramp in swaps:
                out.set(x, y, f"{swaps[ramp]}.{index}")
    return out


def overlay_on(base: Canvas, top: Canvas) -> Canvas:
    out = base.copy()
    for y in range(S):
        for x in range(S):
            if top.get(x, y) != CLEAR:
                out.set(x, y, top.get(x, y))
    return out


def colors_of(c: Canvas) -> set[str]:
    return {name for row in c.cells for name in row if name not in (CLEAR, "shadow")}


# ------------------------------------------------------------------ shared textures

def masonry(c: Canvas, ramp: str, seed: str, courses: list[int], width: tuple[int, int],
            y0: int = 0, x0: int = 0, x1: int = S - 1, tones=(2, 3, 3), hi: int = 4, lo: int = 1,
            mortar: int = 0, rounded: bool = False, regular: bool = False, chips: float = 0.0) -> None:
    """Stones or bricks in courses, repeating every 32 px across.

    courses: height of each course, top to bottom (mortar included).
    width: (min, max) block width; with regular=True every block is width[0]
    wide and each course is offset by half a block (bond).
    Each block: lit top edge and left edge, shaded bottom edge, mortar on its
    right and bottom. `rounded` clears the corners (rubble stones).
    """
    rng = rng_for(seed)
    y = y0
    for k, h in enumerate(courses):
        if regular:
            widths = [width[0]] * (S // width[0])
            offset = (width[0] // 2) * (k % 2)
        else:
            widths = []
            while sum(widths) < S:
                left = S - sum(widths)
                w = rng.randint(*width)
                if left - w < width[0]:
                    w = left
                widths.append(w)
            offset = rng.randrange(S)
        bx = offset
        for w in widths:
            tone = rng.choice(tones)
            chip = rng.random() < chips
            for dy in range(h):
                for dx in range(w):
                    x = (bx + dx) % S
                    if not x0 <= x <= x1:
                        continue
                    yy = y + dy
                    last_row, last_col = dy == h - 1, dx == w - 1
                    corner = rounded and (dx in (0, w - 2) and dy in (0, h - 2))
                    if last_row or last_col or (corner and w > 4 and h > 4):
                        name = f"{ramp}.{mortar}"
                    elif dy == 0:
                        name = f"{ramp}.{hi}"
                    elif dy == h - 2:
                        name = f"{ramp}.{max(lo, tone - 1)}"
                    elif dx == 0:
                        name = f"{ramp}.{min(hi, tone + 1)}"
                    elif dx == w - 2:
                        name = f"{ramp}.{max(lo, tone - 1)}"
                    else:
                        name = f"{ramp}.{tone}"
                    c.set(x, yy, name)
            if chip and w > 5 and h > 5:  # a small chip in the stone, lit below
                cx = (bx + rng.randint(2, w - 4)) % S
                cy = y + rng.randint(2, h - 4)
                if x0 <= cx <= x1 and x0 <= cx + 1 <= x1:
                    c.set(cx, cy, f"{ramp}.{max(lo, tone - 1)}")
                    c.set(cx + 1, cy, f"{ramp}.{max(lo, tone - 1)}")
            bx += w
        y += h


def courses_down(c: Canvas, draw_course, course_h: int = 8, rows: range | None = None) -> None:
    """Call draw_course(c, k, y0) for each roof course, bottom one first, so the
    upper courses (which lap over the lower ones) are drawn last."""
    ks = list(range(S // course_h)) if rows is None else list(rows)
    for k in reversed(ks):
        draw_course(c, k, k * course_h)


# ------------------------------------------------------------------ template

def make_pieces(style) -> dict[str, Canvas]:
    """The 40 canvases of a style, by piece name."""
    pieces: dict[str, Canvas] = {}
    for row in ("top", "mid", "base"):
        for col in ("left", "mid", "right"):
            pieces[f"wall_{col}_{row}"] = style.wall(col, row)
    pieces["wall_corner_left"] = style.wall_corner("left")
    pieces["wall_corner_right"] = style.wall_corner("right")
    pieces["door_top_closed"], pieces["door_closed"] = style.door(False)
    pieces["door_top_open"], pieces["door_open"] = style.door(True)
    pieces["window_a"] = style.window("a")
    pieces["window_b"] = style.window("b")
    for row in ("eave", "slope", "ridge"):
        for col in ("left", "mid", "right"):
            pieces[f"roof_{row}_{col}"] = style.roof(col, row)
    for part in ("left", "mid", "right"):
        pieces[f"gable_{part}"] = style.gable(part)
    pieces["chimney"] = style.chimney()
    pieces["step"] = style.step()
    pieces["sign"] = style.sign()
    for kind in ("beam", "vine", "crack", "torch"):
        pieces[f"detail_{kind}"] = style.detail(kind)
    for col in ("left", "mid", "right"):
        pieces[f"inner_wall_{col}"] = style.inner_wall(col)
        pieces[f"inner_base_{col}"] = style.inner_base(col)
    return pieces


def write_piece(sprite_id: str, canvas: Canvas, piece: str, path) -> None:
    transparent = any(name == CLEAR or name == "shadow" for row in canvas.cells for name in row)
    tags = ["building"] + (["overlay"] if transparent else [])
    collision = ""
    if piece not in NOT_BLOCKING:
        tags.append("blocks")
        collision = f"rect 0,0,{S},{S}"
    n = len(colors_of(canvas))
    if n > MAX_TILE_COLORS:
        print(f"  ! {sprite_id}: {n} colors")
    from_pixels(sprite_id, "tile", [canvas.rows()], tags, collision=collision).save(path)


def write_style(style) -> int:
    count = 0
    for piece, canvas in make_pieces(style).items():
        write_piece(f"build.{style.name}@{piece}", canvas, piece, OUT / style.name / f"{piece}.sprite")
        count += 1
    for piece, canvas in style.extra_roofs().items():   # build.human@tile@roof_*
        variant, _, name = piece.partition("@")
        write_piece(f"build.{style.name}@{piece}", canvas, name, OUT / f"{style.name}_{variant}" / f"{name}.sprite")
        count += 1
    return count


def main() -> None:
    from gen_build_seal import SEAL
    from gen_build_veil import VEIL
    import gen_build_fort

    count = sum(write_style(style) for style in SEAL + VEIL)
    count += gen_build_fort.main()
    print(f"{count} sprites written")


if __name__ == "__main__":
    main()
