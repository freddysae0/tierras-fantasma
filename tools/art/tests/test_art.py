"""Tests of the art pipeline: sprite format, quality checks and catalog.

    python -m unittest discover -s tools/art/tests -v
"""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from catalog import count_done, parse_catalog  # noqa: E402
from checks import (check_collision, check_no_black, check_palette, check_seamless,  # noqa: E402
                    check_sprite)
from sprite import Palette, Sprite, from_pixels  # noqa: E402

PALETTE = Palette.load()

ICON = """id: icon.test
size: 16x16
kind: icon
legend:
  . = clear
  a = iron.1
  b = iron.3
variants:
  copper = iron>copper
---
""" + "\n".join(["." * 16] + ["." + "b" * 14 + "."] * 7 + ["." + "a" * 14 + "."] * 7 + ["." * 16]) + "\n"


def tile_from(rows, tags=("seamless",)):
    return from_pixels("terrain.test", "tile", [rows], tags)


class SpriteFormat(unittest.TestCase):
    def test_parse_and_dump_round_trip(self):
        sprite = Sprite.parse(ICON)
        again = Sprite.parse(sprite.dump())
        self.assertEqual((again.id, again.width, again.kind), ("icon.test", 16, "icon"))
        self.assertEqual(again.frames, sprite.frames)
        self.assertEqual(again.variants, {"copper": {"iron": "copper"}})

    def test_variant_swaps_the_ramp(self):
        sprite = Sprite.parse(ICON)
        base = sprite.render(PALETTE)[0].getpixel((1, 1))
        copper = sprite.render(PALETTE, {"iron": "copper"})[0].getpixel((1, 1))
        self.assertNotEqual(base, copper)
        self.assertEqual([o for o, _ in sprite.outputs()], ["icon.test", "icon.test@copper"])

    def test_missing_separator_is_an_error(self):
        with self.assertRaises(ValueError):
            Sprite.parse("id: x\nsize: 16x16\nkind: icon\n")


class QualityChecks(unittest.TestCase):
    def test_a_correct_icon_passes(self):
        sprite = Sprite.parse(ICON)
        self.assertEqual(check_sprite(sprite, sprite.render(PALETTE), PALETTE), [])

    def test_flat_ramp_fails_the_palette_rule(self):
        flat = Palette({"grey": ["#333366", "#666699", "#9999cc"]}, "#322125", 153)
        self.assertTrue(check_palette(flat))
        self.assertEqual(check_palette(PALETTE), [])

    def test_black_outline_fails_except_for_characters(self):
        rows = [["grass.2"] * 32 for _ in range(32)]
        sprite = tile_from(rows)
        black = Palette({"grass": ["#000000", "#111111", "#2f8136"]}, "#322125", 153)
        frame = sprite.render(black)[0]
        frame.putpixel((3, 3), (0, 0, 0, 255))
        self.assertTrue(check_no_black(sprite, frame))
        sprite.kind = "character"
        self.assertEqual(check_no_black(sprite, frame), [])

    def test_tile_that_does_not_wrap_fails_seamless(self):
        ramp = ["grass.0", "grass.1", "grass.2", "grass.3", "grass.4", "grass.5"]
        gradient = [[ramp[x * 6 // 32] for x in range(32)] for _ in range(32)]
        sprite = tile_from(gradient)
        self.assertTrue(check_seamless(sprite, sprite.render(PALETTE)[0]))

    def test_feature_crossing_the_edge_passes_seamless(self):
        rows = [["grass.2"] * 32 for _ in range(32)]
        for y in (10, 11, 20):
            rows[y] = ["grass.4"] * 32  # stripes like a furrow, one touching nothing special
        rows[31] = ["grass.1"] * 32
        rows[0] = ["grass.1"] * 32      # a band split across the top and bottom edge
        sprite = tile_from(rows)
        self.assertEqual(check_seamless(sprite, sprite.render(PALETTE)[0]), [])

    def test_noise_counts_speckles_inside_areas_not_thin_lines(self):
        from checks import check_noise
        speckled = [["grass.2"] * 32 for _ in range(32)]
        for y in range(1, 31, 2):
            for x in range(1, 31, 3):
                speckled[y][x] = "grass.4"
        sprite = tile_from(speckled)
        self.assertTrue(check_noise(sprite, sprite.render(PALETTE)[0]))
        blades = [["clear"] * 16 for _ in range(16)]
        for x in range(2, 14, 2):
            blades[8][x] = "grass.3"  # loose blades of a tuft on transparency
        decal = from_pixels("terrain.decal_test", "object", [blades], ["ground-decal"])
        self.assertEqual(check_noise(decal, decal.render(PALETTE)[0]), [])

    def test_terrain_textures_are_128_and_plain_tiles_32(self):
        from checks import check_size
        texture = from_pixels("terrain.test", "tile", [[["grass.2"] * 128 for _ in range(128)]], ["texture"])
        self.assertEqual(check_size(texture, None), [])
        small = from_pixels("terrain.test", "tile", [[["grass.2"] * 32 for _ in range(32)]], ["texture"])
        self.assertTrue(check_size(small, None))

    def test_blocking_object_needs_a_collision_shape_inside_it(self):
        sprite = Sprite.parse(ICON)
        sprite.kind, sprite.tags = "object", {"blocks"}
        self.assertTrue(check_collision(sprite))
        sprite.collision = "circle 8,12,3"
        self.assertEqual(check_collision(sprite), [])
        sprite.collision = "rect 10,10,20,4"
        self.assertTrue(check_collision(sprite))
        sprite.collision = "rect 0,8,8,4; rect 6,0,4,12"   # two arms of a corner
        self.assertEqual(check_collision(sprite), [])
        sprite.collision = "rect 0,8,8,4; circle 15,15,9"
        self.assertTrue(check_collision(sprite))


class Catalog(unittest.TestCase):
    TABLE = """## 2. Naturaleza
| id | Qué es | Tamaño | Variantes | Uds | Versión |
|---|---|---|---|---|---|
| nature.oak | Roble | 96×128 | summer, autumn, snow | 3 | 0.1 |
| icon.sword | Espada | 32×32 | 6 | 6 | 0.1 (3) |
| nature.yew | Tejo | 96×128 | 2 | 2 | 0.3 |
"""

    def test_rows_units_and_partial_versions(self):
        rows = parse_catalog(self.TABLE)
        self.assertEqual([r.id for r in rows], ["nature.oak", "icon.sword", "nature.yew"])
        self.assertEqual([r.units_v01 for r in rows], [3, 3, 0])
        self.assertEqual(rows[0].group, "2. Naturaleza")

    def test_count_done_matches_variants_and_frames_only(self):
        passing = ["nature.oak", "nature.oak@autumn", "nature.oaken", "terrain.water#2"]
        self.assertEqual(count_done("nature.oak", passing), 2)
        self.assertEqual(count_done("terrain.water", passing), 1)

    def test_a_more_specific_row_keeps_its_own_outputs(self):
        passing = ["build.human@wall", "build.human@tile@roof_a", "build.human@tile@roof_b"]
        ids = ("build.human", "build.human@tile")
        self.assertEqual(count_done("build.human", passing, False, ids), 1)
        self.assertEqual(count_done("build.human@tile", passing, False, ids), 2)

    def test_animated_variants_count_once_unless_the_row_counts_frames(self):
        passing = ["terrain.t.x@0#0", "terrain.t.x@0#1", "terrain.t.x@1#0", "terrain.t.x@1#1"]
        self.assertEqual(count_done("terrain.t.x", passing, frames_count=False), 2)
        self.assertEqual(count_done("terrain.t.x", passing, frames_count=True), 4)


if __name__ == "__main__":
    unittest.main()


class Transitions(unittest.TestCase):
    """Two corner tiles that share an edge must join without a step."""

    def setUp(self):
        from gen_transitions import PeriodicNoise, corners_of, mask
        self.corners_of, self.mask = corners_of, mask
        coarse, fine = PeriodicNoise(1, 8), PeriodicNoise(2, 4)
        self.noise = lambda x, y: coarse(x, y) * 0.75 + fine(x, y) * 0.25

    def test_index_is_tl_tr_bl_br(self):
        self.assertEqual(self.corners_of(0), (0, 0, 0, 0))
        self.assertEqual(self.corners_of(1), (1, 0, 0, 0))
        self.assertEqual(self.corners_of(6), (0, 1, 1, 0))
        self.assertEqual(self.corners_of(15), (1, 1, 1, 1))

    def test_pure_tiles_are_pure(self):
        self.assertFalse(any(any(r) for r in self.mask(0, self.noise)))
        self.assertTrue(all(all(r) for r in self.mask(15, self.noise)))

    def test_neighbours_match_along_every_shared_edge(self):
        masks = {i: self.mask(i, self.noise) for i in range(16)}
        for left in range(16):
            for right in range(16):
                l, r = self.corners_of(left), self.corners_of(right)
                if (l[1], l[3]) == (r[0], r[2]):  # left's TR, BR are right's TL, BL
                    steps = sum(masks[left][y][31] != masks[right][y][0] for y in range(32))
                    self.assertLessEqual(steps, 2, f"{left} | {right}")
                if (l[2], l[3]) == (r[0], r[1]):  # same, top tile over bottom tile
                    steps = sum(masks[left][31][x] != masks[right][0][x] for x in range(32))
                    self.assertLessEqual(steps, 2, f"{left} / {right}")
