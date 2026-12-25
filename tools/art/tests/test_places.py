"""Buildings, walls, dungeon props and the tool that paints blueprints
(juego-completo, S1, S2 and S6).

    python -m unittest discover -s tools/art/tests -p test_places.py -v
"""

import json
import re
import sys
import tempfile
import unittest
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import paint_blueprint as pb  # noqa: E402
from gen_terrain_places import TILE, WALLS, in_cap, wall_tile  # noqa: E402
from sprite import REPO, Sprite  # noqa: E402

DATA = Path(__file__).parent / "data"
OBJECTS = json.loads((REPO / "shared/data/world_objects.json").read_text(encoding="utf-8"))["objects"]
MANIFEST = pb.manifest()
TERRAIN = pb.Terrain()


class Catalogue(unittest.TestCase):
    def test_every_object_has_its_drawing_and_as_many_frames_as_it_says(self):
        for o in OBJECTS:
            with self.subTest(o["code"]):
                self.assertIn(o["art"], MANIFEST)
                self.assertEqual(MANIFEST[o["art"]]["frames"], o.get("frames", 1))

    def test_ids_and_codes_are_unique(self):
        for field in ("id", "code"):
            values = [o[field] for o in OBJECTS]
            self.assertEqual(len(values), len(set(values)), field)

    def test_the_base_of_a_building_is_its_footprint(self):
        for o in OBJECTS:
            if o["art"].startswith("building.") and "footprint" in o:
                with self.subTest(o["code"]):
                    x, y, w, h = map(int, re.match(r"rect (\d+),(\d+),(\d+),(\d+)$", MANIFEST[o["art"]]["collision"]).groups())
                    self.assertEqual([w, h], [n * 32 for n in o["footprint"]])
                    width, height = MANIFEST[o["art"]]["size"]
                    self.assertLessEqual(y + h, height)
                    self.assertGreater(y, 0, "it rises over its base")

    def test_things_do_not_take_more_than_their_footprint(self):
        for o in OBJECTS:
            if "footprint" in o:
                with self.subTest(o["code"]):
                    size = pb.picture(o["art"]).size
                    ax, ay = pb.anchor(o["art"], size, True)
                    for part in MANIFEST[o["art"]]["collision"].split(";"):
                        shape, numbers = part.split()
                        n = [float(v) for v in numbers.split(",")]
                        left, right = (n[0] - n[2], n[0] + n[2]) if shape == "circle" else (n[0], n[0] + n[2])
                        self.assertLessEqual(max(ax - left, right - ax), o["footprint"][0] * 16 + 8)

    def test_the_eight_kinds_of_a_race_and_the_eight_races_are_different(self):
        for path in (REPO / "art/sprites/building").iterdir():
            if path.is_dir():
                pictures = [Sprite.load(p) for p in path.glob("*.sprite")]
                self.assertEqual(len(pictures), 8, path.name)
        silhouettes = {}
        for o in OBJECTS:
            if re.match(r"building\.[a-z]+@", o["art"]) and 100 <= o["id"] < 180:
                alpha = np.asarray(pb.picture(o["art"]))[..., 3] > 0
                silhouettes[o["code"]] = (alpha.shape, alpha.tobytes())
        self.assertEqual(len(silhouettes), 64)
        self.assertEqual(len(set(silhouettes.values())), 64, "no two have the same outline")


class Walls(unittest.TestCase):
    def test_a_wall_has_a_top_and_a_front_and_leaves_the_ground_free(self):
        tile = wall_tile(WALLS["wall_brick"], 3, 0, 0)          # the wall runs along the upper edge
        self.assertTrue(in_cap(3, 16, 0, 0))
        self.assertTrue(tile[10][16].startswith("bld_brick"))
        self.assertEqual(tile[31][16], "shadow")
        below = wall_tile(WALLS["wall_brick"], 12, 0, 0)
        self.assertEqual(below[10][16], "clear")
        self.assertNotEqual(below[25][16], "clear")

    def test_neighbouring_tiles_of_a_wall_meet(self):
        def height(tile, x):
            return sum(row[x] not in ("clear", "shadow") for row in tile)

        for name, wall in WALLS.items():
            for mask in (3, 12):
                a, b = wall_tile(wall, mask, 0, 0), wall_tile(wall, mask, TILE, 0)
                self.assertLessEqual(abs(height(a, TILE - 1) - height(b, 0)), 2, name)

    def test_every_wall_has_its_fourteen_shapes_exported(self):
        for name in WALLS:
            for mask in range(1, 15):
                self.assertIn(f"terrain.w.{name}@{mask}", MANIFEST)


class Blueprints(unittest.TestCase):
    def draw(self, plan: dict, **options):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "plan.json"
            path.write_text(json.dumps(plan), encoding="utf-8")
            return pb.paint(path, **options)

    def test_there_is_no_border_around_a_building(self):
        ids = TERRAIN.ids
        corners = np.full((10, 12), ids["cobble"])
        corners[3:6, 3:8] = ids["foundation"]
        self.assertTrue((pb.ground_of(corners, TERRAIN) == ids["cobble"]).all())

    def test_what_stands_in_front_is_drawn_last(self):
        plan = {"legend": {".": {"terrain": "dirt"}}, "rows": ["." * 16] * 14,
                "objects": [{"object": "build_human_inn", "x": 8, "y": 9}, {"object": "torch", "x": 8, "y": 10}]}
        alone = dict(plan, objects=plan["objects"][:1])
        picture, notes = self.draw(plan)
        other, _ = self.draw(alone)
        self.assertNotEqual(np.asarray(picture).tobytes(), np.asarray(other).tobytes())
        behind = dict(plan, objects=[plan["objects"][0], {"object": "torch", "x": 8, "y": 4.5}])
        self.assertEqual(np.asarray(self.draw(behind)[0]).tobytes(), np.asarray(other).tobytes(), "hidden behind the inn")
        self.assertIn("2 objetos", notes[0])

    def test_it_warns_of_a_mark_nobody_can_stand_on(self):
        plan = {"legend": {".": {"terrain": "dirt"}, "#": {"terrain": "wall_stone"}}, "rows": ["....", ".##.", "...."],
                "marks": {"guard": [1.5, 1.5], "free": [6.0, 6.0]}}
        plan["marks"]["free"] = [0.5, 3.5]
        _, notes = self.draw(plan)
        self.assertTrue(any("guard" in n for n in notes))
        self.assertFalse(any("free" in n for n in notes))

    def test_a_code_that_does_not_exist_says_which(self):
        with self.assertRaisesRegex(SystemExit, "mumble"):
            self.draw({"legend": {".": {"terrain": "mumble"}}, "rows": ["."]})

    def test_the_examples_are_painted_without_warnings(self):
        for name, ground in (("example_city", None), ("example_dungeon", "void")):
            picture, notes = pb.paint(DATA / f"{name}.json", ground)
            self.assertEqual(len(notes), 1, notes)
            self.assertGreater(picture.width, 1500)


if __name__ == "__main__":
    unittest.main()
