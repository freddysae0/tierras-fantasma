"""From a written score to a loop of music.

A melody is text: one token per note, with "|" between bars.
    5      fifth note of the mode, one beat
    5'  5, the same one octave higher or lower (can be repeated)
    b5 #5  half a tone lower or higher
    5_     one more beat for each "_"        5.   half as long again
    5/     half a beat ("//", a quarter)     r    silence
A bar whose notes do not add up to the beats of the piece is an error.
"""
import re
from dataclasses import dataclass, field

import numpy as np

import synth
from synth import SR

MODES = {
    "dorian": (0, 2, 3, 5, 7, 9, 10),
    "phrygian": (0, 1, 3, 5, 7, 8, 10),
    "mixolydian": (0, 2, 4, 5, 7, 9, 10),
    "aeolian": (0, 2, 3, 5, 7, 8, 10),
    "hijaz": (0, 1, 4, 5, 7, 8, 10),  # the phrygian mode of al-Andalus, with its major third
}
TOKEN = re.compile(r"^([b#]?)([1-7r])([',]*)(_*)(/*)(\.?)$")

# Where each instrument sits, from -1 (left) to 1 (right), and how much of the room it takes.
PLACE = {"flute": (0.18, 0.35), "whistle": (0.2, 0.25), "shawm": (-0.15, 0.3), "hurdy": (-0.25, 0.22), "viol": (0.32, 0.4),
         "lute": (-0.32, 0.22), "harp": (-0.28, 0.4), "dulcimer": (0.36, 0.3), "drone": (0.0, 0.25), "choir": (0.0, 0.6),
         "horn": (0.1, 0.5), "bell": (0.25, 0.6), "chime": (-0.4, 0.55), "drum": (0.0, 0.25), "small": (0.4, 0.2)}

# Accompaniments by beats of the bar: when, which notes of the chord (0 root,
# 1 third, 2 fifth, 3 octave, 4 tenth, 5 twelfth) and how loud.
COMPS = {
    (4, "arp"): [(0, (0,), 1), (.5, (2,), .6), (1, (3,), .75), (1.5, (2,), .55), (2, (4,), .8), (2.5, (3,), .55), (3, (2,), .7), (3.5, (3,), .5)],
    (4, "slow"): [(0, (0,), 1), (1, (2,), .6), (2, (3,), .7), (3, (4,), .55)],
    (4, "sparse"): [(0, (0, 2), 1), (2.5, (3,), .5)],
    (4, "strum"): [(0, (0, 2, 3), 1), (1, (2, 3, 4), .55), (2, (0, 2, 3), .8), (3, (2, 3, 4), .55), (3.5, (3, 4), .4)],
    (4, "gallop"): [(b + o, (0,) if o == 0 else (2,), 1 if o == 0 else .55) for b in range(4) for o in (0, .5, .75)],
    (6, "arp"): [(0, (0,), 1), (1, (2,), .55), (2, (3,), .65), (3, (4,), .8), (4, (3,), .5), (5, (2,), .55)],
    (6, "jig"): [(0, (0, 2), 1), (2, (3, 4), .55), (3, (0, 2), .8), (5, (3, 4), .55)],
    (3, "arp"): [(0, (0,), 1), (.5, (2,), .5), (1, (3,), .7), (1.5, (4,), .55), (2, (3,), .65), (2.5, (2,), .5)],
    (3, "waltz"): [(0, (0,), 1), (1, (2, 3), .5), (2, (2, 4), .55)],
    (5, "limp"): [(0, (0,), 1), (1, (2,), .5), (2, (3,), .65), (3, (0,), .8), (4, (4,), .5)],
}
# Percussion: a letter per half beat. D frame drum, t its rim, b tabor, W war drum,
# j jingles, k tick, K tock, o bones; "." nothing. Several lines sound together.
DRUMS = {"D": ("drum", synth.frame_drum, 1.0), "d": ("drum", synth.frame_drum, 0.5), "t": ("small", synth.frame_tap, 1.0),
         "b": ("small", synth.tabor, 1.0), "B": ("drum", synth.tabor, 1.5), "W": ("drum", synth.war_drum, 1.0), "w": ("drum", synth.war_drum, 0.55),
         "j": ("small", synth.jingle, 1.0), "k": ("small", synth.tick, 1.0), "K": ("drum", synth.tock, 1.0), "o": ("small", synth.bones, 1.0)}
ORNAMENTED = {"flute", "whistle", "shawm", "hurdy"}
SHORT = {"lute", "harp", "dulcimer", "chime", "bell"}  # they ring by themselves


@dataclass
class Note:
    beat: float
    length: float
    degree: int  # 0 = first note of the mode, 7 = one octave higher
    shift: int = 0  # half tones out of the mode


@dataclass
class Section:
    """Some bars of the piece: which melody, who plays it and what goes under it."""
    part: str
    lead: tuple = ()  # (instrument, octave, volume[, first bar, last bar])
    second: tuple = ()  # (instrument, octave, volume, steps below the melody)
    comp: tuple = ()  # (instrument, pattern, octave, volume)
    bass: tuple = ()  # (instrument, octave, volume)
    held: tuple = ()  # (instrument, octave, volume): the chord, all the bar
    drone: tuple = ()  # (octave, volume): tonic and fifth, all along
    drums: tuple = ()  # lines of percussion
    drums_volume: float = 1.0
    vary: bool = False  # joins the long notes with passing ones


@dataclass
class Piece:
    name: str
    tonic: int  # MIDI
    mode: str
    tempo: float  # beats per minute
    beats: int  # per bar
    parts: dict
    chords: dict
    form: list
    room: float = 2.0
    dark: float = 2600.0
    about: str = ""
    extra: tuple = ()  # (instrument, octave, volume, melody part, first bar of the piece)
    level: float = -20.0

    def bars(self):
        return sum(len(split_bars(self.parts[s.part])) for s in self.form)

    def seconds(self):
        return self.bars() * self.beats * 60.0 / self.tempo


def split_bars(text):
    return [b.strip() for b in text.split("|") if b.strip()]


def read_note(token):
    match = TOKEN.match(token)
    if match is None:
        raise ValueError("no se entiende la nota %r" % token)
    accidental, name, octaves, longer, shorter, dot = match.groups()
    length = (1.0 + len(longer)) * 0.5 ** len(shorter) * (1.5 if dot else 1.0)
    if name == "r":
        return None, 0, length
    degree = int(name) - 1 + 7 * (octaves.count("'") - octaves.count(","))
    return degree, {"": 0, "b": -1, "#": 1}[accidental], length


def read_melody(text, beats):
    notes = []
    for number, bar in enumerate(split_bars(text)):
        at = 0.0
        for token in bar.split():
            degree, shift, length = read_note(token)
            if degree is not None:
                notes.append(Note(number * beats + at, length, degree, shift))
            at += length
        if abs(at - beats) > 1e-6:
            raise ValueError("el compás %d (%s) mide %g y no %d" % (number + 1, bar, at, beats))
    return notes


def join_steps(notes):
    """A long note before a jump hands over through the note in between."""
    out = []
    for i, note in enumerate(notes):
        after = notes[i + 1] if i + 1 < len(notes) else None
        jump = after.degree - note.degree if after is not None else 0
        if note.length >= 2 and abs(jump) >= 2 and abs(after.beat - note.beat - note.length) < 1e-6:
            out.append(Note(note.beat, note.length - 0.5, note.degree, note.shift))
            out.append(Note(after.beat - 0.5, 0.5, after.degree - (1 if jump > 0 else -1)))
        else:
            out.append(note)
    return out


class Mixer:
    def __init__(self, piece):
        self.piece = piece
        self.size = synth.round_size(synth.samples(piece.seconds()))
        self.beat = self.size / SR / (piece.bars() * piece.beats)  # the tempo, to one part in a thousand
        self.tracks = {}
        self.random = synth.rng(piece.name)
        self.cache = {}

    def pitch(self, degree, octave=0, shift=0):
        steps = MODES[self.piece.mode]
        return self.piece.tonic + 12 * (octave + degree // 7) + steps[degree % 7] + shift

    def track(self, name):
        if name not in self.tracks:
            self.tracks[name] = np.zeros(self.size)
        return self.tracks[name]

    def play(self, instrument, midi, beat, length, volume, late=0.0):
        seconds = max(0.08, length * self.beat * (1.0 if instrument in ("drone", "choir", "viol") else 0.94))
        variant = int(self.random.integers(3)) if instrument in SHORT else int(self.random.integers(2))
        key = (instrument, midi, round(seconds, 3), variant)
        if key not in self.cache:
            self.cache[key] = getattr(synth, instrument)(synth.midi_hz(midi), seconds, synth.rng(key))
        human = 0.0 if instrument in ("drone", "choir") else self.random.normal(0, 0.005)
        start = int((beat * self.beat + human + late) * SR)
        synth.add_round(self.track(instrument), self.cache[key], start, volume)

    def hit(self, letter, beat, volume):
        track, sound, loud = DRUMS[letter]
        key = (letter, int(self.random.integers(4)))
        if key not in self.cache:
            self.cache[key] = sound(synth.rng(key))
        start = int((beat * self.beat + self.random.normal(0, 0.003)) * SR)
        synth.add_round(self.track(track), self.cache[key], start, volume * loud * (0.88 + 0.24 * self.random.random()))

    def melody(self, notes, first_beat, instrument, octave, volume, below=0):
        beats = self.piece.beats
        for note in notes:
            place = note.beat % beats
            accent = 1.0 if place == 0 else (0.9 if place == int(place) else 0.8)
            midi = self.pitch(note.degree - below, octave, 0 if below else note.shift)
            beat = first_beat + note.beat
            if instrument in ORNAMENTED and note.length >= 1 and place == 0 and below == 0 and self.random.random() < 0.45:
                grace = self.pitch(note.degree + 1, octave)
                self.play(instrument, grace, beat, 0.07 / self.beat, volume * 0.6)
                self.play(instrument, midi, beat + 0.075 / self.beat, note.length - 0.075 / self.beat, volume * accent)
            else:
                self.play(instrument, midi, beat, note.length, volume * accent)

    def section(self, s, first_beat):
        piece, beats = self.piece, self.piece.beats
        bars = len(split_bars(piece.parts[s.part]))
        notes = read_melody(piece.parts[s.part], beats)
        if s.vary:
            notes = join_steps(notes)
        for lead in s.lead:
            instrument, octave, volume = lead[:3]
            first, last = (lead[3], lead[4]) if len(lead) > 3 else (1, bars)
            mine = [n for n in notes if first <= n.beat // beats + 1 <= last]
            self.melody(mine, first_beat, instrument, octave, volume)
        if s.second:
            self.melody(notes, first_beat, s.second[0], s.second[1], s.second[2], below=s.second[3])
        chords = piece.chords[s.part].split()
        if len(chords) != bars:
            raise ValueError("%s, parte %s: %d acordes para %d compases" % (piece.name, s.part, len(chords), bars))
        for bar, text in enumerate(chords):
            halves = text.split("-")
            for i, chord in enumerate(halves):
                size = beats / len(halves)
                self.harmony(s, chord, first_beat + bar * beats + i * size, i * size, size)
            for line in s.drums:
                pattern = line.split("|")
                pattern = pattern[bar % len(pattern)].replace(" ", "")
                if len(pattern) != beats * 2:
                    raise ValueError("%s: el ritmo %r no mide un compás" % (piece.name, line))
                for i, letter in enumerate(pattern):
                    if letter != ".":
                        self.hit(letter, first_beat + bar * beats + i * 0.5, 0.75 * s.drums_volume * (1.0 if i == 0 else 0.8))
        if s.drone:
            for four in range(0, bars, 4):
                length = min(4, bars - four) * beats
                for degree, loud in ((0, 1.0), (4, 0.7)):
                    self.play("drone", self.pitch(degree, s.drone[0]), first_beat + four * beats, length + 0.5, s.drone[1] * loud)

    def harmony(self, s, chord, beat, from_beat, size):
        """A chord is the degree of its root; with "o", without its third."""
        root = int(chord[0]) - 1
        tones = (root, root + (4 if "o" in chord else 2), root + 4, root + 7, root + (7 if "o" in chord else 9), root + 11)
        low = -1 if root >= 4 else 0  # keeps the hands in the same place
        if s.comp:
            instrument, pattern, octave, volume = s.comp
            for at, which, loud in COMPS[(self.piece.beats, pattern)]:
                if from_beat <= at < from_beat + size:
                    for i, tone in enumerate(which):
                        self.play(instrument, self.pitch(tones[tone], octave + low), beat + at - from_beat, 1.2, volume * loud, late=0.012 * i)
        if s.bass:
            instrument, octave, volume = s.bass
            self.play(instrument, self.pitch(root, octave + low), beat, size, volume)
        if s.held:
            instrument, octave, volume = s.held
            for tone in (0, 2, 3) if "o" in chord else (0, 1, 2):
                self.play(instrument, self.pitch(tones[tone], octave + low), beat, size + 0.3, volume * (1.0 if tone == 0 else 0.75))


def render(piece):
    """The piece as a stereo loop (2 × samples), not levelled yet."""
    mixer = Mixer(piece)
    beat = 0.0
    for s in piece.form:
        mixer.section(s, beat)
        beat += len(split_bars(piece.parts[s.part])) * piece.beats
    for instrument, octave, volume, part, bar in piece.extra:
        mixer.melody(read_melody(piece.parts[part], piece.beats), bar * piece.beats, instrument, octave, volume)
    dry = np.zeros((2, mixer.size))
    send = np.zeros(mixer.size)
    for name, track in mixer.tracks.items():
        pan, wet = PLACE[name]
        angle = (pan + 1) * np.pi / 4
        dry[0] += track * np.cos(angle)
        dry[1] += track * np.sin(angle)
        send += track * wet
    return dry + 1.6 * synth.reverb(send, piece.room, piece.dark)
