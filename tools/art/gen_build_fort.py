"""Fortifications (catalog section 3.3): palisade, stone wall, gate, towers,
keep, watchtower and siege damage. Called from gen_build.py.

    python tools/art/gen_build_fort.py

Most pieces are drawn by "extruding" a footprint: every pixel of the ground
plan has a height, and the renderer paints, from the back row to the front
one, the top of each pixel and the wall face below it (orthographic 3/4 view,
LPC style). So round towers get curved courses of stone by themselves, and
pieces that meet always line up.

AUTOTILES (build.palisade 32x32, build.wall_stone 32x64)
    Each piece connects to its neighbours on the sides named in its id:
    build.palisade@post (no neighbours), @n, @e, @s, @w, @ne, @ns, ... @nesw.
    The index the map generator computes is N + 2*E + 4*S + 8*W (1 = there is
    a wall on that side); NAMES[index] gives the piece.
    The wall line runs through the middle of the cell. The stone wall is 64 px
    tall: the cell is its lower 32 px, and the upper 32 px (drawn over the cell
    to the north) are the height of the wall.

TOWERS (build.tower_round, build.tower_square, 96x64 each)
    @base on the ground, any number of @mid on top of it (64 px higher each),
    and @top (the crenellated crown) last. Only @base blocks.

GATE (build.gate_stone@closed / @open, 96x96): three cells wide, it lines up
    with build.wall_stone pieces @ew on both sides. The open gate blocks only
    its two towers.
"""

from __future__ import annotations

import math

from canvas import Canvas
from gen_build import CLEAR, fill, h01, hline, rng_for, vline
from sprite import REPO, from_pixels

OUT = REPO / "art" / "sprites" / "build"
STONE = "bld_castle"
N, E, S_, W = 1, 2, 4, 8
NAMES = {}
for _i in range(16):
    _name = "".join(d for d, bit in (("n", N), ("e", E), ("s", S_), ("w", W)) if _i & bit)
    NAMES[_i] = _name or "post"


# ------------------------------------------------------------------ the extrusion renderer

def extrude(width: int, height: int, spans: dict, face, top, shadow: bool = True) -> Canvas:
    """spans: {(x, g): (lo, hi)} ground pixel -> heights of the solid above it.
    face(x, g, v, lo, hi) and top(x, g, hi) give palette names; v is the height
    of the face pixel above the ground. Rows are painted from the back (small
    g) to the front, so nearer things cover farther ones."""
    c = Canvas(width, height, CLEAR)
    rows: dict[int, list[int]] = {}
    for (x, g) in spans:
        rows.setdefault(g, []).append(x)
    for g in sorted(rows):
        for x in rows[g]:
            lo, hi = spans[(x, g)]
            for v in range(lo, hi):
                c.set(x, g - v, face(x, g, v, lo, hi))
            c.set(x, g - hi, top(x, g, hi))
    if shadow:
        for (x, g), (lo, hi) in spans.items():
            if lo == 0 and (x, g + 1) not in spans:
                for d in (1, 2):
                    if c.get(x, g + d) == CLEAR:
                        c.set(x, g + d, "shadow")
    return c


def ashlar(x: int, v: int, tone_key: str, course: int = 8, block: int = 16) -> str:
    """Castle stone in courses: mortar under each course, lit top edge,
    blocks of two tones. Repeats every 32 px across and every 8 px up."""
    k = v // course
    r = v % course
    px = (x + (block // 2) * (k % 2)) % block
    bx = ((x + (block // 2) * (k % 2)) // block) % (32 // block)
    tone = 3 if h01(tone_key, k % 4, bx) < 0.55 else 2
    if r == 0 or px == block - 1:
        return f"{STONE}.1"
    if r == course - 1:
        return f"{STONE}.4"
    if px == 0:
        return f"{STONE}.{tone + 1}"
    if r == 1:
        return f"{STONE}.{tone - 1}"
    return f"{STONE}.{tone}"


def stone_face(spans, key: str, center: float | None = None, radius: float = 1.0):
    """Face colors: ashlar, lit where the face turns to the left, dark where
    it turns right; round faces (center given) shade like a cylinder."""
    def face(x, g, v, lo, hi):
        name = ashlar(x, v, key)
        ramp, _, i = name.partition(".")
        i = int(i)
        if center is not None:
            u = (x - center) / radius
            i += 1 if u < -0.55 else -1 if u > 0.45 else 0
            i -= 1 if u > 0.8 else 0
        else:
            left = spans.get((x - 1, g))
            right = spans.get((x + 1, g))
            if left is None or left[1] < v + 1:
                i = 4 if name != f"{STONE}.1" else 3
            elif right is None or right[1] < v + 1:
                i = max(1, i - 1)
        if v < 2 and lo == 0:
            i = min(i, 1 + v)
        if lo > 0 and v == lo:
            i = 0   # underside of a corbel
        return f"{ramp}.{max(0, min(5, i))}"
    return face


def stone_top(spans):
    def top(x, g, hi):
        front = spans.get((x, g + 1))
        back = spans.get((x, g - 1))
        if front is None or front[1] < hi:
            return f"{STONE}.5"          # the lit front lip
        if back is None or back[1] < hi:
            return f"{STONE}.2"          # the back edge
        if x % 8 == 7 or g % 6 == 0:
            return f"{STONE}.2"          # joints of the flagstones
        return f"{STONE}.3"
    return top


def collision_of(rects: list[tuple[int, int, int, int]]) -> str:
    return "; ".join(f"rect {x},{y},{w},{h}" for x, y, w, h in rects)


# ------------------------------------------------------------------ palisade

LOG_XS = [0, 5, 11, 16, 21, 27, 32]   # repeats every 32 px


def palisade(mask: int) -> tuple[Canvas, str]:
    """Pointed logs. The line runs through the middle of the cell; a N-S run
    shows the tips of the logs one behind the other."""
    base, height = 24, 18
    logs = []   # (x_center, ground_y, width)
    if mask & W:
        logs += [(x, base, 6) for x in LOG_XS if x <= 16]
    if mask & E:
        logs += [(x, base, 6) for x in LOG_XS if x >= 16]
    if mask & N:
        logs += [(16, g, 6) for g in range(2, base, 4)]
    if mask & S_:
        logs += [(16, g, 6) for g in range(28, 32 + height, 4)]   # also the ones from the cell below
    if not mask & (E | W):
        logs += [(16, base, 6)]
    if mask == 0:
        logs = [(11, base, 6), (16, base + 1, 6), (21, base, 6)]
    logs = sorted(set(logs), key=lambda l: (l[1], l[0]))
    c = Canvas(32, 32, CLEAR)
    for xc, g, w in logs:
        h = height + (1 if h01("log", xc % 32, g % 32) < 0.5 else 0) - (1 if xc % 32 in (5, 21) else 0)
        x0 = xc - w // 2
        top = g - h
        for dx in range(w):
            shade = ("wood.1", "wood.4", "wood.3", "wood.3", "wood.2", "wood.1")[dx]
            for y in range(top, g + 1):
                if y - top < 2 and abs(dx - (w - 1) / 2) > (1, 2)[y - top]:
                    continue   # the pointed tip
                c.set(x0 + dx, y, shade)
        c.set(x0 + w // 2 - 1, top, "wood.5")
        c.set(x0 + w // 2 - 1, top + 1, "wood.4")
        hline(c, x0, x0 + w - 1, g, "wood.1")
        if g == base or g >= 32:   # rope binding on the logs that face us
            for dx in range(w):
                c.set(x0 + dx, g - 7, "bld_hide.3" if dx % 3 else "bld_hide.1")
                c.set(x0 + dx, g - 6, "bld_hide.1")
    for xc, g, w in logs:   # shadow at the foot of the front logs
        for dx in range(-w // 2 + 1, w // 2 + 2):
            for d in (1, 2):
                if c.get(xc + dx, g + d) == CLEAR:
                    c.set(xc + dx, g + d, "shadow")
    rects = []
    if mask & (E | W) or mask == 0:
        x0 = 0 if mask & W else 8 if mask == 0 else 13
        x1 = 32 if mask & E else 24 if mask == 0 else 19
        rects.append((x0, 21, x1 - x0, 5))
    if mask & N:
        rects.append((13, 0, 6, 21))
    if mask & S_:
        rects.append((13, 26 if mask & (E | W) else 21, 6, 6 if mask & (E | W) else 11))
    if not rects:
        rects.append((13, 21, 6, 5))
    return c, collision_of(rects)


# ------------------------------------------------------------------ stone wall

def wall_spans(mask: int, gy0: int = 42, gy1: int = 56, x0: int = 8, x1: int = 23, top: int = 32,
               w: int = 32) -> dict:
    """Ground plan of a stone wall cell (sprite coords, the cell is y 32..63).
    Walkway at height 32, parapets with merlons on the free edges."""
    foot = set()
    for g in range(gy0, gy1 + 1):
        for x in range(x0, x1 + 1):
            foot.add((x, g))
    if mask & W:
        foot |= {(x, g) for x in range(0, x0) for g in range(gy0, gy1 + 1)}
    if mask & E:
        foot |= {(x, g) for x in range(x1 + 1, w) for g in range(gy0, gy1 + 1)}
    if mask & N:
        foot |= {(x, g) for x in range(x0, x1 + 1) for g in range(0, gy0)}
    if mask & S_:
        foot |= {(x, g) for x in range(x0, x1 + 1) for g in range(gy1 + 1, 64 + top + 4)}
    spans = {}
    for (x, g) in foot:
        h = top
        # the parapet: a band 2 px wide along each free edge, merlons every 8 px
        edge = False
        for dx, dy in ((0, 1), (0, -1), (1, 0), (-1, 0)):
            for d in (1, 2):
                nx, ng = x + dx * d, g + dy * d
                inside = (nx, ng) in foot or not (0 <= nx < w) or ng < 0 or ng >= 64 + top + 4
                if not inside:
                    edge = True
        if edge:
            along = x if any((x, g + s) not in foot for s in (1, 2, -1, -2)) else g
            h = top + (7 if along % 8 < 5 else 3)
        spans[(x, g)] = (0, h)
    return spans


def stone_wall(mask: int) -> tuple[Canvas, str]:
    spans = wall_spans(mask)
    c = extrude(32, 64 + 40, spans, stone_face(spans, "wall"), stone_top(spans))
    c = crop(c, 0, 0, 32, 64)
    if mask == N | E | W:   # an arrow slit where a wall branches off behind (not on every straight piece)
        for y in range(36, 48):
            c.set(15, y, "bld_gloom.0"); c.set(16, y, "bld_gloom.0")
        hline(c, 14, 17, 35, f"{STONE}.4"); hline(c, 14, 17, 48, f"{STONE}.5")
    rects = []
    xa = 0 if mask & W else 8
    xb = 32 if mask & E else 24
    rects.append((xa, 42, xb - xa, 15))
    if mask & N:
        rects.append((8, 32, 16, 10))
    if mask & S_:
        rects.append((8, 57, 16, 7))
    return c, collision_of(rects)


def crop(c: Canvas, x0: int, y0: int, w: int, h: int) -> Canvas:
    out = Canvas(w, h, CLEAR)
    for y in range(h):
        for x in range(w):
            v = c.get(x0 + x, y0 + y)
            if v is not None:
                out.set(x, y, v)
    return out


# ------------------------------------------------------------------ gate

def gate(open_: bool) -> tuple[Canvas, str]:
    """A gatehouse 3 cells wide between two flanking towers."""
    spans = {}
    gy0, gy1 = 74, 88
    for x in range(96):
        for g in range(gy0, gy1 + 1):
            spans[(x, g)] = (0, 44)
    for xa, xb in ((0, 21), (74, 95)):
        for x in range(xa, xb + 1):
            for g in range(gy0 - 2, gy1 + 4):
                spans[(x, g)] = (0, 56)
    final = {}
    for (x, g), (lo, hi) in spans.items():   # merlons along the free edges
        edge = any((x + dx, g + dy) not in spans for dx, dy in ((0, 1), (0, -1), (0, 2), (0, -2), (1, 0), (-1, 0), (2, 0), (-2, 0))
                   if 0 <= x + dx < 96)
        if edge:
            hi += 7 if x % 8 < 5 else 3
        final[(x, g)] = (lo, hi)
    c = extrude(96, 96, final, stone_face(final, "gate"), stone_top(final))
    # the arch, in the middle block (front face at ground row 88)
    cx, base, half, rise = 47.5, 88, 14, 34
    hole = set()
    for y in range(base - rise, base + 1):
        for x in range(int(cx - half), int(cx + half) + 1):
            dy = (base - rise + half) - y
            if dy > 0 and (x - cx) ** 2 + dy ** 2 > half * half:
                continue
            hole.add((x, y))
    ring = {(x + dx, y + dy) for x, y in hole for dx in (-2, -1, 0, 1, 2) for dy in (-2, -1, 0)} - hole
    for x, y in ring:
        if y <= base:
            a = math.atan2(y - (base - rise + half), x - cx)
            c.set(x, y, f"{STONE}.{4 if int(a / 0.32) % 2 else 3}")
    if open_:
        for x, y in hole:
            c.set(x, y, "bld_gloom.0" if y < base - 12 else "bld_gloom.1")
        for y in range(base - 4, base + 1):
            for x in range(int(cx - half), int(cx + half) + 1):
                if (x, y) in hole:
                    c.set(x, y, f"{STONE}.2" if (x + y) % 6 else f"{STONE}.1")
        for x in range(int(cx - half) + 1, int(cx + half), 3):   # the raised portcullis: only its teeth show
            for y in range(base - rise + 2, base - rise + 9):
                if (x, y) in hole:
                    c.set(x, y, "iron.2" if y < base - rise + 8 else "iron.4")
        rects = [(0, 72, 22, 21), (74, 72, 22, 21)]
    else:
        for x, y in hole:
            p = int(x - cx + half) % 5
            c.set(x, y, ("wood.3", "wood.2", "wood.2", "wood.2", "wood.1")[p])
            if int(x) == int(cx) or int(x) == int(cx) + 1:
                c.set(x, y, "wood.0")
        for y0 in (base - 24, base - 10):
            for x in range(int(cx - half), int(cx + half) + 1):
                if (x, y0) in hole:
                    c.set(x, y0, "iron.3"); c.set(x, y0 + 1, "iron.1")
        for x in range(int(cx - half) + 2, int(cx + half), 4):   # portcullis down, in front of the doors
            for y in range(base - rise + 2, base - 1):
                if (x, y) in hole:
                    c.set(x, y, "iron.2")
        for y in range(base - rise + 6, base - 1, 6):
            for x in range(int(cx - half), int(cx + half) + 1):
                if (x, y) in hole:
                    c.set(x, y, "iron.1")
        rects = [(0, 72, 96, 21)]
    return c, collision_of(rects)


# ------------------------------------------------------------------ towers

def tower(round_: bool) -> dict[str, tuple[Canvas, str]]:
    """A tower 96 px wide in three stackable slices of 64 px: base, mid, top."""
    cx, gy = 47.5, 170           # ground centre of the footprint in a 96x192 canvas
    rx, ry = 38, 16
    body_h = 128 + 6             # the crown starts in the top slice
    spans = {}
    for g in range(gy - ry - 4, gy + ry + 5):
        for x in range(96):
            if round_:
                d = ((x - cx) / rx) ** 2 + ((g - gy) / ry) ** 2
                outer = ((x - cx) / (rx + 3)) ** 2 + ((g - gy) / (ry + 2)) ** 2
            else:
                d = max(abs(x - cx) / rx, abs(g - gy) / ry) ** 2
                outer = max(abs(x - cx) / (rx + 3), abs(g - gy) / (ry + 2)) ** 2
            if d <= 1:
                rim = d > (0.82 if round_ else 0.86)
                along = math.degrees(math.atan2(g - gy, (x - cx) * ry / rx)) if round_ else (x if abs(g - gy) / ry > abs(x - cx) / rx else g)
                merlon = (int(along / (14 if round_ else 1)) % 2 == 0) if round_ else (along % 8 < 5)
                hi = body_h + (9 if merlon else 4) if rim else body_h
                spans[(x, g)] = (0, hi)
            elif outer <= 1:   # the corbelled parapet that sticks out
                along = math.degrees(math.atan2(g - gy, (x - cx) * ry / rx)) if round_ else x
                merlon = (int(along / 14) % 2 == 0) if round_ else (along % 8 < 5)
                spans[(x, g)] = (body_h - 8, body_h + (9 if merlon else 4))
    face = stone_face(spans, "tower", center=cx if round_ else None, radius=rx)
    c = extrude(96, 192, spans, face, stone_top(spans))
    # an arrow slit in the mid slice and a door in the base slice
    for y in range(64 + 16, 64 + 40):
        for x in (47, 48):
            c.set(x, y, "bld_gloom.0")
    hline(c, 46, 49, 64 + 15, f"{STONE}.5"); hline(c, 46, 49, 64 + 40, f"{STONE}.5")
    door_base = gy + ry if not round_ else gy + ry - 1
    for y in range(door_base - 30, door_base + 1):
        for x in range(39, 57):
            dy = (door_base - 30 + 9) - y
            if dy > 0 and (x - 47.5) ** 2 + dy ** 2 > 81:
                continue
            p = (x - 39) % 4
            c.set(x, y, ("wood.3", "wood.2", "wood.2", "wood.1")[p])
    for y in range(door_base - 30, door_base + 1):
        for x in (38, 57):
            if c.get(x, y) and c.get(x, y).startswith(STONE):
                c.set(x, y, f"{STONE}.4" if x == 38 else f"{STONE}.2")
    hline(c, 40, 55, door_base - 14, "iron.3")
    hline(c, 40, 55, door_base - 6, "iron.3")
    out = {}
    for name, y0 in (("top", 0), ("mid", 64), ("base", 128)):
        piece = crop(c, 0, y0, 96, 64)
        col = ""
        if name == "base":
            col = collision_of([(int(cx - rx), gy - ry - 128, 2 * rx + 1, 2 * ry + 1)])
        out[name] = (piece, col)
    return out


# ------------------------------------------------------------------ keep

def keep() -> Canvas:
    """The great tower of a castle: a square keep with four corner turrets,
    banners and a big door at the top of a few steps. The faction color is
    drawn with the `seal` ramp and swapped to `veil` for the other version."""
    W_, H_ = 160, 192
    gy0, gy1 = 150, 182
    body_h, turret_h = 112, 128
    spans = {}
    for g in range(gy0, gy1 + 1):
        for x in range(20, 140):
            rim = g - gy0 < 2 or gy1 - g < 2 or x - 20 < 2 or 139 - x < 2
            spans[(x, g)] = (0, body_h + ((7 if x % 8 < 5 else 3) if rim else 0))
    turrets = [(22, gy0 + 2), (137, gy0 + 2), (22, gy1 - 2), (137, gy1 - 2)]
    for tx, tg in turrets:
        for g in range(tg - 9, tg + 10):
            for x in range(tx - 18, tx + 19):
                if ((x - tx) / 18) ** 2 + ((g - tg) / 9) ** 2 <= 1:
                    spans[(x, g)] = (0, turret_h)
    face = stone_face(spans, "keep")
    c = extrude(W_, H_ + 40, spans, face, stone_top(spans))
    c = crop(c, 0, 0, W_, H_)
    # conical roofs on the turrets (faction color)
    for tx, tg in turrets:
        apex_y = tg - turret_h - 34
        base_y = tg - turret_h
        for y in range(apex_y, base_y + 6):
            t = (y - apex_y) / (base_y - apex_y)
            half = 20 * min(1, t)
            for x in range(int(tx - half), int(tx + half) + 1):
                bottom = base_y + 5 * math.sqrt(max(0, 1 - ((x - tx) / 20) ** 2))
                if y > bottom:
                    continue
                u = (x - tx) / max(1, half)
                i = 4 if u < -0.45 else 3 if u < 0.1 else 2 if u < 0.6 else 1
                if (y - apex_y) % 6 == 5:
                    i = max(0, i - 1)
                c.set(x, y, f"seal.{i}")
        vline(c, tx, apex_y - 7, apex_y, "iron.2")
        c.stamp(tx + 1, apex_y - 7, ["aaaa", "abb.", "aa.."], {"a": "seal.3", "b": "seal.2"})
    # the front face: banners, windows, the door
    front = gy1 - 2
    for bx in (48, 104):
        for y in range(front - 100, front - 50):
            for x in range(bx, bx + 10):
                if y > front - 56 + (4 - abs(x - bx - 4.5)):
                    continue
                c.set(x, y, "seal.2" if x == bx + 9 else "seal.4" if x == bx else "seal.3")
        hline(c, bx - 1, bx + 10, front - 101, "wood.3")
        c.stamp(bx + 2, front - 88, [".aa.", "abba", "abba", ".aa."], {"a": "bld_rune.2", "b": "bld_rune.3"})
    for wx in (36, 76, 116):   # arched windows high up
        for y in range(front - 92, front - 76):
            for x in range(wx, wx + 8):
                dy = (front - 92 + 4) - y
                if dy > 0 and (x - wx - 3.5) ** 2 + dy ** 2 > 16:
                    continue
                c.set(x, y, "bld_gloom.0" if y < front - 82 else "bld_gloom.1")
        hline(c, wx - 1, wx + 8, front - 75, f"{STONE}.5")
    for sx in (40, 116):   # arrow slits low down
        for y in range(front - 44, front - 30):
            c.set(sx, y, "bld_gloom.0"); c.set(sx + 1, y, "bld_gloom.0")
    door_l, door_r, door_top = 66, 93, front - 42
    for y in range(door_top, front - 5):
        for x in range(door_l, door_r + 1):
            dy = (door_top + 14) - y
            if dy > 0 and (x - 79.5) ** 2 + dy ** 2 > 14 * 14:
                continue
            p = (x - door_l) % 5
            c.set(x, y, ("wood.3", "wood.2", "wood.2", "wood.2", "wood.1")[p])
    for y in (door_top + 16, door_top + 28):
        hline(c, door_l, door_r, y, "iron.3")
    for i, y in enumerate(range(front - 5, front + 1)):   # steps up to the door
        hline(c, door_l - 4 - i, door_r + 4 + i, y, f"{STONE}.{4 if i % 2 == 0 else 2}")
    return c


# ------------------------------------------------------------------ watchtower

def watchtower() -> Canvas:
    """A wooden watchtower: four splayed legs with cross braces, a ladder, a
    railed platform and a little thatched roof."""
    c = Canvas(64, 128, CLEAR)
    for y in range(117, 123):   # shadow of the legs
        for x in range(10, 58):
            if (x - 33) ** 2 / 24 ** 2 + (y - 119.5) ** 2 / 3.5 ** 2 <= 1:
                c.set(x, y, "shadow")
    legs = [((10, 120), (19, 46)), ((54, 120), (45, 46)), ((22, 116), (24, 46)), ((42, 116), (40, 46))]
    for (xa, ya), (xb, yb) in legs[2:]:   # back legs, darker
        for t in range(3):
            c.line([(xa + t, ya), (xb + t, yb)], ("wood.1", "wood.2", "wood.1")[t])
    for y0 in (70, 95):   # cross braces
        c.line([(14, y0 + 22), (50, y0)], "wood.2")
        c.line([(14, y0 + 23), (50, y0 + 1)], "wood.1")
        c.line([(14, y0), (50, y0 + 22)], "wood.3")
        c.line([(14, y0 + 1), (50, y0 + 23)], "wood.1")
    for y in range(52, 121, 6):   # ladder
        hline(c, 28, 36, y, "wood.4")
        hline(c, 28, 36, y + 1, "wood.1")
    vline(c, 27, 50, 120, "wood.2"); vline(c, 37, 50, 120, "wood.1")
    for (xa, ya), (xb, yb) in legs[:2]:   # front legs
        for t, tone in enumerate((1, 4, 3, 2, 1)):
            c.line([(xa + t - 2, ya), (xb + t - 2, yb)], f"wood.{tone}")
    # platform (seen a little from above) and railing
    fill(c, 8, 42, 56, 47, "wood.3")
    hline(c, 8, 56, 42, "wood.4")
    fill(c, 8, 48, 56, 51, "wood.2")
    hline(c, 8, 56, 51, "wood.1")
    for x in range(8, 57, 4):
        vline(c, x, 48, 51, "wood.1")
    for x in range(9, 57, 8):   # railing posts and planks around a little hut
        vline(c, x, 30, 42, "wood.3"); vline(c, x + 1, 30, 42, "wood.1")
    fill(c, 8, 30, 56, 32, "wood.4")
    hline(c, 8, 56, 33, "wood.1")
    fill(c, 12, 34, 52, 41, "wood.2")
    for x in range(12, 53, 3):
        vline(c, x, 34, 41, "wood.1" if x % 2 else "wood.3")
    fill(c, 18, 34, 46, 38, "bld_gloom.0")   # the lookout opening
    # thatched roof, a low pyramid
    for y in range(4, 31):
        t = (y - 4) / 26
        half = 4 + 28 * t
        for x in range(int(32 - half), int(32 + half) + 1):
            u = (x - 32) / half
            course = (y + int(abs(x - 32) * 0.3)) % 5
            i = 4 if u < -0.35 else 3 if u < 0.35 else 2
            if course == 4:
                i = max(1, i - 2)
            c.set(x, y, f"bld_thatch.{i}")
        c.set(int(32 - half), y, "bld_thatch.1"); c.set(int(32 + half), y, "bld_thatch.0")
    hline(c, 4, 60, 30, "bld_thatch.1")
    fill(c, 30, 1, 34, 4, "wood.3")
    hline(c, 30, 34, 1, "wood.4")
    return c


# ------------------------------------------------------------------ siege damage

def siege_damage() -> dict[str, Canvas]:
    """Decals for any wall: cracks and soot are drawn with the shadow color
    (see-through), so they work on stone, brick, plaster or wood alike."""
    out = {}
    c = Canvas(32, 32, CLEAR)
    for crack in ([(4, 3), (8, 9), (7, 14), (12, 19), (11, 25), (14, 29)], [(8, 9), (14, 11), (18, 9)], [(12, 19), (17, 21)]):
        c.line(crack, "shadow")
        c.line([(x + 1, y) for x, y in crack], "shadow")
    out["crack_small"] = c
    c = Canvas(32, 32, CLEAR)
    hole = {(x, y) for y in range(8, 22) for x in range(9, 25)
            if ((x - 16.5) / 7.5) ** 2 + ((y - 14.5) / 6) ** 2 <= 1 - 0.3 * h01("hole", x // 2, y // 2)}
    for x, y in hole:
        c.set(x, y, "bld_gloom.0" if y < 16 else "bld_gloom.1")
    for x, y in hole:
        for dx, dy in ((0, -1), (-1, 0), (1, 0), (0, 1)):
            if (x + dx, y + dy) not in hole:
                c.set(x + dx, y + dy, "shadow")
    for crack in ([(9, 12), (3, 6), (1, 2)], [(24, 17), (29, 22), (30, 29)], [(15, 21), (13, 27)]):
        c.line(crack, "shadow")
    for x, y in ((10, 24), (13, 26), (20, 25), (22, 27)):   # fallen chips at the foot
        c.stamp(x, y, ["ab", "bb"], {"a": f"{STONE}.4", "b": f"{STONE}.2"})
    out["breach"] = c
    c = Canvas(32, 32, CLEAR)
    rng = rng_for("scorch")
    for y in range(32):
        for x in range(32):
            d = ((x - 16) / 13) ** 2 + ((y - 20) / 11) ** 2
            flame = (y < 20 and abs(x - 16 - 3 * math.sin(y * 0.5)) < (20 - y) * 0.45 + 2)
            if d <= 1 - 0.25 * h01("soot", x // 2, y // 2) or flame and y > 2:
                c.set(x, y, "shadow")
    for x, y in ((12, 26), (19, 27), (16, 24), (22, 23)):
        c.set(x, y, "fire.2")
        c.set(x + 1, y, "fire.1")
    out["scorch"] = c
    c = Canvas(32, 32, CLEAR)
    for i, (x0, y0) in enumerate(((5, 6), (17, 3), (9, 18), (21, 17))):   # stones knocked out
        c.stamp(x0, y0, ["abbbba", "b....b", "b....b", "abbbba"], {"a": "shadow", "b": "shadow"})
        fill(c, x0 + 1, y0 + 1, x0 + 4, y0 + 2, "bld_gloom.0" if i % 2 else "bld_gloom.1")
    for crack in ([(11, 9), (17, 6)], [(12, 20), (10, 15)], [(24, 20), (27, 27)]):
        c.line(crack, "shadow")
    out["pitted"] = c
    return out


# ------------------------------------------------------------------ write

def save(sprite_id: str, kind: str, canvas: Canvas, path, tags=(), collision: str = "") -> None:
    tags = set(tags)
    if collision:
        tags.add("blocks")
    from_pixels(sprite_id, kind, [canvas.rows()], sorted(tags), collision=collision).save(path)


def main() -> int:
    count = 0
    for i in range(16):
        c, col = palisade(i)
        save(f"build.palisade@{NAMES[i]}", "object", c, OUT / "palisade" / f"{NAMES[i]}.sprite", ["autotile"], col)
        c, col = stone_wall(i)
        save(f"build.wall_stone@{NAMES[i]}", "object", c, OUT / "wall_stone" / f"{NAMES[i]}.sprite", ["autotile"], col)
        count += 2
    for state in ("closed", "open"):
        c, col = gate(state == "open")
        save(f"build.gate_stone@{state}", "object", c, OUT / "gate_stone" / f"{state}.sprite", [], col)
        count += 1
    for shape in ("round", "square"):
        for part, (c, col) in tower(shape == "round").items():
            save(f"build.tower_{shape}@{part}", "object", c, OUT / f"tower_{shape}" / f"{part}.sprite",
                 [] if col else ["overlay"], col)
            count += 1
    k = keep()
    from gen_build import recolor
    keep_col = collision_of([(20, 148, 120, 37)])
    save("build.keep@seal", "object", k, OUT / "keep" / "seal.sprite", [], keep_col)
    save("build.keep@veil", "object", recolor(k, {"seal": "veil"}), OUT / "keep" / "veil.sprite", [], keep_col)
    save("build.watchtower", "object", watchtower(), OUT / "watchtower.sprite", [], collision_of([(10, 112, 46, 10)]))
    count += 3
    for name, c in siege_damage().items():
        save(f"build.siege_damage@{name}", "tile", c, OUT / "siege_damage" / f"{name}.sprite", ["overlay", "wall-decal"])
        count += 1
    return count


if __name__ == "__main__":
    print(f"{main()} sprites written")
