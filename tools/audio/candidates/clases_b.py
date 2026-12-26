"""Versions of the family clases_b: what only the priest, the shaman, the mage,
the warlock and the druid sound like.

The priest is voice and candle; the shaman talks to stones and to the dead; the
mage writes and tears out texts; the warlock signs contracts; the druid is
living wood. The tools are those of magia.
"""
import numpy as np

import synth
from ambiences import bird
from candidates.kit import *
from candidates.magia import (blend, bowed, bubbles, chain, cloth, closer, even, flame, flow, gasp, heart, ice_crack, leaf, plucked, rip,
                              rubbed, shape, sing, slab, whisper, wood_creak)


# --- tools ------------------------------------------------------------------------

def quill(r, seconds, strokes):
    """A pen that writes: short scratches, each with its own pressure."""
    x = np.zeros(samples(seconds))
    for i in range(strokes):
        s = seconds / strokes * r.uniform(.5, .95)
        synth.add_at(x, rub(r, s, r.uniform(900, 1700), r.uniform(3800, 6000), 1, .8), int(i / strokes * len(x)), r.uniform(.5, 1))
    return x


def flies(r, seconds, f=170, count=4, loud=(1,)):
    """Wings: a rough, nasal note that comes and goes, one for each insect."""
    n = samples(seconds)
    x = np.zeros(n)
    for _ in range(count):
        walk = np.interp(np.linspace(0, 1, n), np.linspace(0, 1, 12), f * r.uniform(.8, 1.25) * (1 + .09 * r.standard_normal(12)))
        near = np.interp(np.linspace(0, 1, n), np.linspace(0, 1, 8), r.uniform(.1, 1, 8))
        phase = np.cumsum(walk) / synth.SR + r.random()
        x += ((phase % 1) ** 3 - .25) * near
    return shape(filtered(x, 260, 3200), *loud) * envelope(n, .03, min(.2, seconds / 3))


def cough(r, f=125, seconds=.2):
    return blend((throat(r, (f * 1.3, f), seconds, (700, 520), (1300, 1050), .9, 1.2, 20), 0, 1), (synth.noise(samples(.05), r, 500, 3000) * decay(samples(.05), .05), 0, .7))


def howl(r, f, seconds, far=700):
    """A wolf a long way off: up, it holds, and it falls."""
    x = throat(r, (f * .6, f, f * 1.04, f, f * .7), seconds, (500, 750, 700, 480), (1000, 1300, 1200, 900), .06, .15, 8, .006, .3)
    return filtered(x, 200, far * 2.5) * envelope(len(x), .08, seconds * .3)


def laugh(r, f, count):
    return mix(*[(throat(r, (f * 1.2, f * .85), .09, (700, 600), (1700, 1400), .6, .5, 14), i * .11, 1 - .1 * i) for i in range(count)])


def wings(r, count, seconds, power=.7):
    return closer(r, seconds, count, lambda r: flow(r, .1, (350, 1100, 450), 1.9, (.3, 1, .2)), power)


def hoot(r, f, seconds):
    return synth.flute(f, seconds, r)


def whistling(r, seconds, points):
    """Wind through a crack: almost a note, but it trembles and breaks like air."""
    n = samples(seconds)
    line = np.interp(np.linspace(0, 1, n), np.linspace(0, 1, len(points)), points)
    phase = 2 * np.pi * np.cumsum(line) / synth.SR
    x = 0
    for turn in (0, np.pi / 2):
        x = x + np.sin(phase + turn) * synth.noise(n, r, 1, 28) + np.sin(2 * phase + turn) * synth.noise(n, r, 1, 50) * .25
    return x * envelope(n, .04, min(.3, seconds / 3))


def straw(r, seconds, count=40):
    return grains(r, seconds, count, lambda r: synth.noise(samples(.02), r, 1500, 5500) * decay(samples(.02), .02), 1.2, .6)


def impact(r, seconds, f=42):
    """What falls from the sky arrives: ground, stones and what is left rolling."""
    return blend((boom(r, seconds, f, 700), 0, 1), (struck(r, "stone", 140, .4, 1), 0, .5), (grains(r, seconds, 26, lambda r: struck(r, "stone", r.uniform(180, 700), .07, .7), 1.8), .03, .5))


# --- priest: voice and candle ------------------------------------------------------------

def priest_prayer_a(r): return room(blend((sing(r, (196, 220, 220, 196, 165, 175), 1.05, "oaau", 1, .25, .04), 0, 1), (flame(r, 1.1, 250, 1200, 18), 0, .22), (crackle(r, 1.1, 7, 900, 4500, 1), 0, .2)), .9, .3)
def priest_prayer_b(r): return room(blend((sing(r, (147, 165, 147), 1.1, "aou", 3, .1, .04), 0, 1), (sing(r, (220, 247, 220), 1.1, "aou", 2, .1, .06), 0, .7), (whisper(r, 1.1, 10), 0, .45)), .7, .25)


def priest_prayer_c(r):
    beads = [(struck(r, "wood", r.uniform(900, 1200), .05, .4), i * .16 + r.uniform(0, .03), r.uniform(.4, .7)) for i in range(7)]
    return blend((sing(r, (110, 110, 123, 110), 1.25, "umu", 1, .2, .04), 0, .9), (cloth(r, 1.1, 300, 1500, 4), 0, .2), *beads)


def priest_ward_a(r): return blend((sing(r, (165, 220), .4, "ua", 2, .2, .01, .2), 0, .9), (cloth(r, .5, 220, 2200), .16, .8), (thump(r, 85, .3, .9), .42, .8), (sing(r, 110, .5, "u", 3, .1, .03), .38, .4))


def priest_ward_b(r):
    candles = [(blend((crackle(r, .05, 2, 900, 4000), 0, .5), (flow(r, .2, (400, 900, 350), 2, (1, .6, 0)), 0, 1)), i * .09, .5 + .08 * i) for i in range(6)]
    return blend(*candles, (rubbed(r, 440, .7), .15, .4), (sing(r, 220, .5, "o", 2, .1), .35, .45))


def priest_ward_c(r): return room(blend((struck(r, "wood", 120, .25, .4), .0, .9), (thump(r, 70, .3, .5), 0, .9), (struck(r, "iron", 480, .15, .7), .13, .4), (struck(r, "bronze", 294, .7, .15), .18, .7)), .8, .3)


def priest_scream_a(r):
    cry = throat(r, (900, 700, 420), .62, (1300, 1000, 700), (2600, 2200, 1700), .5, .5, 9)
    return blend((backwards(cry), 0, 1), (thump(r, 60, .3, .4), .6, .9), (fit(room(cry, .5, .5), .38), .6, .35))


def priest_scream_b(r):
    many = sum(even(whisper(r, .6, 9, r.uniform(.7, 1))) for _ in range(4))
    return blend((shape(many, .25, .5, 1), 0, .9), (sing(r, (330, 466, 415, 233), .5, "iaao", 5, .5, .01, .3, .04), .5, 1), (thump(r, 75, .25), .5, .7))


def priest_scream_c(r): return blend((squeak(r, (700, 1250), .8, .15, .8), 0, .7), (throat(r, (520, 610, 380), .8, (900, 1200, 700), (2100, 2500, 1700), .9, .6, 12, .05), 0, .8), (heart(r, 62, .13), .05, .7), (heart(r, 62, .12), .45, .7))


def priest_chains_a(r): return room(blend((chain(r, .6, 22, 1300, .8), 0, .9), (sing(r, (220, 294, 294), .7, "ea", 3, .1, .02), 0, .8), (struck(r, "iron", 520, .3, .7), .45, .6)), .5, .2)
def priest_chains_b(r): return blend((chain(r, .4, 26, 700, .7), 0, .9), (whoosh(r, .4, 300, 1600, .7), 0, .4), (struck(r, "iron", 310, .35, 1), .4, 1), (thump(r, 90, .2, .2), .4, .8), (squeak(r, (240, 330), .3, .2), .45, .3))
def priest_chains_c(r): return blend(*[(struck(r, "bronze", synth.midi_hz(m), .4, .5), i * .055 + r.uniform(0, .012), .5 + .05 * i) for i, m in enumerate((74, 76, 78, 81, 78, 81, 83, 86))], (struck(r, "iron", 700, .2, .6), .47, .6), (cloth(r, .5, 600, 3000), 0, .25))


def priest_torment_a(r): return room(blend((whisper(r, .8, 8, .8), 0, .9), (sing(r, (131, 123, 98), .8, "ou", 2, .4, .03), 0, .7), (thump(r, 58, .3, .8), 0, .7)), .5, .25)
def priest_torment_b(r): return blend((whoosh(r, .16, 600, 3000, .6), 0, .6), (rip(r, .06, 3000, 1500), .12, .9), (thump(r, 150, .12, .2), .12, .8), (throat(r, (165, 150, 98), .6, (600, 520, 380), (1100, 1000, 850), .4, .4, 22), .2, .8))
def priest_torment_c(r): return fit(blend((struck(r, "bronze", 185, .9, .5), 0, .9), (struck(r, "bronze", 196, .9, .4), .02, .7), (heart(r, 56, .16), .3, .9), (sing(r, (185, 175), .7, "u", 2, .5), .1, .35)), .95, .3)


def priest_wrath_a(r):
    split = blend((crackle(r, .25, 18, 700, 6000), 0, .9), (boom(r, 1.4, 45, 800), .02, 1))
    return room(blend((split, 0, 1), *[(sing(r, f, 1.3, "oa", 3, .1, .25, .5), .25, v) for f, v in ((147, .6), (220, .5), (294, .4))]), 1.2, .25)


def priest_wrath_b(r):
    return fit(blend(*[(synth.horn(synth.midi_hz(m), s, r), at, v) for m, at, s, v in ((50, 0, .5, .8), (57, .04, .5, .7), (50, .55, 1.1, .9), (57, .55, 1.1, .8), (62, .6, 1.1, .7))], (synth.war_drum(r), 0, .9), (boom(r, 1.1, 48, 600), .55, 1)), 2.0, .5)


def priest_wrath_c(r):
    tolls = [(struck(r, "bronze", f * r.uniform(.99, 1.01), 1.1, .9), i * .17, .8) for i, f in enumerate((262, 196, 294, 220, 262, 175, 147))]
    return fit(blend(*tolls, (impact(r, 1.1), .95, 1), (sing(r, (98, 98), 1.4, "o", 4, .1), .2, .4)), 2.1, .6)


# --- shaman: stones, skins and the dead ------------------------------------------------------

def shaman_totem_a(r): return blend((struck(r, "hollow_wood", 165, .3, .7), 0, 1), (thump(r, 75, .25, .4), 0, .8), (throat(r, (82, 82), .8, (350, 600, 420), (900, 1500, 1000), .5, .1, 34, .004), .08, .6))
def shaman_totem_b(r): return blend((thump(r, 62, .3, .3), 0, 1), (rub(r, .25, 200, 1800, .8, 1), .01, .7), (grains(r, .75, 50, lambda r: struck(r, "bone", r.uniform(1300, 2300), .025, .4), .9), .1, .6), (struck(r, "wood", 210, .12, .8), 0, .6))


def shaman_totem_c(r):
    n = samples(.85)
    turn = .45 + .55 * np.sin(2 * np.pi * np.cumsum(np.linspace(7, 13, n)) / synth.SR)
    roarer = throat(r, (98, 115), .85, (400, 550), (900, 1200), .3, .8, 20) * turn
    return blend((synth.frame_drum(r), 0, 1), (struck(r, "wood", 330, .1, .9), 0, .6), (roarer, .05, .8))


def bolt(r, size):
    """Lightning that falls close: a dry whip and its small thunder."""
    return blend((crackle(r, .1, 14, 900, 7500, 2.5), 0, 1), (synth.noise(samples(.05), r, 500, 5000) * decay(samples(.05), .06), 0, .9), (boom(r, .3 * size, 60, 900), .01, .9))


def shaman_lightning_a(r): return blend((bolt(r, 1.6), 0, 1), (bolt(r, 1.2), .24, .75), (bolt(r, 1), .43, .55), (crackle(r, .7, 24, 1500, 6000), .05, .25))


def shaman_lightning_b(r):
    n = samples(1.1)
    roll = synth.noise(n, r, 45, 420, 1) * decay(n, 1.4) * (.5 + .5 * np.interp(np.arange(n), np.linspace(0, n, 14), r.random(14)))
    return blend((roll, 0, 1), (synth.war_drum(r), 0, .7), (rip(r, .2, 3500, 700, (300, 80)), 0, .8), (sing(r, (98, 87), .8, "o", 3, .3), .1, .25))


def shaman_lightning_c(r):
    flint = lambda r: blend((struck(r, "stone", r.uniform(900, 1500), .09, 1), 0, 1), (crackle(r, .12, 10, 2000, 7000), 0, .7))
    return blend(*[(flint(r), at, v) for at, v in ((0, 1), (.08, .6), (.3, .9), (.37, .5), (.56, .75), (.62, .4))], (flies(r, .85, 95, 2, (1, .7, .3, 0)), 0, .4), (thump(r, 80, .3, .3), 0, .8))


def shaman_quake_a(r): return blend((shape(synth.noise(samples(1.3), r, 38, 260, 1.5), .8, 1, .5, .8, .1), 0, .7), (rub(r, 1.3, 120, 1100, 3, 1), 0, .6), (thump(r, 50, .4, .3), 0, 1), (thump(r, 44, .45, .3), .5, .9), (throat(r, (48, 55, 42), 1.2, (260, 420, 240), (700, 950, 650), 1, .5, 50), 0, .5))
def shaman_quake_b(r): return blend((boom(r, .9, 48, 500), 0, .8), *[(struck(r, "stone", r.uniform(95, 320), .22, .8), i * .11 + r.uniform(0, .06), r.uniform(.4, .9)) for i in range(10)], (grains(r, 1.3, 50, lambda r: struck(r, "stone", r.uniform(500, 1100), .04, .6), 1), 0, .4))


def shaman_quake_c(r):
    beats = [(synth.war_drum(r), at, v) for at, v in ((0, 1), (.2, .6), (.4, .9), (.6, .6), (.8, 1))]
    return fit(blend(*beats, (wood_creak(r, 1.2), 0, .4), (crackle(r, 1.2, 26, 300, 2500, 1), 0, .5), (sing(r, (65, 65), 1.2, "o", 4, .2), 0, .35)), 1.5, .5)


def shaman_spring_a(r): return blend((bubbles(r, 1.2, 80, 320, 1300, .2, 1), 0, 1), (flow(r, 1.2, (700, 1500, 800), 2, (.5, 1, .1)), 0, .3), (struck(r, "stone", 420, .1, .2), 0, .3), (sing(r, (220, 294), 1.0, "uo", 1, .5), .1, .25))
def shaman_spring_b(r): return blend((faster(bubbles(r, 1.2, 46, 260, 700, .15, .9), (.8, 1.35)), 0, 1), (rubbed(r, 294, 1.1, "ceramic"), 0, .3), *[(hoot(r, synth.midi_hz(m), .3), at, .4) for m, at in ((69, .1), (74, .42), (72, .72))])
def shaman_spring_c(r): return blend((grains(r, 1.2, 150, lambda r: blend((bubble(r, r.uniform(900, 2000), .03), 0, .6), (synth.noise(samples(.012), r, 1200, 5000) * decay(samples(.012), .012), 0, .5)), 1, .5), 0, .9), (synth.frame_tap(r), 0, .4), (synth.frame_tap(r), .3, .3), (sing(r, (147, 175, 147), 1.15, "ueu", 2, .3), 0, .7))


def shaman_wind_a(r): return blend((flow(r, 1.0, (260, 1300, 500), 1.7, (.6, 1, .5, 0)), 0, 1), (flow(r, 1.0, (900, 3000, 1400), 1.25, (.1, 1, .2, 0)), 0, .4), (cloth(r, .5, 300, 2500, 3), 0, .5))
def shaman_wind_b(r): return blend((faster(hoot(r, 330, .95), (.75, 1.25)), 0, .7), (whistling(r, 1.0, (500, 740, 990)), 0, .7), (flow(r, 1.0, (330, 900), 1.6, (1, .7, 0)), 0, .4), (struck(r, "bone", 800, .05, .5), 0, .5))
def shaman_wind_c(r): return blend((wings(r, 9, .9), 0, 1), (grains(r, .9, 30, leaf, .8), 0, .35), (sing(r, (220, 330), .9, "ui", 1, 1), .05, .3))


def shaman_ancestors_a(r): return room(blend((throat(r, (92, 110, 98, 87), 1.5, (420, 600, 450, 380), (900, 1200, 1000, 850), .3, .9, 26), 0, .9), (whisper(r, 1.5, 11, .8), .1, .7), (sing(r, (185, 165, 147), 1.4, "oau", 2, .8, .15), .15, .5), (flame(r, 1.5, 120, 600), 0, .3)), .9, .3)


def shaman_ancestors_b(r):
    chant = throat(r, (73, 73), 1.6, (300, 520, 340, 600), (1100, 1900, 1300, 2200), .7, .1, 44, .004, .14)
    return fit(blend((chant, 0, .9), *[(synth.frame_drum(r), at, v) for at, v in ((0, 1), (.42, .7), (.84, .9), (1.26, .7))], (sing(r, (147, 131), 1.5, "oa", 2, .3), .1, .35)), 1.8, .3)


def shaman_ancestors_c(r):
    bones = [(struck(r, "bone", r.uniform(700, 1300), .06, .6), at + r.uniform(0, .03), r.uniform(.4, .8)) for at in (0, .07, .16, .8, .88, 1.0)]
    return room(blend((synth.horn(98, 1.0, r), .05, .7), (synth.horn(147, .9, r), .6, .6), (sing(r, (147, 139, 110), 1.3, "aou", 4, .6, .1), .25, .6), *bones), 1.0, .4)


# --- mage: what is written happens --------------------------------------------------------------

def mage_firebreath_a(r): return blend((flow(r, 1.1, (320, 1000, 700, 350), 2.3, (.8, 1, .9, .7, 0)), 0, 1), (flame(r, 1.1, 90, 700, 20), 0, .8), (crackle(r, 1.1, 40, 900, 6000, 1), 0, .45))
def mage_firebreath_b(r): return blend((throat(r, (70, 98, 90, 55), 1.0, (380, 700, 600, 350), (1000, 1700, 1500, 900), 1, .7, 50), 0, 1), (flame(r, 1.05, 130, 1000, 16), .06, .7), (thump(r, 70, .25), 0, .5))
def mage_firebreath_c(r): return blend((flow(r, .06, (2200, 1500), 2), 0, .8), (crackle(r, 1.0, 90, 1300, 6500, .9), .08, .7), (rip(r, .9, 700, 2600, (30, 110)), .1, .6), (flow(r, .95, (250, 800, 300), 2, (.3, 1, .6, 0)), .1, .9))


def mage_nova_a(r): return blend((ice_crack(r, 760, .35), 0, .9), (grains(r, .85, 110, lambda r: synth.noise(samples(.012), r, 1100, 6000) * decay(samples(.012), .012), .8, .5), 0, .9), (thump(r, 75, .3, .4), 0, .8))
def mage_nova_b(r): return blend(*[(struck(r, "glass", f, .4, .4), i * .05, .8 - .06 * i) for i, f in enumerate((587, 740, 880, 1109, 1319, 1480, 1760))], (flow(r, .8, (600, 2600), 1.6, (1, .6, 0)), 0, .4), (thump(r, 95, .25), 0, .7))
def mage_nova_c(r): return blend((boom(r, .7, 52, 500), 0, .9), (flow(r, .85, (2600, 900), 1.6, (.3, 1, .5, 0)), 0, .5), *[(struck(r, "stone", f, .18, .9), at, .7) for f, at in ((300, .1), (380, .26), (250, .38), (460, .52))])


def mage_hare_a(r): return blend((flow(r, .3, (1300, 420), 2.2, (1, .4, 0)), 0, 1), (thump(r, 150, .12, .9), 0, .7), (throat(r, (1100, 1500, 1200), .09, (1500, 1900), (3000, 3500), .2, .2, 5), .27, .4), (throat(r, (1200, 1700, 1300), .08, (1500, 1900), (3000, 3500), .2, .2, 5), .42, .35))


def mage_hare_b(r):
    """A jew's harp: a tongue of iron, and the mouth that changes its vowel."""
    twang = throat(r, (110, 110), .55, (350, 900, 400, 700), (900, 2400, 1200, 2000), .1, .05, 36, .003, .15) * decay(samples(.55), .7)
    return blend((twang, 0, 1), (struck(r, "iron", 440, .06, .8), 0, .4), (flow(r, .25, (900, 400), 2, (1, .3, 0)), .05, .5))


def mage_hare_c(r): return blend((bubble(r, 380, .05), 0, 1), (struck(r, "hollow_wood", 420, .08, .5), 0, .7), *[(blend((thump(r, 140, .06, .7), 0, 1), (leaf(r), .01, .7)), at, v) for at, v in ((.16, .5), (.23, .7), (.38, .45), (.45, .6))], (flow(r, .2, (700, 1500), 1.8), 0, .4))


def mage_iceblock_a(r): return blend((closer(r, .42, 18, lambda r: crackle(r, .05, 4, 1200, 6000), .6), 0, .7), (struck(r, "stone", 170, .4, .8), .4, 1), (thump(r, 65, .35, .3), .4, 1), (struck(r, "glass", 640, .4, .4), .41, .4))
def mage_iceblock_b(r): return blend((faster(bubbles(r, .5, 34, 300, 1100, .2, .9), (1.4, .7)), 0, 1), (flow(r, .5, (700, 2400), 1.5), .15, .4), (ice_crack(r, 520, .35), .45, 1), (rubbed(r, 700, .4), .45, .25))
def mage_iceblock_c(r): return blend((slab(r, .3), 0, .8), (struck(r, "stone", 210, .15, .8), .24, .8), (slab(r, .28), .3, .8), (struck(r, "stone", 160, .25, .9), .54, 1), (thump(r, 60, .3), .54, .9), (flow(r, .3, (420, 260), 1.4), .58, .3))


def mage_counter_a(r): return blend((rip(r, .3, 900, 3600, (80, 260)), 0, 1), (flow(r, .16, (1500, 700), 2, (1, .5, 0)), .28, .5), (thump(r, 180, .08), 0, .4))
def mage_counter_b(r): return blend((rub(r, .13, 1100, 5000, 1, .7), 0, 1), (rub(r, .15, 800, 4200, 1, .7), .15, 1), (struck(r, "wood", 420, .07, .8), .31, .9), (thump(r, 160, .1), .31, .6))
def mage_counter_c(r): return room(blend((flow(r, .08, (1600, 800), 2.2), 0, .5), (thump(r, 78, .22, .3), .05, 1), (struck(r, "hollow_wood", 200, .14, .7), .05, .8), (sing(r, (233, 131), .2, "au", 2, .5, .005, .12), .02, .5)), .35, .25)


def mage_ink_a(r): return blend((faster(bubbles(r, 1.15, 46, 110, 420, .15, .9), (.75, 1.5)), 0, 1), (flow(r, 1.0, (150, 700), 1.8, (.5, 1, .1)), 0, .5), (rubbed(r, 220, .9, "glass"), 0, .15))
def mage_ink_b(r): return blend((quill(r, 1.0, 11), 0, .9), (quill(r, 1.0, 14), .02, .7), (quill(r, .95, 8), .04, .6), (thump(r, 110, .2, .8), 0, .5), (rub(r, .9, 150, 800, .6, .4), 0, .6))
def mage_ink_c(r): return blend((flow(r, 1.0, (180, 420, 240), 2.4, (.3, 1, .4, 0)), 0, 1), (rub(r, .9, 220, 1300, 1, .3), 0, .5), (thump(r, 55, .35, .7), .38, .9), (bubbles(r, .6, 18, 150, 480, .1, 1.2), .4, .7))


def mage_blink_a(r): return blend((flow(r, .14, (900, 2400, 1300), 1.7), 0, .9), (synth.noise(samples(.03), r, 900, 4500) * decay(samples(.03), .03), .11, .7), (flow(r, .16, (2000, 700), 1.7, (.5, 1, 0)), .25, .8), (thump(r, 170, .08, .8), .3, .4))
def mage_blink_b(r): return blend((flow(r, .2, (250, 1300), 1.6, (.25, .5, 1)), 0, .8), (bubble(r, 260, .06), .19, 1), (thump(r, 120, .13, .5), .2, .9), (flow(r, .2, (600, 250), 1.8, (1, .3, 0)), .21, .4))
def mage_blink_c(r): return blend(*[(struck(r, "wood", r.uniform(700, 1500), .045, .7), i * .032 + .0012 * i * i, .9 - .05 * i) for i in range(10)], (flow(r, .35, (500, 1500), 1.7, (.4, 1, 0)), 0, .4))


def mage_comet_a(r): return blend((flow(r, 1.4, (1800, 900, 300), 1.6, (.15, .4, 1)), 0, .7), (flame(r, 1.4, 100, 700) * np.linspace(.1, 1, samples(1.4)), 0, .5), (impact(r, 1.2), 1.3, 1.2))


def mage_comet_b(r):
    alarm = [(struck(r, "bronze", 440 * r.uniform(.99, 1.01), .4, .8), i * .2, .3) for i in range(6)]
    fall = throat(r, (900, 700, 420, 230), 1.35, (1100, 800, 500), (2300, 1700, 1000), .4, 1.2, 7, .02) * np.linspace(.25, 1, samples(1.35))
    return blend(*alarm, (fall, 0, .6), (boom(r, 1.1, 45, 1100), 1.3, 1.2), (struck(r, "bronze", 165, .9, 1), 1.31, .5), (crackle(r, .9, 40, 700, 5500), 1.35, .5))


def mage_comet_c(r):
    sky = synth.noise(samples(1.9), r, 45, 300, 1)
    return blend((shape(sky, .4, .5, .6, .4, 0), 0, .4), (slab(r, 1.2), .0, .25), *[(impact(r, .7, f), at, v) for f, at, v in ((60, .75, .6), (52, 1.08, .75), (40, 1.45, 1.2))])


# --- warlock: contracts ------------------------------------------------------------------------------

def warlock_curse_a(r): return blend((backwards(throat(r, (150, 125, 98, 87), .75, (700, 420, 600, 350), (1200, 1900, 1000, 800), .5, .5, 26)), 0, 1), (backwards(whisper(r, .75, 6)), 0, .6), (thump(r, 60, .25, .6), .66, .7))
def warlock_curse_b(r): return blend((rip(r, .07, 2200, 1200, (120, 90)), 0, .8), (thump(r, 190, .1, .6), .02, .8), (squeak(r, (300, 190), .4, .3), .1, .4), (throat(r, (110, 123, 82), .65, (380, 520, 330), (850, 1050, 750), .8, .4, 30), .15, .9))
def warlock_curse_c(r): return blend((hiss(r, .8, 1600, 5500, .5), 0, .7), (grains(r, .8, 60, lambda r: struck(r, "bone", r.uniform(1500, 2600), .02, .3), .8), 0, .6), (sing(r, (98, 92), .8, "ui", 1, 1.2), 0, .8))


def warlock_drain_a(r): return blend((flow(r, 1.6, (350, 900, 450, 1200, 600), 1.5, (.7, 1, .15, 1, .15, 1, .15, .9, .1)), 0, .8), (faster(bubbles(r, 1.6, 60, 200, 620, .1, .9), (.85, 1.2)), 0, 1), (rub(r, 1.6, 300, 1500, 5, .5), 0, .3))
def warlock_drain_b(r): return blend(*[(heart(r, f, g), at, v) for f, g, at, v in ((60, .15, 0, 1), (57, .17, .48, .85), (53, .19, 1.02, .65))], (backwards(flow(r, 1.5, (300, 1400), 1.5, (1, .6, .15))), .05, .6), (sing(r, (165, 147, 110), 1.5, "aou", 2, .8), .05, .5))
def warlock_drain_c(r): return fit(blend((faster(bowed(r, 311, 1.6), (.75, 1.1)), 0, .8), (faster(bowed(r, 233, 1.6), (1.1, .8)), 0, .6), (rip(r, 1.5, 2600, 1100, (25, 60)), 0, .4), (whisper(r, 1.5, 9, .8), .05, .4)), 1.7, .3)


def warlock_fear_a(r): return room(blend((howl(r, 392, 1.0), 0, .9), (howl(r, 466, .85), .17, .7), (howl(r, 330, .85), .3, .6), (flow(r, 1.2, (300, 600, 300), 1.6), 0, .3), (thump(r, 60, .3), 0, .4)), .9, .5)


def warlock_fear_b(r):
    cry = throat(r, (440, 620, 540, 300), .85, (900, 1200, 1000, 600), (1900, 2300, 1900, 1300), .5, .5, 11)
    return blend((filtered(room(cry, 1.2, .9), 250, 2200), 0, 1), (thump(r, 48, .4, .6), 0, .8), (struck(r, "stone", 300, .1, .4), .5, .3))


def warlock_fear_c(r): return room(blend((throat(r, (62, 80, 70), .8, (380, 600, 450), (1100, 1600, 1200), 1, .7, 46), 0, 1), (throat(r, (88, 110, 82), .5, (450, 700, 480), (1200, 1700, 1200), 1, .8, 36), .35, .7), (struck(r, "bone", 700, .06, .9), .72, .8), (howl(r, 349, .7), .4, .45)), .5, .2)


def warlock_plague_a(r): return blend((flies(r, 1.4, 175, 6), 0, .9), (cough(r, 125), .3, .9), (cough(r, 115, .24), .55, 1))
def warlock_plague_b(r): return fit(blend((struck(r, "bronze", 660, .5, .7), 0, .8), (struck(r, "bronze", 660, .5, .5), .36, .6), (struck(r, "bronze", 660, .6, .6), .85, .7), (wood_creak(r, 1.3), 0, .7), (rub(r, 1.3, 130, 1000, 3, .8), 0, .6), (flies(r, 1.3, 160, 2), .1, .3)), 1.45, .3)


def warlock_plague_c(r):
    rat = lambda r: throat(r, (1500, 1900, 1400), .06, (1900, 2300), (3700, 4200), .3, .3, 4)
    paws = grains(r, 1.3, 70, lambda r: struck(r, "wood", r.uniform(500, 1100), .02, .5), 1, .3)
    return blend((straw(r, 1.3, 60), 0, .7), (paws, 0, .8), *[(rat(r), at + r.uniform(0, .05), .35) for at in (.05, .16, .7, .8, .88)], (sing(r, (87, 78), 1.3, "u", 3, .6), 0, .5), (cough(r, 100, .28), .95, .7))


def warlock_pact_a(r): return blend((quill(r, .6, 5), 0, .9), (hiss(r, .55, 1500, 5000, .3), .4, .6), (crackle(r, .5, 22, 1000, 5500), .42, .6), (flow(r, .5, (250, 600, 260), 2), .42, .6), (thump(r, 70, .25, .7), .42, .6))
def warlock_pact_b(r): return blend((struck(r, "blade", 760, .4, .3), 0, .5), (rub(r, .2, 1500, 5500, 1, .5), 0, .7), (bubble(r, 330, .1), .32, .9), (bubble(r, 280, .1), .5, .8), (bubble(r, 240, .12), .63, .9), (sing(r, (98, 73), .6, "ou", 2, .4), .4, .6))
def warlock_pact_c(r): return room(blend((grains(r, .4, 10, lambda r: bubble(r, 190, .12), 1, .2), 0, .7), (thump(r, 80, .25, .4), .42, 1), (struck(r, "hollow_wood", 150, .18, .6), .42, .8), (laugh(r, 82, 4), .55, .7)), .4, .25)


def warlock_summon_a(r): return blend((bubbles(r, 1.1, 30, 90, 340, .1, .8), 0, .9), (flow(r, 1.2, (110, 500), 1.9, (.4, 1)), 0, .6), (closer(r, 1.1, 8, lambda r: rub(r, .09, 600, 3500, 1, 1), .7), .1, .7), (thump(r, 60, .3), 1.15, 1), (laugh(r, 260, 4), 1.25, .7))


def warlock_summon_b(r):
    candles = [(flow(r, .22, (300, 850, 300), 2, (1, .6, 0)), i * .19, .4 + .08 * i) for i in range(6)]
    return room(blend(*candles, (sing(r, (73, 78), 1.25, "ou", 4, .2), 0, .6), (boom(r, .7, 50, 700), 1.15, 1.1), (throat(r, (140, 210, 120), .4, (500, 800, 450), (1300, 1900, 1200), .8, .6, 26), 1.25, .6)), .6, .2)


def warlock_summon_c(r): return blend((wood_creak(r, .75), 0, .9), (thump(r, 75, .25, .3), .62, .9), (struck(r, "wood", 130, .2, .9), .62, .7), (chain(r, .8, 30, 800, 1), .55, .6), *[(blend((thump(r, 90, .1, .5), 0, 1), (struck(r, "wood", 210, .08, .5), 0, .6)), at, v) for at, v in ((1.0, .5), (1.2, .65), (1.4, .8))], (throat(r, (75, 95, 70), .45, (350, 520, 330), (900, 1300, 850), .9, .7, 36), 1.4, .8))


def warlock_harvest_a(r): return room(blend((whoosh(r, .4, 500, 3400, .5), 0, .9), (struck(r, "blade", 480, .8, .5), .14, .5), (sing(r, (330, 392, 247), 1.0, "aou", 4, .6, .1, .5, .03), .22, .8), (thump(r, 75, .25), .17, .5)), .8, .3)
def warlock_harvest_b(r): return blend(*[(blend((whoosh(r, .3, 400, 2200, .5), 0, .8), (straw(r, .28, 34), .1, 1)), at, v) for at, v in ((0, .75), (.38, .85), (.76, 1))], (whisper(r, 1.2, 9, .7), .15, .3), (thump(r, 65, .35, .7), .95, .6))
def warlock_harvest_c(r): return fit(blend((struck(r, "bronze", 147, 1.4, .6), 0, .9), (rub(r, .3, 1200, 5000, 1, .4), 0, .5), *[(gasp(r, .35), at, v) for at, v in ((.25, .5), (.55, .6), (.85, .7))], (shape(flow(r, 1.2, (500, 200), 1.6), .3, 1, .2), .2, .3)), 1.5, .5)


# --- druid: living wood -----------------------------------------------------------------------------------

def druid_roots_a(r):
    n = samples(.9)
    grow = squeak(r, (95, 260), .9, .5, .9)
    return blend((grow, 0, .8), (closer(r, .85, 12, lambda r: struck(r, "hollow_wood", r.uniform(140, 330), .1, .6), .7), 0, .9), (synth.noise(n, r, 120, 700) * envelope(n, .1, .4), 0, .4))


def druid_roots_b(r): return blend(*[(blend((whoosh(r, .18, 400, 2300, .6), 0, .8), (struck(r, "wood", f, .09, 1), .13, 1), (leaf(r), .14, .6)), at, v) for f, at, v in ((380, 0, .8), (320, .2, .9), (240, .42, 1))], (squeak(r, (170, 260), .3, .3), .55, .5))
def druid_roots_c(r): return blend((thump(r, 58, .35, .4), 0, 1), (rub(r, .8, 100, 900, 1.5, 1), 0, .9), (grains(r, .8, 60, lambda r: thump(r, r.uniform(150, 330), .035, .3), 1.1), .02, .8), (struck(r, "wood", 150, .2, .8), .3, .7), (struck(r, "wood", 125, .2, .8), .52, .7))


def druid_thorn_a(r): return blend((struck(r, "wood", 720, .06, 1), 0, 1), (whoosh(r, .22, 900, 3600, .2), .01, .7), (struck(r, "wood", 480, .06, .7), .26, .7))
def druid_thorn_b(r): return blend((flow(r, .12, (900, 450), 1.6, (1, .6, 0)), 0, 1), (tone((210, 330), .09, .08, (1, .5, .3)), 0, .7), (flow(r, .2, (1300, 2200), 1.3, (1, .4, 0)), .07, .35), (struck(r, "bone", 1100, .035, .8), .24, .6))


def druid_thorn_c(r):
    n = samples(.36)
    twang = tone((190, 165), .36, .3, (1, .7, .5, .4, .2)) * (1 + .8 * np.sin(2 * np.pi * np.cumsum(np.linspace(38, 24, n)) / synth.SR))
    return blend((twang, 0, .9), (struck(r, "wood", 330, .08, .9), 0, .8), (grains(r, .3, 12, leaf, 1.5), .01, .6))


def druid_moon_a(r): return room(blend((shape(rubbed(r, 587, 1.0, "blade"), 1, .8, .4), 0, .7), (struck(r, "bronze", 587, .9, .1), 0, .7), (struck(r, "glass", 880, .6, .2), .12, .4), (flow(r, 1.0, (900, 2000, 1200), 1.4, (.3, 1, 0)), 0, .3)), .9, .3)
def druid_moon_b(r): return room(blend((sing(r, (440, 440, 523, 494), 1.0, "uou", 1, .4, .05), 0, .9), (sing(r, (220, 220), 1.0, "u", 2, .3), 0, .35), (flow(r, 1.0, (400, 800, 400), 1.5), 0, .3), (plucked(r, 57, .7), 0, .4)), 1.0, .35)
def druid_moon_c(r): return blend(*[(plucked(r, m, .8), at, v) for m, at, v in ((81, 0, .8), (76, .1, .7), (72, .2, .7), (69, .3, .8), (64, .42, .7))], *[(bubble(r, f, .06), at, .35) for f, at in ((1100, .25), (1400, .5), (950, .7), (1250, .85))], (flow(r, 1.1, (700, 1300, 600), 1.5, (.2, 1, 0)), 0, .25))


def druid_wasps_a(r): return blend((flies(r, 1.3, 225, 9, (.5, 1, .9, .5)), 0, 1), (flow(r, 1.2, (400, 1200, 500), 1.6), 0, .3), (grains(r, 1.2, 14, lambda r: thump(r, 330, .025, .3), 1), .1, .3))
def druid_wasps_b(r): return blend((struck(r, "hollow_wood", 260, .1, .6), 0, .9), (rip(r, .18, 1200, 3200, (60, 150)), .01, .8), (thump(r, 130, .12), 0, .6), (flies(r, 1.15, 200, 7, (.1, .6, 1, .9)), .12, 1))


def druid_wasps_c(r):
    passes = []
    for at, f in ((0, 300), (.2, 260), (.42, 330), (.62, 280), (.82, 310)):
        one = faster(flies(r, .46, f, 1), (1.12, 1.1, .92, .86))
        passes.append((one * np.exp(-0.5 * ((np.arange(len(one)) / len(one) - .45) / .17) ** 2), at, r.uniform(.7, 1)))
    return blend(*passes, (leaf(r), 0, .5), (flow(r, 1.2, (500, 900, 400), 1.5), 0, .2))


def druid_bear_a(r): return blend(*[(struck(r, "bone", f, .07, .9), at, .7) for f, at in ((420, 0), (330, .12), (380, .2), (260, .33))], (squeak(r, (150, 90), .4, .4), .02, .4), (throat(r, (62, 88, 78, 50), .85, (330, 600, 520, 300), (800, 1250, 1100, 700), .9, .5, 50), .32, 1))
def druid_bear_b(r): return blend((flow(r, .35, (600, 1100), 1.5, (.3, 1, .2)), 0, .7), (throat(r, (110, 80, 58), .4, (450, 400, 350), (1000, 900, 800), .6, 1.2, 30), .33, .8), (throat(r, (55, 50, 42), .55, (320, 420, 280), (780, 900, 700), 1, .9, 50), .68, 1), (thump(r, 55, .3, .8), .66, .6))
def druid_bear_c(r): return blend((rub(r, .5, 160, 1300, 1.5, .4), 0, .9), (cloth(r, .4, 500, 2600, 2), .05, .4), (thump(r, 58, .3, .5), .42, .9), (thump(r, 52, .35, .4), .72, 1), (rub(r, .25, 400, 2600, .8, 1), .73, .4), (throat(r, (85, 70), .35, (380, 300), (850, 700), .8, 1.2, 30), .82, .6))


def spin(r, seconds, points, turns, depth=.7, width=1.6):
    """Wind that goes round you: louder each time that it passes in front."""
    x = flow(r, seconds, points, width)
    return x * (1 - depth * (.5 + .5 * np.cos(2 * np.pi * np.cumsum(np.linspace(*turns, len(x))) / synth.SR)))


def druid_cyclone_a(r): return blend((spin(r, 1.4, (350, 900, 600), (3, 7)), 0, 1), (spin(r, 1.4, (1800, 3200, 2000), (3, 7), .9, 1.5), 0, .45), (grains(r, 1.3, 90, leaf, .9), 0, .6))


def druid_cyclone_b(r):
    howling = [(whistling(r, 1.4, (420, 780, 560, 950, 480)), 0, 1), (whistling(r, 1.4, (640, 1150, 830, 1400, 700)), 0, .5)]
    return blend(*howling, (flow(r, 1.4, (150, 330, 180), 1.8), 0, .5), (flow(r, 1.4, (700, 1600, 800), 1.8), 0, .2))


def druid_cyclone_c(r):
    sticks = [(struck(r, "wood", r.uniform(220, 600), .08, .8), i * .12 + r.uniform(0, .08), r.uniform(.3, .7)) for i in range(11)]
    return blend((spin(r, 1.4, (120, 300, 160), (4, 5), .5, 2), 0, 1), (rub(r, 1.4, 400, 2600, 6, 1), 0, .5), (wood_creak(r, 1.2), .1, .4), *sticks)


def druid_bloom_a(r):
    pops = [(blend((bubble(r, 260 + 45 * i, .05), 0, 1), (leaf(r), .01, .6)), i * .1 + r.uniform(0, .03), .5) for i in range(9)]
    return blend(*pops, *[(plucked(r, m, .7), i * .11, .7) for i, m in enumerate((62, 66, 69, 74, 78))], (grains(r, 1.0, 30, leaf, .9), 0, .3))


def druid_bloom_b(r):
    return blend((grains(r, 1.2, 110, leaf, .8), 0, .8), (flow(r, 1.2, (350, 900, 500), 1.7, (.5, 1, .1)), 0, .5), *[(fit(filtered(bird(r), 800, 5000), .45), at, .35) for at in (.12, .42, .7)], (struck(r, "wood", 420, .07, .3), 0, .3))


def druid_bloom_c(r): return blend(*[(hoot(r, synth.midi_hz(m), s), at, .6) for m, at, s in ((62, 0, .16), (66, .16, .16), (69, .32, .16), (74, .48, .5))], (bubbles(r, 1.1, 34, 280, 900, .06, 1), 0, .6), (squeak(r, (110, 190), .7, .4), 0, .3), (sing(r, (147, 147), 1.0, "ua", 2, .2), .15, .4))


# Freddy reads these: what makes each version different.
LABELS = {
    "priest_prayer": ("Una voz y su vela", "Rezo a dos voces", "Cuentas de rosario"),
    "priest_ward": ("Palabra y manto", "Corro de velas", "Portón de capilla"),
    "priest_scream": ("Grito hacia dentro", "Mil susurros que estallan", "Chirrido en el cráneo"),
    "priest_chains": ("Eslabones y coro", "Cadena que se tensa", "Campanillas enlazadas"),
    "priest_torment": ("Confesión susurrada", "Latigazo y gemido", "Campana torcida"),
    "priest_wrath": ("Se raja el cielo", "Trompetas del juicio", "Campanas a rebato"),
    "shaman_totem": ("Madera que canta", "Estaca y sonajas", "Tambor y bramadera"),
    "shaman_lightning": ("Tres rayos secos", "Trueno que rueda", "Pedernales que chispean"),
    "shaman_quake": ("La tierra ruge", "Rocas que chocan", "Tambores del suelo"),
    "shaman_spring": ("Arroyo entre piedras", "Cuenco y flauta", "Lluvia cantada"),
    "shaman_wind": ("Ráfaga y ropa", "Flauta de hueso", "Aleteo que despega"),
    "shaman_ancestors": ("Voces de humo", "Canto de garganta", "Cuernos y huesos"),
    "mage_firebreath": ("Chorro de llama", "Rugido con fuego", "Pergamino que arde"),
    "mage_nova": ("Escarcha que corre", "Anillo de cristal", "Placas de hielo"),
    "mage_hare": ("Puf y chilliditos", "Birimbao burlón", "Corcho y brincos"),
    "mage_iceblock": ("Te cierra de golpe", "Agua que se hiela", "Sarcófago de hielo"),
    "mage_counter": ("Página arrancada", "Tachón y punto", "Libro en las narices"),
    "mage_ink": ("Tinta que borbotea", "Cien plumas escribiendo", "Ola espesa"),
    "mage_blink": ("Pasar la página", "Hueco de aire", "Letras que saltan"),
    "mage_comet": ("Cae y revienta", "Silbido y campanas", "Lluvia de piedras"),
    "warlock_curse": ("Palabra al revés", "Muñeco y alfiler", "Lengua de víbora"),
    "warlock_drain": ("Sorbo largo", "Corazón que se vacía", "Hilo de vida"),
    "warlock_fear": ("Jauría lejana", "Grito en un pozo", "Lobos en la puerta"),
    "warlock_plague": ("Moscas y tos", "Carro de los muertos", "Ratas en la paja"),
    "warlock_pact": ("Firma que quema", "Cuchillo y gotas", "Lacre y risa"),
    "warlock_summon": ("Trepa del pozo", "Círculo de velas", "Trampilla y cadenas"),
    "warlock_harvest": ("Guadaña y almas", "Siega de espigas", "Toque de difuntos"),
    "druid_roots": ("Madera que crece", "Tres latigazos verdes", "Rompen la tierra"),
    "druid_thorn": ("Astilla seca", "Cerbatana", "Rama que vibra"),
    "druid_moon": ("Cuenco de plata", "Voz en la noche", "Arpa y rocío"),
    "druid_wasps": ("Enjambre cerrado", "Avispero golpeado", "Pasan rozándote"),
    "druid_bear": ("Huesos y rugido", "Aliento que engorda", "Pellejo y zarpas"),
    "druid_cyclone": ("Remolino de hojas", "Viento que aúlla", "Polvo y ramas"),
    "druid_bloom": ("Brotes y arpa", "Hojas y pájaros", "Flauta y savia"),
}
VERSIONS = {name: {letter: (label, globals()["%s_%s" % (name, letter.lower())]) for letter, label in zip("ABC", labels)} for name, labels in LABELS.items()}
