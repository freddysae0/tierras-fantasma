"""Interface pieces outside the game screen and the cursors (catalog section 6):
cursors, login frame, character select, logo, world map frame and compass
rose, chronicle header and guild shields. Run through tools/art/gen_ui.py.
"""

from __future__ import annotations

import math

from canvas import Canvas
from gen_ui_font import LARGE
from gen_ui_frames import WINDOW_PROFILE, corner_plate, profile_frame
from gen_ui_lib import (B, CLEAR, I, OUTLINE, P, R, SHADOW, W, bevel, box, disc, fill, lit,
                        outline_shape, paste, rivet, ring, round_corners, save, small_rivet, stamp)


# ------------------------------------------------------------------ cursors
# Each cursor is drawn at (1, 1) and outlined; "hotspot" is the pixel that clicks.

CURSORS = {
    "normal": ((1, 1), {"L": B(5), "M": B(4), "D": B(2)}, """
L
LL
LLL
LLMM
LLMMM
LLMMMM
LLMMMMM
LLMMMMMM
LLMMMMMMM
LLMMMMMMMM
LLMMMMMMMMM
LLMMMMDDDDDD
LLMDDMMD
LLDD.DMMD
LDD..DMMD
DD....DMMD
......DMMD
.......DD
"""),
    "attack": ((1, 1), {"L": I(5), "M": I(3), "D": I(1), "g": B(4), "G": B(2), "w": W(3), "b": B(5), "B": B(3)}, """
LL
LLMM
.LLMM
..LLMM
...LLMM
....LLMM
.....LLMM
......LLMM
.......LLMM.gg
........LLMMgg
.........ggGG
........ggGGww
........gg...ww
..............ww
...............bb
...............BB
"""),
    "talk": ((2, 2), {"P": P(5), "Q": P(3), "d": W(2)}, """
..PPPPPPPPPP
.PPPPPPPPPPPP
PPPPPPPPPPPPPP
PPPddPPddPPddP
PPPddPPddPPddP
PPPPPPPPPPPPPP
.QQQQQQQQQQQQ
..QQQQQQQQQQ
...QQ
..QQ
.Q
"""),
    "gather": ((6, 1), {"L": "leaf.4", "M": "leaf.3", "D": "leaf.1", "S": "leaf.2"}, """
......LL
.....LLMM
.....LMMM
......MDD
.LL....S.LL
LLMM...SLLMM
LMMM...SLMMM
.MDDSSSSSMDD
.......S
.......S
.......S
......SS
"""),
    "mine": ((1, 3), {"L": I(5), "M": I(3), "D": I(1), "w": W(3), "v": W(2)}, """
...LLLL
.LLLMMMLL
LLMMMMMMMM
LMMDDDDMMMM
LDD....wwDDMM
DD....ww...DD
.....ww
....ww
...ww
..ww
.ww
ww
"""),
    "skin": ((6, 1), {"L": I(5), "M": I(3), "D": I(1), "w": W(3), "W": W(1)}, """
.....LLLL
...LLLMMM
..LLMMMDD
.LLMMDD
LLMMDD
LMMDD
LMDD
..Dww
...wwWW
....wwWW
.....wwWW
......WW
"""),
    "loot": ((6, 1), {"b": W(3), "B": W(4), "d": W(2), "c": B(5), "C": B(3)}, """
.....bbbb
......bb
....BBBBBB
...BBBBBBBB
..BBBBBBBBBB
..BBBBBBBBBB
..BBBBBBBBBB
..dBBBBBBBBd
...dddddddd
cC......cC
CC.cC...CC
...CC
"""),
    "denied": ((8, 8), None, None),
    "loading": ((6, 7), {"B": B(4), "b": B(2), "w": I(3), "P": P(4), "p": P(2)}, """
BBBBBBBBBBB
bbbbbbbbbbb
.w.......w
.wPPPPPPPw
..wPPPPPw
...wPPPw
....wPw
....wpw
...w.p.w
..w..p..w
.w..ppp..w
.wpppppppw
bbbbbbbbbbb
BBBBBBBBBBB
"""),
}


def cursor() -> None:
    for name, (hotspot, colors, art) in CURSORS.items():
        c = Canvas(32, 32)
        if name == "denied":
            ring(c, 9, 9, 8, 5.5, lambda a, t: "ui_blood.4" if lit(a) > 0.3 and t > 0.5 else "ui_blood.2")
            for k in range(-1, 2):
                c.line([(4 + k, 13), (13 + k, 4)], "ui_blood.3")
        else:
            rows = art.strip("\n").split("\n")
            width = max(len(r) for r in rows)
            stamp(c, 1, 1, [r.ljust(width, ".") for r in rows], colors)
        outline_shape(c, OUTLINE)
        save(f"ui.cursor@{name}", [c], file_name=f"cursor@{name}", hotspot=list(hotspot))


# ------------------------------------------------------------------ login

def faction_shield(w: int, h: int) -> Canvas:
    """A heater shield split in two: the Seal (blue) and the Veil (purple), with the
    rift of the Breach down the middle."""
    c = Canvas(w, h)
    for y in range(h):
        for x in range(w):
            u = (x + 0.5) / w * 2 - 1          # -1 .. 1
            v = (y + 0.5) / h                  # 0 .. 1
            limit = 1.0 if v < 0.45 else math.sqrt(max(0.0, 1 - ((v - 0.45) / 0.58) ** 2))
            if abs(u) <= limit:
                c.set(x, y, "seal.1" if u < 0 else "veil.1")
    # bevelled rim in brass
    for y in range(h):
        for x in range(w):
            if c.cells[y][x] == CLEAR:
                continue
            near = [c.get(x + dx, y + dy) for dx, dy in ((-2, 0), (2, 0), (0, -2), (0, 2), (-1, 0), (1, 0), (0, -1), (0, 1))]
            if any(n in (None, CLEAR) for n in near):
                left_or_top = c.get(x - 2, y) in (None, CLEAR) or c.get(x, y - 2) in (None, CLEAR)
                c.cells[y][x] = B(4) if left_or_top else B(2)
    # light half of each field (top-left)
    for y in range(3, h // 2):
        for x in range(3, w - 3):
            if c.cells[y][x] == "seal.1" and x < w // 2 - 6:
                c.cells[y][x] = "seal.2"
            if c.cells[y][x] == "veil.1" and x < w - 10 and y < h // 3:
                c.cells[y][x] = "veil.2"
    # the rift
    cx = w // 2
    rift = [(0, 0), (1, 0), (-1, 1), (0, 1), (1, 1), (-1, 1), (0, 0), (1, 1), (-1, 0), (0, 1)]
    for i, y in enumerate(range(4, h - 6)):
        dx, wide = rift[i % len(rift)]
        c.set(cx + dx - 1, y, "veil.4")
        c.set(cx + dx, y, "veil.5")
        if wide:
            c.set(cx + dx + 1, y, "veil.4")
    outline_shape(c, OUTLINE)
    return c


def login_frame() -> None:
    c = Canvas(256, 128)
    profile = [(OUTLINE, OUTLINE), (B(4), B(2)), (B(3), B(1)), (OUTLINE, OUTLINE),
               (W(4), W(3)), (W(3), W(2)), (W(3), W(2)), (W(2), W(1)), (OUTLINE, OUTLINE), (W(0), W(2))]
    body = profile_frame(256, 112, profile, W(1))
    round_corners(body, 0, 0, 255, 111, 1)
    for fx in (False, True):
        for fy in (False, True):
            corner_plate(body, fx, fy)
    paste(c, body, 0, 16)
    # a brass bar under the shield, then the shield
    stamp(c, 92, 14, "o" * 72, {"o": OUTLINE})
    fill(c, 92, 15, 163, 19, B(3))
    for x in range(92, 164):
        c.set(x, 15, B(4))
        c.set(x, 19, B(1))
        c.set(x, 20, OUTLINE)
    for x in (95, 158):
        small_rivet(c, x, 16)
    paste(c, faction_shield(36, 44), 110, 0)
    save("ui.login_frame", [c], content_rect=[16, 48, 224, 72])


# ------------------------------------------------------------------ character select

def char_select() -> None:
    c = Canvas(128, 64)
    cx, cy, rx, ry, side = 64, 26, 58, 18, 12
    for y in range(64):
        for x in range(128):
            dx = (x + 0.5 - cx) / rx
            top = (dx * dx + ((y + 0.5 - cy) / ry) ** 2) <= 1
            body = abs(dx) <= 1 and cy <= y + 0.5 <= cy + side + ry * math.sqrt(max(0, 1 - dx * dx))
            if body and not top:
                c.set(x, y, R(2) if dx > 0.3 else R(3) if dx > -0.5 else R(4))
            if top:
                d = math.hypot(dx, (y + 0.5 - cy) / ry)
                c.set(x, y, R(5) if d > 0.82 and y < cy else R(3) if d > 0.82 else R(4))
    # glowing runes on the side, the light of the Veil
    for k, x in enumerate(range(18, 112, 12)):
        dx = (x - cx) / rx
        y = round(cy + 4 + ry * math.sqrt(max(0, 1 - dx * dx)))
        stamp(c, x, y, ["v.v", ".V.", "v.v"] if k % 2 else [".v.", "vVv", ".v."], {"v": "veil.3", "V": "veil.5"})
    # joints between the stones on the side
    for x in range(14, 116, 9):
        dx = (x - cx) / rx
        y0 = round(cy + ry * math.sqrt(max(0, 1 - dx * dx)))
        for y in range(y0 + 1, y0 + side):
            c.set(x, y, R(1))
    outline_shape(c, R(0))
    save("ui.char_select@pedestal", [c], file_name="char_select@pedestal", stand_point=[64, 26])
    c = Canvas(128, 64)
    fill(c, 0, 0, 127, 63, W(3))
    from gen_ui_lib import wood_panel
    wood_panel(c, 3, 3, 124, 60, 3, 5)
    box(c, 0, 0, 127, 63, OUTLINE)
    bevel(c, 1, 1, 126, 62, B(4), B(1))
    box(c, 2, 2, 125, 61, OUTLINE)
    fill(c, 8, 6, 119, 25, W(1))                # name
    box(c, 7, 5, 120, 26, OUTLINE)
    for x in range(8, 120):
        c.set(x, 6, W(0))
    fill(c, 8, 31, 119, 56, W(2))               # level, class and zone
    box(c, 7, 30, 120, 57, OUTLINE)
    for x, y in ((3, 3), (122, 3), (3, 58), (122, 58)):
        small_rivet(c, x, y)
    round_corners(c, 0, 0, 127, 63, 2)
    save("ui.char_select@plate", [c], file_name="char_select@plate", name_rect=[10, 7, 108, 18],
         info_rect=[10, 32, 108, 24])


# ------------------------------------------------------------------ logo

def big_text(text: str, scale: int) -> list[list[bool]]:
    """Letters of the large font, scaled up, with the outer corners cut (chamfer)."""
    glyphs = [LARGE[ch] if ch != " " else ["...."] * 10 for ch in text]
    height = 10
    width = sum(len(g[0]) + 1 for g in glyphs) - 1
    grid = [[False] * (width * scale) for _ in range(height * scale)]
    x = 0
    for g in glyphs:
        for gy in range(min(10, len(g))):
            for gx, ch in enumerate(g[gy]):
                if ch == "#":
                    for sy in range(scale):
                        for sx in range(scale):
                            grid[gy * scale + sy][(x + gx) * scale + sx] = True
        x += len(g[0]) + 1
    h, w = len(grid), len(grid[0])
    cut = []
    filled = lambda x, y: 0 <= x < w and 0 <= y < h and grid[y][x]
    for y in range(h):
        for x in range(w):
            if not grid[y][x]:
                continue
            for dx, dy in ((-1, -1), (1, -1), (-1, 1), (1, 1)):
                # a convex corner, unless the letter goes on diagonally from it
                if not filled(x + dx, y) and not filled(x, y + dy) and not filled(x + dx, y + dy):
                    cut.append((x, y))
                    break
    for x, y in cut:
        grid[y][x] = False
    return grid


def draw_letters(c: Canvas, grid: list[list[bool]], x0: int, y0: int, face) -> None:
    h, w = len(grid), len(grid[0])
    for y in range(h):
        for x in range(w):
            if grid[y][x]:
                up = y > 0 and grid[y - 1][x]
                left = x > 0 and grid[y][x - 1]
                down = y < h - 1 and grid[y + 1][x]
                right = x < w - 1 and grid[y][x + 1]
                if not up or not left:
                    name = face(-1, y / h)
                elif not down or not right:
                    name = face(1, y / h)
                else:
                    name = face(0, y / h)
                c.set(x0 + x, y0 + y, name)


def logo() -> None:
    c = Canvas(320, 96)
    top = big_text("TIERRAS", 3)
    bottom = big_text("FANTASMA", 4)

    def gold(edge: int, t: float) -> str:
        if edge < 0:
            return B(5)
        if edge > 0:
            return B(1)
        return B(4) if t < 0.45 else B(3) if t < 0.8 else B(2)

    def ghost(edge: int, t: float) -> str:
        # pale spectral blue-white, fading into the purple of the Veil at the feet
        if edge < 0:
            return "seal.4"
        if edge > 0:
            return "veil.1"
        return "seal.4" if t < 0.3 else "seal.3" if t < 0.62 else "seal.2" if t < 0.85 else "veil.3"

    tx = (320 - len(top[0])) // 2
    bx = (320 - len(bottom[0])) // 2
    # the mist of the Veil behind the lower word: soft bands, no dithering
    mist = Canvas(320, 96)
    for x in range(bx - 14, bx + len(bottom[0]) + 14):
        wave = math.sin(x / 9.0) * 2 + math.sin(x / 4.3)
        for y in range(int(80 + wave), int(88 + wave * 0.5)):
            mist.set(x, y, "veil.1")
        for y in range(int(83 + wave), int(86 + wave * 0.5)):
            mist.set(x, y, "veil.2")
    paste(c, mist, 0, 0)
    letters = Canvas(320, 96)
    draw_letters(letters, top, tx, 4, gold)
    draw_letters(letters, bottom, bx, 42, ghost)
    # a 2 px dark outline, then a drop shadow
    outline_shape(letters, OUTLINE, diagonal=True)
    outline_shape(letters, "veil.0", diagonal=False)
    shadow = Canvas(320, 96)
    for y in range(96):
        for x in range(320):
            if letters.cells[y][x] != CLEAR and y + 3 < 96 and x + 2 < 320:
                shadow.set(x + 2, y + 3, SHADOW)
    for y in range(96):
        for x in range(320):
            if shadow.cells[y][x] == SHADOW and c.cells[y][x] == CLEAR:
                c.cells[y][x] = SHADOW
    paste(c, letters, 0, 0)
    # a small rift cutting the A of TIERRAS... kept simple: two sparks of the Veil
    for x, y in ((tx - 10, 18), (tx + len(top[0]) + 7, 22)):
        stamp(c, x, y, [".v.", "vVv", ".v."], {"v": "veil.3", "V": "veil.5"})
    save("ui.logo", [c])


# ------------------------------------------------------------------ world map (v0.2)

def map_frame() -> None:
    c = Canvas(64, 64, P(4))
    # portolan border: an outer rim, then a band of alternating segments (8 px), tile it
    for y in range(64):
        for x in range(64):
            d = min(x, y, 63 - x, 63 - y)
            along = x if d in (y, 63 - y) else y
            if d == 0:
                c.set(x, y, P(0))
            elif d == 1:
                c.set(x, y, P(2))
            elif d in (2, 3, 4):
                c.set(x, y, "ui_blood.1" if (along // 4) % 2 else P(5))
            elif d == 5:
                c.set(x, y, P(0))
            elif d == 6:
                c.set(x, y, P(3))
    # corner squares hide where the bands meet
    for ox, oy in ((0, 0), (57, 0), (0, 57), (57, 57)):
        fill(c, ox + 1, oy + 1, ox + 5, oy + 5, B(3))
        box(c, ox, oy, ox + 6, oy + 6, P(0))
        c.set(ox + 2, oy + 2, B(5))
    save("ui.map_frame@frame", [c], file_name="map_frame@frame", nine=(8, 8, 8, 8), axis_stretch="tile")
    # compass rose: 8 long points and 8 short ones, a ring and the north mark
    c = Canvas(64, 64)
    cx, cy = 32, 33
    ring(c, cx, cy, 20, 17.5, lambda a, t: P(0) if t < 0.25 or t > 0.8 else P(4))
    for k in range(16):
        a = math.radians(k * 22.5 - 90)
        length = 28 if k % 4 == 0 else 19 if k % 2 == 0 else 13
        width = 4.5 if k % 4 == 0 else 3.5 if k % 2 == 0 else 2.5
        tip = (cx + length * math.cos(a), cy + length * math.sin(a))
        for y in range(64):
            for x in range(64):
                px, py = x + 0.5 - cx, y + 0.5 - cy
                along = px * math.cos(a) + py * math.sin(a)
                across = -px * math.sin(a) + py * math.cos(a)
                if 0 <= along <= length and abs(across) <= width * (1 - along / length):
                    if k % 4 == 0:
                        colour = "ui_blood.2" if across < 0 else "ui_blood.4"
                    elif k % 2 == 0:
                        colour = "seal.1" if across < 0 else "seal.3"
                    else:
                        colour = B(2) if across < 0 else B(4)
                    if c.cells[y][x] == CLEAR or k % 4 == 0 or (k % 2 == 0 and c.cells[y][x].startswith("ui_brass")):
                        c.set(x, y, colour)
    disc(c, cx, cy, 2.5, B(4))
    c.set(cx - 1, cy - 1, B(5))
    stamp(c, 29, 0, ".o.o. o.o.o .ooo.", {"o": B(4)})  # fleur over the north point
    outline_shape(c, P(0))
    save("ui.map_frame@compass", [c], file_name="map_frame@compass")


# ------------------------------------------------------------------ chronicle (v0.3)

def vine(c: Canvas, x0: int, x1: int, y: int, amplitude: float, period: float) -> None:
    for x in range(x0, x1):
        yy = round(y + amplitude * math.sin(x / period))
        c.set(x, yy, "grass.2")
        c.set(x, yy + 1, "grass.1")
        if x % 7 == 0:
            side = -2 if (x // 7) % 2 else 2
            stamp(c, x, yy + side - (1 if side < 0 else 0), ["ll", "lL"] if side < 0 else ["lL", "ll"],
                  {"l": "grass.3", "L": "grass.4"})
        if x % 14 == 3:
            stamp(c, x, yy - 4, [".g.", "gGg", ".g."], {"g": B(4), "G": B(5)})


def chronicle() -> None:
    # the illuminated initial: a gold-framed square with a blue field, a red E and a vine
    c = Canvas(128, 64)
    fill(c, 2, 2, 57, 57, "seal.1")
    for y in range(4, 56, 6):
        for x in range(4 + (y // 6) % 2 * 3, 56, 6):
            c.set(x, y, "seal.2")
    box(c, 0, 0, 59, 59, OUTLINE)
    bevel(c, 1, 1, 58, 58, B(5), B(2))
    box(c, 2, 2, 57, 57, B(3))
    letter = big_text("E", 4)
    draw_letters(c, letter, 18, 10, lambda e, t: "ui_blood.4" if e < 0 else "ui_blood.1" if e > 0 else
                 "ui_blood.3" if t < 0.5 else "ui_blood.2")
    vine(c, 60, 126, 46, 3, 5)
    for x, y in ((6, 6), (51, 6), (6, 51), (51, 51)):
        stamp(c, x, y, [".g.", "gGg", ".g."], {"g": B(4), "G": B(5)})
    save("ui.chronicle@initial", [c], file_name="chronicle@initial", letter_box=[0, 0, 60, 60])
    # the border (orla): a header band with vines and a medallion in the middle
    c = Canvas(128, 64)
    for y, name in ((10, B(2)), (11, B(4)), (12, B(3)), (51, B(4)), (52, B(3)), (53, B(2))):
        for x in range(128):
            c.set(x, y, name)
    for x in range(128):
        c.set(x, 9, OUTLINE)
        c.set(x, 13, OUTLINE)
        c.set(x, 50, OUTLINE)
        c.set(x, 54, OUTLINE)
    vine(c, 0, 128, 22, 4, 6)
    vine(c, 0, 128, 40, 4, 6)
    disc(c, 64, 31, 17.5, OUTLINE)
    disc(c, 64, 31, 16.5, B(3))
    disc(c, 64, 31, 14.5, "ui_blood.2")
    ring(c, 64, 31, 16.5, 14.5, lambda a, t: B(5) if lit(a) > 0.2 else B(2) if lit(a) < -0.2 else B(3))
    disc(c, 64, 31, 13.5, "ui_blood.1")
    ring(c, 64, 31, 13.5, 0, lambda a, t: "ui_blood.2" if lit(a) > 0.2 and t > 0.5 else None)
    # a tower (the chronicle of the battles) in the medallion
    stamp(c, 58, 22, "o.o.o.o ooooooo .ooooo. .oo.oo. .oo.oo. .ooooo. .ooooo. ooooooo ooooooo",
          {"o": B(5)})
    save("ui.chronicle@border", [c], file_name="chronicle@border", tile_x=True)


# ------------------------------------------------------------------ guild shields (+)

def shield_shapes():
    def heater(u, v): return v < 0.4 or abs(u) <= math.sqrt(max(0, 1 - ((v - 0.4) / 0.62) ** 2))
    def kite(u, v): return abs(u) <= (min(1, 0.55 + v * 2.2) if v < 0.25 else max(0, 1 - (v - 0.25) / 0.78))
    def round_(u, v): return u * u + (v * 2 - 1) ** 2 <= 1
    def iberian(u, v): return v < 0.55 or u * u + ((v - 0.55) / 0.46) ** 2 <= 1
    def lozenge(u, v): return abs(u) + abs(v * 2 - 1) <= 1
    def oval(u, v): return (u / 0.78) ** 2 + (v * 2 - 1) ** 2 <= 1
    def pavise(u, v): return abs(u) <= 0.82 and (v > 0.06 or abs(u) < 0.6)
    def notched(u, v):
        # a heater shield "a bouche": a round bite in its upper left edge for the lance
        bite = math.hypot((u + 1.0) * 13, (v - 0.27) * 28) < 5.2
        return heater(u, v) and not bite
    return {"heater": heater, "kite": kite, "round": round_, "iberian": iberian,
            "lozenge": lozenge, "oval": oval, "pavise": pavise, "notched": notched}


def guild() -> None:
    q = lambda i: f"ui_q_common.{i}"
    for name, inside in shield_shapes().items():
        c = Canvas(32, 32)
        for y in range(2, 30):
            for x in range(3, 29):
                u = (x + 0.5 - 16) / 13
                v = (y - 2 + 0.5) / 28
                if inside(u, v):
                    c.set(x, y, q(3))
        # rim 2 px wide: iron, light on the top and left
        shape = [row[:] for row in c.cells]
        for y in range(32):
            for x in range(32):
                if shape[y][x] == CLEAR:
                    continue
                near = lambda d: [shape[y + dy][x + dx] == CLEAR if 0 <= x + dx < 32 and 0 <= y + dy < 32 else True
                                  for dx, dy in ((-d, 0), (d, 0), (0, -d), (0, d))]
                e1, e2 = near(1), near(2)
                if any(e1) or any(e2):
                    lit_side = (e1[0] or e1[2] or e2[0] or e2[2]) and not (e1[1] or e1[3] or e2[1] or e2[3])
                    c.cells[y][x] = I(4) if lit_side else I(2)
                elif (x + y) > 44:
                    c.cells[y][x] = q(2)
        outline_shape(c, OUTLINE)
        save(f"ui.guild@{name}", [c], file_name=f"guild@{name}",
             note="campo claro para teñir con modulate al componer el escudo de la orden")


def generate() -> None:
    cursor()
    login_frame()
    char_select()
    logo()
    map_frame()
    chronicle()
    guild()
