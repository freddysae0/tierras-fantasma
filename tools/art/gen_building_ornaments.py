"""What hangs on, stands by or crowns the buildings: crosses, skulls, gears,
masts, lanterns... Each function draws one ornament on the canvas it gets
(gen_building.py, gen_building_entrance.py)."""

from __future__ import annotations

import math

from canvas import Canvas
from gen_build import S, masonry
from gen_building_lib import compose, layer, opaque, outline, pole, rect, round_body, slanted, tint
from gen_props_lib import blob, ellipse, flame, line, poly, shade

__all__ = [
    "opaque_at", "stone_tower", "flower_box", "balcony", "ring", "finial", "rose_window", "cross", "bell_gable",
    "rune_ring", "crescent", "lens", "gear", "pipe", "clock_face", "telescope", "orrery", "skull", "tusk",
    "spike", "spike_row", "brazier", "boulder", "standing_stone", "triskel", "mushrooms", "coin", "lantern",
    "bunting", "ladder", "rope", "torn_sail", "mast", "ghost_bell", "SKULL",
]


def opaque_at(c, x, y) -> bool:
    return opaque(c.get(x, y))


def stone_tower(c, cx, base, r, h) -> None:
    """A round tower of plain stone, for the races that build in wood."""
    block = Canvas(S, S, "bld_castle.3")
    masonry(block, "bld_castle", "human-tower", [8, 8, 8, 8], (10, 16), tones=(3, 3, 3), hi=4, lo=2, mortar=1)
    kit = type("Stone", (), {"pieces": {"wall_mid_mid": block, "wall_mid_base": block}})
    round_body(c, kit, cx, base, r, h)


def flower_box(c, cx, y) -> None:
    rect(c, cx - 11, y, 22, 5, "wood.3")
    rect(c, cx - 11, y + 4, 22, 1, "wood.1")
    for i in range(-10, 10):
        c.set(cx + i, y - 1, "leaf.2" if i % 3 else "leaf.3")
        if i % 4 == 0:
            rect(c, cx + i, y - 3, 2, 2, ("prop_red.3", "bloom_yellow.2", "bloom_white.2")[(i // 4) % 3])
        elif i % 4 == 2:
            c.set(cx + i, y - 2, "leaf.3")


def balcony(c, x, y, w, ramp) -> None:
    rect(c, x, y, w, 4, f"{ramp}.3")
    rect(c, x, y, w, 1, f"{ramp}.5")
    rect(c, x, y + 4, w, 2, f"{ramp}.0")
    for i in range(0, w - 2, 7):
        pole(c, x + i, y - 13, y, ramp, 2)
    rect(c, x, y - 15, w, 3, f"{ramp}.4")
    rect(c, x, y - 12, w, 1, f"{ramp}.1")
    for i in range(w):
        for j in range(6, 10):
            tint(c, x + i, y + j, -1)


def ring(c, cx, y, r, ramp) -> None:
    """A band around a round tower."""
    for i in range(-r, r):
        t = (i + 0.5) / r
        lift = round(r * 0.26 * (1 - math.sqrt(1 - t * t)))
        for j, lv in enumerate((4, 3, 2, 1)):
            c.set(cx + i, y - lift + j, f"{ramp}.{max(0, lv - (1 if t > 0.5 else 0))}")


def finial(c, cx, y, h, ramp, gem, r=3) -> None:
    pole(c, cx - 1, y - h, y, ramp, 3)
    part = layer(c.width, c.height)
    poly(part, [(cx + 0.5, y - h - 2 * r), (cx + r + 1, y - h), (cx + 0.5, y - h + 2 * r), (cx - r, y - h)], gem)
    outline(part, -2)
    c_top = layer(c.width, c.height)
    compose(c_top, part)
    c_top.set(cx - 1, y - h - 1, shade(gem, 1))
    c_top.set(cx, y - h - 2, shade(gem, 1))
    compose(c, c_top)


def rose_window(c, cx, cy, r, frame, glass) -> None:
    for y in range(-r - 3, r + 4):
        for x in range(-r - 3, r + 4):
            d = math.hypot(x, y)
            a = math.atan2(y, x)
            if d > r + 3:
                continue
            if d > r:
                name = f"{frame}.{4 if y < 0 else 2}"
            elif d > r - 1.2 or d < 3.2 and d > 2.2:
                name = f"{frame}.1"
            else:
                sector = (a / math.pi * 6) % 1
                name = f"{frame}.1" if sector < 0.14 and d > 3 else glass[(int(a / math.pi * 6 + 12) + (1 if d > r * 0.62 else 0)) % len(glass)]
                if abs(d - r * 0.62) < 0.6:
                    name = f"{frame}.1"
            c.set(cx + x, cy + y, name)


def cross(c, cx, y, ramp) -> None:
    part = layer(c.width, c.height)
    rect(part, cx - 2, y, 5, 24, f"{ramp}.4")
    rect(part, cx - 8, y + 6, 17, 5, f"{ramp}.4")
    outline(part, -3)
    compose(c, part)


def bell_gable(c, cx, base, wall_ramp, roof_ramp) -> None:
    part = layer(c.width, c.height)
    rect(part, cx - 17, base - 32, 34, 34, f"{wall_ramp}.4")
    rect(part, cx + 11, base - 32, 6, 34, f"{wall_ramp}.3")
    outline(part, -3)
    compose(c, part)
    for y in range(-24, 0):
        half = 9 if y > -16 else math.sqrt(max(0, 81 - (y + 16) ** 2))
        for x in range(round(-half), round(half)):
            c.set(cx + x, base + y - 2, "bld_gloom.1")
    bell = layer(c.width, c.height)
    poly(bell, [(cx - 3, base - 20), (cx + 3, base - 20), (cx + 5, base - 10), (cx + 7, base - 7), (cx - 7, base - 7), (cx - 5, base - 10)],
         "prop_gold.3")
    outline(bell, -2)
    compose(c, bell)
    c.set(cx - 2, base - 15, "prop_gold.5")
    rect(c, cx - 1, base - 6, 2, 2, "prop_gold.1")
    roof = layer(c.width, c.height)
    poly(roof, [(cx, base - 46), (cx + 24, base - 30), (cx - 24, base - 30)], f"{roof_ramp}.3")
    for x in range(-24, 24, 6):
        line(roof, [(cx + x, base - 31), (cx + x // 3, base - 42)], f"{roof_ramp}.2") if abs(x) < 20 else None
    outline(roof, -2)
    compose(c, roof)


def rune_ring(c, cx, cy, r) -> None:
    part = layer(c.width, c.height)
    ellipse(part, cx, cy, r + 4, r + 4, "bld_granite.4")
    outline(part, -3)
    ellipse(part, cx, cy, r, r, "bld_slate.1")
    compose(c, part)
    glyph = ["....y....", "...yyy...", "..y.y.y..", ".y..y..y.", "....y....", ".y..y..y.", "..y.y.y..", "...yyy...", "....y...."]
    if r > 15:
        for y, row in enumerate(glyph):
            for x, ch in enumerate(row):
                if ch == "y":
                    rect(c, cx - 13 + x * 3, cy - 13 + y * 3, 3, 3, "bld_rune.2")
                    c.set(cx - 13 + x * 3, cy - 13 + y * 3, "bld_rune.3")
    else:
        c.stamp(cx - 4, cy - 4, glyph, {"y": "bld_rune.2"})


def crescent(c, cx, cy, r) -> None:
    part = layer(c.width, c.height)
    ellipse(part, cx, cy, r + 4, r + 4, "bld_whitestone.5")
    outline(part, -3)
    ellipse(part, cx, cy, r + 1, r + 1, "bld_glass.1")
    compose(c, part)
    moon = layer(c.width, c.height)
    ellipse(moon, cx, cy, r - 2, r - 2, "bloom_yellow.3")
    ellipse(moon, cx + 5, cy - 4, r - 4, r - 4, "clear")
    compose(c, moon)
    for x, y in ((6, -5), (3, 1), (8, 3)):
        c.stamp(cx + x - 1, cy + y - 1, [".s.", "sss", ".s."], {"s": "bld_glass.4"})


def lens(c, cx, cy, r) -> None:
    part = layer(c.width, c.height)
    ellipse(part, cx, cy, r + 5, r + 5, "bld_brass.3")
    outline(part, -2)
    ellipse(part, cx, cy, r, r, "bld_glass.2")
    ellipse(part, cx - 2, cy - 2, r - 5, r - 5, "bld_glass.3")
    ellipse(part, cx - 6, cy - 7, 4, 3, "bld_glass.4")
    compose(c, part)
    for k in range(8):
        a = k * math.pi / 4
        c.stamp(round(cx + (r + 2.5) * math.cos(a)) - 1, round(cy + (r + 2.5) * math.sin(a)) - 1, ["bb", "bd"], {"b": "bld_brass.4", "d": "bld_brass.1"})


def gear(c, cx, cy, r, ramp="bld_brass", phase=0.0) -> None:
    part = layer(c.width, c.height)
    teeth = max(6, r)
    for y in range(-r - 3, r + 4):
        for x in range(-r - 3, r + 4):
            d, a = math.hypot(x, y), math.atan2(y, x) + phase
            limit = r + 2.4 if (a / (2 * math.pi) * teeth) % 1 < 0.5 else r - 0.4
            if r * 0.3 < d <= limit:
                hole = r > 8 and r * 0.45 < d < r * 0.68 and (a / (2 * math.pi) * 4) % 1 > 0.45
                if not hole:
                    part.set(cx + x, cy + y, f"{ramp}.{4 if x + y < -r * 0.5 else 2 if x + y > r * 0.6 else 3}")
    outline(part, -2)
    compose(c, part)


def pipe(c, x, y0, y1) -> None:
    pole(c, x, y1, y0, "copper", 5)
    for y in range(y1 + 8, y0 - 4, 26):
        rect(c, x - 1, y, 7, 4, "bld_brass.3")
        rect(c, x - 1, y + 3, 7, 1, "bld_brass.1")
    rect(c, x - 2, y1 - 3, 9, 4, "copper.4")
    rect(c, x - 2, y1, 9, 1, "copper.1")


def clock_face(c, cx, cy, r, hands=(-0.9, 0.5), ramp="bld_brass") -> None:
    part = layer(c.width, c.height)
    ellipse(part, cx, cy, r + 4, r + 4, f"{ramp}.3")
    outline(part, -2)
    ellipse(part, cx, cy, r, r, "bld_plaster.5")
    compose(c, part)
    for k in range(12):
        a = k * math.pi / 6
        d = r - 2.5
        c.set(round(cx - 0.5 + d * math.sin(a)), round(cy - 0.5 - d * math.cos(a)), "bld_gloom.1")
        if k % 3 == 0 and r > 13:
            c.set(round(cx - 0.5 + (d - 1.6) * math.sin(a)), round(cy - 0.5 - (d - 1.6) * math.cos(a)), "bld_gloom.1")
    for length, a, w in ((r * 0.72, hands[0], 1 if r < 24 else 3), (r * 0.48, hands[1], 2 if r < 24 else 4)):
        x1, y1 = cx + length * math.sin(a), cy - length * math.cos(a)
        for o in range(w):
            line(c, [(round(cx - 0.5) + o - w // 2, round(cy - 0.5)), (round(x1 - 0.5) + o - w // 2, round(y1 - 0.5))], "bld_gloom.0")
    ellipse(c, cx, cy, max(1.6, r / 10), max(1.6, r / 10), f"{ramp}.4")


def telescope(c, cx, y) -> None:
    part = layer(c.width, c.height)
    slanted(part, cx - 8, y + 6, cx + 26, y - 20, "bld_brass", 10)
    slanted(part, cx + 20, y - 18, cx + 32, y - 27, "copper", 12)
    outline(part, -2)
    compose(c, part)


def orrery(c, cx, y) -> None:
    pole(c, cx - 1, y, y + 24, "bld_brass", 3)
    for k in range(48):
        a = k * math.pi / 24
        c.set(round(cx + 20 * math.cos(a)), round(y - 4 + 7 * math.sin(a)), "bld_brass.3" if math.sin(a) > 0 else "bld_brass.2")
    part = layer(c.width, c.height)
    ellipse(part, cx + 0.5, y - 4, 7, 7, "prop_gold.3")
    ellipse(part, cx - 1, y - 6, 3, 3, "prop_gold.5")
    for x, yy, rr, name in ((-17, -1, 4, "bld_glass.3"), (16, 0, 3, "prop_red.3"), (6, -10, 2.5, "bld_verdigris.4")):
        ellipse(part, cx + x, y + yy, rr, rr, name)
    outline(part, -1)
    compose(c, part)


SKULL = ["..bbbbbbb..", ".bbbbbbbbb.", "bbbbbbbbbbb", "bbbbbbbbbbb", "bkkkbbbkkkb", "bkkkbbbkkkb", "bbkbbkbbkbb", ".bbbkkkbbb.", "..bbbbbbb..",
         "..bkbkbkb..", "..bkbkbkb.."]


def skull(c, cx, cy, scale) -> None:
    """The skull of some beast, with horns."""
    part = layer(c.width, c.height)
    for y, row in enumerate(SKULL):
        for x, ch in enumerate(row):
            if ch != ".":
                name = "bld_gloom.0" if ch == "k" else f"bld_bone.{4 if y < 3 else 3 if x < 7 else 2}"
                rect(part, cx + x * scale - round(5.5 * scale), cy + (y - 6) * scale, scale, scale, name)
    for side in (-1, 1):
        for k in range(9):
            x = cx + side * (5 * scale + k * scale * 0.8)
            y = cy - 3 * scale - (k * k) * scale * 0.09
            r = max(1.0, scale * (1.5 - k * 0.12))
            ellipse(part, x, y, r, r, f"bld_bone.{3 if side < 0 else 2}")
    outline(part, -2, {"bld_bone"})
    compose(c, part)


def tusk(c, x, base, h, bend) -> None:
    part = layer(c.width, c.height)
    for k in range(h):
        t = k / h
        w = max(1.0, 7 * (1 - t) ** 0.7)
        cx = x + bend * 12 * t * t
        for i in range(round(cx - w / 2), round(cx + w / 2) + 1):
            part.set(i, base - k, f"bld_bone.{4 if i < cx - w / 5 else 2 if i > cx + w / 5 else 3}")
    outline(part, -2)
    compose(c, part)


def spike(c, x, base, h, ramp) -> None:
    for k in range(h):
        w = 2 if k < h - 6 else 1 if k < h - 2 else 0
        for i in range(-w, w + 1):
            c.set(x + i, base - k, f"{ramp}.{4 if i < 0 else 1 if i == w and w else 3}")


def spike_row(c, x, base, n) -> None:
    for k in range(n):
        spike(c, x + k * 9, base - (k % 2) * 3, 24 + (k * 5) % 7, "wood")
    rect(c, x - 4, base - 12, n * 9 + 1, 3, "bld_bone.3")
    rect(c, x - 4, base - 10, n * 9 + 1, 1, "bld_bone.1")


def brazier(c, cx, base) -> None:
    for dx in (-7, 5):
        slanted(c, cx + dx, base - 16, cx + dx * 13 // 10, base, "iron", 2)
    part = layer(c.width, c.height)
    ellipse(part, cx, base - 17, 11, 5, "iron.2")
    ellipse(part, cx, base - 19, 10, 3.5, "fire.1")
    outline(part, -1, {"iron"})
    compose(c, part)
    flame(c, cx, base - 19, 18, 13, 1)


def boulder(c, cx, base, rx, ry) -> None:
    part = layer(c.width, c.height)
    blob(part, cx, base - ry + 2, rx, ry, "rock", 1, 4)
    for i in range(-rx, rx):
        if part.get(cx + i, base - 2 * ry + 5) not in (None, "clear"):
            part.set(cx + i, base - 2 * ry + 5, "bld_moss.3")
            part.set(cx + i, base - 2 * ry + 4, "bld_moss.4")
    outline(part)
    compose(c, part)


def standing_stone(c, cx, base, w, h) -> None:
    part = layer(c.width, c.height)
    lean = 3
    poly(part, [(cx - w / 2, base), (cx - w / 2 + 4, base - h * 0.8), (cx - w / 5 + lean, base - h), (cx + w / 4 + lean, base - h * 0.94),
                (cx + w / 2 - 1, base - h * 0.7), (cx + w / 2, base)], "rock.3")
    for y in range(base - h, base):
        for x in range(cx - w // 2, cx + w // 2 + 1):
            if part.get(x, y) == "rock.3":
                t = (x - cx) / (w / 2)
                chip = (x * 5 + y * 3) // 9 % 7 == 0
                lv = 4 if t < -0.45 else 2 if t > 0.35 or chip else 3
                part.set(x, y, "bld_moss.3" if y > base - 9 + (x * 7) % 5 else f"rock.{lv}")
    outline(part)
    compose(c, part)
    triskel(c, cx + 1, base - round(h * 0.62), max(6, w // 3 - 1), False)
    for k in range(0, 14, 2):
        c.set(cx - w // 5 + lean + k, base - round(h * 0.97) + k // 7, "bld_moss.4")


def triskel(c, cx, cy, r, plate=True) -> None:
    if plate:
        part = layer(c.width, c.height)
        ellipse(part, cx, cy, r + 4, r + 4, "rock.4")
        outline(part, -3)
        ellipse(part, cx, cy, r + 1, r + 1, "rock.2")
        compose(c, part)
    for k in range(3):
        for s in range(40):
            t = s / 39
            a = k * 2 * math.pi / 3 + t * 3.6 - 1.2
            d = r * 0.86 * t
            x, y = cx + d * math.cos(a), cy + d * math.sin(a)
            size = 3 if r > 12 else 2
            rect(c, round(x) - 1, round(y) - 1, size, size, "bld_ghost.3" if plate else "bld_moss.4")


def mushrooms(c, x, y) -> None:
    for dx, dy, r in ((0, 0, 5), (9, 3, 4), (-7, 4, 3)):
        rect(c, x + dx - 1, y + dy, 3, r + 1, "bld_plaster.4")
        part = layer(c.width, c.height)
        ellipse(part, x + dx + 0.5, y + dy, r, r * 0.65, "prop_red.3")
        outline(part, -2)
        compose(c, part)
        c.set(x + dx - 1, y + dy - 1, "prop_white.5")
        c.set(x + dx + 2, y + dy, "prop_white.5")


def coin(c, cx, cy, r) -> None:
    part = layer(c.width, c.height)
    ellipse(part, cx, cy, r, r, "prop_gold.2")
    ellipse(part, cx - 1, cy - 1, r - 2, r - 2, "prop_gold.4")
    ellipse(part, cx, cy, r - 5, r - 5, "prop_gold.3")
    outline(part, -2)
    compose(c, part)
    glyph = ["...ddd...", "..d.d.d..", ".d..d....", ".d..d....", "..ddddd..", "....d..d.", "....d..d.", "..d.d.d..", "...ddd..."]
    for y, row in enumerate(glyph):
        for x, ch in enumerate(row):
            if ch == "d":
                rect(c, cx - 9 + x * 2, cy - 9 + y * 2, 2, 2, "prop_gold.1")


def lantern(c, cx, y) -> None:
    c.set(cx, y - 8, "bld_ochre.1")
    part = layer(c.width, c.height)
    ellipse(part, cx + 0.5, y, 6, 7, "bld_cloth.3")
    ellipse(part, cx - 0.5, y - 1, 3, 4, "bld_cloth.5")
    outline(part, -2)
    rect(part, cx - 2, y - 9, 5, 2, "bld_ochre.2")
    rect(part, cx - 2, y + 7, 5, 2, "bld_ochre.2")
    compose(c, part)


def bunting(c, x0, x1, y) -> None:
    ramps = ("bld_cloth", "bld_canvas", "prop_blue", "prop_gold")
    for x in range(x0, x1):
        t = (x - x0) / (x1 - x0)
        dip = round(10 * 4 * t * (1 - t))
        c.set(x, y + dip, "bld_ochre.1")
        i, n = (x - x0) % 10, (x - x0) // 10
        if i < 8:
            for j in range(1, 9 - 2 * abs(i - 4) + 1):
                c.set(x, y + dip + j, f"{ramps[n % 4]}.{3 if i < 5 else 2}")


def ladder(c, x, y0, y1) -> None:
    pole(c, x, y0, y1, "bld_ochre", 2)
    pole(c, x + 9, y0, y1, "bld_ochre", 2)
    for y in range(y0 + 4, y1, 7):
        rect(c, x + 2, y, 7, 2, "bld_ochre.3")


def rope(c, x0, y0, x1, y1) -> None:
    line(c, [(x0, y0), (x1, y1)], "prop_burlap.3")


def torn_sail(c, x, y, w, h, left=False) -> None:
    part = layer(c.width, c.height)
    for i in range(w):
        bottom = h - 6 - (i * 13 % 17) * 0.7 - (8 if (i // 6) % 2 else 0)
        for j in range(round(bottom)):
            hole = math.hypot(i - w * 0.55, (j - h * 0.45) * 0.7) < 4.2
            if not hole:
                fold = (i + j // 9) % 9
                part.set(x + (-i if left else i), y + j, f"bld_sail.{2 if fold < 2 else 4 if fold == 5 else 3}")
    outline(part, -2)
    compose(c, part)


def mast(c, cx, base, h, small=False, span=0) -> None:
    w = 4 if small else 7
    span = span or h // 3
    for x0, x1 in ((cx, cx - span - 4), (cx, cx + span + 4)):
        rope(c, x0, base - h + 6, x1, base - (6 if small else 24))
    pole(c, cx - w // 2, base - h, base, "bld_shipwood", w)
    y = base - h + (10 if small else 22)
    rect(c, cx - span, y, 2 * span, 3 if small else 4, "bld_shipwood.4")
    rect(c, cx - span, y + (2 if small else 3), 2 * span, 1, "bld_shipwood.1")
    torn_sail(c, cx - span + 3, y + 3, 2 * span - 8, h // 2 - 4)
    if not small:
        rect(c, cx - 11, base - h - 2, 22, 9, "bld_shipwood.3")
        rect(c, cx - 11, base - h - 2, 22, 2, "bld_shipwood.5")
        rect(c, cx - 11, base - h + 6, 22, 1, "bld_shipwood.0")


def ghost_bell(c, cx, cy) -> None:
    part = layer(c.width, c.height)
    ellipse(part, cx, cy, 20, 20, "bld_shipwood.4")
    outline(part, -3)
    ellipse(part, cx, cy, 16, 16, "bld_gloom.0")
    compose(c, part)
    bell = layer(c.width, c.height)
    poly(bell, [(cx - 4, cy - 12), (cx + 4, cy - 12), (cx + 7, cy + 2), (cx + 11, cy + 8), (cx - 11, cy + 8), (cx - 7, cy + 2)], "bld_ghost.2")
    poly(bell, [(cx - 3, cy - 10), (cx, cy - 10), (cx - 1, cy + 5), (cx - 7, cy + 6)], "bld_ghost.3")
    outline(bell, -1)
    compose(c, bell)
    ellipse(c, cx, cy + 10, 3, 3, "bld_ghost.4")
