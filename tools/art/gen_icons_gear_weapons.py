"""Weapon icons (catalog 5.3), used by gen_icons_gear.py.

Long weapons lie on the diagonal, grip at the bottom-left and point at the
top-right, like most item icons. They are drawn in diagonal coordinates:
    s = x - y        along the weapon (grows toward the top-right)
    c = x + y - 32   across it (negative = the upper-left side, the lit one)
A blade is a band of s with a half width in c; its shade depends on c, so the
lit edge, the ridge and the shadowed edge run the whole length of the blade.

The metal weapons come in 5 metals (role "m" swapped) plus a "veil" version
drawn apart: the same weapon as forged in the Otherworld, with wavy or
crystal shapes and the violet veil metal.
"""

from __future__ import annotations

import math
from typing import Callable

from gen_icons_gear import METALS, Drawing, save_icon

Shade = Callable[[int, int], "int | None"]


def at(s: int, c: int) -> tuple[int, int] | None:
    if (s + c) % 2:
        return None
    return (s + c + 32) // 2, (c - s + 32) // 2


def area(d: Drawing, inside: Callable[[int, int], bool], role: str, shade: Shade | None = None,
         region: str | None = None) -> None:
    """Every pixel whose (s, c) is inside (2 px of border stay free)."""
    for y in range(2, 30):
        for x in range(2, 30):
            s, c = x - y, x + y - 32
            if inside(s, c):
                d.put(x, y, role, shade(s, c) if shade else None, region or role + "area")


# Shading on the diagonal: every tone is a band of at least 2 lines. A single
# line of its own color would be a row of loose pixels (noise) and two lines
# alternating would be a checkerboard (dithering).

def strip(d: Drawing, s0: int, s1: int, n: Callable[[int], int] | int, role: str,
          shade: Callable[[int, int], int | None], region: str | None = None,
          offset: Callable[[int], int] | None = None) -> None:
    """s0..s1, 2*n lines wide: c from off-n to off+n-1. shade(i, j) gets the
    line index from the lit side (i) and from the shadowed side (j)."""
    def inside(s: int, c: int) -> bool:
        if not s0 <= s <= s1:
            return False
        k = n(s) if callable(n) else n
        off = offset(s) if offset else 0
        return k > 0 and off - k <= c <= off + k - 1

    def tone(s: int, c: int) -> int | None:
        k = n(s) if callable(n) else n
        off = offset(s) if offset else 0
        return shade(c - (off - k), (off + k - 1) - c)

    area(d, inside, role, tone, region or role + "strip")


def taper(s_tip: int, n: int, length: int) -> Callable[[int], int]:
    """n half-lines, narrowing to a point over the last `length` steps."""
    return lambda s: n if s <= s_tip - length else max(1, math.ceil(n * (s_tip - s + 1) / (length + 1)))


def blade(i: int, j: int) -> int:
    """Lit flat, bright ridge, middle, shadowed flat."""
    if i <= 1:
        return 4
    if j <= 1:
        return 2
    return 5 if i <= 3 else 3


def thin_blade(i: int, j: int) -> int:
    return 5 if i <= 1 else 2


def rod(i: int, j: int) -> int:
    return 4 if i <= 1 else 2


def grip(s: int) -> Callable[[int, int], int]:
    """Wrapped leather: a darker turn every 4 steps."""
    dark = s % 4 in (0, 1)
    return lambda i, j: (3 if i <= 1 else 1) if dark else (4 if i <= 1 else 2)


def grip_strip(d: Drawing, s0: int, s1: int, role: str = "l", n: int = 2) -> None:
    for s in range(s0, s1 + 1):
        strip(d, s, s, n, role, grip(s), role + "grip")


def cross(d: Drawing, s0: int, reach: int, role: str = "g", horns: int = 0, region: str = "guard") -> None:
    """A guard across the weapon, 2 lines thick; horns bend its tips toward the point."""
    def inside(s: int, c: int) -> bool:
        if not -reach <= c <= reach - 1:
            return False
        bend = max(0, abs(c + 0.5) - (reach - horns - 0.5)) if horns else 0
        return s0 <= s <= s0 + 1 + bend
    area(d, inside, role, lambda s, c: 4 if c < 0 else 3, region)


def blob(d: Drawing, cx: float, cy: float, r: float, role: str, region: str) -> None:
    for y in range(int(cy) - 4, int(cy) + 5):
        for x in range(int(cx) - 4, int(cx) + 5):
            if (x - cx) ** 2 + (y - cy) ** 2 <= r * r:
                d.put(x, y, role, None, region)


def glint(d: Drawing, points: list[tuple[int, int]], role: str = "m") -> None:
    for x, y in points:
        d.put(x, y, role, 5, "glint")


# ------------------------------------------------------------------ swords

def sword(veil: bool = False) -> Drawing:
    d = Drawing()
    if veil:
        base = taper(25, 3, 6)
        strip(d, -9, 25, lambda s: base(s) - (1 if s % 6 < 3 and s < 19 else 0), "m", blade)
        cross(d, -11, 5, horns=2)
    else:
        strip(d, -9, 25, taper(25, 3, 7), "m", blade)
        cross(d, -11, 6)
    grip_strip(d, -19, -12)
    if veil:
        strip(d, -25, -20, lambda s: 2 if -24 <= s <= -21 else 1, "m", thin_blade, "pommel")
    else:
        blob(d, 5.5, 26.5, 1.9, "g", "pommel")
    return d


def greatsword(veil: bool = False) -> Drawing:
    d = Drawing()
    if veil:
        base = taper(26, 4, 7)
        strip(d, -3, 26, lambda s: base(s) - (1 if s % 8 < 4 and s < 19 else 0), "m", blade)
        cross(d, -6, 7, horns=3)
    else:
        strip(d, -1, 26, taper(26, 4, 8), "m", blade)
        strip(d, -4, -2, 2, "m", rod, "ricasso")
        cross(d, -6, 8)
    grip_strip(d, -20, -7)
    if veil:
        strip(d, -27, -21, lambda s: 2 if -26 <= s <= -22 else 1, "m", thin_blade, "pommel")
    else:
        blob(d, 4.5, 27.5, 2.3, "g", "pommel")
    return d


def dagger(veil: bool = False) -> Drawing:
    """A rondel dagger: disc guard and disc pommel (14th century)."""
    d = Drawing()
    if veil:
        strip(d, -1, 23, taper(23, 2, 8), "m", thin_blade, offset=lambda s: round(1.2 * math.sin(s / 2.5)))
    else:
        strip(d, -1, 23, taper(23, 2, 14), "m", thin_blade)
    cross(d, -4, 4)
    grip_strip(d, -12, -5, n=1)
    cross(d, -15, 4, region="pommel")
    return d


# ------------------------------------------------------------------ hafted

def haft(d: Drawing, s0: int, s1: int, grip_to: int) -> None:
    strip(d, s0, s1, 2, "h", rod)
    grip_strip(d, s0, grip_to)


def blade_head(lo: Callable[[int], float], hi: Callable[[int], float], edge: int) -> Shade:
    """Shading of an axe blade: honed edge (the far c), top lit, bottom dark."""
    def f(s: int, c: int) -> int:
        if c <= edge + 1:
            return 5
        if c <= edge + 3:
            return 4
        if s >= hi(c) - 1:
            return 4
        if s <= lo(c) + 1:
            return 2
        return 3
    return f


def axe(veil: bool = False) -> Drawing:
    """A bearded axe: the beard drops toward the hand. The veil axe has a
    crescent blade whose two horns curl back toward the haft."""
    d = Drawing()
    haft(d, -26, 21, -16)
    if veil:
        def moon(s: int, c: int) -> bool:
            outer = math.hypot(s - 16, (c + 3) * 0.95) <= 9
            inner = math.hypot(s - 16, (c - 3.5) * 0.9) <= 7.2
            return outer and not inner and c <= 1
        def shade(s: int, c: int) -> int:
            edge = 9 - math.hypot(s - 16, (c + 3) * 0.95)
            tone = 5 if edge < 1.6 else (4 if edge < 3.2 else 3)
            return tone - 1 if s < 14 and tone > 3 else (2 if s < 11 else tone)
        area(d, moon, "m", shade, "head")
        area(d, lambda s, c: 14 <= s <= 18 and -2 <= c <= 1, "g", lambda s, c: 4 if s >= 17 else 2, "socket")
        return d
    lo = lambda c: 13 if c > -4 else 14 - 7 * ((-c - 3) / 8) ** 1.4
    hi = lambda c: 18 if c > -4 else 18 + 2.5 * ((-c - 3) / 8)
    area(d, lambda s, c: -11 <= c <= 1 and lo(c) <= s <= hi(c), "m", blade_head(lo, hi, -11), "head")
    return d


def greataxe(veil: bool = False) -> Drawing:
    """A sparth: long haft, a broad crescent blade and a top spike."""
    d = Drawing()
    haft(d, -26, 20, -18)
    lo = lambda c: 8 if c > -3 else 10 - 9 * ((-c - 2) / 11) ** 1.3
    hi = lambda c: 20 if c > -3 else 18 + 7 * ((-c - 2) / 11) ** 1.3

    def head(s: int, c: int) -> bool:
        if veil and 2 <= c <= 5:
            return 13 - (c - 2) <= s <= 16 - (c - 2) // 2  # a back hook
        if not -13 <= c <= 1:
            return False
        if veil and -8 <= c <= -5 and 12 <= s <= 15:
            return False  # a crescent cut through the blade
        return lo(c) <= s <= hi(c)

    area(d, head, "m", blade_head(lo, hi, -13), "head")
    strip(d, 21, 27, taper(27, 2, 5), "m", thin_blade, "spike")
    return d


def mace(veil: bool = False) -> Drawing:
    """A flanged mace: the flanges run along the head."""
    d = Drawing()
    haft(d, -24, 8 if veil else 11, -14)
    flanges = {-6: 4, -5: 4, -4: 5, -3: 5, -2: 2, -1: 2, 0: 4, 1: 4, 2: 1, 3: 1, 4: 2, 5: 2}
    if veil:
        # a round core of dark metal studded with short crystals all round
        cx, cy, r = 22.0, 10.0, 4.0
        for k in range(7):
            a = math.radians(-60 + k * 51.4)
            for t in range(0, 40):
                along = r - 0.5 + t * 0.1
                if along > r + 3.4:
                    break
                half = 1.6 * (1 - (along - r + 0.5) / 3.9)
                for w in (-half, 0, half):
                    x = round(cx + math.cos(a) * along - math.sin(a) * w)
                    y = round(cy + math.sin(a) * along + math.cos(a) * w)
                    if 2 <= x <= 29 and 2 <= y <= 29:
                        facing = -(math.cos(a) + math.sin(a))
                        d.put(x, y, "e", 5 if facing > 0.5 else (4 if facing > -0.5 else 3), f"crystal{k}")
        for y in range(2, 30):
            for x in range(2, 30):
                dist = math.hypot(x - cx, y - cy)
                if dist <= r:
                    lit_k = -((x - cx) + (y - cy)) / max(dist, 0.1)
                    d.put(x, y, "g", 4 if dist > 1.5 and lit_k > 0.6 else (2 if lit_k < -0.4 and dist > 2 else 3), "core")
    else:
        width = lambda s: max(1, round(5.5 * math.sin(math.pi * (s - 10) / 15) ** 0.6))
        area(d, lambda s, c: 12 <= s <= 24 and -width(s) <= c <= width(s) - 1, "m",
             lambda s, c: flanges.get(c, 2), "head")
        strip(d, 10, 11, 2, "m", rod, "collar")
        strip(d, 25, 26, 1, "m", thin_blade, "knob")
    return d


def warhammer(veil: bool = False) -> Drawing:
    """A war hammer: crenellated face on one side, a beak on the other, top spike."""
    d = Drawing()
    haft(d, -26, 15, -16)
    drop = 5 if veil else 3

    def head(s: int, c: int) -> bool:
        if -2 <= c <= 9:
            if veil and c >= 6:
                return 12 + (c - 6) <= s <= 20 - (c - 6)
            return 12 <= s <= 20
        if -9 <= c < -2:
            t = (-c - 2) / 7
            mid = 16 - drop * t ** 2   # the beak curves down
            return abs(s - mid) <= 2.4 * (1 - t) + 0.6
        return False

    def shade(s: int, c: int) -> int:
        if c >= 8:
            return 2 if (not veil and s % 4 in (0, 1)) else 5   # the face, with its teeth
        if c < -2:
            mid = 16 - drop * ((-c - 2) / 7) ** 2
            return 4 if s >= mid else 2
        return 4 if s >= 19 else (2 if s <= 13 else 3)

    area(d, head, "m", shade, "head")
    strip(d, 21, 27, taper(27, 2, 5), "m", thin_blade, "spike")
    return d


def spear(veil: bool = False) -> Drawing:
    d = Drawing()
    strip(d, -27, 11, 2, "h", rod)
    strip(d, -27, -24, 2, "m", rod, "butt")
    strip(d, 9, 12, 2, "m", rod, "socket")
    leaf = lambda s: max(1, round(3.4 * math.sin(math.pi * (s - 11) / 17) ** 0.8))
    strip(d, 13, 27, leaf, "m", blade, "head")
    if veil:
        area(d, lambda s, c: 6 <= s <= 11 and abs(c + 0.5) <= 2 + (11 - s), "m",
             lambda s, c: 4 if c < 0 else 2, "wing")
    return d


METAL_WEAPONS = {
    "sword": sword,
    "greatsword": greatsword,
    "axe": axe,
    "greataxe": greataxe,
    "mace": mace,
    "warhammer": warhammer,
    "spear": spear,
    "dagger": dagger,
}

VEIL_RAMPS = {"m": "veil", "g": "gear_dark", "l": "gear_oxblood", "h": "gear_dark", "e": "veil"}


def write_all() -> int:
    count = 0
    for name, draw in METAL_WEAPONS.items():
        drawing = draw()
        for metal, ramp in METALS.items():
            save_icon(f"icon.{name}@{metal}", drawing, {"m": ramp, "g": ramp, "l": "gear_leather", "h": "wood"})
            count += 1
        save_icon(f"icon.{name}@veil", draw(veil=True), VEIL_RAMPS)
        count += 1
    import gen_icons_gear_misc
    return count + gen_icons_gear_misc.write_all()
