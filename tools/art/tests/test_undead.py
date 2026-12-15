"""S6: the undead body fits its clothes and has one skin tone with the head."""

import json
import unittest
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[3]
CHARACTERS = ROOT / "client/assets/characters"
MANIFEST = json.loads((CHARACTERS / "manifest.json").read_text(encoding="utf-8"))
HUMAN, UNDEAD = 1, 8
WALK = [(row, frame) for row in range(8, 12) for frame in range(9)]
CLOTHES = {"torso": 5, "legs": 3, "feet": 3}


def sheet(race, body, slot, option):
    layer, = [l for l in MANIFEST["layers"] if l["race_id"] in (0, race) and l["body_type"] in (-1, body)
              and l["slot"] == slot and l["option"] == option]
    with Image.open(CHARACTERS / layer["file"]) as image:
        return np.asarray(image.convert("RGBA")).astype(int)


def cell(pixels, row, frame):
    return pixels[row * 64:row * 64 + 64, frame * 64:frame * 64 + 64]


def skin_colours():
    return {tuple(int(c[i:i + 2], 16) for i in (1, 3, 5)) for c in MANIFEST["palettes"]["skin_swap"]["from"]}


class UndeadBody(unittest.TestCase):
    def test_no_more_skin_shows_around_the_clothes_than_on_a_human(self):
        for body in (0, 1):
            undead, human = (sheet(race, body, "body_type", body)[..., 3] > 0 for race in (UNDEAD, HUMAN))
            for slot, count in CLOTHES.items():
                for option in range(count):
                    cloth = sheet(UNDEAD, body, slot, option)[..., 3] > 0
                    for row, frame in WALK:
                        bare = [int((cell(skin, row, frame) & ~cell(cloth, row, frame)).sum())
                                for skin in (undead, human)]
                        with self.subTest(body=body, slot=slot, option=option, row=row, frame=frame):
                            self.assertLessEqual(bare[0], bare[1] + 12)

    def test_body_takes_the_skin_tone_of_the_head(self):
        """The client recolours only the skin_swap colours. The rest are wounds."""
        skin = skin_colours()
        for body in (0, 1):
            pixels = sheet(UNDEAD, body, "body_type", body)
            for row, frame in WALK:
                colours = [tuple(p[:3]) for p in cell(pixels, row, frame).reshape(-1, 4) if p[3]]
                fixed = sum(c not in skin for c in colours)
                with self.subTest(body=body, row=row, frame=frame):
                    self.assertLessEqual(fixed / len(colours), 0.06)

    def test_body_is_as_light_as_the_face(self):
        tone = {}
        swap = MANIFEST["palettes"]["skin_swap"]
        for source, target in zip(swap["from"], swap[str(UNDEAD)][0]):
            tone[tuple(int(source[i:i + 2], 16) for i in (1, 3, 5))] = sum(int(target[i:i + 2], 16) for i in (1, 3, 5)) / 3
        outline = min(tone.values())

        def light(pixels):
            seen = [tone[c] for c in (tuple(p[:3]) for p in pixels.reshape(-1, 4) if p[3]) if c in tone]
            return np.mean([t for t in seen if t > outline])

        for body in (0, 1):
            head, skin = sheet(UNDEAD, body, "head", 0), sheet(UNDEAD, body, "body_type", body)
            head[sheet(UNDEAD, body, "hair_style", 0)[..., 3] > 0] = 0   # the face that shows
            for row in (9, 10, 11):
                with self.subTest(body=body, row=row):
                    self.assertAlmostEqual(light(cell(skin, row, 0)), light(cell(head, row, 0)), delta=20)

    def test_both_bodies_keep_the_wounds(self):
        skin = skin_colours()
        for body in (0, 1):
            pixels = sheet(UNDEAD, body, "body_type", body).reshape(-1, 4)
            with self.subTest(body=body):
                self.assertTrue(any(p[3] and tuple(p[:3]) not in skin for p in pixels))


if __name__ == "__main__":
    unittest.main()
