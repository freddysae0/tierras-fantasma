"""The Breaches (catalog section 3.4): tears in the Veil and the pieces around them.

    python tools/art/gen_props_breach.py

Writes art/sprites/breach/. Colors by faction, with palette swaps:
    breach_glow   the neutral Breach (cold teal light of the Otherworld)
    breach_seal   held by the Seal: silver and blue-white
    breach_veil   held by the Veil: purple

The tear floats above the ground and casts a soft shadow. Animated pieces loop:
frame 5 leads back into frame 0 (6 frames at about 8 fps).
"""

from __future__ import annotations

import math

from gen_props_lib import (CLEAR, SHADOW, blob, compose, ellipse, layer, line, outline, poly, rect,
                           rng_for, shade, shadow_ellipse, write)

FOLDER = "breach"
FACTIONS = {"seal": {"breach_glow": "breach_seal"}, "veil": {"breach_glow": "breach_veil"}}


def wave(y: float, t: float, seed: int, amp: float = 1.0) -> float:
    """Smooth periodic wobble along y; t in [0, 1) loops."""
    p = 2 * math.pi * t
    return amp * (0.55 * math.sin(y * 0.21 + seed + p) + 0.3 * math.sin(y * 0.47 - seed * 1.7 - 2 * p)
                  + 0.15 * math.sin(y * 1.13 + seed * 0.3 + p))


# ------------------------------------------------------------------ the tear

def tear_outline(cx, y0, y1, half, t, seed, jag):
    """The torn edge: control points every few pixels, pushed out into teeth.

    Returns the polygon (left side down, right side up) and the centre line.
    The teeth breathe with t, so the edge seems to tear and mend.
    """
    rng = rng_for(f"tear{seed}")
    n = max(8, (y1 - y0) // 6)
    left, right, centre = [], [], {}
    for k in range(n + 1):
        u = k / n
        y = y0 + u * (y1 - y0)
        profile = math.sin(math.pi * u) ** 0.75
        mid = cx + 3.5 * math.sin(u * math.pi * 1.4 + seed) * profile
        breathe = 1.2 * math.sin(2 * math.pi * t + k * 1.9 + seed)
        tooth_l = jag * (1.0 if k % 2 else -0.4) * rng.uniform(0.6, 1.3)
        tooth_r = jag * (1.0 if (k + 1) % 2 else -0.4) * rng.uniform(0.6, 1.3)
        wl = max(0.0, half * profile * rng.uniform(0.85, 1.1) + (tooth_l + breathe) * profile)
        wr = max(0.0, half * profile * rng.uniform(0.85, 1.1) + (tooth_r - breathe) * profile)
        left.append((mid - wl, y))
        right.append((mid + wr, y))
    for y in range(y0, y1 + 1):
        u = (y - y0) / (y1 - y0)
        centre[y] = cx + 3.5 * math.sin(u * math.pi * 1.4 + seed) * math.sin(math.pi * u) ** 0.75
    return left + right[::-1], centre, left, right


def _knots(rng, y0, y1, jag):
    """Points down one torn edge, at uneven spacing, each pushed in or out."""
    knots, y = [], float(y0)
    while y < y1:
        knots.append((y, rng.uniform(-0.6, 1.0) * jag, rng.random()))
        y += rng.uniform(3, 8)
    knots.append((float(y1), 0.0, 0.0))
    return knots


def _edge_at(knots, y, t, k_phase):
    """Linear between knots: sharp corners, like torn cloth. The knots breathe with t."""
    for i, ((ya, oa, pa), (yb, ob, pb)) in enumerate(zip(knots, knots[1:])):
        if ya <= y <= yb:
            oa += 0.9 * math.sin(2 * math.pi * (t + pa) + k_phase)
            ob += 0.9 * math.sin(2 * math.pi * (t + pb) + k_phase)
            f = (y - ya) / max(0.01, yb - ya)
            return oa + (ob - oa) * f
    return 0.0


def tear(c, cx, y0, y1, half, t, g="breach_glow", seed=1, jag=3.0, motes=10, rng_name="rift", flaps=4):
    """A tear in the air. Its lips are ragged, uneven on each side and curl outwards;
    the light of the Otherworld bleeds out along them, and inside is a dark void
    with depth, where faint shapes drift. Returns the centre line."""
    rng = rng_for(rng_name)
    left_knots, right_knots = _knots(rng, y0, y1, jag), _knots(rng, y0, y1, jag)
    centre, rows = {}, {}
    for y in range(y0, y1 + 1):
        u = (y - y0) / (y1 - y0)
        p = math.sin(math.pi * u) ** 0.7
        mid = cx + 6 * math.sin(u * math.pi * 1.3 + seed) * p
        # asymmetric: the left lip bulges near the top, the right one lower down
        wl = half * p * (0.7 + 0.55 * math.sin(math.pi * u * 1.4 + 0.2) ** 2) + _edge_at(left_knots, y, t, 0.0) * p
        wr = half * p * (0.6 + 0.6 * math.sin(math.pi * u * 0.9 + 1.2) ** 2) + _edge_at(right_knots, y, t, 1.3) * p
        centre[y] = mid
        rows[y] = (mid - max(0.0, wl), mid + max(0.0, wr))
    inside = set()
    for y, (lo, hi) in rows.items():
        for x in range(math.ceil(lo - 0.5), math.floor(hi - 0.5) + 1):
            inside.add((x, y))
    # distance from the lip (4-neighbour steps), to shade the void by depth
    dist, frontier = {}, []
    for (x, y) in inside:
        if any((x + dx, y + dy) not in inside for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))):
            dist[(x, y)] = 0
            frontier.append((x, y))
    while frontier:
        nxt = []
        for (x, y) in frontier:
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                q = (x + dx, y + dy)
                if q in inside and q not in dist:
                    dist[q] = dist[(x, y)] + 1
                    nxt.append(q)
        frontier = nxt
    t_layer = layer(c.width, c.height)
    for (x, y), d_raw in dist.items():
        # the light from above pours in deeper along the upper part of the tear
        d = 0 if d_raw == 0 else max(1, round(d_raw / (1 + 1.3 * (1 - (y - y0) / (y1 - y0)))))
        lip_flicker = (x * 3 + y * 5 + int(t * 6) * 7) % 11 == 0
        if d == 0:
            lv = 5                                   # the lip itself, white-hot
        elif d == 1:
            lv = 4 if not lip_flicker else 5
        elif d == 2:
            lv = 3
        elif d <= 4:
            lv = 2
        elif d <= 7:
            lv = 1
        else:
            lv = 0                                   # deep in the Otherworld
        t_layer.set(x, y, f"{g}.{lv}")
    # faint shapes drifting in the depth: slow streaks that sink and loop
    for k in range(7):
        span = y1 - y0
        yy = y0 + (k * 29 + int(t * span)) % span
        if yy not in rows:
            continue
        lo, hi = rows[yy]
        xx = int(centre[yy] + ((k * 37) % 7 - 3) * (hi - lo) / 14)
        for i in range(3 if k % 2 else 2):
            if dist.get((xx, yy - i), 0) >= 4:
                t_layer.set(xx, yy - i, f"{g}.2" if i else f"{g}.3")
    for k in range(4):  # distant points of light that twinkle
        yy = y0 + 12 + (k * 23) % (y1 - y0 - 20)
        xx = int(centre[yy]) + (k % 3) - 1
        if dist.get((xx, yy), 0) >= 5 and (k + int(t * 6)) % 3:
            t_layer.set(xx, yy, f"{g}.4")
    # the light bleeds out: a broken halo just outside the lip
    for (x, y) in list(dist):
        if dist[(x, y)] != 0:
            continue
        for dx, dy in ((1, 0), (-1, 0), (0, -1), (0, 1)):
            q = (x + dx, y + dy)
            if q not in inside and t_layer.get(*q) == CLEAR and (q[0] * 7 + q[1] * 3 + int(t * 6)) % 4:
                t_layer.set(*q, f"{g}.3")
    # torn flaps that curl away from the lips: little triangles of torn air, bent down
    for side, knots in ((-1, left_knots), (1, right_knots)):
        tips = sorted(knots[1:-1], key=lambda k: -k[1])[:flaps]
        for (ky, off, ph) in tips:
            y = int(ky)
            if y - 3 not in rows or y + 3 not in rows:
                continue
            x = rows[y][0] if side < 0 else rows[y][1]
            sway = 0.8 * math.sin(2 * math.pi * (t + ph))
            length = 4 + int(off * 3) % 3
            tip = (x + side * length, y + length * 0.6 + sway)
            tri = layer(c.width, c.height)
            poly(tri, [(x, y - 3), tip, (x, y + 2)], f"{g}.3")
            for yy in range(y - 4, y + 4 + length):
                for xx in range(int(min(x, tip[0])) - 1, int(max(x, tip[0])) + 2):
                    if tri.get(xx, yy) == f"{g}.3":
                        up = tri.get(xx, yy - 1) in (CLEAR, None)
                        down = tri.get(xx, yy + 1) in (CLEAR, None)
                        tri.set(xx, yy, f"{g}.5" if up else f"{g}.1" if down else f"{g}.3")
            for yy in range(tri.height):
                for xx in range(tri.width):
                    n = tri.get(xx, yy)
                    if n != CLEAR and (xx, yy) not in inside:
                        t_layer.set(xx, yy, n)
    compose(c, t_layer)
    # wisps of light curling out of the tear
    for k in range(6):
        y = y0 + 10 + (k * 17) % (y1 - y0 - 20)
        side = -1 if k % 2 else 1
        if (k + int(t * 6)) % 3 == 0:
            continue
        lo, hi = rows[y]
        x = lo if side < 0 else hi
        phase = (t * 6 + k) % 3 / 3
        for i in range(7):
            a = i / 6
            wx = int(x + side * (3 + i * 1.6))
            wy = int(y - i * 1.4 + 2.5 * math.sin(a * math.pi * 1.5 + phase * 2 * math.pi))
            if c.get(wx, wy) == CLEAR:
                c.set(wx, wy, f"{g}.4" if i < 3 else f"{g}.3")
    # motes of light drifting up around the tear
    for k in range(motes):
        side = -1 if k % 2 else 1
        base_x = cx + side * (half + 5 + rng.randrange(0, 10))
        speed = rng.choice([1, 2])
        span = (y1 - y0) + 20
        yy = y1 + 8 - ((rng.randrange(span) + int(t * span * speed)) % span)
        xx = int(base_x + 2 * math.sin(2 * math.pi * t + k))
        if k % 3 == 0:  # a bigger mote: a small cross of light
            for dx, dy, lv in ((0, 0, 5), (-1, 0, 3), (1, 0, 3), (0, -1, 3), (0, 1, 3)):
                if c.get(xx + dx, yy + dy) == CLEAR:
                    c.set(xx + dx, yy + dy, f"{g}.{lv}")
        else:
            for dy in range(2):
                if c.get(xx, yy + dy) == CLEAR:
                    c.set(xx, yy + dy, f"{g}.{5 - dy}")
    return centre


def shard(c, x, y, size, g="breach_glow", rock="rock", seed=0, lit=True):
    """A broken stone floating near the Breach: three flat facets and a glowing crack."""
    s = layer(c.width, c.height)
    rng = rng_for(f"shard{seed}")
    pts = []
    n = 5
    for i in range(n):
        a = 2 * math.pi * i / n - math.pi / 2 + rng.uniform(-0.25, 0.25)
        r = size * rng.uniform(0.9, 1.1)
        pts.append((x + r * math.cos(a), y + 0.85 * r * math.sin(a)))
    poly(s, pts, f"{rock}.2")
    rx, ry = x - size * 0.1, y - size * 0.05  # the ridge where the facets meet
    for yy in range(int(y - size) - 1, int(y + size) + 2):
        for xx in range(int(x - size) - 1, int(x + size) + 2):
            if s.get(xx, yy) != f"{rock}.2":
                continue
            if yy + 0.5 < ry - abs(xx + 0.5 - rx) * 0.15:
                s.set(xx, yy, f"{rock}.4")
            elif xx + 0.5 < rx + (yy - ry) * 0.3:
                s.set(xx, yy, f"{rock}.3")
            else:
                s.set(xx, yy, f"{rock}.1" if yy > y + size * 0.45 else f"{rock}.2")
    outline(s)
    if lit and size >= 4:
        for i in range(int(size * 0.8)):
            s.set(int(x - size * 0.3 + i), int(y + size * 0.25 + (i // 2) % 2), f"{g}.4")
    compose(c, s)


def ground_glow(c, cx, cy, rx, ry, g="breach_glow", t=0.0):
    """The tear lights the ground under it: a pool of its light, brighter in the
    middle and broken at the rim, with small crystals growing in it."""
    for y in range(int(cy - ry) - 1, int(cy + ry) + 2):
        for x in range(int(cx - rx) - 1, int(cx + rx) + 2):
            d = ((x + 0.5 - cx) / rx) ** 2 + ((y + 0.5 - cy) / ry) ** 2
            ragged = 0.12 * math.sin(x * 0.9 + y * 1.7) + 0.06 * math.sin(x * 2.3 - 2 * math.pi * t)
            if d < 0.08 + ragged * 0.4:
                c.set(x, y, f"{g}.3")
            elif d < 0.35 + ragged:
                c.set(x, y, f"{g}.2")
            elif d < 0.95 + ragged:
                c.set(x, y, f"{g}.1")
    for k, (dx, dy) in enumerate([(-0.75, 0.1), (0.6, -0.35), (0.85, 0.3), (-0.4, 0.55)]):
        px, py = int(cx + dx * rx), int(cy + dy * ry)
        h = 3 + k % 2
        for i in range(h):  # a little crystal standing in the ground
            c.set(px, py - i, f"{g}.4" if i < h - 1 else f"{g}.5")
            c.set(px + 1, py - i, f"{g}.2")
        c.set(px - 1, py, f"{g}.1"); c.set(px + 2, py, f"{g}.1")


def rift_frame(f: int, frames: int, w=96, h=128, half=17, y0=8, y1=100, seed=1, name="rift") -> object:
    c = layer(w, h)
    t = f / frames
    cx = w // 2
    ground_glow(c, cx + 1, h - 12, half * 1.7, 6, t=t)
    tear(c, cx, y0, y1, half, t, seed=seed, rng_name=name)
    # stones caught in the pull of the tear, bobbing
    bob = [round(1.5 * math.sin(2 * math.pi * (t + k / 3))) for k in range(3)]
    shard(c, cx - half - 14, y0 + 26 + bob[0], 6, seed=1)
    shard(c, cx + half + 13, y0 + 50 + bob[1], 7, seed=2)
    shard(c, cx - half - 9, y1 - 8 + bob[2], 5, seed=3)
    return c


def rift() -> list:
    return [rift_frame(f, 6) for f in range(6)]


def rift_widened() -> list:
    frames = []
    for f in range(6):
        t = f / 6
        c = layer(128, 160)
        cx = 64
        ground_glow(c, cx + 1, 146, 42, 8, g="breach_veil", t=t)
        # cracks spread from the tear into the air around it
        rng = rng_for("widened-cracks")
        for k in range(8):
            side = -1 if k % 2 else 1
            y = 30 + k * 12
            pts = [(cx + side * 22, y)]
            for i in range(4):
                pts.append((pts[-1][0] + side * rng.randint(4, 7), pts[-1][1] + rng.randint(-5, 3)))
            reach = 2 + (f + k) % 3  # the cracks flicker in length
            line(c, pts[:reach + 1], "breach_veil.2")
            for px, py in pts[1:reach]:
                c.set(px, py - 1, "breach_veil.4")
        tear(c, cx, 6, 130, 28, t, g="breach_veil", seed=4, jag=5.0, motes=16, rng_name="widened", flaps=6)
        bob = [round(2 * math.sin(2 * math.pi * (t + k / 4))) for k in range(4)]
        shard(c, cx - 50, 40 + bob[0], 6, g="breach_veil", seed=4)
        shard(c, cx + 48, 62 + bob[1], 7, g="breach_veil", seed=5)
        shard(c, cx - 44, 106 + bob[2], 5, g="breach_veil", seed=6)
        shard(c, cx + 42, 120 + bob[3], 4, g="breach_veil", seed=7)
        frames.append(c)
    return frames


def rift_sealed() -> list:
    """The Seal closed it: a silver scar where the tear was, stapled shut and held
    by three seals. No light comes through any more."""
    c = layer(96, 128)
    cx = 48
    shadow_ellipse(c, cx + 2, 116, 20, 5)
    shape, centre, left_pts, right_pts = tear_outline(cx, 14, 100, 4, 0.0, 1, 2.0)
    scar = layer(96, 128)
    poly(scar, shape, "breach_seal.2")
    for y in range(14, 101):  # a raised seam: lit on its left side, a bright ridge down the middle
        xs = [x for x in range(96) if scar.get(x, y) != CLEAR]
        if not xs:
            continue
        mid = round(centre[y])
        for x in xs:
            scar.set(x, y, "breach_seal.4" if x < mid else "breach_seal.2" if x > mid else "breach_seal.5")
    outline(scar)
    compose(c, scar)
    staples = layer(96, 128)
    for y in range(24, 96, 11):  # iron staples across the seam
        x = round(centre[y])
        for i in range(-5, 6):
            staples.set(x + i, y, "iron.3" if i < 0 else "iron.2")
            staples.set(x + i, y + 1, "iron.1")
        for xx in (x - 5, x + 5):
            staples.set(xx, y + 2, "iron.1")
    compose(c, staples)
    for k, y in enumerate((30, 57, 84)):  # seals of silver with the cross of the Seal
        x = round(centre[y]) + (8 if k % 2 == 0 else -8)
        s = layer(96, 128)
        rect(s, x - 1 if k % 2 == 0 else x - 1, y + 4, 3, 7, "prop_blue.2")      # a ribbon below
        s.set(x - 1, y + 10, CLEAR)
        blob(s, x + 0.5, y + 0.5, 5, 5, "breach_seal", 1, 4)
        outline(s)
        for i in range(-2, 3):
            s.set(x + i, y, "prop_blue.2"); s.set(x, y + i, "prop_blue.2")
        compose(c, s)
    for x, y in ((cx - 15, 44), (cx + 14, 74), (cx - 12, 96)):  # the last motes, fading
        c.set(x, y, "breach_seal.3")
    return [c]


# ------------------------------------------------------------------ pylon, banners, totem, rune

def pylon(t=0.0):
    c = layer(32, 64)
    shadow_ellipse(c, 17.5, 59, 10, 3)
    base = layer(32, 64)
    rect(base, 5, 54, 22, 6, "prop_stone.2")
    rect(base, 5, 54, 22, 2, "prop_stone.4")
    rect(base, 8, 50, 16, 5, "prop_stone.3")
    rect(base, 8, 50, 16, 1, "prop_stone.5")
    outline(base)
    compose(c, base)
    col = layer(32, 64)
    poly(col, [(10, 22), (22, 22), (21, 50), (11, 50)], "prop_stone.3")
    for y in range(22, 50):
        for x in range(10, 23):
            if col.get(x, y) == "prop_stone.3":
                if x < 13:
                    col.set(x, y, "prop_stone.4")
                elif x > 18:
                    col.set(x, y, "prop_stone.2")
    poly(col, [(10, 22), (16, 17), (22, 22)], "prop_stone.5")
    for x in range(16, 22):
        if col.get(x, 21) == "prop_stone.5":
            col.set(x, 21, "prop_stone.4")
    outline(col)
    for y in (29, 37, 45):  # carved runes that glow with the owner's light
        for x in (14, 15, 16, 17):
            col.set(x, y, "breach_glow.3")
        col.set(15, y - 1, "breach_glow.4"); col.set(16, y + 1, "breach_glow.2")
    compose(c, col)
    gem = layer(32, 64)
    poly(gem, [(16, 0), (23, 7), (16, 16), (9, 7)], "breach_glow.3")
    poly(gem, [(16, 0), (9, 7), (16, 7)], "breach_glow.5")
    poly(gem, [(16, 0), (16, 7), (23, 7)], "breach_glow.4")
    poly(gem, [(16, 7), (23, 7), (16, 16)], "breach_glow.2")
    outline(gem, only={"breach_glow"})
    compose(c, gem)
    for x, y in ((6, 5), (26, 10), (8, 16), (25, 2)):
        c.set(x, y, "breach_glow.4")
    for x in range(9, 24):  # the light of the crystal on the pylon's tip
        if c.get(x, 19) == "prop_stone.5":
            c.set(x, 19, "breach_glow.4")
    return c


def banner(faction: str):
    frames = []
    cloth = "breach_seal" if faction == "seal" else "breach_veil"
    pole = "iron" if faction == "seal" else "wood"
    for f in range(4):
        t = f / 4
        c = layer(32, 64)
        shadow_ellipse(c, 10.5, 61, 4, 1.6)
        p = layer(32, 64)
        rect(p, 8, 6, 3, 56, f"{pole}.2")
        for y in range(6, 62):
            p.set(8, y, f"{pole}.4")
        rect(p, 8, 9, 20, 2, f"{pole}.3")  # crossbar
        outline(p)
        if faction == "seal":  # a silver orb on top
            ellipse(p, 9.5, 3.5, 2.5, 2.5, "breach_seal.3")
            p.set(8, 2, "breach_seal.5")
        else:  # a horn
            for i, (x, y) in enumerate([(9, 5), (10, 4), (11, 3), (12, 3), (13, 2)]):
                p.set(x, y, "prop_white.3" if i < 3 else "prop_white.4")
                p.set(x, y + 1, "prop_white.1")
        compose(c, p)
        b = layer(32, 64)
        top, bottom = 11, 44
        for y in range(top, bottom + 1):
            u = (y - top) / (bottom - top)
            dx = round(1.6 * u * math.sin(2 * math.pi * t + u * 3.2))
            x0, x1 = 12 + dx, 26 + dx
            if faction == "seal" and y > bottom - 6:  # swallowtail
                notch = y - (bottom - 6)
                for x in range(x0, x1 + 1):
                    if abs(x - (x0 + x1) / 2) > notch:
                        b.set(x, y, f"{cloth}.3")
                continue
            if faction == "veil" and y > bottom - 8:  # torn points
                for x in range(x0, x1 + 1):
                    if (x - x0) % 5 < 4 - (y - (bottom - 8)) // 2:
                        b.set(x, y, f"{cloth}.3")
                continue
            for x in range(x0, x1 + 1):
                fold = math.sin(2 * math.pi * t + (x - x0) * 0.6 + u * 2)
                lv = 4 if fold > 0.45 else 2 if fold < -0.5 else 3
                b.set(x, y, f"{cloth}.{lv}")
        outline(b)
        sway = round(1.6 * 0.5 * math.sin(2 * math.pi * t + 1.6))
        e = layer(32, 64)
        ex, ey = 19 + sway, 25
        if faction == "seal":  # the seal: a ring with a cross, in deep blue on silver
            ellipse(e, ex + 0.5, ey + 0.5, 5, 5, "prop_blue.2")
            ellipse(e, ex + 0.5, ey + 0.5, 3.4, 3.4, f"{cloth}.4")
            for i in range(-2, 3):
                e.set(ex + i, ey, "prop_blue.2"); e.set(ex, ey + i, "prop_blue.2")
        else:  # the Veil: an open eye on purple
            poly(e, [(ex - 5, ey), (ex, ey - 4), (ex + 6, ey), (ex, ey + 4)], "breach_veil.5")
            ellipse(e, ex + 0.5, ey + 0.5, 2.2, 2.2, "breach_veil.1")
            e.set(ex, ey, "breach_veil.4")
        compose(b, e)
        compose(c, b)
        frames.append(c)
    return frames


def veil_totem():
    c = layer(32, 64)
    shadow_ellipse(c, 17.5, 60, 9, 3)
    post = layer(32, 64)
    rect(post, 10, 14, 12, 47, "wood.3")
    for y in range(14, 61):
        post.set(10, y, "wood.4"); post.set(11, y, "wood.4")
        post.set(20, y, "wood.2"); post.set(21, y, "wood.2")
    for y0 in (16, 34):  # two carved faces stacked
        rect(post, 11, y0, 10, 2, "wood.5")              # brow
        for x in (12, 13, 18, 19):
            post.set(x, y0 + 3, "breach_veil.4")            # glowing eyes
            post.set(x, y0 + 4, "breach_veil.2")
        rect(post, 15, y0 + 4, 2, 5, "wood.4")            # nose
        rect(post, 12, y0 + 11, 8, 3, "wood.1")           # open mouth
        for x in (13, 15, 17, 19):
            post.set(x, y0 + 11, "prop_white.4")           # teeth
        rect(post, 10, y0 + 15, 12, 1, "wood.2")
    rect(post, 8, 52, 16, 9, "wood.2")                    # the foot, wider
    rect(post, 8, 52, 16, 2, "wood.4")
    outline(post)
    compose(c, post)
    horns = layer(32, 64)
    for side in (-1, 1):  # curved horns, thick at the root, pointed at the tip
        pts_out = [(16 + side * 4, 16), (16 + side * 10, 12), (16 + side * 13, 6), (16 + side * 12, 1)]
        pts_in = [(16 + side * 12, 1), (16 + side * 10, 6), (16 + side * 7, 10), (16 + side * 3, 13)]
        poly(horns, pts_out + pts_in, "prop_white.3")
        for x, y in pts_out[1:3]:
            horns.set(x - side, y, "prop_white.4" if side < 0 else "prop_white.2")
        for k, (x, y) in enumerate(((16 + side * 9, 11), (16 + side * 11, 7))):
            horns.set(x, y, "prop_white.2")  # ridges on the horn
    outline(horns)
    compose(c, horns)
    charms = layer(32, 64)
    for x, y, n in ((8, 30, 6), (23, 28, 7)):  # strings with feathers and a bone
        for i in range(n):
            charms.set(x, y + i, "prop_burlap.2")
        rect(charms, x - 1, y + n, 3, 4, "breach_veil.3")
        charms.set(x - 1, y + n, "breach_veil.4")
    outline(charms, only={"breach_veil"})
    compose(c, charms)
    return c


def seal_rune():
    """A circle of silver set into the ground: a dent, dark at the top edge."""
    c = layer(64, 64)
    cx = cy = 31.5
    for y in range(64):
        for x in range(64):
            r = math.hypot((x + 0.5 - 32) / 1.0, (y + 0.5 - 32) / 0.78)
            if 27 <= r < 30:
                c.set(x, y, "breach_seal.3" if y > cy else "breach_seal.2")
                if r >= 29 and y > cy:
                    c.set(x, y, "breach_seal.4")
                if r < 28 and y < cy:
                    c.set(x, y, "breach_seal.1")
            elif 18 <= r < 19.6:
                c.set(x, y, "breach_seal.3" if y > cy else "breach_seal.2")
            elif r < 4:
                c.set(x, y, "breach_seal.4")
    for k in range(8):  # runes between the two rings
        a = 2 * math.pi * k / 8
        rx, ry = int(32 + 23 * math.cos(a)), int(32 + 23 * 0.78 * math.sin(a))
        glyph = [["s.s", ".s.", "s.s"], ["sss", "s..", "sss"], [".s.", "sss", ".s."], ["s..", "sss", "..s"]][k % 4]
        for gy, row in enumerate(glyph):
            for gx, ch in enumerate(row):
                if ch == "s":
                    c.set(rx - 1 + gx, ry - 1 + gy, "breach_seal.4")
    for k in range(4):  # spokes to the centre
        a = math.pi / 4 + k * math.pi / 2
        for i in range(5, 18):
            c.set(int(32 + i * math.cos(a)), int(32 + i * 0.78 * math.sin(a)), "breach_seal.2")
    return c


def debris(seed: str):
    frames = []
    size = {"a": 10, "b": 8, "c": 7}[seed]
    k = "abc".index(seed)
    for f in range(4):
        c = layer(32, 32)
        bob = [0, -1, -2, -1][f]
        shadow_ellipse(c, 16.5, 28, size - (1 if bob == -2 else 0), 2.5)
        shard(c, 14.5 + (k - 1), 14 + bob, size, seed=10 + k)
        if seed != "c":  # a pebble that follows the big stone
            shard(c, 25 - k * 2, 7 + [0, -1, -1, 0][f], 3, seed=20 + k, lit=False)
        frames.append(c)
    return frames


# ------------------------------------------------------------------ write

def main() -> None:
    write("breach.rift", rift(), FOLDER, "rift", tags=["blocks"], collision="circle 48,114,10", variants=FACTIONS)
    write("breach.rift_widened", rift_widened(), FOLDER, "rift_widened", tags=["blocks"], collision="circle 64,144,14")
    write("breach.rift_sealed", rift_sealed(), FOLDER, "rift_sealed", tags=["blocks"], collision="circle 48,114,6")
    write("breach.pylon", [pylon()], FOLDER, "pylon", tags=["blocks"], collision="rect 5,54,22,6",
          variants=FACTIONS)
    for faction in ("seal", "veil"):
        write(f"breach.banner@{faction}", banner(faction), FOLDER, f"banner/{faction}",
              tags=["blocks"], collision="circle 9,60,2")
    write("breach.seal_rune", [seal_rune()], FOLDER, "seal_rune", tags=["ground-decal"])
    write("breach.veil_totem", [veil_totem()], FOLDER, "veil_totem", tags=["blocks"],
          collision="rect 8,53,16,7")
    for seed in "abc":
        write(f"breach.debris@{seed}", debris(seed), FOLDER, f"debris/{seed}")


if __name__ == "__main__":
    main()
