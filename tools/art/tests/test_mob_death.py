"""S7: in the last pose of the death (rows 12-15) every creature has fallen and
rests on its shadow."""

import sys
import unittest
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tools/art"))

from gen_mobs import all_mobs  # noqa: E402
from gen_mobs_beasts import beasts  # noqa: E402
from gen_mobs_render import FACING, Capsule, _project, _to_world  # noqa: E402

MOBS = ROOT / "client/assets/mobs"
SHADOW_ALPHA = 153
DIRECTIONS = ("back", "left", "front", "right")
# It leaves no body on the ground, so it has no shadow to rest on.
# The wisps end in an ember drawn by hand (gen_mobs_drawn.py): they have no trunk.
NO_TRUNK = {"mob.bog_wisp", "mob.will_o_wisp"}
IN_WATER = {"mob.kraken"}                      # it sinks
# These stand taller than they are when lying down.
UPRIGHT = {"mob.highwayman", "mob.cultist", "mob.draugr", "mob.kobold", "mob.giant", "mob.wraith", "mob.veil_horror", "mob.lindworm",
           "pet.warlock_imp"}


def cells(name):
    with Image.open(MOBS / f"{name}.png") as sheet:
        pixels = np.asarray(sheet.convert("RGBA"))
    size = pixels.shape[1] // 4
    alpha = pixels[..., 3]
    for d, direction in enumerate(DIRECTIONS):
        standing, dead = (alpha[row * size:(row + 1) * size, col * size:(col + 1) * size]
                          for row, col in ((d, 0), (12 + d, 3)))
        yield direction, standing, dead


def rows_of(mask):
    return np.flatnonzero(mask.any(axis=1))


def height(mask):
    rows = rows_of(mask)
    return rows[-1] - rows[0] + 1


def parts(puppet):
    """(trunk, legs) of a puppet, as (point, radius) pairs: groups 1 and 2-5 of the rigs."""
    trunk, legs = [], []
    for part in puppet.parts:
        if isinstance(part, Capsule) and 1 <= part.group <= 5:
            (trunk if part.group == 1 else legs).extend([(part.a, part.ra), (part.b, part.rb)])
    return trunk, legs


def screen_y(point, facing):
    return _project(_to_world(point, FACING[facing]), 0, 0)[1]


class DeathPose(unittest.TestCase):
    def setUp(self):
        self.names = sorted(path.stem for path in MOBS.glob("*.png"))
        self.assertGreater(len(self.names), 40)

    def check_each(self, check, names):
        for name in names:
            if name not in IN_WATER:
                for direction, standing, dead in cells(name):
                    with self.subTest(creature=name, direction=direction):
                        check(standing, dead)

    def test_an_upright_body_is_much_lower_than_alive(self):
        def check(standing, dead):
            self.assertLessEqual(height(dead == 255), 0.7 * height(standing == 255))
        self.check_each(check, [n for n in self.names if n.split("@")[0] in UPRIGHT])

    def test_the_body_touches_its_shadow(self):
        def check(_standing, dead):
            body, shadow = dead == 255, dead == SHADOW_ALPHA
            self.assertTrue(shadow.any(), "no shadow")
            both = np.flatnonzero(shadow.any(axis=0) & body.any(axis=0))
            self.assertGreaterEqual(len(both), 0.5 * shadow.any(axis=0).sum(), "the shadow is beside the body")
            gaps = [rows_of(shadow[:, x:x + 1])[0] - rows_of(body[:, x:x + 1])[-1] - 1 for x in both]
            self.assertLessEqual(np.median(gaps), 0, "it floats over the shadow")
        self.check_each(check, self.names)

    def test_the_body_stays_inside_its_cell(self):
        def check(_standing, dead):
            body = dead == 255
            self.assertFalse(body[0].any() or body[-1].any() or body[:, 0].any() or body[:, -1].any())
        self.check_each(check, self.names)

    def test_the_trunk_rests_on_the_ground(self):
        for mob in all_mobs():
            if mob.id in NO_TRUNK | IN_WATER:
                continue
            for facing in DIRECTIONS:
                trunk, _ = parts(mob.pose("death", 3, facing))
                with self.subTest(creature=mob.id, direction=facing):
                    self.assertLessEqual(min(q[2] - r for q, r in trunk), 1.0)

    def test_animals_do_not_seem_to_stand_on_their_legs(self):
        """On the screen no leg reaches lower than the trunk, as when standing."""
        for mob in beasts():
            for facing in DIRECTIONS:
                with self.subTest(creature=mob.id, direction=facing):
                    trunk, legs = (max(screen_y(q, facing) + r for q, r in part)
                                   for part in parts(mob.pose("death", 3, facing)))
                    self.assertLessEqual(legs, trunk + 1.0)


if __name__ == "__main__":
    unittest.main()
