"""Shared helpers for the character pieces (catalog section 7, char.*).

A character piece is an overlay for the LPC body: a sprite sheet of 64 x 64
cells with the same layout as the LPC walk sheet (9 frames x 4 rows: back,
left, front, right), transparent everywhere except the piece. The generator
can stack it on top of the body, the head and the clothes.

How a piece is drawn:
  - Each direction has a "glyph": a few text rows placed at a fixed point of
    the 64 x 64 cell (the same point in every frame).
  - In the LPC walk the head and the torso drop 1 px in two frames of the
    cycle (BOB); the glyph follows them.
  - The right-facing row is the left-facing row mirrored (x -> 63 - x), as in
    the LPC sheets.
  - Pieces that hang from the hand (weapons) or swing (cloaks) get a function
    per frame instead of a fixed glyph.

Glyph characters:
  .        transparent
  #        filled; shaded automatically (block shading, light from the top
           left) and outlined with the ramp's darkest color where it meets
           the outside of the shape
  o        outline color, placed by hand
  1 .. 6   ramp index 0 .. 5, placed by hand
  letters  per-piece colors (a dict passed to the stamp)

Coordinates are always cell coordinates (0 .. 63), the same in every row.
"""

from __future__ import annotations

import zlib

from canvas import Canvas

CELL = 64
COLS, ROWS = 9, 4
BACK, LEFT, FRONT, RIGHT = 0, 1, 2, 3
DIRECTIONS = ("back", "left", "front", "right")

# Head and torso drop 1 px in these frames of the LPC walk (measured on the
# body and head sheets; same for every body part above the hips).
BOB = {
    BACK: (0, 0, 0, 1, 0, 0, 0, 1, 0),
    LEFT: (0, 1, 0, 0, 0, 1, 0, 0, 0),
    FRONT: (0, 0, 0, 1, 0, 0, 0, 1, 0),
    RIGHT: (0, 1, 0, 0, 0, 1, 0, 0, 0),
}

# Where the hand that holds a weapon is in each frame (x, y), at bob 0.
# Front: the character's right hand, on the viewer's left. Back: the same hand,
# on the viewer's right. Left: the near hand, swinging; right = mirror.
HAND_FRONT = (20, 47)
HAND_BACK = (43, 47)
HAND_LEFT = ((40, 47), (36, 48), (37, 48), (43, 48), (42, 48), (44, 48), (43, 48), (40, 47), (38, 47))
SHOULDER_LEFT = (36, 37)  # where the near arm starts in the left-facing row

# Hem sway of cloth below the waist, per frame (dx), following the legs.
SWAY_SIDE = (0, -1, -1, 0, 1, 1, 1, 0, 0)
SWAY_FRONT = (0, 0, 1, 0, 0, 0, -1, 0, 0)


def mirror_x(x: int) -> int:
    return CELL - 1 - x


class Glyph:
    """Text rows at a fixed cell position."""

    def __init__(self, x: int, y: int, rows: list[str]):
        width = max(len(r) for r in rows)
        self.x, self.y = x, y
        self.rows = [r.ljust(width, ".") for r in rows]

    @property
    def width(self) -> int:
        return len(self.rows[0])

    def mirrored(self) -> "Glyph":
        """The same glyph flipped left-right inside the 64 px cell."""
        return Glyph(mirror_x(self.x + self.width - 1), self.y, [r[::-1] for r in self.rows])

    def pixels(self) -> dict[tuple[int, int], str]:
        out = {}
        for dy, row in enumerate(self.rows):
            for dx, char in enumerate(row):
                if char not in ". ":
                    out[(self.x + dx, self.y + dy)] = char
        return out


def sym(x: int, y: int, half_rows: list[str], odd: bool = False) -> Glyph:
    """A left-right symmetric glyph from its left half (odd: the last column
    of the half is the centre and is not repeated)."""
    rows = []
    for r in half_rows:
        right = r[::-1][1:] if odd else r[::-1]
        rows.append(r + right)
    return Glyph(x, y, rows)


def merge(*glyphs: Glyph) -> dict[tuple[int, int], str]:
    out: dict[tuple[int, int], str] = {}
    for g in glyphs:
        out.update(g.pixels())
    return out


def shade(pixels: dict[tuple[int, int], str], ramp: str, outline: str, style: str = "plain",
          levels: tuple[int, ...] = (1, 2, 3, 4)) -> dict[tuple[int, int], str]:
    """Turn the '#' pixels into palette names: outline where the shape meets
    its outside, then block shading with the light from the top left.

    levels: the ramp indices used for (shadow, base, light, highlight).
    style "hair" adds vertical strands; "cloth" adds soft vertical folds.
    """
    filled = {p for p, c in pixels.items() if c == "#"}
    shape = set(pixels)
    out: dict[tuple[int, int], str] = {}
    shadow, base, light, high = levels
    for (x, y) in filled:
        if any((x + dx, y + dy) not in shape for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))):
            out[(x, y)] = outline
            continue
        up = (x, y - 2) not in shape or (x, y - 1) not in filled
        left = (x - 2, y) not in shape or (x - 1, y) not in filled
        down = (x, y + 2) not in shape
        right = (x + 2, y) not in shape
        tone = base
        if up and left:
            tone = high
        elif up or left:
            tone = light
        elif down or right:
            tone = shadow
        if style == "hair" and tone in (base, light) and (x * 3 + y // 4) % 4 == 0:
            tone = shadow if tone == base else base
        if style == "cloth" and tone == base and _hash(x, 0) % 5 == 0:
            tone = shadow
        out[(x, y)] = f"{ramp}.{tone}"
    for p, c in pixels.items():
        if c == "o":
            out[p] = outline
        elif c.isdigit():
            out[p] = f"{ramp}.{int(c) - 1}"
    return out


def _hash(x: int, y: int) -> int:
    return zlib.crc32(f"{x},{y}".encode())


def resolve(pixels: dict[tuple[int, int], str], ramp: str, outline: str, colors: dict[str, str] | None = None,
            style: str = "plain", levels: tuple[int, ...] = (1, 2, 3, 4),
            clean_all: bool = False) -> dict[tuple[int, int], str]:
    """Shade the automatic part and map the per-piece letters. Lone pixels of
    the automatic shading are merged into their neighbours (clean_all: also
    the hand-placed ones, for small hand-drawn pieces)."""
    colors = colors or {}
    auto = {p: c for p, c in pixels.items() if c == "#" or c == "o" or c.isdigit()}
    out = shade(auto, ramp, outline, style, levels)
    for p, c in pixels.items():
        if c in colors:
            out[p] = colors[c]
        elif p not in out:
            raise ValueError(f"glyph character '{c}' has no color")
    auto_shaded = set(pixels) if clean_all else {p for p, c in pixels.items() if c == "#"}
    return despeckle(out, auto_shaded, outline)


def despeckle(out: dict[tuple[int, int], str], editable: set, outline: str, passes: int = 3) -> dict:
    """Block shading has no lone pixels: an automatic pixel whose four
    neighbours all differ from it takes the most common neighbouring tone."""
    for _ in range(passes):
        changed = False
        for (x, y) in sorted(editable):
            name = out.get((x, y))
            if name is None or name == outline:
                continue
            near = [out.get((x + dx, y + dy)) for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))]
            if None in near or any(n == name for n in near):
                continue
            tones = [n for n in near if n != outline]
            if not tones:
                continue
            out[(x, y)] = max(sorted(set(tones)), key=tones.count)
            changed = True
        if not changed:
            break
    return out


class Sheet:
    """A 576 x 256 walk sheet being drawn."""

    def __init__(self):
        self.canvas = Canvas(CELL * COLS, CELL * ROWS)

    def put(self, row: int, frame: int, pixels: dict[tuple[int, int], str], dy: int = 0, dx: int = 0,
            clip=None) -> None:
        ox, oy = frame * CELL, row * CELL
        for (x, y), name in pixels.items():
            x2, y2 = x + dx, y + dy
            if not (0 <= x2 < CELL and 0 <= y2 < CELL):
                continue
            if clip and clip(x2, y2):
                continue
            self.canvas.set(ox + x2, oy + y2, name)

    def head_piece(self, by_direction: dict[int, dict[tuple[int, int], str]], clip=None) -> "Sheet":
        """A piece that follows the head: same drawing in all frames, with the bob.
        by_direction has BACK, LEFT and FRONT; RIGHT is LEFT mirrored unless given.
        clip(row, frame) may return a test of the pixels to leave out (the near arm)."""
        if RIGHT not in by_direction:
            by_direction = dict(by_direction)
            by_direction[RIGHT] = {(mirror_x(x), y): n for (x, y), n in by_direction[LEFT].items()}
        for row in range(ROWS):
            for frame in range(COLS):
                self.put(row, frame, by_direction[row], dy=BOB[row][frame],
                         clip=clip(row, frame) if clip else None)
        return self

    def rows(self) -> list[list[str]]:
        return self.canvas.rows()


def hand(row: int, frame: int) -> tuple[int, int]:
    """Hand position (x, y) in a frame, bob included."""
    if row == FRONT:
        x, y = HAND_FRONT
    elif row == BACK:
        x, y = HAND_BACK
    elif row == LEFT:
        x, y = HAND_LEFT[frame]
    else:
        lx, y = HAND_LEFT[frame]
        x = mirror_x(lx)
    return x, y + BOB[row][frame]


def near_arm(row: int, frame: int, radius: float = 3.2):
    """For side rows: a test 'is (x, y) on the near arm?' (a capsule from the
    shoulder to the hand). Cloth that hangs behind the body must not cover it."""
    if row not in (LEFT, RIGHT):
        return lambda x, y: False
    sx, sy = SHOULDER_LEFT
    hx, hy = HAND_LEFT[frame]
    sy += BOB[row][frame]
    hy += BOB[row][frame]
    if row == RIGHT:
        sx, hx = mirror_x(sx), mirror_x(hx)

    def inside(x: int, y: int) -> bool:
        vx, vy = hx - sx, hy - sy
        t = max(0.0, min(1.0, ((x - sx) * vx + (y - sy) * vy) / (vx * vx + vy * vy)))
        px, py = sx + vx * t, sy + vy * t
        return (x - px) ** 2 + (y - py) ** 2 <= radius * radius

    return inside


def flip(pixels: dict[tuple[int, int], str]) -> dict[tuple[int, int], str]:
    return {(mirror_x(x), y): n for (x, y), n in pixels.items()}


def shift(pixels: dict[tuple[int, int], str], dx: int, dy: int) -> dict[tuple[int, int], str]:
    return {(x + dx, y + dy): n for (x, y), n in pixels.items()}
