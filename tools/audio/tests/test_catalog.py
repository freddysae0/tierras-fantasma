"""The list of sounds and of music are complete and coherent."""
import json
import sys
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
import audition
import catalog
import chosen
import effects
import measure
import suno

GAME = HERE.parents[2] / "client"


class Catalog(unittest.TestCase):
    def test_what_the_game_already_plays_is_in_the_catalog(self):
        ids = {e.id for e in catalog.read()}
        voices = tuple(v + "_" for v in effects.VOICES)  # each creature has its own voice there
        missing = [name for name in effects.effects() if name not in ids and not name.startswith(voices)]
        self.assertEqual(missing, [])

    def test_what_says_that_exists_does(self):
        for e in catalog.read():
            if e.exists:
                self.assertIsNotNone(audition.now(e), e.id)

    def test_versions_are_of_sounds_of_their_family(self):
        for family in {e.family for e in catalog.read()}:
            ids = {e.id for e in catalog.read() if e.family == family}
            self.assertEqual(set(audition.versions(family)) - ids, set(), family)


class Chosen(unittest.TestCase):
    def test_every_pick_is_a_version_that_exists(self):
        for name, letter in chosen.letters().items():
            with self.subTest(sound=name):
                entry = chosen.entries()[name]
                if letter == "0":
                    self.assertIsNotNone(audition.now(entry))
                else:
                    self.assertIn(letter, audition.versions(entry.family)[name])

    def test_a_family_that_is_in_the_game_is_there_whole(self):
        families = {chosen.entries()[name].family for name in chosen.letters()}
        self.assertEqual([e.id for e in catalog.read() if e.family in families and e.id not in chosen.letters()], [])

    def test_the_takes_are_different_and_equally_loud(self):
        first, second = chosen.make("step_grass", 0), chosen.make("step_grass", 1)
        self.assertFalse(first.shape == second.shape and (first == second).all())
        self.assertAlmostEqual(measure.loudness(first), measure.loudness(second), delta=1.5)


    def test_the_voices_of_men_and_women_are_apart(self):
        for race in ("human", "undead"):
            he, she = chosen.make(race + "_m_hurt", 0), chosen.make(race + "_f_hurt", 0)
            self.assertGreater(audition.difference(he, she), 2, race)


class Music(unittest.TestCase):
    def test_prompts_fit_in_suno_and_do_not_repeat(self):
        songs = suno.songs()
        self.assertEqual(len({s["file"] for s in songs}), len(songs))
        self.assertEqual(len({s["style"] for s in songs}), len(songs))
        self.assertLessEqual(max(len(s["style"]) for s in songs), 1000)

    def test_every_zone_has_a_piece(self):
        zones = json.loads((GAME / "data" / "ambience.json").read_text(encoding="utf-8"))["zones"]
        files = {s.file for s in suno.SONGS}
        cities = {str(z) for z in range(11, 19)}
        self.assertEqual([z for z in zones if z not in cities and "zone_%02d" % int(z) not in files], [])

    def test_the_document_is_up_to_date(self):
        self.assertEqual(suno.DOC.read_text(encoding="utf-8"), suno.document())


if __name__ == "__main__":
    unittest.main()
