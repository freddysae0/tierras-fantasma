"""Drawing helpers shared by the interface generators (tools/art/gen_ui_*.py).

Style of the interface (catalog section 6): dark wood and aged brass with
rivets, iron for the cold parts, parchment for long texts. Light from the top
left: upper and left edges catch the light, lower and right edges fall into
shadow. Outlines are the darkest wood, never black.

Sizes: the catalog gives each piece its real size (a 40 x 40 action slot, a
32 x 8 bar). The pipeline only accepts sprites whose sides are multiples of
16, so a piece is drawn at its real size in the top-left corner of the
smallest canvas that is a multiple of 16; the rest stays transparent. The
real size (the region Godot must use) and the 9-slice margins of every
piece are written to art/sprites/ui/ui_slices.json.
"""

from __future__ import annotations

import json
import math

from canvas import Canvas
from sprite import REPO, from_pixels

OUT = REPO / "art" / "sprites" / "ui"
SLICES: dict[str, dict] = {}

# Short names for the ramps.
def W(i): return f"ui_wood.{i}"
def B(i): return f"ui_brass.{i}"
def I(i): return f"iron.{i}"
def P(i): return f"ui_parchment.{i}"
def R(i): return f"rock.{i}"

OUTLINE = W(0)
CLEAR = "clear"
SHADOW = "shadow"


def pad16(n: int) -> int:
    return (n + 15) // 16 * 16


def save(sprite_id: str, frames: list[Canvas], nine: tuple[int, int, int, int] | None = None,
         variants: dict | None = None, file_name: str | None = None, **meta) -> None:
    """Write one sprite. Every frame is a Canvas of the real size of the piece;
    it is placed in the top-left corner of a canvas padded to multiples of 16."""
    w, h = frames[0].width, frames[0].height
    padded = []
    for frame in frames:
        assert (frame.width, frame.height) == (w, h)
        big = Canvas(pad16(w), pad16(h))
        for y in range(h):
            for x in range(w):
                big.cells[y][x] = frame.cells[y][x]
        padded.append(big.rows())
    sprite = from_pixels(sprite_id, "ui", padded, [], variants)
    sprite.save(OUT / f"{file_name or sprite_id.replace('ui.', '', 1)}.sprite")
    outputs = [sprite_id] + [f"{sprite_id}@{v}" for v in (variants or {})]
    for out in outputs:
        entry = {"region": [0, 0, w, h]}
        if nine:
            entry["nine_slice"] = list(nine)  # left, top, right, bottom margins
        if len(frames) > 1:
            entry["frames"] = len(frames)
        entry.update(meta)
        SLICES[out] = entry


def write_slices() -> None:
    path = OUT / "ui_slices.json"
    data = {
        "_comment": "Real size of each interface piece inside its PNG (region x, y, w, h: the rest is "
                    "transparent padding to reach multiples of 16) and the 9-slice margins (left, top, "
                    "right, bottom) for StyleBoxTexture / NinePatchRect in Godot. Written by tools/art/gen_ui.py.",
        "pieces": dict(sorted(SLICES.items())),
    }
    path.write_text(json.dumps(data, indent=1, ensure_ascii=False) + "\n", encoding="utf-8", newline="\n")


# ------------------------------------------------------------------ shapes

def fill(c: Canvas, x0: int, y0: int, x1: int, y1: int, name: str) -> None:
    """Filled rectangle, corners inclusive."""
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            c.set(x, y, name)


def box(c: Canvas, x0: int, y0: int, x1: int, y1: int, name: str) -> None:
    """1 px rectangle outline, corners inclusive."""
    for x in range(x0, x1 + 1):
        c.set(x, y0, name)
        c.set(x, y1, name)
    for y in range(y0, y1 + 1):
        c.set(x0, y, name)
        c.set(x1, y, name)


def bevel(c: Canvas, x0: int, y0: int, x1: int, y1: int, light: str, dark: str) -> None:
    """Light on the top and left edges, dark on the bottom and right."""
    for x in range(x0, x1 + 1):
        c.set(x, y0, light)
        c.set(x, y1, dark)
    for y in range(y0 + 1, y1):
        c.set(x0, y, light)
        c.set(x1, y, dark)


def round_corners(c: Canvas, x0: int, y0: int, x1: int, y1: int, r: int = 1, name: str = CLEAR) -> None:
    """Cut the corners of a rectangle (r = 1: one pixel, r = 2: a 3-pixel bite)."""
    cut = {1: [(0, 0)], 2: [(0, 0), (1, 0), (0, 1)], 3: [(0, 0), (1, 0), (2, 0), (0, 1), (1, 1), (0, 2)]}[r]
    for dx, dy in cut:
        c.set(x0 + dx, y0 + dy, name)
        c.set(x1 - dx, y0 + dy, name)
        c.set(x0 + dx, y1 - dy, name)
        c.set(x1 - dx, y1 - dy, name)


def rivet(c: Canvas, x: int, y: int, ramp=B) -> None:
    """A 2 x 2 rivet head with a 1 px dark rim below and right: light top-left."""
    c.set(x, y, ramp(5))
    c.set(x + 1, y, ramp(4))
    c.set(x, y + 1, ramp(4))
    c.set(x + 1, y + 1, ramp(2))
    c.set(x + 2, y + 1, OUTLINE)
    c.set(x + 1, y + 2, OUTLINE)
    c.set(x + 2, y + 2, OUTLINE)


def small_rivet(c: Canvas, x: int, y: int, ramp=B) -> None:
    c.set(x, y, ramp(4))
    c.set(x + 1, y, ramp(2))
    c.set(x, y + 1, ramp(2))
    c.set(x + 1, y + 1, OUTLINE)


def disc(c: Canvas, cx: float, cy: float, r: float, name: str) -> None:
    for y in range(int(cy - r - 1), int(cy + r + 2)):
        for x in range(int(cx - r - 1), int(cx + r + 2)):
            if (x + 0.5 - cx) ** 2 + (y + 0.5 - cy) ** 2 <= r * r:
                c.set(x, y, name)


def ring(c: Canvas, cx: float, cy: float, r_out: float, r_in: float, shade) -> None:
    """Ring between two radii. `shade(angle_deg, t)` gives the colour; angle 0 = right,
    90 = down; t from 0 (inner edge) to 1 (outer edge)."""
    for y in range(int(cy - r_out - 1), int(cy + r_out + 2)):
        for x in range(int(cx - r_out - 1), int(cx + r_out + 2)):
            dx, dy = x + 0.5 - cx, y + 0.5 - cy
            d = math.hypot(dx, dy)
            if r_in <= d <= r_out:
                angle = math.degrees(math.atan2(dy, dx)) % 360
                t = (d - r_in) / max(0.001, r_out - r_in)
                name = shade(angle, t)
                if name:
                    c.set(x, y, name)


def lit(angle: float) -> float:
    """How much a surface facing `angle` (screen degrees) faces the light at the top left:
    1 = towards the light, -1 = away from it."""
    return math.cos(math.radians(angle - 225))


def clear_disc(c: Canvas, cx: float, cy: float, r: float) -> None:
    disc(c, cx, cy, r, CLEAR)


def stamp(c: Canvas, x: int, y: int, pattern: list[str] | str, colors: dict[str, str]) -> None:
    if isinstance(pattern, str):
        pattern = pattern.split()
    c.stamp(x, y, pattern, colors)


def outline_shape(c: Canvas, name: str = OUTLINE, diagonal: bool = False) -> None:
    """Add a 1 px outline around every opaque pixel (on transparent pixels only)."""
    cells = c.cells
    h, w = c.height, c.width
    add = []
    steps = [(1, 0), (-1, 0), (0, 1), (0, -1)]
    if diagonal:
        steps += [(1, 1), (1, -1), (-1, 1), (-1, -1)]
    for y in range(h):
        for x in range(w):
            if cells[y][x] != CLEAR:
                continue
            for dx, dy in steps:
                nx, ny = x + dx, y + dy
                if 0 <= nx < w and 0 <= ny < h and cells[ny][nx] not in (CLEAR, SHADOW, name):
                    add.append((x, y))
                    break
    for x, y in add:
        cells[y][x] = name


def mirror_x(c: Canvas) -> Canvas:
    out = Canvas(c.width, c.height)
    out.cells = [row[::-1] for row in c.cells]
    return out


def recolor(c: Canvas, mapping: dict[str, str]) -> Canvas:
    out = c.copy()
    out.cells = [[mapping.get(n, n) for n in row] for row in out.cells]
    return out


def paste(dst: Canvas, src: Canvas, x: int, y: int) -> None:
    for sy in range(src.height):
        for sx in range(src.width):
            name = src.cells[sy][sx]
            if name != CLEAR:
                dst.set(x + sx, y + sy, name)


# ------------------------------------------------------------------ recurring parts

def wood_panel(c: Canvas, x0: int, y0: int, x1: int, y1: int, base: int = 1, seed: int = 0) -> None:
    """Dark wood face with a few short grain strokes (broken, never full lines)."""
    fill(c, x0, y0, x1, y1, W(base))
    rows = list(range(y0 + 2, y1 - 1, 3))
    for i, y in enumerate(rows):
        x = x0 + 2 + ((i * 7 + seed * 5) % 9)
        while x < x1 - 3:
            length = 3 + (x * 3 + y + seed) % 5
            for k in range(length):
                if x + k < x1 - 1:
                    c.set(x + k, y, W(base + 1) if (i + seed) % 2 else W(base - 1 if base > 0 else 0))
            x += length + 6 + (x + y * 5 + seed) % 7


def slot_recess(c: Canvas, x0: int, y0: int, size: int, inner: str = W(1)) -> None:
    """Square hole for an icon: dark rim, inner shadow on top and left (it is sunken)."""
    x1, y1 = x0 + size - 1, y0 + size - 1
    fill(c, x0, y0, x1, y1, inner)
    box(c, x0, y0, x1, y1, OUTLINE)
    for x in range(x0 + 1, x1):
        c.set(x, y0 + 1, W(0))
    for y in range(y0 + 1, y1):
        c.set(x0 + 1, y, W(0))
