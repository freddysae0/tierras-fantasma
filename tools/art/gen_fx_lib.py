"""Shared helpers for the effects (catalog section 8, fx.*).

Effects are short animations (4 to 8 frames at 12 fps): every frame is a
Canvas of palette names, and all the frames go into one sprite separated by
"~~~" (one PNG per frame, fx.hit@slash#0 ... #3). Colors are luminous and
never black (the darkest step of each fx ramp is a saturated mid tone).

The shapes are drawn with a few primitives that think in bands, not in
gradients: a disc of radius r painted from the outside in with lighter and
lighter steps gives the "toon" glow of LPC effects without noise.
"""

from __future__ import annotations

import math
import random

from canvas import Canvas
from sprite import REPO, from_pixels

OUT = REPO / "art" / "sprites" / "fx"


def new(width: int, height: int, wrap: bool = False) -> Canvas:
    return Canvas(width, height, wrap=wrap)


def disc(c: Canvas, cx: float, cy: float, r: float, name: str, ry: float | None = None) -> None:
    """Filled circle (or ellipse with ry) centred on a pixel or between pixels."""
    ry = r if ry is None else ry
    if r <= 0 or ry <= 0:
        return
    for y in range(math.floor(cy - ry - 1), math.ceil(cy + ry + 2)):
        for x in range(math.floor(cx - r - 1), math.ceil(cx + r + 2)):
            if ((x - cx) / r) ** 2 + ((y - cy) / ry) ** 2 <= 1.0:
                c.set(x, y, name)


def glow(c: Canvas, cx: float, cy: float, bands: list[tuple[float, str]], squash: float = 1.0) -> None:
    """Concentric discs from the largest to the smallest: [(radius, color), ...]."""
    for r, name in sorted(bands, key=lambda b: -b[0]):
        disc(c, cx, cy, r, name, r * squash)


def ring(c: Canvas, cx: float, cy: float, r: float, width: float, name: str, squash: float = 1.0,
         gaps: list[tuple[float, float]] | None = None) -> None:
    """A ring of the given width; gaps are (start, end) angles in degrees left open."""
    for y in range(math.floor(cy - r * squash - 2), math.ceil(cy + r * squash + 3)):
        for x in range(math.floor(cx - r - 2), math.ceil(cx + r + 3)):
            dx, dy = x - cx, (y - cy) / squash
            d = math.hypot(dx, dy)
            if r - width <= d <= r:
                if gaps:
                    a = math.degrees(math.atan2(dy, dx)) % 360
                    if any(_in_arc(a, g0, g1) for g0, g1 in gaps):
                        continue
                c.set(x, y, name)


def _in_arc(a: float, start: float, end: float) -> bool:
    start, end = start % 360, end % 360
    return start <= a <= end if start <= end else a >= start or a <= end


def line(c: Canvas, x0: float, y0: float, x1: float, y1: float, name: str) -> None:
    steps = max(abs(round(x1) - round(x0)), abs(round(y1) - round(y0)), 1)
    for i in range(steps + 1):
        t = i / steps
        c.set(round(x0 + (x1 - x0) * t), round(y0 + (y1 - y0) * t), name)


def thick_line(c: Canvas, x0: float, y0: float, x1: float, y1: float, width: float, name: str) -> None:
    length = math.hypot(x1 - x0, y1 - y0)
    for y in range(math.floor(min(y0, y1) - width - 1), math.ceil(max(y0, y1) + width + 2)):
        for x in range(math.floor(min(x0, x1) - width - 1), math.ceil(max(x0, x1) + width + 2)):
            if length == 0:
                d = math.hypot(x - x0, y - y0)
            else:
                t = max(0.0, min(1.0, ((x - x0) * (x1 - x0) + (y - y0) * (y1 - y0)) / length ** 2))
                d = math.hypot(x - (x0 + (x1 - x0) * t), y - (y0 + (y1 - y0) * t))
            if d <= width / 2:
                c.set(x, y, name)


def rim(c: Canvas, name: str) -> None:
    """Outline what is drawn, on the clear pixels around it."""
    drawn = [[c.get(x, y) != "clear" for x in range(c.width)] for y in range(c.height)]
    for y in range(c.height):
        for x in range(c.width):
            if not drawn[y][x] and any(0 <= x + i < c.width and 0 <= y + j < c.height and drawn[y + j][x + i]
                                       for i, j in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                c.set(x, y, name)


def sparkle(c: Canvas, x: int, y: int, size: int, core: str, arm: str) -> None:
    """A plus-shaped twinkle: size 0 = one pixel, 1 = 3 x 3 plus, 2 = 5 x 5 plus."""
    if size >= 1:
        for d in range(1, size + 1):
            name = arm if d == size else core
            for dx, dy in ((d, 0), (-d, 0), (0, d), (0, -d)):
                c.set(x + dx, y + dy, name)
    c.set(x, y, core)


def star(c: Canvas, cx: float, cy: float, inner: float, outer: float, points: int, name: str,
         turn: float = 0.0) -> None:
    """A star with sharp points: the radius swells toward each point."""
    for y in range(math.floor(cy - outer - 1), math.ceil(cy + outer + 2)):
        for x in range(math.floor(cx - outer - 1), math.ceil(cx + outer + 2)):
            dx, dy = x - cx, y - cy
            a = math.atan2(dy, dx) - math.radians(turn)
            reach = inner + (outer - inner) * max(0.0, math.cos(points * a / 2) ** 2) ** 6
            if math.hypot(dx, dy) <= reach:
                c.set(x, y, name)


def save(sprite_id: str, name: str, frames: list[Canvas], tags=(), variants=None) -> int:
    """Write one sprite with all its frames; returns the number of PNGs it makes."""
    sprite = from_pixels(sprite_id, "fx", [f.rows() for f in frames], tags, variants)
    sprite.save(OUT / f"{name}.sprite")
    return len(frames) * (1 + len(variants or {}))


def rng(seed: str) -> random.Random:
    return random.Random(seed)
