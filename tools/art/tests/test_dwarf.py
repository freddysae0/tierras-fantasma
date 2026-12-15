"""S5: a dwarf and a human with the same looks differ in silhouette."""
import json
import unittest
from pathlib import Path

from PIL import Image, ImageChops

ROOT = Path(__file__).resolve().parents[3]
CHARACTERS = ROOT / "client/assets/characters"
LAYERS = json.loads((CHARACTERS / "manifest.json").read_text(encoding="utf-8"))["layers"]
WALK = [(row, frame) for row in range(8, 12) for frame in range(9)]
CLOTHES = {"torso": 5, "legs": 3, "feet": 3}


def options(race, body, slot, option=0):
    return [l for l in LAYERS if l["race_id"] in (0, race) and l["body_type"] in (-1, body)
            and l["slot"] == slot and l["option"] == option]


def alpha(race, body, slot, option, row, frame):
    layer, = options(race, body, slot, option)
    with Image.open(CHARACTERS / layer["file"]) as sheet:
        box = (frame * 64, row * 64, frame * 64 + 64, row * 64 + 64)
        return sheet.convert("RGBA").crop(box).getchannel("A").point(lambda a: 255 if a else 0)


def silhouette(race, body, row, frame):
    out = Image.new("L", (64, 64))
    for slot in ("body_type", "legs", "feet", "torso", "head", "hair_style"):
        out = ImageChops.lighter(out, alpha(race, body, slot, body if slot == "body_type" else 0, row, frame))
    return out


def area(mask):
    return mask.histogram()[255]


class DwarfBuild(unittest.TestCase):
    def test_dwarf_is_shorter_and_broader_in_every_direction(self):
        for body in (0, 1):
            for row, frame in WALK:
                with self.subTest(body=body, row=row, frame=frame):
                    human, dwarf = (silhouette(race, body, row, frame).getbbox() for race in (1, 2))
                    self.assertEqual(dwarf[3], human[3], "the feet stay on the ground")
                    self.assertGreaterEqual(dwarf[1] - human[1], 5)
                    bodies = [alpha(race, body, "body_type", body, row, frame).getbbox() for race in (1, 2)]
                    widths = [b[2] - b[0] for b in bodies]
                    self.assertGreaterEqual(widths[1] - widths[0], 3)

    def test_every_piece_has_one_layer_per_race_and_body(self):
        counts = {"body_type": 1, "head": 3, "hair_style": 6, **CLOTHES}
        for race in (1, 2):
            for body in (0, 1):
                for slot, count in counts.items():
                    for option in range(count):
                        option = body if slot == "body_type" else option
                        with self.subTest(race=race, body=body, slot=slot, option=option):
                            self.assertEqual(len(options(race, body, slot, option)), 1)

    def test_clothes_cover_the_dwarf_as_they_cover_the_human(self):
        for body in (0, 1):
            for slot, count in CLOTHES.items():
                for option in range(count):
                    for row, frame in WALK:
                        stray = []
                        for race in (1, 2):
                            skin = alpha(race, body, "body_type", body, row, frame)
                            cloth = alpha(race, body, slot, option, row, frame)
                            stray.append(area(ImageChops.subtract(cloth, skin)) / area(cloth))
                        with self.subTest(body=body, slot=slot, option=option, row=row, frame=frame):
                            self.assertLessEqual(stray[1], stray[0] + 0.1)

    def test_beards_go_down_with_the_head(self):
        for option in (1, 2, 3):
            for row, frame in WALK:
                with self.subTest(option=option, row=row, frame=frame):
                    head = alpha(2, 0, "head", 0, row, frame).getbbox()
                    beard = alpha(2, 0, "beard", option, row, frame).getbbox()
                    # The beard starts at the ears, twelve rows under the top of the head.
                    self.assertIn(beard[1] - head[1], range(9, 16))


if __name__ == "__main__":
    unittest.main()
