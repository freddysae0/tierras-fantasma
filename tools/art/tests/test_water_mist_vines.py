"""S13: the waterfall has no gaps, the ground is seen through the mist and the
vines stand out from the grass."""

import unittest
from pathlib import Path

import numpy as np
from PIL import Image

ASSETS = Path(__file__).resolve().parents[3] / "client/assets"


def picture(name):
    with Image.open(ASSETS / f"{name}.png") as image:
        return np.asarray(image.convert("RGBA")).astype(int)


def fall(width, frame):
    """A waterfall of `width` tiles: head, two bodies and foot."""
    column = np.concatenate([picture(f"terrain/terrain.waterfall@{part}#{frame}") for part in ("head", "body", "body", "foot")])
    return np.concatenate([column] * width, axis=1)


class Waterfall(unittest.TestCase):
    def test_there_are_no_gaps(self):
        for width in (1, 2, 3):
            for frame in range(4):
                with self.subTest(width=width, frame=frame):
                    water = fall(width, frame)[:-12]       # under it, the foam opens over the pool
                    self.assertTrue((water[..., 3] == 255).all())

    def test_the_joint_between_two_columns_is_like_any_other_line(self):
        for frame in range(4):
            water = fall(2, frame)[..., :3]
            change = np.abs(np.diff(water, axis=1)).sum(axis=2).mean(axis=0)
            with self.subTest(frame=frame):
                self.assertLessEqual(change[31], change[:31].max() * 1.1)

    def test_it_keeps_falling_from_one_piece_to_the_next(self):
        """Each frame is the one before moved 8 pixels down, also across the tiles."""
        for frame in range(4):
            now, after = (fall(1, f)[32:96] for f in (frame, (frame + 1) % 4))
            with self.subTest(frame=frame):
                np.testing.assert_array_equal(now[:-8], after[8:])

    def test_the_foam_is_not_a_ribbon(self):
        """Its edges are uneven: it neither starts nor ends at the same row everywhere."""
        for frame in range(4):
            foot = picture(f"terrain/terrain.waterfall@foot#{frame}")
            white = (foot[..., :3].min(axis=2) >= 200) & (foot[..., 3] == 255)
            columns = [np.flatnonzero(white[:, x]) for x in range(32)]
            with self.subTest(frame=frame):
                self.assertGreaterEqual(sum(len(c) > 0 for c in columns), 24, "there is foam along the width")
                for edge in (0, -1):
                    self.assertGreaterEqual(len({c[edge] for c in columns if len(c)}), 4)


class Mist(unittest.TestCase):
    def test_the_ground_is_seen_through_it(self):
        for kind in ("low", "banks"):
            alpha = picture(f"fx/fx.mist@{kind}")[..., 3]
            with self.subTest(kind=kind):
                self.assertLessEqual(alpha.max(), 140)
                self.assertGreaterEqual((alpha >= 40).mean(), 0.25, "and the mist is seen too")


class Vines(unittest.TestCase):
    def test_they_stand_out_from_the_grass(self):
        grass = np.median(picture("terrain/terrain.grass")[..., :3].reshape(-1, 3), axis=0)
        for frame in range(6):
            cell = picture(f"fx/fx.nature#{frame}")
            vine = cell[cell[..., 3] == 255][:, :3]
            with self.subTest(frame=frame):
                self.assertGreaterEqual((np.abs(vine - grass).sum(axis=1) >= 100).mean(), 0.85)


if __name__ == "__main__":
    unittest.main()
