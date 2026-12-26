"""Versions of the family magia: the schools of magic and what they do to you.

The magic of 1347 comes out of things that exist: candles, stained glass,
roots, ice, stone, bells and voices. Inside each letter, gathering a spell,
letting it go and its arrival are made of the same things.

clases_b takes its tools from here: whoever changes one has to make that
family again too (audition.py render --family clases_b --all).
"""
import numpy as np

import synth
from ambiences import creak
from candidates.kit import *

# --- tools --------------------------------------------------------------------

# The two resonances of the mouth for each vowel.
VOWELS = {"a": (760, 1250), "e": (480, 1850), "i": (310, 2250), "o": (480, 860), "u": (330, 700), "m": (240, 900)}


def even(x):
    return x / (np.abs(x).max() + 1e-9)


def blend(*parts):
    """As mix(), but every part arrives with the same height: volume is what it says."""
    parts = [p if isinstance(p, tuple) else (p, 0.0, 1.0) for p in parts]
    return mix(*[(even(x), at, volume) for x, at, volume in parts])


def shape(x, *points):
    """Its loudness goes through these points, from the start to the end."""
    return x * np.interp(np.linspace(0, 1, len(x)), np.linspace(0, 1, len(points)), points)


def gather(x, power=1.2, floor=0.16):
    """What is being cast: it is heard at once, it grows, and it has no ending of its own."""
    return even(x) * (floor + (1 - floor) * (np.arange(len(x)) / len(x)) ** power) * envelope(len(x), 0.02, 0.14)


def flow(r, seconds, points, width=1.5, loud=(1,)):
    """Air whose colour moves through these frequencies: breath, wind, suction."""
    n = samples(seconds)
    steps = max(4, int(seconds * 7))
    at = np.linspace(0, steps - 1, n)
    centres = np.exp(np.interp(np.linspace(0, 1, steps), np.linspace(0, 1, len(points)), np.log(points)))
    x = np.zeros(n)
    for i, f in enumerate(centres):
        x += synth.noise(n, r, f / width, f * width) * np.sqrt(np.clip(1 - np.abs(at - i), 0, 1))
    return shape(x, *loud) * envelope(n, min(0.02, seconds / 6), min(0.12, seconds / 3))


def sing(r, line, seconds, vowels="a", people=3, air=0.12, attack=0.08, release=0.3, spread=0.006):
    """People singing a line of notes (Hz) while the vowel changes."""
    line = np.atleast_1d(line).astype(float)
    first, second = zip(*[VOWELS[v] for v in vowels])
    x = 0
    for _ in range(people):
        own = line * (1 + r.normal(0, spread))
        x = x + throat(r, own, seconds, first, second, 0.03, air, max(3, int(4200 / line.mean())), 0.008, 0.2)
    return x * envelope(len(x), attack, min(release, seconds / 2))


def whisper(r, seconds, count, dark=1.0):
    """Someone says things that are not words."""
    def syllable(r):
        n = samples(r.uniform(0.06, 0.17))
        if r.random() < 0.4:
            x = synth.noise(n, r, 2600 * dark, 6500 * dark) * 0.5
        else:
            first, second = VOWELS["aeiou"[int(r.integers(5))]]
            x = synth.noise(n, r, first * 0.85, first * 1.2) + synth.noise(n, r, second * 0.9, second * 1.15) * 0.8
        return x * envelope(n, 0.02, n / synth.SR * 0.6)
    x = np.zeros(samples(seconds))
    for i in range(count):
        synth.add_at(x, syllable(r), int((i + r.uniform(0, 0.8)) / count * len(x)), r.uniform(0.5, 1))
    return x * envelope(len(x), 0.005, min(0.1, seconds / 4))


def rubbed(r, f, seconds, material="glass"):
    """A piece that sings because something rubs it: the edge of a glass, a bowl, a sword."""
    n = samples(seconds)
    t = np.arange(n) / synth.SR
    x = synth.noise(n, r, f * 1.5, min(9000, f * 6)) * 0.05
    for ratio, loud, _ in MATERIALS[material]:
        for _ in range(2):
            hz = f * ratio * r.uniform(0.996, 1.004)
            if hz < 9000:
                x = x + loud / ratio ** 0.6 * np.sin(2 * np.pi * hz * t + r.random() * 6) * (1 + 0.35 * np.sin(2 * np.pi * r.uniform(2, 6) * t + r.random() * 6))
    return x * envelope(n, min(0.1, seconds / 3), min(0.2, seconds / 3))


def closer(r, seconds, count, piece, power=0.6, grow=True):
    """Pieces that come faster and faster (power < 1) or slower and slower (> 1)."""
    x = np.zeros(samples(seconds))
    for i in range(count):
        at = (i / count) ** power
        synth.add_at(x, even(piece(r)), int(at * len(x)), (0.35 + 0.65 * at if grow else 1 - 0.6 * at) * r.uniform(0.8, 1))
    return x * envelope(len(x), 0.0005, min(0.08, seconds / 4))


def flame(r, seconds, low=90, high=900, flutter=11):
    """Fire that breathes: a low noise that shakes without order."""
    n = samples(seconds)
    knots = np.abs(1 + 0.55 * r.standard_normal(max(4, int(seconds * flutter))))
    shake = np.interp(np.linspace(0, len(knots) - 1, n), np.arange(len(knots)), knots)
    return (synth.noise(n, r, low, high, 1) + synth.noise(n, r, high, high * 3, 1.5) * 0.15 * shake) * shake * envelope(n, 0.02, min(0.2, seconds / 3))


def rip(r, seconds, low, high, threads=(70, 190)):
    """Cloth or parchment that tears: its threads give one after another."""
    n = samples(seconds)
    phase = np.cumsum(np.geomspace(*threads, n) * (1 + 0.25 * np.repeat(r.standard_normal(n // 400 + 1), 400)[:n])) / synth.SR
    return flow(r, seconds, (low, high), 2.2) * (0.12 + np.exp(-7 * (phase % 1)))


def bubbles(r, seconds, count, low, high, foam=0.08, bunch=1.3):
    """As water(), with hardly any foam and thinning out: one hears the drops, not a hiss."""
    x = even(grains(r, seconds, count, lambda r: bubble(r, np.exp(r.uniform(np.log(low), np.log(high))), r.uniform(0.04, 0.14)), bunch, 0.6))
    return x + even(flow(r, seconds, (low * 2, high * 2.5, high), 2, (0.6, 1, 0.1))) * foam


def plucked(r, note, seconds):
    """A harp string that a hand stops in time."""
    return fit(synth.harp(midi_hz(note), 0.1, r), seconds, seconds * 0.5)


def chain(r, seconds, count, f=2100, bunch=1.0):
    return grains(r, seconds, count, lambda r: struck(r, "iron", f * r.uniform(0.75, 1.3), r.uniform(0.05, 0.14), 0.5), bunch, 0.4)


def shards(r, seconds, count, f=2200, material="glass"):
    return grains(r, seconds, count, lambda r: struck(r, material, f * r.uniform(0.6, 1.9), r.uniform(0.05, 0.22), 0.6), 2.2, 0.7)


def heart(r, f=52, gap=0.17):
    return mix(thump(r, f, 0.2, 0.8), (thump(r, f * 1.15, 0.16, 0.9), gap, 0.7))


def cloth(r, seconds, low=250, high=2600, strokes=1):
    return rub(r, seconds, low, high, strokes, 0.25)


def wood_creak(r, seconds):
    x = np.concatenate([creak(r), creak(r), creak(r)])
    return fit(x, seconds, 0.1)


# --- blows that need gathering ---------------------------------------------------

def physical_cast_a(r): return gather(blend(rub(r, .7, 250, 2200, .5, .6), (squeak(r, (150, 240), .7), 0, .45), (flow(r, .7, (600, 1500)), 0, .5)))
def physical_go_a(r): return blend((flow(r, .26, (1700, 500), 1.6, (1, .7, .1)), 0, .8), (whoosh(r, .28, 300, 1900, .25), 0, .8), (thump(r, 130, .12), 0, .6))
def physical_cast_b(r): return gather(blend(rub(r, .7, 1500, 6000, .5, .5), (faster(rubbed(r, 400, .8, "iron"), (1, 1.28)), 0, .3)))
def physical_go_b(r): return blend((whoosh(r, .24, 900, 4500, .3), 0, 1), (struck(r, "blade", 520, .32, .4), .01, .4), (thump(r, 160, .1, .2), 0, .4))
def physical_cast_c(r): return gather(blend(closer(r, .7, 7, synth.frame_drum, .65), (flow(r, .7, (180, 420), 1.8), 0, .35)))
def physical_go_c(r): return blend(fit(synth.war_drum(r), .36, .12), (whoosh(r, .25, 200, 1100, .2), 0, .6), (struck(r, "wood", 320, .08, .8), 0, .4))


# --- holy -----------------------------------------------------------------------

D4, FS4, A4, D5, FS5, A5, D6 = (midi_hz(m) for m in (62, 66, 69, 74, 78, 81, 86))


def holy_cast_a(r):
    window = blend(*[(rubbed(r, f, 1.6 - at), at, v) for f, at, v in ((D5, 0, .8), (A5, .3, .6), (FS5, .6, .6), (D6, .95, .4))])
    return gather(blend(window, (sing(r, D4, 1.6, "ua", 3), 0, .6), (sing(r, A4, 1.3, "ua", 2), .3, .45)))


def holy_go_a(r):
    return room(blend(*[(struck(r, "glass", f, .55, .4), i * .035, .7) for i, f in enumerate((D5, FS5, A5, D6))], (whoosh(r, .35, 900, 4200, .3), 0, .4), (sing(r, D5, .5, "a", 2, attack=.02), 0, .4)), .7, .25)


def holy_hit_a(r):
    return room(blend((struck(r, "bronze", D5, .9, .6), 0, 1), (shards(r, .5, 14, 1900), .01, .35), (struck(r, "glass", A5, .5), .02, .35), (thump(r, 95, .22), 0, .7)), .7, .2)


def holy_cast_b(r):
    return gather(blend(sing(r, (147, 147, 165, 165, 196), 1.6, "uoa", 1, .2), (sing(r, (73.5, 73.5, 82.5, 98), 1.6, "o", 1, .1), 0, .3), (flame(r, 1.6, 250, 1300, 16), 0, .35), (crackle(r, 1.6, 12, 900, 5000, 1), 0, .2)))


def holy_go_b(r):
    return room(blend(sing(r, (196, 294, 294), .65, "oa", 2, .2, .015), (flow(r, .4, (500, 2400), 2, (1, .5, .1)), 0, .5), (flame(r, .5, 150, 900), 0, .35)), .8, .3)


def holy_hit_b(r):
    return room(blend(sing(r, (156, 147, 147), .6, "ao", 4, .15, .006), (sing(r, 294, .5, "a", 2, .2, .006), 0, .5), (thump(r, 80, .3), 0, .9), (flow(r, .4, (2600, 700), 2, (1, .3, 0)), 0, .45)), .9, .3)


def holy_cast_c(r):
    bells = closer(r, 1.6, 12, lambda r: struck(r, "bronze", D6 * r.choice((.5, .75, 1)), .5, .3), .7)
    return gather(blend(bells, (chain(r, 1.6, 26, 2600), 0, .35), (flow(r, 1.6, (500, 900, 600, 1300), 1.7), 0, .3)), 1)


def holy_go_c(r):
    return blend(struck(r, "bronze", D6 * .75, .8, .5), (struck(r, "bronze", D6, .7, .4), .07, .7), (chain(r, .4, 12, 2600, 1.5), 0, .4), (whoosh(r, .4, 500, 2200, .3), 0, .5))


def holy_hit_c(r):
    return fit(blend(struck(r, "bronze", 196, 1.3, .9), (struck(r, "iron", 610, .25, 1), 0, .45), (thump(r, 65, .35, .2), 0, .9), (rub(r, .5, 300, 2500, .8, 1), .05, .2)), 1.2, .4)


# --- fire -----------------------------------------------------------------------

def fire_cast_a(r): return gather(blend(flame(r, 1.6, 90, 700), (closer(r, 1.6, 24, lambda r: crackle(r, .05, 3, 700, 5500), .7), 0, .6), (flow(r, 1.6, (200, 600), 2), 0, .4)))
def fire_go_a(r): return blend((flow(r, .55, (350, 1100, 400), 2.2, (1, .8, .3, 0)), 0, 1), (crackle(r, .5, 18, 800, 5500), 0, .6), (thump(r, 75, .2), 0, .6))
def fire_hit_a(r): return blend(boom(r, .75, 48, 1100), (struck(r, "wood", 210, .12, 1), 0, .5), (crackle(r, .8, 34, 700, 6000), .02, .6), (flame(r, .7, 100, 800), .03, .35))


def fire_cast_b(r):
    blow = [(flow(r, s, (260, 750, 420), 1.8, (.2, 1, .1)), at, v) for at, s, v in ((0, .45, .5), (.45, .42, .7), (.85, .38, .85), (1.2, .4, 1))]
    return gather(blend(blend(*blow), (squeak(r, (210, 330), 1.6), 0, .16), (crackle(r, 1.6, 34, 1500, 7000, .7), 0, .4), (flame(r, 1.6, 70, 350), 0, .4)), .9, .3)


def fire_go_b(r): return blend((flow(r, .2, (300, 700), 1.5), 0, .7), (struck(r, "wood", 150, .14, .6), .0, .8), (flow(r, .32, (650, 260), 1.5, (1, .5, 0)), .16, 1), (struck(r, "iron", 330, .3, .4), .16, .3), (crackle(r, .3, 20, 2200, 8000), .16, .4))
def fire_hit_b(r): return blend((struck(r, "iron", 420, .6, .9), 0, .8), (thump(r, 70, .35, .3), 0, 1), (crackle(r, .7, 60, 2400, 8500, 2), 0, .7), (flow(r, .5, (1200, 300), 2, (1, .3, 0)), 0, .5))


def fire_cast_c(r):
    return gather(blend(grains(r, 1.6, 46, lambda r: bubble(r, r.uniform(170, 520), r.uniform(.04, .1)), .8, 0), (synth.noise(samples(1.6), r, 2200, 6500) * rub(r, 1.6, 20, 200, .5, 1), 0, .45), (flame(r, 1.6, 110, 500, 6), 0, .5)))


def fire_go_c(r): return blend((faster(bubbles(r, .45, 14, 200, 600, .25), (.8, 1.2)), 0, .7), (flow(r, .55, (180, 520, 900), 2, (.8, 1, .3, 0)), 0, 1), (struck(r, "ceramic", 330, .1, .4), 0, .5))
def fire_hit_c(r): return blend((shards(r, .35, 16, 900, "ceramic"), 0, .9), (thump(r, 85, .25, .3), 0, .8), (flow(r, .8, (300, 1300, 500), 2.4, (.3, 1, .4, .1)), .03, .8), (grains(r, .7, 20, lambda r: bubble(r, 300, .06)), .1, .4))


# --- nature ----------------------------------------------------------------------

def leaf(r):
    return synth.noise(samples(.05), r, 1400, 5200) * envelope(samples(.05), .012, .03)


def nature_cast_a(r): return gather(blend(grains(r, 1.6, 90, leaf, .75, 0), (flow(r, 1.6, (400, 900, 600, 1300), 1.6), 0, .7), (sing(r, (208, 220), 1.6, "u", 1, .6), 0, .25)))
def nature_go_a(r): return blend((whoosh(r, .5, 450, 2300, .3), 0, 1), (grains(r, .5, 34, leaf, 1.3), 0, .8), (struck(r, "wood", 520, .06, .5), 0, .35))
def nature_hit_a(r): return blend((rip(r, .12, 2600, 1200, (160, 90)), 0, .7), (struck(r, "wood", 460, .1, .8), 0, .9), (grains(r, .4, 30, leaf, 1.8), .01, .7), (thump(r, 120, .14), 0, .6))


def nature_cast_b(r):
    roots = closer(r, 1.6, 9, lambda r: struck(r, "wood", r.uniform(130, 300), .1, .8), .7)
    return gather(blend(wood_creak(r, 1.6), (roots, 0, .7), (rub(r, 1.6, 90, 700, .5, 1), 0, .7)))


def nature_go_b(r): return blend((squeak(r, (120, 420), .22, .4), 0, .6), (struck(r, "wood", 240, .16, 1), 0, .9), (rub(r, .45, 120, 1100, .8, 1), .02, .9), (whoosh(r, .35, 200, 900, .3), 0, .5))
def nature_hit_b(r): return blend((struck(r, "wood", 170, .2, 1), 0, 1), (crackle(r, .3, 14, 400, 3500), 0, .8), (thump(r, 62, .3, .5), 0, .9), (grains(r, .4, 26, lambda r: thump(r, 200, .03, .3), 1.5), .03, .5))


def nature_cast_c(r):
    drops = closer(r, 1.6, 13, lambda r: struck(r, "hollow_wood", midi_hz(r.choice((57, 62, 64, 69))), .22, .15), .75)
    return gather(blend(drops, (bubbles(r, 1.6, 40, 250, 900, .04), 0, .7), (sing(r, (110, 123), 1.6, "u", 2, .1), 0, .3)))


def nature_go_c(r): return blend(*[(struck(r, "hollow_wood", midi_hz(m), .2, .3), i * .045, .8) for i, m in enumerate((57, 64, 69))], (bubbles(r, .4, 12, 300, 1100, .08), 0, .8), (flow(r, .4, (300, 900), 1.7, (1, .5, 0)), 0, .4))
def nature_hit_c(r): return blend((struck(r, "hollow_wood", 185, .3, .6), 0, 1), (bubbles(r, .4, 14, 200, 800, .12), 0, .8), (thump(r, 90, .2, .7), 0, .7))


# --- frost -----------------------------------------------------------------------

def ice_crack(r, f=900, seconds=.3):
    """The skin of a lake that gives: dry on top, deep below."""
    return blend((crackle(r, seconds, 9, 1400, 7000, 2.5), 0, .8), (struck(r, "stone", f, seconds * .5, .9), 0, .5), (tone((f * .5, f * .16), seconds, seconds * .8, (1, .6, .3)), 0, .7))


def frost_cast_a(r): return gather(blend(closer(r, 1.6, 9, lambda r: ice_crack(r, r.uniform(500, 1000), .3), .7), (flow(r, 1.6, (500, 1400), 1.8), 0, .3), (crackle(r, 1.6, 60, 2500, 8000, .6), 0, .4)))
def frost_go_a(r): return blend(ice_crack(r, 1100, .3), (whoosh(r, .42, 700, 3300, .3), 0, .4))
def frost_hit_a(r): return blend(ice_crack(r, 640, .5), (thump(r, 85, .25, .2), 0, .9), (shards(r, .4, 10, 1700, "stone"), .03, .5))


def frost_cast_b(r):
    return gather(blend(flow(r, 1.6, (1000, 2200, 1500, 3200), 1.35), (sing(r, (330, 349), 1.6, "ui", 1, 1.2), 0, .25), (rub(r, 1.6, 2500, 7000, .5, 1), 0, .45)), 1, .2)


def frost_go_b(r): return blend((flow(r, .45, (3200, 1200), 1.5, (1, .6, .1)), 0, 1), (rub(r, .3, 2000, 6500, .8, 1), 0, .5), (thump(r, 170, .1, .8), 0, .4))


def frost_hit_b(r):
    crust = grains(r, .42, 60, lambda r: synth.noise(samples(.014), r, 700, 4200) * decay(samples(.014), .014), 1.8, .8)
    return blend(crust, (thump(r, 110, .2, .9), 0, 1), (flow(r, .45, (2400, 1100), 1.5, (1, .4, 0)), 0, .5))


def frost_cast_c(r):
    drops = closer(r, 1.6, 16, lambda r: struck(r, "glass", midi_hz(r.choice((81, 84, 88, 93))), .35, .3), .7)
    return gather(blend(drops, (rubbed(r, midi_hz(76), 1.6), 0, .4), (flow(r, 1.6, (900, 1800), 1.5), 0, .25)))


def frost_go_c(r): return blend((struck(r, "glass", 1250, .3, .6), 0, .8), (struck(r, "glass", 1760, .22, .4), .03, .5), (whoosh(r, .4, 1300, 4800, .25), 0, .35))
def frost_hit_c(r): return blend((shards(r, .5, 34, 1500), 0, 1), (struck(r, "glass", 700, .25, 1), 0, .8), (thump(r, 130, .15, .2), 0, .7), (crackle(r, .3, 14, 2000, 8000), 0, .5))


# --- shadow ----------------------------------------------------------------------

def shadow_cast_a(r): return gather(blend(whisper(r, 1.6, 15), (whisper(r, 1.6, 9, .6), 0, .8), (flow(r, 1.6, (160, 260), 1.6), 0, .5), (sing(r, (87, 82), 1.6, "u", 2, .2), 0, .3)))
def shadow_go_a(r): return blend((flow(r, .6, (700, 1900, 900), 1.6, (1, .7, .2, 0)), 0, .8), (whisper(r, .5, 6), 0, .9), (sing(r, (165, 104), .5, "au", 1, .8, .01), 0, .45))
def shadow_hit_a(r): return room(blend((thump(r, 58, .4, .6), 0, 1), (faster(whisper(r, .7, 8), (1.4, .6)), .01, .7), (sing(r, (140, 78), .6, "ou", 2, .5, .01), 0, .5)), .6, .25)


def shadow_cast_b(r): return gather(blend(grains(r, 1.6, 34, lambda r: bubble(r, r.uniform(85, 260), r.uniform(.08, .2)), .8, 0), (flow(r, 1.6, (140, 400), 2), 0, .6), (rub(r, 1.6, 250, 1200, 2, .4), 0, .3)))
def shadow_go_b(r): return blend((faster(bubbles(r, .6, 16, 110, 420, .1), (.7, 1.5)), 0, 1), (flow(r, .55, (200, 700), 1.8, (.7, 1, .1)), 0, .6))
def shadow_hit_b(r): return blend((thump(r, 55, .35, .7), 0, 1), (faster(bubbles(r, .7, 24, 130, 600, .15), (1.6, .6)), 0, .9), (flow(r, .7, (900, 160), 1.8, (1, .6, 0)), 0, .6))


def slab(r, seconds):
    """A tombstone that slides."""
    return rub(r, seconds, 110, 1400, .8, 1) + rub(r, seconds, 1500, 4000, .8, 1) * .25


def shadow_cast_c(r): return gather(blend(slab(r, 1.6), (sing(r, (73, 73, 78), 1.6, "ou", 4, .1), 0, .7), (sing(r, (110, 110, 104), 1.6, "o", 2, .1), 0, .4)))
def shadow_go_c(r): return blend((sing(r, (117, 87), .55, "ao", 4, .3, .01), 0, .9), (slab(r, .4), 0, .7), (thump(r, 90, .15), 0, .5))
def shadow_hit_c(r): return room(blend((struck(r, "stone", 118, .4, .7), 0, 1), (thump(r, 48, .4, .3), 0, .9), (sing(r, (78, 65), .6, "o", 4, .1, .01), .02, .55), (rub(r, .4, 300, 2400, .8, 1), .06, .3)), .7, .3)


# --- the Veil ---------------------------------------------------------------------

def arcane_cast_a(r):
    n = samples(1.6)
    shake = 0.5 + 0.5 * np.sin(2 * np.pi * np.cumsum(np.geomspace(9, 34, n)) / synth.SR)
    return gather(blend(synth.noise(n, r, 300, 2400) * shake, (squeak(r, (130, 230), 1.6, .15, .7), 0, .3), (closer(r, 1.6, 8, lambda r: rip(r, .05, 2500, 4500)), 0, .4)))


def arcane_go_a(r): return blend((cloth(r, .16, 500, 4200), 0, .7), (flow(r, .06, (1800, 1200), 2.5), .1, 1), (thump(r, 170, .1, .4), .1, .6), (flow(r, .28, (900, 350), 1.8, (1, .3, 0)), .11, .6))
def arcane_hit_a(r): return blend((rip(r, .42, 1300, 4300, (60, 240)), 0, 1), (thump(r, 110, .16), 0, .7), (flow(r, .5, (300, 1200), 1.8, (.3, 1, 0)), .02, .5))


def arcane_cast_b(r):
    a = midi_hz(57)
    return gather(blend(sing(r, (a, a), 1.6, "o", 1, .1), *[(throat(r, (f, f * bend), 1.6, (700, 900), (1700, 2300), .25, .08, 16, .01, .4), 0, .7) for f, bend in ((a, 1.0), (a * 1.5, 1.06), (a * 2, .94))]))


def arcane_go_b(r): return fit(blend((faster(synth.lute(330, .1, r), (.6, 1.9)), 0, 1), (faster(synth.dulcimer(495, .1, r), (1.9, .6)), .01, .6), (whoosh(r, .35, 500, 2600, .4), 0, .5)), .5, .16)
def arcane_hit_b(r): return fit(blend((faster(synth.dulcimer(220, .7, r), (1.8, .7)), .01, 1), (faster(synth.dulcimer(311, .7, r), (1, .6)), .01, .7), (struck(r, "wood", 380, .08, 1), 0, .8), (rip(r, .15, 3000, 1500), 0, .4)), .65, .25)


def reversed_bell(r, f, seconds, material="bronze"):
    return backwards(struck(r, material, f, seconds, .2))


def arcane_cast_c(r):
    tolls = [(reversed_bell(r, f, s), at, v) for f, s, at, v in ((311, .6, 0, .6), (466, .55, .3, .7), (330, .55, .65, .8), (494, .5, 1.05, 1))]
    return gather(blend(blend(*tolls), (rubbed(r, 622, 1.6, "bronze"), 0, .3), (flow(r, 1.6, (400, 1500), 1.6), 0, .25)), .9, .3)


def arcane_go_c(r): return blend((reversed_bell(r, 520, .2), 0, 1), (struck(r, "bronze", 740, .25, .3), .19, .6), (flow(r, .4, (500, 2200, 700), 1.7, (.4, 1, 0)), 0, .5))
def arcane_hit_c(r): return blend((struck(r, "bronze", 349, .5, 1), 0, 1), (struck(r, "bronze", 370, .5, .8), 0, .8), (shards(r, .35, 12, 1300, "ceramic"), 0, .6), (thump(r, 100, .2), 0, .6))


# --- a spell that goes wrong ---------------------------------------------------------

def cast_fail_a(r): return blend((flow(r, .3, (1500, 450), 1.7, (1, .4, 0)), 0, 1), (crackle(r, .35, 9, 2000, 6500), .05, .4), (flow(r, .35, (3500, 4500), 1.3, (0, .5, 0)), .07, .3))
def cast_fail_b(r): return blend((struck(r, "bone", 780, .06, 1), .07, 1), (rub(r, .1, 1800, 6000, 1, 1), 0, .6), (rub(r, .22, 900, 3500, .8, 1), .1, .4), (thump(r, 220, .06), .07, .4))
def cast_fail_c(r): return blend((fit(faster(synth.lute(196, .5, r), (1, .55)), .42, .2), 0, 1), (struck(r, "wood", 210, .08, .3), 0, .4))


def cast_interrupt_a(r): return blend((fit(struck(r, "glass", 1150, .5, .5), .13, .03), 0, 1), (rubbed(r, 880, .13), 0, .4), (thump(r, 180, .16, .8), .11, .9), (rub(r, .3, 200, 900, .8, .3), .12, .4))
def cast_interrupt_b(r): return blend((sing(r, (196, 233), .16, "a", 2, .2, .006, .01), 0, .9), (struck(r, "wood", 230, .16, 1), .14, 1), (flow(r, .3, (900, 300), 1.6, (1, .4, 0)), .15, .4))
def cast_interrupt_c(r): return blend((grains(r, .18, 9, lambda r: flow(r, .03, (2400, 1800), 1.8), 1, 0), 0, .5), (thump(r, 95, .22, .4), .17, 1), (struck(r, "hollow_wood", 170, .15, .5), .17, .6), (rub(r, .25, 300, 1600, .8, .5), .18, .3))


# --- healing ---------------------------------------------------------------------------

def heal_a(r): return room(blend(sing(r, (D4, A4 * .75, A4 * .75), .8, "ua", 3, .2, .03), (sing(r, (A4, D5), .7, "ua", 2, .2, .05), .08, .6), (plucked(r, 62, .8), 0, .35)), .6, .2)
def heal_b(r): return blend((bubbles(r, .8, 24, 350, 1000, .05), 0, .9), *[(struck(r, "hollow_wood", midi_hz(m), .4, .1), i * .13, .7) for i, m in enumerate((62, 66, 69, 74))])
def heal_c(r): return blend((flow(r, .8, (500, 1100, 600), 1.6, (.7, 1, .1)), 0, .6), *[(plucked(r, m, .8), i * .05, .6) for i, m in enumerate((62, 69, 74, 78))])


def heal_big_a(r):
    chord = [(sing(r, (f * .89, f, f), 1.3, "uoa", 3, .15, .04, .5), at, v) for f, at, v in ((D4 / 2, 0, .8), (A4 / 2, .04, .8), (D4, .1, .8), (FS4, .2, .6), (A4, .3, .5))]
    return room(blend(*chord, (synth.harp(D4 / 2, .6, r), 0, .5)), .9, .3)


def heal_big_b(r):
    wave = flow(r, 1.5, (350, 1000, 450), 2.2, (.3, 1, .5, .1))
    return blend((wave, 0, .6), (bubbles(r, 1.4, 60, 250, 900, .04), 0, .9), *[(struck(r, "hollow_wood", midi_hz(m), .5, .1), i * .12, .7) for i, m in enumerate((50, 57, 62, 66, 69, 74))])


def heal_big_c(r):
    strings = [(plucked(r, m, 1.2), i * .06, .7) for i, m in enumerate((50, 57, 62, 66, 69, 74, 78, 81))]
    return blend((flow(r, 1.4, (350, 1200, 500), 1.7, (.6, 1, .1)), 0, .5), *strings, (fit(synth.chime(D5, .2, r), 1, .6), .45, .35))


def heal_tick_a(r): return sing(r, (D4 * .94, D4), .32, "um", 2, .3, .02, .2)
def heal_tick_b(r): return blend((bubble(r, 420, .12), 0, 1), (bubble(r, 640, .08), .09, .5), (struck(r, "hollow_wood", 294, .2, .05), 0, .4))
def heal_tick_c(r): return blend((plucked(r, 62, .3), 0, 1), (flow(r, .25, (700, 1000), 1.5, (1, .3, 0)), 0, .35))


# --- good and bad effects ------------------------------------------------------------------

def buff_on_a(r): return blend((cloth(r, .45, 300, 2600), 0, .8), (sing(r, (147, 220, 220), .65, "ua", 3, .15, .03), .03, .8), (thump(r, 120, .15, .9), .36, .5))
def debuff_on_a(r): return blend((cloth(r, .3, 200, 1300), 0, .8), (thump(r, 60, .35, .8), .16, 1), (sing(r, (165, 104, 98), .6, "au", 3, .3, .02), .03, .7), (rub(r, .3, 150, 900, .8, .4), .25, .4))
def aura_off_a(r): return blend((cloth(r, .35, 300, 2200), 0, .9), (sing(r, (196, 165), .35, "au", 1, .7, .02, .2), 0, .35))


def bowed(r, f, seconds, attack=.05):
    x = synth.viol(f, seconds, r)
    return x[samples(.04):] * envelope(len(x) - samples(.04), attack, .1)


def buff_on_b(r): return blend(*[(bowed(r, midi_hz(m), s, .02), at, .7) for m, at, s in ((50, 0, .65), (57, .1, .55), (62, .2, .45), (66, .3, .35))], (synth.lute(midi_hz(50), .2, r), 0, .4))
def debuff_on_b(r): return blend(*[(bowed(r, midi_hz(m), s, .02), at, .7) for m, at, s in ((63, 0, .25), (57, .13, .25), (51, .26, .45), (50, .28, .42))], (thump(r, 70, .25), .26, .5))
def aura_off_b(r): return fit(blend(faster(bowed(r, midi_hz(62), .3, .01), (1, .75)), (synth.lute(midi_hz(57), .2, r), 0, .4)), .45, .3)


def buff_on_c(r): return room(blend(*[(struck(r, "stone", f, .22, .5), i * .11, .6 + .1 * i) for i, f in enumerate((330, 440, 590))], (struck(r, "bronze", 590, .5, .2), .22, .5), (rub(r, .35, 300, 1800, 1, 1), 0, .4)), .4, .2)
def debuff_on_c(r): return room(blend(*[(struck(r, "stone", f, .25, .6), i * .13, .7 + .15 * i) for i, f in enumerate((420, 260, 150))], (thump(r, 52, .35, .4), .26, .9), (rub(r, .4, 120, 1100, .8, 1), .2, .5)), .4, .2)
def aura_off_c(r): return blend((grains(r, .42, 70, lambda r: synth.noise(samples(.012), r, 900, 4200) * decay(samples(.012), .012), 1.4, .9), 0, 1), (struck(r, "stone", 380, .12, .2), 0, .4))


# --- shields ----------------------------------------------------------------------------------

def shield_on_a(r): return room(blend(*[(rubbed(r, f, .75 - at), at, .6) for f, at in ((D4, 0), (A4, .08), (D5, .16), (FS5, .24))], (struck(r, "glass", D5, .4, .3), .02, .5), (thump(r, 110, .2, .8), .24, .5)), .5, .2)
def shield_break_a(r): return blend((shards(r, .6, 40, 1300), 0, 1), (struck(r, "glass", 620, .3, 1), 0, .7), (thump(r, 120, .16, .2), 0, .8))
def shield_on_b(r): return blend(*[(struck(r, "iron", f, .3, .6), at, v) for f, at, v in ((310, 0, .7), (370, .11, .8), (247, .24, 1))], (rub(r, .3, 1000, 4500, 1, .8), 0, .4), (thump(r, 85, .25), .24, .8), (rubbed(r, 185, .5, "iron"), .25, .4))
def shield_break_b(r): return blend((struck(r, "iron", 247, .4, 1), 0, .9), (squeak(r, (520, 260), .25, .5), .02, .5), (shards(r, .5, 14, 900, "iron"), .06, .7), (shards(r, .4, 16, 1800), .02, .5), (thump(r, 75, .25, .2), 0, .9))
def shield_on_c(r): return fit(blend((reversed_bell(r, 220, .3), 0, .6), (struck(r, "bronze", 220, 1.0, .2), .28, 1), (sing(r, (110, 147, 147), .8, "uo", 4, .1, .03), .02, .6)), 1.05, .4)
def shield_break_c(r): return blend((struck(r, "bronze", 233, .5, 1), 0, 1), (struck(r, "bronze", 251, .4, 1), 0, .8), (shards(r, .5, 16, 750, "ceramic"), .02, .8), (sing(r, (147, 98), .4, "ou", 3, .4, .01), 0, .4))


# --- damage that comes again and again: very little of it -------------------------------------------

def dot_bleed_a(r): return blend((bubble(r, 210, .14), 0, 1), (rub(r, .12, 300, 1400, 1, .4), .02, .35), (thump(r, 120, .08, .9), 0, .4))
def dot_bleed_b(r): return room(blend((bubble(r, 560, .06), 0, .9), (struck(r, "stone", 520, .04, .3), 0, .5), (bubble(r, 420, .07), .11, .6)), .25, .2)
def dot_bleed_c(r): return blend((thump(r, 68, .14, .8), 0, 1), (synth.noise(samples(.1), r, 350, 1500) * envelope(samples(.1), .02, .07), .05, .4), (bubble(r, 300, .08), .1, .4))
def dot_poison_a(r): return blend((bubble(r, 340, .11), 0, 1), (bubble(r, 520, .08), .09, .8), (bubble(r, 430, .07), .17, .5), (hiss(r, .3, 2200, 6000, .4), 0, .25))
def dot_poison_b(r): return blend((synth.noise(samples(.3), r, 1500, 5000) * decay(samples(.3), .3), 0, .8), (crackle(r, .28, 16, 1200, 5000), 0, .6), (thump(r, 200, .06, .9), 0, .3))
def dot_poison_c(r): return blend((backwards(bubble(r, 260, .12)), 0, .9), (throat(r, (120, 85), .2, (450, 330), (1000, 800), .8, .6), .06, .7), (bubble(r, 240, .09), .18, .5))
def dot_burn_a(r): return blend((crackle(r, .25, 5, 900, 5000, 1.3), 0, 1), (struck(r, "wood", 620, .035, .9), 0, .5), (flame(r, .28, 200, 900), 0, .2))
def dot_burn_b(r): return blend((crackle(r, .3, 34, 1700, 6500, 1.2), 0, .8), (hiss(r, .28, 2500, 6500), 0, .4), (bubble(r, 500, .05), .03, .5))
def dot_burn_c(r): return blend((flow(r, .3, (300, 800, 400), 2, (.8, 1, 0)), 0, 1), (thump(r, 140, .09, .9), 0, .4))


# --- what does not let you act ---------------------------------------------------------------------

def stun_a(r): return fit(blend((struck(r, "bronze", 392, 1.2, .9), 0, 1), (struck(r, "bronze", 403, 1.2, .3), 0, .7), (thump(r, 90, .2, .2), 0, .9), (flow(r, .9, (500, 380), 1.4), .05, .15)), .95, .4)


def stun_b(r):
    pan = struck(r, "iron", 520, .8, .9)
    wobble = 1 + .5 * np.sin(2 * np.pi * np.cumsum(np.linspace(16, 5, len(pan))) / synth.SR)
    return blend((pan * wobble, 0, 1), (struck(r, "bone", 420, .08, .8), 0, .7), (thump(r, 130, .15, .3), 0, .7))


def stun_c(r): return blend((thump(r, 70, .3, .3), 0, 1), (struck(r, "bone", 260, .1, .5), 0, .6), (shape(rubbed(r, 1250, .85, "bronze"), 1, .5, .2, .05), .06, .22), (heart(r, 60, .15), .4, .6), (flow(r, .8, (260, 180), 1.5), .05, .4))
def root_a(r): return blend((wood_creak(r, .7), 0, .9), (closer(r, .65, 6, lambda r: struck(r, "wood", r.uniform(180, 330), .09, .8), .8), 0, .8), (rub(r, .6, 120, 1000, 1, 1), 0, .6))
def root_b(r): return blend((rub(r, .25, 500, 3200, .5, .9), 0, .7), (squeak(r, (190, 420), .4, .25), .18, .8), (thump(r, 120, .15, .6), .22, .8), (squeak(r, (260, 330), .2, .4), .45, .4))
def root_c(r): return blend((thump(r, 75, .22, .8), 0, .9), (faster(bubbles(r, .6, 18, 150, 480, .15), (1.5, .7)), .02, .9), (backwards(bubble(r, 200, .25)), .3, .8), (rub(r, .5, 180, 900, 1, .4), .1, .5))
def slow_a(r): return blend((faster(grains(r, .7, 14, lambda r: bubble(r, 330, .16), 1, .2), (1.6, .7)), 0, 1), (flow(r, .65, (700, 170), 1.7, (1, .8, .1)), 0, .6), (thump(r, 75, .2, .9), 0, .4))
def slow_b(r): return fit(blend(*[(fit(synth.frame_drum(r), .25), at, v) for at, v in ((0, 1), (.09, .85), (.23, .7), (.45, .55))], (faster(synth.lute(147, .2, r), (1, .5)), 0, .6)), .85, .3)
def slow_c(r): return blend((rub(r, .62, 150, 1500, 1.5, .8), 0, 1), (squeak(r, (130, 85), .5), .05, .4), (thump(r, 65, .2, .7), 0, .6))


def silence_a(r):
    n = samples(.6)
    voice = sing(r, (175, 165, 150), .6, "aam", 2, .2, .01, .2)
    shut = np.clip((np.arange(n) / n - .3) / .1, 0, 1)
    return blend((voice * (1 - shut) + filtered(voice, 60, 420) * shut, 0, 1), (thump(r, 170, .12, .9), .18, .8), (rub(r, .3, 250, 1200, 1, .4), .17, .4))


def silence_b(r):
    world = blend(sing(r, (220, 208), .5, "a", 4, .2, .01), (flow(r, .5, (1600, 300), 2), 0, .8), (chain(r, .5, 14, 1500), 0, .3))
    return blend((shape(faster(world, (1.3, .6)), 1, .6, .2, .02), 0, 1), (thump(r, 60, .2, .9), .44, .9))


def silence_c(r): return blend((hiss(r, .3, 1800, 5500), 0, .5), (bubble(r, 240, .1), .05, .5), (thump(r, 95, .2, .5), .27, 1), (struck(r, "hollow_wood", 230, .1, .5), .27, .6), (squeak(r, (220, 160), .2), .42, .35))


# --- fear, sleep, death and return ---------------------------------------------------------------------

def fear_a(r): return blend(*[(heart(r, 58, .12), at, v) for at, v in ((0, .7), (.31, .85), (.58, 1), (.81, 1))], (whisper(r, 1.05, 11), 0, .6))


def fear_b(r):
    n = samples(1.0)
    cry = sing(r, (392, 523, 440, 277), 1.0, "uao", 2, .5, .03) + sing(r, (415, 554, 466, 262), 1.0, "uao", 1, .5, .03)
    return room(blend(cry * (1 + .5 * np.sin(2 * np.pi * 8 * np.arange(n) / synth.SR)), (flow(r, 1, (300, 700, 220), 1.6), 0, .5), (thump(r, 60, .3), 0, .4)), .7, .3)


def fear_c(r):
    teeth = np.zeros(samples(1.0))
    at = 0.0
    while at < .95:
        synth.add_at(teeth, struck(r, "bone", r.uniform(900, 1300), .03, .6), samples(at), r.uniform(.4, 1))
        at += r.uniform(.045, .07) if r.random() < .85 else .16
    breath = flow(r, 1.0, (700, 1300, 600, 1100, 500), 1.5, (.2, 1, .2, 1, .1)) * (1 + .6 * np.sin(2 * np.pi * 13 * np.arange(samples(1.0)) / synth.SR))
    return blend((teeth, 0, .8), (breath, 0, .7), (thump(r, 65, .25, .8), 0, .4))


def sleep_a(r): return fit(blend(*[(synth.harp(midi_hz(m), .5, r), at, v) for m, at, v in ((69, 0, 1), (66, .24, .8), (62, .5, .7))], (flow(r, 1.2, (500, 300), 1.5, (.3, 1, .1)), .1, .12)), 1.4, .6)
def sleep_b(r): return room(blend(*[(sing(r, midi_hz(m), s, "um", 2, .25, .05, .2), at, v) for m, at, s, v in ((57, 0, .35, 1), (59, .28, .3, .85), (54, .52, .6, .8))]), .6, .2)
def sleep_c(r): return fit(blend(*[(synth.chime(midi_hz(m), .2, r), at, v) for m, at, v in ((74, 0, .8), (71, .27, .7), (67, .56, .6))], (flow(r, .55, (400, 1000), 1.6, (.2, 1, .2)), 0, .4), (flow(r, .75, (800, 300), 1.6, (.6, 1, 0)), .58, .6)), 1.4, .5)


def gasp(r, seconds=.5):
    """The first air after a long time."""
    return blend(flow(r, seconds, (700, 1900), 1.5, (.2, .8, 1, .1)), (throat(r, (240, 330), seconds * .8, (600, 800), (1300, 1700), .5, 1, 10), 0, .35))


def resurrect_a(r): return blend((heart(r, 55, .18), 0, .9), (heart(r, 58, .17), .55, 1), (gasp(r, .55), .95, .9), (rubbed(r, D5, 1.0), .8, .25), (flow(r, 1.0, (200, 500), 1.6, (.5, 1, .1)), 0, .3), (sing(r, D4, .7, "a", 2, .3), 1.15, .35))
def resurrect_b(r): return room(blend(*[(sing(r, (f * .5, f, f), 1.6 - at, "uoa", 3, .15, .05, .5), at, v) for f, at, v in ((D4, 0, .9), (A4, .2, .7), (D5, .4, .5), (FS5, .6, .35))], (gasp(r, .45), .1, .5), (struck(r, "bronze", D5, 1, .3), 1.0, .4)), 1.0, .25)
def resurrect_c(r): return blend((rub(r, .8, 130, 1300, 2, 1), 0, .8), (thump(r, 90, .2), .3, .6), (thump(r, 80, .25), .72, .9), (grains(r, .6, 40, lambda r: thump(r, 220, .03, .3), 1.5), .75, .5), (gasp(r, .5), .9, .9), (fit(synth.bell(293, .3, r, 2), 1.0, .6), 1.05, .4))


def own_death_a(r): return fit(blend((synth.bell(midi_hz(45), .5, r, 4), 0, 1), (thump(r, 60, .4, .6), 0, .6), (flow(r, 1.4, (900, 350), 1.6, (.2, 1, .3, 0)), .35, .45), (throat(r, (120, 80), .9, (550, 400), (1100, 850), .5, 1, 14), .35, .3)), 3.0, 1.4)
def own_death_b(r): return room(blend((thump(r, 60, .35, .4), 0, 1), (cloth(r, .4, 200, 1800), 0, .5), (chain(r, .35, 9, 1100, 1.4), .02, .35), (struck(r, "blade", 420, .8, .8), .42, .6), (struck(r, "blade", 440, .4, .7), .67, .4), (struck(r, "blade", 430, .25, .6), .8, .28), (flow(r, 2.0, (260, 520, 220), 1.6, (.2, 1, .6, 0)), .6, .5)), .9, .2)
def own_death_c(r): return blend((heart(r, 56, .17), 0, 1), (heart(r, 54, .19), .5, .85), (heart(r, 50, .22), 1.15, .65), (thump(r, 45, .4, .9), 2.05, .5), (sing(r, (110, 110, 98), 2.3, "ou", 4, .15, .3, .9), .1, .45), (sing(r, (165, 156, 147), 2.1, "ou", 2, .2, .4, .9), .2, .3))


def spirit_release_a(r): return room(blend((flow(r, 1.6, (350, 900, 2200), 1.5, (.6, 1, .6, 0)), 0, .7), (sing(r, (147, 196, 330, 440), 1.6, "oui", 2, .8, .05, .7), 0, .7), (thump(r, 70, .25, .8), 0, .5)), .9, .3)
def spirit_release_b(r): return blend((rip(r, .8, 700, 2600, (18, 90)), 0, .9), (thump(r, 80, .2, .7), 0, .5), (flow(r, 1.4, (300, 800, 420, 900), 1.7, (.1, 1, .7, 0)), .45, .8), (cloth(r, .9, 300, 1800, 3), .7, .3))
def spirit_release_c(r): return blend((reversed_bell(r, 220, 1.0), 0, 1), (reversed_bell(r, 330, .8), .2, .6), (whisper(r, 1.6, 12, .8), .1, .5), (sing(r, (220, 233), .9, "ou", 3, .4, .02, .6), .95, .6))


# Freddy reads these: what makes each version different.
LABELS = {
    "physical_cast": ("Cuero y respiración", "Hoja que canta", "Tambores que aprietan"),
    "physical_go": ("Soplido y cuero", "Hoja al aire", "Golpe de tambor"),
    "holy_cast": ("Vidriera y coro", "Voz sola y vela", "Campanillas e incensario"),
    "holy_go": ("Vidrios que se encienden", "La voz sube", "Campanillas al vuelo"),
    "holy_hit": ("Campana y cristales", "Coro que sentencia", "Campanazo de torre"),
    "fire_cast": ("Hoguera de leña", "Fuelle de fragua", "Brea hirviendo"),
    "fire_go": ("Llamarada de leña", "Golpe de fuelle", "Brea lanzada"),
    "fire_hit": ("Tronco que estalla", "Yunque y chispas", "Olla rota que arde"),
    "nature_cast": ("Hojas y viento", "Raíces que crujen", "Savia y madera hueca"),
    "nature_go": ("Ráfaga de hojas", "Raíz que salta", "Semillas y savia"),
    "nature_hit": ("Latigazo de rama", "Tronco y tierra", "Madera mojada"),
    "frost_cast": ("Lago que se agrieta", "Aliento helado", "Carámbanos que tintinean"),
    "frost_go": ("Grieta que corre", "Soplo de ventisca", "Carámbano lanzado"),
    "frost_hit": ("Se parte el lago", "Nieve prensada", "Carámbano hecho añicos"),
    "shadow_cast": ("Susurros en corro", "Pozo que burbujea", "Losa y monjes muertos"),
    "shadow_go": ("Susurro que escapa", "Sale del pozo", "Voz de cripta"),
    "shadow_hit": ("Susurros hundidos", "Se traga y hunde", "Se cierra la tumba"),
    "arcane_cast": ("Tela que tiembla", "Voces que se desafinan", "Campanas al revés"),
    "arcane_go": ("Pliegue de tela", "Cuerdas que se tuercen", "Campana vuelta"),
    "arcane_hit": ("Tela que se rasga", "Cuerda que revienta", "Campana rajada"),
    "cast_fail": ("Vela que se apaga", "Pluma partida", "Cuerda floja"),
    "cast_interrupt": ("Cristal tapado", "Voz cortada", "Libro cerrado"),
    "heal": ("Voces que arropan", "Agua y madera", "Suspiro y arpa"),
    "heal_big": ("Coro que se abre", "Marea de agua", "Arpa entera"),
    "heal_tick": ("Voz bajita", "Gota redonda", "Una cuerda"),
    "buff_on": ("Capa y voces", "Cuerdas que suben", "Runas en piedra"),
    "debuff_on": ("Manto mojado", "Cuerdas que bajan", "Piedra a la espalda"),
    "aura_off": ("Capa que resbala", "Cuerda que decae", "Runa hecha arena"),
    "shield_on": ("Cúpula de vidriera", "Planchas de hierro", "Campana que te cubre"),
    "shield_break": ("Vidriera rota", "Hierro que cede", "Campana partida"),
    "dot_bleed": ("Gota espesa", "Goteo en piedra", "Latido mojado"),
    "dot_poison": ("Burbujas ácidas", "Quemazón que sisea", "Trago amargo"),
    "dot_burn": ("Brasa que salta", "Grasa que chisporrotea", "Lengüetazo de llama"),
    "stun": ("Campana en la cabeza", "Sartenazo que oscila", "Oídos que pitan"),
    "root": ("Raíces que trepan", "Soga que aprieta", "Barro que agarra"),
    "slow": ("Melaza", "Tambor que se frena", "Arrastrar un saco"),
    "silence": ("Mano en la boca", "El mundo se apaga", "Sello de lacre"),
    "fear": ("Corazón y susurros", "Lamento que tiembla", "Dientes que castañetean"),
    "sleep": ("Nana en arpa", "Nana tarareada", "Campanillas y bostezo"),
    "resurrect": ("Latidos y bocanada", "Coro que levanta", "Sales de la tierra"),
    "own_death": ("Campana y último aliento", "Cae la espada", "Corazón que se para"),
    "spirit_release": ("Aliento que sube", "Te despegas como tela", "Campanas del otro lado"),
}
VERSIONS = {name: {letter: (label, globals()["%s_%s" % (name, letter.lower())]) for letter, label in zip("ABC", labels)} for name, labels in LABELS.items()}
