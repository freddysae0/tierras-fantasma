"""Icons of catalog section 5.6, first part: the 8 skills of each of the 10
classes and the 8 racial abilities. Engine and ramps: gen_icons_items.py.

A skill is a square tile in the class color (dark at the foot, lighter at the
top, so it reads as a button on the action bar) with a symbol on it. The
symbols say what the skill does in the battles for the Breaches (docs/diseno/
idea.md): the warrior hits hardest, the paladin defends and heals, the hunter
shoots from afar and scouts, the rogue sabotages and steals, the priest
supports, the shaman raises totems, the mage hits many at once, the warlock
wears a Breach down, the druid switches between attack and defense and the
monk is balanced and never falls. They are our own symbols, built from simple
shapes, not copies of any other game's icons.
"""

from __future__ import annotations

import math

from gen_icons_items import Icon, Mask, arc, ellipse, glyph, line, poly, rect, ring, rotate, shift, mirror_x

# ---------------------------------------------------------------- the tile

def tile(color: str) -> Icon:
    """The skill backdrop: a square with cut corners, bands of the class color."""
    i = Icon()
    square = rect(1, 1, 30, 30) - {(1, 1), (30, 1), (1, 30), (30, 30)}
    i.add(square, color, flat=2, ground=True)
    i.add(rect(2, 2, 28, 9) - {(2, 2), (29, 2)}, color, flat=3, ground=True, outline=False, inner=False)
    i.add(rect(2, 22, 28, 8) - {(2, 29), (29, 29)}, color, flat=1, ground=True, outline=False, inner=False)
    return i


def sym(i: Icon, mask: Mask, ramp: str, levels=(2, 3, 4, 5), reach: int = 1, bias: float = 0.5, **kw) -> None:
    """A symbol over the tile: shaded, with its own outline."""
    i.add({(x, y) for x, y in mask if 2 <= x <= 29 and 2 <= y <= 29}, ramp, levels=levels, reach=reach,
          bias=bias, **kw)


def glow(i: Icon, mask: Mask, ramp: str, tone: int = 4) -> None:
    """Light that floats over the symbol (rays, sparks): no outline."""
    i.add({(x, y) for x, y in mask if 2 <= x <= 29 and 2 <= y <= 29}, ramp, flat=tone, outline=False, inner=False)


# ---------------------------------------------------------------- shapes for symbols

def turn(mask: Mask, deg: float, cx: float = 16, cy: float = 16) -> Mask:
    return rotate(mask, cx, cy, deg)


def sword_shape(length: int = 22, cx: float = 16, top: int = 4) -> tuple[Mask, Mask]:
    """Blade and hilt of an upright sword (rotate it after)."""
    blade = poly([(cx - 2, top + 3), (cx, top), (cx + 2, top + 3), (cx + 2, top + length - 8), (cx - 2, top + length - 8)])
    hilt = rect(int(cx - 5), top + length - 8, 11, 2) | rect(int(cx - 1), top + length - 6, 3, 5) \
        | ellipse(cx + 0.5, top + length - 0.5, 1.8)
    return blade, hilt


def axe_shape(cx: float = 16) -> tuple[Mask, Mask]:
    haft = rect(int(cx - 1), 6, 3, 22)
    head = poly([(cx + 1, 7), (cx + 9, 3), (cx + 11, 9), (cx + 9, 16), (cx + 1, 12)])
    return head, haft


def shield_shape(cx: float = 16, cy: float = 15, w: float = 10, h: float = 12) -> Mask:
    return poly([(cx - w, cy - h + 2), (cx, cy - h), (cx + w, cy - h + 2), (cx + w, cy), (cx, cy + h), (cx - w, cy)])


def hammer_shape(cx: float = 16) -> tuple[Mask, Mask]:
    head = rect(int(cx - 7), 5, 15, 8)
    haft = rect(int(cx - 1), 13, 3, 15)
    return head, haft


def dagger_shape(cx: float = 16, top: int = 5) -> tuple[Mask, Mask]:
    blade = poly([(cx - 2.5, top + 13), (cx, top), (cx + 2.5, top + 13)])
    hilt = rect(int(cx - 4), top + 13, 9, 2) | rect(int(cx - 1), top + 15, 3, 5)
    return blade, hilt


def arrow_shape(x0, y0, x1, y1) -> tuple[Mask, Mask, Mask]:
    """Shaft, head and fletching of an arrow from (x0, y0) to the tip (x1, y1)."""
    d = math.hypot(x1 - x0, y1 - y0)
    ux, uy = (x1 - x0) / d, (y1 - y0) / d
    px, py = -uy, ux
    shaft = line([(x0, y0), (x1 - ux * 3, y1 - uy * 3)], 1.6)
    head = poly([(x1, y1), (x1 - ux * 5 + px * 3, y1 - uy * 5 + py * 3), (x1 - ux * 5 - px * 3, y1 - uy * 5 - py * 3)])
    fl = poly([(x0 + ux * 4, y0 + uy * 4), (x0 + px * 3, y0 + py * 3), (x0 - ux, y0 - uy),
               (x0 - px * 3, y0 - py * 3)])
    return shaft, head, fl


def flame_shape(cx: float, base: float, h: float, w: float) -> Mask:
    return poly([(cx, base - h), (cx + w * 0.5, base - h * 0.55), (cx + w * 0.8, base - h * 0.75),
                 (cx + w, base - h * 0.3), (cx + w * 0.7, base), (cx - w * 0.7, base), (cx - w, base - h * 0.35),
                 (cx - w * 0.6, base - h * 0.6), (cx - w * 0.35, base - h * 0.45)])


def drop_shape(cx: float, cy: float, r: float) -> Mask:
    return ellipse(cx, cy, r) | poly([(cx - r * 0.8, cy - r * 0.5), (cx, cy - r * 2.3), (cx + r * 0.8, cy - r * 0.5)])


def star_shape(cx: float, cy: float, r_out: float, r_in: float, points: int = 4, rot: float = -90) -> Mask:
    pts = []
    for k in range(points * 2):
        r = r_out if k % 2 == 0 else r_in
        a = math.radians(rot + 180 * k / points)
        pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    return poly(pts)


def bolt_shape(x: float = 16, y: float = 3, s: float = 1.0) -> Mask:
    pts = [(x + 2 * s, y), (x + 8 * s, y), (x + 3 * s, y + 10 * s), (x + 8 * s, y + 10 * s), (x - 4 * s, y + 25 * s),
           (x, y + 13 * s), (x - 5 * s, y + 13 * s)]
    return poly(pts)


def heart_shape(cx: float, cy: float, r: float) -> Mask:
    return ellipse(cx - r * 0.55, cy - r * 0.3, r * 0.62) | ellipse(cx + r * 0.55, cy - r * 0.3, r * 0.62) \
        | poly([(cx - r * 1.15, cy - r * 0.2), (cx, cy + r * 1.1), (cx + r * 1.15, cy - r * 0.2)])


def hand_shape(cx: float = 16, cy: float = 18) -> Mask:
    """An open palm, fingers up (one solid shape; the gaps are painted after)."""
    palm = rect(int(cx - 6), int(cy - 2), 13, 9) | ellipse(cx + 0.5, cy + 7, 6.5, 3)
    fingers = set()
    for dx, h in ((-6, 7), (-3, 10), (0, 11), (3, 9)):
        fingers |= rect(int(cx + dx), int(cy - h), 3, int(h) + 1) | ellipse(cx + dx + 1.5, cy - h + 0.5, 1.5)
    thumb = line([(cx + 5, cy + 3), (cx + 9, cy - 3)], 3.4)
    return palm | fingers | thumb


def fist_shape(cx: float = 16, cy: float = 16) -> Mask:
    return poly([(cx - 8, cy - 4), (cx + 6, cy - 6), (cx + 9, cy), (cx + 7, cy + 7), (cx - 6, cy + 8),
                 (cx - 9, cy + 2)])


def eye_shape(cx: float, cy: float, rx: float, ry: float) -> tuple[Mask, Mask]:
    white = ellipse(cx, cy, rx, ry) & (ellipse(cx, cy - ry * 1.2, rx * 1.1, ry * 2.1)
                                      & ellipse(cx, cy + ry * 1.2, rx * 1.1, ry * 2.1))
    iris = ellipse(cx, cy, ry * 0.85)
    return white, iris


def leaf_shape(cx, cy, length, width, ang) -> Mask:
    return rotate(ellipse(cx, cy, length / 2, width / 2), cx, cy, ang)


def cloud_shape(cx: float, cy: float, s: float = 1.0) -> Mask:
    return ellipse(cx - 5 * s, cy + 1 * s, 4.5 * s, 3.6 * s) | ellipse(cx + 1 * s, cy - 2 * s, 5.5 * s, 4.5 * s) \
        | ellipse(cx + 6 * s, cy + 1 * s, 4 * s, 3.4 * s) | rect(int(cx - 8 * s), int(cy + 1 * s), int(15 * s), int(4 * s))


def totem_shape(cx: float = 16) -> Mask:
    return rect(int(cx - 4), 7, 9, 21) | rect(int(cx - 7), 9, 15, 3) | poly([(cx - 5, 7), (cx, 3), (cx + 5, 7)])


def paw_shape(cx: float, cy: float, s: float = 1.0) -> Mask:
    m = ellipse(cx, cy + 2 * s, 3.6 * s, 3 * s)
    for dx, dy in ((-4, -2.5), (-1.4, -5), (1.6, -5), (4.2, -2.5)):
        m |= ellipse(cx + dx * s, cy + dy * s, 1.5 * s, 1.8 * s)
    return m


def moon_shape(cx: float, cy: float, r: float) -> Mask:
    return ellipse(cx, cy, r) - ellipse(cx + r * 0.55, cy - r * 0.25, r * 0.85)


def boot_shape(cx: float = 14, cy: float = 16) -> Mask:
    return rect(int(cx - 3), int(cy - 9), 7, 12) | poly([(cx - 3, cy + 2), (cx + 4, cy + 1), (cx + 10, cy + 5),
                                                         (cx + 10, cy + 8), (cx - 3, cy + 8)])


def speed_lines(y_list, x0: int, x1: int) -> Mask:
    m = set()
    for y in y_list:
        m |= line([(x0, y), (x1, y)])
    return m


def skull_shape(cx: float = 16, cy: float = 14) -> tuple[Mask, Mask]:
    head = ellipse(cx, cy, 8, 7.5) | rect(int(cx - 4), int(cy + 4), 9, 6)
    holes = ellipse(cx - 3, cy + 1, 2.2) | ellipse(cx + 3.5, cy + 1, 2.2) | rect(int(cx), int(cy + 5), 1, 2)
    return head, holes


# ---------------------------------------------------------------- warrior

W, WM = "it_c_warrior", "it_steel"


def warrior_heavy_strike():
    i = tile(W)
    blade, hilt = sword_shape(24)
    glow(i, star_shape(22, 9, 7, 2.5, 4, -45) | star_shape(22, 9, 5, 2, 4, 0), "it_holy", 5)
    sym(i, turn(blade, 35), WM)
    sym(i, turn(hilt, 35), "it_bronze")
    return i


def warrior_charge():
    i = tile(W)
    glow(i, speed_lines((9, 14, 19), 3, 12), "it_c_warrior", 5)
    sym(i, boot_shape(17, 15), "it_leather_light")
    sym(i, rect(15, 21, 12, 2), WM, levels=(3, 4, 4, 5))
    return i


def warrior_war_cry():
    i = tile(W)
    # a war horn: a thick curved horn growing from the mouthpiece (left) to
    # the bell (right), bronze bands, and the blast coming out
    horn = set()
    for k in range(15):
        t = k / 14
        x = 5 + 15 * t
        y = 24 - 14 * t + 6 * t * (1 - t) * -1
        horn |= ellipse(x, y, 1.6 + 3.6 * t)
    sym(i, horn, "it_bone", levels=(2, 3, 4, 5), reach=2)
    sym(i, ellipse(20.5, 10.5, 3, 4.4), "it_bone", levels=(1, 1, 2, 2), outline=False)
    for t in (0.35, 0.65):
        x, y = 5 + 15 * t, 24 - 14 * t - 6 * t * (1 - t)
        sym(i, turn(rect(int(x) - 1, int(y - 2 - 3 * t), 2, int(5 + 6 * t)), 35, x, y), "it_bronze",
            levels=(3, 4, 4, 5))
    glow(i, arc(21, 10, 7, -70, 30, 1.6) | arc(21, 10, 10.5, -65, 25, 1.6), "it_holy", 5)
    return i


def warrior_whirlwind():
    i = tile(W)
    glow(i, arc(16, 16, 12, 200, 340, 1.4) | arc(16, 16, 12, 20, 160, 1.4), "it_c_warrior", 5)
    for ang in (45, -45):
        head, haft = axe_shape()
        sym(i, turn(haft, ang), "it_wood")
        sym(i, turn(head, ang), WM)
    return i


def warrior_sunder():
    i = tile(W)
    sh = shield_shape(16, 16, 10, 12)
    sym(i, sh, "it_iron", levels=(2, 3, 3, 4), reach=2)
    crack = line([(14, 4), (17, 10), (13, 15), (18, 21), (15, 27)], 2)
    i.paint(crack & sh, "it_c_warrior.1")
    glow(i, star_shape(8, 9, 4, 1.5) | star_shape(24, 22, 3.5, 1.2), "it_holy", 5)
    return i


def warrior_endurance():
    i = tile(W)
    helm = ellipse(16, 15, 9, 9) - rect(0, 18, 32, 14) | rect(7, 15, 19, 9)
    sym(i, helm, "it_iron", levels=(2, 3, 4, 5), reach=2)
    i.paint(rect(9, 17, 15, 2) | rect(15, 17, 2, 7), "it_iron.0")
    glow(i, arc(16, 16, 13, 200, 340, 1.4), "it_holy", 4)
    return i


def warrior_cleave():
    i = tile(W)
    glow(i, arc(10, 22, 15, -95, 5, 2.4), "it_holy", 5)
    head, haft = axe_shape(13)
    sym(i, turn(haft, -30, 13, 16), "it_wood")
    sym(i, turn(head, -30, 13, 16), WM)
    return i


def warrior_bloodrage():
    i = tile(W)
    sym(i, flame_shape(16, 28, 24, 11), "it_fire", levels=(2, 3, 4, 5), reach=2)
    sym(i, drop_shape(16, 20, 5), "it_blood", levels=(2, 3, 4, 5))
    return i


# ---------------------------------------------------------------- paladin

P, PM = "it_c_paladin", "it_silver"


def paladin_holy_shield():
    i = tile(P)
    glow(i, star_shape(16, 15, 14, 5, 8, -90), "it_holy", 4)
    sh = shield_shape(16, 15, 8, 10)
    sym(i, sh, PM, reach=2)
    sym(i, ellipse(16, 13, 3) , "it_holy", levels=(3, 4, 5, 5))
    return i


def paladin_healing_light():
    i = tile(P)
    glow(i, star_shape(16, 7, 8, 3, 4, -45), "it_holy", 4)
    glow(i, ellipse(16, 7, 2.5), "it_holy", 5)
    sym(i, hand_shape(15, 20) - rect(0, 0, 32, 12), "it_skin_human", reach=2)
    finger_gaps(i, 15, 20, "it_skin_human")
    return i


def paladin_consecration():
    i = tile(P)
    sym(i, ellipse(16, 23, 12, 4.5), "it_holy", levels=(3, 4, 4, 5))
    for x, h in ((8, 9), (12, 14), (16, 18), (20, 14), (24, 9)):
        glow(i, line([(x, 22), (x, 22 - h)], 1.6), "it_holy", 5)
    return i


def paladin_hammer():
    i = tile(P)
    head, haft = hammer_shape()
    glow(i, star_shape(16, 9, 13, 4, 6, -90), "it_holy", 4)
    sym(i, turn(haft, 25), "it_wood")
    sym(i, turn(head, 25), PM, reach=2)
    return i


def paladin_aegis():
    i = tile(P)
    sym(i, ring(16, 22, 13, 11, 16, 14) - rect(0, 23, 32, 10), "it_holy", levels=(3, 4, 5, 5))
    sh = shield_shape(16, 17, 6, 8)
    sym(i, sh, PM, reach=2)
    sym(i, rect(3, 25, 26, 2), "it_holy", levels=(3, 4, 4, 5))
    return i


def paladin_bless_gear():
    i = tile(P)
    blade, hilt = sword_shape(24)
    sym(i, turn(blade, -35), PM)
    sym(i, turn(hilt, -35), "it_gold")
    glow(i, star_shape(8, 9, 4, 1.4) | star_shape(24, 21, 4, 1.4) | star_shape(23, 7, 2.6, 1), "it_holy", 5)
    return i


def paladin_lantern():
    i = tile(P)
    sym(i, ring(16, 6, 3, 1.5), "it_gold")
    body = rect(10, 9, 13, 16)
    sym(i, body, "it_gold", levels=(1, 2, 3, 4))
    glow(i, rect(12, 11, 9, 12), "it_holy", 5)
    sym(i, flame_shape(16, 22, 9, 3), "it_fire", levels=(3, 4, 5, 5))
    sym(i, rect(9, 25, 15, 3), "it_gold", levels=(2, 3, 3, 4))
    return i


def paladin_sacrifice():
    i = tile(P)
    sh = shield_shape(16, 15, 11, 13)
    sym(i, sh, PM, levels=(2, 3, 3, 4), reach=2)
    sym(i, heart_shape(16, 15, 6), "it_red", levels=(2, 3, 4, 5))
    return i


# ---------------------------------------------------------------- hunter

H = "it_c_hunter"


def hunter_aimed_shot():
    i = tile(H)
    sym(i, ring(19, 13, 8, 5.5), "it_red", levels=(3, 4, 4, 5))
    sym(i, ellipse(19, 13, 2.5), "it_red", levels=(3, 4, 4, 5))
    shaft, head, fl = arrow_shape(4, 28, 18, 14)
    sym(i, fl, "it_white")
    sym(i, shaft, "it_wood")
    sym(i, head, "it_steel")
    return i


def hunter_volley():
    i = tile(H)
    for x in (8, 15, 22):
        shaft, head, fl = arrow_shape(x + 4, 4, x - 1, 24)
        sym(i, fl, "it_white")
        sym(i, shaft, "it_wood")
        sym(i, head, "it_steel")
    return i


def hunter_track():
    i = tile(H)
    # one big paw print, and the smaller ones of the trail behind it
    sym(i, paw_shape(19, 13, 1.5), "it_root", levels=(3, 4, 4, 5), reach=2)
    sym(i, paw_shape(9, 24, 0.75), "it_root", levels=(2, 3, 3, 4))
    sym(i, paw_shape(4.5, 29, 0.5), "it_root", levels=(2, 2, 3, 3))
    return i


def grow_cheap(m: Mask) -> Mask:
    return m | {(x + dx, y + dy) for x, y in m for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))}


def hunter_hawk_eye():
    i = tile(H)
    white, iris = eye_shape(16, 16, 12, 6)
    sym(i, white, "it_white", levels=(3, 4, 4, 5))
    sym(i, iris, "it_gold", levels=(2, 3, 4, 5))
    i.paint(ellipse(16, 16, 1.6), "it_gold.0")
    i.px(14, 14, "it_white.5")
    return i


def hunter_snare():
    i = tile(H)
    sym(i, ring(16, 19, 10, 7.5, 6, 4), "it_root", levels=(2, 3, 4, 4))
    sym(i, line([(16, 13), (16, 7), (24, 4)], 2), "it_root", levels=(2, 3, 4, 4))
    sym(i, rect(14, 11, 5, 3), "it_leather", levels=(2, 3, 3, 4))
    return i


def hunter_companion():
    i = tile(H)
    # a wolf's head in profile, looking left: pointed ear, long snout, open eye
    head = poly([(4, 18), (9, 13), (14, 11), (16, 4), (19, 10), (22, 9), (27, 15), (27, 22), (22, 27), (14, 27),
                 (10, 22), (4, 21)])
    sym(i, head, "it_fur_grey", levels=(2, 3, 4, 5), reach=2)
    sym(i, poly([(16, 6), (18, 11), (15, 11)]), "it_fur_grey", levels=(1, 1, 2, 2), outline=False)
    i.paint(line([(5, 20), (11, 21)]), "it_fur_grey.1")
    i.paint(rect(3, 18, 2, 2), "it_fur_grey.0")
    i.paint(rect(13, 15, 2, 1), "it_gold.4")
    i.px(14, 16, "it_fur_grey.0")
    i.paint(line([(17, 25), (24, 18)]), "it_fur_grey.2")
    return i


def hunter_camouflage():
    i = tile(H)
    for cx, cy, ang in ((10, 12, -40), (20, 10, 40), (9, 21, -150), (22, 21, 150), (16, 16, -90)):
        sym(i, leaf_shape(cx, cy, 11, 6, ang), "it_leaf", levels=(2, 3, 4, 5))
    white, iris = eye_shape(16, 17, 5, 2.4)
    sym(i, white, "it_white", levels=(4, 4, 5, 5))
    i.paint(ellipse(16, 17, 1.2), "it_leaf.0")
    return i


def hunter_scout():
    i = tile(H)
    # a compass: brass ring, a slim needle (red north, pale south)
    sym(i, ellipse(16, 16, 12), "it_bronze", levels=(2, 3, 4, 4), reach=2)
    sym(i, ellipse(16, 16, 9.5), "it_paper", levels=(3, 4, 4, 5), outline=False)
    for k in range(8):
        a = math.radians(k * 45)
        i.px(round(16 + 8 * math.cos(a)), round(16 + 8 * math.sin(a)), "it_paper.1")
    sym(i, turn(poly([(13.5, 16), (16, 6), (18.5, 16)]), 30), "it_red", levels=(3, 4, 4, 5))
    sym(i, turn(poly([(13.5, 16), (16, 26), (18.5, 16)]), 30), "it_white", levels=(2, 3, 3, 4))
    i.paint(ellipse(16.5, 16.5, 1.2), "it_bronze.2")
    return i


# ---------------------------------------------------------------- rogue

R = "it_c_rogue"


def rogue_backstab():
    i = tile(R)
    blade = poly([(10, 5), (22, 5), (16, 25)])
    sym(i, blade, "it_steel", levels=(3, 4, 4, 5), reach=2)
    i.paint(line([(16, 7), (16, 21)]), "it_steel.2")
    sym(i, rect(9, 3, 15, 3), "it_leather", levels=(2, 3, 4, 4))
    sym(i, drop_shape(23, 26, 2.2) | drop_shape(9, 24, 1.8), "it_blood", levels=(3, 4, 4, 5))
    return i


def rogue_sabotage():
    i = tile(R)
    # the enemy's shield split in two halves, the dagger that broke it in the gap
    sh = shield_shape(16, 17, 11, 12)
    left = {(x, y) for x, y in sh if x < 15 - (y - 5) // 6}
    right = {(x + 2, y + 1) for x, y in sh if x > 16 - (y - 5) // 6}
    sym(i, left, "it_iron", levels=(2, 3, 4, 4), reach=2)
    sym(i, right, "it_iron", levels=(1, 2, 3, 3), reach=2)
    blade = poly([(14, 3), (19, 3), (16.5, 21)])
    sym(i, blade, "it_steel", levels=(3, 4, 5, 5), reach=1)
    sym(i, rect(12, 1, 10, 3), "it_leather_light", levels=(2, 3, 4, 4))
    glow(i, star_shape(16, 22, 4, 1.3, 4, -45), "it_holy", 5)
    return i


def rogue_smoke_bomb():
    i = tile(R)
    sym(i, cloud_shape(16, 10, 1.1) | cloud_shape(12, 18, 0.9), "it_fur_grey", levels=(3, 4, 4, 5), reach=2)
    sym(i, ellipse(20, 23, 5), "it_coal", levels=(2, 3, 4, 5))
    sym(i, line([(22, 18), (24, 15)], 1.4), "it_fire", levels=(4, 5, 5, 5))
    return i


def rogue_poison_blade():
    i = tile(R)
    blade = turn(poly([(11, 8), (21, 8), (16, 26)]), 35)
    sym(i, blade, "it_steel", levels=(3, 4, 4, 5), reach=2)
    sym(i, turn(rect(9, 5, 15, 3), 35), "it_leather", levels=(2, 3, 4, 4))
    sym(i, turn(poly([(13, 14), (19, 14), (16, 24)]), 35) & blade, "it_poison_green", levels=(3, 4, 4, 5),
        outline=False)
    sym(i, drop_shape(8, 25, 2.4) | drop_shape(13, 28, 1.6), "it_poison_green", levels=(3, 4, 4, 5))
    return i


def rogue_pickpocket():
    i = tile(R)
    sym(i, ellipse(18, 21, 8, 7.5) | poly([(13, 14), (23, 14), (26, 9), (10, 9)]), "it_leather", reach=2)
    sym(i, rect(12, 13, 12, 2), "it_red", levels=(3, 3, 4, 4))
    sym(i, ellipse(19, 21, 3, 2.4), "it_gold", levels=(3, 4, 5, 5))
    # two fingers pinching the purse string
    sym(i, line([(3, 7), (11, 11)], 3.4) | line([(10, 8), (14, 9)], 2.2), "it_skin_human", levels=(2, 3, 4, 4))
    return i


def rogue_stealth():
    i = tile(R)
    hood = ellipse(16, 15, 11, 12) | poly([(5, 15), (16, 30), (27, 15)])
    sym(i, hood, "it_shadow", levels=(1, 2, 3, 4), reach=2)
    sym(i, ellipse(16, 17, 6.5, 7), "it_coal", levels=(1, 1, 1, 2), outline=False)
    glow(i, rect(12, 16, 2, 1) | rect(18, 16, 2, 1), "it_gold", 5)
    return i


def rogue_lockpick():
    i = tile(R)
    sym(i, ring(13, 11, 6, 3.4, 6, 3.6) - rect(0, 12, 32, 20), "it_steel")
    sym(i, rect(6, 12, 15, 13), "it_bronze", levels=(1, 2, 3, 4), reach=2)
    i.paint(ellipse(13, 17, 1.6) | rect(12, 18, 2, 3), "it_bronze.0")
    sym(i, line([(14, 19), (27, 9)], 1.4) | line([(15, 21), (27, 15)], 1.4), "it_silver", levels=(4, 4, 5, 5))
    return i


def rogue_caltrops():
    i = tile(R)
    for cx, cy in ((10, 11), (22, 10), (11, 23), (22, 22)):
        spikes = set()
        for a in (-90, 30, 150):
            r = math.radians(a)
            spikes |= poly([(cx - 3 * math.sin(r), cy + 3 * math.cos(r)), (cx + 8.5 * math.cos(r), cy + 8.5 * math.sin(r)),
                            (cx + 3 * math.sin(r), cy - 3 * math.cos(r))])
        sym(i, spikes | ellipse(cx + 0.5, cy + 0.5, 2.4), "it_steel", levels=(3, 4, 4, 5))
    return i


# ---------------------------------------------------------------- priest

PR = "it_c_priest"


def priest_heal():
    i = tile(PR)
    glow(i, star_shape(16, 16, 14, 5, 8, -90), "it_holy", 3)
    sym(i, heart_shape(16, 16, 8), "it_heal_minor", levels=(2, 3, 4, 5), reach=2)
    glow(i, star_shape(13, 13, 3, 1), "it_white", 5)
    return i


def priest_renew():
    i = tile(PR)
    glow(i, arc(16, 16, 11, 180, 450, 1.6), "it_holy", 4)
    sym(i, line([(16, 26), (16, 15)], 2), "it_leaf", levels=(2, 3, 4, 4))
    sym(i, leaf_shape(12, 13, 8, 4.4, -140) | leaf_shape(20, 11, 8, 4.4, -40), "it_leaf", levels=(2, 3, 4, 5))
    return i


def priest_wisdom():
    i = tile(PR)
    glow(i, star_shape(16, 9, 12, 4, 6, -90), "it_holy", 4)
    book = poly([(4, 16), (16, 19), (28, 16), (28, 26), (16, 29), (4, 26)])
    sym(i, book, "it_paper", levels=(2, 3, 4, 5), reach=2)
    i.paint(line([(16, 19), (16, 28)]), "it_paper.1")
    sym(i, rect(4, 26, 25, 2), "it_red", levels=(2, 3, 3, 3))
    return i


def priest_ward():
    i = tile(PR)
    sym(i, ring(16, 16, 12, 9), "it_holy", levels=(3, 4, 5, 5))
    figure = ellipse(16, 12, 3) | poly([(11, 24), (13, 16), (19, 16), (21, 24)])
    sym(i, figure, "it_white", levels=(2, 3, 4, 4))
    return i


def priest_prayer():
    i = tile(PR)
    glow(i, line([(16, 3), (16, 7)], 1) | line([(8, 6), (10, 9)], 1) | line([(24, 6), (22, 9)], 1), "it_holy", 5)
    hands = poly([(16, 9), (21, 18), (22, 26), (16, 28), (10, 26), (11, 18)])
    sym(i, hands, "it_skin_human", reach=2)
    i.paint(line([(16, 10), (16, 27)]), "it_skin_human.1")
    sym(i, rect(9, 24, 15, 3), "it_white", levels=(3, 4, 4, 5))
    return i


def priest_remedy():
    i = tile(PR)
    body = ellipse(16, 20, 8, 7.5) | rect(13, 8, 6, 8)
    sym(i, body, "it_glass", levels=(3, 4, 4, 5), reach=2)
    sym(i, ellipse(16, 21, 6, 5) & body, "it_nature", levels=(2, 3, 4, 5), outline=False)
    sym(i, rect(13, 4, 6, 4), "it_wood")
    glow(i, star_shape(24, 8, 4, 1.3), "it_holy", 5)
    return i


def priest_candle():
    i = tile(PR)
    glow(i, ellipse(16, 9, 6, 7), "it_holy", 3)
    sym(i, rect(12, 14, 9, 13), "it_cream", levels=(2, 3, 4, 5), reach=2)
    sym(i, flame_shape(16.5, 13, 9, 3), "it_fire", levels=(3, 4, 5, 5))
    sym(i, rect(9, 26, 15, 3), "it_gold", levels=(2, 3, 4, 4))
    return i


def priest_resurrect():
    i = tile(PR)
    glow(i, rect(14, 2, 5, 28), "it_holy", 4)
    glow(i, rect(15, 2, 3, 28), "it_white", 5)
    for side in (-1, 1):
        wing = poly([(16, 16), (16 + side * 13, 8), (16 + side * 11, 14), (16 + side * 13, 15), (16 + side * 9, 20)])
        sym(i, wing, "it_white", levels=(2, 3, 4, 5))
    return i


# ---------------------------------------------------------------- shaman

S = "it_c_shaman"


def shaman_stone_totem():
    i = tile(S)
    sym(i, totem_shape(), "it_stone", levels=(1, 2, 3, 4), reach=2)
    i.paint(rect(13, 14, 2, 2) | rect(18, 14, 2, 2) | rect(13, 20, 7, 1), "it_stone.0")
    glow(i, rect(4, 27, 24, 1), "it_jade", 5)
    return i


def shaman_storm_totem():
    i = tile(S)
    sym(i, totem_shape(12), "it_wood", levels=(1, 2, 3, 4), reach=2)
    i.paint(rect(9, 14, 2, 2) | rect(14, 14, 2, 2), "it_wood.0")
    sym(i, bolt_shape(21, 3, 0.8), "it_storm", levels=(3, 4, 5, 5))
    return i


def shaman_lightning():
    i = tile(S)
    sym(i, bolt_shape(15, 2, 1.1), "it_storm", levels=(3, 4, 5, 5), reach=2)
    glow(i, star_shape(9, 26, 4, 1.4) | star_shape(24, 25, 3, 1), "it_white", 5)
    return i


def shaman_earth_shock():
    i = tile(S)
    sym(i, poly([(2, 24), (30, 24), (30, 30), (2, 30)]), "it_root", levels=(1, 2, 3, 3))
    i.paint(line([(16, 24), (14, 27), (17, 29)]), "it_root.0")
    for cx, cy, r in ((9, 12, 3.4), (17, 7, 4), (24, 14, 3)):
        sym(i, ellipse(cx, cy, r), "it_stone", levels=(2, 3, 4, 5))
    glow(i, line([(12, 22), (10, 17)]) | line([(17, 22), (17, 13)]) | line([(21, 22), (23, 18)]), "it_root", 5)
    return i


def shaman_healing_rain():
    i = tile(S)
    sym(i, cloud_shape(16, 10, 1.1), "it_white", levels=(2, 3, 4, 5), reach=2)
    for x, y in ((9, 20), (15, 24), (21, 20), (12, 27), (24, 26)):
        sym(i, drop_shape(x, y, 1.6), "it_water", levels=(3, 4, 4, 5))
    return i


def shaman_wind():
    i = tile(S)
    for r, cy, a0 in ((10, 9, 180), (8, 16, 200), (6, 22, 190)):
        sym(i, arc(16, cy + r * 0.4, r, a0, a0 + 230, 3), "it_mist", levels=(3, 4, 5, 5))
    return i


def shaman_ancestor():
    i = tile(S)
    mask = poly([(8, 5), (24, 5), (26, 15), (21, 27), (11, 27), (6, 15)])
    sym(i, mask, "it_jade", levels=(2, 3, 4, 5), reach=2)
    glow(i, rect(10, 12, 4, 3) | rect(18, 12, 4, 3), "it_eye_glow", 5)
    i.paint(rect(12, 21, 8, 2), "it_jade.0")
    i.paint(line([(16, 6), (16, 10)]), "it_jade.1")
    return i


def shaman_nature_energy():
    i = tile(S)
    sym(i, leaf_shape(16, 15, 22, 13, -60), "it_leaf", levels=(2, 3, 4, 5), reach=2)
    sym(i, bolt_shape(15, 7, 0.6), "it_gather", levels=(4, 5, 5, 5))
    return i


# ---------------------------------------------------------------- mage

M = "it_c_mage"


def mage_fireball():
    i = tile(M)
    sym(i, poly([(5, 27), (12, 14), (17, 19)]) | poly([(3, 20), (11, 12), (13, 17)]), "it_fire", levels=(2, 3, 3, 4))
    sym(i, ellipse(19, 13, 8), "it_fire", levels=(3, 4, 5, 5), reach=2)
    glow(i, ellipse(17, 11, 3), "it_white", 5)
    return i


def mage_frost_nova():
    i = tile(M)
    flake = set()
    for a in range(0, 180, 60):
        flake |= turn(rect(15, 3, 3, 26), a)
        for side in (-1, 1):
            flake |= turn(line([(16, 8), (16 + side * 4, 5)], 1.6) | line([(16, 24), (16 + side * 4, 27)], 1.6), a)
    sym(i, flake, "it_frost", levels=(3, 4, 5, 5))
    return i


def mage_flame_rain():
    i = tile(M)
    for x, y in ((8, 8), (18, 5), (24, 14), (12, 18)):
        sym(i, line([(x + 5, y - 5), (x, y)], 2) | ellipse(x, y + 1, 2.6), "it_fire", levels=(3, 4, 5, 5))
    sym(i, rect(3, 26, 26, 3), "it_ember", levels=(2, 3, 4, 4))
    return i


def mage_arcane_bolt():
    i = tile(M)
    sym(i, poly([(4, 28), (14, 15), (18, 19)]), "it_arcane", levels=(2, 3, 3, 4))
    sym(i, star_shape(19, 13, 10, 3.6, 4, -45), "it_arcane", levels=(3, 4, 5, 5), reach=2)
    glow(i, ellipse(19, 13, 2.2), "it_white", 5)
    return i


def mage_blizzard():
    i = tile(M)
    sym(i, cloud_shape(16, 9, 1.1), "it_frost", levels=(1, 2, 3, 4), reach=2)
    for x, y in ((8, 18), (15, 22), (22, 18), (11, 26), (20, 27)):
        sym(i, poly([(x, y - 3), (x + 1.5, y), (x, y + 3), (x - 1.5, y)]), "it_frost", levels=(4, 5, 5, 5))
    return i


def mage_enchant():
    i = tile(M)
    sym(i, ring(16, 18, 8, 5.4), "it_gold", reach=2)
    sym(i, poly([(13, 8), (19, 8), (21, 11), (16, 15), (11, 11)]), "it_sapphire", levels=(3, 4, 5, 5))
    glow(i, star_shape(6, 8, 3.4, 1.2) | star_shape(26, 12, 3, 1) | star_shape(24, 27, 3.4, 1.2), "it_arcane", 5)
    return i


def mage_teleport():
    i = tile(M)
    for r in (12, 8.5, 5):
        sym(i, ring(16, 16, r, r - 2, r * 0.75, r * 0.75 - 1.6), "it_arcane", levels=(3, 4, 5, 5))
    glow(i, ellipse(16, 16, 2.4, 1.6), "it_white", 5)
    return i


def mage_arcane_ward():
    i = tile(M)
    hexa = poly([(16, 3), (27, 9), (27, 23), (16, 29), (5, 23), (5, 9)])
    sym(i, hexa - poly([(16, 6), (24, 11), (24, 21), (16, 26), (8, 21), (8, 11)]), "it_arcane", levels=(3, 4, 5, 5))
    sym(i, ring(16, 16, 5, 3), "it_arcane", levels=(4, 5, 5, 5))
    glow(i, ellipse(16, 16, 1.6), "it_white", 5)
    return i


# ---------------------------------------------------------------- warlock

K = "it_c_warlock"


def warlock_curse():
    i = tile(K)
    white, iris = eye_shape(16, 13, 12, 6.5)
    sym(i, white, "it_fel", levels=(2, 3, 4, 5))
    sym(i, iris, "it_shadow", levels=(1, 2, 2, 3))
    i.paint(rect(16, 10, 1, 7), "it_fel.5")
    sym(i, drop_shape(16, 25, 2.4), "it_fel", levels=(3, 4, 4, 5))
    return i


def warlock_drain():
    i = tile(K)
    sym(i, ellipse(8, 22, 4.5), "it_red", levels=(2, 3, 4, 5))
    sym(i, ellipse(24, 9, 4.5), "it_fel", levels=(2, 3, 4, 5))
    stream = line([(11, 19), (14, 14), (18, 16), (21, 11)], 2)
    sym(i, stream, "it_fel", levels=(4, 4, 5, 5))
    return i


def warlock_corruption():
    i = tile(K)
    sym(i, ellipse(16, 16, 5), "it_shadow", levels=(2, 3, 4, 4), reach=2)
    veins = set()
    for a in range(0, 360, 60):
        r = math.radians(a)
        veins |= line([(16 + 5 * math.cos(r), 16 + 5 * math.sin(r)), (16 + 9 * math.cos(r + 0.3), 16 + 9 * math.sin(r + 0.3)),
                       (16 + 13 * math.cos(r), 16 + 13 * math.sin(r))], 1.6)
    sym(i, veins, "it_fel", levels=(3, 4, 4, 5))
    return i


def warlock_summon_helper():
    i = tile(K)
    # a little horned helper carrying a sack: it gathers for the warlock
    sym(i, ellipse(21, 22, 6, 5.5), "it_linen", levels=(2, 3, 3, 4))
    head = ellipse(13, 14, 6, 5.5) | poly([(8, 11), (6, 4), (11, 9)]) | poly([(18, 11), (20, 4), (15, 9)])
    sym(i, head, "it_c_warlock", levels=(2, 3, 4, 5), reach=2)
    sym(i, rect(10, 19, 7, 8), "it_c_warlock", levels=(2, 3, 3, 4))
    glow(i, rect(10, 13, 2, 2) | rect(15, 13, 2, 2), "it_fel", 5)
    return i


def warlock_shadow_bolt():
    i = tile(K)
    sym(i, poly([(4, 28), (12, 16), (16, 20)]), "it_shadow", levels=(2, 3, 3, 4))
    sym(i, ellipse(19, 13, 8), "it_shadow", levels=(2, 3, 4, 5), reach=2)
    glow(i, ellipse(19, 13, 3.4), "it_fel", 4)
    return i


def warlock_hex_breach():
    i = tile(K)
    crystal = poly([(16, 3), (22, 10), (20, 28), (12, 28), (10, 10)])
    sym(i, crystal, "it_veil", levels=(2, 3, 4, 5), reach=2)
    i.paint(line([(14, 8), (18, 14), (14, 20), (17, 26)]), "it_veil.0")
    chain = set()
    for k in range(5):
        chain |= ring(6 + k * 5, 18 - k * 1.5, 2.6, 1.2)
    sym(i, chain, "it_iron", levels=(3, 4, 4, 5))
    return i


def warlock_dark_pact():
    i = tile(K)
    sym(i, rect(7, 6, 18, 20), "it_paper", levels=(2, 3, 4, 4), reach=2)
    for y in (9, 12, 15):
        i.paint(line([(10, y), (22, y)]), "it_paper.1")
    sym(i, ellipse(19, 22, 4), "it_blood", levels=(2, 3, 4, 5))
    sym(i, poly([(10, 26), (12, 20), (14, 26)]), "it_blood", levels=(3, 3, 4, 4))
    return i


def warlock_fear():
    i = tile(K)
    ghost = ellipse(16, 13, 9, 9) | rect(7, 13, 19, 10) | poly([(7, 22), (10, 28), (13, 23), (16, 28), (19, 23),
                                                                (22, 28), (25, 22)])
    sym(i, ghost, "it_mist", levels=(2, 3, 4, 5), reach=2)
    i.paint(ellipse(12.5, 12, 1.8, 2.4) | ellipse(19.5, 12, 1.8, 2.4) | ellipse(16, 19, 2, 3), "it_shadow.1")
    return i


# ---------------------------------------------------------------- druid

D = "it_c_druid"


def druid_barkskin():
    i = tile(D)
    sh = shield_shape(16, 15, 10, 12)
    sym(i, sh, "it_wood", levels=(1, 2, 3, 4), reach=2)
    for x in (11, 16, 21):
        i.paint(line([(x, 6), (x + 1, 14), (x - 1, 22)]) & sh, "it_wood.1")
    sym(i, leaf_shape(22, 6, 8, 4, -30), "it_leaf", levels=(3, 4, 4, 5))
    return i


def druid_claw():
    i = tile(D)
    # three bold claw slashes, pale and torn, a red edge on each
    for k in range(3):
        x = 7 + k * 7
        cut = poly([(x + 7, 3), (x + 10, 4), (x + 5, 17), (x - 1, 28), (x - 2, 26), (x + 2, 15)])
        sym(i, cut, "it_white", levels=(3, 4, 5, 5), reach=1)
        i.paint(line([(x + 8, 7), (x + 4, 17), (x, 25)]) & cut, "it_blood.4")
    return i


def druid_entangle():
    i = tile(D)
    for x0, x1 in ((4, 12), (14, 20), (26, 22)):
        sym(i, line([(x0, 29), (x0 + (x1 - x0) * 0.6, 20), (x1, 12), (x1 + 3, 6)], 2.6), "it_wood", levels=(2, 3, 4, 4))
    for cx, cy, a in ((10, 18, -150), (20, 14, -30), (24, 10, -100)):
        sym(i, leaf_shape(cx, cy, 6, 3.4, a), "it_leaf", levels=(3, 4, 4, 5))
    return i


def druid_rejuvenation():
    i = tile(D)
    glow(i, ring(16, 18, 11, 9.6), "it_nature", 4)
    sym(i, line([(16, 27), (16, 17)], 2), "it_leaf", levels=(2, 3, 3, 4))
    sym(i, leaf_shape(12, 14, 9, 5, -150) | leaf_shape(20, 13, 9, 5, -30), "it_leaf", levels=(3, 4, 4, 5))
    sym(i, rect(10, 26, 13, 3), "it_root", levels=(2, 3, 3, 3))
    return i


def druid_moonbeam():
    i = tile(D)
    sym(i, moon_shape(13, 10, 7), "it_white", levels=(3, 4, 5, 5), reach=2)
    glow(i, poly([(15, 14), (21, 14), (26, 29), (10, 29)]), "it_frost", 3)
    glow(i, poly([(17, 16), (19, 16), (21, 29), (15, 29)]), "it_white", 5)
    return i


def druid_herb_lore():
    i = tile(D)
    sym(i, line([(10, 28), (15, 18), (18, 8)], 1.6), "it_leaf", levels=(2, 3, 3, 3))
    for cx, cy, a in ((11, 20, -150), (19, 21, -30), (12, 13, -140), (21, 13, -40)):
        sym(i, leaf_shape(cx, cy, 8, 4.4, a), "it_leaf", levels=(2, 3, 4, 5))
    sym(i, ellipse(18.5, 6.5, 2.6), "it_flower_violet", levels=(3, 4, 4, 5))
    glow(i, star_shape(26, 6, 3.4, 1.2) | star_shape(6, 9, 2.6, 1), "it_holy", 5)
    return i


def druid_thorns():
    i = tile(D)
    stem = line([(4, 26), (12, 18), (20, 14), (28, 5)], 2.6)
    thorns = poly([(9, 21), (6, 17), (11, 19)]) | poly([(14, 17), (14, 11), (17, 15)]) \
        | poly([(19, 15), (22, 20), (22, 14)]) | poly([(24, 10), (21, 6), (26, 8)])
    sym(i, stem | thorns, "it_wood", levels=(2, 3, 4, 4))
    sym(i, ellipse(26.5, 6.5, 3), "it_flower_violet", levels=(3, 4, 4, 5))
    return i


def druid_dual_form():
    i = tile(D)
    sym(i, ellipse(16, 16, 12), "it_leaf", levels=(2, 3, 4, 5), reach=2)
    right = {(x, y) for x in range(16, 30) for y in range(2, 30)} & ellipse(16, 16, 12)
    sym(i, right, "it_blood", levels=(2, 3, 4, 4), reach=2)
    sym(i, leaf_shape(11, 16, 9, 5, -70), "it_leaf", levels=(4, 4, 5, 5), outline=False)
    i.paint(arc(15, 21, 7, -70, -20, 1) | arc(18, 22, 7, -70, -20, 1), "it_blood.5")
    return i


# ---------------------------------------------------------------- monk

MO = "it_c_monk"


def monk_palm_strike():
    i = tile(MO)
    glow(i, ring(16, 15, 13, 11.6), "it_jade", 4)
    sym(i, hand_shape(15, 17), "it_skin_human", reach=2)
    finger_gaps(i, 15, 17, "it_skin_human")
    return i


def monk_flying_kick():
    i = tile(MO)
    # a leg in a high kick: trouser leg from the bottom left, bare foot up right
    for k, r in enumerate((20, 15, 10)):
        glow(i, arc(0, 31, r, -75, -15, 1.4), "it_jade", 5 - (k == 2))
    leg = line([(7, 28), (19, 13)], 7)
    sym(i, leg, "it_linen", levels=(2, 3, 4, 5), reach=2)
    foot = poly([(17, 13), (22, 6), (28, 4), (29, 8), (24, 11), (21, 16)])
    sym(i, foot, "it_skin_human", levels=(2, 3, 4, 5), reach=1)
    sym(i, line([(15, 12), (21, 17)], 2.4), "it_jade", levels=(3, 4, 4, 5))
    return i


def monk_meditation():
    i = tile(MO)
    glow(i, ellipse(16, 15, 12, 13) - ellipse(16, 15, 10.5, 11.5), "it_jade", 5)
    figure = ellipse(16, 9, 3.2) | poly([(12, 13), (20, 13), (22, 21), (10, 21)]) | ellipse(16, 23, 9, 3.5)
    sym(i, figure, "it_linen", levels=(2, 3, 4, 4), reach=2)
    i.paint(ellipse(16, 9, 2.2), "it_skin_human.3")
    return i


def monk_iron_body():
    i = tile(MO)
    sym(i, fist_shape(16, 16), "it_stone", levels=(1, 2, 3, 4), reach=2)
    for x in (12, 16, 20):
        i.paint(line([(x, 11), (x, 14)]), "it_stone.0")
    sym(i, rect(9, 22, 13, 4), "it_linen", levels=(2, 3, 4, 4))
    return i


def monk_chi_flow():
    i = tile(MO)
    for k, a0 in enumerate((0, 120, 240)):
        pts = [(16 + (2 + t * 1.0) * math.cos(math.radians(a0 + t * 24)), 16 + (2 + t * 1.0) * math.sin(math.radians(a0 + t * 24)))
               for t in range(12)]
        sym(i, line(pts, 3), "it_jade", levels=(3, 4, 5, 5))
    return i


def monk_lotus():
    i = tile(MO)
    for cx, cy, a, sc in ((9, 19, -140, 0.9), (23, 19, -40, 0.9), (12, 15, -115, 1), (20, 15, -65, 1), (16, 13, -90, 1.1)):
        sym(i, leaf_shape(cx, cy, 12 * sc, 6 * sc, a), "it_silk", levels=(2, 3, 4, 5))
    sym(i, ellipse(16, 24, 11, 3), "it_jade", levels=(2, 3, 3, 4))
    return i


def monk_deflect():
    i = tile(MO)
    shaft, head, fl = arrow_shape(27, 5, 17, 14)
    sym(i, fl, "it_white")
    sym(i, shaft, "it_wood")
    sym(i, head, "it_steel")
    glow(i, arc(9, 20, 10, -80, 30, 2), "it_jade", 5)
    sym(i, turn(hand_shape(10, 20), -35, 10, 20) - rect(0, 28, 32, 4), "it_skin_human", reach=1)
    return i


def monk_beads():
    i = tile(MO)
    beads = set()
    for k in range(12):
        a = math.radians(k * 30)
        beads |= ellipse(16 + 9 * math.cos(a), 14 + 9 * math.sin(a), 2.2)
    sym(i, beads, "it_wood", levels=(2, 3, 4, 5))
    sym(i, ellipse(16, 25.5, 2.6) | rect(15, 25, 3, 5), "it_jade", levels=(3, 4, 4, 5))
    return i


SKILLS = {
    "warrior": (("heavy_strike", warrior_heavy_strike), ("charge", warrior_charge), ("war_cry", warrior_war_cry),
                ("whirlwind", warrior_whirlwind), ("sunder", warrior_sunder), ("endurance", warrior_endurance),
                ("cleave", warrior_cleave), ("bloodrage", warrior_bloodrage)),
    "paladin": (("holy_shield", paladin_holy_shield), ("healing_light", paladin_healing_light),
                ("consecration", paladin_consecration), ("judgement_hammer", paladin_hammer),
                ("aegis", paladin_aegis), ("bless_gear", paladin_bless_gear), ("guiding_lantern", paladin_lantern),
                ("sacrifice", paladin_sacrifice)),
    "hunter": (("aimed_shot", hunter_aimed_shot), ("volley", hunter_volley), ("track", hunter_track),
               ("hawk_eye", hunter_hawk_eye), ("snare", hunter_snare), ("companion", hunter_companion),
               ("camouflage", hunter_camouflage), ("scout", hunter_scout)),
    "rogue": (("backstab", rogue_backstab), ("sabotage", rogue_sabotage), ("smoke_bomb", rogue_smoke_bomb),
              ("poison_blade", rogue_poison_blade), ("pickpocket", rogue_pickpocket), ("stealth", rogue_stealth),
              ("lockpick", rogue_lockpick), ("caltrops", rogue_caltrops)),
    "priest": (("heal", priest_heal), ("renew", priest_renew), ("wisdom", priest_wisdom), ("ward", priest_ward),
               ("prayer", priest_prayer), ("remedy", priest_remedy), ("candle", priest_candle),
               ("resurrect", priest_resurrect)),
    "shaman": (("stone_totem", shaman_stone_totem), ("storm_totem", shaman_storm_totem),
               ("lightning", shaman_lightning), ("earth_shock", shaman_earth_shock),
               ("healing_rain", shaman_healing_rain), ("wind", shaman_wind), ("ancestor", shaman_ancestor),
               ("nature_energy", shaman_nature_energy)),
    "mage": (("fireball", mage_fireball), ("frost_nova", mage_frost_nova), ("flame_rain", mage_flame_rain),
             ("arcane_bolt", mage_arcane_bolt), ("blizzard", mage_blizzard), ("enchant", mage_enchant),
             ("teleport", mage_teleport), ("arcane_ward", mage_arcane_ward)),
    "warlock": (("curse", warlock_curse), ("drain", warlock_drain), ("corruption", warlock_corruption),
                ("summon_helper", warlock_summon_helper), ("shadow_bolt", warlock_shadow_bolt),
                ("hex_breach", warlock_hex_breach), ("dark_pact", warlock_dark_pact), ("fear", warlock_fear)),
    "druid": (("barkskin", druid_barkskin), ("claw", druid_claw), ("entangle", druid_entangle),
              ("rejuvenation", druid_rejuvenation), ("moonbeam", druid_moonbeam), ("herb_lore", druid_herb_lore),
              ("thorns", druid_thorns), ("dual_form", druid_dual_form)),
    "monk": (("palm_strike", monk_palm_strike), ("flying_kick", monk_flying_kick), ("meditation", monk_meditation),
             ("iron_body", monk_iron_body), ("chi_flow", monk_chi_flow), ("lotus", monk_lotus),
             ("deflect", monk_deflect), ("beads", monk_beads)),
}


# ---------------------------------------------------------------- racial abilities

SEAL_BG, VEIL_BG = "it_blue", "it_veil"


def racial_human():
    """Voluntad del superviviente: ignores an effect that would stop the fight."""
    i = tile(SEAL_BG)
    blade, hilt = sword_shape(24, 16, 3)
    sym(i, blade, "it_steel")
    sym(i, hilt, "it_bronze")
    # a broken shackle: two open links falling away from the blade
    sym(i, ring(8, 22, 4, 2.2) - rect(10, 18, 4, 3), "it_iron", levels=(2, 3, 4, 5))
    sym(i, ring(24, 22, 4, 2.2) - rect(18, 18, 4, 3), "it_iron", levels=(2, 3, 4, 5))
    glow(i, star_shape(16, 22, 4, 1.4), "it_holy", 5)
    return i


def racial_dwarf():
    """Piel de piedra: much less damage for a while."""
    i = tile(SEAL_BG)
    sym(i, fist_shape(16, 15), "it_stone", levels=(1, 2, 3, 4), reach=2)
    for x in (12, 16, 20):
        i.paint(line([(x, 10), (x, 13)]), "it_stone.0")
    i.paint(line([(9, 17), (14, 20), (13, 23)]), "it_stone.1")
    glow(i, arc(16, 16, 13, 200, 340, 1.4), "it_white", 4)
    return i


def racial_elf():
    """Paso entre la niebla: invisible for a few seconds out of combat."""
    i = tile(SEAL_BG)
    sym(i, boot_shape(13, 13), "it_mist", levels=(3, 4, 4, 5), reach=2)
    for y, x0, x1 in ((22, 3, 17), (25, 8, 28), (28, 4, 20)):
        glow(i, line([(x0, y), (x1, y)], 1), "it_mist", 5)
    glow(i, line([(24, 8), (29, 8)]) | line([(22, 12), (28, 12)]), "it_white", 4)
    return i


def racial_gnome():
    """Mente inquieta: shakes off a control effect and runs faster."""
    from gen_icons_items_materials import cog
    i = tile(SEAL_BG)
    sym(i, cog(14, 17, 6.5, 9.5, 8), "it_bronze", reach=2)
    sym(i, ring(14, 17, 4, 2.4), "it_bronze", levels=(1, 2, 2, 2), outline=False)
    sym(i, bolt_shape(22, 2, 0.55), "it_gather", levels=(4, 5, 5, 5))
    glow(i, speed_lines((12, 16, 20), 25, 29), "it_white", 5)
    return i


def racial_orc():
    """Furia de Thule: more damage for a few seconds."""
    i = tile(VEIL_BG)
    sym(i, flame_shape(16, 29, 26, 12), "it_fire", levels=(2, 3, 4, 5), reach=2)
    head, haft = axe_shape(14)
    sym(i, turn(haft, 20, 14, 16), "it_wood")
    sym(i, turn(head, 20, 14, 16), "it_iron")
    return i


def racial_troll():
    """Regeneración: recovers health much faster for a while."""
    i = tile(VEIL_BG)
    glow(i, arc(16, 16, 12, 150, 420, 1.6), "it_nature", 4)
    sym(i, heart_shape(16, 16, 7), "it_nature", levels=(2, 3, 4, 5), reach=2)
    sym(i, leaf_shape(22, 7, 7, 3.6, -40), "it_leaf", levels=(3, 4, 4, 5))
    return i


def racial_goblin():
    """Buen precio: buys cheaper and sells dearer."""
    i = tile(VEIL_BG)
    beam = turn(rect(5, 9, 22, 2), -12)
    sym(i, rect(15, 9, 3, 18) | rect(10, 26, 13, 3), "it_bronze", levels=(2, 3, 3, 4))
    sym(i, beam, "it_bronze", levels=(3, 4, 4, 5))
    sym(i, ellipse(7, 19, 5, 2.5) - rect(0, 0, 32, 18) | line([(7, 11), (7, 18)]), "it_bronze", levels=(3, 4, 4, 4))
    sym(i, ellipse(25, 15, 5, 2.5) - rect(0, 0, 32, 14) | line([(25, 8), (25, 14)]), "it_bronze", levels=(3, 4, 4, 4))
    sym(i, ellipse(25, 12, 3, 2), "it_gold", levels=(3, 4, 5, 5))
    return i


def racial_undead():
    """Voluntad del ahogado: free of fear and sleep."""
    i = tile(VEIL_BG)
    white, iris = eye_shape(16, 13, 12, 6.5)
    sym(i, white, "it_mist", levels=(3, 4, 4, 5))
    sym(i, iris, "it_eye_glow", levels=(3, 4, 5, 5))
    i.paint(ellipse(16, 13, 1.4), "it_eye_glow.0")
    for x, y, r in ((8, 24, 2.2), (14, 27, 1.6), (21, 24, 2.6), (26, 27, 1.4)):
        sym(i, ring(x, y, r, r - 1.1) if r > 2 else ellipse(x, y, r), "it_water", levels=(3, 4, 5, 5))
    return i


RACES = (("human", racial_human), ("dwarf", racial_dwarf), ("elf", racial_elf), ("gnome", racial_gnome),
         ("orc", racial_orc), ("troll", racial_troll), ("goblin", racial_goblin), ("undead", racial_undead))


def finger_gaps(i: Icon, cx: float, cy: float, ramp: str) -> None:
    for dx, h in ((-3, 6), (0, 8), (3, 7)):
        i.paint(line([(cx + dx, cy - h + 3), (cx + dx, cy - 2)]), f"{ramp}.1")


def build(writer, only=""):
    def want(sprite_id):
        return sprite_id.startswith(only) or only.startswith(sprite_id)

    for cls, skills in SKILLS.items():
        if want(f"icon.skill.{cls}"):
            for name, fn in skills:
                writer.save(f"icon.skill.{cls}@{name}", fn())
    if want("icon.racial"):
        for name, fn in RACES:
            writer.save(f"icon.racial@{name}", fn())
