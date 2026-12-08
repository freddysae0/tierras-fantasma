"""Shared drawing tools for the nature generators (catalog section 2).

The nature pieces are not drawn from text patterns but from simple volumes
that are lit from above and a little from the left, then quantized into a few
flat bands of one ramp (the LPC "toon" shading):

  - a tree crown is a pile of leaf clumps (rough ellipses); each clump has its
    own light side and shadow side, so the crown reads as clustered leaves;
  - a pine is a stack of drooping tiers;
  - a rock is a rough ellipse cut into facets (each facet takes one band).

Every volume is a Shape with `contains(x, y)` and `normal(x, y)`. `shade()`
paints the shapes of one piece in order (later shapes are in front), adds the
small leaf scales that break the bands into clusters, darkens the gaps
between clumps, outlines the silhouette with the darkest shade of its own
ramp and removes stray single pixels (the quality checks call them noise).

Ramps whose name ends in "cap" repeat the colors of the main ramp on the
top-facing parts, so a palette variant can put snow only on top.
"""

from __future__ import annotations

import math
import random
import zlib
from dataclasses import dataclass, field

from canvas import Canvas
from sprite import REPO, from_pixels

SPRITES = REPO / "art" / "sprites" / "nature"
CLEAR = "clear"
SHADOW = "shadow"

# Light from above, a little from the left and towards the viewer.
_L = (-0.45, -0.8, 0.55)
_n = math.sqrt(sum(v * v for v in _L))
LIGHT = tuple(v / _n for v in _L)


def rng_for(name: str) -> random.Random:
    return random.Random(zlib.crc32(name.encode()))


def hash01(*values: int) -> float:
    """Deterministic pseudo-random number in [0, 1) for a grid cell."""
    return (zlib.crc32(",".join(str(v) for v in values).encode()) % 10007) / 10007


def name(ramp: str, index: int) -> str:
    return f"{ramp}.{max(0, min(5, index))}"


def ramp_of(cell: str) -> str:
    return cell.partition(".")[0]


def index_of(cell: str) -> int:
    return int(cell.partition(".")[2])


def normalize(x: float, y: float, z: float) -> tuple[float, float, float]:
    n = math.sqrt(x * x + y * y + z * z) or 1.0
    return x / n, y / n, z / n


# ------------------------------------------------------------------ shapes

@dataclass
class Blob:
    """A rough ellipse: a leaf clump, a bush, a rock body.

    The edge is scalloped (`bumps` round lobes with notches between them), so
    a clump of leaves does not look like a smooth ball.
    """
    cx: float
    cy: float
    rx: float
    ry: float
    seed: int = 0
    bumps: float = 0.0       # depth of the scallops, 0 = smooth
    lobe: float = 5.0        # approximate width of one scallop in pixels
    flat_bottom: float = 9.0  # rocks: cut the ellipse at cy + flat_bottom * ry

    def _radius(self, angle: float) -> float:
        if not self.bumps:
            return 1.0
        k = max(3, round(2 * math.pi * (self.rx + self.ry) / 2 / self.lobe))
        phase = hash01(self.seed, 1) * 6.283
        wave = abs(math.sin(k * angle / 2 + phase))
        return 1.0 - self.bumps + self.bumps * wave ** 0.5

    def distance(self, x: float, y: float) -> float:
        dx, dy = (x - self.cx) / self.rx, (y - self.cy) / self.ry
        return math.sqrt(dx * dx + dy * dy) / self._radius(math.atan2(dy, dx))

    def contains(self, x: float, y: float) -> bool:
        if (y - self.cy) / self.ry > self.flat_bottom:
            return False
        return self.distance(x + 0.5, y + 0.5) <= 1.0

    def normal(self, x: float, y: float) -> tuple[float, float, float]:
        dx, dy = (x + 0.5 - self.cx) / self.rx, (y + 0.5 - self.cy) / self.ry
        d2 = min(dx * dx + dy * dy, 0.98)
        return normalize(dx, dy, math.sqrt(1 - d2))


@dataclass
class Tier:
    """One drooping layer of a conifer: narrow on top, wide and toothed below."""
    cx: float
    top: float
    bottom: float
    half: float           # half width at the bottom
    teeth: int = 5        # points along the lower edge
    seed: int = 0
    droop: float = 3.0    # how much the sides hang lower than the middle

    def _lower_edge(self, x: float) -> float:
        u = (x - self.cx) / self.half
        tooth = abs(math.sin((u + 1) * self.teeth * math.pi / 2 + hash01(self.seed) * 0.6
                             + 0.5 * math.sin(u * 7.3 + self.seed)))
        return self.bottom + self.droop * u * u - 2.5 * (1 - tooth) + 1.0

    def contains(self, x: float, y: float) -> bool:
        x, y = x + 0.5, y + 0.5
        if y < self.top:
            return False
        t = (y - self.top) / max(1.0, self.bottom - self.top)
        width = self.half * min(1.0, 0.18 + t * 0.95)
        return abs(x - self.cx) <= width and y <= self._lower_edge(x)

    def normal(self, x: float, y: float) -> tuple[float, float, float]:
        x, y = x + 0.5, y + 0.5
        u = max(-1.0, min(1.0, (x - self.cx) / self.half))
        above_edge = self._lower_edge(x) - y
        # the upper surface of the bough faces up; its last pixels are the underside
        ny = 0.65 if above_edge < 2.5 else -0.3
        return normalize(u * 0.9, ny, 0.6)


@dataclass
class Facets:
    """Wraps a shape and flattens its normals into facets (Voronoi cells), so
    a rock is lit as a few flat planes instead of a smooth ball."""
    shape: object
    seeds: list[tuple[float, float]] = field(default_factory=list)

    def contains(self, x, y):
        return self.shape.contains(x, y)

    def cell(self, x, y) -> int:
        return min(range(len(self.seeds)),
                   key=lambda i: (self.seeds[i][0] - x) ** 2 + (self.seeds[i][1] - y) ** 2)

    def normal(self, x, y):
        sx, sy = self.seeds[self.cell(x, y)]
        return self.shape.normal(sx, sy)


def facet_seeds(rng: random.Random, shape, box: tuple[int, int, int, int], count: int) -> list[tuple[float, float]]:
    x0, y0, x1, y1 = box
    seeds = []
    tries = 0
    while len(seeds) < count and tries < 4000:
        tries += 1
        x, y = rng.uniform(x0, x1), rng.uniform(y0, y1)
        if shape.contains(int(x), int(y)):
            seeds.append((x, y))
    return seeds


# ------------------------------------------------------------------ shading

# Brightness thresholds -> ramp index (1 deep shade ... 5 highlight).
BANDS = ((-0.05, 1), (0.28, 2), (0.55, 3), (0.80, 4), (9.0, 5))


def band(value: float, bands=BANDS) -> int:
    for limit, index in bands:
        if value < limit:
            return index
    return bands[-1][1]


def leaf_scale(x: int, y: int, w: int = 6, h: int = 4, seed: int = 0) -> float:
    """Small staggered scales (one per leaf group): lighter on top of each
    scale and darker below, so the band borders break into leaf shapes."""
    # each leaf group is a jittered point; a pixel belongs to the nearest one
    # and is lit as a tiny ball around it (lighter towards the top-left)
    gx, gy = math.floor(x / w), math.floor(y / h)
    best = None
    for j in range(gy - 1, gy + 2):
        for i in range(gx - 1, gx + 2):
            px = (i + 0.15 + 0.7 * hash01(seed, i, j, 1)) * w
            py = (j + 0.15 + 0.7 * hash01(seed, i, j, 2)) * h
            d = ((x + 0.5 - px) / w) ** 2 + ((y + 0.5 - py) / h) ** 2
            if best is None or d < best[0]:
                best = (d, px, py, i, j)
    _d, px, py, i, j = best
    dx, dy = (x + 0.5 - px) / w, (y + 0.5 - py) / h
    return -(dx * 0.55 + dy * 1.0) * 1.1 + (hash01(seed, i, j, 3) - 0.5) * 0.35


@dataclass
class Style:
    ramp: str
    cap: str | None = None       # ramp for the top-facing lit parts (snow variants)
    leafy: float = 0.0           # strength of the leaf scales
    scale_w: int = 6
    scale_h: int = 4
    global_shape: object = None  # a big shape that adds an overall sphere light
    global_mix: float = 0.45
    bands: tuple = BANDS
    outline: int = 0             # ramp index of the silhouette
    gaps: bool = True            # dark line where a back clump meets a front one
    cap_limit: float = -0.3      # normal.y below this (facing up) gets the cap ramp
    offset: float = 0.0          # overall brighter (+) or darker (-)


def shade(c: Canvas, shapes: list, style: Style, seed: int = 0, mask: Canvas | None = None) -> Canvas:
    """Paint `shapes` (later = in front) on `c` with the given style.
    Returns a canvas with the owner index of every painted pixel (for later passes)."""
    owner = [[-1] * c.width for _ in range(c.height)]
    for y in range(c.height):
        for x in range(c.width):
            for i in range(len(shapes) - 1, -1, -1):
                if shapes[i].contains(x, y):
                    owner[y][x] = i
                    break
    painted = []
    for y in range(c.height):
        for x in range(c.width):
            i = owner[y][x]
            if i < 0:
                continue
            nx, ny, nz = shapes[i].normal(x, y)
            if style.global_shape is not None:
                gx, gy, gz = style.global_shape.normal(x, y)
                m = style.global_mix
                nx, ny, nz = normalize(nx * (1 - m) + gx * m, ny * (1 - m) + gy * m, nz * (1 - m) + gz * m)
            value = nx * LIGHT[0] + ny * LIGHT[1] + nz * LIGHT[2] + style.offset
            if style.leafy:
                value += style.leafy * leaf_scale(x, y, style.scale_w, style.scale_h, seed + i * 7)
            if style.gaps:   # a clump in front, just below, shades this one
                for dy, dark in ((1, 0.45), (2, 0.38), (3, 0.22), (4, 0.1)):
                    if y + dy < c.height and owner[y + dy][x] > i:
                        value -= dark
                        break
            index = band(value, style.bands)
            ramp = style.ramp
            if style.cap and ny < style.cap_limit and index >= 3:
                ramp = style.cap
            c.set(x, y, name(ramp, index))
            painted.append((x, y))
    despeckle(c, set(painted))
    if style.outline is not None:
        for x, y in painted:
            if any(owner[y + dy][x + dx] < 0 if 0 <= x + dx < c.width and 0 <= y + dy < c.height else True
                   for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                c.set(x, y, name(ramp_of(c.get(x, y)) if not ramp_of(c.get(x, y)).endswith("cap") else style.ramp,
                                 style.outline))
    return owner


def despeckle(c: Canvas, only: set | None = None) -> None:
    """Replace single pixels that differ from all 4 neighbours by the most
    common neighbour (LPC is shaded in blocks, not in speckles)."""
    for _ in range(2):
        changes = []
        for y in range(1, c.height - 1):
            for x in range(1, c.width - 1):
                if only is not None and (x, y) not in only:
                    continue
                here = c.get(x, y)
                if here in (CLEAR, SHADOW):
                    continue
                near = [c.get(x + 1, y), c.get(x - 1, y), c.get(x, y + 1), c.get(x, y - 1)]
                if any(n in (CLEAR, SHADOW) for n in near) or here in near:
                    continue
                best = max(sorted(set(near)), key=near.count)
                changes.append((x, y, best))
        for x, y, v in changes:
            c.set(x, y, v)


def outline(c: Canvas, index: int = 0, skip: tuple[str, ...] = ()) -> None:
    """Darken every silhouette pixel to `index` of its own ramp."""
    edge = []
    for y in range(c.height):
        for x in range(c.width):
            v = c.get(x, y)
            if v in (CLEAR, SHADOW) or ramp_of(v) in skip:
                continue
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                n = c.get(x + dx, y + dy)
                if n is None or n in (CLEAR, SHADOW):
                    edge.append((x, y, v))
                    break
    for x, y, v in edge:
        c.set(x, y, name(ramp_of(v), min(index, index_of(v))))


def shadow_ellipse(c: Canvas, cx: float, cy: float, rx: float, ry: float) -> None:
    """Cast shadow on the ground (#322125 at 60 %), only on empty pixels."""
    for y in range(int(cy - ry - 1), int(cy + ry + 2)):
        for x in range(int(cx - rx - 1), int(cx + rx + 2)):
            if ((x + 0.5 - cx) / rx) ** 2 + ((y + 0.5 - cy) / ry) ** 2 <= 1 and c.get(x, y) == CLEAR:
                c.set(x, y, SHADOW)


def under_shadow(c: Canvas, base: Canvas) -> None:
    """Put the shadow pixels of `base` under the pixels of `c` (where c is clear)."""
    for y in range(c.height):
        for x in range(c.width):
            if c.get(x, y) == CLEAR and base.get(x, y) == SHADOW:
                c.set(x, y, SHADOW)


def paint_over(dst: Canvas, src: Canvas, dx: int = 0, dy: int = 0) -> None:
    for y in range(src.height):
        for x in range(src.width):
            v = src.get(x, y)
            if v != CLEAR and not (v == SHADOW and dst.get(x + dx, y + dy) not in (CLEAR, None)):
                dst.set(x + dx, y + dy, v)


# ------------------------------------------------------------------ trunks and branches

def trunk(c: Canvas, cx: float, top: int, bottom: int, half: float, ramp: str = "wood",
          seed: int = 0, flare: int = 4, marks: bool = True, crown_shade: int = 5,
          mark_style: str = "fissure", shift: int = 0) -> None:
    """A standing trunk: a cylinder lit from the left, with short bark fissures
    (broken, never continuous lines) and a root flare at the foot."""
    rng = random.Random(seed)
    for y in range(top, bottom + 1):
        grow = max(0, y - (bottom - flare))
        h = half + grow * 0.9
        left, right = cx - h, cx + h
        for x in range(math.floor(left), math.ceil(right)):
            u = (x + 0.5 - cx) / max(h, 0.5)
            if abs(u) > 1:
                continue
            if u < -0.55:
                i = 4
            elif u < -0.05:
                i = 3
            elif u < 0.5:
                i = 2
            else:
                i = 1
            if y - top < crown_shade:      # the crown shades the top of the trunk
                i = max(1, i - 2)
            c.set(x, y, name(ramp, max(1, min(5, i + shift))))
    # roots: two or three bumps at the foot
    for side in (-1, 1):
        rx = cx + side * (half + flare * 0.9)
        for k in range(2):
            c.set(round(rx + side * k) - (1 if side > 0 else 0), bottom - k,
                  name(ramp, 2 if side < 0 else 1))
    if marks:
        width = int(half * 2)
        count = max(3, int((bottom - top) * width / 22))
        for _ in range(count):
            x = round(cx - half + 1 + rng.random() * max(1, width - 2))
            y = rng.randrange(top + crown_shade, max(top + crown_shade + 1, bottom - 3))
            length = rng.randint(4, 9) if mark_style == "fissure" else 2
            u = (x + 0.5 - cx) / max(half, 0.5)
            dark = 1
            xx = x
            for k in range(length):
                if k and rng.random() < 0.25:
                    xx += rng.choice((-1, 1))
                here = c.get(xx, y + k)
                if here in (CLEAR, None, SHADOW) or abs(xx + 0.5 - cx) > half - 1:
                    break
                c.set(xx, y + k, name(ramp, dark))
                if mark_style == "fissure" and u < 0.1:   # the lit lip of the fissure
                    left = c.get(xx - 1, y + k)
                    if left not in (CLEAR, None, SHADOW) and index_of(left) >= 2:
                        c.set(xx - 1, y + k, name(ramp, min(5, index_of(left) + 1)))


def thick_line(c: Canvas, x0: float, y0: float, x1: float, y1: float, w0: float, w1: float,
               ramp: str, owner: list | None = None) -> None:
    """A branch: a tapered stroke lit on its upper-left side."""
    length = max(1.0, math.hypot(x1 - x0, y1 - y0))
    steps = int(length * 2) + 1
    tx, ty = (x1 - x0) / length, (y1 - y0) / length
    px, py = -ty, tx  # perpendicular
    if px * LIGHT[0] + py * LIGHT[1] > 0:  # make (px, py) point towards the light
        px, py = -px, -py
    for s in range(steps + 1):
        t = s / steps
        x, y = x0 + (x1 - x0) * t, y0 + (y1 - y0) * t
        w = w0 + (w1 - w0) * t
        r = max(0.5, w / 2)
        for oy in range(math.floor(y - r - 1), math.ceil(y + r + 1)):
            for ox in range(math.floor(x - r - 1), math.ceil(x + r + 1)):
                d = (ox + 0.5 - x) * px + (oy + 0.5 - y) * py  # >0: lit side
                along = (ox + 0.5 - x) * tx + (oy + 0.5 - y) * ty
                if abs(along) > 0.75 or abs(d) > r:
                    continue
                u = d / r
                i = 4 if u > 0.45 else 3 if u > -0.1 else 2 if u > -0.6 else 1
                c.set(ox, oy, name(ramp, i))


# ------------------------------------------------------------------ small glyph helpers

def stamp(c: Canvas, x: int, y: int, glyph: list[str], colors: dict[str, str]) -> None:
    c.stamp(x, y, glyph, colors)


def save(sprite_id: str, path: str, frames: list[Canvas], tags=(), variants=None, collision: str = "",
         kind: str = "object") -> None:
    sprite = from_pixels(sprite_id, kind, [f.rows() for f in frames], tags, variants, collision)
    sprite.save(SPRITES / path)


def leaf(c: Canvas, x0: float, y0: float, angle: float, length: float, width: float, ramp: str,
         lit: int = 4, mid: int = 3, dark: int = 2) -> None:
    """A pointed leaf from (x0, y0) along `angle` (radians, 0 = right, -pi/2 = up).
    The half towards the light is `lit`, the other half `dark`, the midrib `mid`."""
    tx, ty = math.cos(angle), math.sin(angle)
    px, py = -ty, tx
    if px * LIGHT[0] + py * LIGHT[1] < 0:
        px, py = -px, -py
    r = int(length + width + 2)
    for y in range(int(y0) - r, int(y0) + r + 1):
        for x in range(int(x0) - r, int(x0) + r + 1):
            ax, ay = x + 0.5 - x0, y + 0.5 - y0
            along = ax * tx + ay * ty
            across = ax * px + ay * py
            if along < 0 or along > length:
                continue
            half = width / 2 * math.sin(math.pi * along / length) ** 0.8
            if abs(across) > half + 0.25:
                continue
            i = lit if across > 0.6 else dark if across < -0.6 else mid
            c.set(x, y, name(ramp, i))


def stroke(c: Canvas, points: list[tuple[float, float]], names: list[str]) -> None:
    """A 1 px line through points; the colour goes through `names` from start to end."""
    total = sum(math.hypot(x1 - x0, y1 - y0) for (x0, y0), (x1, y1) in zip(points, points[1:])) or 1
    done = 0.0
    for (x0, y0), (x1, y1) in zip(points, points[1:]):
        seg = math.hypot(x1 - x0, y1 - y0)
        steps = max(1, int(seg * 2))
        for s in range(steps + 1):
            t = s / steps
            k = min(len(names) - 1, int((done + seg * t) / total * len(names)))
            c.set(round(x0 + (x1 - x0) * t - 0.5), round(y0 + (y1 - y0) * t - 0.5), names[k])
        done += seg


def bend(x0: float, y0: float, x1: float, y1: float, sway: float, n: int = 4) -> list[tuple[float, float]]:
    """Points of a curved blade from its foot to its tip; `sway` bends it sideways."""
    return [(x0 + (x1 - x0) * t + sway * t * t, y0 + (y1 - y0) * t) for t in (i / n for i in range(n + 1))]
