"""A tiny 3D-to-pixel renderer for the creatures (catalog section 4).

Creatures are not drawn frame by frame: each one is a puppet made of
"capsules" (a segment with a radius at each end: a sphere when both ends
meet) and flat polygons (ears, wings, fins), posed by code. The renderer
looks at the puppet from the LPC camera (orthographic, from the front and a
bit from above), keeps the nearest surface in every pixel and paints it in
toon style:

  1. light from above and a little from the left, cut into 3-4 flat bands of
     the part's color ramp (shading by blocks, no gradients);
  2. a dark outline (index 0 of the part's ramp) around the silhouette, as LPC
     characters have, and a dark line where a part passes in front of another
     (a leg over the body), so the shapes read at 1x;
  3. lonely pixels left by the bands are merged with their neighbours;
  4. "dots" (eyes, noses, claws) are stamped last, only where visible;
  5. the cast shadow, an ellipse in the shadow color, goes under everything.

Because every direction and every frame comes from the same puppet, the four
directions stay consistent and the animation is smooth.

Coordinates of a puppet (local): x to the creature's right, y forward (where
it looks), z up; units are pixels. The renderer turns it to face one of the
four LPC directions (back, left, front, right).
"""

from __future__ import annotations

import math
from dataclasses import dataclass, field

import numpy as np

ELEVATION = math.radians(30)     # LPC: almost from the front, a bit from above
SIN_E, COS_E = math.sin(ELEVATION), math.cos(ELEVATION)
# light in camera space (x right, y up, z towards the viewer): above, a bit left
_L = (-0.42, 0.72, 0.55)
_n = math.sqrt(sum(c * c for c in _L))
LIGHT = tuple(c / _n for c in _L)

# where the light (-1..1) changes band, for ramps used with 2, 3 or 4 tones:
# a big lit area, a clear shade underneath and a small highlight on top
BAND_CUTS = {1: [], 2: [0.35], 3: [0.2, 0.7], 4: [0.1, 0.48, 0.8]}

# a part this much nearer than its neighbour gets a dark line between them
INNER_LINE_DEPTH = 1.4

DIRECTIONS = ("back", "left", "front", "right")   # LPC row order
FACING = {"back": (0.0, 1.0), "left": (-1.0, 0.0), "front": (0.0, -1.0), "right": (1.0, 0.0)}

Vec = tuple[float, float, float]


# ---------------------------------------------------------------- vector helpers

def add(a: Vec, b: Vec) -> Vec:
    return (a[0] + b[0], a[1] + b[1], a[2] + b[2])


def sub(a: Vec, b: Vec) -> Vec:
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def mul(a: Vec, k: float) -> Vec:
    return (a[0] * k, a[1] * k, a[2] * k)


def lerp(a: Vec, b: Vec, t: float) -> Vec:
    return (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t)


def length(a: Vec) -> float:
    return math.sqrt(a[0] ** 2 + a[1] ** 2 + a[2] ** 2)


def norm(a: Vec) -> Vec:
    n = length(a) or 1.0
    return (a[0] / n, a[1] / n, a[2] / n)


def cross(a: Vec, b: Vec) -> Vec:
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def rot_x(p: Vec, angle: float, pivot: Vec = (0, 0, 0)) -> Vec:
    """Pitch: turn around the creature's right axis (positive lifts the front)."""
    x, y, z = sub(p, pivot)
    c, s = math.cos(angle), math.sin(angle)
    return add((x, y * c - z * s, y * s + z * c), pivot)


def rot_y(p: Vec, angle: float, pivot: Vec = (0, 0, 0)) -> Vec:
    """Roll: turn around the forward axis (positive tips the top to the right)."""
    x, y, z = sub(p, pivot)
    c, s = math.cos(angle), math.sin(angle)
    return add((x * c + z * s, y, -x * s + z * c), pivot)


def rot_z(p: Vec, angle: float, pivot: Vec = (0, 0, 0)) -> Vec:
    """Yaw: turn around the vertical axis (positive turns to the left)."""
    x, y, z = sub(p, pivot)
    c, s = math.cos(angle), math.sin(angle)
    return add((x * c - y * s, x * s + y * c, z), pivot)


# ---------------------------------------------------------------- puppet parts

@dataclass
class Capsule:
    a: Vec
    b: Vec
    ra: float
    rb: float
    mat: str
    group: int = 0
    belly: str | None = None   # material for the surface that faces down (countershading)
    top_only: float | None = None  # keep only the surface whose normal points up more than this


@dataclass
class Poly:
    points: list[Vec]
    mat: str
    group: int = 0


@dataclass
class Dot:
    p: Vec
    color: str          # a palette name, e.g. "mob_eye.3"
    size: int = 1       # 1 = one pixel, 2 = 2x1 (horizontal), 4 = 2x2
    lift: float = 1.5   # how far in front of the surface it may be and still show
    free: bool = False  # may float in the air (sparks), not only on the body


@dataclass
class Puppet:
    """Everything one frame of a creature is made of."""
    parts: list = field(default_factory=list)
    dots: list[Dot] = field(default_factory=list)
    shadow: tuple[float, float, float, float] = (0, 0, 6, 8)   # cx, cy, half width, half length
    clip_below: float | None = None   # hide everything under this height (a creature in water)
    foam: str | None = None           # color of the line where the body meets the water
    # seen from the front or the back, a long body is shortened (like LPC
    # animals): the head stays on top instead of the back showing above it
    squash: float = 0.6
    squash_pivot: float | None = None   # local y in front of which nothing is shortened (the head)
    keep_in_cell: bool = False  # lying down: slide it up if its near side would leave the cell

    def cap(self, a, b, ra, rb=None, mat="body", group=0, belly=None, top_only=None):
        self.parts.append(Capsule(a, b, ra, ra if rb is None else rb, mat, group, belly, top_only))

    def ball(self, p, r, mat="body", group=0, belly=None):
        self.parts.append(Capsule(p, p, r, r, mat, group, belly))

    def poly(self, points, mat="body", group=0):
        self.parts.append(Poly(list(points), mat, group))

    def dot(self, p, color, size=1, lift=1.5, free=False):
        self.dots.append(Dot(p, color, size, lift, free))

    def chain(self, points, radii, mat="body", group=0, belly=None):
        for (p0, p1), (r0, r1) in zip(zip(points, points[1:]), zip(radii, radii[1:])):
            self.cap(p0, p1, r0, r1, mat, group, belly)

    def transform(self, fn) -> None:
        """Apply a point function to every part (pose the whole body)."""
        for part in self.parts:
            if isinstance(part, Capsule):
                part.a, part.b = fn(part.a), fn(part.b)
            else:
                part.points = [fn(p) for p in part.points]
        for dot in self.dots:
            dot.p = fn(dot.p)

    def scale(self, k: float) -> None:
        """Grow or shrink everything (big cells hold the same puppets, bigger)."""
        if k == 1.0:
            return
        self.transform(lambda q: (q[0] * k, q[1] * k, q[2] * k))
        for part in self.parts:
            if isinstance(part, Capsule):
                part.ra, part.rb = part.ra * k, part.rb * k
        cx, cy, hx, hy = self.shadow
        self.shadow = (cx * k, cy * k, hx * k, hy * k)

    def lowest(self) -> float:
        z = []
        for part in self.parts:
            if isinstance(part, Capsule):
                z += [part.a[2] - part.ra, part.b[2] - part.rb]
            else:
                z += [p[2] for p in part.points]
        return min(z) if z else 0.0


@dataclass
class Material:
    ramp: str
    tones: tuple[int, ...]   # ramp indices from shade to light (3 or 4)
    outline: int = 0         # ramp index of the outline
    flat: bool = False       # no shading (glowing things)
    highlight: int | None = None   # ramp index of a 1 px light rim just under the top outline


# ---------------------------------------------------------------- the renderer

def _to_world(p: Vec, facing: tuple[float, float]) -> Vec:
    fx, fy = facing
    rx, ry = fy, -fx            # the creature's right
    x, y, z = p
    return (rx * x + fx * y, ry * x + fy * y, z)


def _project(p: Vec, ox: float, oy: float) -> tuple[float, float, float]:
    """World point -> screen x, screen y (down) and depth (bigger = nearer)."""
    x, y, z = p
    return ox + x, oy - (y * SIN_E + z * COS_E), -y * COS_E + z * SIN_E


def _cam_normal(n: Vec) -> Vec:
    """World direction -> camera space (x right, y up, z towards the viewer)."""
    x, y, z = n
    return (x, y * SIN_E + z * COS_E, -y * COS_E + z * SIN_E)


class Frame:
    """The z-buffer of one cell."""

    def __init__(self, size: int):
        self.size = size
        self.depth = np.full((size, size), -1e9)
        self.mat = np.full((size, size), -1, dtype=np.int32)
        self.group = np.full((size, size), -1, dtype=np.int32)
        self.light = np.zeros((size, size))
        self.height = np.zeros((size, size))


def render_cell(puppet: Puppet, size: int, materials: dict[str, Material], facing: str,
                ground_y: float, center_x: float | None = None) -> list[list[str]]:
    """Paint one cell: a grid of palette names ("clear", "shadow", "ramp.i")."""
    face = FACING[facing]
    if facing in ("front", "back") and puppet.squash != 1.0:
        k, piv = puppet.squash, puppet.squash_pivot
        if piv is None:
            puppet.transform(lambda q: (q[0], q[1] * k, q[2]))
        else:   # only the body behind the pivot shortens: the head keeps its shape
            puppet.transform(lambda q: (q[0], q[1] * k if q[1] < piv else piv * k + (q[1] - piv), q[2]))
        sx_, sy_, hx_, hy_ = puppet.shadow
        puppet.shadow = (sx_, sy_ * k, hx_, hy_ * k)
    ox = size / 2 if center_x is None else center_x
    oy = ground_y
    ox += _fit_shift(puppet, face, ox, oy, size)
    if puppet.keep_in_cell:
        oy -= max(0.0, _lowest_on_screen(puppet, face, ox, oy) - (size - 1.5))
    names = list(materials)
    index = {name: i for i, name in enumerate(names)}
    f = Frame(size)
    ys, xs = np.mgrid[0:size, 0:size]
    px, py = xs + 0.5, ys + 0.5

    for part in puppet.parts:
        if isinstance(part, Capsule):
            _raster_capsule(f, part, face, ox, oy, px, py, index, puppet.clip_below)
        else:
            _raster_poly(f, part, face, ox, oy, px, py, index, puppet.clip_below)

    # 1. toon bands
    grid = [["clear"] * size for _ in range(size)]
    tone = np.full((size, size), -1, dtype=np.int32)
    for i, name in enumerate(names):
        m = materials[name]
        mask = f.mat == i
        if not mask.any():
            continue
        if m.flat:
            tone[mask] = m.tones[-1]
            continue
        cuts = BAND_CUTS[len(m.tones)]
        bands = np.searchsorted(np.array(cuts), f.light[mask])
        tone[mask] = np.array(m.tones)[bands]
    _despeckle(f.mat, tone)

    # 2. outlines: silhouette, and parts in front of other parts
    opaque = f.mat >= 0
    outline = np.zeros_like(opaque)
    pad = np.pad(opaque, 1, constant_values=False)
    edge = ~(pad[:-2, 1:-1] & pad[2:, 1:-1] & pad[1:-1, :-2] & pad[1:-1, 2:])
    outline |= opaque & edge
    dpad = np.pad(f.depth, 1, constant_values=-1e9)
    gpad = np.pad(f.group, 1, constant_values=-1)
    for dy, dx in ((-1, 0), (1, 0), (0, -1), (0, 1)):
        nd = dpad[1 + dy:1 + dy + size, 1 + dx:1 + dx + size]
        ng = gpad[1 + dy:1 + dy + size, 1 + dx:1 + dx + size]
        outline |= opaque & (ng >= 0) & (ng != f.group) & (nd > f.depth + INNER_LINE_DEPTH)

    silhouette = opaque & edge
    for y in range(size):
        for x in range(size):
            mi = f.mat[y, x]
            if mi < 0:
                continue
            m = materials[names[mi]]
            idx = m.outline if outline[y, x] else tone[y, x]
            # a light rim on top surfaces: right under the outline at the top
            if (m.highlight is not None and not outline[y, x] and y > 0 and silhouette[y - 1, x]
                    and f.light[y, x] > 0.3):
                idx = m.highlight
            grid[y][x] = f"{m.ramp}.{idx}"

    _lonely_pixels(grid)

    # foam where a body breaks the water
    if puppet.foam and puppet.clip_below is not None:
        near = opaque & (f.height < puppet.clip_below + 1.2) & ~outline
        for y, x in zip(*np.nonzero(near)):
            grid[y][x] = puppet.foam

    # 4. dots, only where they are not hidden behind something nearer
    for d in puppet.dots:
        sx, sy, dz = _project(_to_world(d.p, face), ox, oy)
        x, y = int(math.floor(sx)), int(math.floor(sy))
        cells = [(x, y)]
        if d.size >= 2:
            cells.append((x + 1, y))
        if d.size >= 4:
            cells += [(x, y + 1), (x + 1, y + 1)]
        for cx, cy in cells:
            if 0 <= cx < size and 0 <= cy < size and (f.mat[cy, cx] >= 0 or d.free) and dz + d.lift >= f.depth[cy, cx]:
                if not outline[cy, cx] or d.size >= 4:
                    grid[cy][cx] = d.color

    # 5. cast shadow on the ground, under everything. puppet.shadow is the
    # footprint: centre and half sizes across (x) and along (y) the body.
    scx, scy, hx, hy = puppet.shadow
    if hx > 0:
        gx, gy, _ = _project(_to_world((scx, scy, 0.0), face), ox, oy)
        across, along = (hy, hx) if facing in ("left", "right") else (hx, hy)
        rx, ry = across, max(1.5, along * SIN_E)
        for y in range(int(gy - ry - 1), int(gy + ry + 2)):
            for x in range(int(gx - rx - 1), int(gx + rx + 2)):
                if 0 <= x < size and 0 <= y < size and grid[y][x] == "clear":
                    if ((x + 0.5 - gx) / rx) ** 2 + ((y + 0.5 - gy) / ry) ** 2 <= 1.0:
                        grid[y][x] = "shadow"
    return grid


def _fit_shift(puppet: Puppet, face, ox: float, oy: float, size: int) -> float:
    """How far to slide the puppet sideways so it stays inside its cell (a body
    lying on the ground, a long lunge). 0 when it already fits."""
    xs = []
    for part in puppet.parts:
        if isinstance(part, Capsule):
            for q, r in ((part.a, part.ra), (part.b, part.rb)):
                sx = _project(_to_world(q, face), ox, oy)[0]
                xs += [sx - r, sx + r]
        else:
            xs += [_project(_to_world(q, face), ox, oy)[0] for q in part.points]
    if not xs:
        return 0.0
    lo, hi = min(xs), max(xs)
    if hi - lo > size - 2:
        return size / 2 - (lo + hi) / 2
    if lo < 1:
        return 1 - lo
    if hi > size - 1:
        return size - 1 - hi
    return 0.0


def _lowest_on_screen(puppet: Puppet, face, ox: float, oy: float) -> float:
    ys = []
    for part in puppet.parts:
        if isinstance(part, Capsule):
            ys += [_project(_to_world(q, face), ox, oy)[1] + r for q, r in ((part.a, part.ra), (part.b, part.rb))]
        else:
            ys += [_project(_to_world(q, face), ox, oy)[1] for q in part.points]
    return max(ys, default=oy)


def _accept(f: Frame, mask, depth, light, height, mi, group, clip):
    if clip is not None:
        mask = mask & (height >= clip)
    win = mask & (depth > f.depth)
    f.depth[win] = depth[win]
    f.mat[win] = mi
    f.group[win] = group
    f.light[win] = light[win]
    f.height[win] = height[win]


def _raster_capsule(f, c: Capsule, face, ox, oy, px, py, index, clip):
    ax, ay, ad = _project(_to_world(c.a, face), ox, oy)
    bx, by, bd = _project(_to_world(c.b, face), ox, oy)
    r = max(c.ra, c.rb)
    x0, x1 = int(max(0, math.floor(min(ax, bx) - r - 1))), int(min(f.size, math.ceil(max(ax, bx) + r + 1)))
    y0, y1 = int(max(0, math.floor(min(ay, by) - r - 1))), int(min(f.size, math.ceil(max(ay, by) + r + 1)))
    if x0 >= x1 or y0 >= y1:
        return
    X, Y = px[y0:y1, x0:x1], py[y0:y1, x0:x1]
    vx, vy = bx - ax, by - ay
    ll = vx * vx + vy * vy
    if ll < 1e-9:
        t = np.zeros_like(X)
    else:
        t = np.clip(((X - ax) * vx + (Y - ay) * vy) / ll, 0, 1)
    qx, qy = ax + t * vx, ay + t * vy
    rad = c.ra + (c.rb - c.ra) * t
    dx, dy = X - qx, Y - qy
    dist2 = dx * dx + dy * dy
    mask = dist2 <= rad * rad
    if not mask.any():
        return
    nz = np.sqrt(np.clip(1 - dist2 / np.maximum(rad * rad, 1e-9), 0, 1))
    depth = ad + t * (bd - ad) + nz * rad
    nx, ny = dx / np.maximum(rad, 1e-9), -dy / np.maximum(rad, 1e-9)
    light = nx * LIGHT[0] + ny * LIGHT[1] + nz * LIGHT[2]
    height = (oy - Y) * COS_E + depth * SIN_E
    mi = index[c.mat]
    sub_f = _Sub(f, y0, y1, x0, x1)
    # the camera-space normal turned back to world: its z says "faces up/down"
    wz = ny * COS_E + nz * SIN_E
    if c.top_only is not None:
        mask = mask & (wz >= c.top_only)
    if c.belly is not None:
        under = mask & (wz < -0.2)
        _accept(sub_f, mask & ~under, depth, light, height, mi, c.group, clip)
        _accept(sub_f, under, depth, light, height, index[c.belly], c.group, clip)
    else:
        _accept(sub_f, mask, depth, light, height, mi, c.group, clip)


def _raster_poly(f, p: Poly, face, ox, oy, px, py, index, clip):
    world = [_to_world(q, face) for q in p.points]
    pts = [_project(q, ox, oy) for q in world]
    if len(world) < 3:
        return
    n = norm(cross(sub(world[1], world[0]), sub(world[2], world[0])))
    cn = _cam_normal(n)
    if cn[2] < 0:
        cn = (-cn[0], -cn[1], -cn[2])
    lit = cn[0] * LIGHT[0] + cn[1] * LIGHT[1] + cn[2] * LIGHT[2]
    mi = index[p.mat]
    for i in range(1, len(pts) - 1):
        _raster_tri(f, pts[0], pts[i], pts[i + 1], lit, mi, p.group, ox, oy, px, py, clip)


def _raster_tri(f, a, b, c, lit, mi, group, ox, oy, px, py, clip):
    x0 = int(max(0, math.floor(min(a[0], b[0], c[0]))))
    x1 = int(min(f.size, math.ceil(max(a[0], b[0], c[0])) + 1))
    y0 = int(max(0, math.floor(min(a[1], b[1], c[1]))))
    y1 = int(min(f.size, math.ceil(max(a[1], b[1], c[1])) + 1))
    if x0 >= x1 or y0 >= y1:
        return
    X, Y = px[y0:y1, x0:x1], py[y0:y1, x0:x1]
    den = (b[1] - c[1]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[1] - c[1])
    if abs(den) < 1e-6:
        return
    w0 = ((b[1] - c[1]) * (X - c[0]) + (c[0] - b[0]) * (Y - c[1])) / den
    w1 = ((c[1] - a[1]) * (X - c[0]) + (a[0] - c[0]) * (Y - c[1])) / den
    w2 = 1 - w0 - w1
    e = -0.02
    mask = (w0 >= e) & (w1 >= e) & (w2 >= e)
    if not mask.any():
        return
    depth = w0 * a[2] + w1 * b[2] + w2 * c[2] + 0.3
    light = np.full_like(X, lit)
    height = (oy - Y) * COS_E + depth * SIN_E
    _accept(_Sub(f, y0, y1, x0, x1), mask, depth, light, height, mi, group, clip)


class _Sub:
    """A window of a Frame (numpy views, so writes go to the frame)."""

    def __init__(self, f: Frame, y0, y1, x0, x1):
        self.depth = f.depth[y0:y1, x0:x1]
        self.mat = f.mat[y0:y1, x0:x1]
        self.group = f.group[y0:y1, x0:x1]
        self.light = f.light[y0:y1, x0:x1]
        self.height = f.height[y0:y1, x0:x1]


def _lonely_pixels(grid) -> None:
    """A pixel unlike all 4 of its neighbours (inside the body) reads as
    noise at 1x: it takes the color most of its neighbours have."""
    h, w = len(grid), len(grid[0])
    for y in range(1, h - 1):
        for x in range(1, w - 1):
            c = grid[y][x]
            if c == "clear":
                continue
            n = [grid[y - 1][x], grid[y + 1][x], grid[y][x - 1], grid[y][x + 1]]
            if "clear" in n or c in n:
                continue
            grid[y][x] = max(n, key=lambda v: (n.count(v), v.endswith(".0")))


def _despeckle(mat, tone) -> None:
    """A band pixel unlike its 4 neighbours, which agree among themselves, takes
    their tone: toon bands without stray pixels."""
    h, w = mat.shape
    for _ in range(2):
        changed = False
        for y in range(1, h - 1):
            for x in range(1, w - 1):
                m = mat[y, x]
                if m < 0:
                    continue
                n = [(mat[y - 1, x], tone[y - 1, x]), (mat[y + 1, x], tone[y + 1, x]),
                     (mat[y, x - 1], tone[y, x - 1]), (mat[y, x + 1], tone[y, x + 1])]
                same = [t for mm, t in n if mm == m]
                if len(same) >= 3:
                    best = max(set(same), key=same.count)
                    if same.count(best) >= 3 and best != tone[y, x]:
                        tone[y, x] = best
                        changed = True
        if not changed:
            break


# ---------------------------------------------------------------- sheets

ANIMATIONS = (("walk", 4), ("attack", 4), ("hurt", 2), ("death", 4))


def render_sheet(pose, size: int, materials: dict[str, Material], ground_y: float, drawn=None) -> list[list[str]]:
    """The whole sheet as one grid: 4 columns (frames) x 16 rows
    (walk, attack, hurt, death, each in back, left, front, right).

    `pose(anim, frame, facing)` returns the Puppet of that cell. `drawn`, if
    given, is asked first: it returns a cell drawn by hand or the direction of
    the puppet to render.
    """
    sheet = [["clear"] * (4 * size) for _ in range(16 * size)]
    for a, (anim, frames) in enumerate(ANIMATIONS):
        for d, facing in enumerate(DIRECTIONS):
            row = a * 4 + d
            for frame in range(frames):
                view = drawn(anim, frame, facing, size, ground_y) if drawn else facing
                cell = view if isinstance(view, list) else render_cell(pose(anim, frame, view), size, materials, view, ground_y)
                for y in range(size):
                    sheet[row * size + y][frame * size:(frame + 1) * size] = cell[y]
    return sheet
