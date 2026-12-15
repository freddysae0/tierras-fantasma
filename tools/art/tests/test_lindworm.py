"""S11: the lindworm (the Cuélebre, a boss) shows a horned dragon head from the
front and from behind in every animation. (Whether it looks like a boss is
judged by eye.)"""

import json
import unittest
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[3]
RAMPS = json.loads((ROOT / "art/palettes/mobs.json").read_text(encoding="utf-8"))["ramps"]
ANIMATIONS = {"walk": (0, 4), "attack": (4, 4), "hurt": (8, 2), "death": (12, 4)}   # first row, frames
BACK, FRONT = 0, 2


def rgb(ramp, index):
    return tuple(int(RAMPS[ramp][index][i:i + 2], 16) for i in (1, 3, 5))


class Lindworm(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with Image.open(ROOT / "client/assets/mobs/mob.lindworm.png") as image:
            cls.sheet = np.asarray(image.convert("RGBA")).astype(int)
        cls.size = cls.sheet.shape[1] // 4

    def cell(self, row, frame):
        s = self.size
        return self.sheet[row * s:(row + 1) * s, frame * s:(frame + 1) * s]

    def where(self, cell, ramp, *tones):
        mask = np.zeros(cell.shape[:2], dtype=bool)
        for tone in tones:
            mask |= (cell[..., :3] == rgb(ramp, tone)).all(axis=-1) & (cell[..., 3] == 255)
        return np.argwhere(mask)

    def check(self, animations, directions, assertion):
        for name in animations:
            first, frames = ANIMATIONS[name]
            for direction in directions:
                for frame in range(frames):
                    with self.subTest(animation=name, direction="back" if direction == BACK else "front", frame=frame):
                        assertion(self.cell(first + direction, frame))

    def test_alive_it_rears_up_as_big_as_a_boss(self):
        def tall(cell):
            rows = np.flatnonzero((cell[..., 3] == 255).any(axis=1))
            self.assertGreaterEqual(rows[-1] - rows[0] + 1, 64)       # an LPC character is about 48
            self.assertGreaterEqual((cell[..., 3] == 255).sum(), 2500)
        self.check(("walk", "attack", "hurt"), (BACK, FRONT), tall)

    def test_the_face_looks_at_the_viewer_with_two_eyes(self):
        def face(cell):
            eyes = self.where(cell, "mob_eye_gold", 3, 4)
            self.assertGreaterEqual(len(eyes), 4)
            middle = (eyes[:, 1].min() + eyes[:, 1].max()) / 2
            left, right = eyes[eyes[:, 1] < middle], eyes[eyes[:, 1] > middle]
            self.assertGreaterEqual(min(len(left), len(right)), 2)
            self.assertGreaterEqual(right[:, 1].min() - left[:, 1].max(), 4, "the snout is between them")
            self.assertLessEqual(abs(left[:, 0].mean() - right[:, 0].mean()), 3, "level")
        self.check(("walk", "attack"), (FRONT,), face)

    def test_it_always_has_two_long_horns(self):
        """Horns are the only parts with these light tones: a cluster on each side of the head."""
        def horns(cell):
            points = self.where(cell, "mob_horn", 4, 5)
            self.assertGreaterEqual(len(points), 16)
            middle = (points[:, 1].min() + points[:, 1].max()) / 2
            self.assertGreaterEqual(min((points[:, 1] < middle).sum(), (points[:, 1] > middle).sum()), 5)
        self.check(ANIMATIONS, (BACK, FRONT), horns)


if __name__ == "__main__":
    unittest.main()
