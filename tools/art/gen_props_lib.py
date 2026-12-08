"""Drawing helpers shared by the prop generators (gen_props_*.py).

The props (catalog sections 3.4 and 3.5) are objects seen from above at about
60 degrees, like the LPC base set: light from above and a little from the
left, block shading (3-4 shades per material), an outline in the darkest shade
of each material (never black) and a cast shadow in the "shadow" color on the
ground, a little to the right.

A piece is drawn in layers: each part (a barrel body, a lid, a hoop) goes on
its own Canvas, gets its outline, and is composed over the piece. The shadow
goes first, so the object covers it.
"""

from __future__ import annotations

import math
import random
import zlib

from canvas import Canvas
from sprite import REPO, Palette, from_pixels

SPRITES = REPO / "art" / "sprites"
CLEAR = "clear"
SHADOW = "shadow"
ROUND = 0.96  # a little under 1: ellipses without one-pixel nubs at their tips
_RAMPS = Palette.load().ramps


def rng_for(name: str) -> random.Random:
    return random.Random(zlib.crc32(name.encode()))


# ------------------------------------------------------------------ colors

def ramp(name: str) -> str:
    return name.partition(".")[0]


def level(name: str) -> int:
    return int(name.partition(".")[2])


def shade(name: str, step: int) -> str:
    """The same material, `step` shades lighter (+) or darker (-), clamped."""
    if name in (CLEAR, SHADOW):
        return name
    r = ramp(name)
    return f"{r}.{max(0, min(len(_RAMPS[r]) - 1, level(name) + step))}"


def top(r: str) -> int:
    return len(_RAMPS[r]) - 1


# ------------------------------------------------------------------ layers

def layer(w: int, h: int) -> Canvas:
    return Canvas(w, h, CLEAR)


def rect(c: Canvas, x: int, y: int, w: int, h: int, name: str) -> None:
    for yy in range(y, y + h):
        for xx in range(x, x + w):
            c.set(xx, yy, name)


def ellipse(c: Canvas, cx: float, cy: float, rx: float, ry: float, name: str) -> None:
    """Filled ellipse centred on (cx, cy); use .5 centres for even widths."""
    for y in range(math.floor(cy - ry), math.ceil(cy + ry) + 1):
        for x in range(math.floor(cx - rx), math.ceil(cx + rx) + 1):
            if ((x + 0.5 - cx) / rx) ** 2 + ((y + 0.5 - cy) / ry) ** 2 <= ROUND:
                c.set(x, y, name)


def poly(c: Canvas, points: list[tuple[float, float]], name: str) -> None:
    """Filled polygon (scanline, pixel centres)."""
    ys = [p[1] for p in points]
    for y in range(math.floor(min(ys)), math.ceil(max(ys)) + 1):
        yc = y + 0.5
        xs = []
        for (x0, y0), (x1, y1) in zip(points, points[1:] + points[:1]):
            if (y0 <= yc < y1) or (y1 <= yc < y0):
                xs.append(x0 + (yc - y0) * (x1 - x0) / (y1 - y0))
        xs.sort()
        for a, b in zip(xs[::2], xs[1::2]):
            for x in range(math.ceil(a - 0.5), math.floor(b - 0.5) + 1):
                c.set(x, y, name)


def line(c: Canvas, points: list[tuple[int, int]], name: str) -> None:
    c.line(points, name)


def opaque(name: str | None) -> bool:
    return name not in (None, CLEAR, SHADOW)


def outline(c: Canvas, darken: int | None = None, only: set[str] | None = None) -> Canvas:
    """Turn the rim of the shape into its darkest shade (or `darken` steps darker).

    A pixel is on the rim when one of its 4 neighbours is empty. Returns c.
    """
    rim = []
    for y in range(c.height):
        for x in range(c.width):
            n = c.get(x, y)
            if not opaque(n) or (only and ramp(n) not in only):
                continue
            if any(not opaque(c.get(x + dx, y + dy)) for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                rim.append((x, y, n))
    for x, y, n in rim:
        c.set(x, y, f"{ramp(n)}.0" if darken is None else shade(n, darken))
    return c


def compose(dst: Canvas, src: Canvas, ox: int = 0, oy: int = 0) -> Canvas:
    for y in range(src.height):
        for x in range(src.width):
            n = src.cells[y][x]
            if n == CLEAR:
                continue
            if n == SHADOW and opaque(dst.get(x + ox, y + oy)):
                continue  # a shadow never darkens the object itself
            dst.set(x + ox, y + oy, n)
    return dst


def shadow_ellipse(c: Canvas, cx: float, cy: float, rx: float, ry: float) -> None:
    for y in range(math.floor(cy - ry), math.ceil(cy + ry) + 1):
        for x in range(math.floor(cx - rx), math.ceil(cx + rx) + 1):
            if ((x + 0.5 - cx) / rx) ** 2 + ((y + 0.5 - cy) / ry) ** 2 <= ROUND and not opaque(c.get(x, y)):
                c.set(x, y, SHADOW)


def cast_shadow(c: Canvas, dx: int = 2, dy: int = 1, below: int = 0) -> None:
    """A copy of the object's own outline, offset down-right, as ground shadow.

    `below`: only rows at or under this y cast shadow (the foot of the object).
    """
    spots = []
    for y in range(below, c.height):
        for x in range(c.width):
            if opaque(c.get(x, y)):
                spots.append((x + dx, y + dy))
    for x, y in spots:
        if 0 <= x < c.width and 0 <= y < c.height and not opaque(c.get(x, y)):
            c.set(x, y, SHADOW)


def cylinder_level(x: int, x0: int, w: int, levels: list[int]) -> int:
    """Shade of column x across a vertical cylinder from x0 to x0+w-1.

    `levels` goes from the left rim to the right rim (e.g. [2, 4, 3, 2, 1]):
    lit a little left of the centre, dark on the right.
    """
    t = (x - x0 + 0.5) / w
    return levels[min(len(levels) - 1, int(t * len(levels)))]


LIGHT = (-0.45, -0.62, 0.64)  # from above, a little from the left, towards the viewer


def lit_level(nx: float, ny: float, lo: int, hi: int, light=LIGHT) -> int:
    """Block shading of a surface whose normal points (nx, ny, nz) on screen."""
    nz = math.sqrt(max(0.0, 1 - nx * nx - ny * ny))
    d = max(0.0, nx * light[0] + ny * light[1] + nz * light[2])
    steps = hi - lo + 1
    return lo + min(steps - 1, int(d ** 1.3 * steps))


def blob(c: Canvas, cx: float, cy: float, rx: float, ry: float, r: str, lo: int, hi: int,
         light=LIGHT) -> None:
    """A rounded mass (a sack, a bush of hay, a stone) shaded like a lit dome."""
    for y in range(math.floor(cy - ry), math.ceil(cy + ry) + 1):
        for x in range(math.floor(cx - rx), math.ceil(cx + rx) + 1):
            nx, ny = (x + 0.5 - cx) / rx, (y + 0.5 - cy) / ry
            if nx * nx + ny * ny <= 1.0:
                c.set(x, y, f"{r}.{lit_level(nx, ny, lo, hi, light)}")


def mirror(c: Canvas) -> Canvas:
    out = c.copy()
    out.cells = [row[::-1] for row in c.cells]
    return out


def flip_v(c: Canvas) -> Canvas:
    out = c.copy()
    out.cells = [row[:] for row in c.cells[::-1]]
    return out


# ------------------------------------------------------------------ common parts

def post(c: Canvas, x: int, y0: int, y1: int, w: int = 3, r: str = "wood", cap: bool = True) -> None:
    """A vertical post or pole: lit on the left, dark on the right, a lighter top."""
    p = layer(c.width, c.height)
    for y in range(y0, y1 + 1):
        for i in range(w):
            lv = 4 if i == 0 and w > 1 else 2 if i == w - 1 and w > 2 else 3
            p.set(x + i, y, f"{r}.{lv}")
    if cap:
        for i in range(w):
            p.set(x + i, y0, f"{r}.5" if r in _RAMPS and len(_RAMPS[r]) > 5 else f"{r}.4")
    outline(p)
    compose(c, p)


def flame(c: Canvas, cx: float, yb: int, h: int, w: float, f: int, frames: int = 4, r: str = "fire") -> None:
    """A flame standing on (cx, yb), h tall: it sways and flickers frame by frame.

    Layers from the outside in: dark red, orange, yellow, and a white core low down.
    """
    t = f / frames
    sway = 1.3 * math.sin(2 * math.pi * t)
    hh = h + (0, 1, -1, 1, 0, -1)[f % 6]
    rows = []
    for y in range(yb - hh, yb + 1):
        u = (yb - y) / hh                       # 0 at the base, 1 at the tip
        half = (w / 2) * (math.sqrt(max(0.0, 1 - u)) if u > 0.25 else math.sqrt(1 - ((0.25 - u) / 0.35) ** 2))
        rows.append((y, u, cx + sway * u * u, half))
    for y, u, mid, half in rows:
        for x in range(math.floor(mid - half), math.ceil(mid + half)):
            d = abs(x + 0.5 - mid) / max(0.5, half)
            lv = 1 if d > 0.72 else 2 if d > 0.4 or u > 0.7 else 3 if u > 0.4 or d > 0.18 else 4
            c.set(x, y, f"{r}.{lv + 1}" if r == "fire" else f"{r}.{lv}")
    if f % 2 == 0:  # a spark leaves the tip
        c.set(round(cx + sway * 1.6), yb - hh - 2 - f % 3, f"{r}.4")


def smoke_puff(c: Canvas, cx: float, cy: float, r: float, lo: int = 2, hi: int = 4, ramp_name: str = "rock") -> None:
    """A round puff of smoke, lit from the upper left."""
    blob(c, cx, cy, r, r * 0.9, ramp_name, lo, hi)


def planks(c: Canvas, x: int, y: int, w: int, h: int, r: str = "wood", horizontal: bool = True,
           base: int = 3, gap: int = 4, seed: str = "planks") -> None:
    """A top surface of planks: short end joints, never one long line (it reads as grain)."""
    rng = rng_for(seed)
    rect(c, x, y, w, h, f"{r}.{base}")
    if horizontal:
        for yy in range(y + gap - 1, y + h - 1, gap):
            for xx in range(x, x + w):
                c.set(xx, yy, f"{r}.{base - 1}")
        for yy in range(y, y + h, gap):
            joint = x + rng.randrange(3, max(4, w - 3))
            for k in range(gap - 1):
                c.set(joint, yy + k, f"{r}.{base - 1}")
            c.set(x + rng.randrange(1, max(2, w - 1)), yy, f"{r}.{base + 1}")
            c.set(x + rng.randrange(1, max(2, w - 1)), yy, f"{r}.{base + 1}")
    else:
        for xx in range(x + gap - 1, x + w - 1, gap):
            for yy in range(y, y + h):
                c.set(xx, yy, f"{r}.{base - 1}")
        for xx in range(x, x + w, gap):
            joint = y + rng.randrange(2, max(3, h - 2))
            for k in range(gap - 1):
                c.set(xx + k, joint, f"{r}.{base - 1}")


# ------------------------------------------------------------------ writing

def write(sprite_id: str, frames: list[Canvas], folder: str, name: str, kind: str = "object",
          tags=(), collision: str = "", variants: dict | None = None) -> None:
    sprite = from_pixels(sprite_id, kind, [f.rows() for f in frames], tags, variants, collision)
    sprite.save(SPRITES / folder / f"{name}.sprite")
