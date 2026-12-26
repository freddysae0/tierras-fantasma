"""Versions of the family jefes: bosses, warnings and the eight dungeons.

A warning has to be understood during a fight, so the three ideas for `danger`
rise and hurry, with notes between 400 and 2500 Hz, where blows leave room;
`danger_safe` does the opposite: it falls, it is in tune and it rests. Each
dungeon has its own materials: wet hull, cobalt and wind, parchment and ink,
flesh and tide, bone and fiddle, cogs, silver and prayer, thread and names.
"""
import numpy as np

import synth
from candidates.kit import *

THEME = (62, 69, 67, 65, 67, 69)  # the theme of the Veil


# --- tools -------------------------------------------------------------------------

def lay(*parts):
    """Layers, (sound, second, volume): each one is brought to 1 before mixing it."""
    parts = [p if isinstance(p, tuple) else (p, 0, 1) for p in parts]
    return mix(*[(x / (np.abs(x).max() + 1e-9), at, volume) for x, at, volume in parts])


def line(points, n):
    return np.interp(np.linspace(0, 1, n), np.linspace(0, 1, len(points)), points)


def gain(x, *points):
    return x * line(points, len(x))


def air(r, seconds, hz, loud=(0, 1, 0), wide=1.5):
    """Air that moves: noise around a frequency that goes through the points of hz."""
    n = samples(seconds)
    steps = max(6, int(seconds * 18))
    hop = n // steps + 1
    window = np.sin(np.pi * (np.arange(2 * hop) + .5) / (2 * hop))
    x = np.zeros(n + 4 * hop)
    for i in range(steps + 1):
        f = np.exp(np.interp(i / steps, np.linspace(0, 1, len(hz)), np.log(hz)))
        synth.add_at(x, synth.noise(2 * hop, r, f / wide, f * wide) * window, i * hop)
    return gain(x[hop:hop + n], *loud) * envelope(n, .003, .04)


def glide(r, seconds, hz, partials=(1, .5, .3, .2, .1), wobble=.008, breath=.05):
    """A held voice, horn or whale that slides through several notes."""
    n = samples(seconds)
    f = np.exp(line(np.log(hz), n)) * (1 + wobble * line(r.standard_normal(max(4, int(seconds * 7))), n))
    phase = 2 * np.pi * np.cumsum(f) / synth.SR
    x = sum(p * np.sin((i + 1) * phase + r.random() * 6) for i, p in enumerate(partials))
    return x + synth.noise(n, r, min(hz) * 1.5, max(hz) * 6) * breath


def groan(r, seconds, hz, uneven=.25, dark=1800):
    """Big timbers or iron under load: it sticks and slips, slowly."""
    n = samples(seconds)
    f = line(hz, n) * np.clip(1 + uneven * line(r.standard_normal(max(5, int(seconds * 12))), n), .3, 2)
    phase = np.cumsum(f) / synth.SR
    x = ((phase % 1) ** 5 - .16) * (.5 + .5 * np.abs(line(r.standard_normal(max(5, int(seconds * 16))), n)))
    shape = lambda f: synth.band(110, dark)(f) * synth.peak(270, 70, 3)(f) * synth.peak(640, 120, 2.5)(f) * synth.peak(1350, 200, 2)(f)
    return synth.spectrum_filter(synth.padded(x, 2000), shape)[:n] * envelope(n, .02, seconds * .3)


def tear(r, seconds, hz, loud=(.3, 1, .6), threads=170):
    """Cloth, parchment or the world: fibres that give way one after another."""
    x = air(r, seconds, hz, loud, 2.2)
    return x * line(np.abs(r.standard_normal(max(6, int(seconds * threads)))) ** 2.2, len(x))


def ratchet(r, seconds, speeds, piece):
    """Pieces one after another; speeds, how many per second. piece(r, how far it is)."""
    x, at = np.zeros(samples(seconds + .25)), 0.0
    while at < seconds:
        far = at / seconds
        synth.add_at(x, piece(r, far), samples(at), r.uniform(.75, 1))
        at += r.uniform(.94, 1.06) / np.interp(far, np.linspace(0, 1, len(speeds)), speeds)
    return x


def cracked(r, f, seconds):
    """A bell with a crack: two notes that fight, and an edge that buzzes."""
    n = samples(seconds)
    x = mix(struck(r, "bronze", f, seconds, .9), (struck(r, "iron", f * 1.07, seconds * .7, .8), 0, .7))
    buzz = synth.noise(n, r, f * 2, f * 7) * ((np.arange(n) * 87 / synth.SR) % 1) ** 4 * decay(n, seconds * .5)
    return x + buzz * .5


def murmur(r, seconds, f, syllables, breath=.3, rough=.2):
    """Somebody who speaks without words: the mouth moves, nothing is understood."""
    first, second = r.uniform(330, 800, syllables * 2), r.uniform(900, 2100, syllables * 2)
    x = throat(r, f * r.uniform(.88, 1.12, syllables + 2), seconds, first, second, rough, breath, 24, .02)
    beat = np.abs(np.sin(np.pi * syllables * np.arange(len(x)) / len(x) + r.random())) ** .8
    return x * (.15 + .85 * beat)


def theme(r, instrument, at, last=1.0, up=0, count=6):
    """The theme of the Veil, or its first notes: at, when each one starts."""
    parts = []
    for i, m in enumerate(THEME[:count]):
        long = last if i == count - 1 else at[i + 1] - at[i]
        parts.append((instrument(midi_hz(m + up), long, r), at[i], .75 + .25 * (i in (1, count - 1))))
    return mix(*parts)


def chord(r, instrument, midis, seconds):
    return mix(*[(instrument(midi_hz(m), seconds, r), r.uniform(0, .015), 1) for m in midis])


def debris(r, seconds, count, low=180, high=900, bunch=1.4):
    return grains(r, seconds, count, lambda r: struck(r, "stone", r.uniform(low, high), r.uniform(.05, .14), .7), bunch)


def dust(r, seconds, low=300, high=2500):
    n = samples(seconds)
    return synth.noise(n, r, low, high) * decay(n, seconds * .9)


def drops(r, seconds, count, f=900):
    return grains(r, seconds, count, lambda r: bubble(r, f * r.uniform(.6, 1.6), .06), 1, .4)


def cog(r, f=170, seconds=.3):
    """A tooth as big as a door that falls into its place."""
    return lay((struck(r, "iron", f, seconds, .8), 0, .8), (thump(r, 70, .16, .3), 0, .9), (struck(r, "wood", f * 2.6, .08, .9), 0, .5))


def tooth(r, f=1500, seconds=.05):
    return struck(r, "iron", f * r.uniform(.96, 1.04), seconds, .8)


def bow(r, midis, each, shift=0.0, grit=.25):
    """Rebec: gut strings, a short bow and dirt."""
    parts = []
    for i, m in enumerate(midis):
        f = midi_hz(m + shift)
        x = synth.hurdy(f, each * .92, r)
        scrape = rub(r, each * .9, f * 3, f * 9, 1, .7)
        parts += [(x / np.abs(x).max(), i * each, 1), (scrape / np.abs(scrape).max(), i * each, grit)]
    return mix(*parts)


# --- bosses ------------------------------------------------------------------------

def boss_start_a(r):
    return room(lay((chord(r, synth.horn, (38, 45, 50), .7), 0, .7), (chord(r, synth.horn, (39, 46, 51), 1.4), .8, 1), (synth.war_drum(r), 0, 1),
                    (synth.war_drum(r), .55, .7), (synth.war_drum(r), .8, 1), (dust(r, .5), .8, .15)), 1.2, .25)


def boss_start_b(r):
    chains = ratchet(r, .9, (16, 6), lambda r, u: struck(r, "iron", r.uniform(500, 1100), .12, .8))
    return room(lay((throat(r, (48, 70, 82, 50), 1.9, (260, 520, 640, 300), (800, 1200, 1400, 700), 1, .7, 50), 0, 1), (chains, .1, .35),
                    (boom(r, .9, 48), 1.25, .9), (struck(r, "iron", 130, 1.2, .8), 1.25, .5)), 1, .25)


def boss_start_c(r):
    return room(lay((synth.bell(midi_hz(43), .5, r, 2.4), 0, .9), (chord(r, synth.choir, (50, 57, 58), 1.5), .25, .8), (synth.war_drum(r), 0, .7),
                    (synth.war_drum(r), 1.1, .5), (synth.war_drum(r), 1.35, .8)), 1.6, .3)


def boss_phase_a(r):
    slide = push(glide(r, .95, (110, 116, 175), (1, .8, .7, .5, .4, .3, .2), .004), 1.6) * envelope(samples(.95), .03, .25)
    return room(lay((slide, 0, .9), (synth.war_drum(r), 0, 1), (synth.war_drum(r), .2, .8), (synth.war_drum(r), .7, 1)), .8, .2)


def boss_phase_b(r):
    return room(lay((struck(r, "iron", 260, .9, 1), 0, .8), (crackle(r, .5, 22, 500, 5000), 0, .7), (thump(r, 60, .4), 0, .9), (debris(r, .7, 14), .1, .5),
                    (chord(r, synth.choir, (57, 58, 64), .6), .12, .6)), .9, .2)


def boss_phase_c(r):
    beats = [(thump(r, 65, .22, .2), t, v) for t, v in ((0, .7), (.3, .75), (.53, .8), (.7, .9), (.82, 1), (.91, 1))]
    return room(lay(*beats, (gain(chord(r, synth.shawm, (62, 63), .85), .1, .4, 1, .8), .1, .55), (air(r, 1, (300, 700, 2400), (.05, .3, 1)), 0, .4)), .6, .2)


def boss_death_a(r):
    fall = lay((boom(r, 1.6, 42), 0, 1), (debris(r, 2, 60, 120, 700), .05, .7), (boom(r, .9, 55, 600), .55, .6))
    return room(lay((fall, 0, 1), (chord(r, synth.choir, (50, 57, 62, 66), 1.8), 1.0, .75), (synth.bell(midi_hz(62), .3, r, 2.4), 1.05, .5)), 1.6, .25)


def boss_death_b(r):
    song = theme(r, synth.horn, (0, .3, .75, .92, 1.09, 1.26), 1.5)
    return room(lay((thump(r, 48, .7, .3), 0, 1), (struck(r, "iron", 150, .8, .7), 0, .4), (dust(r, .8), .02, .4), (song, .6, .8),
                    (chord(r, synth.choir, (50, 57, 66), 1.4), 1.86, .5), (synth.war_drum(r), 1.86, .6)), 1.4, .25)


def boss_death_c(r):
    last = throat(r, (120, 105, 70, 40), 1.4, (600, 520, 400, 260), (1300, 1100, 900, 600), .8, .9, 36)
    return room(lay((last, 0, 1), (air(r, 1.5, (400, 900, 3000), (0, .7, 0)), 1, .3), (theme(r, synth.harp, (0, .22, .5, .66, .82, 1.0), .5, 12), 1.15, .7),
                    (thump(r, 55, .4, .6), 1.05, .7)), 1.8, .3)


def boss_enrage_a(r):
    roll = ratchet(r, 1.2, (6, 9, 22), lambda r, u: _drum(r, 75 + 30 * u) * (.5 + .5 * u))
    return room(lay((roll, 0, .9), (boom(r, .5, 60), 1.22, 1), (gain(chord(r, synth.horn, (45, 51), 1.4), .3, .6, 1), 0, .6)), .7, .2)


def _drum(r, f):
    return thump(r, f, .2, .2)


def boss_enrage_b(r):
    scream = push(glide(r, 1.3, (420, 690, 740, 730), (.6, 1, .8, .7, .5, .3), .02, .2), 2) * envelope(samples(1.3), .03, .2)
    low = push(glide(r, 1.3, (105, 110, 117), (1, .8, .6, .5), .01), 1.8)
    return room(lay((scream, 0, .6), (low, 0, .7), (struck(r, "iron", 330, 1.1, 1), 0, .8), (struck(r, "iron", 240, .6, 1), .85, .7)), .8, .22)


def boss_enrage_c(r):
    roar = throat(r, (70, 120, 150, 135, 80), 1.45, (400, 800, 950, 850, 400), (1100, 1700, 2000, 1800, 1000), 1, .8, 50, .06)
    return room(lay((push(roar, 2.2), 0, 1), (boom(r, .8, 50), .02, .6), (crackle(r, 1.3, 40, 400, 4000, 1), .1, .4)), .9, .2)


def boss_reset_a(r):
    steps = [(filtered(lay((thump(r, 60, .3, .6), 0, 1), (struck(r, "stone", 170, .15, .4), 0, .4)), 50, 2600 / (1 + i)), i * .3, .95 / (1 + .55 * i)) for i in range(4)]
    return room(mix(*steps, (rub(r, 1.1, 250, 1100, 4, .4) * .12, 0, 1)), 1.2, .35)


def boss_reset_b(r):
    x = glide(r, 1.1, (175, 165, 110, 87), (1, .6, .35, .2, .1), .004) * envelope(samples(1.1), .04, .5)
    return room(lay((x, 0, .9), (synth.war_drum(r), 0, .5), (air(r, 1.2, (900, 500, 250), (.6, .4, 0)), 0, .4)), 1, .3)


def boss_reset_c(r):
    door = lay((thump(r, 70, .35, .4), 0, 1), (struck(r, "wood", 150, .3, .4), 0, .7), (struck(r, "iron", 480, .2, .5), .06, .3))
    return room(lay((air(r, .3, (1800, 500), (1, .4, 0)), 0, .5), (groan(r, .6, (90, 60)), .15, .4), (door, .75, 1)), .9, .3)


# --- warnings ----------------------------------------------------------------------

def danger_a(r):
    clack = lambda r, u: lay((struck(r, "wood", 520 * 2.1 ** u, .07, 1), 0, 1), (struck(r, "bone", 1100 * 2.1 ** u, .03, 1), 0, .6)) * (.55 + .45 * u)
    return lay((ratchet(r, .5, (15, 22, 38), clack), 0, 1), (glide(r, .56, (300, 420, 760), (1, .7, .5, .4, .2), .003) * envelope(samples(.56), .02, .08), 0, .4),
               (thump(r, 90, .15, .2), 0, .5))


def danger_b(r):
    def blast(low, high, seconds):
        x = glide(r, seconds, (low, high, high * 1.03), (.7, 1, .9, .7, .6, .4, .3), .003) + glide(r, seconds, (low * 1.06, high * 1.06), (.5, .8, .7, .5, .3), .003)
        return push(x, 1.8) * envelope(samples(seconds), .012, .05)
    return lay((blast(290, 440, .2), 0, .8), (blast(350, 620, .34), .24, 1), (thump(r, 85, .16, .2), 0, .6), (thump(r, 95, .16, .2), .24, .7))


def danger_c(r):
    strokes = [(cracked(r, f, .3 if i < 3 else .4), i * .13, v) for i, (f, v) in enumerate(((620, .7), (660, .8), (705, .9), (760, 1)))]
    return lay(*strokes, (thump(r, 95, .15, .2), 0, .5), (thump(r, 95, .15, .2), .39, .6))


def danger_hit_a(r):
    return lay((boom(r, .7, 46), 0, 1), (debris(r, .75, 34, 150, 900), .02, .7), (struck(r, "stone", 130, .3, 1), 0, .6))


def danger_hit_b(r):
    return room(lay((struck(r, "iron", 95, .7, 1), 0, .9), (push(thump(r, 52, .5, .2), 2.2), 0, 1), (synth.noise(samples(.05), r, 500, 7000) * decay(samples(.05), .05), 0, .7)), .4, .2)


def danger_hit_c(r):
    return lay((air(r, .75, (2600, 900, 200), (1, .5, .15, 0), 2), 0, .9), (push(tone((260, 45), .6, .45, (1, .6, .4)), 2), 0, 1), (crackle(r, .7, 40, 700, 6000), .04, .5))


def danger_safe_a(r):
    fall = notes(r, synth.harp, [(81, 0, .8), (78, .1, .8), (74, .2, 1), (62, .2, .7)], .3)
    return fit(lay((fall, 0, 1), (air(r, .8, (2200, 900), (.6, .3, 0)), 0, .12)), 1.3, .5)


def danger_safe_b(r):
    return room(lay((chord(r, synth.choir, (62, 69, 74), .45), 0, 1), (air(r, .7, (700, 1800, 900), (0, 1, 0)), 0, .15), (synth.lute(midi_hz(62), .4, r), 0, .4)), .8, .2)


def danger_safe_c(r):
    return fit(lay((struck(r, "bronze", 587, 1.2, 0), 0, 1), (struck(r, "glass", 880, .7, 0), .02, .25), (bubble(r, 700, .1), .13, .4), (bubble(r, 520, .12), .24, .4)), 1.1, .4)


# --- the ship without a crew: wet hull --------------------------------------------------

def ship_bell_a(r):
    ring = lambda v: fit(synth.bell(587 * r.uniform(.995, 1.005), .2, r, 1.5), 1.3, .5) * v
    return room(lay((mix((ring(1), 0, 1), (ring(1), .33, .8)), 0, 1), (drops(r, 1.4, 9, 800), .2, .18), (groan(r, 1, (70, 55)), .5, .12)), .6, .15)


def ship_bell_b(r):
    sunk = filtered(cracked(r, 330, 1.6), 100, 1300)
    return room(lay((sunk, 0, 1), (water(r, 1.4, 26, 200, 700, .1), .05, .4), (thump(r, 75, .3, .7), 0, .4)), 1, .3)


def ship_bell_c(r):
    chains = ratchet(r, .8, (13, 7), lambda r, u: struck(r, "iron", r.uniform(900, 1900), .09, .7))
    swings = [(struck(r, "bronze", 470, .9, .7), t, v) for t, v in ((0, 1), (.52, .55), (.95, .75))]
    return lay(*swings, (chains, .1, .25), (squeak(r, (340, 260), .45), .5, .2))


def _retch(r, f=95, seconds=.45):
    return throat(r, (f, f * 1.5, f * .8), seconds, (380, 760, 420), (950, 1350, 900), 1, .7, 34, .1)


def ship_vomit_a(r):
    return lay((_retch(r), 0, 1), (water(r, .75, 45, 220, 900, .5), .22, .9), (thump(r, 90, .2, .8), .4, .4))


def ship_vomit_b(r):
    jet = air(r, .8, (500, 1500, 700), (.4, 1, .8, 0), 2) * (.55 + .45 * line(r.random(40), samples(.8)))
    return lay((_retch(r, 70, .25), 0, .5), (jet, .1, .9), (water(r, .6, 40, 500, 2000, .4), .4, .7), (crackle(r, .5, 20, 1500, 6000, 1), .45, .2))


def ship_vomit_c(r):
    gulps = [(lay((bubble(r, f, .16), 0, 1), (_retch(r, 80, .16), 0, .8)), t, 1) for f, t in ((190, 0), (240, .17), (310, .32))]
    return lay(*gulps, (rub(r, .3, 200, 1500, 1, .8), .48, .8), (thump(r, 100, .2, .9), .5, 1), (water(r, .45, 22, 250, 800, .3), .52, .6))


def _squeal(r, f, seconds, rough=.3, ends=.7):
    return throat(r, (f * .8, f, f * 1.02, f * ends), seconds, (f * 1.1, f * 1.5, f * 1.1), (3000, 3700, 2800), rough, .15, 7, .025, .3)


def ship_rats_a(r):
    voices = [(_squeal(r, midi_hz(m), .85 - i * .12), i * .13, 1) for i, m in enumerate((82, 85, 89))]
    return room(lay(*voices, (rub(r, .5, 1200, 4500, 7, 1), 0, .12)), .7, .25)


def ship_rats_b(r):
    song = [(_squeal(r, midi_hz(m + v), .2, .15, .95), i * .24 + v * .003, .8) for v in (0, 7, 15) for i, m in enumerate((74, 77, 76, 73))]
    return room(lay(*song), 1.2, .3)


def ship_rats_c(r):
    bites = ratchet(r, .8, (24, 14, 30), lambda r, u: struck(r, "bone", r.uniform(1400, 2400), .03, .9))
    cries = [(_squeal(r, midi_hz(m), .16, .7, .5), t, 1) for m, t in ((79, 0), (86, .1), (91, .2), (80, .62), (86, .66), (92, .7))]
    return lay(*cries, (bites, .15, .5), (rub(r, 1, 700, 3000, 9, 1), 0, .2))


def ship_wheel_a(r):
    return room(lay((groan(r, 1.7, (110, 70, 48, 62)), 0, 1), (groan(r, 1.3, (170, 130, 190), .3, 2600), .3, .45), (thump(r, 48, .6, .5), 0, .6), (water(r, 1.2, 30, 200, 700, .5), .5, .3)), .9, .25)


def ship_wheel_b(r):
    spin = ratchet(r, 1.05, (9, 20, 24, 8), lambda r, u: struck(r, "wood", 310 + 60 * u, .09, .8))
    slam = lay((thump(r, 60, .45, .2), 0, 1), (struck(r, "wood", 120, .4, .9), 0, .8), (struck(r, "iron", 420, .3, .8), .01, .3))
    return room(lay((spin, 0, .7), (squeak(r, (420, 300), .8), .1, .3), (slam, 1.12, 1)), .6, .2)


def ship_wheel_c(r):
    ropes = lay((squeak(r, (230, 520), .8, .2), 0, 1), (squeak(r, (310, 610), .6, .2), .25, .7))
    cargo = lay((thump(r, 75, .3), 0, 1), (struck(r, "hollow_wood", 210, .3, .6), 0, .9))
    return room(lay((ropes, 0, .55), (air(r, 1.7, (250, 500, 1700, 400), (.2, .5, 1, 0), 2), .1, .9), (cargo, .9, .7), (cargo, 1.12, .5)), .5, .15)


# --- the seam that breathes: wind, timber and cobalt ------------------------------------------

def _whistle_air(r, seconds, hz):
    """Wind that finds a crack: almost a note."""
    n = samples(seconds)
    phase = 2 * np.pi * np.cumsum(np.exp(line(np.log(hz), n))) / synth.SR
    return np.sin(phase) * synth.noise(n, r, 1, 30) + np.sin(2 * phase + 1) * synth.noise(n, r, 1, 45) * .35


def mine_inhale_a(r):
    props = lay((groan(r, .7, (60, 95)), .5, 1), (groan(r, .6, (90, 140)), 1.3, .9))
    return room(lay((air(r, 2.1, (200, 420, 1000, 2600), (.35, .55, .8, 1, .1), 1.8), 0, 1), (props, 0, .35), (debris(r, 1.5, 14, 500, 1500, 1), .4, .2)), .8, .2)


def mine_inhale_b(r):
    # It fills up, it is louder and higher each time, and it holds its breath at once.
    x = throat(r, (40, 52, 74, 105), 2.4, (220, 340, 560, 900), (650, 900, 1500, 2300), .9, .25, 40, .05)[:samples(1.9)]
    gulp = lay((bubble(r, 140, .2), 0, 1), (struck(r, "stone", 170, .2, .6), 0, .6))
    return room(lay((gain(x, .25, .45, .7, 1) * envelope(len(x), .01, .05), 0, 1), (air(r, 1.9, (250, 600, 1700), (.2, .4, 1), 1.8), 0, .6), (gulp, 1.92, .5)), .8, .2)


def mine_inhale_c(r):
    flames = air(r, 2, (900, 600), (.4, .8, 1, .2), 2) * (.4 + .6 * np.abs(np.sin(np.pi * np.cumsum(line((8, 13, 24), samples(2))) / synth.SR)))
    return room(lay((_whistle_air(r, 2.1, (330, 400, 560, 880)) * envelope(samples(2.1), .1, .1), 0, .8), (flames, 0, .55), (crackle(r, 1.9, 24, 900, 5000, 1), 0, .3)), 1, .25)


def mine_exhale_a(r):
    return room(lay((air(r, 1.9, (2200, 1300, 600, 250), (.7, 1, .7, .4, 0), 2.2), 0, 1), (groan(r, 1, (130, 60)), .1, .4), (debris(r, 1.5, 34, 300, 1300, 1), .05, .45), (thump(r, 50, .5, .5), 0, .6)), .8, .2)


def mine_exhale_b(r):
    x = throat(r, (100, 88, 60, 36), 1.95, (900, 640, 400, 220), (2000, 1400, 850, 550), 1, .3, 44, .06)
    return room(lay((push(gain(x, 1, .9, .55, .2), 1.8), 0, 1), (air(r, 1.8, (1500, 700, 220), (1, .7, .3, 0), 2.2), 0, .6), (thump(r, 60, .5, .6), 0, .6)), 1.4, .25)


def mine_exhale_c(r):
    clang = ratchet(r, 1.3, (9, 5), lambda r, u: struck(r, "iron", r.uniform(450, 900), .16, .6) * (1 - .6 * u))
    return room(lay((_whistle_air(r, 1.9, (980, 760, 520, 300)) * envelope(samples(1.9), .02, .9), 0, .7), (clang, .05, .4),
                    (air(r, 1.6, (1500, 800, 300), (1, .7, .2, 0), 1.6), 0, .7)), 1, .25)


def mine_gas_a(r):
    pop = push(tone((420, 70), .45, .3, (1, .5, .3)), 2)
    return room(lay((pop, 0, 1), (air(r, .6, (1800, 500, 200), (1, .4, 0), 2), 0, .7), (thump(r, 60, .4, .4), 0, .6)), 1.1, .4)


def mine_gas_b(r):
    fuse = gain(hiss(r, .3, 2500, 7500), .5, .8, 1)
    return room(lay((fuse, 0, .3), (struck(r, "stone", 1500, .03, 1), .24, .4), (boom(r, .8, 50, 1500), .28, 1), (crackle(r, .7, 40, 600, 5000), .32, .5)), .7, .25)


def mine_gas_c(r):
    pops = [(filtered(lay((push(tone((300 - 45 * i, 70), .28, .2, (1, .6, .4)), 2), 0, 1), (dust(r, .2, 300, 4000), 0, .5)), 50, 6000 / (1 + i)), t, v)
            for i, (t, v) in enumerate(((0, .7), (.13, 1), (.3, .8), (.52, .55)))]
    return room(lay(*pops, (debris(r, .8, 16), .2, .3)), 1, .35)


def mine_queen_a(r):
    call = [(struck(r, "glass", midi_hz(m), .8, .5), t, 1) for m, t in ((75, 0), (81, .12), (80, .3))]
    return room(lay(*call, (glide(r, .8, (622, 880, 831), (.3, 1, .2, .5), .004) * envelope(samples(.8), .05, .3), 0, .3), (struck(r, "stone", 240, .15, .8), 0, .5)), .9, .3)


def mine_queen_b(r):
    voice = throat(r, (311, 466, 415, 311), .8, (700, 950, 800), (1700, 2300, 1800), .3, .2, 18, .02)
    ring = voice * (.45 + .55 * np.sin(2 * np.pi * 740 * np.arange(len(voice)) / synth.SR))
    return room(lay((ring, 0, 1), (struck(r, "iron", 622, .7, .5), 0, .4), (struck(r, "iron", 466, .6, .5), .4, .3)), .9, .28)


def mine_queen_c(r):
    hits = [(lay((struck(r, "iron", f, .4, .9), 0, 1), (struck(r, "glass", f * 2.8, .5, .6), 0, .5), (thump(r, 100, .12, .2), 0, .6)), t, v)
            for f, t, v in ((370, 0, .8), (370, .14, .8), (524, .3, 1))]
    return room(lay(*hits, (ratchet(r, .45, (22, 40), lambda r, u: struck(r, "ceramic", r.uniform(1300, 2300), .04, .7)), .42, .25)), .7, .25)


# --- the scriptorium under the sea: parchment, ink and quill --------------------------------------

def scribe_scrape_a(r):
    strokes = [(rub(r, s, 1300, 5200, 1, .7) + squeak(r, (1500, 2100), s, .15, .2) * .15, t, v) for t, s, v in ((0, .3, .9), (.34, .22, .8), (.58, .4, 1))]
    return lay(*strokes, (rub(r, .95, 250, 900, 3, .3), 0, .3))


def scribe_scrape_b(r):
    return room(lay((tear(r, .95, (700, 1100, 2600), (.5, .8, 1, 0), 90), 0, 1), (struck(r, "blade", 900, .5, .2), 0, .25), (groan(r, .8, (150, 230), .2, 2400), .05, .5)), .9, .25)


def scribe_scrape_c(r):
    nibble = ratchet(r, .8, (26, 34, 20), lambda r, u: rub(r, .035, 1700, 5000, 1, .9) / 2)
    crumbs = grains(r, .7, 30, lambda r: synth.noise(samples(.012), r, 1200, 4500) * decay(samples(.012), .012), .8)
    return lay((nibble, 0, 1), (crumbs, .3, .3), (thump(r, 140, .1, .7), 0, .35), (air(r, .3, (900, 2400), (.2, 1, 0)), .78, .5))


def scribe_ink_a(r):
    return lay((struck(r, "glass", 1250, .25, 1), 0, .7), (grains(r, .4, 16, lambda r: struck(r, "glass", r.uniform(1500, 3800), .06, .8)), .02, .35),
               (water(r, .6, 34, 220, 800, .5), .02, 1), (thump(r, 90, .18, .6), 0, .8))


def scribe_ink_b(r):
    gob = lay((bubble(r, 170, .2), 0, 1), (rub(r, .22, 180, 1100, 1, .8), .02, .8), (thump(r, 75, .25, .9), .02, 1))
    return lay((gob, 0, 1), (drops(r, .5, 8, 380), .24, .6))


def scribe_ink_c(r):
    return room(lay((struck(r, "ceramic", 420, .3, 1), 0, 1), (air(r, .5, (2500, 900, 400), (1, .5, 0), 2), 0, .8), (murmur(r, .5, 240, 5, .8, .1), .12, .4), (drops(r, .5, 10, 700), .2, .35)), .8, .3)


def _nib(r, seconds, low=700, high=3600):
    return rub(r, seconds, low, high, 1, .85)


def scribe_draw_a(r):
    strokes = [(_nib(r, s), t, v) for t, s, v in ((0, .42, 1), (.45, .16, .7), (.63, .34, 1))]
    return room(lay(*strokes, (glide(r, .95, (147, 220), (1, .5, .4, .2), .003) * envelope(samples(.95), .1, .3), 0, .3)), .7, .22)


def scribe_draw_b(r):
    flow = lay((air(r, .8, (500, 1000, 700), (.5, 1, 0)), 0, .4), (water(r, .75, 24, 300, 900, .1), 0, .5))
    tiles = [(lay((struck(r, "stone", f, .2, .4), 0, 1), (thump(r, 95, .15, .5), 0, .8)), t, v) for f, t, v in ((230, .35, .6), (260, .58, .8), (310, .8, 1))]
    return room(lay((flow, 0, .8), (_nib(r, .3), 0, .4), *tiles), .5, .18)


def scribe_draw_c(r):
    sheet = lay((air(r, .5, (500, 1600, 800), (.3, 1, 0)), 0, 1), (crackle(r, .4, 24, 900, 4500, 1), .05, .7))
    return room(lay((sheet, 0, .8), (thump(r, 85, .22, .7), .42, .8), (notes(r, synth.dulcimer, [(62, 0, 1), (69, .1, 1)], .15), .45, .6)), .7, .2)


# --- the belly of Jasconius: flesh, tide and song -----------------------------------------------

def whale_beat_a(r):
    lub = lay((push(thump(r, 46, .5, .7), 2.5), 0, 1), (rub(r, .3, 150, 800, 1, .4), 0, .3))
    return room(lay((lub, 0, 1), (push(thump(r, 58, .4, .7), 2.5), .36, .75)), 1, .25)


def whale_beat_b(r):
    blood = lay((air(r, .5, (250, 700, 300), (.2, 1, 0)), .08, 1), (air(r, .5, (250, 500, 220), (.2, 1, 0)), .55, .7))
    return room(lay((push(thump(r, 52, .35, .9), 2), 0, .9), (push(thump(r, 60, .3, .9), 2), .45, .6), (blood, 0, .9), (water(r, 1, 16, 180, 500, .1), .15, .4)), .7, .2)


def whale_beat_c(r):
    return room(lay((push(tone((150, 48), .5, .4, (1, .7, .5)), 2.4), 0, 1), (groan(r, .6, (120, 70), .3, 2200), .08, .5), (struck(r, "bone", 230, .3, .6), .02, .5),
                    (push(tone((130, 55), .4, .3, (1, .7, .5)), 2.4), .4, .7), (struck(r, "bone", 280, .25, .5), .42, .35)), 1.2, .3)


def whale_tide_a(r):
    return room(lay((air(r, 2.1, (180, 350, 800, 1100), (.4, .6, 1, .1), 2), 0, .8), (gain(water(r, 2, 110, 180, 900, .1), .25, .6, 1.4, 2), 0, .9), (groan(r, 1.5, (50, 75), .2, 900), .2, .3)), 1, .25)


def whale_tide_b(r):
    slap = lay((boom(r, .8, 55, 1200), 0, 1), (rub(r, .3, 200, 1500, 1, .6), 0, .5))
    return room(lay((air(r, .75, (300, 900), (.3, 1), 2), 0, .5), (slap, .7, 1), (water(r, 1.2, 60, 250, 1300, .6), .75, .8)), 1.3, .3)


def whale_tide_c(r):
    gulps = [(lay((bubble(r, f, .3), 0, 1), (throat(r, (60, 90, 55), .35, (260, 420, 240), (700, 900, 600), .8, .8, 26, .1), 0, .8)), t, v)
             for f, t, v in ((120, 0, .8), (150, .42, .9), (190, .8, 1), (240, 1.12, 1))]
    return room(lay(*gulps, (water(r, 1.6, 40, 200, 700, .4), .4, .5)), .9, .25)


WHALE = (1, .55, .35, .25, .14, .08)


def _whale(r, seconds, hz, partials=WHALE):
    x = glide(r, seconds, hz, partials, .006, .06)
    return x * envelope(len(x), min(.25, seconds / 5), seconds * .35)


def whale_song_a(r):
    return room(lay((_whale(r, 2.9, (98, 147, 220, 196, 110, 82)), 0, 1), (_whale(r, 2.3, (147, 220, 330, 294, 175)), .3, .3), (water(r, 2.8, 14, 180, 450, .05), .2, .15)), 2, .4)


def whale_song_b(r):
    answer = filtered(_whale(r, 1.6, (392, 440, 262, 220)), 150, 900)
    return room(lay((_whale(r, 1.5, (330, 440, 415, 262), (1, .3, .4, .1, .15)), 0, 1), (answer, 1.75, .45), (push(thump(r, 50, .5, .9)), 1.5, .35)), 2.4, .5)


def whale_song_c(r):
    # The theme of the Veil, but nobody sings it: it slides, and it is very tired.
    line_ = [midi_hz(m - 12) for m in (62, 62, 69, 69, 67, 65, 67, 69, 69, 62)]
    body = throat(r, line_, 3.3, (420, 640, 520, 400), (900, 1200, 1000, 800), .25, .25, 18, .008, .35)
    return room(lay((body, 0, 1), (_whale(r, 3.3, [f / 2 for f in line_]), 0, .7)), 2, .35)


def whale_barnacle_a(r):
    plates = ratchet(r, .5, (9, 16), lambda r, u: lay((struck(r, "ceramic", 420 - 170 * u, .14, .8), 0, 1), (struck(r, "stone", 260 - 90 * u, .1, .8), 0, .6)) * (.6 + .4 * u))
    return room(lay((plates, 0, .9), (thump(r, 75, .3, .3), .54, 1)), .7, .22)


def whale_barnacle_b(r):
    grind = rub(r, .5, 250, 1800, 1, 1)
    return room(lay((grind, 0, .7), (groan(r, .5, (80, 140), .3, 2200), 0, .5), (struck(r, "stone", 125, .45, .9), .46, 1), (push(thump(r, 60, .35, .2)), .46, 1), (debris(r, .4, 12, 700, 1800), .5, .3)), 1, .25)


def whale_barnacle_c(r):
    return lay((gain(water(r, .35, 26, 500, 1600, .8), .3, 1), 0, .8), (struck(r, "ceramic", 700, .12, 1), .3, .9), (bubble(r, 260, .14), .33, .8), (thump(r, 110, .15, .5), .3, .8), (dust(r, .4, 900, 3500), .34, .2))


# --- the dance of death: bone, boards and fair ------------------------------------------------

def dance_step_a(r):
    return lay((struck(r, "hollow_wood", 185, .28, .4), 0, 1), (struck(r, "bone", 950, .09, .9), 0, .7), (struck(r, "bone", 1200, .06, .9), .055, .4), (thump(r, 95, .14, .4), 0, .7))


def dance_step_b(r):
    feet = [(struck(r, "hollow_wood", r.uniform(150, 260), .16, .6), r.uniform(0, .05), r.uniform(.4, .8)) for _ in range(7)]
    return room(lay(*feet, (synth.jingle(r), .01, .4), (synth.jingle(r), .16, .25), (thump(r, 80, .2, .6), .01, .7)), .7, .25)


def dance_step_c(r):
    return lay((struck(r, "wood", 330, .12, 1), 0, 1), (thump(r, 120, .1, .3), 0, .6), *[(struck(r, "bone", 1700, .04, .8), .13 + i * .05, .5 + .08 * i) for i in range(4)])


def dance_rebec_a(r):
    return room(bow(r, (62, 65, 64) * 3, .19), .8, .2)


def dance_rebec_b(r):
    return room(lay((bow(r, (74, 75, 69) * 4, .135, 0, .15), 0, 1), (synth.hurdy(midi_hz(50), 1.6, r), 0, .5), (synth.hurdy(midi_hz(57), 1.6, r), 0, .4),
                    *[(synth.frame_drum(r), i * .405, .5) for i in range(4)]), .6, .18)


def dance_rebec_c(r):
    plucks = [(synth.lute(midi_hz(m) * r.uniform(.99, 1.012), .22, r), i * .28, 1) for i, m in enumerate((57, 58, 52) * 2)]
    taps = [(synth.bones(r), i * .28 + d, .5) for i in range(6) for d in (0, .14)]
    return room(lay(*plucks, *taps, (gain(squeak(r, (880, 700), .6), 0, 1), 1.0, .12)), .9, .25)


def dance_petard_a(r):
    return room(lay((gain(hiss(r, .22, 2500, 7000), 1, 1), 0, .25), (boom(r, .4, 85, 3000), .2, 1), (crackle(r, .45, 30, 1500, 7000), .24, .5)), .8, .3)


def dance_petard_b(r):
    bangs = [(boom(r, .16, 130, 4500), t + r.uniform(0, .015), v) for t, v in ((0, .7), (.1, .6), (.17, .9), (.29, .7), (.36, .6), (.44, 1))]
    return room(lay(*bangs, (synth.jingle(r), .1, .2)), .6, .25)


def dance_petard_c(r):
    paper = lay((push(tone((380, 110), .2, .16, (1, .7, .4)), 2), 0, 1), (tear(r, .3, (2500, 900), (1, .4, 0)), 0, .7))
    laugh = [(throat(r, (330, 230), .09, (800, 650), (1900, 1500), .5, .4, 14), .24 + i * .12, .6 - .08 * i) for i in range(4)]
    return room(lay((paper, 0, 1), *laugh, (thump(r, 85, .2), 0, .6)), .5, .2)


def dance_tarasca_a(r):
    bellows = air(r, 1.3, (300, 800, 500, 250), (.3, 1, .8, 0), 1.8)
    roar = push(glide(r, 1.3, (98, 131, 117, 78), (.6, 1, .9, .8, .6, .5, .3), .03, .2), 1.8) * envelope(samples(1.3), .06, .4)
    wheels = ratchet(r, 1.3, (7, 10), lambda r, u: struck(r, "wood", r.uniform(200, 330), .1, .7))
    return room(lay((roar, 0, 1), (bellows, 0, .5), (wheels, 0, .5), (squeak(r, (300, 420), .5), .7, .25)), .6, .18)


def dance_tarasca_b(r):
    # A roar in a box of cardboard: it rattles more than it frightens, and there is something under it.
    voice = throat(r, (110, 190, 170, 90), 1.3, (450, 850, 780, 400), (1000, 1700, 1500, 900), 1, .5, 34, .07)
    box = synth.spectrum_filter(synth.padded(voice, 4000), lambda f: synth.band(180, 2400)(f) * synth.peak(420, 60, 4)(f) * synth.peak(930, 90, 3)(f))[:len(voice)]
    jaws = [(lay((struck(r, "hollow_wood", 260, .15, .9), 0, 1), (tear(r, .1, (1500, 900)), 0, .3)), t, 1) for t in (1.1, 1.3, 1.45)]
    return lay((box, 0, 1), (tear(r, 1.2, (900, 1800, 900), (.3, 1, 0), 60), .05, .25), *jaws)


def dance_tarasca_c(r):
    horns = push(chord(r, synth.shawm, (50, 56, 57), 1.1), 1.8)
    fire = lay((air(r, 1, (300, 1100, 400), (.2, 1, 0), 2.2), 0, 1), (crackle(r, .9, 40, 800, 5000, 1), .1, .6))
    return room(lay((horns, 0, .8), (fire, .3, .9), (synth.war_drum(r), 0, .8), (synth.jingle(r), 0, .2), (synth.jingle(r), .5, .2)), .7, .2)


def dance_scythe_a(r):
    return room(lay((air(r, .85, (300, 700, 2600, 900), (.35, .6, 1, 0), 1.6), 0, 1), (gain(struck(r, "blade", 520, .8, .1), .2, 1, 1), .25, .35), (thump(r, 70, .3, .7), .55, .5)), 1.1, .3)


def dance_scythe_b(r):
    steel = backwards(struck(r, "blade", 340, .5, .3))
    return room(lay((steel, .05, .6), (rub(r, .5, 700, 4500, 1, .4), 0, .5), (struck(r, "blade", 680, .7, 1), .52, .7), (tear(r, .25, (3000, 1200), (1, .5, 0)), .52, .6), (thump(r, 80, .2), .52, .8)), .6, .2)


def dance_scythe_c(r):
    stalks = grains(r, .5, 60, lambda r: synth.noise(samples(.03), r, 900, 4200) * decay(samples(.03), .03), 1, .3)
    return room(lay((air(r, .95, (180, 380, 900, 300), (.4, 1, .8, 0), 1.7), 0, .9), (stalks, .3, .7), (chord(r, synth.choir, (50, 51), .3), .35, .4)), 1.4, .3)


# --- the clock of Mayda: cogs, springs and bronze ----------------------------------------------

def clock_tick_a(r): return room(cog(r, 150, .28), .5, .2)


def clock_tick_b(r):
    return lay((struck(r, "wood", 420, .07, .9), 0, .9), (struck(r, "hollow_wood", 210, .18, .5), .012, 1), (thump(r, 105, .12, .4), .01, .7), (tooth(r, 1700, .06), 0, .25))


def clock_tick_c(r):
    return lay((tooth(r, 900, .08), 0, .6), (struck(r, "bronze", 330, .35, .5), .07, .9), (thump(r, 80, .14, .3), .07, .8), (ratchet(r, .06, (50, 50), lambda r, u: tooth(r, 2100, .03)), 0, .3))


def clock_strike_a(r):
    return room(lay((synth.bell(98, .5, r, 3.2), 0, 1), (struck(r, "iron", 190, .6, 1), 0, .5), (boom(r, .8, 48), 0, .7), (air(r, .7, (900, 250), (1, .4, 0), 2), .02, .3)), 1.2, .22)


def clock_strike_b(r):
    lift = ratchet(r, .55, (12, 26), lambda r, u: tooth(r, 700 + 500 * u, .08))
    fall = lay((struck(r, "bronze", 147, 2.2, .9), 0, 1), (struck(r, "bronze", 208, 1.6, .9), 0, .6), (push(thump(r, 55, .5, .2)), 0, .9))
    return room(lay((lift, 0, .35), (fall, .62, 1)), .9, .22)


def clock_strike_c(r):
    n = samples(2.4)
    hum = sum(p * np.sin(2 * np.pi * f * np.arange(n) / synth.SR + r.random() * 6) for f, p in ((116, 1), (117.8, .9), (233, .6), (311, .5), (470, .35)))
    hum *= decay(n, 3) * (1 + .35 * np.sin(2 * np.pi * 7 * np.arange(n) / synth.SR))
    return room(lay((hum, 0, .8), (cracked(r, 233, 1.2), 0, .7), (debris(r, 1.8, 40, 250, 1300, 1), .08, .45), (boom(r, .6, 60), 0, .8)), 1.4, .25)


def _crow(r, up=1.0, rough=.4, partials=16):
    """ki-ki-ri-kiii"""
    parts = ((0, .16, (520, 640)), (.19, .13, (640, 700)), (.35, .13, (700, 640)), (.5, .75, (640, 830, 800, 760, 480)))
    return mix(*[(throat(r, [f * up for f in hz], s, (900, 1300, 1000), (2100, 2700, 2000), rough, .15, partials, .012), t, 1) for t, s, hz in parts])


def clock_rooster_a(r):
    x = _crow(r)
    t = np.arange(len(x)) / synth.SR
    return room(lay((x * (.4 + .6 * np.sin(2 * np.pi * 415 * t)), 0, 1), (struck(r, "bronze", 830, .9, .5), .5, .35), (ratchet(r, .4, (20, 30), lambda r, u: tooth(r, 1600)), 0, .3)), .9, .25)


def clock_rooster_b(r):
    pipes = mix(*[(mix(synth.shawm(midi_hz(m), s, r), (synth.shawm(midi_hz(m) * 1.02, s, r), 0, .8)), t, 1) for m, t, s in ((74, 0, .12), (74, .17, .1), (77, .32, .1), (81, .46, .7), (79, 1.12, .2))])
    leak = air(r, 1.3, (1200, 2500, 900), (.6, 1, .3), 1.8)
    return room(lay((pipes, 0, 1), (leak, 0, .2), (thump(r, 120, .1, .4), 0, .4), (cog(r, 300, .2), 1.32, .45)), .7, .2)


def clock_rooster_c(r):
    # The spring is worn: it starts well and runs down.
    x = faster(_crow(r, .8, .9, 22), (1.15, 1.05, .95, .7, .42))
    flap = ratchet(r, .4, (14, 18), lambda r, u: struck(r, "blade", r.uniform(500, 800), .08, .5))
    return room(lay((push(x, 1.8), 0, 1), (flap, 0, .35), (ratchet(r, .8, (22, 5), lambda r, u: tooth(r, 1100, .07)), .8, .3)), .6, .18)


def _tick_run(r, seconds, speeds):
    return ratchet(r, seconds, speeds, lambda r, u: lay((tooth(r, 1300, .09), 0, 1), (struck(r, "wood", 520, .06, .8), 0, .7)))


def clock_rewind_a(r):
    run = backwards(room(_tick_run(r, 1.3, (26, 14, 6)), .5, .3))
    return lay((fit(run, 1.5), 0, .9), (air(r, 1.5, (250, 700, 2200), (.4, .6, 1, 0)), 0, .5), (cog(r, 140, .3), 1.45, 1))


def clock_rewind_b(r):
    bells = mix(*[(struck(r, "bronze", midi_hz(m), .8, .6), i * .2, 1) for i, m in enumerate((69, 67, 65, 67, 69, 62))])
    return room(lay((gain(faster(backwards(bells), (.9, 1.1, 1.4)), 1, 1), 0, 1), (_tick_run(r, 1.1, (9, 16)), 0, .3)), .5, .15)


def clock_rewind_c(r):
    spring = gain(squeak(r, (180, 900), 1.1, .12, .8), .6, 1)
    wheels = lay((groan(r, 1.2, (45, 160), .1, 2200), 0, 1), (ratchet(r, 1.2, (10, 45), lambda r, u: tooth(r, 600 + 900 * u, .05)), 0, .6))
    return room(lay((spring, 0, .45), (wheels, 0, .9), (struck(r, "iron", 210, .4, 1), 1.22, .9), (thump(r, 70, .3), 1.22, .9)), .5, .18)


def clock_egg_a(r):
    ticks = [(lay((tooth(r, 1900 - 130 * i, .07), 0, 1), (struck(r, "wood", 700, .04, .8), 0, .5)), t, .8) for i, t in enumerate((0, .14, .3, .49, .72, .99))]
    return lay(*ticks, (lay((struck(r, "iron", 420, .3, .9), 0, 1), (thump(r, 110, .14, .3), 0, .9)), 1.28, 1))


def clock_egg_b(r):
    box = mix(*[(struck(r, "glass", midi_hz(m), .5, .5), t, 1) for m, t in ((86, 0), (93, .15), (91, .33), (89, .56), (91, .85))])
    return room(lay((box, 0, .8), (ratchet(r, 1.05, (30, 9), lambda r, u: tooth(r, 2400, .03)), 0, .3), (struck(r, "ceramic", 520, .2, 1), 1.22, .9), (thump(r, 120, .12), 1.22, .6)), .4, .15)


def clock_egg_c(r):
    whirr = faster(ratchet(r, 1.0, (60, 60), lambda r, u: struck(r, "iron", 1000, .03, .6)), (1.5, 1.1, .6, .3))
    shell = lay((crackle(r, .25, 12, 900, 5000), 0, .7), (struck(r, "ceramic", 850, .15, .9), 0, 1), (tooth(r, 480, .3), .04, .6))
    return lay((whirr, 0, .7), (squeak(r, (700, 250), .5, .2), .55, .25), (shell, 1.2, 1))


# --- the seventh city: silver, candles and prayer ----------------------------------------------

def city_plate_a(r):
    return room(lay((struck(r, "ceramic", 620, .3, .5), 0, 1), (struck(r, "blade", 1150, .5, .5), .09, .4), (struck(r, "blade", 1400, .4, .5), .16, .3), (thump(r, 130, .12, .7), 0, .6)), .9, .25)


def city_plate_b(r):
    cover = lay((backwards(struck(r, "bronze", 780, .25, .2)), 0, .5), (struck(r, "bronze", 780, .7, .6), .24, 1))
    return room(lay((cover, 0, 1), (rub(r, .25, 400, 2200, 1, .1), 0, .3), (thump(r, 120, .12, .6), .24, .5)), 1.3, .3)


def city_plate_c(r):
    row = [(lay((struck(r, "ceramic", 480 * 1.07 ** i, .14, .6), 0, 1), (struck(r, "wood", 240, .08, .5), 0, .6)), i * .085, .55 + .09 * i) for i in range(6)]
    return room(lay(*row, (struck(r, "glass", 1320, .5, .3), .5, .35)), .7, .2)


def city_sermon_a(r):
    voices = [(murmur(r, 1.7, f, 8, .25), r.uniform(0, .05), v) for f, v in ((87, 1), (131, .6), (88, .8))]
    return room(lay(*voices, (synth.drone(midi_hz(41), 1.7, r), 0, .4)), 2, .4)


def city_sermon_b(r):
    voice = push(murmur(r, 1.6, 66, 5, .4, .9), 2)
    weight = [(thump(r, 60, .3, .7), i * .32 + .05, .5 + .12 * i) for i in range(5)]
    return room(lay((voice, 0, 1), *weight), 1.3, .3)


def city_sermon_c(r):
    crowd = [(murmur(r, 1.6, f, 10, 1.6, .05), i * .04, .6) for i, f in enumerate((180, 210, 240, 160))]
    return room(lay(*crowd, (chord(r, synth.choir, (57, 58), 1.2), .2, .35), (gain(air(r, 1.7, (300, 1600)), .2, 1), 0, .4)), 1.6, .3)


def city_forget_a(r):
    x = chord(r, synth.choir, (62, 69), 1.3)
    n = len(x)
    holes = np.clip(line(r.uniform(0, 1.6, 26), n) - line((-.6, .3, 1.3), n), 0, 1)
    return room(lay((x * holes, 0, 1), (rub(r, 1.2, 1200, 4500, 5, .6), .3, .3)), 1, .2)


def city_forget_b(r):
    toll = fit(synth.bell(midi_hz(69), .3, r, 2), 1.7, .4)
    muffled = filtered(toll, 100, 500)
    fade = line((0, .5, 1, 1), len(toll))
    return room(lay((toll * (1 - fade) + muffled * fade, 0, 1), (air(r, 1.6, (3000, 1500, 500), (0, .5, 1, 0)), 0, .5)), .8, .2)


def city_forget_c(r):
    # The theme of the Veil: he starts it, he doubts, and it is gone.
    song = notes(r, synth.lute, [(62, 0, 1), (69, .24, .9), (67, .52, .6), (65, .72, .35), (67, 1.05, .2)], .2)
    return room(lay((faster(song, (1, 1, .97, .9)), 0, 1), (murmur(r, .9, 105, 3, .9, .1), .75, .35)), 1.4, .35)


# --- the heart of the Veil: thread, names and two worlds -------------------------------------

def heart_scratch_a(r):
    strokes = [(rub(r, .2, 900, 4200, 1, .8), t, v) for t, v in ((0, 1), (.21, .9), (.4, 1), (.58, .8))]
    voice = gain(throat(r, (330, 300, 260), .85, (750, 600), (1700, 1300), .1, .5, 12), 1, .6, .15, 0)
    return room(lay(*strokes, (voice, 0, .5)), .9, .25)


def heart_scratch_b(r):
    nails = lay((squeak(r, (760, 1050), .8, .12, .8), 0, .5), (rub(r, .85, 500, 3200, 1, 1), 0, 1))
    return room(lay((nails, 0, 1), (struck(r, "stone", 210, .2, .7), .8, .6), (thump(r, 70, .25, .5), .8, .7)), .7, .2)


def heart_scratch_c(r):
    name = backwards(room(murmur(r, .6, 230, 3, 1.4, .1), .6, .5))
    return lay((fit(name, .95, .02), 0, 1), (air(r, .95, (600, 1200, 3200), (.4, .5, 1, 0)), 0, .5), (struck(r, "bone", 900, .06, .9), .95, .5))


def heart_names_a(r):
    voices = [(filtered(murmur(r, r.uniform(.6, 1.1), f, 4, .6, .1), 200, 3500), t, r.uniform(.5, 1)) for f, t in zip(r.uniform(110, 330, 10), np.linspace(0, 1.2, 10))]
    return room(lay(*voices), 1.8, .4)


def heart_names_b(r):
    calls = [(throat(r, (f, f * 1.33, f * 1.26, f), .75, (600, 850, 500), (1300, 1500, 1000), .05, .5, 14, .01, .3), t, v) for f, t, v in ((220, 0, .9), (294, .35, .8), (165, .7, .8), (330, 1.05, 1))]
    return room(lay(*calls, (chord(r, synth.choir, (50, 57), 1.5), .1, .3)), 2.2, .5)


def heart_names_c(r):
    whispers = [(filtered(murmur(r, .5, 200, 3, 9, 0), 600, 6000), t, r.uniform(.4, 1)) for t in np.sort(r.uniform(0, 1.5, 13))]
    return room(lay((mix(*whispers), 0, 1), (gain(synth.drone(midi_hz(50), 1.9, r), .4, 1), 0, .07), (synth.chime(midi_hz(86), .1, r), 1.2, .12)), .9, .25)


def _stitch(r, f=300):
    return lay((synth._string(f, .16, r, .7, .3, .15), 0, 1), (synth.noise(samples(.03), r, 900, 5000) * decay(samples(.03), .03), 0, .6))


def heart_tear_a(r):
    pops = ratchet(r, 1.4, (4, 9, 26), lambda r, u: _stitch(r, 220 + 260 * u))
    return room(lay((pops, 0, .8), (tear(r, 1.1, (400, 1100, 3000), (.3, 1, .7, 0)), 1.2, 1), (boom(r, 1, 45, 600), 1.35, .7)), 1.3, .25)


def heart_tear_b(r):
    seam = groan(r, 1.9, (60, 90, 170, 300), .3, 3200)
    return room(lay((seam, 0, .8), (tear(r, 2.2, (250, 500, 1400), (.4, .6, 1, 0), 60), 0, 1), (gain(chord(r, synth.choir, (57, 58, 63), 1.7), .2, 1, 1), .2, .5)), 1.6, .3)


def heart_tear_c(r):
    let_go = throat(r, (300, 280, 200), .7, (750, 650, 480), (1500, 1300, 1000), .08, .7, 14)
    drop = push(tone((330, 48), 1.3, 1.1, (1, .5, .4)), 1.8)
    return room(lay((let_go, 0, .7), (_stitch(r, 180), .5, .9), (drop, .55, .9), (air(r, 1.6, (3000, 900, 200), (1, .6, .3, 0), 2), .55, .7)), 1.8, .35)


def heart_close_a(r):
    # The theme comes home: its last note becomes the fifth of a major chord.
    song = theme(r, synth.horn, (0, .35, .9, 1.1, 1.3, 1.5), 2.2)
    return room(lay((song, 0, .8), (chord(r, synth.choir, (50, 57, 62, 66, 74), 2.1), 1.5, 1), (synth.bell(midi_hz(62), .5, r, 3), 1.5, .55), (synth.war_drum(r), 1.5, .5)), 2, .25)


def heart_close_b(r):
    sew = ratchet(r, 1.3, (8, 5, 4), lambda r, u: lay((_stitch(r, 260 - 90 * u), 0, 1), (rub(r, .1, 600, 2600, 1, .3), .03, .4)))
    shut = lay((thump(r, 60, .6, .5), 0, 1), (struck(r, "wood", 110, .5, .3), 0, .6))
    return room(lay((air(r, 1.5, (2200, 900, 250), (.9, .6, 0)), 0, .5), (sew, 0, .8), (shut, 1.5, .9), (notes(r, synth.harp, [(62, 0, 1), (66, .22, .9), (69, .44, .9), (74, .7, 1)], .8), 1.75, .8)), 1.6, .25)


def heart_close_c(r):
    bells = [(synth.bell(midi_hz(m), .4, r, 2.6), t, v) for m, t, v in ((50, 0, 1), (57, .55, .7), (62, 1.1, .8), (66, 1.5, .7), (69, 1.9, .8))]
    voice = theme(r, synth.choir, (0, .4, .95, 1.2, 1.45, 1.7), 1.2)
    return room(lay(*bells, (voice, .2, .8)), 1.8, .22)


def heart_open_a(r):
    # The same theme, but the last note climbs a step and nobody brings it back.
    song = theme(r, synth.choir, (0, .4, .95, 1.15, 1.35, 1.55), .5, 12)
    left = chord(r, synth.choir, (50, 58, 64, 76), 1.9)
    return room(lay((song, 0, .8), (left, 1.95, 1), (gain(synth.drone(midi_hz(38), 3.6, r), .3, 1, .6), 0, .5), (air(r, 3.8, (300, 700, 2400), (.2, .5, 1, 0)), 0, .4)), 2.2, .35)


def heart_open_b(r):
    ripped = tear(r, .9, (300, 900, 2600), (.5, 1, 0))
    song = theme(r, synth.viol, (0, .4, .9, 1.15, 1.4, 1.65), 1.1)
    return room(lay((ripped, 0, .8), (boom(r, 1, 46, 700), .1, .8), (song, .75, .9), (fit(faster(backwards(song), .75), 2.9, .9), .9, .3), (synth.drone(midi_hz(38), 2.9, r), .5, .5)), 2, .35)


def heart_open_c(r):
    breath = lay((air(r, 1.7, (250, 900, 300), (.2, 1, 0), 1.8), 0, 1), (air(r, 1.9, (500, 1500, 400), (0, 1, 0), 1.8), 1.7, .9))
    glassy = [(synth.dulcimer(midi_hz(m), .4, r), t, v) for m, t, v in ((62, 0, 1), (69, .35, .9), (67, .9, .8), (65, 1.15, .8), (67, 1.45, .8), (68, 1.9, 1), (75, 2.5, .6))]
    return room(lay((breath, 0, .5), *glassy, (push(thump(r, 50, .5, .8)), 0, .5), (push(thump(r, 50, .5, .8)), 1.9, .5)), 2.4, .45)


# --- what each one says of itself in the page ---------------------------------------------------

LABELS = {
    "boss_start": ("Trompas que tuercen", "Bestia encadenada", "Campana y coro"),
    "boss_phase": ("Trompa que se eleva", "Se parte el hierro", "Corazón que se acelera"),
    "boss_death": ("Derrumbe y coro", "Cae y suenan trompas", "Último aliento y arpa"),
    "boss_enrage": ("Tambores desbocados", "Chillido de hierro", "Rugido"),
    "boss_reset": ("Pasos que se alejan", "Trompa que se rinde", "Vela apagada y portón"),
    "danger": ("Matraca que corre", "Dos toques de cuerno", "Campana rajada a rebato"),
    "danger_hit": ("Revienta el suelo", "Mazo de hierro", "Fogonazo"),
    "danger_safe": ("Arpa que descansa", "Voces que acogen", "Cuenco y gotas"),
    "ship_bell": ("Doble toque mojado", "Rajada y hundida", "Badajo suelto y cadena"),
    "ship_vomit": ("Arcada y chapuzón", "Chorro a presión", "Tres tragos y plof"),
    "ship_rats": ("Se suman en acorde", "Coro de iglesia torcido", "Mordiscos y chillidos"),
    "ship_wheel": ("Gime todo el casco", "Rueda que gira y topa", "Maromas, ola y carga"),
    "mine_inhale": ("Viento y puntales", "Garganta de roca", "Silbido y antorchas"),
    "mine_exhale": ("Vendaval con piedras", "Garganta que brama", "Silbido y jaulas"),
    "mine_gas": ("Fogonazo hueco", "Chispa y estallido", "En cadena por la galería"),
    "mine_queen": ("Cristal que llama", "Voz de metal", "Tres golpes de mando"),
    "scribe_scrape": ("Tres pasadas de cuchilla", "Raspado gigante", "Raspa, raspa y sopla"),
    "scribe_ink": ("Cristal y salpicón", "Goterón espeso", "Loza y susurro"),
    "scribe_draw": ("Trazos de pluma", "Tinta que se hace losa", "Se despliega el pergamino"),
    "whale_beat": ("Músculo enorme", "La sangre que pasa", "Tiemblan las costillas"),
    "whale_tide": ("Sube despacio", "Ola que rompe dentro", "La ballena traga"),
    "whale_song": ("Lamento largo", "Llama y le contestan", "Canta el tema del Velo"),
    "whale_barnacle": ("Placa tras placa", "Portón de cal", "Ventosa que sella"),
    "dance_step": ("Talón de hueso", "Baila todo el corro", "Bastón y castañuela"),
    "dance_rebec": ("Rabel áspero", "Danza con bordón", "Pellizcado y con huesos"),
    "dance_petard": ("Mecha y trueno", "Traca", "Bolsa de papel y risa"),
    "dance_tarasca": ("Fuelle y ruedas", "Cartón y mandíbulas", "Chirimías y fuego"),
    "dance_scythe": ("Filo que pasa", "Acero y tajo", "Siega de paja"),
    "clock_tick": ("Diente de hierro", "Trinquete de madera", "Bronce con muelle"),
    "clock_strike": ("Campana encima de ti", "Sube el mazo y cae", "Todo vibra y cae polvo"),
    "clock_rooster": ("Garganta de bronce", "Tubos de órgano", "Se queda sin cuerda"),
    "clock_rewind": ("Tictac al revés", "Campanillas al revés", "Muelle que se tensa"),
    "clock_egg": ("Tic, tic, clac", "Caja de música", "Zumbido y cáscara"),
    "city_plate": ("Plato y cubiertos", "Campana de plata", "Mesa que se pone sola"),
    "city_sermon": ("Rezo en la nave", "Voz que pesa", "Muchos susurros"),
    "city_forget": ("Coro a jirones", "Campana que se apaga", "Laúd que duda"),
    "heart_scratch": ("Rasgan y calla una voz", "Uñas en la piedra", "Nombre al revés"),
    "heart_names": ("Gentío lejano", "Llamadas una a una", "Susurros al oído"),
    "heart_tear": ("Saltan los puntos", "La costura cruje", "Suelta y se hunde"),
    "heart_close": ("Trompas y coro", "Puntadas y arpa", "Campanas y voces"),
    "heart_open": ("Coro sin final", "Rasgón y viola", "El otro lado respira"),
}
VERSIONS = {name: {v: (label, globals()["%s_%s" % (name, v.lower())]) for v, label in zip("ABC", labels)} for name, labels in LABELS.items()}
