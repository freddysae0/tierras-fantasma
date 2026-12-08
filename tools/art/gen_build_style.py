"""Base class of the building styles (catalog 3.2), on the shared 40-piece
template of gen_build.py (read its docstring for the layout). The styles
themselves are in gen_build_seal.py (human, dwarf, elf, gnome) and
gen_build_veil.py (orc, troll, goblin, undead).

Each style is a class. The base class `Style` draws every piece from a few
hooks, so a style only says:
  - its materials (`roles`: which palette ramp is the wall, the timber, the
    foundation stone, the roof, the metal...),
  - its wall texture and roof texture (one course or one stretch of wall,
    repeating every 32 px),
  - and the details that make it its own (doors, windows, chimney, edges).

Materials, by style (14th-century medieval, each race's capital):
  human   Puerto Borondón: timber frame and whitewashed daub, thatch (red tiles in @tile)
  dwarf   Hondaveta: big granite blocks with carved rune friezes, slate roof
  elf     Tír na Ceo: smooth white stone, pointed arches, roof of leaf shingles
  gnome   Alambique: brick with dark headers, round lens windows, copper roof, alembic chimney
  orc     Gorthul: rough volcanic stone, stretched hides on poles, bone
  troll   Buss: log cabin on a boulder footing, turf roof covered in moss
  goblin  Las Siete: painted planks, striped market awnings and tarps
  undead  Último Puerto: clinker planks of wrecked ships, torn sails, portholes
"""

from __future__ import annotations

from canvas import Canvas
from gen_build import (CLEAR, S, blank, courses_down, fill, h01, hline, masonry, mirror, overlay_on, recolor,
                       rng_for, vline)


def shift(name: str, steps: int, top: int = 5) -> str:
    """Same ramp, `steps` darker (negative = lighter), clamped to the ramp."""
    if "." not in name:
        return name
    ramp, _, i = name.partition(".")
    return f"{ramp}.{max(0, min(top, int(i) - steps))}"


RAMP_TOP = {}  # filled lazily from the palette (index of the lightest color per ramp)


def top_index(ramp: str) -> int:
    if not RAMP_TOP:
        from sprite import Palette
        for name, colors in Palette.load().ramps.items():
            RAMP_TOP[name] = len(colors) - 1
    return RAMP_TOP[ramp]


def darken(c: Canvas, x0: int, y0: int, x1: int, y1: int, steps: int = 1) -> None:
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            name = c.get(x, y)
            if name and name not in (CLEAR, "shadow") and "." in name:
                ramp = name.partition(".")[0]
                c.set(x, y, shift(name, steps, top_index(ramp)))


def outline_shape(c: Canvas, mask: set[tuple[int, int]], name: str) -> None:
    """Paint the pixels of `mask` that touch a pixel outside it."""
    for (x, y) in mask:
        if any((x + dx, y + dy) not in mask for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))):
            c.set(x, y, name)


def arch_mask(x0: int, x1: int, y0: int, y1: int, pointed: bool = False, round_top: bool = True) -> set[tuple[int, int]]:
    """An opening from (x0, y0) to (x1, y1) with a round (or pointed) top."""
    w = x1 - x0 + 1
    r = w / 2
    cx = x0 + (w - 1) / 2
    mask = set()
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            if round_top and y < y0 + r:
                dy = y0 + r - y - 0.5
                dx = abs(x - cx)
                if pointed:
                    # two arcs that meet at the top
                    if (dx + r * 0.5) ** 2 + dy ** 2 > (r * 1.5) ** 2 * 0.98:
                        continue
                elif dx * dx + dy * dy > r * r:
                    continue
            mask.add((x, y))
    return mask


def paint_mask(c: Canvas, mask, name: str) -> None:
    for x, y in mask:
        c.set(x, y, name)


class Style:
    name = ""
    roles = {
        "wall": "bld_plaster", "trim": "wood", "stone": "rock", "roof": "bld_thatch",
        "dark": "bld_gloom", "metal": "iron", "leaf": "leaf", "inner": "bld_plaster",
    }

    def r(self, role: str, i: int) -> str:
        return f"{self.roles[role]}.{i}"

    # ================================================================ walls

    def wall_texture(self, c: Canvas, row: str) -> None:
        raise NotImplementedError

    def wall_row(self, c: Canvas, row: str) -> None:
        """Shade under the eave on the top row, foundation on the base row."""
        if row == "top":
            darken(c, 0, 0, S - 1, 1, 2)
            darken(c, 0, 2, S - 1, 3, 1)
        elif row == "base":
            self.plinth(c)

    def plinth(self, c: Canvas) -> None:
        masonry(c, self.roles["stone"], f"{self.name}-plinth", [5, 4], (6, 11), y0=23, rounded=True,
                tones=(2, 3, 3), hi=4, lo=1, mortar=1)
        hline(c, 0, S - 1, S - 1, self.r("stone", 1))

    def wall_edge(self, c: Canvas, side: str, row: str) -> None:
        """Default end of a wall: a quoin of the foundation stone, lit on the left."""
        stone = self.roles["stone"]
        x0 = 0 if side == "left" else S - 5
        for k in range(4):
            y = k * 8
            wide = k % 2 == 0
            w = 5 if wide else 4
            bx = x0 if side == "left" else S - w
            fill(c, bx, y, bx + w - 1, y + 7, f"{stone}.3")
            hline(c, bx, bx + w - 1, y, f"{stone}.4")
            hline(c, bx, bx + w - 1, y + 7, f"{stone}.1")
            vline(c, bx + w - 1 if side == "left" else bx, y, y + 7, f"{stone}.1")
        vline(c, 0 if side == "left" else S - 1, 0, S - 1, f"{stone}.1" if side == "left" else f"{stone}.0")

    def wall(self, col: str, row: str) -> Canvas:
        c = blank()
        self.wall_texture(c, row)
        if col != "mid":
            self.wall_edge(c, col, row)
        self.wall_row(c, row)
        if col != "mid":
            self.wall_edge_finish(c, col, row)
        return c

    def wall_edge_finish(self, c: Canvas, side: str, row: str) -> None:
        """After the foundation is drawn: outline its outer end."""
        if row == "base":
            x = 0 if side == "left" else S - 1
            for y in range(S):
                if c.get(x, y).startswith(self.roles["stone"]):
                    c.set(x, y, f"{self.roles['stone']}.{1 if side == 'left' else 0}")

    def wall_corner(self, side: str) -> Canvas:
        """A wall where a wing sticks out on `side`: the wing shades this wall."""
        c = self.wall("mid", "mid")
        x0, x1 = (0, 6) if side == "left" else (S - 7, S - 1)
        darken(c, x0, 0, x1, S - 1, 1)
        edge = 0 if side == "left" else S - 1
        darken(c, edge, 0, edge, S - 1, 1)
        nxt = 1 if side == "left" else S - 2
        darken(c, nxt, 0, nxt, S - 1, 1)
        return c

    # ================================================================ doors and windows

    def door(self, open_: bool) -> tuple[Canvas, Canvas]:
        """The door is drawn on a canvas two tiles tall (32 x 64): a wall_mid_mid
        on top of a wall_mid_base. Returns (door_top, door), the two halves."""
        top, base = self.wall("mid", "mid"), self.wall("mid", "base")
        tall = Canvas(S, 2 * S, CLEAR)
        for y in range(S):
            for x in range(S):
                tall.set(x, y, top.get(x, y))
                tall.set(x, y + S, base.get(x, y))
        self.draw_door(tall, open_)
        halves = []
        for y0 in (0, S):
            half = blank()
            for y in range(S):
                for x in range(S):
                    half.set(x, y, tall.get(x, y0 + y))
            halves.append(half)
        return halves[0], halves[1]

    def window(self, kind: str) -> Canvas:
        c = self.wall("mid", "mid")
        self.draw_window(c, kind)
        return c

    def door_leaf(self, c: Canvas, mask, ramp: str, planks: int = 4) -> None:
        """Vertical planks inside `mask`, lit on the left of each plank."""
        xs = sorted({x for x, _ in mask})
        x0 = xs[0]
        for x, y in mask:
            p = (x - x0) % planks
            name = f"{ramp}.1" if p == planks - 1 else f"{ramp}.4" if p == 0 else f"{ramp}.3" if p == 1 else f"{ramp}.2"
            c.set(x, y, name)

    def open_doorway(self, c: Canvas, mask, floor: str) -> None:
        """Dark inside, the floor catching some light, the leaf turned inwards."""
        ys = sorted({y for _, y in mask})
        xs = sorted({x for x, _ in mask})
        y0, y1 = ys[0], ys[-1]
        for x, y in mask:
            t = (y - y0) / max(1, y1 - y0)
            c.set(x, y, self.r("dark", 0) if t < 0.45 else self.r("dark", 1) if t < 0.8 else self.r("dark", 2))
        for x in xs:
            for y in (y1 - 1, y1):
                if (x, y) in mask:
                    c.set(x, y, floor)
        # the leaf, swung open against the left jamb (seen edge-on)
        for x, y in mask:
            if x in (xs[0], xs[0] + 1, xs[0] + 2) and y < y1 - 1:
                c.set(x, y, f"{self.roles['trim']}.{3 if x == xs[0] else 2 if x == xs[0] + 1 else 1}")

    def draw_door(self, c: Canvas, open_: bool) -> None:
        raise NotImplementedError

    def draw_window(self, c: Canvas, kind: str) -> None:
        raise NotImplementedError

    # ================================================================ roof

    def roof_texture(self, c: Canvas, row: str) -> None:
        raise NotImplementedError

    def roof_row(self, c: Canvas, row: str) -> None:
        if row == "eave":
            self.eave(c)
        elif row == "ridge":
            self.ridge(c)

    def eave(self, c: Canvas) -> None:
        roof = self.roles["roof"]
        hline(c, 0, S - 1, S - 4, f"{roof}.4")
        fill(c, 0, S - 3, S - 1, S - 2, f"{roof}.2")
        hline(c, 0, S - 1, S - 1, f"{roof}.0")

    def ridge(self, c: Canvas) -> None:
        roof = self.roles["roof"]
        fill(c, 0, 0, S - 1, 3, CLEAR)
        hline(c, 0, S - 1, 4, f"{roof}.0")
        fill(c, 0, 5, S - 1, 6, f"{roof}.4")
        fill(c, 0, 7, S - 1, 9, f"{roof}.3")
        hline(c, 0, S - 1, 10, f"{roof}.1")

    def roof_edge(self, c: Canvas, side: str, row: str) -> None:
        """The verge: the edge of the roof over the end wall."""
        roof = self.roles["roof"]
        if side == "left":
            for y in range(S):
                if c.get(0, y) == CLEAR:
                    continue
                c.set(0, y, f"{roof}.0")
                c.set(1, y, f"{roof}.4")
                c.set(2, y, f"{roof}.3")
        else:
            for y in range(S):
                if c.get(S - 1, y) == CLEAR:
                    continue
                c.set(S - 1, y, f"{roof}.0")
                c.set(S - 2, y, f"{roof}.1")
                c.set(S - 3, y, f"{roof}.2")
        self.round_corners(c, side, row)

    def round_corners(self, c: Canvas, side: str, row: str) -> None:
        roof = self.roles["roof"]
        x, d = (0, 1) if side == "left" else (S - 1, -1)
        if row == "eave":
            c.set(x, S - 1, CLEAR); c.set(x + d, S - 1, f"{roof}.0"); c.set(x, S - 2, f"{roof}.0")
        if row == "ridge":
            top = next(y for y in range(S) if c.get(S // 2, y) != CLEAR)
            c.set(x, top, CLEAR); c.set(x + d, top, f"{roof}.0"); c.set(x, top + 1, f"{roof}.0")

    def roof(self, col: str, row: str) -> Canvas:
        c = blank()
        self.roof_texture(c, row)
        self.roof_row(c, row)
        if col != "mid":
            self.roof_edge(c, col, row)
        return c

    def extra_roofs(self) -> dict[str, Canvas]:
        return {}

    # ================================================================ gable

    gable_roof_row = "eave"   # the roof texture around the gable
    barge_dark = 0            # index of the dark lower edge of the barge boards

    def gable(self, part: str) -> Canvas:
        """A front gable 3 pieces wide (96 px): wall inside the triangle, barge
        boards along the two slopes, roof outside."""
        roof = self.roof("mid", self.gable_roof_row)
        wall = self.gable_wall()
        trim = self.roles.get("barge", self.roles["trim"])
        c = blank()
        offset = {"left": 0, "mid": S, "right": 2 * S}[part]
        for y in range(S):
            for x in range(S):
                gx = x + offset
                line = round(31 - 31 * (1 - abs(gx - 47.5) / 48))
                left_slope = gx < 48
                if y > line + 3:
                    name = wall.get(x, y)
                elif y >= line:
                    k = y - line
                    name = (f"{trim}.4" if left_slope else f"{trim}.3") if k == 0 else f"{trim}.2" if k < 3                         else f"{trim}.{self.barge_dark}"
                else:
                    name = roof.get(x, y)
                c.set(x, y, name)
        self.gable_ornament(c, part)
        return c

    def gable_wall(self) -> Canvas:
        c = blank()
        self.wall_texture(c, "mid")
        return c

    def gable_ornament(self, c: Canvas, part: str) -> None:
        pass

    # ================================================================ overlays

    def chimney(self) -> Canvas:
        """Default: a stone stack sitting on the roof, with its shadow."""
        c = blank()
        stone = self.roles["stone"]
        for y in range(5, S):
            for x in range(22, 25):
                c.set(x, y, "shadow")
        body = Canvas(S, S, CLEAR)
        self.chimney_stones(body)
        for y in range(4, S):
            for x in range(10, 22):
                c.set(x, y, body.get(x, y))
            c.set(10, y, f"{stone}.4")
            c.set(21, y, f"{stone}.1")
        fill(c, 9, 1, 22, 4, f"{stone}.4")
        hline(c, 9, 22, 0, f"{stone}.1")
        vline(c, 9, 0, 4, f"{stone}.1"); vline(c, 22, 0, 4, f"{stone}.1")
        fill(c, 12, 2, 19, 3, self.r("dark", 0))
        hline(c, 9, 22, 5, f"{stone}.1")
        darken(c, 10, S - 3, 21, S - 1, 1)
        return c

    def chimney_stones(self, body: Canvas) -> None:
        masonry(body, self.roles["stone"], f"{self.name}-chimney", [6, 5, 6, 5, 6], (4, 7), y0=4, tones=(2, 3, 3),
                hi=4, lo=1, mortar=1, rounded=True)

    def step(self) -> Canvas:
        c = blank()
        stone = self.roles["stone"]
        fill(c, 7, 0, 24, 3, f"{stone}.4")
        hline(c, 8, 23, 0, f"{stone}.{top_index(stone)}")
        fill(c, 7, 4, 24, 5, f"{stone}.2")
        hline(c, 7, 24, 6, f"{stone}.1")
        vline(c, 7, 0, 6, f"{stone}.1"); vline(c, 24, 0, 6, f"{stone}.1")
        hline(c, 8, 25, 7, "shadow"); hline(c, 9, 25, 8, "shadow")
        return c

    def sign(self) -> Canvas:
        c = blank()
        metal, trim = self.roles["metal"], self.roles["trim"]
        fill(c, 1, 1, 3, 7, f"{metal}.2")
        vline(c, 1, 1, 7, f"{metal}.3")
        hline(c, 3, 27, 3, f"{metal}.3")
        hline(c, 3, 27, 4, f"{metal}.1")
        c.line([(4, 5), (6, 7), (9, 7)], f"{metal}.2")
        for x in (9, 22):
            vline(c, x, 5, 8, f"{metal}.2")
        fill(c, 6, 9, 25, 24, f"{trim}.3")
        fill(c, 7, 17, 24, 17, f"{trim}.2")
        hline(c, 6, 25, 9, f"{trim}.1"); hline(c, 6, 25, 24, f"{trim}.1")
        vline(c, 6, 9, 24, f"{trim}.1"); vline(c, 25, 9, 24, f"{trim}.1")
        hline(c, 7, 24, 10, f"{trim}.4"); vline(c, 7, 10, 23, f"{trim}.4")
        hline(c, 7, 24, 23, f"{trim}.2"); vline(c, 24, 11, 23, f"{trim}.2")
        return c

    def detail(self, kind: str) -> Canvas:
        return getattr(self, f"detail_{kind}")()

    def detail_beam(self) -> Canvas:
        """Default: a squared beam across the wall with two joist ends."""
        c = blank()
        trim = self.roles["trim"]
        fill(c, 0, 10, S - 1, 14, f"{trim}.2")
        hline(c, 0, S - 1, 10, f"{trim}.4")
        hline(c, 0, S - 1, 11, f"{trim}.3")
        hline(c, 0, S - 1, 14, f"{trim}.1")
        hline(c, 0, S - 1, 15, "shadow")
        for x0 in (5, 21):
            fill(c, x0, 8, x0 + 5, 14, f"{trim}.3")
            hline(c, x0, x0 + 5, 8, f"{trim}.4")
            vline(c, x0, 8, 14, f"{trim}.4")
            vline(c, x0 + 5, 9, 14, f"{trim}.1")
            hline(c, x0, x0 + 5, 14, f"{trim}.1")
            fill(c, x0 + 1, 15, x0 + 6, 16, "shadow")
        return c

    def detail_vine(self) -> Canvas:
        c = blank()
        leaf = self.roles["leaf"]
        rng = rng_for(self.name, "vine")
        stems = [[(9, 31), (8, 26), (11, 20), (9, 14), (12, 8), (11, 3)],
                 [(11, 20), (16, 17), (20, 12), (19, 7)],
                 [(9, 26), (5, 22), (4, 17)],
                 [(8, 26), (20, 28), (24, 23), (23, 18)]]
        for stem in stems:
            c.line(stem, f"{leaf}.1")
        spots = [(11, 3), (12, 9), (9, 14), (11, 19), (8, 25), (19, 7), (20, 12), (16, 17), (4, 17), (5, 22),
                 (23, 18), (24, 23), (20, 28), (14, 27), (15, 22), (6, 11)]
        for x, y in spots:
            dx, dy = rng.choice([(0, 0), (1, 0), (0, 1)])
            self.ivy_leaf(c, x + dx - 1, y + dy - 1, leaf)
        return c

    @staticmethod
    def ivy_leaf(c: Canvas, x: int, y: int, leaf: str) -> None:
        c.stamp(x, y, [".aa", "abb", "bbc", ".c."], {"a": f"{leaf}.4", "b": f"{leaf}.3", "c": f"{leaf}.1"})

    def detail_crack(self) -> Canvas:
        c = blank()
        wall = self.roles["wall"]
        top = top_index(wall)
        cracks = [[(6, 2), (8, 6), (7, 10), (10, 14), (9, 18)],
                  [(8, 6), (12, 8), (14, 7)],
                  [(22, 16), (20, 20), (23, 24), (21, 29)],
                  [(20, 20), (16, 22)]]
        for crack in cracks:
            c.line(crack, f"{wall}.0")
            c.line([(x + 1, y + 1) for x, y in crack], f"{wall}.{top}")
            c.line(crack, f"{wall}.0")
        return c

    def detail_torch(self) -> Canvas:
        c = blank()
        metal, trim = self.roles["metal"], self.roles["trim"]
        fill(c, 13, 19, 18, 23, f"{metal}.2")
        hline(c, 13, 18, 19, f"{metal}.3")
        hline(c, 13, 18, 23, f"{metal}.1")
        fill(c, 15, 10, 16, 20, f"{trim}.2")
        vline(c, 15, 10, 20, f"{trim}.3")
        fill(c, 14, 15, 17, 16, f"{metal}.3")
        hline(c, 14, 17, 16, f"{metal}.1")
        self.flame(c, 15, 2)
        hline(c, 14, 19, 24, "shadow")
        return c

    @staticmethod
    def flame(c: Canvas, x: int, y: int, ramp: str = "fire") -> None:
        c.stamp(x - 2, y, ["..a...", ".aba..", ".abba.", "abccba", "abcdcb", "abddcb", ".bccb.", "..aa.."],
                {"a": f"{ramp}.1", "b": f"{ramp}.2", "c": f"{ramp}.3", "d": f"{ramp}.4"})

    # ================================================================ interior

    def inner_texture(self, c: Canvas, part: str) -> None:
        """Default inner wall: the wall ramp, two steps darker and flat."""
        inner = self.roles["inner"]
        fill(c, 0, 0, S - 1, S - 1, f"{inner}.3")
        for x in range(S):
            if h01(self.name, "inner", x // 8) < 0.5:
                vline(c, x, 6, S - 1, f"{inner}.3")

    def inner_wall(self, col: str) -> Canvas:
        c = blank()
        self.inner_texture(c, "wall")
        trim = self.roles["trim"]
        fill(c, 0, 0, S - 1, 3, f"{trim}.1")
        hline(c, 0, S - 1, 0, f"{trim}.0")
        hline(c, 0, S - 1, 3, f"{trim}.2")
        darken(c, 0, 4, S - 1, 4, 1)
        self.inner_side(c, col)
        return c

    def inner_base(self, col: str) -> Canvas:
        c = blank()
        self.inner_texture(c, "base")
        trim = self.roles["trim"]
        for x in range(S):
            fill(c, x, 8, x, 28, f"{trim}.1" if x % 8 == 7 else f"{trim}.3" if x % 8 == 0 else f"{trim}.2")
        hline(c, 0, S - 1, 6, f"{trim}.3")
        hline(c, 0, S - 1, 7, f"{trim}.1")
        fill(c, 0, 29, S - 1, 30, f"{trim}.1")
        hline(c, 0, S - 1, 31, f"{trim}.0")
        self.inner_side(c, col)
        return c

    def inner_side(self, c: Canvas, col: str) -> None:
        """Where the back wall meets a side wall: a dark band (the side wall's edge)."""
        if col == "mid":
            return
        trim = self.roles["trim"]
        xs = (0, 1, 2) if col == "left" else (S - 1, S - 2, S - 3)
        for i, x in enumerate(xs):
            vline(c, x, 0, S - 1, f"{trim}.{0 if i < 2 else 1}")
        darken(c, xs[2] + (1 if col == "left" else -1), 0, xs[2] + (1 if col == "left" else -1), S - 1, 1)


# ==================================================================== shared shapes

def circle_mask(cx: float, cy: float, r: float) -> set[tuple[int, int]]:
    return {(x, y) for y in range(int(cy - r - 1), int(cy + r + 2)) for x in range(int(cx - r - 1), int(cx + r + 2))
            if (x - cx) ** 2 + (y - cy) ** 2 <= r * r}


def lens(c: Canvas, cx: float, cy: float, r: float, ring: str, glass: str, ring_w: int = 2) -> None:
    """A round window: a metal or stone ring lit on the top left, glass with a
    reflection in the top left and the dark side bottom right."""
    outer = circle_mask(cx, cy, r)
    inner = circle_mask(cx, cy, r - ring_w)
    for x, y in outer - inner:
        lit = (x - cx) + (y - cy) < 0
        c.set(x, y, f"{ring}.{3 if lit else 1}")
    outline_shape(c, outer, f"{ring}.0")
    for x, y in inner:
        d = (x - cx) + (y - cy)
        c.set(x, y, f"{glass}.{1 if d > r * 0.5 else 2}")
    for x, y in inner:  # reflection: a short arc in the top left
        if (x - cx) ** 2 + (y - cy) ** 2 >= (r - ring_w - 1.6) ** 2 and (x - cx) < -0.5 and (y - cy) < -0.5:
            c.set(x, y, f"{glass}.3")
    c.set(round(cx - r * 0.25), round(cy - r * 0.25), f"{glass}.4")


def vertical_planks(c: Canvas, widths: list[int], paint, x0: int = 0, y0: int = 0, y1: int = S - 1) -> None:
    """Boards side by side; paint(i) gives the ramp and base index of board i.
    Each board: lit left edge, dark right edge (the gap)."""
    x = x0
    for i, w in enumerate(widths):
        ramp, base = paint(i)
        for dx in range(w):
            name = f"{ramp}.{base + 1}" if dx == 0 else f"{ramp}.{max(0, base - 2)}" if dx == w - 1 else f"{ramp}.{base}"
            for y in range(y0, y1 + 1):
                c.set((x + dx) % S, y, name)
        x += w
