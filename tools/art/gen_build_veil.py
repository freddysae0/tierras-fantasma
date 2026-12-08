"""Building styles of the Veil races (catalog 3.2): orc, troll, goblin and
undead. See gen_build_style.py for the base class and gen_build.py for the
40-piece template."""

from __future__ import annotations

import math

from canvas import Canvas
from gen_build import CLEAR, S, blank, courses_down, fill, h01, hline, masonry, rng_for, vline
from gen_build_style import (Style, arch_mask, circle_mask, darken, lens, outline_shape, paint_mask, top_index,
                             vertical_planks)


def log_rows(c: Canvas, y0: int, x0: int = 0, x1: int = S - 1, ramp: str = "wood", rows=(4, 3, 3, 2, 1)) -> None:
    """A horizontal log seen from the front: lit on top, dark underneath."""
    for i, tone in enumerate(rows):
        hline(c, x0, x1, y0 + i, f"{ramp}.{tone}")


def lashing(c: Canvas, x0: int, y0: int, h: int, ramp: str = "bld_bone") -> None:
    """A cord wound three times around a pole or a log."""
    for dy in range(h):
        for dx in range(3):
            c.set(x0 + dx, y0 + dy, f"{ramp}.{4 if dy % 2 == 0 else 2}")


def periodic_cells(points: list[tuple[int, int]], x: int, y: int) -> tuple[int, float, float]:
    """Nearest point (with wrap every 32 px): index, distance, and the gap to the
    second nearest (small gap = on a seam between two cells)."""
    ds = []
    for i, (px, py) in enumerate(points):
        dx = min(abs(x - px), S - abs(x - px))
        dy = min(abs(y - py), S - abs(y - py))
        ds.append((math.hypot(dx, dy), i))
    ds.sort()
    return ds[0][1], ds[0][0], ds[1][0] - ds[0][0]


# ==================================================================== orc

class Orc(Style):
    """Gorthul: rough blocks of volcanic stone, logs lashed with hide cords,
    roofs of stitched hides over poles, bone and tusks."""
    name = "orc"
    roles = dict(Style.roles, wall="bld_basalt", trim="wood", stone="bld_basalt", roof="bld_hide",
                 inner="bld_basalt", barge="bld_hide")
    HIDE_POINTS = [(3, 3), (17, 6), (26, 1), (9, 17), (24, 15), (15, 27), (31, 26)]
    HIDE_TONES = (3, 2, 4, 3, 2, 3, 4)

    def wall_texture(self, c: Canvas, row: str) -> None:
        masonry(c, "bld_basalt", "orc-wall", [7, 9, 8, 8], (6, 12), tones=(2, 3, 3), hi=4, lo=1, mortar=0,
                rounded=True, chips=0.4)
        if row == "top":
            log_rows(c, 5)
            hline(c, 0, S - 1, 10, "bld_basalt.0")
            for x0 in (6, 22):
                lashing(c, x0, 4, 7)

    def plinth(self, c: Canvas) -> None:
        masonry(c, "bld_basalt", "orc-plinth", [9], (8, 14), y0=23, tones=(1, 2), hi=3, lo=0, mortar=0,
                rounded=True)
        hline(c, 0, S - 1, S - 1, "bld_basalt.0")

    def wall_edge(self, c: Canvas, side: str, row: str) -> None:
        """A rough log post lashed with hide; a tusk on top."""
        shades = [1, 4, 3, 3, 2, 1] if side == "left" else [3, 4, 3, 2, 1, 0]
        x0 = 0 if side == "left" else S - 6
        for i, sh in enumerate(shades):
            vline(c, x0 + i, 0, S - 1, f"wood.{sh}")
        for y in (5, 19) if row != "top" else (19,):
            lashing(c, x0 + 1, y, 5)
        for y in (12, 27):  # bark: short dark marks
            vline(c, x0 + 3, y, y + 2, "wood.1")

    def wall_edge_finish(self, c: Canvas, side: str, row: str) -> None:
        super().wall_edge_finish(c, side, row)
        x0 = 0 if side == "left" else S - 6
        if row == "top":   # drawn after the shade of the eave, so the bone stays bright
            tusk = [".....aa", "....aab", "...aab.", "..aab..", ".aab...", "aab....", "ab.....", "b......"]
            if side == "right":
                tusk = [line[::-1] for line in tusk]
            c.stamp(x0 + (-1 if side == "left" else 0), 0, tusk,
                    {"a": "bld_bone.4", "b": "bld_bone.2"})

    def draw_door(self, c: Canvas, open_: bool) -> None:
        """A battered opening between two log posts, closed by a hide curtain."""
        hole = {(x, y) for y in range(4, S) for x in range(9 - (y - 4) // 10, 23 + (y - 4) // 10)}
        paint_mask(c, {(x + dx, y) for x, y in hole for dx in (-1, 1)}, "bld_basalt.0")
        for x0, shades in ((6, (1, 3, 3)), (23, (3, 2, 1))):
            for i, sh in enumerate(shades):
                vline(c, x0 + i, 2, S - 1, f"wood.{sh}")
        if open_:
            for x, y in hole:
                c.set(x, y, "bld_gloom.0" if y < 22 else "bld_gloom.1")
            for x, y in hole:  # the curtain, tied back to the left
                left = min(px for px, py in hole if py == y)
                if x - left < 4 and y < S - 2:
                    c.set(x, y, f"bld_hide.{(3, 3, 2, 2)[x - left]}")
            hline(c, 8, 24, S - 1, "bld_basalt.2")
        else:
            for x, y in hole:
                p = (x - 9) % 4
                c.set(x, y, "bld_hide.4" if p == 0 else "bld_hide.2" if p == 3 else "bld_hide.3")
            for x in range(8, 25):  # ragged lower edge of the hide
                if h01("orc-door", x // 2) < 0.5:
                    c.set(x, S - 1, "bld_basalt.0")
            for i in range(3):  # claw marks painted on it
                c.line([(12 + i * 3, 12), (15 + i * 3, 21)], "bld_hide.2")
        log_rows(c, 0, 4, 27, rows=(3, 3, 2, 2, 1))

    def draw_window(self, c: Canvas, kind: str) -> None:
        if kind == "a":  # a square hole with bone bars under a log lintel
            fill(c, 10, 8, 21, 21, "bld_basalt.0")
            fill(c, 11, 9, 20, 20, "bld_gloom.0")
            fill(c, 11, 16, 20, 20, "bld_gloom.1")
            for x in (13, 17):
                vline(c, x, 9, 20, "bld_bone.3"); vline(c, x + 1, 9, 20, "bld_bone.1")
            log_rows(c, 5, 7, 24, rows=(3, 3, 2, 1, 1))
            log_rows(c, 21, 8, 23, rows=(3, 2, 1))
        else:  # a round hole, its hide flap rolled up
            ring, hole = circle_mask(15.5, 15, 8), circle_mask(15.5, 15, 6)
            for x, y in ring - hole:
                c.set(x, y, "bld_basalt.4" if (x - 15.5) + (y - 15) < 0 else "bld_basalt.1")
            outline_shape(c, ring, "bld_basalt.0")
            for x, y in hole:
                c.set(x, y, "bld_gloom.0" if y < 17 else "bld_gloom.1")
            for i, tone in enumerate((4, 3, 2, 1)):
                hline(c, 8, 23, 6 + i, f"bld_hide.{tone}")
            for x0 in (10, 19):
                vline(c, x0, 5, 10, "bld_bone.3")

    def hide_course(self, c: Canvas, k: int, y0: int) -> None:
        """A row of hides 16 px wide, each one lapping over the row below; the
        legs of the pelt hang a little lower at its corners."""
        k %= 2
        for j in range(3):
            x0 = 16 * j - 8 * k
            v = h01("hide-tone", k, j % 2)
            tone = 2 if v < 0.35 else 4 if v > 0.8 else 3
            for px in range(16):
                leg = px < 3 or px > 12
                bottom = 15 + (2 if leg else 0) - (1 if 6 <= px <= 9 else 0)
                for dy in range(bottom + 1):
                    if dy == bottom:
                        name = "bld_hide.1"
                    elif px == 15:
                        name = "bld_bone.3" if dy % 3 == 1 else "bld_hide.1"   # the stitched seam
                    elif dy < 2:
                        name = "bld_hide.1" if dy == 0 else f"bld_hide.{tone - 1}"
                    elif px == 0:
                        name = f"bld_hide.{min(4, tone + 1)}"
                    elif dy >= bottom - 2:
                        name = f"bld_hide.{tone - 1}"
                    else:
                        name = f"bld_hide.{tone}"
                    c.set((x0 + px) % S, y0 + dy, name)
                if h01("fur", k, j, px) < 0.22:   # strokes of fur
                    y = y0 + 4 + int(h01("fur-y", k, j, px) * 8)
                    c.set((x0 + px) % S, y, f"bld_hide.{tone - 1}")
                    c.set((x0 + px) % S, y + 1, f"bld_hide.{tone - 1}")

    def roof_texture(self, c: Canvas, row: str) -> None:
        rows = {"ridge": range(0, 2), "eave": range(-1, 2), "slope": range(-1, 2)}[row]
        fill(c, 0, 0, S - 1, S - 1, "bld_hide.1")
        courses_down(c, self.hide_course, course_h=16, rows=rows)

    def eave(self, c: Canvas) -> None:
        """The hide hangs over a log at the eave, tied to it."""
        log_rows(c, 25, rows=(4, 3, 3, 2, 1, 0))
        hline(c, 0, S - 1, 31, "bld_basalt.0")
        for x in range(S):  # jagged edge of the hide over the log
            depth = 2 + int(h01("orc-eave", x // 3) * 3)
            for y in range(23, 25 + depth):
                if y < 25:
                    c.set(x, y, "bld_hide.3")
                elif y < 31:
                    c.set(x, y, "bld_hide.2")
            c.set(x, 25 + depth, "bld_hide.1")
        for x0 in (5, 21):
            lashing(c, x0, 24, 7, "bld_bone")

    def ridge(self, c: Canvas) -> None:
        fill(c, 0, 0, S - 1, 5, CLEAR)
        log_rows(c, 6, rows=(4, 3, 3, 2, 1))
        hline(c, 0, S - 1, 11, "bld_hide.1")
        for x0 in (9, 25):
            lashing(c, x0, 5, 7)

    def roof_edge(self, c: Canvas, side: str, row: str) -> None:
        """A pole along the verge; at the ridge, two poles crossed like horns."""
        cols = ["wood.1", "wood.4", "wood.2"] if side == "left" else ["wood.0", "wood.2", "wood.3"]
        for i, name in enumerate(cols):
            x = i if side == "left" else S - 1 - i
            for y in range(S):
                if c.get(x, y) != CLEAR:
                    c.set(x, y, name)
        if row == "ridge":
            x0 = 0 if side == "left" else S - 1
            d = 1 if side == "left" else -1
            for t in range(2):
                c.line([(x0 + d * (1 + t), 11), (x0 + d * (9 + t), 0)], "wood.3" if t == 0 else "wood.1")
                c.line([(x0 + d * (9 + t), 11), (x0 + d * (1 + t), 0)], "wood.3" if t == 0 else "wood.1")
            lashing(c, x0 + d * 5 - (2 if d < 0 else 0), 4, 3)

    gable_roof_row = "slope"

    def gable_ornament(self, c: Canvas, part: str) -> None:
        if part == "mid":  # a beast skull with horns under the apex
            c.stamp(9, 13, ["aa..........aa", ".ab........ab.", "..abbbbbbbbb..", "...bccccccb...", "...bcddcddb...",
                            "...bccccccb...", "....bcccb.....", ".....bcb......"],
                    {"a": "bld_bone.3", "b": "bld_basalt.0", "c": "bld_bone.3", "d": "bld_basalt.0"})

    def detail_crack(self) -> Canvas:
        """A crack that still glows with the heat of the volcano."""
        c = blank()
        for crack in ([(7, 2), (9, 7), (8, 12), (11, 17), (10, 22)], [(9, 7), (14, 9)], [(21, 14), (19, 20), (22, 25), (20, 30)]):
            c.line([(x + 1, y) for x, y in crack], "bld_basalt.0")
            c.line(crack, "fire.1")
        for x, y in ((8, 12), (10, 17), (20, 20)):
            c.set(x, y, "fire.3")
        return c

    def inner_texture(self, c: Canvas, part: str) -> None:
        masonry(c, "bld_basalt", "orc-inner", [7, 9, 8, 8], (6, 12), tones=(2,), hi=3, lo=1, mortar=1, rounded=True)


# ==================================================================== troll

class Troll(Style):
    """Buss: cabins of round logs on a footing of boulders, moss stuffed in the
    gaps, turf roofs grown over with moss."""
    name = "troll"
    roles = dict(Style.roles, wall="wood", trim="wood", stone="rock", roof="bld_moss", inner="wood", barge="wood")
    TURF_POINTS = [(4, 4), (13, 2), (22, 5), (29, 1), (8, 12), (18, 13), (27, 11), (3, 20), (12, 22), (22, 21),
                   (30, 19), (7, 28), (17, 30), (26, 28)]

    def wall_texture(self, c: Canvas, row: str) -> None:
        for k in range(4):
            y0 = k * 8
            for dy, tone in enumerate(("bld_moss.2", "wood.4", "wood.3", "wood.3", "wood.3", "wood.2", "wood.2", "wood.1")):
                hline(c, 0, S - 1, y0 + dy, tone)
            for x in range(S):  # bark marks, short; moss on the top of some logs
                if h01("bark", row, k, x // 4) < 0.3 and x % 4 != 3:
                    c.set(x, y0 + 4, "wood.2")
                if h01("moss", row, k, x // 3) < 0.25:
                    c.set(x, y0 + 1, "bld_moss.3")
                    if h01("moss2", row, k, x) < 0.5:
                        c.set(x, y0, "bld_moss.3")
            kx = int(h01("knot", row, k) * 26) + 3
            c.stamp(kx, y0 + 3, ["ab", "bc"], {"a": "wood.1", "b": "wood.2", "c": "wood.4"})

    def plinth(self, c: Canvas) -> None:
        masonry(c, "rock", "troll-plinth", [10], (8, 14), y0=22, tones=(2, 3, 3), hi=4, lo=1, mortar=1, rounded=True)
        for x in range(S):
            if h01("plinth-moss", x // 3) < 0.35:
                c.set(x, 22, "bld_moss.3")
        hline(c, 0, S - 1, S - 1, "rock.1")

    def wall_edge(self, c: Canvas, side: str, row: str) -> None:
        """The ends of the logs, crossing at the corner (cut faces, no rings)."""
        x0 = 0 if side == "left" else S - 7
        disc = ["..aaa..", ".abbba.", "abbbbca", "abbbcca", "abbccca", ".accca.", "..aaa..", "......."]
        for k in range(4):
            y0 = k * 8
            fill(c, x0, y0, x0 + 6, y0 + 7, "bld_moss.2")
            face = {"a": "wood.1", "b": "wood.4" if side == "left" else "wood.3", "c": "wood.3" if side == "left" else "wood.2"}
            c.stamp(x0, y0, disc, face)
            c.set(x0 + 3, y0 + 2 + (k % 2), "wood.2")   # a single split in the cut face
            c.set(x0 + 3, y0 + 3 + (k % 2), "wood.2")

    def draw_door(self, c: Canvas, open_: bool) -> None:
        hole = arch_mask(8, 23, 4, 31)
        paint_mask(c, arch_mask(6, 25, 2, 31), "wood.1")
        if open_:
            self.open_doorway(c, hole, "wood.2")
        else:
            for x, y in hole:  # split logs, round on the face
                p = (x - 8) % 4
                c.set(x, y, ("wood.4", "wood.3", "wood.3", "wood.1")[p])
            log_rows(c, 15, 8, 23, rows=(4, 2, 1))
            for x in (11, 20):
                c.set(x, 16, "wood.1")
        log_rows(c, 0, 3, 28, rows=(4, 3, 3, 2, 1))
        for x0 in (3, 25):
            c.stamp(x0, 0, ["aaaa", "abba", "abba", "aaaa"], {"a": "wood.1", "b": "wood.4"})

    def draw_window(self, c: Canvas, kind: str) -> None:
        if kind == "a":  # a small square hole framed by branches, moss on the sill
            fill(c, 10, 8, 21, 21, "wood.1")
            fill(c, 12, 10, 19, 19, "bld_gloom.0")
            fill(c, 12, 16, 19, 19, "bld_gloom.1")
            hline(c, 10, 21, 8, "wood.3"); vline(c, 10, 8, 21, "wood.3")
            hline(c, 9, 22, 21, "wood.3")
            for x in range(9, 23):
                if h01("sill", x // 2) < 0.6:
                    c.set(x, 20, "bld_moss.3")
        else:  # a round hole framed with bent willow, a bunch of herbs drying
            ring, hole = circle_mask(15.5, 14, 8.5), circle_mask(15.5, 14, 6)
            for x, y in ring - hole:
                c.set(x, y, "wood.3" if (x + y) % 5 else "wood.2")
            outline_shape(c, ring, "wood.1")
            for x, y in hole:
                c.set(x, y, "bld_gloom.0" if y < 16 else "bld_gloom.1")
            vline(c, 16, 6, 11, "wood.2")
            c.stamp(13, 11, [".ab.b", "aabbb", ".abb.", "..b..", "..b.."], {"a": "bld_moss.4", "b": "bld_moss.2"})

    def roof_texture(self, c: Canvas, row: str) -> None:
        """Turf: lumps of moss, lit on the top left, with darker hollows."""
        turf = Canvas(S, S, "bld_moss.3", wrap=True)
        rng = rng_for("turf")
        for px, py in self.TURF_POINTS[::2]:  # soft lumps: a shade under, light on top
            rx, ry = rng.uniform(4, 6), rng.uniform(2.5, 3.5)
            turf.blob(px, py + 1.5, rx, ry, "bld_moss.2", rng, 0.2)
            turf.blob(px, py, rx, ry, "bld_moss.3", rng, 0.2)
            turf.blob(px - 1.2, py - 1, rx * 0.6, ry * 0.5, "bld_moss.4", rng, 0.3)
        for px, py in self.TURF_POINTS[1::2]:  # tufts of grass
            turf.set(px, py, "bld_moss.4"); turf.set(px, py + 1, "bld_moss.4")
            turf.set(px + 2, py + 1, "bld_moss.4"); turf.set(px + 2, py + 2, "bld_moss.2")
            turf.set(px, py + 2, "bld_moss.2"); turf.set(px + 1, py + 2, "bld_moss.2")
            turf.set(px + 1, py - 1, "bld_moss.5")
        for y in range(S):
            for x in range(S):
                c.set(x, y, turf.get(x, y))

    def eave(self, c: Canvas) -> None:
        """The turf overhangs a big log at the eave; roots hang from it."""
        log_rows(c, 25, rows=(4, 3, 3, 2, 2, 1))
        hline(c, 0, S - 1, 31, "wood.0")
        for x in range(S):
            c.set(x, 23, "bld_moss.3")
            c.set(x, 24, "bld_moss.2")
            if h01("turf-drop", x // 2) < 0.5:
                c.set(x, 25, "bld_moss.2")
            if h01("root", x) < 0.12:
                vline(c, x, 25, 28, "wood.1")

    def ridge(self, c: Canvas) -> None:
        fill(c, 0, 0, S - 1, 5, CLEAR)
        for x in range(S):  # the rounded top of the turf, with tufts against the sky
            c.set(x, 6, "bld_moss.1")
            c.set(x, 7, "bld_moss.4")
            c.set(x, 8, "bld_moss.4" if h01("ridge", x // 3) < 0.5 else "bld_moss.3")
            if h01("tuft", x) < 0.3:
                c.set(x, 5, "bld_moss.3")
                if h01("tuft2", x) < 0.4:
                    c.set(x, 4, "bld_moss.4")

    def chimney(self) -> Canvas:
        c = super().chimney()
        for x in range(9, 23):  # moss grows on the cap
            if h01("chim-moss", x // 2) < 0.5:
                c.set(x, 1, "bld_moss.3")
        return c

    def inner_texture(self, c: Canvas, part: str) -> None:
        self.wall_texture(c, "inner")
        darken(c, 0, 0, S - 1, S - 1, 1)

    def inner_base(self, col: str) -> Canvas:
        c = blank()
        self.inner_texture(c, "base")
        masonry(c, "rock", "troll-inner-base", [8, 8], (8, 14), y0=16, tones=(2,), hi=3, lo=1, mortar=1, rounded=True)
        self.inner_side(c, col)
        return c


# ==================================================================== goblin

class Goblin(Style):
    """Las Siete: boards painted teal and ochre, striped market awnings and
    tarps for roofs, brass locks everywhere (it is a city of merchants)."""
    name = "goblin"
    roles = dict(Style.roles, wall="bld_teal", trim="bld_ochre", stone="bld_ochre", roof="bld_cloth",
                 metal="bld_brass", inner="bld_teal", barge="bld_ochre")
    BOARDS = [6, 5, 7, 6, 8]

    def wall_texture(self, c: Canvas, row: str) -> None:
        vertical_planks(c, self.BOARDS, lambda i: ("bld_teal", 2 if i == 2 else 3))
        if row == "mid":
            for y, tone in ((14, 4), (15, 3), (16, 3), (17, 1)):
                hline(c, 0, S - 1, y, f"bld_ochre.{tone}")
        if row == "top":
            hline(c, 0, S - 1, 4, "bld_ochre.4")
            fill(c, 0, 5, S - 1, 7, "bld_ochre.3")
            for x in range(S):  # a scalloped painted trim
                p = x % 8
                depth = (1, 2, 3, 3, 3, 3, 2, 1)[p]
                for y in range(8, 8 + depth):
                    c.set(x, y, "bld_ochre.3")
                c.set(x, 8 + depth, "bld_ochre.1")

    def plinth(self, c: Canvas) -> None:
        """A painted skirting board on the ground, no stone footing."""
        for y, tone in ((24, 4), (25, 3), (26, 3), (27, 3), (28, 3), (29, 2), (30, 1), (31, 1)):
            hline(c, 0, S - 1, y, f"bld_ochre.{tone}")
        for x in range(3, S, 8):
            c.set(x, 26, "bld_ochre.1")

    def wall_edge(self, c: Canvas, side: str, row: str) -> None:
        cols = ["bld_ochre.1", "bld_ochre.4", "bld_ochre.3", "bld_ochre.1"] if side == "left" else \
               ["bld_ochre.1", "bld_ochre.3", "bld_ochre.2", "bld_ochre.0"]
        for i, name in enumerate(cols):
            vline(c, i if side == "left" else S - 4 + i, 0, S - 1, name)
        x = 2 if side == "left" else S - 3
        for y in (6, 22):
            c.set(x, y, "bld_ochre.0")

    def draw_door(self, c: Canvas, open_: bool) -> None:
        """A red door split in two (a merchant's half door), brass lock and studs."""
        fill(c, 7, 1, 24, 31, "bld_ochre.1")
        fill(c, 8, 2, 23, 31, "bld_ochre.3")
        hline(c, 8, 23, 2, "bld_ochre.4")
        hole = {(x, y) for x in range(10, 22) for y in range(4, S)}
        if open_:
            self.open_doorway(c, hole, "bld_ochre.2")
        else:
            for x, y in hole:
                p = (x - 10) % 4
                c.set(x, y, ("bld_cloth.4", "bld_cloth.3", "bld_cloth.3", "bld_cloth.1")[p])
            hline(c, 10, 21, 16, "bld_cloth.1")
            hline(c, 9, 22, 17, "bld_ochre.4")
            for x in (11, 14, 17, 20):
                for y in (7, 25):
                    c.set(x, y, "bld_ochre.4")
            for x, y in hole:
                if c.get(x, y) == "bld_cloth.2":
                    c.set(x, y, "bld_cloth.3")
            fill(c, 18, 19, 20, 22, "bld_ochre.4")
            c.set(19, 21, "bld_cloth.1")

    def awning(self, c: Canvas, y0: int, y1: int) -> None:
        """Striped cloth with a scalloped edge."""
        for x in range(S):
            name = "bld_cloth.3" if (x // 4) % 2 == 0 else "bld_canvas.4"
            for y in range(y0, y1 + 1):
                c.set(x, y, "bld_cloth.4" if y == y0 and name == "bld_cloth.3" else name)
            p = x % 8
            for y in range(y1 + 1, y1 + 1 + (1, 2, 2, 3, 3, 2, 2, 1)[p]):
                c.set(x, y, name)
            c.set(x, y1 + 1 + (1, 2, 2, 3, 3, 2, 2, 1)[p], "bld_cloth.1")

    def draw_window(self, c: Canvas, kind: str) -> None:
        if kind == "a":  # a shop window under a striped awning, with a counter
            fill(c, 6, 11, 25, 22, "bld_ochre.1")
            fill(c, 8, 12, 23, 21, "bld_teal.0")
            for y in range(9, 11):
                for x in range(S):
                    if c.get(x, y) in ("bld_teal.3", "bld_teal.4"):
                        c.set(x, y, "bld_teal.2")
            self.awning(c, 2, 6)
            fill(c, 5, 22, 26, 23, "bld_ochre.4")
            hline(c, 5, 26, 24, "bld_ochre.1")
        else:  # painted shutters closed, with diamond peepholes
            fill(c, 8, 5, 23, 24, "bld_ochre.1")
            for x0 in (9, 16):
                fill(c, x0, 6, x0 + 6, 23, "bld_ochre.3")
                vline(c, x0, 6, 23, "bld_ochre.4")
                hline(c, x0, x0 + 6, 6, "bld_ochre.4")
                c.line([(x0 + 1, 21), (x0 + 5, 8)], "bld_ochre.1")
                c.stamp(x0 + 2, 11, [".a.", "aaa", ".a."], {"a": "bld_gloom.0"})
            vline(c, 15, 6, 23, "bld_ochre.0")
            fill(c, 7, 24, 24, 25, "bld_ochre.4")
            hline(c, 7, 24, 26, "bld_ochre.1")

    @staticmethod
    def tarp(x: int, y: int) -> str:
        """Stripes 8 px wide that sag between the poles under them."""
        stripe = (x // 8) % 2
        ramp = "bld_cloth" if stripe == 0 else "bld_canvas"
        p = x % 8
        sag = round(1.6 * math.sin(math.pi * (p + 0.5) / 8))
        v = (y - sag) % 16
        tone = 4 if v == 0 else 1 if v == 15 else 2 if v >= 12 else 3
        if p == 0 and tone == 3:
            tone = 4 if stripe else 2
        return f"{ramp}.{tone}"

    def roof_texture(self, c: Canvas, row: str) -> None:
        for y in range(S):
            for x in range(S):
                c.set(x, y, self.tarp(x, y))

    def eave(self, c: Canvas) -> None:
        log_rows(c, 21, ramp="bld_ochre", rows=(4, 3, 1))
        fill(c, 0, 24, S - 1, S - 1, "bld_cloth.0")
        self.awning(c, 24, 27)

    def ridge(self, c: Canvas) -> None:
        fill(c, 0, 0, S - 1, 5, CLEAR)
        log_rows(c, 6, ramp="bld_ochre", rows=(4, 3, 2, 1))
        for x0 in (7, 23):
            lashing(c, x0, 5, 6, "bld_canvas")

    def roof_edge(self, c: Canvas, side: str, row: str) -> None:
        cols = ["bld_ochre.1", "bld_ochre.4", "bld_ochre.3"] if side == "left" else ["bld_ochre.1", "bld_ochre.3", "bld_ochre.3"]
        for i, name in enumerate(cols):
            x = i if side == "left" else S - 1 - i
            for y in range(6 if row == "ridge" else 0, S):
                c.set(x, y, name)
        if row == "ridge":  # a pennant on a stick at each end
            x = 2 if side == "left" else S - 3
            vline(c, x, 0, 5, "bld_ochre.1")
            flag = ["aaaa", "abb.", "ab..", "a..."] if side == "left" else ["aaaa", ".bba", "..ba", "...a"]
            c.stamp(x + 1 if side == "left" else x - 4, 0, flag, {"a": "bld_cloth.4", "b": "bld_cloth.3"})
        if row == "eave":
            x = 0 if side == "left" else S - 1
            for y in range(24, S):
                c.set(x, y, CLEAR if y > 28 else c.get(x, y))

    gable_roof_row = "slope"
    barge_dark = 1

    def gable_wall(self) -> Canvas:
        """The gable is boarded in ochre, so the teal walls stay below."""
        c = blank()
        vertical_planks(c, self.BOARDS, lambda i: ("bld_ochre", 3))
        return c

    def gable_ornament(self, c: Canvas, part: str) -> None:
        if part == "mid":  # a painted diamond, the sign of the merchant houses
            c.stamp(12, 15, ["...aa...", "..abba..", ".abbbba.", "abbbbbba", ".abbbba.", "..abba..", "...aa..."],
                    {"a": "bld_cloth.1", "b": "bld_cloth.3"})

    def chimney(self) -> Canvas:
        """A crooked iron stovepipe with a hat."""
        c = blank()
        for y in range(8, S):
            for x in range(20, 23):
                c.set(x, y, "shadow")
        for y in range(6, S):
            lean = 1 if y < 18 else 0
            for i, tone in enumerate((1, 4, 3, 2, 2, 1)):
                c.set(12 + i + lean, y, f"iron.{tone}")
        for y in (14, 24):
            hline(c, 12, 18, y, "bld_brass.3"); hline(c, 12, 18, y + 1, "bld_brass.1")
        c.stamp(9, 1, ["...aaaa...", "..abbbba..", ".abbbbbba.", "accccccccb", ".dddddddd."],
                {"a": "iron.3", "b": "iron.2", "c": "iron.1", "d": "iron.0"})
        return c

    def detail_beam(self) -> Canvas:
        """A painted pole with a string of bunting."""
        c = blank()
        log_rows(c, 3, ramp="bld_ochre", rows=(4, 3, 1))
        colors = ["bld_cloth", "bld_canvas", "bld_teal"]
        for i in range(4):
            x0 = i * 8
            ramp = colors[i % 3]
            for dy in range(7):
                for dx in range(dy // 2, 7 - dy // 2):
                    c.set(x0 + dx, 6 + dy, f"{ramp}.{4 if dy == 0 else 3 if dx < 4 else 2}")
        return c

    def detail_torch(self) -> Canvas:
        """A red paper lantern hanging from a bracket."""
        c = blank()
        c.line([(4, 3), (16, 3)], "bld_ochre.3")
        vline(c, 4, 1, 6, "bld_ochre.1")
        vline(c, 15, 4, 6, "bld_ochre.1")
        body = {(x, y) for y in range(7, 20) for x in range(10, 22)
                if ((x - 15.5) / 6) ** 2 + ((y - 13) / 6.5) ** 2 <= 1}
        for x, y in body:
            c.set(x, y, "bld_cloth.5" if (x - 13) ** 2 + (y - 11) ** 2 < 6 else "bld_cloth.4" if x < 17 else "bld_cloth.3")
        for x, y in body:
            if y in (10, 16):
                c.set(x, y, "bld_cloth.2")
        outline_shape(c, body, "bld_cloth.1")
        hline(c, 13, 18, 6, "bld_ochre.1"); hline(c, 13, 18, 20, "bld_ochre.1")
        vline(c, 15, 21, 23, "bld_cloth.3")
        return c

    def detail_crack(self) -> Canvas:
        """Paint peeling off the boards."""
        c = blank()
        for x0, y0, w, h in ((5, 4, 7, 5), (18, 14, 6, 8), (8, 22, 5, 4)):
            for y in range(y0, y0 + h):
                for x in range(x0, x0 + w):
                    if ((x - x0 - w / 2) / (w / 2)) ** 2 + ((y - y0 - h / 2) / (h / 2)) ** 2 <= 1:
                        c.set(x, y, "wood.3" if y < y0 + h / 2 else "wood.2")
            hline(c, x0 + 1, x0 + w - 2, y0 + h, "bld_teal.4")
        return c

    def inner_texture(self, c: Canvas, part: str) -> None:
        vertical_planks(c, self.BOARDS, lambda i: ("bld_teal", 2))


# ==================================================================== undead

class Undead(Style):
    """Último Puerto: walls of clinker planks from wrecked ships, ribs for posts,
    roofs made of overturned hulls covered with torn sails, portholes, and a
    pale green light inside."""
    name = "undead"
    roles = dict(Style.roles, wall="bld_shipwood", trim="bld_shipwood", stone="bld_shipwood", roof="wood",
                 metal="iron", leaf="bld_moss", inner="bld_shipwood", barge="bld_shipwood")

    @staticmethod
    def clinker(c: Canvas, ramp: str, salt: str, top: int = 4, rows=range(4)) -> None:
        """Overlapping planks: a shadow line under each plank above, a lit edge,
        butt joints with two nails, some planks darker with age."""
        for k in rows:
            y0 = k * 8
            joints = [int(h01(salt, "joint", k, j) * 30) + 1 for j in range(2)]
            for x in range(S):
                seg = sum(1 for j in joints if x >= j)
                dark = h01(salt, "dark", k, seg) < 0.35
                base = 2 if dark else 3
                for dy, tone in enumerate((1, top, base, base, base, base, base - 1, base - 1)):
                    c.set(x, y0 + dy, f"{ramp}.{tone}")
            for j in joints:
                vline(c, j, y0 + 1, y0 + 7, f"{ramp}.1")
                c.set(j + 1, y0 + 2, "iron.1"); c.set(j + 1, y0 + 5, "iron.1")

    def wall_texture(self, c: Canvas, row: str) -> None:
        self.clinker(c, "bld_shipwood", f"wall-{row}")
        for y in range(S):  # a ship's rib as a post
            for x, tone in zip(range(4), (1, 4, 2, 0)):
                c.set(x, y, f"bld_shipwood.{tone}")
        for y in (4, 20):
            c.set(2, y, "bld_shipwood.4")

    def plinth(self, c: Canvas) -> None:
        """Planks black with tar at the foot, and barnacles."""
        for y in range(25, S):
            for x in range(S):
                if c.get(x, y).startswith("bld_shipwood"):
                    c.set(x, y, "bld_shipwood.1" if c.get(x, y) != "bld_shipwood.0" else "bld_shipwood.0")
        hline(c, 0, S - 1, 25, "bld_shipwood.2")
        hline(c, 0, S - 1, S - 1, "bld_shipwood.0")
        for x, y in ((6, 28), (7, 27), (15, 29), (22, 27), (23, 28), (28, 29)):
            c.set(x, y, "bld_bone.3")

    def wall_edge(self, c: Canvas, side: str, row: str) -> None:
        """A piece of mast as the corner post, with iron hoops."""
        shades = [1, 4, 5, 3, 2, 1] if side == "left" else [3, 4, 3, 2, 1, 0]
        x0 = 0 if side == "left" else S - 6
        for i, sh in enumerate(shades):
            vline(c, x0 + i, 0, S - 1, f"bld_shipwood.{sh}")
        for y in (8, 24):
            hline(c, x0, x0 + 5, y, "iron.3")
            hline(c, x0, x0 + 5, y + 1, "iron.1")

    def draw_door(self, c: Canvas, open_: bool) -> None:
        """A ship's hatch for a door: tarred planks, iron bands, a porthole."""
        hole = arch_mask(9, 22, 2, 31)
        paint_mask(c, arch_mask(6, 25, 0, 31), "bld_shipwood.0")
        for x, y in arch_mask(7, 24, 1, 31) - hole:
            c.set(x, y, "bld_shipwood.4" if x < 16 else "bld_shipwood.2")
        if open_:
            self.open_doorway(c, hole, "bld_shipwood.2")
        else:
            for x, y in hole:
                p = (x - 9) % 5
                c.set(x, y, ("bld_shipwood.3", "bld_shipwood.2", "bld_shipwood.2", "bld_shipwood.2", "bld_shipwood.0")[p])
            for y in (16, 26):
                hline(c, 9, 22, y, "iron.3"); hline(c, 9, 22, y + 1, "iron.1")
            ring, glass = circle_mask(15.5, 9, 4), circle_mask(15.5, 9, 2.5)
            for x, y in ring - glass:
                c.set(x, y, "iron.3" if (x - 15.5) + (y - 9) < 0 else "iron.1")
            for x, y in glass:
                c.set(x, y, "bld_ghost.3" if (x - 15.5) + (y - 9) < 0 else "bld_ghost.2")

    def draw_window(self, c: Canvas, kind: str) -> None:
        if kind == "a":  # a porthole with a cracked glass and a green glow
            lens(c, 15.5, 14, 8, "iron", "bld_ghost", 2)
            c.line([(13, 10), (16, 14), (15, 18)], "bld_ghost.1")
            for a in range(0, 8, 2):
                c.set(round(15.5 + 7 * math.cos(a * math.pi / 4)), round(14 + 7 * math.sin(a * math.pi / 4)), "iron.4")
        else:  # boarded up: two planks nailed across, a torn sail behind
            fill(c, 8, 5, 23, 23, "bld_shipwood.0")
            fill(c, 9, 6, 22, 22, "bld_gloom.0")
            for x in range(9, 23):
                drop = 10 + int(h01("sail-rag", x) * 7)
                for y in range(6, drop):
                    c.set(x, y, "bld_sail.2" if (x % 4) == 3 else "bld_sail.3")
            for (a, b) in (((7, 9), (24, 18)), ((7, 19), (24, 11))):
                for t, tone in enumerate((4, 3, 3, 1)):
                    c.line([(a[0], a[1] + t), (b[0], b[1] + t)], f"bld_shipwood.{tone}")
            for x, y in ((9, 11), (22, 20), (9, 21), (22, 13)):
                c.set(x, y, "iron.1")
            fill(c, 7, 24, 24, 25, "bld_shipwood.4")
            hline(c, 7, 24, 26, "bld_shipwood.1")

    def roof_texture(self, c: Canvas, row: str) -> None:
        """An overturned hull: tarred planks, a torn sail thrown over part of it."""
        self.clinker(c, "wood", f"roof-{row}", top=3)
        darken(c, 0, 0, S - 1, S - 1, 1)

    def eave(self, c: Canvas) -> None:
        fill(c, 0, 22, S - 1, S - 1, "bld_gloom.1")
        hline(c, 0, S - 1, 22, "bld_sail.1")
        for x in range(S):  # strips of torn sail hanging over the eave
            length = 3 + int(h01("strip", x // 2) * 6)
            for y in range(23, min(S, 23 + length)):
                c.set(x, y, "bld_sail.3" if x % 2 == 0 else "bld_sail.2")
        hline(c, 0, S - 1, 23, "bld_sail.4")

    def ridge(self, c: Canvas) -> None:
        """The keel of the hull, upside down along the top."""
        fill(c, 0, 0, S - 1, 4, CLEAR)
        for y, tone in ((5, 0), (6, 3), (7, 2), (8, 2), (9, 1), (10, 0)):
            hline(c, 0, S - 1, y, f"wood.{tone}")
        for x in range(4, S, 9):
            c.set(x, 7, "iron.3")

    def roof_edge(self, c: Canvas, side: str, row: str) -> None:
        cols = ["wood.0", "wood.3", "wood.2"] if side == "left" else ["wood.0", "wood.1", "wood.2"]
        for i, name in enumerate(cols):
            x = i if side == "left" else S - 1 - i
            for y in range(5 if row == "ridge" else 0, S if row != "eave" else 22):
                c.set(x, y, name)
        if row == "ridge":  # stern and prow posts curving up at the ends of the keel
            d = 1 if side == "left" else -1
            x0 = 0 if side == "left" else S - 1
            pts = [(x0 + d * 6, 10), (x0 + d * 4, 6), (x0 + d * 3, 3), (x0 + d * 4, 0)]
            for t, tone in enumerate((1, 3, 2)):
                c.line([(x + d * t, y) for x, y in pts], f"wood.{tone}")

    gable_roof_row = "slope"

    def gable_ornament(self, c: Canvas, part: str) -> None:
        if part == "mid":  # a ship's lantern with the pale light
            c.stamp(12, 14, ["..bbbb..", ".bbbbbb.", ".bcddcb.", ".bcddcb.", ".bccccb.", ".bbbbbb.", "..bbbb.."],
                    {"b": "iron.1", "c": "bld_ghost.3", "d": "bld_ghost.4"})

    def chimney(self) -> Canvas:
        """An iron stove pipe from a ship's galley, bent, with a cowl."""
        c = blank()
        for y in range(9, S):
            for x in range(19, 22):
                c.set(x, y, "shadow")
        for y in range(8, S):
            for i, tone in enumerate((1, 4, 3, 2, 1)):
                c.set(13 + i, y, f"iron.{tone}")
        for y in (16, 26):
            hline(c, 13, 17, y, "iron.0")
        c.stamp(11, 1, ["aaaaaa..", "abbbbba.", "abccccba", ".bccccb.", "..dddd..", "..bccb..", "..bccb.."],
                {"a": "iron.4", "b": "iron.2", "c": "iron.1", "d": "iron.0"})
        return c

    def detail_beam(self) -> Canvas:
        """A broken oar fixed across the wall with rope."""
        c = blank()
        for y, tone in ((11, 4), (12, 3), (13, 2), (14, 1)):
            hline(c, 0, 23, y, f"wood.{tone}")
        c.stamp(22, 8, ["aaaa.....", "abbbaaa..", "abbbbbbaa", "abbbbbbba", "abbbbbbaa", "abbbaaa..", "aaaa....."],
                {"a": "wood.1", "b": "wood.3"})
        hline(c, 0, 23, 15, "shadow")
        for x0 in (5, 17):
            lashing(c, x0, 10, 6, "bld_sail")
        return c

    def detail_vine(self) -> Canvas:
        """Seaweed drying, hung from a nail."""
        c = blank()
        for x0, length in ((7, 22), (11, 27), (15, 18), (20, 25), (24, 16)):
            for y in range(3, 3 + length):
                sway = round(1.2 * math.sin(y * 0.45 + x0))
                c.set(x0 + sway, y, "bld_moss.2")
                c.set(x0 + sway + 1, y, "bld_moss.3" if y % 5 else "bld_moss.4")
        hline(c, 6, 26, 2, "bld_sail.2")
        c.set(16, 1, "iron.3")
        return c

    def detail_crack(self) -> Canvas:
        """A plank stove in: a dark hole with splinters."""
        c = blank()
        hole = {(x, y) for y in range(9, 21) for x in range(9, 24)
                if ((x - 16) / 7) ** 2 + ((y - 15) / 5) ** 2 <= 1 - 0.25 * h01("hole", x, y)}
        paint_mask(c, hole, "bld_gloom.0")
        outline_shape(c, hole, "bld_shipwood.1")
        for x, y in ((10, 12), (12, 10), (20, 19), (22, 17), (15, 20)):
            c.set(x, y, "bld_shipwood.4")
        return c

    def detail_torch(self) -> Canvas:
        """A ship's lantern burning with the pale light of the Veil."""
        c = blank()
        c.line([(6, 3), (16, 3)], "iron.3")
        vline(c, 6, 1, 6, "iron.1")
        vline(c, 15, 4, 6, "iron.2")
        c.stamp(11, 6, ["..aaaa...", ".abbbba..", "abcddcba.", "abcddcba.", "abcccba..", ".abbbba..", "..aaaa..."],
                {"a": "iron.3", "b": "iron.1", "c": "bld_ghost.3", "d": "bld_ghost.4"})
        hline(c, 12, 18, 14, "shadow")
        return c

    def inner_texture(self, c: Canvas, part: str) -> None:
        self.clinker(c, "bld_shipwood", "inner", top=3)
        darken(c, 0, 0, S - 1, S - 1, 1)


VEIL = [Orc(), Troll(), Goblin(), Undead()]
