"""Versions of the family oficios: gathering, crafting and things of the world.

Each craft tells its gesture: what the hand holds, what it touches and how the
matter answers.
"""
import numpy as np

import synth
from candidates.kit import *


# --- gestures of this family ----------------------------------------------------

def hits(r, piece, at, level=1.0):
    """The same gesture several times, never exactly on time nor equally strong."""
    return mix(*[(piece(r), max(0.0, t + (r.uniform(-0.008, 0.008) if t else 0)), level * r.uniform(0.75, 1)) for t in at])


def burst(r, seconds, low, high, fall=None):
    """A dry puff of noise: what any contact has in common."""
    n = samples(seconds)
    return filtered(r.standard_normal(n), low, high) * decay(n, fall or seconds) * envelope(n, 0.001, seconds * 0.3)


def curve(n, points):
    return np.interp(np.linspace(0, 1, n), np.linspace(0, 1, len(points)), points)


def level(x):
    """At a peak of 1, to mix without surprises."""
    return x / (np.abs(x).max() + 1e-9)


def creak(r, seconds, rates, body=(420, 950, 1900), narrow=0.07):
    """Something that sticks and slips: each little jump rings in its body.
    rates: jumps per second from start to end."""
    n = samples(seconds)
    knots = 1 + 0.22 * r.standard_normal(max(4, int(seconds * 18)))
    phase = np.cumsum(curve(n, rates) * np.clip(curve(n, knots), 0.4, 1.7)) / SR
    jumps = np.nonzero(np.diff(np.floor(phase)) > 0)[0]
    x = np.zeros(n)
    x[jumps] = r.uniform(0.35, 1, len(jumps))
    shape = [f * r.uniform(0.95, 1.05) for f in body]

    def gain(hz):
        return synth.band(180, 5000)(hz) * (0.12 + sum(np.exp(-0.5 * ((hz - f) / (f * narrow)) ** 2) / (1 + 0.4 * i) for i, f in enumerate(shape)))
    return level(synth.spectrum_filter(synth.padded(x, 4000), gain)[:n]) * envelope(n, min(0.03, seconds / 5), seconds * 0.3)


def stroke(r, seconds, low, high, grain=0.7, lean=0.35):
    """One pass of a tool over something: it presses soon and lets go."""
    n = samples(seconds)
    x = filtered(r.standard_normal(n), low, high)
    teeth = curve(n, np.abs(r.standard_normal(max(4, int(seconds * 260)))) ** (1 + grain))
    return level(x * (1 - grain + grain * teeth)) * envelope(n, seconds * lean, seconds * (0.95 - lean))


def air(r, seconds, low, high, top=0.4):
    n = samples(seconds)
    return level(filtered(r.standard_normal(n), low, high)) * envelope(n, seconds * top, seconds * (0.98 - top))


def sizzle(r, seconds, low=1200, high=6500, dense=70, shape=(1, 0.7, 0.35, 0.1)):
    """Fat or water over something hot: steam and a thousand little bursts."""
    n = samples(seconds)
    steam = level(filtered(r.standard_normal(n), low, high, 1)) * 0.5
    spit = level(crackle(r, seconds, int(seconds * dense), low * 0.7, high, 1.0))
    return (steam + spit * 0.7) * curve(n, shape) * envelope(n, 0.004, seconds * 0.15)


def chain(r, seconds, count, f=1300, bunch=1.0):
    return grains(r, seconds, count, lambda r: struck(r, "iron", f * r.uniform(0.75, 1.5), r.uniform(0.04, 0.1), 0.5), bunch, 0.3)


def debris(r, seconds, count, f=700, bunch=1.4):
    """Stones that fall and bounce."""
    return grains(r, seconds, count, lambda r: struck(r, "stone", f * r.uniform(0.6, 1.8), r.uniform(0.02, 0.06), 0.4), bunch, 0.5)


def bounce(r, piece, start=0.0, gap=0.13, times=4, keeps=0.6):
    """Something that falls and bounces, each time sooner and softer."""
    out, at = [], start
    for i in range(times):
        out.append((piece(r), at, keeps ** i))
        at += gap * keeps ** i
    return mix(*out)


def paper(r, seconds, count): return mix(crackle(r, seconds, count, 600, 4200, 1.0), (stroke(r, seconds, 700, 3600, 0.6), 0, 0.4))
def knock(r, f=230, weight=0.7): return mix(struck(r, "hollow_wood", f * r.uniform(0.95, 1.05), 0.11, 0.2), (thump(r, f * 0.45, 0.1, 0.5), 0, weight), (burst(r, 0.03, 300, 2500), 0, 0.4))
def wood_snap(r, f=380): return mix(burst(r, 0.05, 400, 5000), (struck(r, "wood", f, 0.09, 0.6), 0, 0.9), (crackle(r, 0.14, 14, 600, 4500), 0.01, 0.8))


# --- gathering --------------------------------------------------------------------

def pick(r, deep=1.0):
    """The point goes into the rock: stone first, and the iron of the head behind."""
    return mix(struck(r, "stone", r.uniform(470, 560), 0.12, 0.6), (struck(r, "iron", r.uniform(1300, 1500), 0.16, 0.5), 0, 0.35), (thump(r, 92, 0.16, 0.3), 0, 0.9 * deep), (burst(r, 0.05, 500, 4500), 0, 0.6))


def gather_ore_a(r): return room(mix(pick(r), (debris(r, 0.35, 10), 0.05, 0.6), (pick(r), 0.5, 1.0), (debris(r, 0.45, 16), 0.55, 0.7)), 0.5, 0.15)
def gather_ore_b(r):
    chisel = lambda r: mix(struck(r, "iron", r.uniform(980, 1060), 0.13, 0.7), (struck(r, "stone", 850, 0.05, 0.6), 0, 0.8), (thump(r, 170, 0.06, 0.3), 0, 0.5))
    return mix(hits(r, chisel, (0, 0.2, 0.4, 0.6)), (crackle(r, 0.9, 40, 700, 3800, 1.0), 0.04, 0.45), (debris(r, 0.25, 6, 900), 0.66, 0.5))
def gather_ore_c(r): return room(mix(pick(r, 1.4), (struck(r, "bronze", 610, 0.7, 0.4), 0.004, 0.45), (debris(r, 0.4, 7, 500), 0.12, 0.5)), 1.3, 0.35, 3000)

def gather_ore_done_a(r): return mix((crackle(r, 0.12, 12, 500, 4000), 0, 0.8), (bounce(r, lambda r: struck(r, "stone", 420, 0.07, 0.4), 0.06, 0.17), 0, 0.9), (bounce(r, lambda r: struck(r, "stone", 690, 0.05, 0.5), 0.12, 0.14, 5), 0, 0.6), (bounce(r, lambda r: struck(r, "stone", 980, 0.04, 0.5), 0.2, 0.12, 4), 0, 0.5))
def gather_ore_done_b(r): return room(mix((wood_snap(r, 300), 0, 0.5), (debris(r, 0.25, 8, 500), 0.03, 0.4), (thump(r, 62, 0.28, 0.3), 0.25, 1.3), (struck(r, "stone", 260, 0.14, 0.4), 0.25, 0.9), (stroke(r, 0.3, 90, 900, 0.9, 0.1), 0.32, 0.6)), 0.7, 0.2)
def gather_ore_done_c(r):
    nugget = lambda r: mix(struck(r, "iron", r.uniform(700, 1300), 0.05, 0.3) * 0.6, thump(r, 150, 0.06, 0.8), (burst(r, 0.04, 250, 1800), 0, 0.5))
    return mix(hits(r, nugget, (0, 0.11, 0.19, 0.33)), (creak(r, 0.2, (90, 60), (520, 1200, 2100), 0.14), 0.4, 0.4), (thump(r, 100, 0.12, 1.0), 0.45, 0.6))

def leaves(r, seconds, count): return mix(crackle(r, seconds, count, 700, 4200, 1.0), (rub(r, seconds, 600, 3400, 2, 0.6), 0, 0.6))
def gather_herb_a(r): return mix((leaves(r, 0.2, 10), 0, 0.5), (wood_snap(r, 620) * 0.8, 0.13, 1.0), (leaves(r, 0.2, 14), 0.18, 0.6))
def gather_herb_b(r): return mix((creak(r, 0.18, (60, 160, 220), (420, 900, 1700), 0.25), 0, 0.7), (burst(r, 0.12, 150, 1500), 0.17, 1.0), (thump(r, 110, 0.1, 0.8), 0.17, 0.5), (crackle(r, 0.26, 26, 300, 2200), 0.19, 0.8))
def gather_herb_c(r): return mix((stroke(r, 0.12, 1500, 5000, 0.2, 0.6), 0, 0.6), (struck(r, "blade", 900, 0.14, 0.3), 0.1, 0.15), (burst(r, 0.05, 600, 4500), 0.1, 0.9), (rub(r, 0.25, 450, 2600, 1, 0.3), 0.15, 0.6))

def gather_skin_a(r): return mix(*[(stroke(r, 0.16, 600, 3400, 0.5, 0.3), t, v) for t, v in ((0, 0.7), (0.24, 0.8), (0.5, 1.0))], *[(rub(r, 0.12, 150, 900, 1, 0.3), t, 0.6) for t in (0.08, 0.34, 0.6)])
def gather_skin_b(r): return mix((creak(r, 0.65, (130, 180, 150, 260), (330, 760, 1500), 0.3), 0, 0.8), (rub(r, 0.65, 200, 1500, 1, 0.8), 0, 0.7), (thump(r, 130, 0.1, 1.0), 0.64, 0.7))
def gather_skin_c(r): return hits(r, lambda r: mix(stroke(r, 0.15, 400, 2000, 0.9, 0.2), (struck(r, "bone", 640, 0.04, 0.2), 0, 0.3), (thump(r, 160, 0.06, 0.9), 0, 0.3)), (0, 0.2, 0.4, 0.6))

def gather_empty_a(r): return mix((thump(r, 75, 0.2, 0.8), 0.02, 0.8), (crackle(r, 0.55, 60, 250, 2000, 1.3), 0, 1.0), (rub(r, 0.4, 120, 900, 1, 0.9), 0, 0.8))
def gather_empty_b(r): return room(mix(wood_snap(r, 250), (struck(r, "hollow_wood", 150, 0.25, 0.1), 0.12, 0.9), (thump(r, 80, 0.2, 0.6), 0.12, 0.8), (debris(r, 0.2, 5, 380), 0.2, 0.4)), 0.6, 0.2)
def gather_empty_c(r):
    dust = stroke(r, 0.65, 700, 4200, 0.6, 0.06)
    return mix(dust * curve(len(dust), (1, 0.6, 0.35, 0.15)), (struck(r, "stone", 520, 0.05, 0.3), 0, 0.5), (debris(r, 0.4, 5, 900), 0.05, 0.35))

def plop(r, f=300): return mix((bubble(r, f, 0.09), 0.012, 0.9), burst(r, 0.05, 350, 3000) * 0.6, (bubble(r, f * 1.9, 0.05), 0.05, 0.4), (thump(r, 130, 0.07, 0.7), 0, 0.4), (rub(r, 0.18, 500, 2800, 1, 0.5), 0.02, 0.25))
def fish_cast_a(r): return mix((whoosh(r, 0.32, 450, 2400, 0.6), 0, 1.0), (creak(r, 0.1, (120, 80), (700, 1500), 0.15), 0.1, 0.2), (plop(r), 0.66, 1.1))
def fish_cast_b(r):
    ticks = np.cumsum(np.geomspace(0.014, 0.055, 18))
    reel = hits(r, lambda r: mix(struck(r, "wood", r.uniform(700, 850), 0.025, 0.4), (burst(r, 0.012, 500, 3500), 0, 0.5)), tuple(ticks))
    return mix((whoosh(r, 0.2, 350, 1500, 0.5), 0, 0.6), (reel, 0.06, 0.6), (plop(r, 230), 0.74, 1.1))
def fish_cast_c(r):
    line = level(filtered(r.standard_normal(samples(0.5)), 900, 3800)) * curve(samples(0.5), (0.2, 1, 0.6, 0.3, 0))
    return room(mix((burst(r, 0.05, 300, 2500), 0, 0.6), (line, 0.02, 0.6), (thump(r, 120, 0.12, 0.4), 0.62, 0.8), (burst(r, 0.12, 350, 2600), 0.62, 0.8), (bubble(r, 170, 0.12), 0.66, 0.9)), 0.9, 0.25)

def fish_bite_a(r): return mix((plop(r, 420), 0, 0.9), (plop(r, 480), 0.13, 0.8), (burst(r, 0.16, 350, 3600), 0.28, 0.9), (bubble(r, 210, 0.13), 0.29, 1.0))
def fish_bite_b(r):
    small = lambda r: mix(struck(r, "bronze", r.uniform(1650, 1780), 0.12, 0.4) * 0.8, (burst(r, 0.015, 900, 4500), 0, 0.5))
    return mix((hits(r, small, (0, 0.07, 0.13, 0.25, 0.31)), 0, 0.8), (creak(r, 0.3, (70, 120), (500, 1100), 0.15), 0.02, 0.35), (plop(r, 350), 0.2, 0.6))
def fish_bite_c(r): return mix((synth._string(147, 0.35, r, 0.6, 0.2, 0.35), 0, 0.9), (synth._string(196, 0.3, r, 0.6, 0.2, 0.3), 0.16, 0.9), (creak(r, 0.35, (60, 150), (420, 950, 1800), 0.12), 0.05, 0.6), (rub(r, 0.25, 500, 3000, 1, 0.5), 0.2, 0.4))

def flap(r, f=190): return mix(burst(r, 0.05, 300, 3200), (thump(r, f * 0.6, 0.08, 0.7), 0, 0.7), (stroke(r, 0.06, 300, 1600, 0.4), 0.02, 0.5))
def fish_catch_a(r): return mix(*[(mix(flap(r), (knock(r, 185), 0, 0.6)), t, v) for t, v in ((0, 1), (0.16, .7), (0.25, .9), (0.44, .8), (0.52, .6), (0.74, .5))], (rub(r, 0.5, 400, 2500, 3, 0.6), 0.1, 0.2))
def fish_catch_b(r): return mix((burst(r, 0.3, 300, 3800), 0, 0.9), (water(r, 0.8, 34, 380, 1300, 0.6), 0.04, 0.6), (flap(r), 0.4, 0.9), (flap(r), 0.51, 0.7), (flap(r), 0.68, 0.8))
def fish_catch_c(r):
    wicker = lambda r: crackle(r, 0.1, 12, 500, 3000)
    return mix((creak(r, 0.25, (80, 140), (500, 1100, 1900), 0.12), 0, 0.5), (thump(r, 95, 0.16, 0.8), 0.22, 1.1), (hits(r, wicker, (0, 0.17, 0.29, 0.46)), 0.22, 0.9), (hits(r, lambda r: flap(r, 140), (0.0, 0.17, 0.29, 0.46)), 0.23, 0.5))


# --- crafts -----------------------------------------------------------------------

def anvil(r, f=760, hard=0.6, weight=1.0):
    """Iron over iron: the anvil is big and its ringing is damped by the piece."""
    return mix(struck(r, "iron", f * r.uniform(0.985, 1.015), 0.38, hard) * 0.7, (struck(r, "blade", f * 1.9, 0.2, hard), 0, 0.18), (thump(r, 105, 0.12, 0.25), 0, weight), (burst(r, 0.03, 600, 5000), 0, 0.6))


def saw(r, seconds): return mix(stroke(r, seconds, 350, 2600, 0.85, 0.3), (creak(r, seconds, (150, 230, 170), (420, 1100, 2100), 0.25), 0, 0.5))
def craft_a(r): return mix((hits(r, lambda r: knock(r, 260, 1.0), (0, 0.24, 0.46)), 0, 1.0), (rub(r, 0.16, 250, 1600, 1, 0.4), 0.58, 0.6), (knock(r, 190, 0.6), 0.76, 0.6))
def craft_b(r): return mix((saw(r, 0.24), 0, 0.8), (saw(r, 0.22), 0.27, 0.7), (stroke(r, 0.24, 700, 3600, 0.4, 0.3), 0.56, 0.6), (knock(r, 300, 0.4), 0.82, 0.6))
def craft_c(r): return mix((creak(r, 0.3, (70, 120, 60), (620, 1350, 2300), 0.12), 0, 0.6), (rub(r, 0.3, 200, 1500, 1, 0.3), 0, 0.6), (hits(r, lambda r: mix(struck(r, "iron", 1150, 0.06, 0.5) * 0.6, thump(r, 140, 0.08, 0.6)), (0.0, 0.14, 0.3)), 0.36, 0.9), (chain(r, 0.12, 5, 1200), 0.78, 0.3))

def craft_smith_a(r): return room(hits(r, lambda r: anvil(r, 690, 0.65, 1.2), (0, 0.4, 0.8)), 0.6, 0.15)
def craft_smith_b(r): return room(mix((anvil(r, 640, 0.6, 1.4), 0, 1.0), (bounce(r, lambda r: anvil(r, 930, 0.4, 0.2), 0.24, 0.17, 3, 0.7), 0, 0.45), (anvil(r, 660, 0.6, 1.4), 0.72, 1.0), (bounce(r, lambda r: anvil(r, 930, 0.4, 0.2), 0.94, 0.12, 2, 0.6), 0, 0.4)), 0.6, 0.15)
def craft_smith_c(r):
    """Red-hot iron is soft: the blow is dull, and the bellows breathe behind."""
    blow = lambda r: mix(thump(r, 88, 0.16, 0.4), (struck(r, "iron", 410, 0.09, 0.4), 0, 0.8), (crackle(r, 0.2, 18, 1200, 5000), 0.01, 0.5))
    return mix((air(r, 0.5, 150, 1100, 0.6), 0, 0.5), (blow(r), 0.0, 1.0), (blow(r), 0.34, 0.9), (air(r, 0.55, 130, 900, 0.5), 0.62, 0.6), (blow(r), 0.7, 1.0))

def craft_quench_a(r): return mix((burst(r, 0.12, 300, 3500), 0, 0.7), (sizzle(r, 1.4, 1300, 6500, 40, (1, 0.8, 0.45, 0.2, 0.05)), 0.01, 0.9), (water(r, 0.6, 20, 260, 800, 0.1), 0.05, 0.4), (struck(r, "iron", 520, 0.2, 0.3), 0, 0.3))
def craft_quench_b(r):
    boil = level(grains(r, 1.3, 95, lambda r: bubble(r, r.uniform(150, 620), r.uniform(0.03, 0.08)), 1.5, 0.75))
    return mix((thump(r, 90, 0.15, 0.6), 0, 0.7), (sizzle(r, 0.35, 900, 5000, 60, (1, 0.6, 0.1)), 0, 0.9), (boil, 0.05, 1.0), (filtered(r.standard_normal(samples(1.2)), 200, 1600) * curve(samples(1.2), (0.6, 0.5, 0.2, 0)), 0.05, 0.5))
def craft_quench_c(r): return mix((burst(r, 0.1, 150, 1200), 0, 0.7), (sizzle(r, 1.5, 380, 1900, 90, (0.6, 1, 0.6, 0.4, 0.1)), 0, 1.0), (air(r, 0.5, 90, 500, 0.2), 0.03, 0.7), (struck(r, "iron", 380, 0.25, 0.2), 0.02, 0.35))

def glass_tap(r, f=1500, seconds=0.12): return mix(struck(r, "glass", f * r.uniform(0.97, 1.03), seconds, 0.3) * 0.7, (burst(r, 0.015, 900, 5000), 0, 0.5))
def craft_alchemy_a(r): return mix((glass_tap(r), 0, 0.6), (grains(r, 1.25, 38, lambda r: bubble(r, r.uniform(380, 900), r.uniform(0.03, 0.07)), 0.8, 0.0), 0.08, 0.8), (air(r, 1.2, 600, 2800, 0.6), 0.1, 0.15), (glass_tap(r, 1150), 1.0, 0.5))
def craft_alchemy_b(r):
    turn = lambda r: mix(stroke(r, 0.24, 350, 2200, 0.9, 0.4), (struck(r, "ceramic", 760, 0.06, 0.2), 0.02, 0.3))
    return mix((hits(r, lambda r: mix(struck(r, "ceramic", 620, 0.1, 0.4), (thump(r, 150, 0.06, 0.5), 0, 0.5)), (0, 0.15)), 0, 0.9), (hits(r, turn, (0, 0.25, 0.5, 0.75)), 0.3, 0.8), (struck(r, "ceramic", 640, 0.14, 0.4), 1.32, 0.6))
def craft_alchemy_c(r):
    """It fills up: the note of the neck goes up; then a rod stirs it."""
    n = samples(0.65)
    pour = sum(filtered(r.standard_normal(n), f * 0.75, f * 1.3) * np.exp(-0.5 * ((np.linspace(0, 4, n) - i) / 0.6) ** 2) for i, f in enumerate((420, 560, 740, 980, 1300)))
    return mix((level(pour) * envelope(n, 0.03, 0.12), 0, 0.8), (water(r, 0.65, 22, 400, 1000, 0.0), 0, 0.4), (hits(r, lambda r: glass_tap(r, 1750, 0.09), (0, 0.11, 0.2, 0.31, 0.41)), 0.78, 0.55), (stroke(r, 0.5, 500, 2000, 0.3), 0.78, 0.2))

def craft_leather_a(r):
    stitch = lambda r: mix(thump(r, 170, 0.07, 0.5), (struck(r, "wood", 480, 0.05, 0.3), 0, 0.6), (stroke(r, 0.25, 700, 3000, 0.5, 0.5), 0.12, 0.6))
    return mix((stitch(r), 0, 1.0), (stitch(r), 0.5, 1.0), (creak(r, 0.15, (80, 120), (650, 1400, 2400), 0.12), 0.88, 0.4))
def craft_leather_b(r): return mix((creak(r, 0.5, (50, 110, 70), (480, 1050, 2000), 0.12), 0, 0.9), (rub(r, 0.45, 180, 1300, 1, 0.4), 0, 0.6), (creak(r, 0.42, (120, 60, 90), (560, 1250, 2300), 0.12), 0.52, 0.8), (rub(r, 0.4, 200, 1500, 1, 0.4), 0.54, 0.6))
def craft_leather_c(r): return mix((hits(r, lambda r: mix(thump(r, 120, 0.1, 0.8), (struck(r, "wood", 300, 0.05, 0.1), 0, 0.5), (burst(r, 0.03, 250, 1800), 0, 0.5)), (0, 0.15, 0.3, 0.45)), 0, 1.0), (stroke(r, 0.32, 400, 2200, 0.8, 0.3), 0.62, 0.7), (thump(r, 100, 0.1, 0.9), 0.95, 0.6))

def craft_tailor_a(r):
    """The shuttle crosses from side to side and the reed presses the thread."""
    throw = lambda r: mix(struck(r, "wood", 520, 0.05, 0.3), (stroke(r, 0.14, 500, 2600, 0.3, 0.4), 0.01, 0.5), (struck(r, "wood", 430, 0.06, 0.3), 0.15, 0.8), (knock(r, 170, 1.0), 0.28, 1.0))
    return mix((throw(r), 0, 1.0), (throw(r), 0.53, 0.95))
def craft_tailor_b(r):
    snip = lambda r: mix(stroke(r, 0.09, 1200, 5200, 0.3, 0.6) * 0.7, (struck(r, "blade", 1150, 0.06, 0.3), 0.08, 0.35), (burst(r, 0.025, 600, 4500), 0.08, 0.8))
    return mix((hits(r, snip, (0, 0.17, 0.33)), 0, 1.0), (stroke(r, 0.34, 500, 3200, 1.0, 0.3), 0.56, 0.8), (rub(r, 0.2, 200, 1400, 1, 0.0), 0.9, 0.5))
def craft_tailor_c(r):
    n = samples(1.15)
    whirr = filtered(r.standard_normal(n), 200, 1300) * (0.45 + 0.55 * np.sin(2 * np.pi * 6.5 * np.arange(n) / SR) ** 2) * envelope(n, 0.1, 0.3)
    return mix((level(whirr), 0, 0.7), (hits(r, lambda r: knock(r, 240, 0.5), (0, 0.31, 0.62, 0.93)), 0, 0.6), (creak(r, 0.9, (22, 34, 26), (520, 1200, 2300)), 0.05, 0.35))

def craft_jewel_a(r): return mix(hits(r, lambda r: stroke(r, 0.11, 1300, 4600, 0.6, 0.4), (0, 0.15, 0.29, 0.44, 0.58)), (air(r, 0.2, 500, 2500, 0.3), 0.76, 0.4), (glass_tap(r, 1900, 0.1), 0.92, 0.3))
def craft_jewel_b(r):
    n = samples(1.0)
    wheel = filtered(r.standard_normal(n), 450, 3200, 1) * (0.5 + 0.5 * np.sin(2 * np.pi * 11 * np.arange(n) / SR) ** 2) * curve(n, (0.3, 1, 0.5, 1, 1, 0.2))
    return mix((level(wheel) * envelope(n, 0.03, 0.12), 0, 0.8), (tone((168, 182), 1.0, 9, (1, .7, .5, .3), 0.05), 0, 0.035), (hits(r, lambda r: knock(r, 150, 0.8), (0, 0.33, 0.66)), 0, 0.4))
def craft_jewel_c(r): return mix((hits(r, lambda r: mix(glass_tap(r, 1250, 0.08), (struck(r, "iron", 1700, 0.035, 0.3), 0, 0.4), (thump(r, 220, 0.04, 0.5), 0, 0.4)), (0, 0.19, 0.38, 0.52)), 0, 0.9), (wood_snap(r, 900) * 0.6, 0.72, 0.8), (grains(r, 0.2, 7, lambda r: glass_tap(r, 1900, 0.04), 1.2, 0.5), 0.75, 0.5))

def nib(r, seconds): return mix(stroke(r, seconds, 1100, 4200, 0.95, 0.25), (burst(r, 0.015, 500, 2500), 0, 0.4))
def craft_scribe_a(r):
    at, out = 0.0, []
    while at < 1.02:
        long = r.uniform(0.04, 0.12)
        out.append((nib(r, long), at, r.uniform(0.5, 1)))
        at += long + r.uniform(0.01, 0.05)
    return mix(*out, (struck(r, "wood", 420, 0.04, 0.1), 1.14, 0.3))
def craft_scribe_b(r):
    sand = level(grains(r, 0.4, 130, lambda r: burst(r, 0.006, 900, 4500), 1.0, 0.4))
    return mix((nib(r, 0.16), 0, 0.8), (nib(r, 0.1), 0.19, 0.7), (nib(r, 0.22), 0.32, 0.9), (sand, 0.6, 0.6), (air(r, 0.26, 400, 2200, 0.3), 1.0, 0.7))
def craft_scribe_c(r): return mix((nib(r, 0.2), 0, 0.7), (nib(r, 0.13), 0.24, 0.6), (paper(r, 0.22, 12), 0.45, 0.6), (thump(r, 85, 0.16, 0.6), 0.78, 1.2), (knock(r, 170, 0.8), 0.78, 0.7), (creak(r, 0.12, (90, 160), (600, 1300), 0.2), 1.0, 0.3))

def cog(r, f=900): return mix(struck(r, "bronze", f * r.uniform(0.97, 1.03), 0.045, 0.4) * 0.7, (burst(r, 0.012, 700, 4500), 0, 0.6), (struck(r, "wood", 380, 0.03, 0.2), 0, 0.4))
def spring(r, f=210, seconds=0.45):
    """A strip of steel that shakes: its notes are not in tune and it trembles."""
    n = samples(seconds)
    shake = 1 + 0.5 * np.sin(2 * np.pi * 21 * np.arange(n) / SR)
    return mix(struck(r, "blade", f, seconds, 0.4) * shake, (creak(r, seconds, (38, 24), (f * 2.7, f * 5.4), 0.06), 0, 0.5))
def craft_engineer_a(r): return mix((hits(r, lambda r: cog(r, 800), tuple(np.arange(8) * 0.065)), 0, 0.9), (spring(r), 0.6, 0.7), (struck(r, "iron", 600, 0.09, 0.5), 0.6, 0.8), (thump(r, 140, 0.1, 0.4), 0.6, 0.7))
def craft_engineer_b(r):
    times = tuple(np.cumsum(np.geomspace(0.15, 0.03, 15)) - 0.15)
    return mix((hits(r, lambda r: cog(r, r.choice((620, 930))), times), 0, 0.9), (rub(r, 0.45, 300, 1800, 2, 0.6), 0.6, 0.35), (struck(r, "bronze", 330, 0.2, 0.4), 1.0, 0.6), (thump(r, 120, 0.12, 0.4), 1.0, 0.7))
def craft_engineer_c(r): return mix((creak(r, 0.2, (70, 130), (900, 1900, 3000), 0.1), 0, 0.5), (creak(r, 0.2, (80, 140), (900, 1900, 3000), 0.1), 0.25, 0.5), (hits(r, lambda r: mix(struck(r, "iron", 1050, 0.06, 0.5), (thump(r, 190, 0.05, 0.4), 0, 0.7)), (0, 0.13, 0.26)), 0.52, 0.9), (chain(r, 0.12, 4, 900), 0.95, 0.4))

def craft_cook_a(r): return mix((struck(r, "iron", 330, 0.25, 0.3), 0, 0.45), (thump(r, 130, 0.1, 0.6), 0, 0.5), (sizzle(r, 1.4, 900, 5000, 130, (0.7, 1, 0.8, 0.6, 0.3)), 0.02, 0.9))
def craft_cook_b(r):
    pot = level(grains(r, 1.35, 70, lambda r: bubble(r, r.uniform(140, 420), r.uniform(0.05, 0.1)), 1.0, 0.1))
    return mix((pot, 0, 0.9), (rub(r, 1.2, 200, 1100, 3, 0.4), 0.05, 0.4), (hits(r, lambda r: mix(struck(r, "wood", 420, 0.07, 0.2), (struck(r, "iron", 260, 0.14, 0.1), 0, 0.5)), (0, 0.5, 1.0)), 0.02, 0.7))
def craft_cook_c(r): return mix((hits(r, lambda r: mix(knock(r, 330, 0.5), (burst(r, 0.03, 700, 4000), 0, 0.6)), (0, 0.13, 0.25, 0.37)), 0, 1.0), (stroke(r, 0.14, 700, 3200, 0.5), 0.5, 0.5), (sizzle(r, 0.75, 1000, 5000, 110, (1, 0.8, 0.6, 0.2)), 0.63, 1.5))

def craft_done_a(r): return mix((anvil(r, 700, 0.5, 1.0), 0, 0.8), (struck(r, "blade", 520, 0.75, 0.3), 0.18, 0.45), (struck(r, "iron", 1040, 0.4, 0.3), 0.18, 0.4), (thump(r, 120, 0.08, 0.6), 0.18, 0.5))
def craft_done_b(r): return mix((air(r, 0.22, 450, 2400, 0.35), 0, 0.8), (rub(r, 0.3, 300, 1900, 2, 0.1), 0.24, 0.7), (knock(r, 185, 1.0), 0.6, 1.1), (struck(r, "iron", 900, 0.12, 0.2), 0.61, 0.25))
def craft_done_c(r): return mix((knock(r, 220, 0.8), 0, 0.6), (notes(r, synth.lute, ((57, 0.05, 0.8), (62, 0.16, 0.8), (66, 0.27, 0.9)), 0.3), 0, 0.9))

def craft_fail_a(r): return mix((creak(r, 0.2, (60, 200), (380, 850, 1700), 0.12), 0, 0.6), (wood_snap(r, 230), 0.19, 1.2), (bounce(r, lambda r: knock(r, 280, 0.3), 0.34, 0.13, 3), 0, 0.6))
def craft_fail_b(r): return mix((struck(r, "iron", 330, 0.14, 0.4), 0, 0.8), (spring(r, 150, 0.22), 0.02, 0.4), (thump(r, 100, 0.12, 0.5), 0, 0.7), (bounce(r, lambda r: struck(r, "iron", r.uniform(430, 520), 0.09, 0.3), 0.26, 0.16, 4, 0.62), 0, 0.8))
def craft_fail_c(r):
    shard = lambda r: struck(r, "ceramic", r.uniform(900, 2300), r.uniform(0.03, 0.08), 0.5)
    return mix((burst(r, 0.07, 500, 4800), 0, 0.9), (struck(r, "ceramic", 480, 0.12, 0.5), 0, 0.9), (thump(r, 140, 0.08, 0.5), 0, 0.6), (grains(r, 0.6, 20, shard, 1.6, 0.6), 0.02, 0.8))

def craft_skill_up_a(r): return mix((anvil(r, 740, 0.4, 0.8), 0, 0.5), (notes(r, synth.dulcimer, ((62, 0.0, 0.7), (69, 0.13, 0.8)), 0.25), 0.1, 1.0))
def craft_skill_up_b(r): return notes(r, synth.lute, ((50, 0, 0.8), (57, 0.0, 0.6), (62, 0.12, 0.7), (64, 0.24, 0.7), (69, 0.36, 0.9)), 0.3)
def craft_skill_up_c(r): return mix((thump(r, 90, 0.16, 0.6), 0, 1.0), (knock(r, 180, 0.8), 0, 0.7), (synth.horn(196, 0.5, r), 0.14, 0.55), (synth.horn(294, 0.45, r), 0.2, 0.5))

def smelt_a(r):
    bellows = lambda r: mix(air(r, 0.5, 140, 1300, 0.5), (creak(r, 0.3, (40, 60), (380, 900, 1700), 0.12), 0.02, 0.25))
    return mix((bellows(r), 0, 0.9), (bellows(r), 0.72, 1.0), (crackle(r, 1.6, 55, 700, 4500, 0.9), 0, 0.7), (air(r, 1.6, 80, 420, 0.5), 0, 0.6))
def smelt_b(r):
    """Liquid metal: thick, slow bubbles, and the mould that hisses."""
    flow = level(grains(r, 1.1, 60, lambda r: bubble(r, r.uniform(90, 260), r.uniform(0.06, 0.12)), 0.9, 0.1))
    return mix((struck(r, "iron", 300, 0.2, 0.3), 0, 0.5), (flow, 0.05, 0.8), (level(rub(r, 1.1, 120, 1000, 1, 0.6)), 0.05, 0.6), (sizzle(r, 0.8, 900, 4800, 60, (0.4, 1, 0.5, 0.1)), 0.8, 0.45))
def smelt_c(r): return room(mix((struck(r, "iron", 240, 0.3, 0.4), 0, 0.8), (thump(r, 75, 0.2, 0.5), 0, 0.8), (air(r, 1.25, 70, 900, 0.25), 0.12, 1.0), (crackle(r, 1.1, 16, 300, 2500, 1.0), 0.15, 0.5), (struck(r, "iron", 215, 0.4, 0.5), 1.35, 0.9), (thump(r, 68, 0.22, 0.4), 1.35, 1.0)), 0.7, 0.18)


# --- things of the world ------------------------------------------------------------

def chest_open_a(r): return mix((knock(r, 260, 0.5), 0, 0.6), (creak(r, 0.72, (24, 44, 62, 90), (360, 820, 1700)), 0.08, 1.0), (knock(r, 170, 0.8), 0.82, 0.6))
def chest_open_b(r): return mix((struck(r, "iron", 720, 0.08, 0.5), 0, 0.9), (chain(r, 0.2, 6, 1000), 0.05, 0.5), (struck(r, "iron", 480, 0.12, 0.4), 0.27, 0.8), (squeak(r, (430, 620), 0.32, 0.25, 0.8), 0.36, 0.35), (rub(r, 0.35, 300, 1800, 1, 0.6), 0.35, 0.4), (struck(r, "iron", 380, 0.14, 0.4), 0.76, 0.7), (thump(r, 110, 0.12, 0.5), 0.76, 0.8))
def chest_open_c(r): return room(mix((thump(r, 78, 0.16, 0.8), 0, 0.8), (rub(r, 0.4, 100, 800, 1, 0.5), 0, 0.7), (air(r, 0.7, 300, 2000, 0.4), 0.2, 0.7), (grains(r, 0.4, 7, lambda r: struck(r, "bronze", r.uniform(900, 1500), 0.08, 0.2), 1.0, 0.4), 0.42, 0.3)), 0.8, 0.25)
def chest_close_a(r): return mix((creak(r, 0.18, (80, 40), (360, 820, 1700)), 0, 0.6), (knock(r, 150, 1.2), 0.18, 1.2), (knock(r, 260, 0.3), 0.27, 0.3))
def chest_close_b(r): return mix((struck(r, "iron", 360, 0.14, 0.5), 0.02, 0.8), (thump(r, 95, 0.15, 0.4), 0.02, 1.1), (chain(r, 0.12, 4, 1000), 0.1, 0.4), (struck(r, "iron", 720, 0.08, 0.5), 0.28, 0.9), (burst(r, 0.02, 600, 4000), 0.28, 0.5))
def chest_close_c(r): return room(mix((air(r, 0.14, 250, 1500, 0.7), 0, 0.5), (thump(r, 60, 0.28, 0.6), 0.12, 1.3), (struck(r, "hollow_wood", 105, 0.2, 0.1), 0.12, 0.8), (burst(r, 0.08, 150, 1400), 0.12, 0.6)), 0.8, 0.25)

def barrel_break_a(r):
    stave = lambda r: struck(r, "hollow_wood", r.uniform(230, 520), r.uniform(0.06, 0.12), 0.35)
    return mix((thump(r, 85, 0.18, 0.3), 0, 1.0), (wood_snap(r, 300), 0, 1.0), (struck(r, "iron", 420, 0.25, 0.4), 0.04, 0.4), (grains(r, 0.65, 11, stave, 1.5, 0.5), 0.05, 1.0))
def barrel_break_b(r): return mix((hits(r, lambda r: wood_snap(r, r.uniform(400, 700)), (0, 0.06, 0.15)), 0, 1.0), (crackle(r, 0.5, 60, 600, 4500, 1.5), 0.02, 0.9), (grains(r, 0.45, 7, lambda r: struck(r, "iron", r.uniform(1500, 2400), 0.04, 0.4), 1.0, 0.4), 0.15, 0.35), (knock(r, 210, 0.6), 0.0, 0.6))
def barrel_break_c(r): return mix((knock(r, 120, 1.4), 0, 1.0), (wood_snap(r, 260), 0.01, 0.6), (burst(r, 0.35, 250, 3000), 0.07, 0.8), (water(r, 0.65, 42, 220, 850, 0.3), 0.08, 0.8), (knock(r, 260, 0.4), 0.42, 0.4))

def pulley(r, seconds, turns):
    return mix(*[(squeak(r, (r.uniform(520, 600), r.uniform(700, 800)), 0.2, 0.2, 0.9), t, r.uniform(0.6, 1)) for t in np.linspace(0, seconds, turns)])
def well_a(r): return mix((pulley(r, 0.75, 4), 0, 0.4), (rub(r, 0.9, 250, 1500, 4, 0.6), 0, 0.5), (knock(r, 170, 0.8), 1.05, 0.9), (water(r, 0.45, 20, 280, 900, 0.5), 1.07, 0.8))
def well_b(r):
    rope = creak(r, 1.2, (60, 110, 70, 120, 80), (450, 850, 1500), 0.2)
    return room(mix((burst(r, 0.12, 250, 2400), 0, 0.7), (water(r, 0.35, 18, 200, 650, 0.3), 0.01, 0.8), (rope, 0.2, 0.45), (grains(r, 1.0, 13, lambda r: bubble(r, r.uniform(650, 1300), 0.06), 1.0, 0.3), 0.4, 0.55), (knock(r, 210, 0.5), 1.35, 0.6)), 1.0, 0.3)
def well_c(r): return room(mix((hits(r, lambda r: mix(struck(r, "wood", 360, 0.05, 0.4), (struck(r, "iron", 620, 0.05, 0.4), 0, 0.5)), tuple(np.arange(9) * 0.1)), 0, 0.8), (chain(r, 0.9, 16, 800), 0, 0.3), (thump(r, 95, 0.2, 0.5), 1.0, 0.9), (burst(r, 0.3, 200, 1800), 1.0, 1.0), (water(r, 0.4, 14, 170, 480, 0.1), 1.03, 0.8)), 1.3, 0.35, 2600)

def mailbox_a(r): return mix((struck(r, "iron", 860, 0.1, 0.4), 0, 0.6), (squeak(r, (760, 980), 0.12, 0.3, 0.8), 0.04, 0.3), (paper(r, 0.2, 14), 0.16, 0.9), (struck(r, "iron", 560, 0.13, 0.4), 0.4, 0.8), (thump(r, 170, 0.06, 0.5), 0.4, 0.6))
def mailbox_b(r): return mix((knock(r, 340, 0.4), 0, 0.8), (creak(r, 0.14, (50, 90), (600, 1300, 2300)), 0.05, 0.5), (hits(r, lambda r: paper(r, 0.12, 9), (0, 0.1, 0.2)), 0.18, 0.9))
def mailbox_c(r): return mix((stroke(r, 0.16, 700, 3600, 0.4, 0.5), 0, 0.6), (thump(r, 160, 0.06, 0.9), 0.17, 0.6), (paper(r, 0.08, 6), 0.17, 0.7), (struck(r, "bronze", 1180, 0.35, 0.2), 0.24, 0.5), (burst(r, 0.015, 800, 4000), 0.24, 0.4))

def sign_read_a(r): return mix((creak(r, 0.32, (30, 55, 35), (420, 980, 1900)), 0, 0.9), (knock(r, 290, 0.5), 0.02, 0.5), (rub(r, 0.15, 350, 1800, 1, 0.2), 0.22, 0.4))
def sign_read_b(r): return mix((paper(r, 0.16, 12), 0, 0.9), (stroke(r, 0.22, 800, 3400, 0.3, 0.4), 0.15, 0.7), (knock(r, 380, 0.3), 0.3, 0.35))
def sign_read_c(r): return mix((knock(r, 250, 0.6), 0, 0.8), (chain(r, 0.35, 9, 1050), 0.03, 0.6), (creak(r, 0.2, (60, 40), (800, 1700), 0.08), 0.12, 0.25))

def training_dummy_a(r): return mix(knock(r, 165, 1.0), (crackle(r, 0.2, 34, 700, 3800, 1.5), 0, 0.8), (burst(r, 0.08, 300, 2200), 0, 0.6))
def training_dummy_b(r): return mix(thump(r, 82, 0.2, 0.7), (burst(r, 0.07, 150, 1300), 0, 0.8), (rub(r, 0.2, 400, 2300, 1, 1.0), 0.03, 0.45))
def training_dummy_c(r): return mix((struck(r, "wood", 340, 0.08, 0.4), 0, 1.0), (thump(r, 120, 0.09, 0.5), 0, 0.7), (creak(r, 0.26, (85, 50, 26), (520, 1150, 2200)), 0.05, 0.6))

def whisper(r, seconds):
    """Someone speaks without voice: only the air of each syllable."""
    out, at = [], 0.0
    while at < seconds - 0.08:
        long = r.uniform(0.07, 0.16)
        mouth = r.uniform(500, 1100)
        out.append((mix(air(r, long, mouth, mouth * 1.5, 0.3), (air(r, long, mouth * 2.4, mouth * 3.2, 0.3), 0, 0.7)), at, r.uniform(0.5, 1)))
        at += long * 0.85
    return mix(*out)


def shrine_touch_a(r):
    n = samples(1.3)
    hum = tone((87, 98), 1.3, 3, (1, .8, .6, .5, .3, .2), 0.25) * (1 + 0.25 * np.sin(2 * np.pi * 5 * np.arange(n) / SR))
    return room(mix((struck(r, "stone", 230, 0.12, 0.2), 0, 0.8), (thump(r, 90, 0.15, 0.8), 0, 0.6), (hum, 0.05, 0.4), (level(rub(r, 1.0, 100, 900, 1, 0.8)), 0.1, 0.4), (crackle(r, 0.6, 9, 500, 3000), 0.3, 0.3)), 1.2, 0.3)
def shrine_touch_b(r): return mix((thump(r, 130, 0.09, 0.9), 0, 0.5), (struck(r, "bronze", 262, 1.5, 0.1), 0.01, 0.9), (struck(r, "bronze", 264.5, 1.5, 0.1), 0.01, 0.5), (stroke(r, 0.8, 350, 1500, 0.3, 0.5), 0.15, 0.2))
def shrine_touch_c(r):
    sung = mix(*[(synth.choir(f, 0.8, r), t, 1.0) for f, t in ((110, 0), (165, 0.12))])
    return fit(room(mix((burst(r, 0.12, 150, 1200), 0, 0.5), (struck(r, "stone", 300, 0.08, 0.2), 0, 0.5), (level(sung), 0.05, 0.7), (whisper(r, 1.0), 0.1, 0.35)), 1.6, 0.4, 2600), 2.2, 0.6)

def inhale(r, seconds, low=500, high=2200): return air(r, seconds, low, high, 0.8)
def gravestone_a(r): return mix((level(rub(r, 0.75, 120, 1100, 3, 0.9)), 0, 0.9), (crackle(r, 0.8, 55, 250, 2000, 1.0), 0, 0.7), (thump(r, 80, 0.16, 0.8), 0.72, 0.7), (inhale(r, 0.45), 0.8, 0.7), (air(r, 0.4, 350, 1400, 0.15), 1.27, 0.5))
def gravestone_b(r):
    toll = filtered(synth.bell(220, 0.3, r, 1.5), 90, 1800)
    slab = level(stroke(r, 0.55, 80, 1100, 0.7, 0.05))
    return fit(room(mix((slab, 0, 0.9), (struck(r, "stone", 210, 0.16, 0.3), 0.52, 0.9), (thump(r, 62, 0.25, 0.4), 0.52, 1.0), (level(toll), 0.6, 0.5)), 1.4, 0.35, 2400), 2.2, 0.6)
def gravestone_c(r):
    beat = mix(thump(r, 66, 0.16, 0.9), (thump(r, 58, 0.16, 0.9), 0.17, 0.8))
    return mix((swell(air(r, 0.85, 250, 1700, 0.9), 0.5), 0, 0.6), (backwards(whisper(r, 0.75)), 0, 0.7), (beat, 0.86, 1.2), (beat, 1.3, 0.8), (air(r, 0.45, 450, 1800, 0.2), 0.9, 0.5))

def trap_set_a(r): return mix((creak(r, 0.2, (60, 130), (700, 1500, 2600), 0.08), 0, 0.6), (spring(r, 260, 0.2), 0.05, 0.3), (struck(r, "iron", 680, 0.09, 0.6), 0.24, 1.0), (thump(r, 170, 0.07, 0.3), 0.24, 0.7), (struck(r, "iron", 1100, 0.04, 0.4), 0.32, 0.4))
def trap_set_b(r): return room(mix((level(rub(r, 0.16, 120, 1300, 1, 0.9)), 0, 0.7), (struck(r, "stone", 310, 0.09, 0.4), 0.14, 1.0), (thump(r, 85, 0.13, 0.5), 0.14, 0.9), (struck(r, "stone", 800, 0.03, 0.5), 0.3, 0.5)), 0.7, 0.22)
def trap_set_c(r): return mix((creak(r, 0.36, (50, 90, 170), (420, 880, 1600), 0.18), 0, 0.9), (rub(r, 0.3, 300, 1800, 1, 0.7), 0, 0.4), (struck(r, "wood", 460, 0.07, 0.4), 0.37, 0.9), (synth._string(110, 0.2, r, 0.5, 0.2, 0.2), 0.37, 0.4))

def trap_fire_a(r): return mix((spring(r, 240, 0.14), 0, 0.5), (struck(r, "iron", 520, 0.2, 0.9), 0.03, 1.0), (struck(r, "blade", 760, 0.28, 0.7), 0.03, 0.5), (thump(r, 95, 0.14, 0.2), 0.03, 1.1), (chain(r, 0.3, 9, 950, 1.4), 0.09, 0.5))
def trap_fire_b(r):
    spike = lambda r: mix(stroke(r, 0.09, 900, 4500, 0.2, 0.2) * 0.8, (struck(r, "blade", r.uniform(820, 1100), 0.16, 0.5), 0.01, 0.5))
    return room(mix((struck(r, "stone", 420, 0.05, 0.6), 0, 0.7), (hits(r, spike, (0, 0.025, 0.05, 0.085)), 0.01, 0.9), (thump(r, 120, 0.12, 0.3), 0.04, 0.8)), 0.6, 0.2)
def trap_fire_c(r): return room(mix((chain(r, 0.13, 9, 1000), 0, 0.6), (struck(r, "iron", 235, 0.4, 0.6), 0.12, 1.0), (thump(r, 60, 0.25, 0.2), 0.12, 1.3), (hits(r, lambda r: struck(r, "iron", 390, 0.14, 0.4), (0, 0.09, 0.16)), 0.17, 0.4)), 0.9, 0.22)


def peep(r, f, seconds):
    """A little throat: it has air and a second note, it is not a flute."""
    n = samples(seconds)
    line = curve(n, f) * (1 + 0.025 * np.sin(2 * np.pi * 47 * np.arange(n) / SR))
    phase = 2 * np.pi * np.cumsum(line) / SR
    breath = level(filtered(r.standard_normal(n), min(f) * 0.8, max(f) * 1.2)) * 0.5
    return (np.sin(phase) + 0.25 * np.sin(2 * phase) + breath) * envelope(n, seconds * 0.15, seconds * 0.5)


def wings(r, count, rate=0.045): return hits(r, lambda r: mix(burst(r, 0.035, 250, 2200), (thump(r, 180, 0.03, 0.9), 0, 0.3)), tuple(np.arange(count) * rate))
def cage(r): return struck(r, "iron", r.uniform(1300, 1900), 0.07, 0.3)
def canary_a(r):
    trill = mix(*[(peep(r, (2900 + 90 * (i % 3), 3700, 3000), 0.04), i * 0.052, 0.6 + 0.4 * (i % 2)) for i in range(11)])
    return mix((trill, 0, 0.7), (wings(r, 7), 0.45, 0.8), (peep(r, (3600, 2700), 0.09), 0.66, 0.6))
def canary_b(r): return mix((wings(r, 14, 0.05), 0, 1.0), (hits(r, cage, (0.0, 0.16, 0.3, 0.52)), 0.02, 0.45), (peep(r, (2600, 3500, 2500), 0.08), 0.12, 0.4), (peep(r, (2700, 3600, 2500), 0.08), 0.42, 0.4))
def canary_c(r): return mix(*[(peep(r, (2300, 3400, 2000 - 120 * i), 0.13), i * 0.22, 1 - 0.12 * i) for i in range(4)], (wings(r, 5), 0.12, 0.7), (wings(r, 4), 0.55, 0.6), (cage(r), 0.05, 0.3), (creak(r, 0.4, (18, 26), (900, 1900), 0.08), 0.3, 0.2))


VERSIONS = {
    "gather_ore": {"A": ("Pico hondo con esquirlas", gather_ore_a), "B": ("Cincel y maza", gather_ore_b), "C": ("Un golpe, la veta canta", gather_ore_c)},
    "gather_ore_done": {"A": ("Piedras que rebotan", gather_ore_done_a), "B": ("Cae un bloque entero", gather_ore_done_b), "C": ("Pepitas al zurrón", gather_ore_done_c)},
    "gather_herb": {"A": ("Tallo que se parte", gather_herb_a), "B": ("Arrancada de raíz", gather_herb_b), "C": ("Corte de hoz", gather_herb_c)},
    "gather_skin": {"A": ("Cuchillo a tirones cortos", gather_skin_a), "B": ("Piel que se despega", gather_skin_b), "C": ("Rascador sobre el cuero", gather_skin_c)},
    "gather_empty": {"A": ("Se desmorona en tierra", gather_empty_a), "B": ("Se quiebra y queda hueco", gather_empty_b), "C": ("Solo cae polvo", gather_empty_c)},
    "fish_cast": {"A": ("Caña que silba", fish_cast_a), "B": ("Carrete de madera", fish_cast_b), "C": ("Lejos, con plomo", fish_cast_c)},
    "fish_bite": {"A": ("Corcho que se hunde", fish_bite_a), "B": ("Cascabel en la caña", fish_bite_b), "C": ("Sedal que se tensa", fish_bite_c)},
    "fish_catch": {"A": ("Coletazos en la barca", fish_catch_a), "B": ("Salta del agua", fish_catch_b), "C": ("Cae en el cesto", fish_catch_c)},
    "craft": {"A": ("Mazo de madera", craft_a), "B": ("Sierra y cepillo", craft_b), "C": ("Cuero y remaches", craft_c)},
    "craft_smith": {"A": ("Tres martillazos", craft_smith_a), "B": ("Golpe y repique", craft_smith_b), "C": ("Hierro blando y fuelle", craft_smith_c)},
    "craft_quench": {"A": ("Siseo largo de vapor", craft_quench_a), "B": ("Cubo que borbotea", craft_quench_b), "C": ("Temple en aceite, oscuro", craft_quench_c)},
    "craft_alchemy": {"A": ("Matraz que burbujea", craft_alchemy_a), "B": ("Mortero", craft_alchemy_b), "C": ("Verter y remover", craft_alchemy_c)},
    "craft_leather": {"A": ("Punzón e hilo", craft_leather_a), "B": ("Cuero que cruje al doblarse", craft_leather_b), "C": ("Mazo sobre cuero", craft_leather_c)},
    "craft_tailor": {"A": ("Telar", craft_tailor_a), "B": ("Tijeras y tela rasgada", craft_tailor_b), "C": ("Rueca que gira", craft_tailor_c)},
    "craft_jewel": {"A": ("Lima fina", craft_jewel_a), "B": ("Muela de pedal", craft_jewel_b), "C": ("Cincel y gema que salta", craft_jewel_c)},
    "craft_scribe": {"A": ("Pluma con prisa", craft_scribe_a), "B": ("Pluma, arena y soplido", craft_scribe_b), "C": ("Firma y sello", craft_scribe_c)},
    "craft_engineer": {"A": ("Trinquete y muelle", craft_engineer_a), "B": ("Engranajes que aceleran", craft_engineer_b), "C": ("Tornillo y martillito", craft_engineer_c)},
    "craft_cook": {"A": ("Sartén con manteca", craft_cook_a), "B": ("Olla y cucharón", craft_cook_b), "C": ("Cuchillo y a la sartén", craft_cook_c)},
    "craft_done": {"A": ("Último golpe, hierro que canta", craft_done_a), "B": ("Soplar, frotar y a la mesa", craft_done_b), "C": ("Tres notas de laúd", craft_done_c)},
    "craft_fail": {"A": ("Madera que se parte", craft_fail_a), "B": ("Hierro que se tuerce y cae", craft_fail_b), "C": ("Vasija hecha añicos", craft_fail_c)},
    "craft_skill_up": {"A": ("Yunque y salterio", craft_skill_up_a), "B": ("Laúd que sube", craft_skill_up_b), "C": ("Sello del gremio y cuernos", craft_skill_up_c)},
    "smelt": {"A": ("Fuelle y brasas", smelt_a), "B": ("Metal que corre al molde", smelt_b), "C": ("Boca de horno que ruge", smelt_c)},
    "chest_open": {"A": ("Madera vieja que cruje", chest_open_a), "B": ("Herrajes de hierro", chest_open_b), "C": ("Tapa pesada y suspiro", chest_open_c)},
    "chest_close": {"A": ("Madera vieja que cruje", chest_close_a), "B": ("Herrajes de hierro", chest_close_b), "C": ("Tapa pesada y suspiro", chest_close_c)},
    "barrel_break": {"A": ("Duelas y aro que caen", barrel_break_a), "B": ("Caja de tablas con clavos", barrel_break_b), "C": ("Barril lleno que revienta", barrel_break_c)},
    "well": {"A": ("Polea que chirría", well_a), "B": ("Cubo que sube goteando", well_b), "C": ("Manivela, cubo al fondo", well_c)},
    "mailbox": {"A": ("Tapa de chapa y carta", mailbox_a), "B": ("Portezuela con papeles", mailbox_b), "C": ("Ranura y campanilla", mailbox_c)},
    "sign_read": {"A": ("Tablón que cruje", sign_read_a), "B": ("Papel que se alisa", sign_read_b), "C": ("Cartel colgado de cadenas", sign_read_c)},
    "training_dummy": {"A": ("Paja y poste", training_dummy_a), "B": ("Saco de arena", training_dummy_b), "C": ("Muñeco que gira", training_dummy_c)},
    "shrine_touch": {"A": ("Piedra que vibra", shrine_touch_a), "B": ("Cuenco de bronce", shrine_touch_b), "C": ("Voces bajo la piedra", shrine_touch_c)},
    "gravestone": {"A": ("Tierra removida y aliento", gravestone_a), "B": ("Losa y campana lejana", gravestone_b), "C": ("Susurro y latido", gravestone_c)},
    "trap_set": {"A": ("Muelle de acero", trap_set_a), "B": ("Losa que se hunde", trap_set_b), "C": ("Cuerda tensa", trap_set_c)},
    "trap_fire": {"A": ("Cepo con cadena", trap_fire_a), "B": ("Pinchos que saltan", trap_fire_b), "C": ("Cae una reja", trap_fire_c)},
    "canary": {"A": ("Trino rápido y aleteo", canary_a), "B": ("Aletea contra la jaula", canary_b), "C": ("Píos de alarma", canary_c)},
}
