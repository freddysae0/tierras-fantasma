"""Building styles of the Seal races (catalog 3.2): human (and its red-tile
roof, build.human@tile), dwarf, elf and gnome. See gen_build_style.py."""

from __future__ import annotations

from canvas import Canvas
from gen_build import CLEAR, S, blank, courses_down, fill, h01, hline, masonry, mirror, rng_for, vline
from gen_build_style import (Style, arch_mask, circle_mask, darken, lens, outline_shape, paint_mask, shift,
                             top_index, vertical_planks)


# ==================================================================== human

class Human(Style):
    name = "human"
    roles = dict(Style.roles, wall="bld_plaster", trim="wood", stone="rock", roof="bld_thatch", inner="bld_plaster")

    def wall_texture(self, c: Canvas, row: str) -> None:
        fill(c, 0, 0, S - 1, S - 1, "bld_plaster.4")
        rng = rng_for("human-plaster", row)
        if row != "base":  # a lighter patch of fresh whitewash, a darker stain low down
            c.blob(rng.randrange(10, 24), rng.randrange(5, 10), rng.uniform(3, 5), 1.5, "bld_plaster.5", rng, 0.15)
        c.blob(rng.randrange(8, 26), rng.randrange(22, 28), rng.uniform(3, 4.5), 1.2, "bld_plaster.3", rng, 0.15)
        rail = {"top": 3, "mid": 12, "base": 19}[row]
        fill(c, 0, rail, S - 1, rail + 3, "wood.2")
        hline(c, 0, S - 1, rail, "wood.3")
        hline(c, 0, S - 1, rail + 3, "wood.1")
        hline(c, 0, S - 1, rail + 4, "bld_plaster.3")
        for y in range(S):  # a post at every 32 px
            c.set(0, y, "wood.1"); c.set(1, y, "wood.3"); c.set(2, y, "wood.2"); c.set(3, y, "wood.1")
            if c.get(4, y) in ("bld_plaster.4", "bld_plaster.5"):
                c.set(4, y, "bld_plaster.3")
        for y in (rail + 1, rail + 2):  # pegs where rail meets post
            c.set(2, y, "wood.1")

    def wall_edge(self, c: Canvas, side: str, row: str) -> None:
        if side == "left":
            cols = ["wood.0", "wood.3", "wood.3", "wood.2", "wood.1"]
            for i, name in enumerate(cols):
                vline(c, i, 0, S - 1, name)
            brace = [(5, 31), (17, 17)]
        else:
            cols = ["wood.3", "wood.2", "wood.2", "wood.1", "wood.0"]
            for i, name in enumerate(cols):
                vline(c, S - 5 + i, 0, S - 1, name)
            brace = [(26, 31), (14, 17)]
        if row == "mid":
            (xa, ya), (xb, yb) = brace
            for t in range(3):
                c.line([(xa, ya - t), (xb, yb - t)], "wood.3" if t == 2 else "wood.2" if t == 1 else "wood.1")
            c.line([(xa, ya + 1), (xb, yb + 1)], "bld_plaster.3")

    def draw_door(self, c: Canvas, open_: bool) -> None:
        paint_mask(c, arch_mask(7, 24, 11, 63), "wood.1")
        paint_mask(c, arch_mask(8, 23, 12, 63), "wood.3")
        inner = arch_mask(9, 22, 14, 63)
        if open_:
            self.open_doorway(c, inner, "wood.2")
        else:
            self.door_leaf(c, inner, "wood", 4)
            for y in (25, 52):   # iron straps
                hline(c, 9, 22, y, "iron.3")
                hline(c, 9, 22, y + 1, "iron.1")
                for x in (11, 15, 19):
                    c.set(x, y, "iron.1")
            c.stamp(18, 39, [".a.", "a.a", ".a."], {"a": "iron.3"})
        fill(c, 6, 62, 25, 63, "rock.3")
        hline(c, 6, 25, 63, "rock.1")

    def draw_window(self, c: Canvas, kind: str) -> None:
        if kind == "a":  # small window with a cross and open shutters
            fill(c, 10, 7, 21, 21, "wood.1")
            fill(c, 11, 8, 20, 20, "bld_gloom.1")
            fill(c, 11, 15, 20, 20, "bld_gloom.2")
            fill(c, 11, 8, 20, 8, "wood.3")
            vline(c, 11, 8, 20, "wood.3")
            vline(c, 15, 8, 20, "wood.2"); vline(c, 16, 8, 20, "wood.1")
            hline(c, 11, 20, 14, "wood.2"); hline(c, 11, 20, 15, "wood.1")
            for x0 in (5, 22):  # shutters
                fill(c, x0, 7, x0 + 4, 21, "wood.3")
                for x in range(x0, x0 + 5):
                    if (x - x0) % 2 == 1:
                        vline(c, x, 7, 21, "wood.2")
                vline(c, x0 + 4 if x0 == 5 else x0, 7, 21, "wood.1")
                hline(c, x0, x0 + 4, 7, "wood.4")
                hline(c, x0, x0 + 4, 21, "wood.1")
                c.line([(x0, 18), (x0 + 4, 10)], "wood.1")
            fill(c, 9, 22, 22, 23, "wood.3")
            hline(c, 9, 22, 22, "wood.4")
            hline(c, 9, 22, 24, "wood.1")
        else:  # two pointed lights with a wooden lattice
            for x0 in (8, 17):
                hole = arch_mask(x0, x0 + 6, 5, 21, pointed=True)
                ring = arch_mask(x0 - 1, x0 + 7, 4, 22, pointed=True)
                paint_mask(c, ring, "wood.1")
                paint_mask(c, hole, "bld_gloom.1")
                for x, y in hole:
                    if y > 15:
                        c.set(x, y, "bld_gloom.2")
                    if x == x0 + 3 or y in (11, 16):
                        c.set(x, y, "wood.2")
            fill(c, 6, 23, 25, 24, "wood.3")
            hline(c, 6, 25, 23, "wood.4")
            hline(c, 6, 25, 25, "wood.1")

    # ---------------- thatch

    @staticmethod
    def lip_wave(k: int, x: int) -> int:
        """How far the lower edge of thatch course k sags at x: -1, 0 or 1.
        Two waves that repeat every 32 px, so the edge is never a straight line
        (a straight line reads as a plank)."""
        import math
        a = h01("wave-a", k) * 6.28
        b = h01("wave-b", k) * 6.28
        v = 0.9 * math.sin(2 * math.pi * x * 2 / S + a) + 0.7 * math.sin(2 * math.pi * x * 5 / S + b)
        return max(-1, min(1, round(v)))

    def thatch_course(self, c: Canvas, k: int, y0: int) -> None:
        k %= 4
        for x in range(S):
            lip = y0 + 6 + self.lip_wave(k, x)
            for y in range(max(0, y0 - 2), lip):
                c.set(x, y, "bld_thatch.3")
            c.set(x, lip, "bld_thatch.5" if h01("lip", k, x // 3) < 0.25 else "bld_thatch.4")
            c.set(x, lip + 1, "bld_thatch.1")        # shade on the course below
            if h01("shade", k, x // 2) < 0.55:
                c.set(x, lip + 2, "bld_thatch.2")
            v = h01("strand", k, x)                   # straw strands
            if v < 0.3:
                for y in range(lip - 3, lip):
                    c.set(x, y, "bld_thatch.2")
            elif v > 0.8:
                for y in range(lip - 5, lip - 2):
                    c.set(x, y, "bld_thatch.4")

    def roof_texture(self, c: Canvas, row: str) -> None:
        if row == "ridge":
            courses_down(c, self.thatch_course, rows=range(1, 4))
            return
        # course -1 is the last course of the piece above: its shade spills onto this one
        courses_down(c, self.thatch_course, rows=range(-1, 3) if row == "eave" else range(-1, 4))

    def eave(self, c: Canvas) -> None:
        for x in range(S):
            fill(c, x, 24, x, 26, "bld_thatch.3")
            c.set(x, 24, "bld_thatch.4" if h01("lip", x // 3) < 0.6 else "bld_thatch.5")
            c.set(x, 27, "bld_thatch.4")
            # the cut ends of the straw, facing us
            for y in (28, 29):
                c.set(x, y, "bld_thatch.3" if x % 2 == 0 else "bld_thatch.2")
            c.set(x, 30, "bld_thatch.1")
            c.set(x, 31, "bld_thatch.0")
        for x in range(S):
            if h01("eave-strand", x) < 0.3:
                vline(c, x, 25, 26, "bld_thatch.2")

    def ridge(self, c: Canvas) -> None:
        fill(c, 0, 0, S - 1, 4, CLEAR)
        hline(c, 0, S - 1, 5, "bld_thatch.0")
        fill(c, 0, 6, S - 1, 7, "bld_thatch.4")
        fill(c, 0, 8, S - 1, 10, "bld_thatch.3")
        hline(c, 0, S - 1, 11, "bld_thatch.2")
        hline(c, 0, S - 1, 12, "bld_thatch.1")
        for x in range(S):  # the hazel rods (liggers) that pin the ridge, in a zigzag
            for y in range(6, 11):
                if (x - (y - 6)) % 8 == 0 or (x + (y - 6)) % 8 == 4:
                    c.set(x, y, "wood.2")
        hline(c, 0, S - 1, 6, "bld_thatch.5")

    def round_corners(self, c: Canvas, side: str, row: str) -> None:
        x, d = (0, 1) if side == "left" else (S - 1, -1)
        if row == "eave":
            c.set(x, S - 1, CLEAR); c.set(x, S - 2, "bld_thatch.0"); c.set(x + d, S - 1, "bld_thatch.0")
        if row == "ridge":
            c.set(x, 5, CLEAR); c.set(x + d, 5, "bld_thatch.0"); c.set(x, 6, "bld_thatch.0")

    def gable_ornament(self, c: Canvas, part: str) -> None:
        if part == "mid":  # king post under the apex and a small vent
            for y in range(4, S):
                if c.get(15, y).startswith("bld_plaster"):
                    c.set(15, y, "wood.3"); c.set(16, y, "wood.2"); c.set(17, y, "wood.1")
            fill(c, 12, 14, 20, 17, "wood.2")
            hline(c, 12, 20, 14, "wood.3")
            hline(c, 12, 20, 17, "wood.1")

    def detail_beam(self) -> Canvas:
        """A diagonal brace of the timber frame."""
        c = blank()
        for t in range(4):
            c.line([(3, 30 - t), (28, 5 - t)], ["wood.1", "wood.2", "wood.2", "wood.3"][t])
        c.line([(4, 31), (29, 6)], "bld_plaster.3")
        return c

    def detail_crack(self) -> Canvas:
        """Daub fallen off: the wattle (woven sticks) shows through, and a crack."""
        c = super().detail_crack()
        for y in range(7, 15):
            for x in range(15, 26):
                d = ((x - 20) / 5.5) ** 2 + ((y - 10.5) / 4) ** 2
                if d <= 1:
                    c.set(x, y, "wood.2" if (y + (x // 4)) % 2 else "wood.1")
                elif d <= 1.35:
                    c.set(x, y, "bld_plaster.3" if y < 11 else "bld_plaster.5")
        return c

    def inner_texture(self, c: Canvas, part: str) -> None:
        fill(c, 0, 0, S - 1, S - 1, "bld_plaster.3")
        for y in range(S):  # posts, cooler and flatter than outside
            for x in (14, 15, 16):
                c.set(x, y, "wood.1" if x != 15 else "wood.2")
            c.set(17, y, "bld_plaster.2")

    def extra_roofs(self) -> dict[str, Canvas]:
        """build.human@tile: the 9 roof pieces in red clay tiles (Puerto Borondón)."""
        tiled = HumanTile()
        out = {}
        for row in ("eave", "slope", "ridge"):
            for col in ("left", "mid", "right"):
                out[f"tile@roof_{row}_{col}"] = tiled.roof(col, row)
        return out


class HumanTile(Human):
    """Barrel tiles of red clay, in columns 8 px wide, rounded and lit on the left."""
    roles = dict(Human.roles, roof="bld_terracotta")
    PROFILE = [1, 3, 4, 5, 4, 3, 2, 1]

    def tile_course(self, c: Canvas, k: int, y0: int) -> None:
        k %= 4
        for col in range(S // 8):
            dark = 1 if h01("tile", k, col) < 0.25 else 0
            for dx in range(8):
                x = col * 8 + dx
                base = self.PROFILE[dx] - dark
                for dy in range(9):
                    y = y0 + dy
                    if y >= S:
                        break
                    if dy == 0:
                        name = "bld_terracotta.0" if dx in (0, 7) else "bld_terracotta.1"
                    elif dy == 8:
                        if dx in (0, 7):
                            continue
                        name = "bld_terracotta.1"
                    else:
                        i = base + (1 if dy == 7 and 1 <= dx <= 5 else 0)
                        name = f"bld_terracotta.{max(1, min(5, i))}"
                    c.set(x, y, name)

    def roof_texture(self, c: Canvas, row: str) -> None:
        rows = {"ridge": range(1, 4), "eave": range(-1, 3), "slope": range(-1, 4)}[row]
        courses_down(c, self.tile_course, rows=rows)

    def eave(self, c: Canvas) -> None:
        for col in range(S // 8):
            for dx in range(8):
                x = col * 8 + dx
                base = self.PROFILE[dx]
                for y in range(24, 29):
                    c.set(x, y, f"bld_terracotta.{max(1, min(5, base + (1 if y == 28 and 1 <= dx <= 5 else 0)))}")
                c.set(x, 24, "bld_terracotta.1" if dx in (0, 7) else c.get(x, 24))
            # round tile ends, seen from the front: dark mouths
            fill(c, col * 8 + 2, 29, col * 8 + 5, 30, "bld_terracotta.0")
            for x in (col * 8, col * 8 + 1, col * 8 + 6, col * 8 + 7):
                fill(c, x, 29, x, 30, "bld_terracotta.2")
        hline(c, 0, S - 1, 31, "bld_terracotta.0")

    def ridge(self, c: Canvas) -> None:
        fill(c, 0, 0, S - 1, 3, CLEAR)
        hline(c, 0, S - 1, 4, "bld_terracotta.0")
        for x in range(S):  # ridge tiles laid along the top, 16 px each
            p = x % 16
            fill(c, x, 5, x, 11, "bld_terracotta.3")
            c.set(x, 5, "bld_terracotta.4")
            c.set(x, 6, "bld_terracotta.5" if p < 13 else "bld_terracotta.4")
            c.set(x, 10, "bld_terracotta.2")
            c.set(x, 11, "bld_terracotta.1")
            if p == 15:
                vline(c, x, 5, 11, "bld_terracotta.1")
        hline(c, 0, S - 1, 12, "bld_terracotta.0")

    def round_corners(self, c: Canvas, side: str, row: str) -> None:
        Style.round_corners(self, c, side, row)



def wrap_set(c: Canvas, x: int, y: int, name: str) -> None:
    """Set a pixel with x taken modulo 32 (textures that repeat across)."""
    c.set(x % S, y, name)


def course_cells(salt: str, k: int, low: int, high: int) -> list[tuple[int, int, int]]:
    """Split a 32 px course into cells of random width (low..high), starting at
    a random offset: [(cell, position in cell, cell width)] for x = 0..31.
    Every course is different, but each repeats every 32 px."""
    rng = rng_for(salt, "widths", k)
    widths = []
    while sum(widths) < S:
        w = rng.randint(low, high)
        if S - sum(widths) - w < low:
            w = S - sum(widths)
        widths.append(w)
    cells = []
    for i, w in enumerate(widths):
        cells += [(i, p, w) for p in range(w)]
    off = rng.randrange(S)
    return [cells[(x + off) % S] for x in range(S)]


def cell_kind(salt: str, k: int, cell: int) -> str:
    """What a slate or a leaf looks like: mostly normal, a few lighter or
    darker, now and then one slipped down or missing (the roof is old)."""
    v = h01(salt, "kind", k, cell)
    return ("missing" if v < 0.04 else "slipped" if v < 0.10 else "dark" if v < 0.20 else
            "light" if v < 0.32 else "pale" if v < 0.62 else "normal")


# ==================================================================== dwarf

RUNES = [  # carved signs, 5 x 5, freely after the futhark
    ["x..x.", "x.x..", "xx...", "x.x..", "x..x."],
    ["..x..", ".xxx.", "x.x.x", "..x..", "..x.."],
    ["xxx..", "x..x.", "xxx..", "x.x..", "x..x."],
    ["x.x.x", ".xxx.", "..x..", "..x..", "..x.."],
]


class Dwarf(Style):
    """Hondaveta: granite blocks cut square, friezes of carved runes (some
    inlaid with gold), slate roof with a stone cornice, iron-bound doors."""
    name = "dwarf"
    roles = dict(Style.roles, wall="bld_granite", trim="wood", stone="bld_granite", roof="bld_slate",
                 inner="bld_granite", barge="bld_granite")

    def wall_texture(self, c: Canvas, row: str) -> None:
        masonry(c, "bld_granite", "dwarf-wall", [8, 8, 8, 8], (9, 16), tones=(2, 3, 3), hi=4, lo=1, mortar=0,
                chips=0.35)
        if row == "top":
            self.rune_band(c, 5)

    def rune_band(self, c: Canvas, y0: int, gold: bool = True) -> None:
        fill(c, 0, y0, S - 1, y0 + 8, "bld_granite.3")
        hline(c, 0, S - 1, y0, "bld_granite.4")
        hline(c, 0, S - 1, y0 + 8, "bld_granite.1")
        hline(c, 0, S - 1, y0 + 9, "bld_granite.0")
        for i, glyph in enumerate(RUNES):
            x0 = i * 8 + 2
            inlay = gold and i == 1
            for dy, line in enumerate(glyph):
                for dx, ch in enumerate(line):
                    if ch != "x":
                        continue
                    c.set(x0 + dx, y0 + 2 + dy, "bld_rune.2" if inlay else "bld_granite.1")
                    if dy == 4 or glyph[dy + 1][dx] != "x":   # the lit lower lip of the cut
                        if c.get(x0 + dx, y0 + 3 + dy) == "bld_granite.3":
                            c.set(x0 + dx, y0 + 3 + dy, "bld_rune.1" if inlay else "bld_granite.4")

    def plinth(self, c: Canvas) -> None:
        masonry(c, "bld_granite", "dwarf-plinth", [9], (16, 16), y0=23, tones=(2, 3), hi=4, lo=1, mortar=0,
                regular=True)
        hline(c, 0, S - 1, 22, "bld_granite.0")
        hline(c, 0, S - 1, S - 1, "bld_granite.0")

    def wall_edge(self, c: Canvas, side: str, row: str) -> None:
        """A pilaster of tall blocks, alternately wide and narrow (quoins)."""
        for k in range(2):
            w = 7 if k % 2 == 0 else 5
            x0 = 0 if side == "left" else S - w
            y0 = k * 16
            fill(c, x0, y0, x0 + w - 1, y0 + 15, "bld_granite.3")
            hline(c, x0, x0 + w - 1, y0, "bld_granite.4")
            hline(c, x0, x0 + w - 1, y0 + 14, "bld_granite.2")
            hline(c, x0, x0 + w - 1, y0 + 15, "bld_granite.0")
            if side == "left":
                vline(c, x0 + 1, y0, y0 + 14, "bld_granite.4")
                vline(c, x0 + w - 1, y0, y0 + 15, "bld_granite.0")
                vline(c, x0, y0, y0 + 15, "bld_granite.1")
            else:
                vline(c, x0, y0, y0 + 14, "bld_granite.4")
                vline(c, x0 - 1, y0, y0 + 15, "bld_granite.0")
                vline(c, x0 + w - 1, y0, y0 + 15, "bld_granite.0")
                vline(c, x0 + w - 2, y0 + 1, y0 + 14, "bld_granite.2")

    def draw_door(self, c: Canvas, open_: bool) -> None:
        """A deep portal: stepped stone frame with a chamfered top, a rune on the lintel."""
        def chamfer(x0, x1, y0, cut):
            return {(x, y) for y in range(y0, 2 * S) for x in range(x0, x1 + 1)
                    if not (y - y0 < cut and (x - x0 < cut - (y - y0) or x1 - x < cut - (y - y0)))}
        outer, ring, hole = chamfer(5, 26, 9, 6), chamfer(7, 24, 11, 5), chamfer(9, 22, 13, 4)
        paint_mask(c, outer, "bld_granite.0")
        for x, y in ring - hole:
            c.set(x, y, "bld_granite.4" if x < 12 else "bld_granite.3" if x < 20 else "bld_granite.2")
        fill(c, 9, 1, 22, 7, "bld_granite.3")   # the lintel block with its rune
        hline(c, 9, 22, 1, "bld_granite.4"); hline(c, 9, 22, 7, "bld_granite.0")
        vline(c, 9, 1, 7, "bld_granite.4"); vline(c, 22, 1, 7, "bld_granite.0")
        for dy, line in enumerate(RUNES[1]):
            for dx, ch in enumerate(line):
                if ch == "x":
                    c.set(13 + dx, 2 + dy, "bld_rune.2")
        if open_:
            self.open_doorway(c, hole, "bld_granite.2")
        else:
            for x, y in hole:
                p = (x - 9) % 5
                c.set(x, y, "wood.1" if p == 4 else "wood.3" if p == 0 else "wood.2")
            for y in (21, 38, 55):
                hline(c, 9, 22, y, "iron.3")
                hline(c, 9, 22, y + 1, "iron.1")
                for x in (10, 14, 18, 21):
                    c.set(x, y, "iron.1")
            c.stamp(19, 44, ["aa", "a.", "aa"], {"a": "iron.3"})
        fill(c, 4, 62, 27, 63, "bld_granite.3")
        hline(c, 4, 27, 62, "bld_granite.4")
        hline(c, 4, 27, 63, "bld_granite.0")

    def draw_window(self, c: Canvas, kind: str) -> None:
        if kind == "a":  # a narrow window in a block surround, with a bar
            fill(c, 9, 2, 22, 25, "bld_granite.0")
            fill(c, 10, 3, 21, 24, "bld_granite.3")
            hline(c, 10, 21, 3, "bld_granite.4"); vline(c, 10, 3, 24, "bld_granite.4")
            hline(c, 10, 21, 24, "bld_granite.1"); vline(c, 21, 4, 24, "bld_granite.1")
            hole = {(x, y) for x in range(13, 19) for y in range(6, 22) if not (y == 6 and x in (13, 18))}
            for x, y in hole:
                c.set(x, y, "bld_gloom.1" if y > 15 else "bld_gloom.0")
            vline(c, 13, 7, 21, "bld_granite.1")
            vline(c, 15, 6, 21, "iron.3"); vline(c, 16, 6, 21, "iron.1")
            fill(c, 8, 22, 23, 24, "bld_granite.3")
            hline(c, 8, 23, 22, "bld_granite.4")
            hline(c, 8, 23, 25, "bld_granite.0")
        else:  # a round window: a ring of wedge stones and an iron grille
            import math
            cx, cy = 15.5, 13.5
            outer, inner = circle_mask(cx, cy, 10), circle_mask(cx, cy, 6.5)
            for x, y in outer - inner:
                a = (math.atan2(y - cy, x - cx) + math.pi) % (math.pi / 4)
                lit = (x - cx) + (y - cy) < 0
                c.set(x, y, "bld_granite.0" if a < 0.13 else "bld_granite.4" if lit else "bld_granite.2")
            outline_shape(c, outer, "bld_granite.0")
            for x, y in inner:
                c.set(x, y, "bld_gloom.0" if y < cy + 2 else "bld_gloom.1")
            for x, y in inner:
                if x in (15, 16) or y in (13, 14):
                    c.set(x, y, "iron.3" if x == 15 or y == 13 else "iron.1")

    def slate_course(self, c: Canvas, k: int, y0: int) -> None:
        """Slates of uneven width, each course laid differently; some lighter or
        darker, a few slipped and one or two missing."""
        k %= 4
        cells = course_cells("slate", k, 4, 9)
        for x in range(S):
            cell, p, w = cells[x]
            kind = cell_kind("slate", k, cell)
            tone = {"dark": 1, "light": 4, "pale": 3, "normal": 2}.get(kind, 2)
            drop = 2 if kind == "slipped" else 1 if h01("slate-drop", k, cell) < 0.3 else 0
            for dy in range(8 + drop):
                y = y0 + dy
                if kind == "missing" and 1 <= dy <= 7:
                    name = "bld_slate.0" if dy < 6 else "bld_slate.1"   # the dark battens show
                elif dy == 0:
                    name = "bld_slate.0"
                elif dy == 7 + drop:
                    name = "bld_slate.4" if p < w - 1 and tone < 4 else "bld_slate.5" if p < w - 1 else "bld_slate.2"
                elif p == w - 1:
                    name = "bld_slate.1"
                elif p == 0 and dy < 4:
                    name = f"bld_slate.{min(5, tone + 1)}"
                elif dy == 6 + drop:
                    name = f"bld_slate.{max(0, tone - 1)}"
                else:
                    name = f"bld_slate.{tone}"
                c.set(x, y, name)

    def roof_texture(self, c: Canvas, row: str) -> None:
        rows = {"ridge": range(1, 4), "eave": range(-1, 3), "slope": range(-1, 4)}[row]
        courses_down(c, self.slate_course, rows=rows)

    def eave(self, c: Canvas) -> None:
        """A stone cornice with dentils under the last slates."""
        hline(c, 0, S - 1, 24, "bld_granite.4")
        fill(c, 0, 25, S - 1, 26, "bld_granite.3")
        hline(c, 0, S - 1, 27, "bld_granite.1")
        for x in range(S):
            for y in (28, 29):
                c.set(x, y, "bld_granite.3" if x % 4 in (1, 2) else "bld_granite.0")
            if x % 4 == 1:
                c.set(x, 28, "bld_granite.4")
        hline(c, 0, S - 1, 30, "bld_granite.1")
        hline(c, 0, S - 1, 31, "bld_granite.0")

    def ridge(self, c: Canvas) -> None:
        fill(c, 0, 0, S - 1, 4, CLEAR)
        hline(c, 0, S - 1, 5, "bld_granite.0")
        fill(c, 0, 6, S - 1, 7, "bld_granite.4")
        fill(c, 0, 8, S - 1, 9, "bld_granite.3")
        hline(c, 0, S - 1, 10, "bld_granite.1")
        hline(c, 0, S - 1, 11, "bld_slate.0")
        for x in range(7, S, 8):
            vline(c, x, 6, 10, "bld_granite.1")

    def roof_edge(self, c: Canvas, side: str, row: str) -> None:
        """Coping stones along the verge."""
        cols = ["bld_granite.0", "bld_granite.4", "bld_granite.3", "bld_granite.1"] if side == "left" else \
               ["bld_granite.0", "bld_granite.1", "bld_granite.2", "bld_granite.3"]
        for i, name in enumerate(cols):
            x = i if side == "left" else S - 1 - i
            for y in range(S):
                if c.get(x, y) != CLEAR:
                    c.set(x, y, name)
        for y in range(7, S, 8):
            for i in (1, 2):
                x = i if side == "left" else S - 1 - i
                if c.get(x, y) != CLEAR:
                    c.set(x, y, "bld_granite.1")
        self.round_corners(c, side, row)

    def gable_ornament(self, c: Canvas, part: str) -> None:
        if part == "mid":  # a big rune inlaid in gold under the apex
            fill(c, 10, 14, 21, 25, "bld_granite.3")
            hline(c, 10, 21, 14, "bld_granite.4"); vline(c, 10, 14, 25, "bld_granite.4")
            hline(c, 10, 21, 25, "bld_granite.0"); vline(c, 21, 14, 25, "bld_granite.0")
            for dy, line in enumerate(RUNES[3]):
                for dx, ch in enumerate(line):
                    if ch == "x":
                        fill(c, 11 + dx * 2, 15 + dy * 2, 12 + dx * 2, 16 + dy * 2, "bld_rune.2")

    def chimney_stones(self, body: Canvas) -> None:
        masonry(body, "bld_granite", "dwarf-chimney", [6, 6, 6, 6, 6], (6, 6), y0=4, tones=(2, 3), hi=4, lo=1,
                mortar=0, regular=True)

    def detail_beam(self) -> Canvas:
        """A heavy beam held by iron straps."""
        c = super().detail_beam()
        for x0 in (5, 21):
            fill(c, x0 + 1, 8, x0 + 2, 14, "iron.3")
            vline(c, x0 + 2, 8, 14, "iron.1")
        return c

    def inner_texture(self, c: Canvas, part: str) -> None:
        masonry(c, "bld_granite", "dwarf-inner", [8, 8, 8, 8], (10, 16), tones=(2,), hi=3, lo=1, mortar=1)
        if part == "wall":
            self.rune_band(c, 12, gold=False)
            darken(c, 0, 12, S - 1, 21, 1)

    def inner_base(self, col: str) -> Canvas:
        c = blank()
        self.inner_texture(c, "base")
        masonry(c, "bld_granite", "dwarf-inner-base", [7, 7], (16, 16), y0=18, tones=(2,), hi=3, lo=1, mortar=0,
                regular=True)
        hline(c, 0, S - 1, 17, "bld_granite.0")
        self.inner_side(c, col)
        return c


# ==================================================================== elf

class Elf(Style):
    """Tír na Ceo: smooth white stone, slender columns, pointed arches with
    leaf tracery, roofs of overlapping leaf shingles."""
    name = "elf"
    roles = dict(Style.roles, wall="bld_whitestone", trim="wood", stone="bld_whitestone", roof="bld_elfleaf",
                 inner="bld_whitestone", barge="bld_whitestone")

    def wall_texture(self, c: Canvas, row: str) -> None:
        masonry(c, "bld_whitestone", "elf-wall", [10, 11, 11], (12, 20), tones=(3, 4, 4), hi=5, lo=2, mortar=2)
        if row == "top":
            self.leaf_frieze(c, 5)

    def leaf_frieze(self, c: Canvas, y0: int) -> None:
        """A band with a carved running stem and leaves."""
        import math
        fill(c, 0, y0, S - 1, y0 + 8, "bld_whitestone.4")
        hline(c, 0, S - 1, y0, "bld_whitestone.5")
        hline(c, 0, S - 1, y0 + 8, "bld_whitestone.2")
        hline(c, 0, S - 1, y0 + 9, "bld_whitestone.1")
        for x in range(S):
            c.set(x, y0 + 4 + round(1.6 * math.sin(2 * math.pi * x / 16)), "bld_whitestone.2")
        for i in range(4):
            up = i % 2 == 0
            leaf = [".aa", "aa.", "a.."] if up else ["a..", "aa.", ".aa"]
            c.stamp(i * 8 + 3, y0 + (1 if up else 5), leaf, {"a": "bld_whitestone.2"})

    def plinth(self, c: Canvas) -> None:
        for y, i in ((23, 5), (24, 4), (25, 4), (26, 3), (27, 2)):
            hline(c, 0, S - 1, y, f"bld_whitestone.{i}")
        masonry(c, "bld_whitestone", "elf-plinth", [4], (16, 16), y0=28, tones=(3,), hi=4, lo=2, mortar=1,
                regular=True)
        hline(c, 0, S - 1, S - 1, "bld_whitestone.1")

    def wall_edge(self, c: Canvas, side: str, row: str) -> None:
        """A slender round column, lit on its left."""
        shades = [1, 4, 5, 4, 3, 2] if side == "left" else [2, 4, 5, 4, 3, 1]
        x0 = 0 if side == "left" else S - 6
        for i, sh in enumerate(shades):
            vline(c, x0 + i, 0, S - 1, f"bld_whitestone.{sh}")
        if row == "top":  # leafy capital
            for x in range(max(0, x0 - 1), min(S, x0 + 7)):
                for y, name in ((10, "bld_elfleaf.4"), (11, "bld_elfleaf.3"), (12, "bld_elfleaf.2"),
                                (13, "bld_whitestone.1")):
                    c.set(x, y, name)
            fill(c, max(0, x0 - 1), 14, min(S - 1, x0 + 6), 15, "bld_whitestone.5")
            hline(c, max(0, x0 - 1), min(S - 1, x0 + 6), 16, "bld_whitestone.2")

    def draw_door(self, c: Canvas, open_: bool) -> None:
        import math
        outer = arch_mask(5, 26, 6, 63, pointed=True)
        ring = arch_mask(7, 24, 8, 63, pointed=True)
        hole = arch_mask(9, 22, 10, 63, pointed=True)
        paint_mask(c, outer, "bld_whitestone.1")
        for x, y in ring - hole:
            seg = int(math.atan2(y - 20, x - 15.5) / 0.45) % 2
            c.set(x, y, "bld_whitestone.3" if x > 20 else "bld_whitestone.5" if seg else "bld_whitestone.4")
        if open_:
            self.open_doorway(c, hole, "bld_whitestone.2")
        else:
            self.door_leaf(c, hole, "wood", 7)
            for y0 in (24, 50):  # silver hinges that grow like branches
                c.line([(9, y0), (14, y0), (17, y0 - 2), (19, y0 - 3)], "iron.5")
                c.line([(14, y0), (16, y0 + 2)], "iron.5")
                c.line([(9, y0 + 1), (13, y0 + 1)], "wood.1")
        c.stamp(14, 5, [".aa.", "abba", ".bb."], {"a": "bld_whitestone.5", "b": "bld_whitestone.2"})

    def draw_window(self, c: Canvas, kind: str) -> None:
        if kind == "a":  # a tall lancet with a mullion and a leaf at the top
            outer = arch_mask(9, 22, 1, 25, pointed=True)
            hole = arch_mask(11, 20, 3, 23, pointed=True)
            paint_mask(c, outer, "bld_whitestone.1")
            inside = arch_mask(10, 21, 2, 24, pointed=True)
            for x, y in inside - hole:
                c.set(x, y, "bld_whitestone.5" if x < 16 else "bld_whitestone.3")
            for x, y in hole:
                c.set(x, y, "bld_glass.1" if x + y > 34 else "bld_glass.2")
            for x, y in hole:
                if x - y in (2, 3) and y > 8:
                    c.set(x, y, "bld_glass.3")
            vline(c, 15, 9, 23, "bld_whitestone.4"); vline(c, 16, 9, 23, "bld_whitestone.2")
            c.stamp(13, 5, [".aa.", "abba", ".aa."], {"a": "bld_whitestone.4", "b": "bld_glass.1"})
            fill(c, 8, 24, 23, 25, "bld_whitestone.5")
            hline(c, 8, 23, 26, "bld_whitestone.2")
        else:  # a rose window with six spokes
            import math
            cx, cy = 15.5, 13.5
            outer, inner = circle_mask(cx, cy, 10), circle_mask(cx, cy, 7.5)
            for x, y in outer - inner:
                c.set(x, y, "bld_whitestone.5" if (x - cx) + (y - cy) < 0 else "bld_whitestone.3")
            outline_shape(c, outer, "bld_whitestone.1")
            for x, y in inner:
                c.set(x, y, "bld_glass.1" if (x - cx) + (y - cy) > 3 else "bld_glass.2")
            for x, y in inner:
                a = math.atan2(y - cy, x - cx)
                near = min(abs(((a - k * math.pi / 3) + math.pi) % (2 * math.pi) - math.pi) for k in range(6))
                d = math.hypot(x - cx, y - cy)
                if near * d < 0.8 or d < 2:
                    c.set(x, y, "bld_whitestone.4")
            outline_shape(c, inner, "bld_whitestone.2")

    def leaf_course(self, c: Canvas, k: int, y0: int) -> None:
        """Leaf shingles of uneven size and tone, every course laid differently;
        a few slipped down or fallen (the dark underlay shows)."""
        k %= 4
        cells = course_cells("elfleaf", k, 7, 10)
        starts = {}
        for x in range(S):
            cell, p, w = cells[x]
            if p == 0:
                starts[cell] = (x, w)
        shape = [4, 4, 4, 4, 4, 4, 3, 3, 2, 1]
        for cell, (x0, w) in sorted(starts.items()):
            kind = cell_kind("elfleaf", k, cell)
            if kind == "missing":
                continue
            tone = 2 if kind == "dark" else 3
            ys = y0 + (2 if kind == "slipped" else 0)
            scale = w / 8
            for dy, hw0 in enumerate(shape):
                hw = max(1, round(hw0 * scale))
                for dx in range(-hw, hw):
                    edge = dx in (-hw, hw - 1) or dy == len(shape) - 1
                    if dy == 0 or (edge and dy > 4):
                        name = f"bld_elfleaf.{tone - 2}"            # the lower rim, in shade
                    elif dx == -hw + 1 and 1 <= dy <= 5:
                        name = f"bld_elfleaf.{min(5, tone + 1)}"    # lit left rim
                    elif dx == -1 and 3 <= dy <= 6:
                        name = f"bld_elfleaf.{tone - 1}"            # the vein
                    else:
                        name = f"bld_elfleaf.{tone}"
                    wrap_set(c, x0 + w // 2 + dx, ys + dy, name)

    def roof_texture(self, c: Canvas, row: str) -> None:
        fill(c, 0, 0, S - 1, S - 1, "bld_elfleaf.1")
        rows = {"ridge": range(1, 4), "eave": range(-1, 3), "slope": range(-1, 4)}[row]
        courses_down(c, self.leaf_course, rows=rows)

    def eave(self, c: Canvas) -> None:
        for y, i in ((26, 5), (27, 4), (28, 4), (29, 3), (30, 2), (31, 1)):
            hline(c, 0, S - 1, y, f"bld_whitestone.{i}")
        for cell in range(4):  # the last leaves hang over the cornice
            x0 = cell * 8
            for dy, hw in enumerate([3, 3, 2, 1]):
                for dx in range(-hw, hw):
                    c.set(x0 + 4 + dx, 24 + dy, "bld_elfleaf.1" if dx in (-hw, hw - 1) or dy == 3 else "bld_elfleaf.3")

    def ridge(self, c: Canvas) -> None:
        fill(c, 0, 0, S - 1, 5, CLEAR)
        for cell in range(4):  # a crest of small upright leaves
            c.stamp(cell * 8 + 2, 1, ["..a.", ".ab.", ".abb", "abb."], {"a": "bld_elfleaf.4", "b": "bld_elfleaf.2"})
        hline(c, 0, S - 1, 5, "bld_whitestone.1")
        fill(c, 0, 6, S - 1, 7, "bld_whitestone.5")
        fill(c, 0, 8, S - 1, 9, "bld_whitestone.4")
        hline(c, 0, S - 1, 10, "bld_whitestone.2")
        hline(c, 0, S - 1, 11, "bld_elfleaf.1")

    def roof_edge(self, c: Canvas, side: str, row: str) -> None:
        cols = ["bld_whitestone.1", "bld_whitestone.5", "bld_whitestone.4", "bld_whitestone.2"] if side == "left" \
            else ["bld_whitestone.1", "bld_whitestone.2", "bld_whitestone.3", "bld_whitestone.4"]
        for i, name in enumerate(cols):
            x = i if side == "left" else S - 1 - i
            for y in range(S):
                if c.get(x, y) != CLEAR:
                    c.set(x, y, name)
        x, d = (0, 1) if side == "left" else (S - 1, -1)
        if row == "eave":
            c.set(x, S - 1, CLEAR)
        if row == "ridge":
            for y in range(0, 6):
                c.set(x, y, CLEAR); c.set(x + d, y, CLEAR)

    def gable_ornament(self, c: Canvas, part: str) -> None:
        if part == "mid":  # a carved tree under the apex
            vline(c, 15, 12, 27, "bld_whitestone.2"); vline(c, 16, 12, 27, "bld_whitestone.5")
            for a, b in (((15, 18), (12, 16)), ((16, 18), (19, 16)), ((15, 23), (11, 21)), ((16, 23), (20, 21))):
                c.line([a, b], "bld_whitestone.2")
            for (x, y) in ((12, 16), (19, 16), (11, 21), (20, 21), (13, 12), (18, 12)):
                c.stamp(x - 1, y - 1, [".aa", "abb", ".b."], {"a": "bld_elfleaf.4", "b": "bld_elfleaf.2"})

    def chimney_stones(self, body: Canvas) -> None:
        masonry(body, "bld_whitestone", "elf-chimney", [8, 9, 9], (12, 12), y0=4, tones=(3, 4), hi=5, lo=2,
                mortar=2, regular=True)

    def detail_torch(self) -> Canvas:
        """A hanging lantern of silver and glass."""
        c = blank()
        c.line([(8, 4), (8, 2), (17, 2)], "iron.3")
        c.line([(16, 2), (16, 7)], "iron.3")
        c.stamp(12, 7, ["..aaa...", ".abbbc..", "abdedbc.", "abdedbc.", "abdddbc.", ".abbbc..", "..ccc..."],
                {"a": "iron.5", "b": "bld_glass.3", "c": "iron.2", "d": "fire.4", "e": "fire.5"})
        vline(c, 7, 2, 6, "iron.2")
        hline(c, 13, 17, 15, "shadow")
        return c

    def inner_texture(self, c: Canvas, part: str) -> None:
        masonry(c, "bld_whitestone", "elf-inner", [10, 11, 11], (12, 20), tones=(3,), hi=4, lo=2, mortar=2)

    def inner_base(self, col: str) -> Canvas:
        c = blank()
        self.inner_texture(c, "base")
        fill(c, 0, 16, S - 1, 30, "bld_whitestone.3")
        hline(c, 0, S - 1, 15, "bld_whitestone.1")
        hline(c, 0, S - 1, 16, "bld_whitestone.4")
        for x in range(2, S, 8):  # sunk panels
            fill(c, x, 19, x + 5, 27, "bld_whitestone.2")
            hline(c, x, x + 5, 27, "bld_whitestone.4")
            vline(c, x + 5, 19, 27, "bld_whitestone.4")
        hline(c, 0, S - 1, 30, "bld_whitestone.2")
        hline(c, 0, S - 1, 31, "bld_whitestone.1")
        self.inner_side(c, col)
        return c


# ==================================================================== gnome

class Gnome(Style):
    """Alambique: brick walls with copper pipes, round lens windows in brass,
    copper roofs gone green, chimneys shaped like alembic stills."""
    name = "gnome"
    roles = dict(Style.roles, wall="bld_brick", trim="wood", stone="bld_brick", roof="bld_verdigris",
                 metal="bld_brass", inner="bld_brick", barge="copper")

    def wall_texture(self, c: Canvas, row: str) -> None:
        masonry(c, "bld_brick", "gnome-wall", [4] * 8, (8, 8), tones=(2, 3, 3), hi=4, lo=1, mortar=1, regular=True)
        rng = rng_for("gnome-burnt", row)
        for _ in range(3):  # a few burnt bricks
            k = rng.randrange(8)
            x = rng.randrange(4) * 8 + 4 * (k % 2)
            for dx in range(1, 7):
                c.set((x + dx) % S, k * 4 + 1, "bld_brick.2")
                c.set((x + dx) % S, k * 4 + 2, "bld_brick.1")
        if row == "top":
            self.pipe(c, 5)

    @staticmethod
    def pipe(c: Canvas, y0: int) -> None:
        for y, i in ((y0, 4), (y0 + 1, 3), (y0 + 2, 2), (y0 + 3, 1)):
            hline(c, 0, S - 1, y, f"copper.{i}")
        hline(c, 0, S - 1, y0 + 4, "bld_brick.0")
        for x0 in (6, 22):  # brass flanges
            fill(c, x0, y0 - 1, x0 + 1, y0 + 4, "bld_brass.3")
            vline(c, x0 + 1, y0 - 1, y0 + 4, "bld_brass.1")

    def plinth(self, c: Canvas) -> None:
        masonry(c, "bld_brick", "gnome-plinth", [4, 5], (8, 8), y0=23, tones=(1, 2), hi=3, lo=0, mortar=0,
                regular=True)
        hline(c, 0, S - 1, 22, "bld_brick.4")
        hline(c, 0, S - 1, S - 1, "bld_brick.0")

    def draw_door(self, c: Canvas, open_: bool) -> None:
        import math
        outer = arch_mask(5, 26, 8, 63)
        hole = arch_mask(9, 22, 12, 63)
        paint_mask(c, outer, "bld_brick.0")
        for x, y in arch_mask(6, 25, 9, 63) - hole:  # radial bricks of the arch
            a = math.atan2(y - 19, x - 15.5)
            c.set(x, y, "bld_brick.4" if int(a / 0.3) % 2 else "bld_brick.2")
        if open_:
            self.open_doorway(c, hole, "bld_brick.2")
        else:
            for x, y in hole:
                p = (x - 9) % 5
                c.set(x, y, "wood.1" if p == 4 else "wood.3" if p == 0 else "wood.2")
            ring, glass = circle_mask(15.5, 24, 4), circle_mask(15.5, 24, 2.5)
            for x, y in ring - glass:
                c.set(x, y, "bld_brass.3" if (x - 15.5) + (y - 24) < 0 else "bld_brass.1")
            for x, y in glass:
                c.set(x, y, "bld_glass.2")
            c.set(14, 23, "bld_glass.4")
            for y in (40, 55):
                hline(c, 9, 14, y, "bld_brass.3"); hline(c, 9, 14, y + 1, "bld_brass.1")
            c.stamp(19, 45, ["a", "a"], {"a": "bld_brass.3"})

    def draw_window(self, c: Canvas, kind: str) -> None:
        import math
        if kind == "a":
            lens(c, 15.5, 14, 9, "bld_brass", "bld_glass", 2)
            for a in range(8):  # rivets on the ring
                c.set(round(15.5 + 8 * math.cos(a * math.pi / 4)), round(14 + 8 * math.sin(a * math.pi / 4)), "bld_brass.4")
        else:  # a big lens and a small one on a brass arm
            fill(c, 12, 18, 23, 19, "bld_brass.3")
            hline(c, 12, 23, 19, "bld_brass.1")
            lens(c, 11.5, 12, 7, "bld_brass", "bld_glass", 2)
            lens(c, 23, 19, 4.5, "bld_brass", "bld_glass", 1)

    @staticmethod
    def copper_sheet(x: int, y: int) -> str:
        """Copper sheets 16 px wide with standing seams and cross seams, gone green."""
        p = x % 16
        sheet = x // 16
        v = (y + 8 * (sheet % 2)) % 16
        if p == 0:
            return "bld_verdigris.4"
        if p == 1 or v == 15:
            return "bld_verdigris.1"
        if v == 0:
            return "bld_verdigris.4"
        if v == 1 and p < 14:
            return "bld_verdigris.4"   # the lip of the sheet above catches the light
        return "bld_verdigris.2" if p >= 14 else "bld_verdigris.3"

    def roof_texture(self, c: Canvas, row: str) -> None:
        for y in range(S):
            for x in range(S):
                c.set(x, y, self.copper_sheet(x, y))

    def eave(self, c: Canvas) -> None:
        """A half-round copper gutter on brass brackets."""
        hline(c, 0, S - 1, 23, "bld_verdigris.1")
        for y, i in ((24, 1), (25, 4), (26, 3), (27, 3), (28, 2), (29, 1)):
            hline(c, 0, S - 1, y, f"copper.{i}")
        fill(c, 0, 30, S - 1, 31, "bld_verdigris.0")
        for x0 in (4, 20):
            fill(c, x0, 24, x0 + 1, 30, "bld_brass.3")
            vline(c, x0 + 1, 24, 30, "bld_brass.1")

    def ridge(self, c: Canvas) -> None:
        fill(c, 0, 0, S - 1, 4, CLEAR)
        for y, i in ((5, 0), (6, 4), (7, 3), (8, 2), (9, 1)):
            hline(c, 0, S - 1, y, f"bld_brass.{i}")
        for x in range(3, S, 8):
            c.set(x, 7, "bld_brass.4")
        for x in (11, 27):  # little spikes against lightning, as the gnomes say
            vline(c, x, 1, 4, "bld_brass.3")
            c.set(x, 0, "bld_brass.4")

    def roof_edge(self, c: Canvas, side: str, row: str) -> None:
        cols = ["bld_verdigris.0", "bld_verdigris.4", "bld_verdigris.2"] if side == "left" else             ["bld_verdigris.0", "bld_verdigris.1", "bld_verdigris.2"]
        for i, name in enumerate(cols):
            x = i if side == "left" else S - 1 - i
            for y in range(5 if row == "ridge" else 0, S):
                if c.get(x, y) != CLEAR:
                    c.set(x, y, name)
        self.round_corners(c, side, row)

    gable_roof_row = "slope"

    def gable_ornament(self, c: Canvas, part: str) -> None:
        if part == "mid":  # a round vent in a ring of bricks
            ring, hole = circle_mask(15.5, 20, 4.5), circle_mask(15.5, 20, 2.5)
            for x, y in ring - hole:
                c.set(x, y, "bld_brick.4" if (x - 15.5) + (y - 20) < 0 else "bld_brick.2")
            paint_mask(c, hole, "bld_verdigris.1")

    def chimney(self) -> Canvas:
        """An alembic still: copper bulb on a brick stand, a neck and a swan pipe."""
        c = blank()
        for y in range(10, S):
            for x in range(23, 26):
                c.set(x, y, "shadow")
        fill(c, 9, 24, 22, 31, "bld_brick.2")
        for y in range(24, S, 3):
            hline(c, 9, 22, y, "bld_brick.3" if y == 24 else "bld_brick.1")
        vline(c, 9, 24, 31, "bld_brick.3"); vline(c, 22, 24, 31, "bld_brick.1")
        bulb = circle_mask(15.5, 17, 7.5)
        for x, y in bulb:
            d = (x - 13) ** 2 + (y - 14) ** 2
            c.set(x, y, "copper.4" if d < 5 else "copper.3" if d < 25 else "copper.2" if d < 60 else "copper.1")
        outline_shape(c, bulb, "copper.0")
        for y in range(2, 10):  # the neck
            for x, name in zip(range(14, 18), ("copper.0", "copper.4", "copper.2", "copper.0")):
                c.set(x, y, name)
        hline(c, 13, 18, 9, "bld_brass.3"); hline(c, 13, 18, 10, "bld_brass.1")
        hline(c, 14, 17, 1, "copper.1")
        c.line([(17, 3), (21, 3), (24, 5), (25, 9), (26, 13)], "copper.3")
        c.line([(17, 4), (21, 4), (23, 6), (24, 9), (25, 13)], "copper.1")
        fill(c, 25, 13, 27, 14, "bld_brass.3")
        return c

    def detail_beam(self) -> Canvas:
        """A copper pipe across the wall, with a valve wheel."""
        c = blank()
        for y, i in ((12, 4), (13, 3), (14, 3), (15, 2), (16, 1)):
            hline(c, 0, S - 1, y, f"copper.{i}")
        hline(c, 0, S - 1, 17, "shadow")
        for x0 in (3, 27):
            fill(c, x0, 11, x0 + 1, 17, "bld_brass.3")
            vline(c, x0 + 1, 11, 17, "bld_brass.1")
        wheel = circle_mask(15.5, 9.5, 4.5) - circle_mask(15.5, 9.5, 3)
        for x, y in wheel:
            c.set(x, y, "bld_brass.1" if x > 16 and y > 9 else "bld_brass.3")
        vline(c, 15, 6, 13, "bld_brass.4"); hline(c, 12, 19, 9, "bld_brass.4")
        return c

    def detail_torch(self) -> Canvas:
        """An alchemical lamp: a glass globe with a cold light, on a brass arm."""
        c = blank()
        fill(c, 13, 19, 18, 22, "bld_brass.3")
        hline(c, 13, 18, 22, "bld_brass.1")
        vline(c, 15, 15, 19, "bld_brass.3"); vline(c, 16, 15, 19, "bld_brass.1")
        globe = circle_mask(15.5, 9.5, 5.5)
        for x, y in globe:
            d = (x - 14) ** 2 + (y - 8) ** 2
            c.set(x, y, "bld_glass.4" if d < 4 else "bld_glass.3" if d < 14 else "bld_glass.2")
        outline_shape(c, globe, "bld_glass.1")
        hline(c, 13, 18, 15, "bld_brass.3")
        hline(c, 13, 19, 23, "shadow")
        return c

    def inner_texture(self, c: Canvas, part: str) -> None:
        masonry(c, "bld_brick", "gnome-inner", [4] * 8, (8, 8), tones=(2,), hi=3, lo=1, mortar=1, regular=True)


SEAL = [Human(), Dwarf(), Elf(), Gnome()]
