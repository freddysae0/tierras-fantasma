"""Generator of the whole buildings (catalog section 3.6).

    python tools/art/gen_building.py [race]

Writes art/sprites/building/<race>/<type>.sprite (building.<race>@<type>) for
the 8 races and the 8 types that shared/data/world_objects.json names, the
towers, tents and ruins that belong to nobody, and the 8 dungeon entrances
(gen_building_entrance.py).

An architect is a race: how its roofs, wings and towers look and what it hangs
on its walls. The types (house, inn, temple…) are plans that any architect can
build; one that wants a different plan writes its own.
"""

from __future__ import annotations

import json
import math
import sys

import gen_building_lib as lib
from gen_building_lib import (S, Kit, awning, banner, battlements, compose, cone, counter, dome, door, flat_roof, front_wing,
                              gate, ground, ground_shadow, layer, outline, pennant, pole, prop, put, rect, round_body,
                              save, shade_column, shaped_roof, signboard, slanted, swap, tint, wall, window)
from gen_building_ornaments import *  # noqa: F403  (the ornaments are this file's vocabulary)
from gen_build_style import top_index
from sprite import REPO

TYPES = ("house_small", "house_large", "inn", "workshop", "shop", "hall", "tower", "temple")


def footprints() -> dict[str, tuple[int, int] | None]:
    data = json.loads((REPO / "shared" / "data" / "world_objects.json").read_text(encoding="utf-8"))
    return {o["art"]: tuple(o["footprint"]) if "footprint" in o else None
            for o in data["objects"] if o.get("art", "").startswith("building.")}


class Architect:
    race = ""
    trim = "wood"            # boards of the wings and frames of the signs
    board = "bld_plaster.4"  # face of the signs
    frame = "rock"           # around the big doors
    wood = "wood"            # the big doors
    cloth, plain = "prop_red", "prop_white"
    flag = "prop_red"
    gable = "tri"
    variant = ""             # another set of roof pieces
    pointed = False
    turret_window = True
    craft = ("props", "forge", 6, 26)   # what is under the roof of the workshop: folder, name, x, foot
    yard = ("barrel/closed", "sack/a")  # what stands by the inn

    def __init__(self) -> None:
        self.kit = Kit.of(self.race)

    # ---- how a race builds

    def roof(self, c, x, eaves, w, h) -> None:
        flat_roof(c, self.kit, x, eaves, w, max(2, round(h / S)), self.variant)

    def body(self, c, x, base, w, rows, roof_h, storeys=()) -> int:
        """A plain part of the building; returns the y of the eaves."""
        wall(c, self.kit, x, base, w, rows, storeys=storeys)
        eaves = base - rows * S
        self.roof(c, x - 4, eaves + 2, w + 8, roof_h)
        return eaves

    def wing(self, c, cx, base, w, rows, rise, depth) -> int:
        return front_wing(c, self.kit, cx, base, w, rows, rise, depth, self.gable, self.trim, self.variant)

    def spire(self, c, cx, bottom, r, h) -> None:
        cone(c, self.kit, cx, bottom, r, h, 1.0, variant=self.variant)

    def turret(self, c, cx, base, r, h, roof) -> None:
        round_body(c, self.kit, cx, base, r, h)
        self.spire(c, cx, base - h + 4, r + 6, roof)

    def chimney(self, c, x, y) -> None:
        compose(c, self.kit.pieces["chimney"], x - 16, y - 32)

    def lamp(self, c, x, y) -> None:
        compose(c, self.kit.pieces["detail_torch"], x - 16, y)

    def emblem(self, c, cx, cy) -> None:
        """The sign of the faith, over the door of the temple."""

    def top(self, c, cx, y) -> None:
        """What crowns the temple."""

    def decor(self, c, kind, base) -> None:
        """What only this race adds to a type of building."""

    # ---- the types

    def house_small(self, c, base, cx) -> None:
        eaves = self.body(c, cx - 58, base, 116, 2, 76)
        self.chimney(c, cx + 34, eaves - 24)
        door(c, self.kit, cx - 20, base)
        window(c, self.kit, cx + 24, base - 58, "a")

    def house_large(self, c, base, cx) -> None:
        eaves = self.body(c, cx - 88, base - 10, 176, 2, 92)
        self.chimney(c, cx + 62, eaves - 34)
        window(c, self.kit, cx + 62, base - 68, "b")
        door(c, self.kit, cx + 24, base - 10)
        self.wing(c, cx - 42, base, 84, 3, 44, 52)
        shade_column(c, cx, base - 74, base - 10)
        window(c, self.kit, cx - 60, base - 58, "a")
        window(c, self.kit, cx - 26, base - 58, "a")
        window(c, self.kit, cx - 42, base - 98, "b")

    def inn(self, c, base, cx) -> None:
        k = self.kit
        low = self.body(c, cx + 6, base - 8, 114, 2, 76)
        self.chimney(c, cx + 96, low - 26)
        eaves = self.body(c, cx - 120, base, 150, 4, 92, storeys=(2,))
        shade_column(c, cx + 30, base - 72, base - 8, 7)
        self.chimney(c, cx - 96, eaves - 40)
        door(c, k, cx - 44, base)
        window(c, k, cx - 88, base - 58, "a", True)
        window(c, k, cx, base - 58, "a", True)
        for x in (-92, -44, 4):
            window(c, k, cx + x, base - 116, "b", x != -44)
        window(c, k, cx + 64, base - 66, "a", True)
        window(c, k, cx + 98, base - 66, "a", True)
        if self.race != "human":                     # its balcony is there
            self.lamp(c, cx - 68, base - 72)
        signboard(c, cx + 31, base - 96, "mug", self.trim, self.board)
        for i, name in enumerate(self.yard):
            compose(c, prop("props", name), cx + 58 + i * 24, base - 30)

    def workshop(self, c, base, cx) -> None:
        k = self.kit
        right = cx + 92
        self.body(c, cx + 4, base - 34, 88, 2, 64)               # the shed: only its roof is seen
        rect(c, cx + 8, base - 70, 80, 62, "bld_gloom.1")
        rect(c, cx + 8, base - 70, 80, 12, "bld_gloom.0")
        folder, name, x, foot = self.craft
        compose(c, prop(folder, name), cx + 4 + x, base - 64 - 8 + foot - 22)
        for x in (cx + 5, right - 6):
            pole(c, x, base - 72, base - 2, self.trim, 5)
        rect(c, cx + 4, base - 75, 90, 5, f"{self.trim}.2")
        rect(c, cx + 4, base - 75, 90, 1, f"{self.trim}.4")
        eaves = self.body(c, cx - 90, base, 96, 3, 80)
        self.chimney(c, cx - 62, eaves - 30)
        door(c, k, cx - 24, base)
        window(c, k, cx - 64, base - 58, "b")
        signboard(c, cx + 6, base - 92, "hammer", self.trim, self.board)
        compose(c, prop("props", "crate/b"), cx - 84, base - 28)

    def shop(self, c, base, cx) -> None:
        k = self.kit
        eaves = self.body(c, cx - 74, base, 148, 3, 84)
        self.chimney(c, cx + 52, eaves - 32)
        rect(c, cx - 62, base - 56, 84, 40, "bld_gloom.1")
        rect(c, cx - 62, base - 56, 84, 10, "bld_gloom.0")
        rect(c, cx - 64, base - 58, 88, 2, f"{self.trim}.1")
        counter(c, cx - 66, base, 92, self.trim if self.trim != "bld_whitestone" else "wood")
        awning(c, cx - 70, base - 76, 100, 18, self.cloth, self.plain)
        door(c, k, cx + 48, base)
        signboard(c, cx + 22, base - 98, "bag", self.trim, self.board)

    def hall(self, c, base, cx) -> None:
        k = self.kit
        self.body(c, cx - 134, base - 8, 268, 3, 96)
        for side in (-1, 1):
            window(c, k, cx + side * 82, base - 70, "a")
            self.turret(c, cx + side * 132, base, 24, 118, 62)
            if self.turret_window:
                window(c, k, cx + side * 132, base - 92, "b")
        self.wing(c, cx, base, 112, 4, 60, 74)
        shade_column(c, cx + 56, base - 104, base - 8, 7)
        self.great_door(c, cx, base, 44, 60)
        window(c, k, cx, base - 116, "b", True)
        for side in (-1, 1):
            banner(c, cx + side * 40 - 7, base - 104, 14, 52, self.flag)

    def great_door(self, c, cx, base, w, h) -> None:
        gate(c, self.kit, cx, base, w, h, self.frame, self.wood, self.pointed)
        for i, (half, lv) in enumerate(((w // 2 + 8, 4), (w // 2 + 12, 3))):
            rect(c, cx - half, base + i * 4, half * 2, 3, f"{self.frame}.{lv}")
            rect(c, cx - half, base + i * 4 + 3, half * 2, 1, f"{self.frame}.1")

    def tower(self, c, base, cx) -> None:
        k = self.kit
        round_body(c, k, cx, base, 44, 170)
        self.spire(c, cx, base - 166, 54, 84)
        door(c, k, cx, base - 0, step=True)
        window(c, k, cx, base - 104, "a")
        window(c, k, cx - 14, base - 152, "b", True)
        banner(c, cx + 14, base - 150, 14, 46, self.flag)

    def temple(self, c, base, cx) -> None:
        k = self.kit
        self.body(c, cx - 104, base - 10, 208, 2, 84)
        for side in (-1, 1):
            window(c, k, cx + side * 84, base - 68, "a", True)
        peak = self.wing(c, cx, base, 124, 4, 72, 60)
        shade_column(c, cx + 62, base - 74, base - 10, 7)
        self.great_door(c, cx, base, 38, 58)
        for side in (-1, 1):
            window(c, k, cx + side * 42, base - 62, "a", True)
        self.emblem(c, cx, base - 104)
        self.top(c, cx, peak)


# ------------------------------------------------------------------ the Seal

class Human(Architect):
    """Puerto Borondón: timber and whitewash. Thatch for the people, clay tiles for what matters."""
    race, cloth, flag = "human", "prop_blue", "prop_blue"

    def spire(self, c, cx, bottom, r, h):
        cone(c, self.kit, cx, bottom, r, h, 1.0, variant="tile@")
        pole(c, cx - 1, bottom - h - 10, bottom - h + 2, "iron", 2)

    def turret(self, c, cx, base, r, h, roof):
        stone_tower(c, cx, base, r, h)
        self.spire(c, cx, base - h + 4, r + 6, roof)

    def tower(self, c, base, cx):
        stone_tower(c, cx, base, 42, 108)
        wall(c, self.kit, cx - 52, base - 100, 104, 2)
        for i in range(-52, 52):                     # the overhang of the upper floor
            for j in range(6):
                tint(c, cx + i, base - 100 + j, -2)
        for x in (-50, -26, 0, 24, 48):
            rect(c, cx + x - 1, base - 101, 4, 6, "wood.2")
        cone(c, self.kit, cx, base - 160, 60, 84, 1.0, flat=True, variant="tile@")
        pole(c, cx - 1, base - 262, base - 240, "iron", 2)
        pennant(c, cx + 1, base - 262, "prop_blue", 20, 10)
        gate(c, self.kit, cx, base - 2, 26, 46, "bld_castle", "wood")
        for x in (-30, 0, 30):
            window(c, self.kit, cx + x, base - 156, "a", x == 0)
        banner(c, cx - 38, base - 92, 13, 40, "prop_blue")
        banner(c, cx + 25, base - 92, 13, 40, "prop_blue")

    def hall(self, c, base, cx):
        self.tiled(super().hall, c, base, cx)

    def inn(self, c, base, cx):
        self.tiled(super().inn, c, base, cx)

    def temple(self, c, base, cx):
        self.tiled(super().temple, c, base, cx)

    def tiled(self, plan, c, base, cx):
        self.variant = "tile@"
        plan(c, base, cx)
        self.variant = ""

    def emblem(self, c, cx, cy):
        rose_window(c, cx, cy, 15, "bld_castle", ("prop_blue.3", "prop_red.3", "prop_gold.4"))

    def top(self, c, cx, y):
        bell_gable(c, cx, y + 16, "bld_plaster", "bld_terracotta")
        cross(c, cx, y - 38, "prop_gold")

    def decor(self, c, kind, base):
        cx = c.width // 2
        if kind == "house_small":
            flower_box(c, cx + 24, base - 28)
            compose(c, self.kit.pieces["detail_vine"], cx - 62, base - 34)
        if kind == "house_large":
            flower_box(c, cx - 60, base - 28)
            flower_box(c, cx - 26, base - 28)
            compose(c, prop("props", "woodpile"), cx + 40, base - 32)
        if kind == "inn":
            balcony(c, cx - 116, base - 62, 142, "wood")
            flower_box(c, cx + 64, base - 36)


class Dwarf(Architect):
    """Hondaveta: granite blocks, runes and stepped gables. Low, wide and thick."""
    race, trim, frame, board = "dwarf", "bld_granite", "bld_granite", "bld_slate.2"
    cloth, plain, flag = "prop_gold", "bld_slate", "prop_gold"
    craft = ("props", "smelter", 12, 0)
    yard = ("barrel/closed", "barrel/open")

    def roof(self, c, x, eaves, w, h):
        rows = max(2, round(h / S))
        flat_roof(c, self.kit, x + 4, eaves, w - 8, rows)
        top = eaves - rows * S
        for x0 in (x, x + w - 14):                   # stepped walls at both ends
            for k in range(4):
                y0 = top - 6 + k * (rows * S // 4)
                self.block(c, x0, y0, 14, eaves - y0 + 2)

    def block(self, c, x, y, w, h):
        part = layer(c.width, c.height)
        for i in range(w):
            for j in range(h):
                lv = 5 if j < 2 else 4 if i < 2 else 1 if j % 12 == 11 or i == w - 1 else 3
                part.set(x + i, y + j, f"bld_granite.{lv}")
        outline(part)
        compose(c, part)

    def spire(self, c, cx, bottom, r, h):
        battlements(c, cx - r, bottom + 6, 2 * r, "bld_granite", 10, 9)

    def turret(self, c, cx, base, r, h, roof):
        self.square(c, cx, base, r + 4, h)

    def square(self, c, cx, base, r, h):
        """A square tower, wider at the foot."""
        rows = math.ceil(h / S)
        part = layer(c.width, c.height)
        wall(part, self.kit, cx - r, base, 2 * r, rows)
        for y in range(0, base - h):
            part.cells[y] = ["clear"] * c.width
        compose(c, part)
        for side in (-1, 1):
            x = cx - r - 3 if side < 0 else cx + r - 5
            self.block(c, x, base - 34, 8, 34)
        for i in range(2 * r):
            for j in range(4):
                tint(c, cx - r + i, base - h + 8 + j, -1)
        battlements(c, cx - r - 4, base - h + 8, 2 * r + 8, "bld_granite", 10, 9)

    def tower(self, c, base, cx):
        self.square(c, cx, base, 46, 156)
        self.square(c, cx + 6, base - 156, 28, 40)
        self.great_door(c, cx, base, 30, 46)
        rune_ring(c, cx, base - 96, 17)
        for side in (-1, 1):
            window(c, self.kit, cx + side * 30, base - 62, "a", True)
            banner(c, cx + side * 32 - 6, base - 138, 12, 50, "prop_gold", "bld_slate.1")

    def emblem(self, c, cx, cy):
        rune_ring(c, cx, cy, 18)

    def top(self, c, cx, y):
        self.block(c, cx - 15, y - 8, 30, 20)
        anvil = prop("props", "anvil")
        compose(c, swap(anvil, {"iron": "bld_brass", "wood": "bld_granite"}), cx - 16, y - 34)

    def decor(self, c, kind, base):
        cx = c.width // 2
        if kind in ("house_small", "house_large"):
            x = cx - 48 if kind == "house_small" else cx + 40
            compose(c, prop("props", "barrel/closed"), x - 14, base - 30)
        if kind == "temple":
            for side in (-1, 1):
                brazier(c, cx + side * 72, base + 2)
        if kind == "inn":
            for x in (-110, 20):
                self.block(c, cx + x - 5, base - 128, 10, 128)


class Elf(Architect):
    """Tír na Ceo: white stone, pointed arches and roofs of leaves that curve up into spires."""
    race, trim, frame, wood = "elf", "bld_whitestone", "bld_whitestone", "bld_elfleaf"
    cloth, plain, flag, gable, pointed = "prop_green", "prop_white", "prop_green", "ogive", True
    board = "bld_elfleaf.1"
    craft = ("props", "loom", 6, 26)
    yard = ("sack/b", "barrel/open")

    def roof(self, c, x, eaves, w, h):
        flare = 26
        def profile(t):
            edge = min(t, 1 - t) * w
            return h if edge > flare else 8 + (h - 8) * (edge / flare) ** 1.9
        shaped_roof(c, self.kit, x - 4, eaves, w + 8, profile, ridge="bld_whitestone")
        for side in (x + flare - 4, x + w - flare + 3):
            finial(c, side, eaves - h, 14, "bld_whitestone", "bld_glass.3")

    def spire(self, c, cx, bottom, r, h):
        cone(c, self.kit, cx, bottom, r, round(h * 1.35), 1.5)
        finial(c, cx, bottom - round(h * 1.35) + 3, 14, "bld_whitestone", "bld_glass.3")

    def tower(self, c, base, cx):
        round_body(c, self.kit, cx + 26, base - 8, 20, 120)
        self.spire(c, cx + 26, base - 122, 26, 40)
        window(c, self.kit, cx + 26, base - 100, "a", True)
        round_body(c, self.kit, cx - 10, base, 36, 176)
        ring(c, cx - 10, base - 112, 38, "bld_whitestone")
        self.spire(c, cx - 10, base - 174, 44, 76)
        self.great_door(c, cx - 10, base - 2, 26, 52)
        window(c, self.kit, cx - 10, base - 156, "a", True)
        window(c, self.kit, cx - 10, base - 104, "b")
        compose(c, self.kit.pieces["detail_vine"], cx - 48, base - 40)

    def emblem(self, c, cx, cy):
        crescent(c, cx, cy, 15)

    def top(self, c, cx, y):
        finial(c, cx, y + 4, 34, "bld_whitestone", "bld_glass.4", 5)

    def temple(self, c, base, cx):
        for side in (-1, 1):
            round_body(c, self.kit, cx + side * 84, base - 6, 20, 100)
            self.spire(c, cx + side * 84, base - 102, 27, 54)
            window(c, self.kit, cx + side * 84, base - 76, "a", True)
        super().temple(c, base, cx)

    def decor(self, c, kind, base):
        cx = c.width // 2
        for x in {"house_small": (cx + 50,), "house_large": (cx + 82, cx - 84), "inn": (cx + 118,),
                  "shop": (cx + 70,), "workshop": (cx - 90,)}.get(kind, ()):
            compose(c, self.kit.pieces["detail_vine"], x - 16, base - 40)
            compose(c, self.kit.pieces["detail_vine"], x - 12, base - 58)


class Gnome(Architect):
    """Alambique: brick, copper vaults, lenses, pipes and a chimney for every experiment."""
    race, trim, frame, board = "gnome", "copper", "bld_brass", "bld_verdigris.1"
    cloth, plain, flag, gable = "bld_verdigris", "prop_gold", "bld_verdigris", "round"
    craft = ("props", "alchemy_table", 6, 26)
    yard = ("barrel/closed", "crate/a")

    def roof(self, c, x, eaves, w, h):
        def profile(t):
            u = 2 * t - 1
            return 6 + (h - 6) * (1 - abs(u) ** 3.2) ** 0.5
        shaped_roof(c, self.kit, x, eaves, w, profile, ridge="bld_brass")
        for k in range(1, max(2, w // 56)):          # ribs of riveted brass over the vault
            i = k * w // max(2, w // 56)
            top = round(profile(i / w))
            for y in range(eaves - top, eaves - 6):
                c.set(x + i, y, "bld_brass.3")
                c.set(x + i + 1, y, "bld_brass.1")
                if (eaves - y) % 10 == 0:
                    c.set(x + i, y, "bld_brass.4")

    def spire(self, c, cx, bottom, r, h):
        dome(c, self.kit, cx, bottom, r, round(r * 0.95))
        finial(c, cx, bottom - round(r * 0.95) + 2, 16, "bld_brass", "bld_glass.3")

    def tower(self, c, base, cx):
        round_body(c, self.kit, cx, base, 44, 142)
        ring(c, cx, base - 72, 46, "bld_brass")
        ring(c, cx, base - 136, 47, "bld_brass")
        dome(c, self.kit, cx, base - 140, 47, 50)
        telescope(c, cx + 6, base - 176)
        self.great_door(c, cx, base, 28, 46)
        clock_face(c, cx, base - 104, 20)
        pipe(c, cx - 46, base - 4, base - 130)
        gear(c, cx + 36, base - 62, 11)
        gear(c, cx + 24, base - 48, 7)

    def emblem(self, c, cx, cy):
        lens(c, cx, cy, 17)

    def top(self, c, cx, y):
        orrery(c, cx, y - 14)

    def decor(self, c, kind, base):
        cx = c.width // 2
        if kind == "house_large":
            pipe(c, cx + 84, base - 12, base - 92)
        if kind == "inn":
            pipe(c, cx - 118, base - 4, base - 150)
            clock_face(c, cx - 44, base - 100, 12)
        if kind == "workshop":
            gear(c, cx - 76, base - 80, 11)
            gear(c, cx - 60, base - 88, 7)
        if kind == "hall":
            clock_face(c, cx, base - 134, 15)
            gear(c, cx - 88, base - 96, 9)
            gear(c, cx + 88, base - 96, 9)
        if kind == "shop":
            pipe(c, cx - 72, base - 80, base - 130)


# ------------------------------------------------------------------ the Veil

class Orc(Architect):
    """Gorthul: volcanic stone under hides stretched over poles, bones and tusks."""
    race, trim, frame, board = "orc", "bld_hide", "bld_bone", "bld_hide.4"
    cloth, plain, flag = "bld_cloth", "bld_hide", "bld_cloth"
    craft = ("props", "forge", 6, 26)
    yard = ("barrel/open", "sack/a")

    def roof(self, c, x, eaves, w, h):
        peaks = max(1, round(w / 74))
        def profile(t):
            u = abs(((t * peaks) % 1) - 0.5) * 2      # 0 on a pole, 1 between two
            edge = min(1.0, min(t, 1 - t) * w / 22)
            return 10 + (h - 10) * (1 - 0.52 * u ** 0.75) * (0.35 + 0.65 * edge ** 0.8)
        for k in range(peaks):
            px, top = round(x + (k + 0.5) * w / peaks), eaves - round(h)
            slanted(c, px - 9, top - 14, px + 5, top + 14, "wood", 3)
            slanted(c, px + 7, top - 16, px - 5, top + 14, "wood", 3)
        shaped_roof(c, self.kit, x, eaves, w, profile, sag=6)
        for k in range(peaks):
            px, top = round(x + (k + 0.5) * w / peaks), eaves - round(h)
            rect(c, px - 5, top + 1, 11, 3, "bld_bone.3")
            rect(c, px - 5, top + 4, 11, 1, "bld_bone.1")

    def spire(self, c, cx, bottom, r, h):
        for dx in (-8, 6):
            slanted(c, cx + dx * 2, bottom - h - 14, cx - dx // 2, bottom - h + 12, "wood", 3)
        cone(c, self.kit, cx, bottom, r, h, 0.8)

    def tower(self, c, base, cx):
        round_body(c, self.kit, cx, base, 46, 130)
        rect(c, cx - 56, base - 132, 112, 8, "wood.3")
        rect(c, cx - 56, base - 125, 112, 2, "wood.1")
        for x in range(-54, 54, 12):
            spike(c, cx + x + 4, base - 132, 18, "wood")
        cone(c, self.kit, cx, base - 150, 40, 64, 0.8)
        for x in (-36, 33):
            pole(c, cx + x, base - 156, base - 132, "wood", 4)
        for dx in (-8, 6):
            slanted(c, cx + dx * 2, base - 228, cx - dx // 2, base - 204, "wood", 3)
        self.great_door(c, cx, base, 34, 48)
        skull(c, cx, base - 82, 2)
        banner(c, cx - 38, base - 116, 14, 56, "bld_cloth", "bld_bone.4")
        banner(c, cx + 24, base - 116, 14, 56, "bld_cloth", "bld_bone.4")

    def great_door(self, c, cx, base, w, h):
        super().great_door(c, cx, base, w, h)
        tusk(c, cx - w // 2 - 8, base, h + 14, 1)
        tusk(c, cx + w // 2 + 8, base, h + 14, -1)

    def emblem(self, c, cx, cy):
        skull(c, cx, cy + 4, 3)

    def top(self, c, cx, y):
        brazier(c, cx, y + 8)

    def decor(self, c, kind, base):
        cx = c.width // 2
        if kind == "house_large":
            skull(c, cx - 42, base - 124, 1)
        if kind in ("house_small", "shop"):
            spike_row(c, cx + (36 if kind == "house_small" else 66), base, 3)
        if kind == "hall":
            skull(c, cx, base - 146, 2)
            for side in (-1, 1):
                spike_row(c, cx + side * 98 - 16, base - 2, 4)
        if kind == "inn":
            spike_row(c, cx + 26, base, 3)


class Troll(Architect):
    """Buss: logs and boulders under turf. From behind, the houses are hills."""
    race, trim, frame, board = "troll", "wood", "rock", "wood.4"
    cloth, plain, flag, gable = "bld_moss", "prop_burlap", "bld_moss", "hull"
    craft = ("props", "tanning_rack", 4, 26)
    turret_window = False
    yard = ("barrel/open", "sack/b")

    def roof(self, c, x, eaves, w, h):
        def profile(t):
            u = abs(2 * t - 1)
            bump = 3 * math.sin(t * 17 + w) + 2 * math.sin(t * 31)
            return 12 + (h - 12) * (1 - u ** 2.6) ** 0.55 + bump * (1 - u)
        shaped_roof(c, self.kit, x - 6, eaves + 6, w + 12, profile)
        mushrooms(c, x + round(w * 0.24), eaves - round(h * 0.42))
        for i in range(8, w - 4, 11):                # grass that hangs over the edge
            for j in range(3 + (i * 7) % 5):
                c.set(x + i, eaves + 5 + j, "bld_moss.3")
                c.set(x + i + 1, eaves + 4 + j, "bld_moss.2")
        boulder(c, x + round(w * 0.78), eaves - round(profile(0.78)) + 10, 9, 6)

    def spire(self, c, cx, bottom, r, h):
        shaped_roof(c, self.kit, cx - r, bottom + 6, 2 * r, lambda t: 8 + (h * 0.62) * (1 - abs(2 * t - 1) ** 2.2) ** 0.6)

    def turret(self, c, cx, base, r, h, roof):
        standing_stone(c, cx, base, 2 * r, h + 34)

    def tower(self, c, base, cx):
        wall(c, self.kit, cx - 44, base, 88, 5)
        self.spire(c, cx, base - 158, 56, 90)
        mushrooms(c, cx - 16, base - 196)
        rect(c, cx - 56, base - 104, 112, 7, "wood.3")
        rect(c, cx - 56, base - 97, 112, 3, "wood.1")
        for x in range(-54, 56, 13):
            pole(c, cx + x, base - 118, base - 102, "wood", 3)
        rect(c, cx - 56, base - 120, 112, 3, "wood.4")
        self.great_door(c, cx, base, 34, 50)
        window(c, self.kit, cx - 24, base - 150, "b", True)
        window(c, self.kit, cx + 24, base - 150, "b", True)
        for side in (-1, 1):
            boulder(c, cx + side * 46, base - 4, 13, 10)

    def emblem(self, c, cx, cy):
        triskel(c, cx, cy, 17)

    def top(self, c, cx, y):
        mushrooms(c, cx + 18, y + 8)

    def temple(self, c, base, cx):
        super().temple(c, base, cx)
        for side in (-1, 1):
            standing_stone(c, cx + side * 78, base, 24, 74)

    def decor(self, c, kind, base):
        cx = c.width // 2
        spots = {"house_small": (54,), "house_large": (84, -84), "inn": (116, -120), "shop": (72,), "workshop": (-88,)}
        for x in spots.get(kind, ()):
            boulder(c, cx + x, base - 3, 12, 9)


class Goblin(Architect):
    """Las Siete: a market that grew floors. Painted planks, awnings, lanterns and nothing straight."""
    race, trim, frame, board = "goblin", "bld_ochre", "bld_ochre", "prop_white.4"
    cloth, plain, flag, wood = "bld_cloth", "bld_canvas", "prop_gold", "bld_cloth"
    craft = ("props", "workbench", 6, 26)
    yard = ("crate/a", "crate/b")

    def roof(self, c, x, eaves, w, h):
        low = h * 0.5
        shaped_roof(c, self.kit, x, eaves, w, lambda t: low + 5 * math.sin(t * 9))
        x1, w1 = x + round(w * 0.22), round(w * 0.5)
        peak = 0.36
        def tent(t):
            u = t / peak if t < peak else (1 - t) / (1 - peak)
            return 4 + (h * 0.62) * u ** 0.85
        swapped = layer(c.width, c.height)
        shaped_roof(swapped, self.kit, x1, eaves - round(low) + 6, w1, tent)
        compose(c, swap(swapped, {"bld_cloth": "prop_blue" if w % 3 else "prop_green"}))
        px, top = x1 + round(w1 * peak), eaves - round(low) + 2 - round(h * 0.62)
        pole(c, px - 1, top - 14, top + 4, "bld_ochre", 2)
        pennant(c, px + 1, top - 14, "prop_gold", 14, 8)

    def spire(self, c, cx, bottom, r, h):
        cone(c, self.kit, cx, bottom, r, h, 0.85)
        pole(c, cx - 1, bottom - h - 12, bottom - h + 3, "bld_ochre", 2)
        pennant(c, cx + 1, bottom - h - 12, "prop_gold", 14, 8)

    def tower(self, c, base, cx):
        rows = ((0, 96, 2), (-7, 78, 2), (6, 58, 1))
        y = base
        for k, (dx, w, n) in enumerate(rows):       # boxes piled up, each one a bit to a side
            wall(c, self.kit, cx + dx - w // 2, y, w, n, shaded=False)
            if k:
                for i in range(-w // 2 - 4, w // 2 + 4):
                    for j in range(4):
                        c.set(cx + dx + i, y + j, f"bld_ochre.{3 if j < 2 else 1}")
            y -= n * S
        cone(c, self.kit, cx + 6, y + 6, 40, 56, 0.85, flat=True)
        pole(c, cx + 5, y - 66, y - 46, "bld_ochre", 2)
        pennant(c, cx + 7, y - 66, "prop_gold", 18, 10)
        awning(c, cx - 45, base - 78, 74, 12, "prop_blue", "bld_canvas", 9)
        door(c, self.kit, cx + 22, base)
        window(c, self.kit, cx - 20, base - 60, "b")
        window(c, self.kit, cx - 26, base - 118, "a", True)
        window(c, self.kit, cx + 12, base - 118, "b")
        window(c, self.kit, cx + 6, base - 160, "a", True)
        ladder(c, cx + 34, base - 122, base - 64)
        for x, yy in ((-46, -132), (36, -150)):
            lantern(c, cx + x, base + yy)

    def turret(self, c, cx, base, r, h, roof):
        wall(c, self.kit, cx - r, base, 2 * r, h // S)
        self.spire(c, cx, base - (h // S) * S + 4, r + 8, roof)

    def emblem(self, c, cx, cy):
        coin(c, cx, cy, 19)

    def top(self, c, cx, y):
        lantern(c, cx, y - 6)

    def decor(self, c, kind, base):
        cx = c.width // 2
        spans = {"inn": (-116, 28, -124), "hall": (-128, -62, -92), "temple": (-100, -64, -70), "house_large": (4, 84, -66),
                 "shop": (-70, 70, -92)}
        if kind in spans:
            x0, x1, y = spans[kind]
            bunting(c, cx + x0, cx + x1, base + y)
            if kind in ("hall", "temple"):
                bunting(c, cx - x1, cx - x0, base + y)
        for x, y in {"house_small": ((52, -66),), "inn": ((26, -60), (114, -70)), "workshop": ((88, -66),)}.get(kind, ()):
            lantern(c, cx + x, base + y)


class Undead(Architect):
    """Último Puerto: every house was a ship. Hulls turned over, torn sails and green lamps."""
    race, trim, frame, board = "undead", "bld_shipwood", "bld_shipwood", "bld_sail.3"
    cloth, plain, flag, gable, wood = "bld_sail", "bld_shipwood", "bld_sail", "hull", "bld_shipwood"
    craft = ("props", "drying_rack", 4, 26)
    turret_window = False
    yard = ("barrel/open", "crate/b")

    def roof(self, c, x, eaves, w, h):
        def profile(t):                              # a hull upside down: the stern straight, the bow long
            if t < 0.07:
                return 14 + (h * 0.92 - 14) * (t / 0.07) ** 0.6
            u = (t - 0.07) / 0.93
            return 8 + (h - 8) * (0.92 + 0.12 * u) * (1 - u ** 4.2) ** 0.62
        shaped_roof(c, self.kit, x - 4, eaves, w + 10, profile, ridge="bld_shipwood")
        for k in range(1, 4):                        # the planking follows the hull
            for i in range(8, w - 2):
                t = i / (w + 10)
                y = eaves - round(profile(t) * k / 4)
                c.set(x - 4 + i, y, "wood.0")
                if opaque_at(c, x - 4 + i, y - 1):
                    tint(c, x - 4 + i, y - 1, 1)

    def spire(self, c, cx, bottom, r, h):
        """The lamp of a lighthouse."""
        rect(c, cx - r + 2, bottom - 4, 2 * r - 4, 5, "bld_shipwood.3")
        rect(c, cx - r + 2, bottom, 2 * r - 4, 2, "bld_shipwood.1")
        half = max(7, r // 2)
        rect(c, cx - half, bottom - 26, 2 * half, 22, "bld_ghost.2")
        rect(c, cx - half + 3, bottom - 22, 2 * half - 6, 15, "bld_ghost.4")
        for i in range(-half, half + 1, max(4, half // 2)):
            pole(c, cx + i - 1, bottom - 27, bottom - 4, "bld_shipwood", 2)
        cone(c, self.kit, cx, bottom - 24, half + 6, h // 2, 1.0, flat=True)

    def tower(self, c, base, cx):
        round_body(c, self.kit, cx, base, 42, 150)
        for y in (56, 108):
            ring(c, cx, base - y, 43, "bld_sail")
        self.spire(c, cx, base - 146, 50, 72)
        self.great_door(c, cx, base, 28, 48)
        window(c, self.kit, cx - 12, base - 96, "a", True)
        window(c, self.kit, cx + 14, base - 140, "a", True)
        compose(c, self.kit.pieces["detail_vine"], cx - 52, base - 96)

    def turret(self, c, cx, base, r, h, roof):
        mast(c, cx, base, h + 64, span=26)

    def emblem(self, c, cx, cy):
        ghost_bell(c, cx, cy)

    def top(self, c, cx, y):
        mast(c, cx, y + 12, 66, small=True)

    def decor(self, c, kind, base):
        cx = c.width // 2
        if kind in ("inn", "house_large"):
            x = cx + 78 if kind == "inn" else cx + 44
            mast(c, x, base - 130, 74, small=True)
        hang = {"house_small": (-56, -60), "house_large": (86, -70), "inn": (118, -68), "shop": (70, -84), "workshop": (-88, -84),
                "temple": (100, -70)}
        if kind in hang:
            x, y = hang[kind]
            compose(c, swap(self.kit.pieces["detail_vine"], {}), cx + x - 16, base + y)


ARCHITECTS = (Human, Dwarf, Elf, Gnome, Orc, Troll, Goblin, Undead)


# ------------------------------------------------------------------ nobody's buildings

def castle_tower(round_: bool):
    c, base, cx = ground((3, 3), 210)
    if round_:
        stone_tower(c, cx, base, 42, 150)
        ring(c, cx, base - 128, 44, "bld_castle")
        crown = prop("build", "tower_round/top")
        compose(c, crown, cx - 48, base - 150 - 50)
    else:
        mid = prop("build", "tower_square/mid")
        for y in (64, 128, 170):
            compose(c, mid, cx - 48, base - y)
        compose(c, prop("build", "tower_square/top"), cx - 48, base - 170 - 48)
    gate(c, None, cx, base - 1, 24, 42, "bld_castle", "wood")
    for y in (86, 126):
        rect(c, cx - 1, base - y, 3, 16, "bld_gloom.0")
        rect(c, cx - 3, base - y + 6, 7, 3, "bld_gloom.0")
        rect(c, cx - 2, base - y + 17, 5, 1, "bld_castle.5")
    ground_shadow(c, base)
    return c


def tent(ramp: str, plain: str, metal: str):
    """The field tent of a captain, with its two ends pegged to the ground."""
    c, base, cx = ground((4, 3), 150)
    part = layer(c.width, c.height)
    top, eaves = base - 116, base - 40
    for i in range(-62, 62):
        t = abs(i + 0.5) / 62
        roof = top + (eaves - top) * t ** 0.72
        foot = base - round(8 * (1 - math.sqrt(1 - t * t)))
        for y in range(round(roof), foot):
            band = int((math.asin((i + 0.5) / 62) / math.pi + 0.5) * 11)
            r = ramp if band % 2 == 0 else plain
            lv = 4 if t < 0.8 and i < -8 else 3 if i < 24 else 2
            if y > eaves + 4:
                lv -= 1
            part.set(cx + i, y, f"{r}.{min(lv, top_index(r))}")
    outline(part, -2)
    compose(c, part)
    for i in range(-62, 62):                          # the valance between roof and wall
        t = abs(i + 0.5) / 62
        y = eaves + 2 + round(6 * math.sqrt(1 - t * t)) - 2
        for j in range(7 - (abs((i + 62) % 10 - 5))):
            c.set(cx + i, y + j, f"{metal}.{4 if j < 2 else 3}")
        for j in range(8, 12):
            tint(c, cx + i, y + j, -1)
    for y in range(-46, 0):                           # the way in
        half = (y + 48) * 0.36
        for x in range(round(-half), round(half) + 1):
            c.set(cx + x, base + y, "bld_gloom.0" if y < -14 else "bld_gloom.1")
        for k in range(3):
            c.set(cx + round(-half) - k, base + y, f"{metal}.{4 - k}")
            c.set(cx + round(half) + k, base + y, f"{metal}.{3 - k}")
    pole(c, cx - 1, top - 22, top + 4, "wood", 3)
    pennant(c, cx + 2, top - 22, ramp, 24, 12)
    for side in (-1, 1):
        rope(c, cx + side * 56, eaves + 2, cx + side * 74, base + 2)
        rect(c, cx + side * 74 - 1, base - 4, 3, 7, "wood.3")
    ground_shadow(c, base)
    return c


def crumble(c, x0: int, w: int, height, base: int, texture, seed: int) -> None:
    """A broken wall: what is left of it, with an uneven top."""
    part = layer(c.width, c.height)
    for i in range(w):
        step = (i // 9 * 7 + seed) % 5
        h = round(height(i / w) + step * 3)
        for v in range(h):
            part.set(x0 + i, base - 1 - v, texture.get(i % S, S - 1 - v % S))
        if h > 3:
            part.set(x0 + i, base - h, "bld_castle.5")
            part.set(x0 + i, base - h + 1, "bld_castle.4")
    outline(part, -2)
    compose(c, part)


def ruin(kind: str):
    from gen_build import masonry
    from canvas import Canvas
    block = Canvas(S, S, "bld_castle.3")
    masonry(block, "bld_castle", "ruin", [8, 8, 8, 8], (9, 15), tones=(2, 3, 3), hi=4, lo=1, mortar=1, chips=0.3)
    vine = Kit.of("human").pieces["detail_vine"]
    if kind == "house":
        c, base, cx = ground((5, 3), 130)
        crumble(c, cx - 66, 132, lambda t: 96 - 70 * abs(t - 0.2) ** 0.6 - 26 * (t > 0.62), base - 46, block, 2)
        rect(c, cx - 60, base - 46, 120, 40, "dirt.2")
        for x, y, w in ((-40, -36, 30), (6, -28, 40), (-20, -18, 24)):
            rect(c, cx + x, base + y, w, 3, "wood.2")
            rect(c, cx + x, base + y + 3, w, 1, "wood.0")
        for x, y in ((30, -34), (-50, -20), (40, -16)):
            boulder(c, cx + x, base + y, 7, 5)
        slanted(c, cx - 30, base - 44, cx + 30, base - 104, "wood", 5)
        slanted(c, cx + 10, base - 42, cx - 28, base - 92, "wood", 4)
        crumble(c, cx - 76, 14, lambda t: 78, base, block, 1)
        crumble(c, cx + 62, 14, lambda t: 40, base, block, 3)
        crumble(c, cx - 76, 58, lambda t: 58 - 34 * t, base, block, 1)
        crumble(c, cx + 14, 62, lambda t: 12 + 24 * t, base, block, 4)
        for x, y in ((-78, -60), (46, -44), (-54, -40)):
            compose(c, vine, cx + x, base + y)
    elif kind == "tower":
        c, base, cx = ground((3, 3), 180)
        stone_tower(c, cx, base, 40, 150)
        for i in range(-44, 44):                     # bitten off
            top = base - 150 + round(20 + 0.5 * (i // 7 * 7 + 40) + (i // 7 % 3) * 7)
            for y in range(0, top):
                c.set(cx + i, y, "clear")
            for j, lv in enumerate((5, 4)):
                if opaque_at(c, cx + i, top + j):
                    c.set(cx + i, top + j, f"bld_castle.{lv}")
        for y in range(-86, -48):
            half = 9 - abs(y + 66) * 0.4 + (y % 3)
            for x in range(round(-half), round(half)):
                c.set(cx + 14 + x, base + y, "bld_gloom.0")
        gate(c, None, cx - 8, base - 1, 22, 38, "bld_castle", "wood", open_=True)
        for x, y in ((38, -2), (26, 2), (-40, 0)):
            boulder(c, cx + x, base + y, 9, 6)
        for x, y in ((-40, -72), (-34, -48), (8, -40)):
            compose(c, vine, cx + x, base + y)
    else:
        c, base, cx = ground((3, 2), 110)
        crumble(c, cx - 46, 24, lambda t: 96, base, block, 1)
        crumble(c, cx + 22, 24, lambda t: 78, base, block, 3)
        for i in range(-24, 25):
            t = i / 24
            y = base - 66 - round(26 * math.sqrt(1 - t * t))
            if i < 14:
                for j in range(-14, 1):
                    c.set(cx + i, y + j, f"bld_castle.{5 if j < -12 else 4 if j < -10 else 1 if j == 0 or i % 9 == 0 else 3}")
        for x, y in ((-46, -40), (18, -44), (-40, -88)):
            compose(c, vine, cx + x, base + y)
        boulder(c, cx + 6, base + 2, 8, 6)
    ground_shadow(c, base)
    return c


# ------------------------------------------------------------------ writing

def build(architect: Architect, kind: str, footprint: tuple[int, int]) -> lib.Canvas:
    c, base, cx = ground(footprint, 330)
    getattr(architect, kind)(c, base, cx)
    architect.decor(c, kind, base)
    ground_shadow(c, base)
    return c


def main(only: str = "") -> int:
    sizes = footprints()
    count = 0
    for cls in ARCHITECTS:
        if only and cls.race != only:
            continue
        architect = cls()
        for kind in TYPES:
            sprite_id = f"building.{cls.race}@{kind}"
            save(sprite_id, [build(architect, kind, sizes[sprite_id])], sizes[sprite_id], f"{cls.race}/{kind}")
            count += 1
    if not only or only == "other":
        others = {"tower_round": castle_tower(True), "tower_square": castle_tower(False),
                  "tent@seal": tent("prop_blue", "prop_white", "prop_gold"), "tent@veil": tent("breach_veil", "prop_sable", "prop_gold"),
                  "ruin@house": ruin("house"), "ruin@tower": ruin("tower")}
        for name, c in others.items():
            save(f"building.{name}", [c], sizes[f"building.{name}"], name.replace("@", "_"))
        arch = ruin("arch")
        base = arch.height - lib.FOOT
        save("building.ruin@arch", [arch], None, "ruin_arch", f"rect {arch.width // 2 - 46},{base - 14},92,14")
        count += len(others) + 1
    if not only or only == "entrance":
        import gen_building_entrance
        count += gen_building_entrance.main()
    return count


if __name__ == "__main__":
    print(f"{main(sys.argv[1] if len(sys.argv) > 1 else '')} buildings written to art/sprites/building")
