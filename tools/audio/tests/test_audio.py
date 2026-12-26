"""The sound of the game, checked without listening to it: the scores add up
and the finished files are neither too loud nor cut, and their loops join.

    py -m unittest discover -s tools/audio/tests
"""
import json
import shutil
import sys
import unittest
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))

import ambiences
import build
import effects
import measure
import pieces
import score
import synth

FAMILIES = ("coast", "forest", "mountain", "moor", "marsh", "desert", "rift")
MAX_MEGABYTES = 40


class Scores(unittest.TestCase):
    def test_every_bar_measures_what_it_should(self):
        for piece in pieces.PIECES:
            for name, text in piece.parts.items():
                with self.subTest(piece=piece.name, part=name):
                    score.read_melody(text, piece.beats)

    def test_a_wrong_bar_is_an_error(self):
        with self.assertRaises(ValueError):
            score.read_melody("1 2 3 | 1 2", 3)
        with self.assertRaises(ValueError):
            score.read_melody("1 9 3", 3)

    def test_there_is_a_chord_for_each_bar(self):
        for piece in pieces.PIECES:
            for section in piece.form:
                with self.subTest(piece=piece.name, part=section.part):
                    self.assertEqual(len(piece.chords[section.part].split()), len(score.split_bars(piece.parts[section.part])))

    def test_the_strong_notes_belong_to_their_chord(self):
        """Nine out of ten of those that are held: the rest is on purpose."""
        held = clash = 0
        for piece in pieces.PIECES:
            for name, chords in piece.chords.items():
                for note in score.read_melody(piece.parts[name], piece.beats):
                    if note.beat % piece.beats != 0 or note.length < 2 or note.shift:
                        continue
                    root = int(chords.split()[int(note.beat // piece.beats)].split("-")[0][0]) - 1
                    held += 1
                    clash += (note.degree - root) % 7 not in (0, 2, 4)
        self.assertGreater(held, 60)
        self.assertLess(clash / held, 0.1)

    def test_all_the_music_asked_for_is_there(self):
        names = {p.name for p in pieces.PIECES}
        self.assertLessEqual(set(FAMILIES) | {"menu", "city_seal", "city_veil", "inn", "boss", "victory", "dungeon_deep", "dungeon_dance"}, names)
        for piece in pieces.PIECES:
            self.assertTrue(60 <= piece.seconds() <= 120, "%s dura %.0f s" % (piece.name, piece.seconds()))
            # A tune with a second part and with answers, not the same bars over and over.
            self.assertGreaterEqual(len({s.part for s in piece.form}), 2, piece.name)


class Synth(unittest.TestCase):
    def test_the_same_seed_gives_the_same_sound(self):
        for make in (lambda: effects.fire_hit(synth.rng("a")), lambda: synth.lute(220, 0.4, synth.rng("a")), lambda: ambiences.fire()):
            np.testing.assert_array_equal(make(), make())

    def test_the_strings_are_in_tune(self):
        for note in (45, 57, 69, 81):
            x = synth.lute(synth.midi_hz(note), 1.5, synth.rng("tune"))
            power = np.abs(np.fft.rfft(x * np.hanning(len(x)), 1 << 19))
            f = np.fft.rfftfreq(1 << 19, 1 / synth.SR)
            near = (f > synth.midi_hz(note) * 0.97) & (f < synth.midi_hz(note) * 1.03)
            found = f[near][power[near].argmax()]
            self.assertLess(abs(1200 * np.log2(found / synth.midi_hz(note))), 8, "cents de la nota %d" % note)

    def test_what_goes_over_the_end_comes_back_at_the_start(self):
        loop = np.zeros(10)
        synth.add_round(loop, np.ones(4), 8)
        np.testing.assert_array_equal(loop, [1, 1, 0, 0, 0, 0, 0, 0, 1, 1])


class Files(unittest.TestCase):
    """The files that go in the game."""

    @classmethod
    def setUpClass(cls):
        cls.sounds = json.loads(build.MANIFEST.read_text(encoding="utf-8"))["sounds"]
        cls.heard = {}
        if shutil.which("ffmpeg") and shutil.which("ffprobe"):
            cls.heard = {i: measure.decode(build.OUT / s["file"]) for i, s in cls.sounds.items() if s["kind"] != "music"}
            cls.music = [i for i, s in cls.sounds.items() if s["kind"] == "music"]

    def each(self):
        if not self.heard:
            self.skipTest("sin ffmpeg no se pueden leer los Ogg")
        yield from self.heard.items()
        for i in self.music:  # one at a time: they are big
            yield i, measure.decode(build.OUT / self.sounds[i]["file"])

    def test_they_are_those_of_this_code(self):
        wanted = build.catalog()
        self.assertEqual(sorted(self.sounds), sorted(wanted))
        old = [i for i, s in self.sounds.items() if s["source"] != build.source_hash(*wanted[i][:2])]
        self.assertEqual(old, [], "py tools/audio/build.py")
        on_disk = {str(p.relative_to(build.OUT)).replace("\\", "/") for p in build.OUT.rglob("*") if p.suffix in (".ogg", ".wav")}
        self.assertEqual(on_disk, {s["file"] for s in self.sounds.values()})

    def test_they_do_not_take_much(self):
        size = sum((build.OUT / s["file"]).stat().st_size for s in self.sounds.values())
        self.assertLess(size, MAX_MEGABYTES * 1e6)

    def test_levels_and_loops(self):
        for identifier, x in self.each():
            kind = self.sounds[identifier]["kind"]
            with self.subTest(sound=identifier):
                self.assertLess(measure.peak(x), 0.98, "satura")
                self.assertGreater(measure.peak(x), 0.08, "no se oye")
                self.assertLess(abs(float(x.mean())), 0.01, "no está centrada en cero")
                # A short file can lose its end, which is silence (master.make). A loop, nothing.
                lost = abs(x.shape[1] / synth.SR - self.sounds[identifier]["seconds"])
                self.assertLess(lost, 0.03 if kind == "sfx" else 0.0001, "el archivo no dura lo que el original")
                if kind == "sfx":
                    self.assertLess(np.abs(x[:, :3]).max(), 0.12, "empieza con un chasquido")
                    self.assertLess(np.abs(x[:, -3:]).max(), 0.03, "acaba con un chasquido")
                    continue
                level = measure.loudness(x)
                low, high = {"music": (-24, -15), "ambience": (-29, -23), "place": (-27, -21)}[kind]
                self.assertTrue(low < level < high, "volumen medio de %.1f dB" % level)
                self.assertLess(measure.join_jump(x), 1.5, "chasquido al volver a empezar")
                if kind == "music":
                    self.assertLess(abs(measure.join_level(x, 1.0)), 24, "corte de volumen al volver a empezar")
                else:
                    self.assertLess(abs(measure.join_level(x)), 9, "corte de volumen al volver a empezar")


if __name__ == "__main__":
    unittest.main()
