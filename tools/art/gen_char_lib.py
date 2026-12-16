"""Shared helpers for the character pieces (catalog section 7, char.*).

A character piece is an overlay for the LPC body: a universal LPC sheet
(832 x 1344, 64 x 64 cells: spellcast, thrust, walk, slash, shoot and hurt,
each in the rows back, left, front, right; see gen_char_lpc.py), transparent
everywhere except the piece. The client stacks it on top of the body, the
head and the clothes.

How a piece is drawn:
  - Each direction has a "glyph": a few text rows placed where the head (or
    the torso) is in the FIRST WALK FRAME of that direction.
  - gen_char_lpc.py measures, on the LPC templates, where the head is in
    every other cell (and from which side it is seen); the glyph is moved
    there. The torso follows the head.
  - The right-facing glyph is the left-facing one mirrored (x -> 63 - x), as
    in the LPC sheets.
  - Pieces held in the hand (weapons) are drawn per cell at the measured hand.

Glyph characters:
  .        transparent
  #        filled; shaded automatically (block shading, light from the top
           left) and outlined with the ramp's darkest color where it meets
           the outside of the shape
  o        outline color, placed by hand
  1 .. 6   ramp index 0 .. 5, placed by hand
  letters  per-piece colors (a dict passed to the stamp)

Coordinates are always cell coordinates (0 .. 63).
"""

from __future__ import annotations

import zlib

from canvas import Canvas
from gen_char_lpc import HEIGHT, WALK_ROW, WIDTH, Pose, poses

CELL = 64
BACK, LEFT, FRONT, RIGHT = 0, 1, 2, 3
DIRECTIONS = ("back", "left", "front", "right")

# Where the near arm starts in the left-facing walk (the arm capsule that
# cloth hanging behind the body must not cover).
SHOULDER_LEFT = (36, 37)

# Hem sway of cloth below the waist in the walk, per frame (dx), following the legs.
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
    """A universal LPC sheet (832 x 1344) being drawn."""

    def __init__(self):
        self.canvas = Canvas(WIDTH, HEIGHT)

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

    def head_piece(self, by_direction: dict[int, dict[tuple[int, int], str]], clip=None,
                   template: str = "male", hide_lying: bool = False, drop=None) -> "Sheet":
        """A piece that follows the head into every cell of the sheet.
        by_direction has BACK, LEFT and FRONT; RIGHT is LEFT mirrored unless given.
        clip(row, frame, pose) may return a test of the pixels to leave out.
        hide_lying: leave the last "hurt" frame (lying on the back) empty; hair
        and beards would only make a smudge on the upside-down head.
        drop(row, frame): how much lower the head is than in the template
        (dwarves, gen_char_dwarf.py)."""
        by_direction = complete(by_direction)
        for (row, frame), pose in poses(template).items():
            if hide_lying and pose.lying:
                continue
            pixels = by_direction[pose.direction]
            if pose.flipped or pose.lying:
                pixels = upside_down(pixels)  # lying: the top of the head points down
            lower = drop(row, frame) if drop else 0
            hidden = uncover(pose, clip(row, frame, pose) if clip else None)
            self.put(row, frame, pixels, dy=pose.dy + lower, dx=pose.dx,
                     clip=lambda x, y, hidden=hidden, lower=lower: hidden(x, y - lower))
        return self

    def rows(self) -> list[list[str]]:
        return self.canvas.rows()


def uncover(pose: Pose, clip=None, head: bool = True):
    """The pixels a piece must leave out in a cell: the extra test (if any),
    the arms that cross in front of the chest, and, lying on the ground
    (pose.lying), everything outside the head."""
    arms = pose.arms

    def test(x: int, y: int) -> bool:
        if (x, y) in arms:
            return True
        if head and pose.lying is not None:
            x0, y0, x1, y1 = pose.lying
            if not (x0 <= x <= x1 and y0 <= y <= y1):
                return True
        return bool(clip and clip(x, y))

    return test


def complete(by_direction: dict[int, dict]) -> dict[int, dict]:
    if RIGHT in by_direction:
        return by_direction
    out = dict(by_direction)
    out[RIGHT] = flip(by_direction[LEFT])
    return out


def upside_down(pixels: dict[tuple[int, int], str], pivot: int = 25) -> dict[tuple[int, int], str]:
    """Flip around the head's centre line (lying on the back)."""
    return {(x, 2 * pivot - y): n for (x, y), n in pixels.items()}


def is_walk(row: int) -> bool:
    return WALK_ROW <= row < WALK_ROW + 4


def near_arm(row: int, frame: int, pose: Pose, radius: float = 3.2):
    """For side views: a test 'is (x, y) on the near arm?' (a capsule from the
    shoulder to the hand). Cloth that hangs behind the body must not cover it."""
    if pose.direction not in (LEFT, RIGHT) or pose.hand is None:
        return lambda x, y: False
    sx, sy = SHOULDER_LEFT
    if pose.direction == RIGHT:
        sx = mirror_x(sx)
    sx, sy = sx + pose.dx, sy + pose.dy
    hx, hy = pose.hand

    def inside(x: int, y: int) -> bool:
        vx, vy = hx - sx, hy - sy
        t = max(0.0, min(1.0, ((x - sx) * vx + (y - sy) * vy) / max(1, vx * vx + vy * vy)))
        px, py = sx + vx * t, sy + vy * t
        return (x - px) ** 2 + (y - py) ** 2 <= radius * radius

    return inside


def flip(pixels: dict[tuple[int, int], str]) -> dict[tuple[int, int], str]:
    return {(mirror_x(x), y): n for (x, y), n in pixels.items()}


def shift(pixels: dict[tuple[int, int], str], dx: int, dy: int) -> dict[tuple[int, int], str]:
    return {(x + dx, y + dy): n for (x, y), n in pixels.items()}
