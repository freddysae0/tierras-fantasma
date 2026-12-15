"""Integrity checks for the layers actually shipped to Godot."""
import unittest
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[3]


class ArtDelivery(unittest.TestCase):
    def test_lpc_walk_layers(self):
        for path in (ROOT / "art/lpc/sheets").rglob("*.png"):
            relative = path.relative_to(ROOT / "art/lpc/sheets")
            with self.subTest(layer=relative), Image.open(path) as sheet:
                self.assertEqual(path.read_bytes(), (ROOT / "client/assets/characters/lpc" / relative).read_bytes())
                self.assertEqual(sheet.size, (832, 1344))
                alpha = sheet.getchannel("A")
                for row in range(8, 12):
                    # Short beards are hidden behind the head from the back.
                    if row == 8 and relative.parts[0] == "beard":
                        continue
                    for col in range(9):
                        x, y = col * 64, row * 64
                        self.assertIsNotNone(alpha.crop((x, y, x + 64, y + 64)).getbbox(), (row, col))

    def test_mob_action_cells(self):
        for path in (ROOT / "client/assets/mobs").glob("*.png"):
            with self.subTest(sheet=path.name), Image.open(path) as sheet:
                size = sheet.width // 4
                self.assertEqual(sheet.size, (4 * size, 16 * size))
                for row in range(16):
                    count = 2 if 8 <= row < 12 else 4
                    frames = []
                    for col in range(count):
                        x, y = col * size, row * size
                        frame = sheet.crop((x, y, x + size, y + size))
                        self.assertIsNotNone(frame.getbbox(), (row, col))
                        frames.append(frame.tobytes())
                    if row < 4:
                        self.assertGreaterEqual(len(set(frames)), 3, row)
