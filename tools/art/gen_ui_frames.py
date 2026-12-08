"""Interface frames and controls (catalog section 6): windows, parchment,
tooltip, quality borders, buttons, tabs, check boxes, sliders, scroll bars,
text fields, chat, bars, nameplates, cast bar and loot rows.

Run through tools/art/gen_ui.py, which writes every interface piece.
"""

from __future__ import annotations

from canvas import Canvas
from gen_ui_lib import (B, CLEAR, I, OUTLINE, P, SHADOW, W, bevel, box, fill, mirror_x, paste,
                        recolor, rivet, round_corners, save, slot_recess, small_rivet, stamp)


def profile_frame(w: int, h: int, profile: list[tuple[str, str]], center: str) -> Canvas:
    """A rectangle drawn from a cross-section: profile[d] is the colour at d pixels
    from the edge, (top/left colour, bottom/right colour). Uniform along each
    side, so Godot can stretch the edges of a 9-slice without deforming them."""
    c = Canvas(w, h, center)
    for y in range(h):
        for x in range(w):
            d_top, d_left, d_bottom, d_right = y, x, h - 1 - y, w - 1 - x
            d = min(d_top, d_left, d_bottom, d_right)
            if d >= len(profile):
                continue
            # which side wins at the corners: split along the diagonal
            lit_side = (d_top == d or d_left == d) and not (
                (d_bottom == d and d_bottom <= d_left) or (d_right == d and d_right <= d_top))
            c.cells[y][x] = profile[d][0 if lit_side else 1]
    return c


# ------------------------------------------------------------------ windows

def corner_plate(c: Canvas, flip_x: bool, flip_y: bool) -> None:
    """Brass L-bracket over a window corner, with a rivet."""
    plate = Canvas(14, 14)
    shape = [
        "##############",
        "##############",
        "##############",
        "##############",
        "#####.........",
        "####..........",
        "####..........",
        "####..........",
        "####..........",
        "####..........",
        "####..........",
        "####..........",
        "###...........",
        "##............",
    ]
    for y, row in enumerate(shape):
        for x, ch in enumerate(row):
            if ch == "#":
                plate.set(x, y, B(3))
    # bevel: light where the shape meets clear on top/left, dark bottom/right
    for y in range(14):
        for x in range(14):
            if plate.cells[y][x] == CLEAR:
                continue
            up = plate.get(x, y - 1) in (None, CLEAR)
            left = plate.get(x - 1, y) in (None, CLEAR)
            down = plate.get(x, y + 1) in (None, CLEAR)
            right = plate.get(x + 1, y) in (None, CLEAR)
            if down or right:
                plate.cells[y][x] = B(1)
            elif up or left:
                plate.cells[y][x] = B(4)
    rivet(plate, 2, 2)
    rivet(plate, 8, 1)
    rivet(plate, 1, 8)
    if flip_x:
        plate = mirror_x(plate)
        plate = recolor(plate, {})
    if flip_y:
        plate.cells = plate.cells[::-1]
    # flipping moves the light: re-shade so the top/left edges stay lit
    for y in range(14):
        for x in range(14):
            n = plate.cells[y][x]
            if n in (B(1), B(4)):
                up = plate.get(x, y - 1) in (None, CLEAR)
                left = plate.get(x - 1, y) in (None, CLEAR)
                plate.cells[y][x] = B(4) if (up or left) else B(1)
    ox = c.width - 14 if flip_x else 0
    oy = c.height - 14 if flip_y else 0
    paste(c, plate, ox, oy)


WINDOW_PROFILE = [
    (OUTLINE, OUTLINE), (I(4), I(2)), (I(3), I(1)), (OUTLINE, OUTLINE),
    (W(4), W(3)), (W(3), W(2)), (W(3), W(2)), (W(2), W(1)), (OUTLINE, OUTLINE), (W(0), W(2)),
]


def frame_window() -> None:
    c = profile_frame(48, 48, WINDOW_PROFILE, W(1))
    round_corners(c, 0, 0, 47, 47, 1)
    for fx in (False, True):
        for fy in (False, True):
            corner_plate(c, fx, fy)
    save("ui.frame_window", [c], nine=(16, 16, 16, 16))


def frame_parchment() -> None:
    profile = [(P(0), P(0)), (P(2), P(1)), (P(3), P(2)), (P(4), P(3)), (P(4), P(4))]
    c = profile_frame(48, 48, profile, P(4))
    round_corners(c, 0, 0, 47, 47, 2)
    for x, y in ((0, 2), (2, 0), (47, 2), (45, 0), (0, 45), (2, 47), (47, 45), (45, 47)):
        c.set(x, y, P(0))
    for x, y in ((1, 1), (46, 1), (1, 46), (46, 46)):
        c.set(x, y, P(0))
    # aged stains and a curl, only inside the corners (the stretched parts stay plain)
    stamp(c, 4, 4, ".bb. bccb .bb.", {"b": P(3), "c": P(2)})
    stamp(c, 37, 38, "..bb. .bccb bccb. .bb..", {"b": P(3), "c": P(2)})
    stamp(c, 39, 5, "b. bb", {"b": P(3)})
    # folded corner top-right: light flap
    stamp(c, 41, 1, "....o .o.oo .oooo ooooo", {"o": P(5)})
    save("ui.frame_parchment", [c], nine=(16, 16, 16, 16))


def frame_tooltip() -> None:
    profile = [(OUTLINE, OUTLINE), (B(3), B(1)), (OUTLINE, OUTLINE)]
    c = profile_frame(24, 24, profile, W(1))
    round_corners(c, 0, 0, 23, 23, 1)
    for x, y in ((1, 1), (21, 1), (1, 21), (21, 21)):
        small_rivet(c, x, y)
    save("ui.frame_tooltip", [c], nine=(8, 8, 8, 8))


def frame_quality() -> None:
    q = lambda i: f"ui_q_common.{i}"
    profile = [(q(0), q(0)), (q(3), q(2)), (q(2), q(1))]
    c = profile_frame(36, 36, profile, CLEAR)
    round_corners(c, 0, 0, 35, 35, 1)
    # corner studs
    for x, y in ((1, 1), (33, 1), (1, 33), (33, 33)):
        fill(c, x, y, x + 1, y + 1, q(3))
    variants = {
        "uncommon": {"ui_q_common": "ui_q_uncommon"},
        "rare": {"ui_q_common": "ui_q_rare"},
        "epic": {"ui_q_common": "ui_q_epic"},
    }
    save("ui.frame_quality", [c], nine=(4, 4, 4, 4), variants=variants, quality_names=
         {"ui.frame_quality": "común", "@uncommon": "poco común", "@rare": "raro", "@epic": "épico"})


# ------------------------------------------------------------------ buttons

BUTTON_STATES = {
    #           rim light, rim dark, face, face light, face dark, offset
    "normal":   (B(4), B(2), W(3), W(4), W(2), 0),
    "hover":    (B(5), B(3), W(4), W(5), W(3), 0),
    "pressed":  (B(2), B(4), W(2), W(1), W(3), 1),
    "disabled": (I(3), I(1), I(1), I(2), I(0), 0),
}


def plank_button(w: int, h: int, state: str) -> Canvas:
    rim_l, rim_d, face, face_l, face_d, off = BUTTON_STATES[state]
    c = Canvas(w, h, face)
    box(c, 0, 0, w - 1, h - 1, OUTLINE)
    bevel(c, 1, 1, w - 2, h - 2, rim_l, rim_d)
    fill(c, 2, 2, w - 3, h - 3, face)
    if off:  # pressed: inner shadow on top, the face sinks
        for x in range(2, w - 2):
            c.set(x, 2, face_l)
        for y in range(2, h - 2):
            c.set(2, y, face_l)
        for x in range(3, w - 2):
            c.set(x, h - 3, face_d)
    else:
        for x in range(2, w - 2):
            c.set(x, 2, face_l)
            c.set(x, h - 3, face_d)
    round_corners(c, 0, 0, w - 1, h - 1, 1)
    return c


def button() -> None:
    for state in BUTTON_STATES:
        c = plank_button(48, 24, state)
        stud = I(2) if state == "disabled" else B(4 if state != "pressed" else 3)
        for x, y in ((3, 3), (43, 3), (3, 19), (43, 19)):
            c.set(x, y, stud)
            c.set(x + 1, y + 1, OUTLINE if state != "disabled" else I(0))
        save(f"ui.button@{state}", [c], nine=(6, 6, 6, 6), file_name=f"button@{state}")


ICONS_7 = {
    "plus": "..#.. ..#.. ##### ..#.. ..#..",
    "minus": "..... ..... ##### ..... .....",
    "left": "...# ..## .### #### .### ..## ...#",
    "right": "#... ##.. ###. #### ###. ##.. #...",
    "up": "...#... ..###.. .#####. #######",
    "down": "####### .#####. ..###.. ...#...",
    "close": "##...## .##.##. ..###.. .##.##. ##...##",
    "gear": "..#.#.. .#####. ##...## .#...#. ##...## .#####. ..#.#..",
}


def glyph_on(c: Canvas, x: int | None, y: int | None, pattern: str, light: str, shadow: str,
             offset: int = 0) -> None:
    """Draw a light glyph with a 1 px shadow below and right; None = centred (16 px button)."""
    rows = pattern.split()
    if x is None:
        x = (15 - len(rows[0])) // 2 + offset
    if y is None:
        y = (15 - len(rows)) // 2 + offset
    stamp(c, x + 1, y + 1, rows, {"#": shadow})
    stamp(c, x, y, rows, {"#": light})


def small_square(state: str, face_ramp=None) -> Canvas:
    c = plank_button(16, 16, state)
    if face_ramp:
        rim_l, rim_d, *_ = BUTTON_STATES[state]
        face = {"normal": 2, "hover": 3, "pressed": 1}[state]
        fill(c, 2, 2, 13, 13, face_ramp(face))
        for x in range(2, 14):
            c.set(x, 2 if state != "pressed" else 13, face_ramp(face + 1))
        round_corners(c, 0, 0, 15, 15, 1)
    return c


def button_close() -> None:
    blood = lambda i: f"ui_blood.{i}"
    for state in ("normal", "hover", "pressed"):
        c = small_square(state, blood)
        off = 1 if state == "pressed" else 0
        glyph_on(c, 4 + off, 5 + off, ICONS_7["close"], P(5) if state != "pressed" else P(4), blood(0))
        save(f"ui.button_close@{state}", [c], file_name=f"button_close@{state}")


def button_small() -> None:
    for icon in ("plus", "minus", "left", "right", "down", "gear"):
        for state in ("normal", "hover", "pressed"):
            c = small_square(state)
            off = 1 if state == "pressed" else 0
            light = P(5) if state == "hover" else P(4)
            glyph_on(c, None, None, ICONS_7[icon], light, W(0), off)
            save(f"ui.button_small@{icon}_{state}", [c], file_name=f"button_small@{icon}_{state}")


def tab() -> None:
    # active: joins the window below (open bottom, same face as the window)
    c = Canvas(48, 24)
    fill(c, 0, 0, 47, 23, W(1))
    for y in range(24):
        c.set(0, y, OUTLINE)
        c.set(47, y, OUTLINE)
        c.set(1, y, B(4))
        c.set(46, y, B(2))
    for x in range(48):
        c.set(x, 0, OUTLINE)
    for x in range(1, 47):
        c.set(x, 1, B(4))
        c.set(x, 2, B(3))
        c.set(x, 3, OUTLINE)
    for x in range(2, 46):
        c.set(x, 4, W(2))
    round_corners(c, 0, 0, 47, 23, 2)
    c.set(2, 0, OUTLINE); c.set(0, 2, OUTLINE); c.set(45, 0, OUTLINE); c.set(47, 2, OUTLINE)
    c.set(1, 1, OUTLINE); c.set(46, 1, OUTLINE)
    save("ui.tab@active", [c], nine=(6, 6, 6, 2), file_name="tab@active")
    # inactive: lower, darker, closed at the bottom
    c = Canvas(48, 24)
    fill(c, 0, 3, 47, 23, W(0))
    box(c, 0, 3, 47, 23, OUTLINE)
    bevel(c, 1, 4, 46, 22, W(3), W(1))
    fill(c, 2, 5, 45, 21, W(2))
    for x in range(2, 46):
        c.set(x, 5, W(3))
    round_corners(c, 0, 3, 47, 23, 2)
    c.set(2, 3, OUTLINE); c.set(0, 5, OUTLINE); c.set(45, 3, OUTLINE); c.set(47, 5, OUTLINE)
    c.set(1, 4, OUTLINE); c.set(46, 4, OUTLINE)
    save("ui.tab@inactive", [c], nine=(6, 8, 6, 4), file_name="tab@inactive")


def sunken_box(w: int, h: int, rim_l: str, rim_d: str, inner: str) -> Canvas:
    """A hole: dark rim, then a bevel lit from below (sunken), a dark inner face."""
    c = Canvas(w, h, inner)
    box(c, 0, 0, w - 1, h - 1, OUTLINE)
    bevel(c, 1, 1, w - 2, h - 2, rim_d, rim_l)
    for x in range(2, w - 2):
        c.set(x, 2, W(0))
    for y in range(2, h - 2):
        c.set(2, y, W(0))
    round_corners(c, 0, 0, w - 1, h - 1, 1)
    return c


def checkbox() -> None:
    c = sunken_box(16, 16, I(3), I(1), W(1))
    save("ui.checkbox@empty", [c], file_name="checkbox@empty")
    tick = ".......# ......## #....##. ##..##.. .####... ..##....".split()
    c = sunken_box(16, 16, I(3), I(1), W(1))
    stamp(c, 4, 6, tick, {"#": B(1)})
    stamp(c, 3, 5, tick, {"#": B(5)})
    save("ui.checkbox@checked", [c], file_name="checkbox@checked")


def slider() -> None:
    c = Canvas(16, 16)
    for x in range(16):
        c.set(x, 6, OUTLINE)
        c.set(x, 7, W(0))
        c.set(x, 8, W(1))
        c.set(x, 9, I(2))
        c.set(x, 10, OUTLINE)
    save("ui.slider@track", [c], nine=(2, 0, 2, 0), file_name="slider@track")
    c = Canvas(16, 16)
    knob = [".######.", "#oooooo#", "#lmmmmd#", "#lmmmmd#", "#lmmmmd#", "#lmmmmd#",
            "#lmmmmd#", "#lmmmmd#", "#lmmmmd#", "#ldddd##", ".#dddd#.", "..####.."]
    stamp(c, 4, 2, knob, {"#": OUTLINE, "o": B(5), "l": B(4), "m": B(3), "d": B(1)})
    for y in (5, 7, 9):
        c.set(6, y, B(1)); c.set(7, y, B(1)); c.set(8, y, B(1)); c.set(9, y, B(1))
    save("ui.slider@thumb", [c], file_name="slider@thumb")


def scrollbar() -> None:
    c = Canvas(16, 16)
    for y in range(16):
        c.set(5, y, OUTLINE)
        c.set(6, y, W(0))
        c.set(7, y, W(1))
        c.set(8, y, W(1))
        c.set(9, y, I(2))
        c.set(10, y, OUTLINE)
    save("ui.scrollbar@track", [c], nine=(0, 2, 0, 2), file_name="scrollbar@track")
    c = Canvas(16, 16)
    fill(c, 4, 0, 11, 15, W(3))
    box(c, 4, 0, 11, 15, OUTLINE)
    for y in range(1, 15):
        c.set(5, y, W(4))
        c.set(10, y, W(2))
    for y in (1, 14):
        for x in range(5, 11):
            c.set(x, y, B(3) if y == 1 else B(2))
    for y in (6, 8):
        for x in range(6, 10):
            c.set(x, y, W(2))
    round_corners(c, 4, 0, 11, 15, 1)
    save("ui.scrollbar@thumb", [c], nine=(0, 3, 0, 3), file_name="scrollbar@thumb")
    for name in ("up", "down"):
        c = small_square("normal")
        glyph_on(c, None, None, ICONS_7[name], P(4), W(0))
        save(f"ui.scrollbar@{name}", [c], file_name=f"scrollbar@{name}")


def text_input() -> None:
    c = sunken_box(24, 24, I(3), I(1), W(1))
    save("ui.input@normal", [c], nine=(6, 6, 6, 6), file_name="input@normal")
    c = sunken_box(24, 24, B(5), B(3), W(1))
    box(c, 0, 0, 23, 23, B(1))
    round_corners(c, 0, 0, 23, 23, 1)
    save("ui.input@focus", [c], nine=(6, 6, 6, 6), file_name="input@focus")


def chat() -> None:
    # the background lets the world show through: its fill is the shadow colour (60 %)
    c = Canvas(24, 24, SHADOW)
    box(c, 0, 0, 23, 23, OUTLINE)
    round_corners(c, 0, 0, 23, 23, 1)
    for x, y in ((1, 1), (22, 1), (1, 22), (22, 22)):
        c.set(x, y, OUTLINE)
    save("ui.chat@background", [c], nine=(4, 4, 4, 4), file_name="chat@background")
    for state, face, light in (("tab_active", W(2), B(4)), ("tab_inactive", W(1), W(2))):
        c = Canvas(24, 24)
        top = 4 if state == "tab_active" else 8
        fill(c, 0, top, 23, 23, face)
        box(c, 0, top, 23, 23, OUTLINE)
        for x in range(1, 23):
            c.set(x, top + 1, light)
        for y in range(top + 1, 23):
            c.set(1, y, light)
            c.set(22, y, W(1) if state == "tab_active" else W(0))
        if state == "tab_active":
            for x in range(1, 23):
                c.set(x, 23, face)  # open towards the chat below
        round_corners(c, 0, top, 23, 23 + 4, 2)
        c.set(2, top, OUTLINE); c.set(0, top + 2, OUTLINE); c.set(21, top, OUTLINE); c.set(23, top + 2, OUTLINE)
        c.set(1, top + 1, OUTLINE); c.set(22, top + 1, OUTLINE)
        save(f"ui.chat@{state}", [c], nine=(4, top + 3, 4, 2), file_name=f"chat@{state}")


# ------------------------------------------------------------------ bars

BAR_FILLS = {
    # name: (ramp, colours of rows 1..6 from top to bottom, end column)
    "health": ("ui_blood", [4, 3, 3, 2, 2, 1], 1),
    "energy": ("ui_mana", [4, 3, 3, 2, 2, 1], 1),
    "xp": ("veil", [4, 3, 3, 2, 2, 1], 1),
    "cast": ("ui_brass", [5, 4, 4, 3, 3, 2], 2),
    "reputation": ("ui_friendly", [3, 2, 2, 1, 1, 0], 0),
}


def bar() -> None:
    c = Canvas(32, 8, W(1))
    box(c, 0, 0, 31, 7, OUTLINE)
    for x in range(1, 31):
        c.set(x, 1, W(0))
        c.set(x, 6, W(2))
    round_corners(c, 0, 0, 31, 7, 1)
    save("ui.bar@back", [c], nine=(2, 2, 2, 2), file_name="bar@back")
    for name, (ramp, rows, end) in BAR_FILLS.items():
        c = Canvas(32, 8)
        for i, shade in enumerate(rows):
            for x in range(1, 31):
                c.set(x, i + 1, f"{ramp}.{shade}")
        for y in range(1, 7):
            c.set(30, y, f"{ramp}.{end}")
        # a glint every few pixels on the top row, so a moving bar reads as liquid
        save(f"ui.bar@{name}", [c], nine=(2, 2, 2, 2), file_name=f"bar@{name}")


def nameplate() -> None:
    f = lambda i: f"ui_friendly.{i}"
    c = Canvas(64, 8, W(1))
    box(c, 0, 0, 63, 7, OUTLINE)
    for i, shade in enumerate([3, 2, 2, 1, 1, 0]):
        for x in range(1, 63):
            c.set(x, i + 1, f(shade))
    round_corners(c, 0, 0, 63, 7, 1)
    variants = {"neutral": {"ui_friendly": "ui_neutral"}, "hostile": {"ui_friendly": "ui_hostile"}}
    save("ui.nameplate", [c], nine=(2, 2, 2, 2), variants=variants,
         reaction={"ui.nameplate": "amistoso", "@neutral": "neutral", "@hostile": "hostil"})


def cast_bar() -> None:
    c = Canvas(160, 24, CLEAR)
    fill(c, 0, 2, 159, 21, W(2))
    box(c, 0, 2, 159, 21, OUTLINE)
    bevel(c, 1, 3, 158, 20, I(3), I(1))
    fill(c, 2, 4, 157, 19, W(2))
    for x in range(2, 158):
        c.set(x, 4, W(3))
        c.set(x, 19, W(1))
    # the slot where the cast bar fill (ui.bar@cast, 8 px high) shows
    box(c, 9, 7, 150, 16, OUTLINE)
    fill(c, 10, 8, 149, 15, CLEAR)
    # brass end caps, taller than the bar, with rivets
    for x0 in (0, 152):
        cap = Canvas(8, 24, B(3))
        box(cap, 0, 0, 7, 23, OUTLINE)
        bevel(cap, 1, 1, 6, 22, B(4), B(1))
        round_corners(cap, 0, 0, 7, 23, 2)
        rivet(cap, 3 if x0 == 0 else 2, 4)
        rivet(cap, 3 if x0 == 0 else 2, 16)
        paste(c, cap, x0, 0)
    round_corners(c, 0, 0, 159, 23, 2)
    save("ui.cast_bar", [c], nine=(10, 8, 10, 8), fill_rect=[10, 8, 140, 8])


def loot_window() -> None:
    c = Canvas(160, 40)
    fill(c, 0, 0, 159, 39, W(1))
    box(c, 0, 0, 159, 39, OUTLINE)
    bevel(c, 1, 1, 158, 38, W(3), W(0))
    slot_recess(c, 2, 2, 36)
    # name plate to the right of the slot
    fill(c, 40, 6, 155, 33, W(2))
    box(c, 40, 6, 155, 33, OUTLINE)
    for x in range(41, 155):
        c.set(x, 7, W(3))
        c.set(x, 32, W(1))
    for x, y in ((150, 9), (150, 27)):
        small_rivet(c, x, y)
    round_corners(c, 0, 0, 159, 39, 1)
    save("ui.loot_window", [c], nine=(40, 6, 6, 6), icon_rect=[4, 4, 32, 32], text_rect=[44, 8, 104, 24])


def generate() -> None:
    frame_window()
    frame_parchment()
    frame_tooltip()
    frame_quality()
    button()
    button_close()
    button_small()
    tab()
    checkbox()
    slider()
    scrollbar()
    text_input()
    chat()
    bar()
    nameplate()
    cast_bar()
    loot_window()
