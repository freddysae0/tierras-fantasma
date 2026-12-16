"""Motion checks for the repeating weather layers."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from gen_fx_world import rain  # noqa: E402


class WeatherTests(unittest.TestCase):
    def test_rain_falls_one_tile_in_four_equal_steps(self):
        frames = [canvas.rows() for canvas in rain()]
        self.assertEqual(len(frames), 4)
        for index, rows in enumerate(frames):
            following = frames[(index + 1) % 4]
            self.assertTrue(following == rows[-16:] + rows[:-16], f"jump after frame {index}")
