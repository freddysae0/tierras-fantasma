"""Versions of the family brechas: the battle for the Breaches and the living world.

The battle belongs to everybody, so it is heard from far away: bells, horns and
crowds with an island around them. A Breach is cloth and thread. The loose
animals are never in front of you: distance takes away their high notes and
leaves some air around them.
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


def glide(r, seconds, hz, partials=(1, .3, .12), wobble=.006, breath=.04):
    """A beak, a horn or a voice that slides through several notes."""
    n = samples(seconds)
    f = np.exp(line(np.log(hz), n)) * (1 + wobble * line(r.standard_normal(max(4, int(seconds * 9))), n))
    phase = 2 * np.pi * np.cumsum(f) / synth.SR
    x = sum(p * np.sin((i + 1) * phase + r.random() * 6) for i, p in enumerate(partials))
    return (x + synth.noise(n, r, min(hz) * .8, max(hz) * 2.5) * breath) * envelope(n, min(.03, seconds / 5), seconds * .35)


def tear(r, seconds, hz, loud=(.3, 1, .6), threads=170):
    """Cloth: fibres that give way one after another."""
    x = air(r, seconds, hz, loud, 2.2)
    return x * line(np.abs(r.standard_normal(max(6, int(seconds * threads)))) ** 2.2, len(x))


def ratchet(r, seconds, speeds, piece):
    """Pieces one after another; speeds, how many per second. piece(r, how far it is)."""
    x, at = np.zeros(samples(seconds + .25)), 0.0
    while at < seconds:
        synth.add_at(x, piece(r, at / seconds), samples(at), r.uniform(.75, 1))
        at += r.uniform(.94, 1.06) / np.interp(at / seconds, np.linspace(0, 1, len(speeds)), speeds)
    return x


def far(r, x, dark=2500, echo=1.2, wet=.4, breeze=.05, wind=500):
    """Puts something far away, outside: fewer high notes, echo and the air of the place."""
    out = room(filtered(x / (np.abs(x).max() + 1e-9), 60, dark, 1.5), echo, wet, dark)
    out = out / np.abs(out).max()
    n = len(out)
    return out + synth.noise(n, r, wind * .5, wind * 2.2, 1) * breeze * envelope(n, .02, len(out) / synth.SR * .45)


def crowd(r, seconds, hz, count=14, breath=.4):
    """Many people who shout at once: hz, how the voice goes up or down."""
    parts = []
    for _ in range(count):
        up = r.choice((.5, .55, .8, 1, 1.1)) * r.uniform(.9, 1.1)
        long = seconds * r.uniform(.6, .9)
        parts.append((throat(r, [f * up for f in hz], long, (600, 820, 650), (1150, 1400, 1100), .4, breath, 22, .03), r.uniform(0, seconds * .12), r.uniform(.4, 1)))
    return mix(*parts)


def theme(r, instrument, at, last=1.0, up=0, count=6):
    """The theme of the Veil, or its first notes: at, when each one starts."""
    parts = []
    for i, m in enumerate(THEME[:count]):
        long = last if i == count - 1 else at[i + 1] - at[i]
        parts.append((instrument(midi_hz(m + up), long, r), at[i], .75 + .25 * (i in (1, count - 1))))
    return mix(*parts)


def chord(r, instrument, midis, seconds):
    return mix(*[(instrument(midi_hz(m), seconds, r), r.uniform(0, .015), 1) for m in midis])


def stitch(r, f=300):
    return lay((synth._string(f, .16, r, .7, .3, .15), 0, 1), (synth.noise(samples(.03), r, 900, 5000) * decay(samples(.03), .03), 0, .6))


def scribble(r, seconds, strokes):
    x = np.zeros(samples(seconds))
    for i in range(strokes):
        synth.add_at(x, rub(r, seconds / strokes * r.uniform(.5, .95), r.uniform(900, 1500), r.uniform(3500, 5500), 1, .7), int(i / strokes * len(x)), r.uniform(.5, 1))
    return x


def murmur(r, seconds, f, syllables, breath=.3, rough=.2):
    """Somebody who speaks without words."""
    first, second = r.uniform(330, 800, syllables * 2), r.uniform(900, 2100, syllables * 2)
    x = throat(r, f * r.uniform(.88, 1.12, syllables + 2), seconds, first, second, rough, breath, 24, .02)
    return x * (.12 + .88 * np.abs(np.sin(np.pi * syllables * np.arange(len(x)) / len(x))) ** .8)


def waves(r, seconds):
    return air(r, seconds, (400, 900, 500), (.4, 1, .2), 2.2)


def crickets(r, seconds, f=3900):
    n = samples(seconds)
    t = np.arange(n) / synth.SR
    x = sum(np.sin(2 * np.pi * f * d * t + r.random() * 6) * np.clip(np.sin(2 * np.pi * v * t + r.random() * 6), 0, 1) ** 2 for d, v in ((1, 17), (1.08, 13), (.93, 15)))
    return x * envelope(n, .1, .4)


# --- bells -------------------------------------------------------------------------

def bell_big_a(r):
    great = synth.bell(midi_hz(40), .8, r, 7)
    return room(lay((great, 0, 1), (synth.bell(midi_hz(28), .5, r, 5), 0, .5), (struck(r, "iron", 210, .3, .9), 0, .4), (air(r, 4, (200, 380, 250), (.3, 1, 0)), .05, .12)), 2, .2)


def bell_big_b(r):
    tolls = [(synth.bell(midi_hz(m) * r.uniform(.998, 1.002), .5, r, 4), t, v) for m, t, v in ((45, 0, 1), (52, .95, .7), (45, 1.95, .95), (52, 2.9, .7))]
    return room(lay(*tolls), 1.6, .2)


def bell_big_c(r):
    near = synth.bell(midi_hz(43), .5, r, 4.5)
    hills = [(filtered(near, 60, dark), t, v) for dark, t, v in ((1200, .62, .45), (800, 1.25, .32), (500, 2.05, .22))]
    return room(lay((near, 0, 1), *hills, (air(r, 5, (300, 700, 400, 250), (.4, 1, .5, 0)), 0, .13)), 2.4, .3)


def bell_small_a(r):
    ding = lambda m: fit(synth.bell(midi_hz(m), .2, r, 2), 1.7, .6)
    return room(lay((ding(71), 0, 1), (ding(66), .55, .9)), 1, .2)


def bell_small_b(r):
    dongs = [(mix(struck(r, "iron", 520, .55, .8), (struck(r, "bronze", 493, .8, .6), 0, .9)), t, v) for t, v in ((0, 1), (.42, .7), (.86, .85))]
    return room(lay(*dongs, (squeak(r, (300, 230), .4), .35, .1)), .7, .2)


def bell_small_c(r):
    flap = lambda r, u: air(r, .07, (500, 1300, 600), (0, 1, 0)) * (1 - .6 * u)
    doves = lay((ratchet(r, 1.1, (17, 13), flap), 0, 1), (ratchet(r, .9, (15, 11), flap), .12, .7))
    return room(lay((fit(synth.bell(midi_hz(67), .3, r, 2.2), 2, .7), 0, 1), (doves, .22, .4)), 1.2, .25)


# --- the battle ----------------------------------------------------------------------

def breach_warning_a(r):
    call = mix((synth.horn(midi_hz(50), .6, r), 0, .8), (synth.horn(midi_hz(57), 1.0, r), .5, 1))
    return far(r, call, 1500, 2.2, .7, .05)


def breach_warning_b(r):
    drums = [(synth.war_drum(r), t, v) for t, v in ((0, 1), (.22, .6), (.44, 1), (.9, 1), (1.12, .6), (1.34, 1))]
    return far(r, lay(*drums, (synth.horn(midi_hz(45), 1.2, r), .1, .7)), 1300, 1.3, .4, .04)


def breach_warning_c(r):
    shell = lambda f, s: push(glide(r, s, (f * .94, f, f, f * .97), (1, .6, .4, .15, .1), .003, .15), 1.4)
    return far(r, lay((shell(233, .85), 0, 1), (filtered(shell(247, .9), 100, 800), .95, .6)), 1900, 2, .5, .05)


def breach_join_a(r):
    fist = lay((thump(r, 90, .25, .2), 0, 1), (struck(r, "wood", 230, .2, .8), 0, .6), (struck(r, "iron", 620, .3, .6), 0, .25))
    return room(lay((fist, 0, 1), (fist, .2, .8), (crowd(r, .6, (150, 175, 140), 7, .3), .34, .8)), .8, .2)


def breach_join_b(r):
    seal = lay((thump(r, 100, .2, .6), 0, 1), (struck(r, "wood", 180, .2, .6), 0, .8), (rub(r, .15, 300, 1800, 1, .6), .02, .3))
    return room(lay((scribble(r, .4, 3), 0, .5), (seal, .45, 1), (chord(r, synth.choir, (50, 57, 62), .4), .4, .6)), 1, .25)


def breach_join_c(r):
    draw = lay((rub(r, .32, 1800, 6500, 1, .3), 0, .7), (struck(r, "blade", 760, .9, .4), .22, 1))
    return room(lay((draw, 0, .8), (synth.horn(midi_hz(62), .28, r), .28, .5), (synth.horn(midi_hz(69), .45, r), .5, .6), (thump(r, 80, .25), .28, .6)), .8, .2)


def breach_open_a(r):
    return room(lay((tear(r, 2.4, (350, 700, 1500, 3000), (.5, .8, 1, .2)), 0, 1), (boom(r, 1.2, 42, 600), .5, .8), (gain(chord(r, synth.choir, (50, 56, 62), 1.8), .3, 1), .5, .45)), 1.6, .3)


def breach_open_b(r):
    cracks = ratchet(r, 1.5, (5, 9, 22), lambda r, u: lay((struck(r, "glass", r.uniform(500, 1500), .25, 1), 0, 1), (crackle(r, .1, 5, 1200, 6000), 0, .6)))
    song = backwards(room(chord(r, synth.choir, (62, 63, 69), .9), 1, .5))
    burst = lay((boom(r, 1.1, 50), 0, 1), (grains(r, 1, 40, lambda r: struck(r, "glass", r.uniform(900, 3200), .12, .8), 1.6), 0, .6))
    return room(lay((cracks, 0, .7), (song, .05, .5), (burst, 1.5, 1)), 1.4, .28)


def breach_open_c(r):
    mouth = throat(r, (38, 52, 80, 58), 2.4, (240, 500, 900, 600), (700, 1200, 2000, 1300), 1, .5, 50, .06)
    return room(lay((mouth, 0, 1), (air(r, 2.3, (2400, 900, 300, 700), (.4, .7, 1, 0), 2), 0, .5), (gain(squeak(r, (150, 420), 1.2, .2), .4, 1), .2, .2)), 2, .35)


def breach_seal_a(r):
    sew = ratchet(r, 1.1, (9, 6, 5), lambda r, u: lay((stitch(r, 340 - 130 * u), 0, 1), (rub(r, .1, 600, 2600, 1, .3), .03, .4)))
    calm = lay((chord(r, synth.choir, (50, 57, 62, 66, 69), 1.3), 0, 1), (synth.bell(midi_hz(62), .3, r, 2.4), .1, .45))
    return room(lay((sew, 0, .8), (gain(tear(r, 1, (2200, 900)), 1, .1), 0, .4), (thump(r, 65, .4, .5), 1.15, .8), (calm, 1.2, .8)), 1.6, .25)


def breach_seal_b(r):
    suck = backwards(lay((boom(r, 1.3, 50, 2500), 0, 1), (air(r, 1.3, (3000, 600), (1, .3), 2), 0, .6)))
    slab = lay((struck(r, "stone", 105, .7, .8), 0, 1), (push(thump(r, 48, .6, .3)), 0, 1))
    return room(lay((gain(suck, 2, 1), 0, .8), (slab, 1.32, 1), (grains(r, .8, 22, lambda r: struck(r, "stone", r.uniform(400, 1100), .07, .6)), 1.4, .25), (synth.harp(midi_hz(62), .6, r), 1.9, .35), (synth.harp(midi_hz(69), .6, r), 2.1, .4)), 1.6, .3)


def breach_seal_c(r):
    song = theme(r, synth.horn, (0, .28, .7, .86, 1.02, 1.2), 1.6)
    return room(lay((song, 0, .9), (chord(r, synth.choir, (50, 57, 62, 66), 1.6), 1.2, .9), (chord(r, synth.chime, (74, 78, 81), .3), 1.2, .5), (air(r, 1.3, (400, 1000, 2600), (.3, .6, 1)), 0, .35), (synth.war_drum(r), 1.2, .7)), 1.6, .25)


def breach_siege_a(r):
    arm = lay((squeak(r, (120, 210), .4, .3), 0, .6), (struck(r, "wood", 95, .5, .8), .3, 1), (thump(r, 60, .4, .3), .3, 1), (whoosh(r, .6, 250, 1300, .3), .32, .7))
    return room(lay((arm, 0, 1), (filtered(boom(r, .6, 50), 40, 700), 1.05, .4)), .9, .2)


def breach_siege_b(r):
    fire = lay((boom(r, 1, 44, 2200), 0, 1), (push(tone((260, 50), .4, .3, (1, .6, .4)), 2), 0, .8))
    return room(lay((hiss(r, .22, 2500, 7000), 0, .25), (fire, .16, 1), (filtered(fire, 50, 500), .75, .35), (ratchet(r, .4, (9, 5), lambda r, u: struck(r, "wood", 150, .12, .6)), .4, .25)), 1.6, .3)


def breach_siege_c(r):
    snap = lay((synth._string(62, .5, r, .8, .2, .35), 0, 1), (struck(r, "wood", 260, .2, 1), 0, .8), (thump(r, 95, .2, .2), 0, .8))
    crank = ratchet(r, .35, (20, 26), lambda r, u: struck(r, "iron", 900, .05, .8))
    bolt = air(r, .7, (2600, 1700, 900), (1, .5, 0), 1.25)
    return room(lay((crank, 0, .45), (snap, .42, 1), (bolt, .44, .5), (struck(r, "wood", 170, .2, 1), 1.12, .3)), .7, .2)


def battle_won_a(r):
    song = theme(r, synth.horn, (0, .25, .62, .76, .9, 1.05), 1.5)
    return room(lay((song, 0, 1), (chord(r, synth.horn, (50, 57, 66), 1.4), 1.05, .6), (crowd(r, 1.7, (170, 230, 210)), .95, .55), (synth.war_drum(r), 0, .7), (synth.war_drum(r), 1.05, .9)), 1.4, .22)


def battle_won_b(r):
    peal = [(synth.bell(midi_hz(m), .2, r, 1.8), i * .21, .9) for i, m in enumerate((74, 69, 66, 62, 74, 69, 66, 62))]
    return room(lay((crowd(r, 2.2, (150, 240, 230, 180), 18), 0, .6), *[(x, t, v) for x, t, v in peal]), 1.4, .25)


def battle_won_c(r):
    tune = [(synth.shawm(midi_hz(m), s, r), t, .7) for m, t, s in ((74, 0, .16), (76, .18, .16), (78, .36, .3), (74, .72, .16), (78, .9, .16), (81, 1.08, .9))]
    beat = [(synth.tabor(r), t, .7) for t in (0, .18, .36, .72, .9, 1.08, 1.26, 1.44, 1.8)]
    stamps = [(thump(r, 85, .2, .3), t, .8) for t in (0, .36, .72, 1.08, 1.44, 1.8)]
    return room(lay(*tune, (synth.drone(midi_hz(50), 2, r), 0, .4), *beat, *stamps, (synth.jingle(r), 1.08, .4)), .9, .2)


def battle_lost_a(r):
    fall = [(synth.horn(midi_hz(m), s, r), t, v) for m, t, s, v in ((57, 0, .5, 1), (56, .5, .5, .9), (50, 1.0, 1.1, .9))]
    return room(lay(*fall, (synth.war_drum(r), 0, .7), (synth.war_drum(r), 1.0, .8), (synth.war_drum(r), 1.9, .4)), 1.8, .3)


def battle_lost_b(r):
    song = [(synth.viol(midi_hz(m), s, r), t, 1) for m, t, s in ((69, 0, .5), (67, .5, .25), (65, .75, .45), (62, 1.25, .9))]
    return room(lay(*song, (air(r, 2.4, (300, 600, 280), (.5, 1, 0)), 0, .3), (synth.lute(midi_hz(50), .8, r), 1.25, .5)), 1.6, .3)


def battle_lost_c(r):
    steps = ratchet(r, 1.9, (5, 6, 5), lambda r, u: filtered(lay((thump(r, 75, .15, .6), 0, 1), (struck(r, "iron", r.uniform(600, 1300), .08, .5), .02, .3)), 60, 3500 * (1 - .8 * u)) * (1 - .75 * u))
    banner = lay((struck(r, "wood", 160, .35, .7), 0, 1), (rub(r, .5, 250, 1500, 2, .1), .05, .4))
    return room(lay((steps, .25, .8), (banner, 0, 1), (filtered(synth.horn(midi_hz(50), 1.1, r), 80, 700), .9, .5)), 1.4, .3)


def chronicle_a(r):
    return room(lay((scribble(r, .55, 6), 0, .7), *[(synth.shawm(midi_hz(m), s, r), t, .7) for m, t, s in ((69, .5, .1), (69, .63, .1), (74, .76, .4))], (synth.tabor(r), .76, .4)), .7, .2)


def chronicle_b(r):
    ring = ratchet(r, .4, (9, 9), lambda r, u: struck(r, "bronze", 980, .3, .8))
    return room(lay((ring, 0, .8), (murmur(r, .75, 165, 5, .15, .35), .45, 1)), .9, .28)


def chronicle_c(r):
    roll = lay((air(r, .4, (500, 1600, 900), (.3, 1, 0)), 0, .8), (crackle(r, .35, 20, 900, 4500, 1), 0, .6))
    return room(lay((roll, 0, .8), (thump(r, 110, .15, .5), .36, .7), (notes(r, synth.dulcimer, [(62, 0, 1), (69, .12, 1), (67, .24, .9), (74, .4, 1)], .2), .38, .7)), .6, .18)


# --- the day and the sky ----------------------------------------------------------------

def _rooster(r):
    parts = ((0, .13, (480, 600)), (.17, .11, (600, 680)), (.31, .11, (680, 620)), (.45, .62, (620, 800, 770, 700, 430)))
    return mix(*[(throat(r, hz, s, (900, 1300, 1000), (2100, 2700, 2000), .35, .15, 14, .012), t, 1) for t, s, hz in parts])


def _tweets(r, seconds, count, low=2300, high=4200):
    def one(r):
        f = r.uniform(low, high)
        return glide(r, r.uniform(.05, .13), (f, f * r.uniform(.75, 1.35), f * r.uniform(.8, 1.2)), (1, .15))
    return grains(r, seconds, count, one, 1, .1)


def day_break_a(r):
    light = lay((notes(r, synth.harp, [(62, 0, .8), (69, .16, .8), (74, .32, .8), (78, .5, 1)], .8), 0, 1), (chord(r, synth.choir, (62, 69), .9), .2, .4))
    return lay((far(r, _rooster(r), 2300, 1.6, .5, .06), 0, .6), (room(light, 1.2, .25), .85, .8))


def day_break_b(r):
    birds = lay((_tweets(r, 1.9, 16), .05, 1), (_tweets(r, 1.5, 8, 1500, 2300), .4, .8))
    warm = gain(chord(r, synth.choir, (50, 57, 62, 66), 1.6), .2, .6, 1)
    return lay((far(r, birds, 5500, 1, .35, .06), 0, .8), (warm, 0, .7), (synth.bell(midi_hz(74), .2, r, 1.5), 1.3, .2))


def day_break_c(r):
    pipe = [(synth.flute(midi_hz(m), s, r), t, 1) for m, t, s in ((74, .1, .35), (76, .45, .2), (78, .65, .35), (81, 1.0, .7))]
    return room(lay(*pipe, (synth.drone(midi_hz(50), 2, r), 0, .35), (air(r, 2, (300, 900, 500), (.4, 1, 0)), 0, .25), (bubble(r, 1300, .06), .02, .4), (bubble(r, 1000, .06), .8, .3)), 1.4, .3)


def night_fall_a(r):
    last = mix(*[(glide(r, s, hz, (1, .12)), t, v) for t, s, hz, v in ((0, .16, (2600, 3100, 2500), 1), (.24, .14, (2500, 2900), .8), (.62, .3, (2700, 2300, 1900), .6))])
    return lay((far(r, last, 3800, 1.8, .5, .06), 0, .9), (gain(crickets(r, 1.6), .1, .6, 1), .5, .16), (chord(r, synth.harp, (50, 57), .5), .85, .4))


def night_fall_b(r):
    dusk = lay((chord(r, synth.viol, (50, 57, 65), 1.6), 0, 1), (synth.choir(midi_hz(38), 1.3, r), .2, .5))
    return lay((dusk, 0, .8), (far(r, _hoots(r, 340, ((0, .16), (.3, .5))), 1500, 1.8, .5, .05), .85, .7), (air(r, 2.2, (700, 400, 220), (.5, .8, 0)), 0, .3))


def night_fall_c(r):
    curfew = far(r, mix((synth.bell(midi_hz(57), .3, r, 2), 0, 1), (synth.bell(midi_hz(57), .3, r, 2), .9, .7)), 1300, 1.8, .4, .06)
    door = lay((struck(r, "wood", 170, .2, .5), 0, 1), (thump(r, 90, .2, .6), 0, .8), (struck(r, "iron", 700, .12, .7), .12, .4))
    return lay((curfew, 0, 1), (door, .5, .4), (air(r, .3, (1800, 500), (1, .3, 0)), 1.5, .2))


def _rumble(r, seconds, high, claps, last):
    """The sky that rolls: each clap comes from farther away, so it is darker and slower."""
    n = samples(seconds)
    x = synth.noise(n, r, 32, high, 1.3) * decay(n, last) * line(r.uniform(.45, 1, int(seconds * 5)), n)
    for _ in range(claps):
        at = r.random() ** 1.4
        size = r.uniform(.6, 1) * (1 + at)
        clap = synth.noise(samples(size), r, 55, high * (5 - 4 * at), 2) * decay(samples(size), size) * envelope(samples(size), .01 + .1 * at, .2)
        synth.add_at(x, clap, int(at * n * .7), r.uniform(.5, 1.3) * (1 - .6 * at))
    return x * envelope(n, .02, seconds * .35)


def thunder_a(r):
    crack = lay((crackle(r, .5, 60, 500, 7000, 2.2), 0, .8), (synth.noise(samples(.35), r, 200, 5000, 1) * decay(samples(.35), .3), .03, 1))
    return lay((crack, 0, .9), (push(_rumble(r, 4.2, 240, 9, 5), 1.5), .08, 1), (boom(r, 1.2, 42), .06, .8))


def thunder_b(r):
    x = lay((gain(_rumble(r, 5, 170, 12, 9), .35, 1, .8, .4, .15), 0, 1), (gain(_rumble(r, 3, 260, 6, 5), .3, 1, .3), 1.4, .5))
    return room(push(x, 2.2), 2.4, .35)


def thunder_c(r):
    split = tear(r, .8, (3500, 1400, 500), (.5, 1, .4), 260)
    hills = [(filtered(boom(r, 1.4, 48, 900), 50, dark) * envelope(samples(1.4), slow, .4), t, v)
             for dark, slow, t, v in ((1500, .002, .6, 1), (700, .06, 1.05, .6), (450, .12, 2.0, .6), (300, .2, 2.5, .5))]
    drizzle = crackle(r, 3.6, 260, 1500, 5500, 1)
    return room(lay((split, 0, .8), *hills, (_rumble(r, 3.4, 150, 3, 6), .6, .5), (gain(drizzle, .2, 1, 0), .5, .16)), 1.6, .25)


def gust_a(r):
    return lay((air(r, 2, (250, 600, 1100, 450), (.15, .8, 1, 0), 2), 0, 1), (gain(crackle(r, 1.9, 130, 1500, 5000, 1), .1, 1, 1, 0), .05, .2), (air(r, 1.9, (180, 300, 200), (.2, 1, 0), 1.6), 0, .5))


def gust_b(r):
    n = samples(2)
    phase = 2 * np.pi * np.cumsum(line((430, 620, 760, 560, 400), n)) / synth.SR
    note = (np.sin(phase) * synth.noise(n, r, 1, 28) + np.sin(2 * phase) * synth.noise(n, r, 1, 40) * .3) * line((.1, .7, 1, .4, 0), n)
    return room(lay((note, 0, .8), (air(r, 2, (350, 800, 400), (.2, 1, 0), 1.8), 0, .7)), 1.4, .3)


def gust_c(r):
    flap = lambda r, u: lay((thump(r, 120, .08, .8), 0, .8), (rub(r, .09, 300, 2400, 1, .1), 0, 1)) * (.3 + .7 * np.sin(np.pi * min(1, u + .1)))
    return lay((ratchet(r, 1.6, (6, 14, 11, 5), flap), .1, 1), (air(r, 1.9, (300, 700, 300), (.3, 1, 0), 1.9), 0, .5), (squeak(r, (260, 340), .4), .8, .12))


# --- loose animals: far, with air around -------------------------------------------------

def _cry(r, hz, seconds, rough=.25):
    return throat(r, hz, seconds, (1300, 1900, 1400), (3000, 3600, 2900), rough, .15, 9, .012, .35)


def gull_a(r):
    cries = [(_cry(r, (780, 1080, 980, 720), s), t, v) for t, s, v in ((0, .34, 1), (.4, .26, .8))]
    return lay((far(r, mix(*cries), 3800, 1.2, .35, .05, 700), 0, 1), (waves(r, 1.2), 0, .12))


def gull_b(r):
    laugh = [(_cry(r, (900, 1000, 760), .1, .5), i * .125, .5 + .5 * np.sin(np.pi * (i + 1) / 8)) for i in range(7)]
    return far(r, mix(*laugh), 3300, 1, .3, .06, 700)


def gull_c(r):
    return lay((far(r, _cry(r, (520, 700, 1250, 1180, 620), .75, .1), 2600, 1.8, .55, .05, 600), 0, 1), (water(r, 1.1, 20, 400, 1200, .5), .1, .1))


def _hoots(r, f, when):
    parts = []
    for at, long in when:
        x = glide(r, long, (f * .93, f, f, f * .92), (1, .22, .1, .03), .004, .07)
        parts.append((x * (1 - .25 * (.5 + .5 * np.sin(2 * np.pi * 19 * np.arange(len(x)) / synth.SR))), at, 1))
    return mix(*parts)


def owl_a(r):
    return far(r, _hoots(r, 370, ((0, .28), (.55, .1), (.7, .45))), 1700, 1.6, .4, .05, 350)


def owl_b(r):
    screech = throat(r, (900, 1150, 1050, 800), .8, (1700, 2300, 1900), (3300, 3900, 3200), .7, 1.3, 9, .04, .4)
    return far(r, screech, 3400, 1.5, .4, .04, 400)


def owl_c(r):
    toots = mix(*[(glide(r, .17, (1180, 1290, 1230), (1, .1, .04), .003, .06), t, v) for t, v in ((0, 1), (.85, .85))])
    return lay((far(r, toots, 2600, 1.8, .45, .05, 400), 0, 1), (crickets(r, 1.4), 0, .05))


def songbird_a(r):
    trill = ratchet(r, .5, (15, 19), lambda r, u: glide(r, .045, (3900 - 700 * u, 3000 - 500 * u), (1, .12)))
    return far(r, lay((glide(r, .13, (2700, 3300), (1, .15)), 0, .8), (trill, .17, 1)), 5500, 1, .3, .05, 900)


def songbird_b(r):
    phrase = ((0, .13, (1900, 2100)), (.16, .1, (2350, 2250)), (.29, .17, (1750, 1700, 2000)), (.5, .07, (3600, 2700)), (.58, .07, (3900, 2900)), (.67, .1, (3300, 4100)))
    return far(r, mix(*[(glide(r, s, hz, (1, .25, .08)), t, v) for (t, s, hz), v in zip(phrase, (1, 1, 1, .5, .5, .4))]), 4500, 1.3, .4, .05, 800)


def songbird_c(r):
    calls = mix(*[(synth.flute(f * r.uniform(.99, 1.01), s, r), t, v) for f, t, s, v in ((660, 0, .14, 1), (524, .3, .24, .9))])
    return far(r, calls, 2000, 1.7, .5, .06, 700)


def _croak(r, f, seconds, pulses, first=600, second=1500):
    x = throat(r, (f, f * 1.1, f), seconds, (first, first * 1.2, first), (second, second * 1.1), .5, .25, 24, .02)
    return x * np.clip(np.sin(2 * np.pi * pulses * np.arange(len(x)) / synth.SR), .06, 1) ** .7


def frog_a(r):
    return far(r, _croak(r, 115, .36, 27), 2300, .7, .3, .05, 600)


def frog_b(r):
    two = mix((_croak(r, 330, .12, 60, 1300, 2700), 0, 1), (_croak(r, 390, .13, 60, 1500, 2900), .17, .9))
    return far(r, two, 3400, .8, .35, .05, 700)


def frog_c(r):
    plop = lay((bubble(r, 420, .12), 0, 1), (water(r, .25, 9, 500, 1200, .5), .03, .5), (thump(r, 130, .1, .8), 0, .5))
    return far(r, lay((_croak(r, 190, .2, 45, 450, 1100), 0, .8), (plop, .3, 1)), 3000, .9, .35, .05, 600)


def _scrape_song(r, seconds, speeds, f=3600):
    """An insect: a dry membrane that clicks many times per second."""
    n = samples(seconds)
    phase = np.cumsum(line(speeds, n)) / synth.SR
    carrier = np.sin(2 * np.pi * f * np.arange(n) / synth.SR + 2 * line(r.standard_normal(40), n)) + synth.noise(n, r, f * .7, f * 1.5) * .8
    return carrier * np.exp(-6 * (phase % 1)) * np.clip(phase * 3, 0, 1)


def cicada_a(r):
    x = gain(_scrape_song(r, 1.4, (90, 130, 135, 100)), .2, .9, 1, .8, 0)
    return far(r, x * (.7 + .3 * np.sin(2 * np.pi * 6 * np.arange(len(x)) / synth.SR)), 4500, .5, .2, .03, 900)


def cicada_b(r):
    burst = lambda r, u: gain(_scrape_song(r, .19, (70, 95), 3000), .3, 1, 0)
    return far(r, ratchet(r, 1.25, (4.2, 4.2), burst), 4200, .6, .25, .03, 700)


def cicada_c(r):
    many = lay(*[(gain(_scrape_song(r, 1.4, (v, v * 1.15, v * .7), f), *g), 0, 1) for v, f, g in ((60, 2500, (.6, 1, .3, 0)), (143, 4300, (.1, .5, 1, 0)), (37, 1900, (0, .7, .8, .1)))])
    return far(r, lay((many, 0, 1), (crackle(r, 1.4, 20, 900, 3000, 1), 0, .4)), 4000, .8, .3, .03, 500)


def _howl(r, f, seconds, shape=(.6, 1, 1.05, 1.02, .98, .62)):
    x = throat(r, [f * v for v in shape], seconds, (480, 760, 720, 700, 460), (1000, 1350, 1250, 1200, 850), .05, .12, 9, .006, .3)
    return x * envelope(len(x), .09, seconds * .25)


def wolf_far_a(r):
    return far(r, _howl(r, 440, 2.3), 1500, 2.6, .55, .05, 350)


def wolf_far_b(r):
    pack = lay((_howl(r, 390, 2), 0, 1), (_howl(r, 520, 1.7, (.7, 1, .96, 1.03, .7)), .5, .7), (_howl(r, 330, 1.7, (.8, 1.02, 1, .6)), .95, .6))
    return far(r, pack, 1300, 2.2, .5, .05, 350)


def wolf_far_c(r):
    yaps = [(_howl(r, 560, .16, (.8, 1, .7)), t, .8) for t in (0, .24, .44)]
    broken = _howl(r, 610, 1.4, (.6, .95, 1.3, 1.02, 1.0, .8, .5))
    valley = lay(*yaps, (broken, .7, 1))
    return far(r, lay((valley, 0, 1), (filtered(valley, 100, 900), .55, .35)), 2000, 2, .4, .06, 450)


def _breathy(r, seconds, syllables, bright=6000):
    return filtered(murmur(r, seconds, 190, syllables, 9, 0), 500, bright)


def whisper_a(r):
    return lay((_breathy(r, .8, 4), 0, 1), (_breathy(r, .7, 4, 4000), .75, .8), (gain(synth.drone(midi_hz(50), 1.6, r), .3, 1, .5), 0, .12))


def whisper_b(r):
    tail = backwards(room(murmur(r, .8, 210, 4, 1.2, .1), 1.2, .8))
    return lay((fit(tail, 1.8, .06), 0, 1), (air(r, 1.7, (500, 900, 2000), (.6, .4, 1, 0)), 0, .35), (gain(chord(r, synth.choir, (62, 63), 1.2), .2, 1), .15, .3))


def whisper_c(r):
    name = mix((_breathy(r, .35, 1), 0, 1), (_breathy(r, .6, 2, 4500), .38, .9))
    ring = theme(r, lambda f, s, r: struck(r, "glass", f, .5, .1), (0, .22, .5, .66, .82, 1.0), .5, 12)
    return room(lay((air(r, .5, (700, 1900, 1200), (.3, 1, 0)), 0, .5), (name, .25, 1), (ring, .3, .22)), 2, .4)


def wood_creak_a(r):
    return room(lay((squeak(r, (95, 150), .85, .3, .9), 0, 1), (struck(r, "hollow_wood", 170, .2, .4), .72, .5), (squeak(r, (180, 130), .4, .3), .5, .3)), .5, .18)


def wood_creak_b(r):
    twigs = ratchet(r, .7, (28, 18, 9), lambda r, u: struck(r, "wood", r.uniform(330, 560) * (1 - .3 * u), .05, .9))
    return room(lay((twigs, 0, 1), (air(r, .9, (400, 900, 500), (.3, 1, 0)), 0, .3)), .6, .2)


def wood_creak_c(r):
    snap = lay((struck(r, "wood", 210, .25, 1), 0, 1), (crackle(r, .15, 9, 700, 4500), 0, .7), (thump(r, 90, .2, .4), 0, .7))
    return room(lay((snap, 0, 1), (squeak(r, (330, 210), .5, .4, .5), .22, .35), (snap, .74, .35)), 1, .3)


def _drip(r, f, seconds=.07):
    return lay((bubble(r, f, seconds), .012, 1), (struck(r, "stone", f * 1.7, .03, .6), 0, .35))


def stone_drip_a(r):
    return room(_drip(r, 950), 1.3, .4, 2600)


def stone_drip_b(r):
    pool = lay((bubble(r, 420, .14), .01, 1), (bubble(r, 760, .06), .07, .4), (thump(r, 170, .08, .8), 0, .5))
    echoes = [(filtered(pool, 80, dark), t, v) for dark, t, v in ((1800, .21, .4), (1100, .44, .22), (700, .69, .12))]
    return room(lay((pool, 0, 1), *echoes), 1.4, .3, 1800)


def stone_drip_c(r):
    taps = [(lay((struck(r, "stone", f, .06, .7), 0, 1), (synth.noise(samples(.03), r, 900, 5000) * decay(samples(.03), .03), 0, .5)), t, v) for f, t, v in ((1350, 0, 1), (1700, .16, .4), (1150, .37, .6))]
    return room(lay(*taps), .8, .3, 3500)


# --- what each one says of itself in the page ---------------------------------------------------

LABELS = {
    "bell_big": ("Bronce inmenso", "Dos campanas hermanas", "Rebota en los montes"),
    "bell_small": ("Din, don", "Cencerro de ermita", "Echan a volar palomas"),
    "breach_warning": ("Cuerno entre montes", "Tambores que se acercan", "Caracolas que se contestan"),
    "breach_join": ("Puño en el escudo", "Firma y sello", "Acero y trompa"),
    "breach_open": ("Lona que se rasga", "El cielo se resquebraja", "Boca que se abre"),
    "breach_seal": ("Puntadas y coro", "Se traga y se cierra", "Trompas del Velo"),
    "breach_siege": ("Trabuquete", "Bombarda", "Ballesta gigante"),
    "battle_won": ("Trompas y vítores", "Campanas al vuelo", "Baile de chirimía"),
    "battle_lost": ("Trompa que cae", "Viola y viento", "Estandarte y retirada"),
    "chronicle": ("Pluma y toque", "Campanilla y pregón", "Pergamino y salterio"),
    "day_break": ("Gallo y arpa", "Despiertan los pájaros", "Flauta de pastor"),
    "night_fall": ("Último pájaro y grillos", "Violas y búho", "Toque de queda"),
    "thunder": ("Cae al lado", "Rueda a lo lejos", "Rasga y retumba"),
    "gust": ("Entre la hierba", "Silba entre piedras", "Sacude un estandarte"),
    "gull": ("Dos gritos y oleaje", "Se ríe", "Lamento largo"),
    "owl": ("Ulular de cárabo", "Chillido de lechuza", "Silbo de autillo"),
    "songbird": ("Trino que baja", "Frase de mirlo", "Cuco"),
    "frog": ("Croar grave", "Ranita doble", "Croa y se tira"),
    "cicada": ("Zumbido que crece", "A golpes", "Varias a destiempo"),
    "wolf_far": ("Uno solo", "Tres en coro", "Ladra y se quiebra"),
    "whisper": ("Al oído", "Hablado al revés", "Te llama y tintinea"),
    "wood_creak": ("Viga que cede", "Rama que se dobla", "Chasquido seco"),
    "stone_drip": ("Gota limpia", "En un pozo hondo", "Sobre la roca"),
}
VERSIONS = {name: {v: (label, globals()["%s_%s" % (name, v.lower())]) for v, label in zip("ABC", labels)} for name, labels in LABELS.items()}
