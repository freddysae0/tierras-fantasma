"""Building blocks for the versions: materials, rubs, water, voices and rooms.

Everything returns a mono array at synth.SR and takes the random generator r
first, so that each take comes out a little different. Read-only for the
families: whoever needs something else writes it in their own module.
"""
import numpy as np

import synth
from effects import _hiss, _metal, _sum, _throat, _tone, _whoosh
from synth import SR, decay, envelope, filtered, midi_hz, samples

mix = _sum          # mix(x, (y, second, volume), ...)
tone = _tone        # tone(f or (from, to), seconds, fall, partials, attack)
metal = _metal      # metal(r, f, seconds, partials)
whoosh = _whoosh    # whoosh(r, seconds, low, high, top)
hiss = _hiss        # hiss(r, seconds, low, high, tremble)
throat = _throat    # throat(r, f points, seconds, 1st formant, 2nd formant, rough, breath, partials, wobble, width)

# Materials: (partial, loudness, how long it lasts) of a piece that is struck.
MATERIALS = {
    "wood": ((1, 1, 1), (2.57, .5, .6), (4.95, .25, .35), (7.6, .1, .2)),
    "hollow_wood": ((1, 1, 1), (1.47, .6, .8), (2.09, .4, .6), (3.3, .2, .3)),
    "stone": ((1, 1, 1), (1.83, .7, .7), (3.11, .5, .5), (4.7, .35, .3), (6.9, .2, .2)),
    "iron": ((1, 1, 1), (1.51, .8, .9), (2.16, .6, .8), (2.87, .5, .6), (3.63, .4, .5), (5.72, .25, .35)),
    "blade": ((1, .5, .8), (2.76, 1, 1), (5.4, .8, .8), (8.93, .5, .6), (13.3, .25, .4)),
    "glass": ((1, 1, 1), (2.32, .5, .7), (4.25, .4, .5), (6.63, .3, .3)),
    "bone": ((1, 1, 1), (2.2, .6, .6), (3.9, .4, .4)),
    "ceramic": ((1, 1, 1), (1.94, .7, .6), (3.4, .4, .4), (5.1, .3, .25)),
    "bronze": ((.5, .5, 1), (1, 1, .9), (1.19, .6, .7), (1.5, .4, .6), (2, .6, .6), (2.66, .3, .4), (4.1, .2, .25)),
}


def struck(r, material, f, seconds, hard=0.5):
    """A piece of a material that is struck. hard: 0 a mallet, 1 a hammer."""
    n = samples(seconds)
    t = np.arange(n) / SR
    x = np.zeros(n)
    for ratio, loud, lasts in MATERIALS[material]:
        hz = f * ratio * r.uniform(0.985, 1.015)
        if hz < 14000:
            x += loud * (0.4 + 0.6 * hard if ratio > 2 else 1) * np.sin(2 * np.pi * hz * t + r.random() * 6.28) * decay(n, seconds * lasts)
    click = filtered(r.standard_normal(n), 300 + 1500 * hard, 2500 + 9000 * hard) * decay(n, 0.012 + 0.03 * (1 - hard))
    return (x / (np.abs(x).max() + 1e-9) + click * (0.3 + 0.7 * hard)) * envelope(n, 0.0006, min(0.03, seconds / 4))


def thump(r, f=80, seconds=0.25, soft=0.5):
    """Weight: a body, a fist, a sack. It also has middle notes, for small speakers."""
    n = samples(seconds)
    body = tone((f * 2.2, f), seconds, seconds * 0.8, (1, .5, .25))
    skin = filtered(r.standard_normal(n), 120, 500 + 2500 * (1 - soft)) * decay(n, 0.05 + 0.08 * soft)
    return body + skin * 0.7


def rub(r, seconds, low, high, strokes=1, grain=0.5):
    """Something that slides: cloth (grain 0), leather (0.5), sand or scales (1)."""
    n = samples(seconds)
    at = np.arange(n) / n
    move = np.abs(np.sin(np.pi * strokes * at)) ** 0.7
    x = filtered(r.standard_normal(n), low, high)
    if grain > 0:
        knots = np.abs(r.standard_normal(max(4, int(seconds * 220)))) ** (1 + 2 * grain)
        x = x * ((1 - grain) + grain * np.interp(np.linspace(0, len(knots) - 1, n), np.arange(len(knots)), knots))
    return x * move


def grains(r, seconds, count, piece, bunch=1.0, fade=0.7):
    """Many little pieces: piece(r) each time. bunch > 1 puts them at the beginning."""
    x = np.zeros(samples(seconds))
    for _ in range(count):
        at = r.random() ** bunch
        synth.add_at(x, piece(r), int(at * len(x)), r.uniform(0.3, 1) * (1 - fade * at))
    return x * envelope(len(x), 0.0005, min(0.05, seconds / 4))


def crackle(r, seconds, count, low, high, bunch=1.6):
    """Dry snaps: fire, twigs, sparks, frost."""
    def snap(r):
        m = r.uniform(0.003, 0.018)
        return filtered(r.standard_normal(samples(m)), low, high) * decay(samples(m), m)
    return grains(r, seconds, count, snap, bunch, 0.3)


def bubble(r, f=600, seconds=0.09):
    """A bubble of water: its note rises as it closes. The seed of every water sound."""
    n = samples(seconds)
    t = np.arange(n) / SR
    hz = f * r.uniform(0.8, 1.25) * (1 + 1.2 * t / seconds)
    return np.sin(2 * np.pi * np.cumsum(hz) / SR) * decay(n, seconds) * envelope(n, 0.002, 0.01)


def water(r, seconds, count, low=350, high=1400, foam=0.3):
    """Moved water: many bubbles and some foam."""
    x = grains(r, seconds, count, lambda r: bubble(r, np.exp(r.uniform(np.log(low), np.log(high))), r.uniform(0.03, 0.14)), 1.2, 0.5)
    n = len(x)
    return x + filtered(r.standard_normal(n), 700, 6000, 1) * envelope(n, seconds * 0.15, seconds * 0.6) * foam


def squeak(r, f, seconds, uneven=0.3, rough=0.6):
    """Friction that sticks and slips: a hinge, a rope, leather."""
    n = samples(seconds)
    knots = 1 + uneven * r.standard_normal(max(4, int(seconds * 14)))
    line = np.interp(np.linspace(0, len(knots) - 1, n), np.arange(len(knots)), knots)
    low, high = (f if isinstance(f, tuple) else (f, f))
    phase = np.cumsum(np.geomspace(low, high, n) * np.clip(line, 0.4, 1.8)) / SR
    x = np.sin(2 * np.pi * phase) + rough * ((phase % 1) * 2 - 1)
    x = synth.spectrum_filter(synth.padded(x, 2000), lambda hz: synth.band(250, 5000)(hz) * synth.peak(900, 250, 3)(hz) * synth.peak(2300, 400, 2)(hz))[:n]
    return x * envelope(n, 0.02, seconds * 0.35) * (0.6 + 0.4 * np.abs(line - 1) / (uneven + 1e-6)).clip(0, 1.4)


def boom(r, seconds=1.0, f=50, high=900):
    """An explosion or something enormous that falls."""
    n = samples(seconds)
    burst = filtered(r.standard_normal(n), 50, high, 1) * decay(n, seconds * 0.6)
    crack = filtered(r.standard_normal(n), 800, 7000) * decay(n, 0.05)
    return burst * 0.9 + tone((f * 3, f), seconds, seconds * 0.7, (1, .6, .3)) + crack * 0.5


def swell(x, power=1.5):
    """Grows from nothing to its end."""
    return x * (np.arange(len(x)) / len(x)) ** power


def backwards(x):
    return x[::-1].copy()


def push(x, amount=2.0):
    """Warm saturation: thickens and makes low notes audible in small speakers."""
    x = x / (np.abs(x).max() + 1e-9)
    return np.tanh(x * amount) / np.tanh(amount)


def faster(x, ratio):
    """Plays at another speed: higher and shorter, or lower and longer. ratio can be an array of points."""
    points = np.atleast_1d(np.asarray(ratio, float))
    n = int(len(x) / points.mean())
    speed = np.interp(np.linspace(0, len(points) - 1, n), np.arange(len(points)), points) if len(points) > 1 else np.full(n, points[0])
    at = np.cumsum(speed) - speed[0]
    return np.interp(at, np.arange(len(x)), x, right=0.0) * envelope(n, 0.0005, 0.01)


def notes(r, instrument, line, seconds=0.5):
    """A little melody: line = [(midi note, second it starts, volume), ...]; instrument, one of synth."""
    return mix(*[(instrument(midi_hz(m), seconds, r), at, volume) for m, at, volume in line])


def room(x, seconds=0.8, wet=0.25, dark=3500):
    """Puts a sound in a place: 0.3 a room, 0.8 a cave, 2 a cathedral. In mono."""
    late = synth.reverb(x, seconds, dark, loop=False)[0]
    late *= np.abs(x).max() / (np.abs(late).max() + 1e-9)
    out = late * wet
    out[:len(x)] += x
    # What is no longer heard is not kept.
    loud = np.nonzero(np.abs(out) > np.abs(out).max() * 0.004)[0]
    out = out[:loud[-1] + 1] if len(loud) else out
    return out * envelope(len(out), 0.0005, min(0.15, len(out) / SR / 4))


def fit(x, seconds, release=0.08):
    n = min(len(x), samples(seconds))
    return x[:n] * envelope(n, 0.0005, min(release, seconds / 3))
