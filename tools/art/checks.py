"""Quality checks against our LPC style guide (docs/arte/guia-de-arte.md).

Each check takes a rendered frame (RGBA image) plus its Sprite and returns a
list of problems (empty list = pass). The machine can't judge taste, so these
catch the objective rules; the review sheet (tools/art/review.py) is where a
person or Claude looks at the art next to the LPC characters.
"""

from __future__ import annotations

import colorsys
from dataclasses import dataclass

import numpy as np
from PIL import Image

from sprite import Palette, Sprite, hex_to_rgb

# Limits. Tuned on the LPC base tiles: LPC grass has 4 colors, LPC trees ~12.
# A building is a dozen materials at once: walls, roof, doors, glass, signs...
MAX_COLORS = {"tile": 12, "object": 24, "building": 76, "icon": 16, "ui": 16, "fx": 16, "character": 32}
MAX_ISOLATED_RATIO = 0.08   # single pixels unlike all 4 neighbours: noise
MAX_DITHER_RATIO = 0.03     # 2x2 checkerboards: the guide says "almost never"
MIN_LUMA_NON_CHARACTER = 0.06  # outlines are a darker shade, never black
SEAM_TOLERANCE = 1.25       # the seam may be at most this much above the busiest inner line
MIN_GROUND_CONTRAST = 40    # RGB distance between an object's edge and the grass


@dataclass
class Problem:
    check: str
    message: str

    def __str__(self) -> str:
        return f"{self.check}: {self.message}"


def luma(rgb) -> float:
    r, g, b = rgb[:3]
    return (0.2126 * r + 0.7152 * g + 0.0722 * b) / 255


def hue_degrees(rgb) -> tuple[float, float]:
    h, _l, s = colorsys.rgb_to_hls(*(c / 255 for c in rgb[:3]))
    return h * 360, s


def hue_distance(a: float, b: float) -> float:
    d = abs(a - b) % 360
    return min(d, 360 - d)


# ---------------------------------------------------------------- per sprite

def check_size(sprite: Sprite, frame: Image.Image) -> list[Problem]:
    problems = []
    if sprite.width % 16 or sprite.height % 16:
        problems.append(Problem("size", f"{sprite.width}x{sprite.height} is not a multiple of 16"))
    if sprite.kind == "tile":
        expected = (128, 128) if "texture" in sprite.tags else (32, 32)
        if (sprite.width, sprite.height) != expected:
            problems.append(Problem("size", f"terrain {'textures' if 'texture' in sprite.tags else 'tiles'} are {expected[0]}x{expected[1]}"))
    for i, rows in enumerate(sprite.frames):
        if len(rows) != sprite.height or any(len(r) != sprite.width for r in rows):
            problems.append(Problem("size", f"frame {i} grid does not match {sprite.width}x{sprite.height}"))
    return problems


def check_legend(sprite: Sprite, palette: Palette) -> list[Problem]:
    problems = []
    used = {c for rows in sprite.frames for row in rows for c in row}
    for char in sorted(used - set(sprite.legend)):
        problems.append(Problem("legend", f"character '{char}' is not in the legend"))
    for char, name in sprite.legend.items():
        try:
            palette.color(name)
        except (KeyError, ValueError) as error:
            problems.append(Problem("legend", f"'{char} = {name}': {error}"))
    for variant, swaps in sprite.variants.items():
        for ramp in swaps.values():
            if ramp not in palette.ramps:
                problems.append(Problem("legend", f"variant '{variant}' uses unknown ramp '{ramp}'"))
    return problems


def opaque_colors(frame: Image.Image) -> dict[tuple, int]:
    return {c: n for n, c in frame.getcolors(1 << 16) if c[3] == 255}


def check_colors(sprite: Sprite, frame: Image.Image) -> list[Problem]:
    count = len(opaque_colors(frame))
    limit = MAX_COLORS.get(sprite.kind, 24)
    if count > limit:
        return [Problem("colors", f"{count} colors, more than {limit} for a {sprite.kind}: shading must be in blocks")]
    return []


def check_no_black(sprite: Sprite, frame: Image.Image) -> list[Problem]:
    if sprite.kind == "character" or "void" in sprite.tags:
        return []  # the nothing around a dungeon is the only black there is
    dark = [c for c in opaque_colors(frame) if luma(c) < MIN_LUMA_NON_CHARACTER]
    if dark:
        names = ", ".join("#%02x%02x%02x" % c[:3] for c in dark)
        return [Problem("no-black", f"near-black colors {names}: outlines must be a darker shade, never black")]
    return []


def check_translucency(sprite: Sprite, frame: Image.Image, palette: Palette) -> list[Problem]:
    """The only semi-transparent colors allowed are the cast shadow and the ramps
    that the palette declares translucent (the mist)."""
    allowed = {palette.color("shadow")} | {palette.color(f"{ramp}.{i}") for ramp, tones in palette.alphas.items()
                                           for i in range(len(tones))}
    wrong = {c for _n, c in frame.getcolors(1 << 16) if 0 < c[3] < 255 and c not in allowed}
    if wrong:
        return [Problem("shadow", f"{len(wrong)} semi-transparent colors that are neither the shadow #322125 at 60% nor a translucent ramp")]
    return []


def check_opaque_tile(sprite: Sprite, frame: Image.Image) -> list[Problem]:
    if sprite.kind != "tile" or "overlay" in sprite.tags:
        return []
    if frame.getextrema()[3][0] < 255:
        return [Problem("opaque", "base terrain tiles must have no transparent pixels")]
    return []


def check_margin(sprite: Sprite, frame: Image.Image) -> list[Problem]:
    """Icons keep a 1 px transparent border so the quality frame doesn't cover them."""
    if sprite.kind != "icon":
        return []
    w, h = frame.size
    alpha = frame.getchannel("A")
    border = [alpha.getpixel((x, y)) for x in range(w) for y in (0, h - 1)]
    border += [alpha.getpixel((x, y)) for y in range(h) for x in (0, w - 1)]
    if any(border):
        return [Problem("margin", "icons need a 1 px transparent border")]
    return []


def _arrays(frame: Image.Image):
    """(packed colour ids, alpha, rgb as int) for fast whole-image checks."""
    a = np.asarray(frame.convert("RGBA"), dtype=np.uint32)
    packed = (a[..., 0] << 24) | (a[..., 1] << 16) | (a[..., 2] << 8) | a[..., 3]
    return packed, a[..., 3], a[..., :3].astype(np.int32)


def _shifted(arr, dy: int, dx: int, wrap: bool, fill):
    """arr moved by (dy, dx); outside the image is `fill`, or the other side if wrap."""
    if wrap:
        return np.roll(arr, (-dy, -dx), axis=(0, 1))
    out = np.full_like(arr, fill)
    h, w = arr.shape[:2]
    ys, yd = (slice(dy, h), slice(0, h - dy)) if dy >= 0 else (slice(0, h + dy), slice(-dy, h))
    xs, xd = (slice(dx, w), slice(0, w - dx)) if dx >= 0 else (slice(0, w + dx), slice(-dx, w))
    out[yd, xd] = arr[ys, xs]
    return out


NEIGHBOURS = ((0, 1), (0, -1), (1, 0), (-1, 0))


def _neighbours(px, x, y, w, h, wrap):
    for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        nx, ny = x + dx, y + dy
        if wrap:
            yield px[nx % w, ny % h]
        elif 0 <= nx < w and 0 <= ny < h:
            yield px[nx, ny]


def check_noise(sprite: Sprite, frame: Image.Image) -> list[Problem]:
    packed, alpha, _ = _arrays(frame)
    wrap = "seamless" in sprite.tags
    # only inside opaque areas: a thin blade next to transparency is a drawn
    # line, not noise (outside the image counts as transparent)
    isolated = alpha > 0
    for dy, dx in NEIGHBOURS:
        n_col, n_alpha = _shifted(packed, dy, dx, wrap, 0), _shifted(alpha, dy, dx, wrap, 0)
        isolated &= (n_alpha == 255) & (n_col != packed)
    total = int((alpha > 0).sum())
    count = int(isolated.sum())
    ratio = count / total if total else 0
    # a flower centre or a highlight is one deliberate pixel: tiny sprites need
    # a few speckles, not just a high ratio, to count as noisy
    if ratio > MAX_ISOLATED_RATIO and count >= 4:
        return [Problem("noise", f"{ratio:.0%} isolated pixels (max {MAX_ISOLATED_RATIO:.0%}): detail without noise")]
    return []


def check_dither(sprite: Sprite, frame: Image.Image) -> list[Problem]:
    packed, alpha, _ = _arrays(frame)
    a, b, c, d = packed[:-1, :-1], packed[:-1, 1:], packed[1:, :-1], packed[1:, 1:]
    boards = (a == d) & (b == c) & (a != b) & (alpha[:-1, :-1] > 0) & (alpha[:-1, 1:] > 0)
    ratio = int(boards.sum()) / max(1, boards.size)
    if ratio > MAX_DITHER_RATIO:
        return [Problem("dither", f"{ratio:.1%} checkerboard patterns: dithering is 'almost never'")]
    return []


def _diff(a, b) -> float:
    return sum(abs(p - q) for p, q in zip(a[:3], b[:3]))


def check_seamless(sprite: Sprite, frame: Image.Image) -> list[Problem]:
    """A repeating tile must not show a line where it meets its copy.

    We measure how much each column differs from the next one (and each row
    from the next). The seam (last column against the first) must not stand
    out from all the others: a crack or a furrow that crosses the edge is
    fine, because it also crosses lines inside the tile.
    """
    if "seamless" not in sprite.tags:
        return []
    _, _, rgb = _arrays(frame)
    columns = np.abs(rgb - np.roll(rgb, -1, axis=1)).sum(axis=2).mean(axis=0)
    rows = np.abs(rgb - np.roll(rgb, -1, axis=0)).sum(axis=2).mean(axis=1)
    problems = []
    for axis, lines in (("left-right", columns), ("top-bottom", rows)):
        seam, inner = float(lines[-1]), float(lines[:-1].max())
        if seam > inner * SEAM_TOLERANCE + 2:
            problems.append(Problem("seamless", f"{axis} seam differs {seam:.0f}, busiest inner line {inner:.0f}"))
    return problems


def check_calm_center(sprite: Sprite, frame: Image.Image) -> list[Problem]:
    """LPC tiles: plain base tiles keep the centre one color or a very subtle pattern."""
    if sprite.kind != "tile" or "base" not in sprite.tags:
        return []
    w, h = frame.size
    center = frame.crop((w // 4, h // 4, 3 * w // 4, 3 * h // 4))
    colors = center.getcolors(1 << 16)
    main = max(n for n, _ in colors) / (center.width * center.height)
    if main < 0.6:
        return [Problem("calm-center", f"main color covers only {main:.0%} of the centre (min 60%)")]
    return []


def check_light_direction(sprite: Sprite, frame: Image.Image) -> list[Problem]:
    """Light comes from above (slightly left): the top half is brighter than the bottom."""
    if sprite.kind not in ("object", "icon") or "ground-decal" in sprite.tags:
        return []  # marks on the ground are dents: dark top, light bottom is correct
    _, alpha, rgb = _arrays(frame)
    lum = (0.2126 * rgb[..., 0] + 0.7152 * rgb[..., 1] + 0.0722 * rgb[..., 2]) / 255
    opaque = alpha == 255
    half = frame.height / 2
    rows = np.arange(frame.height)[:, None] < half
    top, bottom = opaque & rows, opaque & ~rows
    if top.any() and bottom.any() and lum[top].mean() + 0.01 < lum[bottom].mean():
        return [Problem("light", "the bottom half is brighter than the top: light comes from above")]
    return []


def check_ground_contrast(sprite: Sprite, frame: Image.Image, palette: Palette) -> list[Problem]:
    """Objects must stand out from the ground they sit on (grass)."""
    if sprite.kind != "object" or "ground-decal" in sprite.tags:
        return []
    grass = np.array(hex_to_rgb(palette.ramps["grass"][2]))
    _, alpha, rgb = _arrays(frame)
    edge = alpha == 255
    touches_clear = np.zeros_like(edge)
    for dy, dx in NEIGHBOURS:
        touches_clear |= _shifted(alpha, dy, dx, False, 255) < 255
    edge &= touches_clear
    if not edge.any():
        return []
    distance = float(np.abs(rgb[edge] - grass).sum(axis=1).mean())
    if distance < MIN_GROUND_CONTRAST:
        return [Problem("contrast", f"edge only {distance:.0f} away from the grass (min {MIN_GROUND_CONTRAST})")]
    return []


def check_collision(sprite: Sprite) -> list[Problem]:
    """Blocking objects need a collision shape inside the sprite (the server uses it).

    Several shapes are separated by ";" (a fence corner is two arms, not one box).
    """
    if not sprite.collision:
        if "blocks" in sprite.tags:
            return [Problem("collision", "tagged 'blocks' but has no 'collision:' shape")]
        return []
    problems = []
    for part in sprite.collision.split(";"):
        shape, _, numbers = part.strip().partition(" ")
        try:
            values = [int(n) for n in numbers.split(",")]
        except ValueError:
            problems.append(Problem("collision", f"cannot read '{part.strip()}'"))
            continue
        if shape == "rect" and len(values) == 4:
            x, y, w, h = values
            inside = w > 0 and h > 0 and x >= 0 and y >= 0 and x + w <= sprite.width and y + h <= sprite.height
        elif shape == "circle" and len(values) == 3:
            cx, cy, r = values
            inside = r > 0 and cx - r >= 0 and cy - r >= 0 and cx + r <= sprite.width and cy + r <= sprite.height
        else:
            problems.append(Problem("collision", "use 'rect x,y,w,h' or 'circle cx,cy,r' (several: separated by ';')"))
            continue
        if not inside:
            problems.append(Problem("collision", f"'{part.strip()}' goes outside the {sprite.width}x{sprite.height} sprite"))
    return problems


def check_sprite(sprite: Sprite, frames: list[Image.Image], palette: Palette) -> list[Problem]:
    problems = check_legend(sprite, palette) + check_collision(sprite)
    if problems:
        return problems
    problems += check_size(sprite, frames[0])
    if problems:
        return problems
    for i, frame in enumerate(frames):
        found = []
        found += check_colors(sprite, frame)
        found += check_no_black(sprite, frame)
        found += check_translucency(sprite, frame, palette)
        found += check_opaque_tile(sprite, frame)
        found += check_margin(sprite, frame)
        found += check_noise(sprite, frame)
        found += check_dither(sprite, frame)
        found += check_seamless(sprite, frame)
        found += check_calm_center(sprite, frame)
        found += check_light_direction(sprite, frame)
        found += check_ground_contrast(sprite, frame, palette)
        if len(frames) > 1:
            found = [Problem(p.check, f"frame {i}: {p.message}") for p in found]
        problems += found
    return problems


# ---------------------------------------------------------------- palette

def check_palette(palette: Palette) -> list[Problem]:
    """Ramps: brightness goes up, shadows lean to purple and lights to yellow."""
    problems = []
    purple, yellow = 270.0, 60.0
    for name, colors in palette.ramps.items():
        rgbs = [hex_to_rgb(c) for c in colors]
        for i in range(len(rgbs) - 1):
            dark, light = rgbs[i], rgbs[i + 1]
            if luma(dark) >= luma(light):
                problems.append(Problem("palette", f"{name}[{i}] is not darker than {name}[{i + 1}]"))
            (hd, sd), (hl, sl) = hue_degrees(dark), hue_degrees(light)
            if min(sd, sl) < 0.08 or luma(light) > 0.97:
                continue  # greys and pure white have no meaningful hue
            # Between two steps the hue must move the right way: the darker one
            # closer to purple, or the lighter one closer to yellow. Same hue
            # (a "flat" ramp) or the opposite direction fails.
            to_purple = hue_distance(hd, purple) + 2 < hue_distance(hl, purple)
            to_yellow = hue_distance(hl, yellow) + 2 < hue_distance(hd, yellow)
            if not (to_purple or to_yellow):
                problems.append(Problem("palette", f"{name}[{i}]->{name}[{i + 1}] hue does not shift (shadow to purple, light to yellow)"))
    return problems
