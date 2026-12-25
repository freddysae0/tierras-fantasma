"""Integrity checks for the layers actually shipped to Godot."""
import json
import sys
import unittest
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tools/art"))


class ArtDelivery(unittest.TestCase):
    def test_initial_creature_art_matches_server(self):
        templates = ROOT / "server/data/s08_creatures/creature_templates.json"
        files = [templates, *sorted(templates.with_suffix("").glob("*.json"))]
        entries = [t for file in files for t in json.loads(file.read_text(encoding="utf-8"))["templates"]]
        expected = {str(t["entry"]): t["sprite_key"] for t in entries if t["sprite_key"].startswith("mob.")}
        assets = ROOT / "client/assets"
        self.assertEqual(json.loads((assets / "creature_art.json").read_text(encoding="utf-8")), expected)
        for key in expected.values():
            self.assertTrue((assets / "mobs" / f"{key}.png").is_file(), key)

    def test_manifest_sizes_and_visible_content(self):
        assets = ROOT / "client/assets"
        manifest = json.loads((assets / "manifest.json").read_text(encoding="utf-8"))
        for key, entry in manifest.items():
            for frame in range(entry["frames"]):
                suffix = f"#{frame}" if entry["frames"] > 1 else ""
                path = assets / entry["group"] / f"{key}{suffix}.png"
                with self.subTest(path=path.name), Image.open(path) as image:
                    self.assertEqual(image.size, tuple(entry["size"]))
                    self.assertIsNotNone(image.convert("RGBA").getbbox())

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

    def test_mask_has_two_visible_eyes_during_walk(self):
        from gen_mobs_folk import cultist
        from gen_mobs_render import render_cell
        mob = cultist()
        for col in range(4):
            cell = render_cell(mob.pose("walk", col, "front"), 64, mob.materials, "front", 56)
            self.assertGreaterEqual(sum(row.count("mob_eye_red.3") for row in cell), 8)

    def test_quadruped_shoulders_rise_twice_per_cycle(self):
        from gen_mobs_beasts import wolf
        mob = wolf()
        heights = [mob.pose("walk", i, "left").parts[0].b[2] for i in range(4)]
        self.assertGreater(heights[0], heights[1] + 0.1)
        self.assertGreater(heights[2], heights[3] + 0.1)

    def test_side_death_lies_horizontal(self):
        from gen_mobs_folk import highwayman
        from gen_mobs_render import render_cell
        mob = highwayman()
        for direction in ("left", "right"):
            cell = render_cell(mob.pose("death", 3, direction), 64, mob.materials, direction, 56)
            occupied = [(x, y) for y, row in enumerate(cell) for x, v in enumerate(row)
                        if v not in ("clear", "shadow")]
            xs, ys = zip(*occupied)
            self.assertGreater(max(xs) - min(xs), max(ys) - min(ys))
