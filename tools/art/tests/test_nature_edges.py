"""Free-standing nature sprites must keep their silhouettes inside the cell."""

import unittest
from pathlib import Path

from PIL import Image


class NatureEdges(unittest.TestCase):
    def test_silhouette_has_room_for_its_outline(self):
        folder = Path(__file__).resolve().parents[3] / "client/assets/nature"
        for path in sorted(folder.glob("*.png")):
            with self.subTest(sprite=path.stem), Image.open(path) as image:
                # Cast shadows may reach the edge. Only check opaque paint.
                body = image.convert("RGBA").getchannel("A").point(lambda a: 255 if a == 255 else 0)
                left, top, right, bottom = body.getbbox()
                self.assertGreater(min(left, top, image.width - right, image.height - bottom), 0)
