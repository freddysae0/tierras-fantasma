"""Combat and class effects (catalog section 8): hits, spells, arrows.

    python tools/art/gen_fx_combat.py   # rewrites art/sprites/fx/<effect>.sprite

Projectiles fly to the right: the client rotates them toward the target.
Impacts and auras are centred in their frame.
"""

from __future__ import annotations

import math

from gen_fx_lib import (disc, glow, line, new, rim, ring, rng, save, sparkle, star, thick_line)

GOLD = "fx_gold"
FROST = "fx_frost"
SHADOW = "fx_shadow"
CHI = "fx_chi"
FIRE = "fire"


def g(ramp: str, i: int) -> str:
    return f"{ramp}.{i}"


# ---------------------------------------------------------------- hits

def hit_slash() -> list:
    """A crescent that sweeps across, then breaks into sparks."""
    frames = []
    for f, (offset, width, keep) in enumerate(((5, 2.0, 0.45), (3, 4.0, 1.0), (2, 3.0, 1.0), (1, 1.6, 0.7))):
        c = new(32, 32)
        for y in range(32):
            for x in range(32):
                da = math.hypot(x - 15, y - 17)
                db = math.hypot(x - 15 - offset, y - 17 + offset)
                if da <= 12 and db > 12 - width:
                    a = math.degrees(math.atan2(y - 17, x - 15)) % 360
                    # the sweep grows clockwise from the right to the top left
                    if (a - 20) % 360 > 230 * keep:
                        continue
                    depth = db - (12 - width)
                    c.set(x, y, g(GOLD, 4) if depth > width * 0.55 else g(GOLD, 3) if depth > 0.8 else g(GOLD, 2))
        if f >= 2:
            for x, y in ((26, 9), (8, 26), (22, 27))[: f - 1]:
                sparkle(c, x, y, 1, g(GOLD, 4), g(GOLD, 2))
        frames.append(c)
    return frames


def hit_blunt() -> list:
    """A heavy thud: a starburst, a ring that opens, and a few chips."""
    frames = []
    for f in range(4):
        c = new(32, 32)
        if f == 0:
            star(c, 16, 16, 3, 7, 8, g(FIRE, 3))
            disc(c, 16, 16, 2.5, g(FIRE, 5))
        elif f == 1:
            star(c, 16, 16, 5, 13, 8, g(FIRE, 2), turn=22.5)
            star(c, 16, 16, 4, 10, 8, g(FIRE, 3))
            disc(c, 16, 16, 4, g(FIRE, 4))
            disc(c, 16, 16, 2, g(FIRE, 5))
        elif f == 2:
            ring(c, 16, 16, 13, 2, g(FIRE, 3))
            ring(c, 16, 16, 11, 1, g(FIRE, 4))
            disc(c, 16, 16, 2, g(FIRE, 3))
        else:
            ring(c, 16, 16, 14, 1, g(FIRE, 2), gaps=[(20, 70), (110, 160), (200, 250), (290, 340)])
            for x, y in ((5, 9), (27, 22), (24, 5)):
                sparkle(c, x, y, 0, g(FIRE, 4), g(FIRE, 4))
        frames.append(c)
    return frames


def hit_pierce() -> list:
    """A thrust: a streak to the point, a flare, four spikes, then glints."""
    frames = []
    for f in range(4):
        c = new(32, 32)
        if f == 0:
            thick_line(c, 2, 16, 18, 16, 2, g(FROST, 2))
            line(c, 6, 16, 18, 16, g(FROST, 4))
        elif f == 1:
            thick_line(c, 6, 16, 20, 16, 2, g(FROST, 3))
            glow(c, 21, 16, [(5, g(FROST, 2)), (3.5, g(FROST, 3)), (2, g(FROST, 4))])
        elif f == 2:
            for dx, dy in ((1, 1), (1, -1), (-1, 1), (-1, -1)):
                thick_line(c, 21 + dx * 3, 16 + dy * 3, 21 + dx * 9, 16 + dy * 9, 1.5, g(FROST, 3))
            star(c, 21, 16, 2, 7, 4, g(FROST, 2))
            disc(c, 21, 16, 2, g(FROST, 4))
        else:
            for x, y in ((28, 9), (14, 24), (27, 24)):
                sparkle(c, x, y, 1, g(FROST, 4), g(FROST, 2))
        frames.append(c)
    return frames


# ---------------------------------------------------------------- heal and holy

def rising_motes(c, seed: str, f: int, count: int, box: tuple[int, int, int, int], speed: int, ramp: str) -> None:
    """Little crosses of light that rise and shrink near the top."""
    r = rng(seed)
    x0, y0, x1, y1 = box
    for i in range(count):
        x = r.randrange(x0, x1)
        start = r.randrange(y0, y1)
        y = start - speed * f
        if y < y0 - 20 + i % 3 * 4:
            continue
        size = 1 if y > y0 + 8 else 0
        sparkle(c, x, y, size, g(ramp, 4), g(ramp, 2))


def heal() -> list:
    """Golden light rising from a ring at the feet: streaks of light climb
    around the body and little crosses float up."""
    frames = []
    streaks = ((22, 0), (28, 2), (35, 1), (41, 3), (25, 4), (38, 5))
    for f in range(6):
        c = new(64, 64)
        radius = (10, 16, 20, 22, 22, 20)[f]
        if f < 5:
            ring(c, 32, 54, radius, 3, g(GOLD, 2), squash=0.35)
            ring(c, 32, 54, radius - 1, 1, g(GOLD, 3), squash=0.35)
        for x, delay in streaks:
            age = f - delay * 0.5
            if age < 0:
                continue
            top = 50 - round(age * 9)
            length = 8 if f < 5 else 5
            if top + length < 8:
                continue
            for y in range(max(top, 6), min(54, top + length)):
                part = (y - top) / length
                name = g(GOLD, 4) if part < 0.3 else g(GOLD, 3) if part < 0.7 else g(GOLD, 2)
                c.set(x, y, name)
                c.set(x + 1, y, g(GOLD, 3) if part < 0.7 else g(GOLD, 2))
        rising_motes(c, "heal", f, 8, (16, 26, 48, 54), 7, GOLD)
        frames.append(c)
    return frames


def holy() -> list:
    """A pillar of light falls on the target and spreads at its feet."""
    frames = []
    for f in range(6):
        c = new(64, 64)
        bottom = (24, 56, 56, 56, 56, 56)[f]
        half = (3, 6, 7, 6, 4, 2)[f]
        if f < 5:
            for y in range(0, bottom):
                for dx in range(-half, half + 1):
                    band = abs(dx) / max(half, 1)
                    c.set(32 + dx, y, g(GOLD, 4) if band < 0.35 else g(GOLD, 3) if band < 0.75 else g(GOLD, 2))
        if f >= 1:
            spread = (0, 12, 18, 22, 24, 22)[f]
            glow(c, 32, 56, [(spread, g(GOLD, 2)), (spread * 0.7, g(GOLD, 3)), (spread * 0.35, g(GOLD, 4))], squash=0.35)
        if f >= 2:
            for x, y in ((18, 40), (46, 34), (22, 22), (42, 14), (14, 50), (50, 50)):
                if (x + y + f) % 3:
                    sparkle(c, x, y - (f - 2) * 3, 1, g(GOLD, 4), g(GOLD, 3))
        frames.append(c)
    return frames


def levelup() -> list:
    """A column of light that rises from the ground, peaks and fades."""
    frames = []
    for f in range(8):
        c = new(64, 128)
        height = (0, 40, 90, 118, 118, 118, 110, 96)[f]
        half = (0, 5, 7, 8, 8, 7, 5, 3)[f]
        if f >= 0:
            radius = (8, 14, 18, 20, 20, 20, 18, 14)[f]
            ring(c, 32, 118, radius, 2, g(GOLD, 2), squash=0.4)
            ring(c, 32, 118, radius - 2, 1, g(GOLD, 3), squash=0.4)
        for y in range(118 - height, 119):
            for dx in range(-half, half + 1):
                band = abs(dx) / max(half, 1)
                # the beam frays at the top: it narrows over the last 12 px
                if y < 118 - height + 12 and band > (y - (118 - height)) / 12:
                    continue
                c.set(32 + dx, y, g(GOLD, 4) if band < 0.3 else g(GOLD, 3) if band < 0.7 else g(GOLD, 2))
        if f >= 2:
            # sparkles spiral up around the column
            for i in range(6):
                a = i * 60 + f * 35
                x = 32 + round(math.cos(math.radians(a)) * 16)
                y = 112 - ((i * 19 + f * 14) % 100)
                sparkle(c, x, y, 1 if math.sin(math.radians(a)) > 0 else 0, g(GOLD, 4), g(GOLD, 2))
        frames.append(c)
    return frames


# ---------------------------------------------------------------- projectiles

def fireball_flight() -> list:
    frames = []
    for f in range(4):
        c = new(32, 32)
        r = rng(f"fire{f}")
        for i, (x, rad) in enumerate(((5, 2), (9, 3), (13, 4))):
            y = 16 + r.choice((-1, 0, 1))
            glow(c, x, y, [(rad, g(FIRE, 1 + i)), (rad - 1.5, g(FIRE, 2 + i))])
        glow(c, 20, 16, [(7, g(FIRE, 2)), (5.5, g(FIRE, 3)), (4, g(FIRE, 4)), (2.2, g(FIRE, 5))])
        for _ in range(2):
            c.set(r.randrange(2, 12), r.randrange(10, 22), g(FIRE, 4))
        frames.append(c)
    return frames


def fireball_impact() -> list:
    frames = []
    for f in range(6):
        c = new(32, 32)
        r = (5, 9, 12, 13, 13, 12)[f]
        if f == 0:
            glow(c, 16, 16, [(r, g(FIRE, 2)), (r * 0.6, g(FIRE, 4)), (r * 0.3, g(FIRE, 5))])
        elif f < 4:
            glow(c, 16, 16, [(r, g(FIRE, 1)), (r * 0.8, g(FIRE, 2)), (r * 0.6, g(FIRE, 3)), (r * 0.4, g(FIRE, 4)),
                              (r * 0.2, g(FIRE, 5))])
        else:
            ring(c, 16, 16, r, 3 if f == 4 else 2, g(FIRE, 2), gaps=[(30, 60), (150, 190), (260, 290)])
            ring(c, 16, 16, r - 1, 1, g(FIRE, 3), gaps=[(30, 60), (150, 190), (260, 290)])
        if f >= 2:
            for i in range(6):
                a = math.radians(i * 60 + 20)
                d = 8 + f * 2.2
                sparkle(c, round(16 + math.cos(a) * d), round(16 + math.sin(a) * d), 0, g(FIRE, 4), g(FIRE, 4))
        frames.append(c)
    return frames


def frost_flight() -> list:
    frames = []
    for f in range(4):
        c = new(32, 32)
        # an ice shard: a long diamond pointing right
        for y in range(10, 23):
            for x in range(10, 30):
                d = abs(y - 16) / 6 + abs(x - 21) / 9
                if d <= 1:
                    c.set(x, y, g(FROST, 4) if d < 0.35 and y <= 16 else g(FROST, 3) if d < 0.65 else g(FROST, 2))
        line(c, 14, 16, 28, 16, g(FROST, 4))
        for i, x in enumerate((7, 3, 10)):
            y = (12, 19, 21)[i] + (f + i) % 2
            if (f + i) % 3 != 2:
                sparkle(c, x - f % 2, y, 1 if i == 0 else 0, g(FROST, 4), g(FROST, 2))
        frames.append(c)
    return frames


def frost_impact() -> list:
    frames = []
    for f in range(6):
        c = new(32, 32)
        if f < 3:
            length = (5, 10, 12)[f]
            for i in range(6):
                a = math.radians(i * 60 + 30)
                thick_line(c, 16, 16, 16 + math.cos(a) * length, 16 + math.sin(a) * length, 3, g(FROST, 2))
                line(c, 16, 16, 16 + math.cos(a) * (length - 1), 16 + math.sin(a) * (length - 1), g(FROST, 4))
            disc(c, 16, 16, 2.5, g(FROST, 4))
        else:
            # the crystals shatter outward
            d = 9 + (f - 3) * 3
            for i in range(6):
                a = math.radians(i * 60 + 30 + f * 4)
                x, y = 16 + math.cos(a) * d, 16 + math.sin(a) * d
                thick_line(c, x, y, x + math.cos(a) * 2, y + math.sin(a) * 2, 2, g(FROST, 3 if f < 5 else 2))
            if f == 3:
                ring(c, 16, 16, 6, 1, g(FROST, 3))
        frames.append(c)
    return frames


def shadow_flight() -> list:
    frames = []
    for f in range(4):
        c = new(32, 32)
        for i in range(3):
            x = 12 - i * 4
            y = 16 + round(math.sin((f + i) * 1.6) * 3)
            disc(c, x, y, 2.6 - i * 0.6, g(SHADOW, 2 - min(i, 1)))
        glow(c, 20, 16, [(7, g(SHADOW, 3)), (5.5, g(SHADOW, 1)), (3, g(SHADOW, 0))])
        c.set(18, 14, g(SHADOW, 4))
        c.set(19, 14, g(SHADOW, 4))
        frames.append(c)
    return frames


def shadow_impact() -> list:
    frames = []
    for f in range(6):
        c = new(32, 32)
        if f < 3:
            r = (5, 9, 11)[f]
            glow(c, 16, 16, [(r, g(SHADOW, 3)), (r - 2, g(SHADOW, 1)), (r - 4, g(SHADOW, 0))])
        # tendrils that curl outward and thin out
        reach = (6, 10, 13, 14, 14, 13)[f]
        for i in range(5):
            base = i * 72 + 15
            for step in range(int(reach)):
                a = math.radians(base + step * 6)
                x, y = 16 + math.cos(a) * step, 16 + math.sin(a) * step
                if step > reach - (12 if f < 4 else 5):
                    disc(c, x, y, 1.2 if f < 4 else 0.6, g(SHADOW, 2 if f < 4 else 3))
        if f >= 3:
            ring(c, 16, 16, 4 + f, 1, g(SHADOW, 3), gaps=[(0, 40), (120, 170), (240, 290)])
        frames.append(c)
    return frames


def lightning() -> list:
    frames = []
    for f in range(4):
        c = new(32, 96)
        r = rng(f"bolt{f}")
        points = [(16, 0)]
        y = 0
        while y < 95:
            y = min(95, y + r.randrange(6, 11))
            points.append((max(5, min(26, points[-1][0] + r.randrange(-6, 7))), y))
        width = (4, 3, 4, 2)[f]
        for (x0, y0), (x1, y1) in zip(points, points[1:]):
            thick_line(c, x0, y0, x1, y1, width, g(FROST, 2) if f < 3 else g(SHADOW, 3))
        if f < 3:
            for (x0, y0), (x1, y1) in zip(points, points[1:]):
                line(c, x0, y0, x1, y1, g(FROST, 4))
            # a side branch
            bx, by = points[len(points) // 2]
            ex = bx + (8 if bx < 16 else -8)
            thick_line(c, bx, by, ex, by + 10, 2, g(FROST, 2))
            line(c, bx, by, ex, by + 10, g(FROST, 3))
            glow(c, points[-1][0], 92, [(5, g(FROST, 2)), (3, g(FROST, 4))], squash=0.6)
        frames.append(c)
    return frames


# ---------------------------------------------------------------- nature and chi

def nature() -> list:
    """Vines climb out of the ground, curl, open leaves and let them go. Pale
    green with a dark rim: in the tones of the grass they would be lost on it."""
    frames = []
    vines = ((22, 58, 1), (34, 60, -1), (44, 57, 1))
    for f in range(6):
        c = new(64, 64)
        grown = (8, 18, 28, 34, 34, 30)[f]
        for x0, y0, turn in vines:
            last = None
            for step in range(grown):
                t = step / 34
                x = x0 + math.sin(t * 5 * turn) * 5 * turn
                y = y0 - step * 1.3
                disc(c, x, y, 1.6 if step < 14 else 1.1, "leaf.4")
                c.set(round(x - 1), round(y), "leaf.5")
                c.set(round(x - 1), round(y) - 1, "leaf.5")
                if step % 6 == 5:
                    side = 1 if (step // 6) % 2 else -1
                    for lx, ly, name in ((2, 0, "leaf.4"), (3, 0, "leaf.4"), (4, 0, "leaf.4"), (3, -1, "leaf.5"),
                                         (4, -1, "leaf.5"), (5, -1, "leaf.4"), (4, -2, "leaf.5"), (5, -2, "leaf.5"),
                                         (6, -2, "leaf.5"), (6, -3, "leaf.5")):
                        c.set(round(x) + lx * side, round(y) + ly, name)
                last = (x, y)
            if last and f >= 3:
                glow(c, last[0], last[1] - 1, [(2.2, "bloom_yellow.2"), (1, "bloom_yellow.3")])
        if f >= 4:
            for i, (x, y) in enumerate(((16, 30), (40, 22), (50, 36), (28, 18))):
                y += (f - 4) * 4
                c.set(x, y, "leaf.4")
                c.set(x + 1, y, "leaf.5")
                c.set(x + 1, y + 1, "leaf.4")
        rim(c, "leaf.0")
        frames.append(c)
    return frames


def chi() -> list:
    """A palm strike: a burst, a ring that leaves four streaks, fading arcs."""
    frames = []
    for f in range(6):
        c = new(32, 32)
        if f == 0:
            glow(c, 16, 16, [(4, g(CHI, 2)), (2.5, g(CHI, 4))])
        elif f == 1:
            star(c, 16, 16, 4, 10, 4, g(CHI, 2), turn=45)
            glow(c, 16, 16, [(5, g(CHI, 3)), (3, g(CHI, 4))])
        else:
            r = 6 + f * 2
            gaps = [(a + f * 15, a + f * 15 + 30) for a in (0, 90, 180, 270)] if f >= 4 else None
            ring(c, 16, 16, r, 2 if f < 4 else 1, g(CHI, 2 if f < 5 else 1), gaps=gaps)
            if f < 5:
                ring(c, 16, 16, r - 2, 1, g(CHI, 3), gaps=gaps)
            if f < 4:
                for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    line(c, 16 + dx * (r - 6), 16 + dy * (r - 6), 16 + dx * (r - 3), 16 + dy * (r - 3), g(CHI, 4))
        frames.append(c)
    return frames


# ---------------------------------------------------------------- arrow

DIRECTIONS = {"e": (1, 0), "se": (1, 1), "s": (0, 1), "sw": (-1, 1), "w": (-1, 0), "nw": (-1, -1),
              "n": (0, -1), "ne": (1, -1)}


def arrow(dx: int, dy: int) -> list:
    """An arrow in flight: iron head, wooden shaft, red fletching."""
    c = new(32, 32)
    for t in range(-9, 8):
        name = "wood.4" if t > -7 else "flower.2"
        c.set(16 + dx * t, 16 + dy * t, name)
        if dx and dy and -6 <= t < 7:
            c.set(16 + dx * t + dx, 16 + dy * t, "wood.2")  # shading under a diagonal shaft
        elif not (dx and dy) and t > -7:
            c.set(16 + dx * t + abs(dy), 16 + dy * t + abs(dx), "wood.2")
    # fletching: two little vanes at the tail
    for t in (-9, -8, -7):
        px, py = (-dy, dx) if not (dx and dy) else (-dy, 0)
        qx, qy = (dy, -dx) if not (dx and dy) else (0, -dx)
        c.set(16 + dx * t + px, 16 + dy * t + py, "flower.3")
        c.set(16 + dx * t + qx, 16 + dy * t + qy, "flower.1")
    # head
    hx, hy = 16 + dx * 8, 16 + dy * 8
    for name, (ox, oy) in (("iron.5", (0, 0)), ("iron.4", (dx, dy)), ("iron.3", (-dy - dx, dx - dy)),
                           ("iron.3", (dy - dx, -dx - dy))):
        c.set(hx + ox, hy + oy, name)
    c.set(hx + 2 * dx if not (dx and dy) else hx + dx, hy + 2 * dy if not (dx and dy) else hy + dy, "iron.4")
    return [c]


# ---------------------------------------------------------------- smoke and totem

def smoke() -> list:
    """A smoke bomb: a puff that swells, rolls and thins out. All the puffs
    are painted in layers (shadow, body, light) so they merge into one cloud."""
    frames = []
    puffs = ((32, 40, 7), (24, 44, 6), (40, 44, 6), (28, 32, 6), (38, 32, 5), (20, 36, 4), (44, 38, 4), (32, 26, 4))
    for f in range(6):
        c = new(64, 64)
        grow = (0.8, 1.05, 1.3, 1.45, 1.35, 1.1)[f]
        rise = f * 2
        shapes = []
        for i, (x, y, r) in enumerate(puffs):
            if f >= 4 and i % 3 == (f - 4):
                continue  # puffs disappear one by one
            spread = 1 + (grow - 0.8) * 0.7
            shapes.append((32 + (x - 32) * spread, 40 + (y - 40) * spread - rise, r * grow))
        for px, py, rad in shapes:
            disc(c, px + 1, py + 1.5, rad, "fx_smoke.1")
        for px, py, rad in shapes:
            disc(c, px, py, rad - 0.5, "fx_smoke.2")
        for px, py, rad in shapes:
            disc(c, px - rad * 0.25, py - rad * 0.35, rad * 0.5, "fx_smoke.3")
        if f < 4:
            for px, py, rad in shapes[:4]:
                disc(c, px - rad * 0.35, py - rad * 0.5, rad * 0.22, "fx_smoke.4")
        frames.append(c)
    return frames


def totem_aura() -> list:
    """A circle on the ground with marks that turn around it, and a pulse
    that runs from the centre to the rim."""
    frames = []
    for f in range(4):
        c = new(64, 32)
        ring(c, 32, 16, 30, 3, "fx_spirit.1", squash=0.45)
        ring(c, 32, 16, 29, 1, "fx_spirit.3", squash=0.45)
        inner = (12, 17, 22, 26)[f]
        ring(c, 32, 16, inner, 2, "fx_spirit.2" if f < 3 else "fx_spirit.1", squash=0.45)
        for i in range(4):
            a = math.radians(i * 90 + f * 22.5 + 45)
            x, y = 32 + math.cos(a) * 28.5, 16 + math.sin(a) * 28.5 * 0.45
            glow(c, x, y, [(2.5, "fx_spirit.3"), (1.2, "fx_spirit.4")], squash=0.7)
        frames.append(c)
    return frames


# ---------------------------------------------------------------- main

def main() -> None:
    total = 0
    total += save("fx.hit@slash", "hit@slash", hit_slash())
    total += save("fx.hit@blunt", "hit@blunt", hit_blunt())
    total += save("fx.hit@pierce", "hit@pierce", hit_pierce())
    total += save("fx.heal", "heal", heal())
    total += save("fx.fireball@flight", "fireball@flight", fireball_flight())
    total += save("fx.fireball@impact", "fireball@impact", fireball_impact())
    total += save("fx.frost@flight", "frost@flight", frost_flight())
    total += save("fx.frost@impact", "frost@impact", frost_impact())
    total += save("fx.lightning", "lightning", lightning())
    total += save("fx.shadow@flight", "shadow@flight", shadow_flight())
    total += save("fx.shadow@impact", "shadow@impact", shadow_impact())
    total += save("fx.holy", "holy", holy())
    total += save("fx.nature", "nature", nature())
    total += save("fx.chi", "chi", chi())
    for name, (dx, dy) in DIRECTIONS.items():
        total += save(f"fx.arrow@{name}", f"arrow@{name}", arrow(dx, dy))
    total += save("fx.smoke", "smoke", smoke())
    total += save("fx.totem_aura", "totem_aura", totem_aura())
    total += save("fx.levelup", "levelup", levelup())
    print(f"combat effects: {total} frames")


if __name__ == "__main__":
    main()
