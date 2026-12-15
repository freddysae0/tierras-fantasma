"""S9: the smallest creatures show what they are from the front, and the marigold
has its own drawing. (Whether they are recognised is judged by eye.)"""

import json
import re
import unittest
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[3]
ASSETS = ROOT / "client/assets"
RAMPS = {name: ramp for path in (ROOT / "art/palettes").glob("*.json")
         for name, ramp in json.loads(path.read_text(encoding="utf-8"))["ramps"].items()}
FRONT = 2       # row of the walk
SWIM_CLIP = 5   # rows of the cell under the water line: 4 under the origin and 1 of depth

# The features that must be on both sides of the face, and those in the middle.
FEATURES = {
    "mob.plague_rat": {"sides": ["mob_pink.3", "mob_eye_red.4"], "middle": ["mob_pink.3", "mob_bone.5"]},   # ears, eyes; nose, teeth
    "mob.crow": {"sides": ["mob_bone.5", "mob_crow.4"], "middle": ["mob_horn.5"]},                          # eyes, wings; beak
    "mob.crab": {"sides": ["mob_crab.4", "mob_bone.5"], "middle": ["mob_crab.5"]},                          # claws, eyes; shell
    "mob.snake": {"sides": ["mob_eye_gold.4"], "middle": ["mob_cream.4"]},                                  # eyes; throat
}


def rgb(name):
    ramp, index = name.rsplit(".", 1)
    return tuple(int(RAMPS[ramp][int(index)][i:i + 2], 16) for i in (1, 3, 5))


def picture(path):
    with Image.open(path) as image:
        return np.asarray(image.convert("RGBA")).astype(int)


def has(pixels, name):
    return bool(((pixels[..., :3] == rgb(name)).all(axis=-1) & (pixels[..., 3] == 255)).any())


class SmallFronts(unittest.TestCase):
    def test_the_front_shows_the_features_walking_and_swimming(self):
        for creature, features in FEATURES.items():
            sheet = picture(ASSETS / "mobs" / f"{creature}.png")
            size = sheet.shape[1] // 4
            for frame in range(4):
                cell = sheet[FRONT * size:(FRONT + 1) * size, frame * size:(frame + 1) * size]
                for place, seen in (("land", cell), ("water", cell[:-SWIM_CLIP])):
                    half = size // 2
                    for feature in features["sides"]:
                        for side, part in (("left", seen[:, :half - 1]), ("right", seen[:, half + 1:])):
                            with self.subTest(creature=creature, frame=frame, place=place, feature=feature, side=side):
                                self.assertTrue(has(part, feature))
                    for feature in features["middle"]:
                        with self.subTest(creature=creature, frame=frame, place=place, feature=feature):
                            self.assertTrue(has(seen[:, half - 3:half + 3], feature))

    def test_the_front_is_big_enough_to_read(self):
        for creature in FEATURES:
            sheet = picture(ASSETS / "mobs" / f"{creature}.png")
            size = sheet.shape[1] // 4
            body = sheet[FRONT * size:(FRONT + 1) * size, :size, 3] == 255
            with self.subTest(creature=creature):
                self.assertGreaterEqual(body.sum(), 150)


class Marigold(unittest.TestCase):
    def test_it_has_orange_flowers_and_its_own_drawing(self):
        full, picked = (picture(ASSETS / "nature" / f"node.herb_marigold@{state}.png") for state in ("full", "picked"))
        self.assertTrue(has(full, "bloom_orange.2"))
        self.assertFalse(has(picked, "bloom_orange.2"), "picked, it has no flowers")
        self.assertFalse(np.array_equal(full, picture(ASSETS / "nature/node.herb_yarrow@full.png")))

    def test_the_client_uses_it_for_the_marigold_node(self):
        nodes = json.loads((ROOT / "server/data/s13_professions/nodes.json").read_text(encoding="utf-8"))["node_types"]
        kind, = [node["node_type"] for node in nodes if node["name"] == "Caléndula"]
        script = (ROOT / "client/world/node_sprite.gd").read_text(encoding="utf-8")
        table = dict(re.findall(r'(\d+): "([^"]+)"', re.search(r"ART_BY_TYPE := \{([^}]*)\}", script)[1]))
        self.assertEqual(table[str(kind)], "node.herb_marigold")


if __name__ == "__main__":
    unittest.main()
