"""S12: a wisp that goes out leaves an ember on the ground, which is seen on any
ground and does not look like a living one."""

import unittest
from pathlib import Path

import numpy as np
from PIL import Image

ASSETS = Path(__file__).resolve().parents[3] / "client/assets"
WISPS = ("mob.bog_wisp", "mob.will_o_wisp")
GROUNDS = ("grass", "mud", "snow", "water_swamp#0")


def picture(path):
    with Image.open(path) as image:
        return np.asarray(image.convert("RGBA")).astype(int)


class Ember(unittest.TestCase):
    def poses(self):
        """(name, direction, alive, dead) of every wisp in the four directions."""
        for wisp in WISPS:
            sheet = picture(ASSETS / "mobs" / f"{wisp}.png")
            size = sheet.shape[1] // 4
            for direction in range(4):
                yield (wisp, direction, sheet[direction * size:(direction + 1) * size, :size],
                       sheet[(12 + direction) * size:(13 + direction) * size, 3 * size:])

    def test_it_stands_out_from_every_ground(self):
        for wisp, direction, _, dead in self.poses():
            body = dead[dead[..., 3] == 255][:, :3]
            for ground in GROUNDS:
                tile = picture(ASSETS / "terrain" / f"terrain.{ground}.png")[..., :3].reshape(-1, 3)
                colour = np.median(tile, axis=0)
                with self.subTest(wisp=wisp, direction=direction, ground=ground):
                    self.assertGreaterEqual((np.abs(body - colour).sum(axis=1) >= 120).sum(), 25)

    def test_it_does_not_look_alive(self):
        for wisp, direction, alive, dead in self.poses():
            with self.subTest(wisp=wisp, direction=direction):
                rows = np.flatnonzero((dead[..., 3] == 255).any(axis=1))
                living = np.flatnonzero((alive[..., 3] == 255).any(axis=1))
                self.assertLessEqual(len(rows), 8, "it lies flat")
                self.assertGreater(rows[-1], living[-1], "on the ground, not in the air")
                brightest = lambda cell: cell[cell[..., 3] == 255][:, :3].sum(axis=1).max()  # noqa: E731
                self.assertLess(brightest(dead), brightest(alive) - 60, "it hardly glows")


if __name__ == "__main__":
    unittest.main()
