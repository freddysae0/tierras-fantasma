"""Generator for the item, skill and system icons (catalog sections 5.1, 5.2,
5.5 and 5.6): materials, consumables, tools, coins, skills, classes, races,
professions, factions, status effects, stats and map markers.

    python tools/art/gen_icons_items.py     # rewrites art/sprites/icons_items/
                                            # and art/palettes/icons_items.json

Icons are not drawn pixel by pixel here. Each icon is a stack of *layers*:
a shape (a set of pixels) painted with one color ramp. The `Icon` class shades
every layer the same way, so the whole set shares one look:

  - light from the top left: pixels near the top-left edge of their shape get
    the light shades, pixels near the bottom-right edge the dark ones, plus a
    soft gradient from top to bottom (block shading, 3 or 4 tones);
  - outline in the darkest shade of the layer's own ramp (never black), a
    step lighter on the lit top-left side;
  - a darker line where a layer sits over another one, so parts read apart.

After the shading, `Icon.px` and `Icon.line` paint details by hand (glints,
seams, runes). The families live in the other gen_icons_items_*.py files;
this file holds the engine, the shapes and the color ramps.
"""

from __future__ import annotations

import colorsys
import json
import math
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from sprite import REPO, from_pixels  # noqa: E402

OUT = REPO / "art" / "sprites" / "icons_items"
PALETTE_FILE = REPO / "art" / "palettes" / "icons_items.json"

Mask = set[tuple[int, int]]

# ---------------------------------------------------------------- color ramps
#
# Every ramp has 6 tones, dark to light: 0 outline, 1 deep shadow, 2 shadow,
# 3 base, 4 light, 5 glint. They are computed from a hue so that they always
# follow the LPC rule: darker tones lean to purple, lighter ones to yellow.
# All names start with "it_" so they never clash with other groups' ramps.

PURPLE, YELLOW = 270.0, 60.0
LIGHTS = (0.12, 0.24, 0.37, 0.52, 0.68, 0.84)


def _arc(hue: float) -> tuple[float, float, int]:
    """Position of a hue on the arc that goes from purple to yellow through it:
    (position, arc length, direction). Purple is position 0, yellow the end."""
    short = (hue - PURPLE) % 360
    if short <= 150:                     # purple -> magenta -> red -> yellow
        return short, 150.0, 1
    return PURPLE - hue, 210.0, -1       # purple -> blue -> cyan -> green -> yellow


def make_ramp(hue: float, sat: float, lights=LIGHTS, shift: float = 9.0, base: int = 3) -> list[str]:
    pos, length, direction = _arc(hue)
    n = len(lights)
    positions = [pos + (i - base) * shift for i in range(n)]
    low, high = 4.0, length - 4.0       # stay off the ends so every step moves
    if positions[0] < low:
        positions = [p + low - positions[0] for p in positions]
    if positions[-1] > high:
        positions = [p - (positions[-1] - high) for p in positions]
    out = []
    previous = 0.0
    for i, light in enumerate(lights):
        h = (PURPLE + direction * positions[i]) % 360
        s = sat * (0.8, 0.9, 1.0, 1.0, 0.95, 0.85)[i]
        # never near-black (outlines are a dark shade, not black), always
        # brighter than the tone before
        floor = 0.085 if i == 0 else previous + 0.02
        while True:
            r, g, b = colorsys.hls_to_rgb(h / 360, light, min(1.0, s))
            y = 0.2126 * r + 0.7152 * g + 0.0722 * b
            if y >= floor or light >= 0.97:
                break
            light += 0.01
        previous = y
        out.append("#%02x%02x%02x" % (round(r * 255), round(g * 255), round(b * 255)))
    return out


def L(*values: float) -> tuple[float, ...]:
    return tuple(values)


# name: (hue, saturation, lightness of each tone)
RAMP_SPECS: dict[str, tuple] = {
    # metals
    "it_copper": (20, 0.62, L(0.13, 0.25, 0.38, 0.52, 0.66, 0.80)),
    "it_tin": (205, 0.12, L(0.16, 0.30, 0.45, 0.60, 0.74, 0.88)),
    "it_bronze": (34, 0.50, L(0.13, 0.24, 0.36, 0.49, 0.63, 0.78)),
    "it_iron": (225, 0.14, L(0.12, 0.23, 0.35, 0.48, 0.62, 0.78)),
    "it_steel": (210, 0.22, L(0.15, 0.28, 0.42, 0.57, 0.72, 0.88)),
    "it_silver": (220, 0.18, L(0.20, 0.36, 0.52, 0.67, 0.81, 0.93)),
    "it_gold": (44, 0.78, L(0.14, 0.26, 0.40, 0.53, 0.66, 0.82)),
    "it_coal": (250, 0.12, L(0.08, 0.13, 0.19, 0.27, 0.38, 0.55)),
    "it_veilmetal": (285, 0.55, L(0.13, 0.25, 0.39, 0.54, 0.70, 0.86)),
    # stones and earth
    "it_stone": (30, 0.08, L(0.15, 0.27, 0.40, 0.53, 0.66, 0.80)),
    "it_ore_rock": (25, 0.14, L(0.12, 0.21, 0.31, 0.42, 0.54, 0.68)),
    "it_flux": (40, 0.30, L(0.18, 0.32, 0.47, 0.62, 0.76, 0.88)),
    # gems
    "it_ruby": (352, 0.78, L(0.13, 0.24, 0.36, 0.49, 0.64, 0.82)),
    "it_sapphire": (220, 0.75, L(0.13, 0.24, 0.37, 0.51, 0.66, 0.84)),
    "it_emerald": (145, 0.70, L(0.11, 0.21, 0.32, 0.45, 0.60, 0.80)),
    "it_amethyst": (280, 0.55, L(0.14, 0.26, 0.39, 0.53, 0.68, 0.85)),
    "it_topaz": (38, 0.85, L(0.15, 0.28, 0.42, 0.55, 0.68, 0.84)),
    "it_pearl": (330, 0.25, L(0.30, 0.46, 0.61, 0.74, 0.85, 0.94)),
    # liquids and glass
    "it_glass": (200, 0.35, L(0.22, 0.38, 0.54, 0.68, 0.80, 0.92)),
    "it_heal_minor": (5, 0.70, L(0.20, 0.33, 0.46, 0.59, 0.71, 0.85)),
    "it_heal": (355, 0.80, L(0.14, 0.25, 0.37, 0.50, 0.64, 0.80)),
    "it_heal_major": (345, 0.75, L(0.10, 0.18, 0.28, 0.40, 0.54, 0.72)),
    "it_energy_minor": (195, 0.65, L(0.20, 0.33, 0.47, 0.60, 0.73, 0.86)),
    "it_energy": (210, 0.75, L(0.14, 0.25, 0.38, 0.52, 0.66, 0.82)),
    "it_energy_major": (225, 0.75, L(0.10, 0.19, 0.30, 0.43, 0.57, 0.75)),
    "it_attack": (12, 0.80, L(0.14, 0.26, 0.39, 0.52, 0.66, 0.82)),
    "it_defense": (215, 0.45, L(0.14, 0.26, 0.39, 0.53, 0.68, 0.84)),
    "it_speed": (110, 0.60, L(0.12, 0.23, 0.35, 0.48, 0.63, 0.80)),
    "it_gather": (52, 0.80, L(0.15, 0.28, 0.42, 0.55, 0.68, 0.84)),
    "it_poison_green": (95, 0.70, L(0.12, 0.22, 0.34, 0.47, 0.61, 0.78)),
    "it_poison_purple": (295, 0.55, L(0.12, 0.23, 0.35, 0.48, 0.63, 0.80)),
    "it_poison_amber": (48, 0.70, L(0.13, 0.25, 0.38, 0.51, 0.64, 0.80)),
    "it_seal_oil": (205, 0.55, L(0.15, 0.28, 0.42, 0.57, 0.72, 0.88)),
    "it_seal_oil_minor": (195, 0.45, L(0.22, 0.36, 0.50, 0.64, 0.77, 0.90)),
    "it_seal_oil_major": (225, 0.60, L(0.11, 0.21, 0.33, 0.47, 0.62, 0.80)),
    "it_widen_oil": (290, 0.60, L(0.14, 0.26, 0.40, 0.55, 0.70, 0.86)),
    "it_widen_oil_minor": (300, 0.45, L(0.22, 0.36, 0.50, 0.64, 0.77, 0.90)),
    "it_widen_oil_major": (280, 0.65, L(0.10, 0.19, 0.30, 0.44, 0.59, 0.77)),
    # organic
    "it_wood": (28, 0.42, L(0.12, 0.22, 0.33, 0.45, 0.58, 0.72)),
    "it_paper": (42, 0.45, L(0.25, 0.42, 0.58, 0.72, 0.83, 0.92)),
    "it_bone": (40, 0.28, L(0.24, 0.40, 0.56, 0.70, 0.82, 0.92)),
    "it_leather": (24, 0.45, L(0.12, 0.22, 0.33, 0.45, 0.57, 0.70)),
    "it_leather_light": (32, 0.45, L(0.18, 0.31, 0.45, 0.58, 0.70, 0.82)),
    "it_fur": (30, 0.30, L(0.14, 0.26, 0.39, 0.52, 0.65, 0.78)),
    "it_fur_grey": (230, 0.08, L(0.15, 0.28, 0.42, 0.56, 0.70, 0.84)),
    "it_meat": (355, 0.55, L(0.14, 0.26, 0.39, 0.53, 0.67, 0.82)),
    "it_fat": (30, 0.55, L(0.30, 0.46, 0.61, 0.74, 0.85, 0.93)),
    "it_leaf": (110, 0.55, L(0.11, 0.21, 0.32, 0.45, 0.59, 0.76)),
    "it_leaf_grey": (150, 0.25, L(0.15, 0.27, 0.40, 0.54, 0.68, 0.82)),
    "it_leaf_dark": (130, 0.45, L(0.09, 0.16, 0.25, 0.36, 0.49, 0.65)),
    "it_flower_white": (230, 0.25, L(0.30, 0.48, 0.64, 0.78, 0.88, 0.96)),
    "it_flower_violet": (275, 0.50, L(0.16, 0.29, 0.43, 0.58, 0.72, 0.86)),
    "it_flower_yellow": (50, 0.80, L(0.18, 0.32, 0.46, 0.59, 0.72, 0.86)),
    "it_berry": (270, 0.40, L(0.10, 0.17, 0.25, 0.34, 0.46, 0.62)),
    "it_root": (35, 0.40, L(0.17, 0.30, 0.44, 0.58, 0.71, 0.84)),
    "it_mushroom": (8, 0.60, L(0.14, 0.26, 0.39, 0.52, 0.66, 0.82)),
    "it_ash": (20, 0.10, L(0.12, 0.22, 0.34, 0.47, 0.61, 0.76)),
    "it_ember": (18, 0.85, L(0.18, 0.30, 0.43, 0.55, 0.66, 0.80)),
    "it_mist": (190, 0.30, L(0.22, 0.37, 0.52, 0.66, 0.79, 0.91)),
    "it_veil": (285, 0.60, L(0.12, 0.24, 0.38, 0.53, 0.69, 0.86)),
    "it_veil_glow": (300, 0.70, L(0.22, 0.36, 0.52, 0.66, 0.79, 0.92)),
    "it_otherworld": (175, 0.55, L(0.14, 0.26, 0.40, 0.55, 0.70, 0.86)),
    # cloth
    "it_linen": (40, 0.25, L(0.24, 0.40, 0.56, 0.70, 0.81, 0.91)),
    "it_wool": (15, 0.45, L(0.13, 0.24, 0.36, 0.49, 0.62, 0.77)),
    "it_silk": (325, 0.55, L(0.16, 0.30, 0.45, 0.60, 0.74, 0.88)),
    "it_veilcloth": (265, 0.45, L(0.14, 0.26, 0.40, 0.55, 0.70, 0.85)),
    # fish
    "it_fish_silver": (200, 0.20, L(0.17, 0.31, 0.46, 0.61, 0.75, 0.89)),
    "it_fish_olive": (85, 0.25, L(0.13, 0.24, 0.36, 0.49, 0.63, 0.78)),
    "it_fish_salmon": (12, 0.60, L(0.17, 0.30, 0.44, 0.58, 0.71, 0.85)),
    "it_fish_trout": (135, 0.22, L(0.14, 0.26, 0.39, 0.53, 0.67, 0.81)),
    "it_fish_eel": (60, 0.18, L(0.10, 0.18, 0.27, 0.38, 0.51, 0.66)),
    # food
    "it_bread": (32, 0.60, L(0.15, 0.28, 0.42, 0.56, 0.69, 0.83)),
    "it_cheese": (46, 0.80, L(0.20, 0.34, 0.49, 0.62, 0.74, 0.87)),
    "it_stew": (22, 0.55, L(0.12, 0.22, 0.33, 0.45, 0.57, 0.72)),
    "it_cider": (45, 0.80, L(0.15, 0.28, 0.42, 0.55, 0.68, 0.83)),
    "it_mead": (36, 0.75, L(0.13, 0.25, 0.38, 0.51, 0.64, 0.80)),
    "it_soup": (75, 0.45, L(0.13, 0.24, 0.36, 0.49, 0.62, 0.77)),
    "it_crust": (28, 0.55, L(0.14, 0.26, 0.39, 0.53, 0.67, 0.81)),
    "it_cream": (45, 0.55, L(0.30, 0.47, 0.63, 0.77, 0.87, 0.95)),
    "it_berryred": (345, 0.70, L(0.12, 0.23, 0.35, 0.48, 0.62, 0.80)),
    "it_clay": (18, 0.45, L(0.14, 0.26, 0.39, 0.52, 0.65, 0.80)),
    # skin and hair (race portraits)
    "it_skin_human": (24, 0.55, L(0.16, 0.30, 0.45, 0.60, 0.73, 0.86)),
    "it_skin_dwarf": (16, 0.50, L(0.14, 0.27, 0.41, 0.56, 0.69, 0.83)),
    "it_skin_elf": (34, 0.45, L(0.20, 0.36, 0.52, 0.67, 0.79, 0.90)),
    "it_skin_gnome": (22, 0.60, L(0.17, 0.31, 0.46, 0.61, 0.74, 0.87)),
    "it_skin_orc": (95, 0.30, L(0.10, 0.19, 0.29, 0.41, 0.54, 0.70)),
    "it_skin_troll": (200, 0.15, L(0.13, 0.24, 0.36, 0.49, 0.62, 0.77)),
    "it_skin_goblin": (70, 0.45, L(0.12, 0.23, 0.35, 0.48, 0.62, 0.78)),
    "it_skin_undead": (195, 0.18, L(0.16, 0.29, 0.43, 0.57, 0.70, 0.84)),
    "it_hair_brown": (25, 0.45, L(0.08, 0.15, 0.23, 0.32, 0.43, 0.57)),
    "it_hair_black": (240, 0.15, L(0.07, 0.11, 0.17, 0.24, 0.33, 0.46)),
    "it_hair_red": (14, 0.65, L(0.12, 0.22, 0.33, 0.45, 0.58, 0.73)),
    "it_hair_blond": (44, 0.65, L(0.18, 0.32, 0.47, 0.61, 0.74, 0.87)),
    "it_hair_white": (220, 0.25, L(0.25, 0.42, 0.58, 0.72, 0.83, 0.92)),
    "it_hair_moss": (100, 0.30, L(0.10, 0.18, 0.27, 0.37, 0.49, 0.63)),
    "it_eye_glow": (175, 0.80, L(0.20, 0.35, 0.50, 0.63, 0.76, 0.90)),
    # class colors (skill backgrounds and emblems)
    "it_c_warrior": (8, 0.50, L(0.10, 0.18, 0.27, 0.38, 0.52, 0.70)),
    "it_c_paladin": (45, 0.55, L(0.12, 0.22, 0.34, 0.47, 0.61, 0.78)),
    "it_c_hunter": (100, 0.40, L(0.09, 0.17, 0.26, 0.37, 0.50, 0.67)),
    "it_c_rogue": (255, 0.20, L(0.08, 0.14, 0.21, 0.30, 0.42, 0.58)),
    "it_c_priest": (215, 0.30, L(0.14, 0.25, 0.37, 0.50, 0.64, 0.80)),
    "it_c_shaman": (185, 0.50, L(0.09, 0.17, 0.26, 0.37, 0.50, 0.67)),
    "it_c_mage": (225, 0.55, L(0.09, 0.17, 0.27, 0.39, 0.53, 0.71)),
    "it_c_warlock": (300, 0.40, L(0.08, 0.15, 0.23, 0.33, 0.46, 0.63)),
    "it_c_druid": (75, 0.40, L(0.09, 0.17, 0.26, 0.37, 0.50, 0.67)),
    "it_c_monk": (160, 0.40, L(0.09, 0.17, 0.26, 0.37, 0.50, 0.67)),
    # effects
    "it_holy": (48, 0.85, L(0.25, 0.40, 0.55, 0.68, 0.80, 0.92)),
    "it_frost": (200, 0.70, L(0.20, 0.35, 0.51, 0.66, 0.80, 0.93)),
    "it_fire": (22, 0.90, L(0.18, 0.30, 0.44, 0.57, 0.69, 0.84)),
    "it_shadow": (275, 0.35, L(0.09, 0.16, 0.25, 0.36, 0.50, 0.68)),
    "it_fel": (95, 0.75, L(0.12, 0.22, 0.34, 0.47, 0.61, 0.78)),
    "it_nature": (120, 0.60, L(0.12, 0.22, 0.34, 0.47, 0.61, 0.79)),
    "it_storm": (190, 0.75, L(0.16, 0.29, 0.44, 0.59, 0.74, 0.89)),
    "it_water": (210, 0.70, L(0.13, 0.24, 0.37, 0.51, 0.66, 0.84)),
    "it_blood": (355, 0.75, L(0.11, 0.20, 0.31, 0.43, 0.56, 0.72)),
    "it_jade": (155, 0.55, L(0.12, 0.23, 0.35, 0.49, 0.63, 0.80)),
    "it_arcane": (250, 0.60, L(0.14, 0.26, 0.40, 0.55, 0.70, 0.86)),
    "it_white": (220, 0.20, L(0.30, 0.48, 0.64, 0.78, 0.89, 0.97)),
    "it_red": (2, 0.70, L(0.13, 0.25, 0.38, 0.51, 0.64, 0.80)),
    "it_blue": (215, 0.60, L(0.13, 0.25, 0.38, 0.52, 0.67, 0.84)),
    "it_good": (130, 0.45, L(0.10, 0.19, 0.29, 0.41, 0.55, 0.72)),
    "it_bad": (340, 0.45, L(0.10, 0.19, 0.29, 0.41, 0.55, 0.72)),
}


def all_ramps() -> dict[str, list[str]]:
    return {name: make_ramp(hue, sat, lights) for name, (hue, sat, lights) in RAMP_SPECS.items()}


def write_palette() -> None:
    data = {
        "_comment": "Ramps of the item, skill and system icons (tools/art/gen_icons_items.py writes this file: edit RAMP_SPECS there). Dark to light; shadows lean to purple, lights to yellow.",
        "ramps": all_ramps(),
    }
    text = json.dumps(data, indent=2) + "\n"
    if not PALETTE_FILE.exists() or PALETTE_FILE.read_text(encoding="utf-8") != text:
        PALETTE_FILE.write_text(text, encoding="utf-8", newline="\n")


# ---------------------------------------------------------------- shapes
#
# Shapes are sets of (x, y) pixels. Combine them with | (union) and - (cut).

def ellipse(cx: float, cy: float, rx: float, ry: float | None = None) -> Mask:
    ry = rx if ry is None else ry
    return {(x, y) for y in range(int(cy - ry - 1), int(cy + ry + 2))
            for x in range(int(cx - rx - 1), int(cx + rx + 2))
            if ((x + 0.5 - cx) / rx) ** 2 + ((y + 0.5 - cy) / ry) ** 2 <= 1.0}


def rect(x: int, y: int, w: int, h: int) -> Mask:
    return {(i, j) for j in range(y, y + h) for i in range(x, x + w)}


def poly(points: list[tuple[float, float]]) -> Mask:
    """Filled polygon (pixel centres inside, even-odd rule), plus its edges."""
    xs = [p[0] for p in points]
    ys = [p[1] for p in points]
    out: Mask = set()
    for y in range(int(min(ys)) - 1, int(max(ys)) + 2):
        for x in range(int(min(xs)) - 1, int(max(xs)) + 2):
            px, py = x + 0.5, y + 0.5
            inside = False
            for (x0, y0), (x1, y1) in zip(points, points[1:] + points[:1]):
                if (y0 > py) != (y1 > py) and px < x0 + (py - y0) * (x1 - x0) / (y1 - y0):
                    inside = not inside
            if inside:
                out.add((x, y))
    return out


def line(points: list[tuple[float, float]], width: float = 1.0) -> Mask:
    """A stroke through the points; width 1 is a plain pixel line."""
    out: Mask = set()
    for (x0, y0), (x1, y1) in zip(points, points[1:]):
        steps = int(max(abs(x1 - x0), abs(y1 - y0)) * 2) + 1
        for i in range(steps + 1):
            x = x0 + (x1 - x0) * i / steps
            y = y0 + (y1 - y0) * i / steps
            if width <= 1.0:
                out.add((round(x), round(y)))
            else:
                out |= ellipse(x + 0.5, y + 0.5, width / 2)
    return out


def ring(cx: float, cy: float, r_out: float, r_in: float, ry_out=None, ry_in=None) -> Mask:
    return ellipse(cx, cy, r_out, ry_out) - ellipse(cx, cy, r_in, ry_in)


def arc(cx: float, cy: float, r: float, a0: float, a1: float, width: float = 2.0) -> Mask:
    """Part of a circle, angles in degrees (0 = right, 90 = down)."""
    steps = max(4, int(abs(a1 - a0) / 6))
    pts = [(cx + r * math.cos(math.radians(a0 + (a1 - a0) * i / steps)),
            cy + r * math.sin(math.radians(a0 + (a1 - a0) * i / steps))) for i in range(steps + 1)]
    return line(pts, width)


def glyph(x: int, y: int, rows: list[str], char: str = "#") -> Mask:
    """Pixels of a little text pattern."""
    return {(x + i, y + j) for j, row in enumerate(rows) for i, c in enumerate(row) if c == char}


def shift(mask: Mask, dx: int, dy: int) -> Mask:
    return {(x + dx, y + dy) for x, y in mask}


def mirror_x(mask: Mask, size: int) -> Mask:
    return {(size - 1 - x, y) for x, y in mask}


def rotate(mask: Mask, cx: float, cy: float, degrees: float) -> Mask:
    """Rotate by sampling backwards (keeps the shape solid)."""
    if not mask:
        return set()
    a = math.radians(degrees)
    ca, sa = math.cos(a), math.sin(a)
    xs = [x for x, _ in mask]
    ys = [y for _, y in mask]
    r = max(max(abs(x - cx) for x in xs), max(abs(y - cy) for y in ys)) * 1.5 + 2
    out: Mask = set()
    for y in range(int(cy - r), int(cy + r) + 1):
        for x in range(int(cx - r), int(cx + r) + 1):
            dx, dy = x + 0.5 - cx, y + 0.5 - cy
            sx, sy = ca * dx + sa * dy + cx, -sa * dx + ca * dy + cy
            if (math.floor(sx), math.floor(sy)) in mask:
                out.add((x, y))
    return out


def outline_of(mask: Mask) -> Mask:
    """Pixels of the mask that touch the outside."""
    return {(x, y) for x, y in mask
            if any((x + dx, y + dy) not in mask for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)))}


def grow(mask: Mask, n: int = 1) -> Mask:
    out = set(mask)
    for _ in range(n):
        out |= {(x + dx, y + dy) for x, y in out for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))}
    return out


# ---------------------------------------------------------------- the icon


class Layer:
    def __init__(self, mask: Mask, ramp: str, levels, cuts, reach: int, bias: float,
                 outline: bool, inner: bool, flat, glint: float | None):
        self.mask, self.ramp, self.levels, self.cuts = mask, ramp, levels, cuts
        self.reach, self.bias, self.outline, self.inner = reach, bias, outline, inner
        self.flat, self.glint = flat, glint


class Icon:
    def __init__(self, width: int = 32, height: int | None = None):
        self.w, self.h = width, height or width
        self.layers: list[Layer] = []
        self.marks: list[tuple[int, int, str]] = []

    def add(self, mask: Mask, ramp: str, levels=(1, 2, 3, 4), cuts=(-0.28, 0.06, 0.42),
            reach: int = 2, bias: float = 0.35, outline: bool = True, inner: bool = True,
            flat: int | None = None, glint: float | None = None, ground: bool = False) -> Mask:
        """Add a shaded shape. `levels` are the ramp tones from shadow to light,
        `cuts` the thresholds between them, `reach` how far the light edge goes,
        `flat` paints one tone only, `glint` adds tone 5 above that threshold.
        A `ground` layer (the backdrop of a skill) counts as outside: shapes
        drawn over it get their full outline."""
        mask = {(x, y) for x, y in mask if 1 <= x < self.w - 1 and 1 <= y < self.h - 1}
        layer = Layer(mask, ramp, levels, cuts, reach, bias, outline, inner, flat, glint)
        layer.ground = ground
        self.layers.append(layer)
        return mask

    def px(self, x: int, y: int, name: str) -> None:
        """A hand-placed pixel, painted over the shading ("ramp.tone")."""
        if 1 <= x < self.w - 1 and 1 <= y < self.h - 1:
            self.marks.append((x, y, name))

    def detail(self, mask: Mask, name: str) -> None:
        """Paint over the last added layer, only where it stays visible (a
        later layer drawn on top hides the detail too)."""
        layer = len(self.layers) - 1
        for x, y in sorted(mask):
            if 1 <= x < self.w - 1 and 1 <= y < self.h - 1:
                self.marks.append((x, y, name, layer))

    def paint(self, mask: Mask, name: str) -> None:
        for x, y in sorted(mask):
            self.px(x, y, name)

    # -- rendering

    def _shade(self, layer: Layer) -> dict[tuple[int, int], int]:
        m = layer.mask
        if not m:
            return {}
        if layer.flat is not None:
            return {p: layer.flat for p in m}
        k = layer.reach
        xs = [x for x, _ in m]
        ys = [y for _, y in m]
        x0, x1, y0, y1 = min(xs), max(xs), min(ys), max(ys)

        def density(x, y):
            n = 0
            for dy in range(-1, 2):
                for dx in range(-1, 2):
                    n += (x + dx, y + dy) in m
            return n / 9

        tones = {}
        for (x, y) in m:
            s = density(x + k, y + k) - density(x - k, y - k)
            ty = (y - y0) / max(1, y1 - y0)
            tx = (x - x0) / max(1, x1 - x0)
            s += layer.bias * (0.5 - ty) + layer.bias * 0.4 * (0.5 - tx)
            c0, c1, c2 = layer.cuts
            lv = layer.levels
            if len(lv) == 4:
                t = lv[3] if s > c2 else lv[2] if s > c1 else lv[1] if s > c0 else lv[0]
            elif len(lv) == 3:
                t = lv[2] if s > c2 else lv[1] if s > c0 else lv[0]
            else:
                t = lv[1] if s > c1 else lv[0]
            if layer.glint is not None and s > layer.glint:
                t = 5
            tones[(x, y)] = t
        return tones

    def rows(self) -> list[list[str]]:
        owner: dict[tuple[int, int], int] = {}
        for i, layer in enumerate(self.layers):
            for p in layer.mask:
                owner[p] = i
        shades = [self._shade(layer) for layer in self.layers]
        grid = [["clear"] * self.w for _ in range(self.h)]
        for (x, y), i in owner.items():
            layer = self.layers[i]
            tone = shades[i][(x, y)]
            out_dirs = [(dx, dy) for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))
                        if (x + dx, y + dy) not in owner
                        or (not layer.ground and self.layers[owner[(x + dx, y + dy)]].ground)]
            # a darker rim where this layer sits over a lower one, only on the
            # shaded bottom-right side (the lit side keeps its tone)
            under = [owner[(x + dx, y + dy)] for dx, dy in ((1, 0), (0, 1), (1, 1))
                     if (x + dx, y + dy) in owner and owner[(x + dx, y + dy)] < i]
            if out_dirs and layer.outline:
                lit_only = all(d in ((-1, 0), (0, -1)) for d in out_dirs)
                tone = 1 if lit_only and tone >= 3 else 0
            elif under and layer.inner:
                tone = min(tone, 1)
            grid[y][x] = f"{layer.ramp}.{tone}"
        _despeckle(grid)
        for x, y, name, *on in self.marks:
            if on and owner.get((x, y)) != on[0]:
                continue
            grid[y][x] = name
        return grid


def _despeckle(grid: list[list[str]]) -> None:
    """Block shading, not noise: a lone pixel whose 4 neighbours all share one
    other tone of the same ramp takes that tone."""
    h, w = len(grid), len(grid[0])
    for _ in range(2):
        for y in range(1, h - 1):
            for x in range(1, w - 1):
                c = grid[y][x]
                if c == "clear":
                    continue
                near = [grid[y + dy][x + dx] for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))]
                if "clear" in near or c in near:
                    continue
                ramp = c.split(".")[0]
                same = [n for n in near if n.split(".")[0] == ramp]
                if len(same) >= 3:
                    grid[y][x] = max(set(same), key=same.count)


# ---------------------------------------------------------------- output

def reduce_colors(rows: list[list[str]], limit: int = 16) -> list[list[str]]:
    """At most `limit` tones: the rarest tone merges into the nearest tone of
    the same ramp that the icon already uses (block shading, few colors)."""
    while True:
        count: dict[str, int] = {}
        for row in rows:
            for name in row:
                if name != "clear":
                    count[name] = count.get(name, 0) + 1
        if len(count) <= limit:
            return rows
        merged = False
        for name in sorted(count, key=lambda n: count[n]):
            ramp, tone = name.split(".")
            others = [n for n in count if n != name and n.split(".")[0] == ramp]
            if not others:
                continue
            target = min(others, key=lambda n: (abs(int(n.split(".")[1]) - int(tone)), -count[n]))
            rows = [[target if n == name else n for n in row] for row in rows]
            merged = True
            break
        if not merged:
            return rows


def _darker(name: str) -> str:
    if name == "clear":
        return name
    ramp, tone = name.split(".")
    return f"{ramp}.{int(tone) - 1}" if int(tone) >= 2 else name


_PALETTE = []


def _palette():
    if not _PALETTE:
        from sprite import Palette
        _PALETTE.append(Palette.load())
    return _PALETTE[0]


def lit_from_above(rows: list[list[str]]) -> bool:
    """The same rule as checks.check_light_direction, on palette names."""
    palette = _palette()
    top, bottom = [], []
    h = len(rows)
    for y, row in enumerate(rows):
        for name in row:
            if name == "clear":
                continue
            r, g, b, _a = palette.color(name)
            (top if y < h / 2 else bottom).append((0.2126 * r + 0.7152 * g + 0.0722 * b) / 255)
    return not (top and bottom and sum(top) / len(top) + 0.01 < sum(bottom) / len(bottom))


class Writer:
    def __init__(self) -> None:
        self.written: list[Path] = []

    def save(self, sprite_id: str, icon: Icon, variants: dict[str, dict[str, str]] | None = None,
             tags=()) -> None:
        rows = reduce_colors(icon.rows())
        for _ in range(6):   # light from above: lean the shading harder if needed
            if lit_from_above(rows):
                break
            for layer in icon.layers:
                layer.bias += 0.25
            rows = reduce_colors(icon.rows())
        # still not lit from above: put the foot of the object in shade, one
        # row at a time from the bottom (a tone darker, outlines untouched)
        y = len(rows) - 1
        while not lit_from_above(rows) and y > len(rows) // 2:
            rows[y] = [_darker(n) for n in rows[y]]
            y -= 1
        sprite = from_pixels(sprite_id, "icon", [rows], tags, variants)
        path = OUT / (sprite_id.removeprefix("icon.") + ".sprite")
        sprite.save(path)
        self.written.append(path)


def main() -> None:
    import gen_icons_items_materials as materials
    import gen_icons_items_consumables as consumables
    import gen_icons_items_misc as misc
    import gen_icons_items_field as field
    import gen_icons_items_skills as skills
    import gen_icons_items_system as system
    import gen_icons_items_portraits as portraits

    write_palette()
    writer = Writer()
    only = sys.argv[1] if len(sys.argv) > 1 else ""
    for module in (materials, consumables, misc, field, skills, system, portraits):
        module.build(writer, only)
    if not only:  # remove sprites of ids that no longer exist
        keep = set(writer.written)
        for path in OUT.rglob("*.sprite"):
            if path not in keep:
                path.unlink()
    print(f"{len(writer.written)} icon sprites written to {OUT.relative_to(REPO).as_posix()}")


if __name__ == "__main__":
    main()
