"""Versions of the family movimiento: steps, swimming, mounts, trips and doors.

The steps are three pairs of feet on the same grounds: A a heavy boot (heel and
toe), B a light shoe (almost one contact), C a worn sole (more ground than foot).
"""
import numpy as np

import synth
from ambiences import bird, drop, murmur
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


def creak(r, seconds, rates, body=(420, 950, 1900), narrow=0.07):
    """Something that sticks and slips: each little jump rings in its body.
    rates: jumps per second from start to end. Low body, a door; high, leather."""
    n = samples(seconds)
    knots = 1 + 0.22 * r.standard_normal(max(4, int(seconds * 18)))
    phase = np.cumsum(curve(n, rates) * np.clip(curve(n, knots), 0.4, 1.7)) / SR
    jumps = np.nonzero(np.diff(np.floor(phase)) > 0)[0]
    x = np.zeros(n)
    x[jumps] = r.uniform(0.35, 1, len(jumps))
    shape = [f * r.uniform(0.95, 1.05) for f in body]

    def gain(hz):
        return synth.band(180, 5000)(hz) * (0.12 + sum(np.exp(-0.5 * ((hz - f) / (f * narrow)) ** 2) / (1 + 0.4 * i) for i, f in enumerate(shape)))
    x = synth.spectrum_filter(synth.padded(x, 4000), gain)[:n]
    return x / (np.abs(x).max() + 1e-9) * envelope(n, min(0.03, seconds / 5), seconds * 0.3)


def grind(r, seconds, low=70, high=1400, jerks=26):
    """Stone dragged over stone: it advances in jerks and crumbles."""
    n = samples(seconds)
    push_ = curve(n, np.abs(r.standard_normal(max(5, int(seconds * jerks)))) ** 0.8 + 0.25)
    x = filtered(r.standard_normal(n), low, high, 1) * push_
    grit = crackle(r, seconds, int(seconds * 45), 500, 3500, 1.0)
    return (x / (np.abs(x).max() + 1e-9) + grit * 0.35) * envelope(n, 0.03, seconds * 0.25)


def latch(r, f=850, gap=0.05):
    """A bolt of iron: it lets go and it stops."""
    return mix(struck(r, "iron", f * 1.3, 0.05, 0.6) * 0.6, (struck(r, "iron", f, 0.09, 0.5), gap, 1.0), (thump(r, 190, 0.06, 0.4), gap, 0.7))


def slam(r, f=70, wood=170, seconds=0.35):
    """A door that reaches its frame."""
    return mix(thump(r, f, seconds, 0.4), (struck(r, "hollow_wood", wood, seconds * 0.6, 0.15), 0, 0.7), (burst(r, 0.07, 200, 2200), 0, 0.6))


def chain(r, seconds, count, f=1300, bunch=1.0):
    return grains(r, seconds, count, lambda r: struck(r, "iron", f * r.uniform(0.75, 1.5), r.uniform(0.04, 0.1), 0.5), bunch, 0.3)


def breath(r, seconds, points, wide=0.35, top=0.4):
    """Air through a mouth or a gallery: points, where its colour goes (Hz)."""
    n = samples(seconds)
    x, at = np.zeros(n), np.linspace(0, 1, n)
    for i, f in enumerate(points):
        part = filtered(r.standard_normal(n), f * (1 - wide), f * (1 + wide), 2)
        x += part / np.sqrt((part ** 2).mean()) * np.clip(1 - np.abs(at * (len(points) - 1) - i), 0, 1)
    return x * 0.3 * envelope(n, seconds * top, seconds * (1 - top) * 0.95)


def snort(r, seconds=0.45):
    """A horse blows: the lips flap in the air that comes out."""
    n = samples(seconds)
    flap = 0.35 + 0.65 * np.abs(np.sin(np.pi * np.cumsum(curve(n, (30, 24, 17))) / SR + r.random())) ** 0.6
    x = filtered(r.standard_normal(n), 250, 2600, 1.5) + 0.7 * filtered(r.standard_normal(n), 500, 900)
    return x * flap * envelope(n, 0.03, seconds * 0.65)


def leather(r, seconds, tight=1.0):
    return mix(creak(r, seconds, (55 * tight, 120 * tight, 70 * tight), (620, 1350, 2500), 0.12), (rub(r, seconds, 300, 2200, 1, 0.5), 0, 0.3))


def drips(r, seconds, count):
    return grains(r, seconds, count, lambda r: bubble(r, r.uniform(700, 1500), r.uniform(0.03, 0.07)), 1.3, 0.5)


def away(x, end=0.12):
    """It leaves: lower and darker little by little."""
    n = len(x)
    far = np.linspace(0, 1, n)
    return (x * (1 - far) ** 1.3 + filtered(x, 60, 900) * far) * (1 - (1 - end) * far)


# --- steps: what each ground answers. size: how much of it moves ----------------

def _grass(r, size): return mix(rub(r, 0.1 * size, 450, 3000, 1, 0.35), (crackle(r, 0.1 * size, 5, 700, 3200), 0, 0.35))
def _dirt(r, size): return mix(burst(r, 0.09 * size, 140, 1300), (crackle(r, 0.1 * size, int(9 * size), 400, 2600), 0.004, 0.5))
def _stone(r, size): return mix(struck(r, "stone", r.uniform(520, 640), 0.05, 0.25) * 0.8, burst(r, 0.035, 400, 3200), (crackle(r, 0.09 * size, int(7 * size), 900, 3800), 0.008, 0.3))
def _wood(r, size): return mix(struck(r, "hollow_wood", r.uniform(165, 205), 0.13, 0.12), (burst(r, 0.05, 250, 1800), 0, 0.6))
def _water(r, size): return mix(water(r, 0.22 * size, int(18 * size), 260, 1100, 1.6) * 0.5, (burst(r, 0.1, 250, 2400), 0, 0.8))
def _leaves(r, size): return mix(crackle(r, 0.15 * size, int(34 * size), 700, 4500, 1.3), (rub(r, 0.13 * size, 600, 3500, 1, 0.8), 0, 0.35))
def _ice(r, size): return mix(struck(r, "glass", r.uniform(820, 980), 0.045, 0.35) * 0.55, (struck(r, "stone", 1250, 0.03, 0.4), 0, 0.6), (crackle(r, 0.09 * size, int(6 * size), 1500, 5000), 0.006, 0.4))


def _sand(r, size):
    x = rub(r, 0.14 * size, 500, 2800, 1, 1.0)
    return mix(x, (crackle(r, 0.14 * size, int(26 * size), 900, 3600, 1.0), 0, 0.3))


def _snow(r, size):
    """It packs under the sole: many little collapses, closer and closer together."""
    n = samples(0.17 * size)
    pack = creak(r, 0.17 * size, (90, 160, 230), (520, 1100, 1900), 0.3)
    return mix(pack * 0.7, (filtered(r.standard_normal(n), 350, 2300) * np.abs(pack) * envelope(n, 0.004, 0.05), 0, 1.6), (burst(r, 0.06, 150, 900), 0, 0.5))


def _mud(r, size):
    """It gives way, and then sucks at the sole until it lets go."""
    wet = rub(r, 0.1 * size, 130, 900, 1, 0.8)
    suck = mix(*[(bubble(r, r.uniform(170, 320), r.uniform(0.04, 0.07)), i * 0.022 * size, 0.7 + 0.1 * i) for i in range(3)])
    return mix(wet * 1.2, (suck, 0.085 * size, 0.6), (burst(r, 0.025, 400, 2200), 0.15 * size, 0.35))


def _metal(r, size): return mix(struck(r, "bronze", r.uniform(400, 470), 0.13 + 0.05 * size, 0.2) * 0.6, (thump(r, 170, 0.08, 0.3), 0, 0.7), (burst(r, 0.03, 500, 3500), 0, 0.5))


def _flesh(r, size):
    gives = tone((260, 120), 0.1 * size, 0.1, (1, .6, .4, .2)) * 0.5
    return mix(gives, (rub(r, 0.13 * size, 120, 1000, 2, 0.6), 0, 1.1), (bubble(r, 240, 0.06), 0.08 * size, 0.35), (burst(r, 0.04, 300, 1800), 0, 0.4))


def _bone(r, size):
    piece = lambda r: struck(r, "bone", r.uniform(420, 1150), r.uniform(0.025, 0.05), 0.35)
    return mix(grains(r, 0.11 * size, int(6 * size), piece, 1.5, 0.5), (crackle(r, 0.05, 4, 900, 4000), 0, 0.6), piece(r) * 0.8)


def _parchment(r, size):
    drum = struck(r, "hollow_wood", r.uniform(135, 165), 0.06, 0.1) * 0.5
    return mix(drum, (crackle(r, 0.12 * size, int(13 * size), 450, 3000, 1.2), 0, 0.8), (rub(r, 0.1 * size, 500, 2600, 1, 0.7), 0, 0.5))


def boot(ground, weight=1.0):
    """A: the heel sinks its weight and the toe finishes, softer."""
    def step(r):
        gap = r.uniform(0.075, 0.095)
        x = mix((thump(r, 68, 0.12, 0.45), 0, weight), (ground(r, 1.0), 0, 0.85), (ground(r, 0.6), gap, 0.45), (thump(r, 105, 0.06, 0.7), gap, 0.35 * weight))
        return filtered(x, 45, 3600, 1.5)
    return step


def shoe(ground, weight=0.35):
    """B: one small contact, and the tip that barely touches."""
    def step(r):
        x = mix((thump(r, 150, 0.05, 0.6), 0, weight), (ground(r, 0.7), 0, 0.9), (burst(r, 0.02, 300, 1600), 0, 0.3), (ground(r, 0.45), r.uniform(0.045, 0.055), 0.22))
        return filtered(x, 130, 4200, 1.5)
    return step


def worn(ground, weight=0.3):
    """C: the sole drags a little and what sounds is the ground."""
    def step(r):
        x = mix((rub(r, 0.09, 350, 2200, 1, 0.8), 0, 0.4), (thump(r, 90, 0.08, 0.9), 0.02, weight), (ground(r, 1.45), 0.02, 1.0))
        return filtered(x, 80, 3200, 1.5)
    return step


def steps(ground, a, b, c, weight=1.0):
    return {"A": ("Bota pesada: " + a, boot(ground, weight)), "B": ("Zapato ligero: " + b, shoe(ground, 0.35 * weight)), "C": ("Suela gastada: " + c, worn(ground, 0.3 * weight))}


# --- water ------------------------------------------------------------------------

def splash_a(r): return mix(thump(r, 58, 0.35, 0.4), (burst(r, 0.45, 300, 4200), 0.01, 1.0), (water(r, 0.55, 40, 200, 900, 0.2), 0.05, 0.8))
def splash_b(r):
    under = filtered(water(r, 0.6, 46, 140, 520, 0.15), 60, 900)
    return mix(burst(r, 0.07, 400, 3500) * 0.8, (thump(r, 85, 0.15, 0.7), 0, 0.6), (under / np.abs(under).max(), 0.06, 1.2))
def splash_c(r): return mix(burst(r, 0.12, 500, 5000), (struck(r, "wood", 210, 0.06, 0.2), 0, 0.5), (drips(r, 0.5, 28), 0.1, 0.55), (rub(r, 0.35, 900, 4500, 1, 0.9), 0.06, 0.3))

def swim_a(r): return mix(breath(r, 0.6, (500, 1100, 700), 0.6, 0.3) * 1.2, (water(r, 0.5, 16, 250, 800, 0.1), 0.06, 0.5))
def swim_b(r): return mix(burst(r, 0.09, 200, 1300) * 0.7, (grains(r, 0.45, 26, lambda r: bubble(r, r.uniform(130, 420), r.uniform(0.05, 0.1)), 1.5, 0.6), 0.02, 0.9))
def swim_c(r): return hits(r, lambda r: mix(burst(r, 0.12, 350, 3200), (water(r, 0.14, 6, 350, 1100, 0.1), 0.02, 0.5), (thump(r, 120, 0.07, 0.6), 0, 0.4)), (0, 0.17, 0.34))

def swim_out_a(r): return mix(burst(r, 0.4, 250, 2600) * swell(np.ones(samples(0.4)), 0.3) * 0.9, (drips(r, 0.7, 30), 0.1, 0.6), (rub(r, 0.6, 500, 3200, 3, 0.25), 0.12, 0.4))
def swim_out_b(r):
    cloth = rub(r, 0.4, 180, 1300, 2, 0.5)
    return mix(cloth * 1.1, (hits(r, lambda r: burst(r, 0.05, 300, 2000), (0, 0.13, 0.22)), 0.2, 0.5), (drips(r, 0.45, 9), 0.25, 0.7), (thump(r, 100, 0.1, 0.8), 0.02, 0.6))
def swim_out_c(r): return mix(_water(r, 1.0), (_mud(r, 1.2), 0.2, 0.9), (thump(r, 80, 0.12, 0.6), 0.2, 0.7), (_dirt(r, 1.2), 0.47, 0.9), (thump(r, 85, 0.1, 0.6), 0.47, 0.6), (drips(r, 0.4, 8), 0.3, 0.4))


# --- mounts -----------------------------------------------------------------------

def hoof(r, ground=0.5, f=330):
    """The hollow clop of a hoof over earth."""
    return mix(thump(r, 85, 0.1, 0.5) * 0.8, struck(r, "hollow_wood", f * r.uniform(0.92, 1.08), 0.05, 0.2) * 0.8, (_dirt(r, 1.0), 0.004, ground))


def shod(r):
    """Iron over paving stone."""
    return mix(struck(r, "hollow_wood", r.uniform(430, 500), 0.045, 0.3) * 0.8, (struck(r, "iron", r.uniform(1050, 1250), 0.05, 0.4), 0, 0.4), (struck(r, "stone", 680, 0.04, 0.4), 0, 0.6), (thump(r, 110, 0.07, 0.4), 0, 0.6), (_dirt(r, 1.2), 0.02, 0.25))


def nicker(r, seconds=0.7):
    """A low, closed-mouth neigh, in little pushes."""
    n = samples(seconds)
    x = throat(r, (190, 240, 210, 150), seconds, (480, 600, 420), (1250, 1400, 1100), 0.4, 0.4, 16)
    return x * (0.25 + 0.75 * np.abs(np.sin(np.pi * 9 * np.arange(n) / SR)))


def mount_horse_a(r): return mix((leather(r, 0.55), 0, 0.8), (rub(r, 0.25, 200, 1600, 1, 0.2), 0.3, 0.6), (thump(r, 95, 0.16, 0.8), 0.5, 1.0), (snort(r, 0.5), 0.68, 0.9))
def mount_horse_b(r): return mix((struck(r, "iron", 980, 0.12, 0.4), 0, 0.6), (chain(r, 0.2, 5, 1100), 0.08, 0.4), (leather(r, 0.25, 1.3), 0.15, 0.6), (thump(r, 90, 0.15, 0.6), 0.4, 0.9), (hits(r, hoof, (0, 0.14, 0.38, 0.5)), 0.6, 0.9))
def mount_horse_c(r): return mix((burst(r, 0.1, 150, 1500), 0, 0.6), (rub(r, 0.25, 150, 1100, 1, 0.1), 0.05, 0.7), (thump(r, 75, 0.22, 0.8), 0.24, 1.0), (nicker(r, 0.75), 0.42, 0.8))

def mount_off_a(r): return mix((leather(r, 0.32), 0, 0.8), (boot(_dirt)(r), 0.36, 1.0), (boot(_dirt, 0.7)(r), 0.47, 0.8))
def mount_off_b(r): return mix((whoosh(r, 0.22, 250, 900), 0, 0.5), (rub(r, 0.12, 300, 1800, 1, 0.2), 0, 0.4), (thump(r, 62, 0.25, 0.4), 0.22, 1.2), (_dirt(r, 1.5), 0.22, 0.8), (chain(r, 0.18, 6, 1500, 1.5), 0.23, 0.35))
def mount_off_c(r): return mix((rub(r, 0.42, 350, 2400, 1, 0.45), 0, 0.8), (creak(r, 0.3, (40, 80), (500, 1100, 1900), 0.12), 0.05, 0.35), (boot(_stone)(r), 0.44, 0.9), (_leaves(r, 1.2), 0.46, 0.35))

def hoof_a(r): return hoof(r, 0.7)
def hoof_c(r): return filtered(mix(thump(r, 60, 0.16, 0.8), (_grass(r, 1.5), 0, 0.7), (_mud(r, 0.8), 0.03, 0.35)), 50, 2600)

def claws(r, count=4): return grains(r, 0.05, count, lambda r: struck(r, "bone", r.uniform(1300, 2100), 0.02, 0.5), 1.0, 0.3)
def paw_a(r): return mix(thump(r, 72, 0.14, 0.9), (burst(r, 0.07, 150, 1100), 0, 0.6), (claws(r), 0.012, 0.4))
def paw_b(r): return mix(thump(r, 110, 0.07, 0.6) * 0.6, (_dirt(r, 1.7), 0, 1.0), (rub(r, 0.12, 400, 2600, 1, 1.0), 0.06, 0.6))
def paw_c(r): return filtered(mix(thump(r, 85, 0.1, 1.0), (rub(r, 0.18, 200, 1300, 1, 0.0), 0.02, 0.9), (thump(r, 140, 0.05, 1.0), 0.09, 0.4)), 50, 1700)


def ride(r, piece, beats=5, gap=0.36):
    """Gallop: three blows together and a moment in the air."""
    return mix(*[(piece(r), max(0, i * gap + d + r.uniform(-0.01, 0.01)), v) for i in range(beats) for d, v in ((0, 0.7), (0.085, 0.8), (0.17, 1.0))])


def gallop_a(r): return away(mix(ride(r, lambda r: hoof(r, 0.7)), (ride(r, lambda r: leather(r, 0.07), 4), 0.05, 0.15)))
def gallop_b(r): return away(room(ride(r, shod, 5, 0.34), 0.6, 0.25), 0.15)
def gallop_c(r):
    """The cart of the post: two horses at a trot, wheels over the road and wood that complains."""
    wheel = grind(r, 1.9, 90, 1100, 30)
    planks = grains(r, 1.9, 16, lambda r: struck(r, "hollow_wood", r.uniform(180, 330), 0.07, 0.2), 1.0, 0.0)
    return away(mix((hits(r, hoof, tuple(i * 0.155 for i in range(12))), 0, 0.9), (wheel, 0, 0.45), (planks, 0, 0.5), (chain(r, 1.9, 22, 1800), 0, 0.2)), 0.2)


# --- trips ------------------------------------------------------------------------

def paper_fold(r, seconds, count): return mix(crackle(r, seconds, count, 600, 4200, 1.0), (rub(r, seconds, 500, 3000, 3, 0.7), 0, 0.5))

def teleport_a(r):
    fold = swell(faster(paper_fold(r, 0.6, 60), (0.8, 1.6)), 1.2)
    return mix(fold, (thump(r, 80, 0.25, 0.5), 0.5, 1.1), (paper_fold(r, 0.3, 24), 0.54, 0.5), (room(burst(r, 0.12, 300, 2500), 0.7, 0.4), 0.5, 0.5))
def teleport_b(r):
    ring = synth.bell(330, 0.2, r, 1.3)[:samples(0.75)]
    return mix(swell(backwards(ring), 0.8), (swell(breath(r, 0.74, (300, 900, 1800), 0.4, 0.95), 0.5), 0, 0.5), (synth.bell(247, 0.2, r, 0.9) * 0.9, 0.735, 1.1), (thump(r, 90, 0.2, 0.5), 0.735, 0.9))
def teleport_c(r): return mix(swell(breath(r, 0.6, (1600, 700, 260), 0.5, 0.9), 0.6) * 1.8, (boom(r, 0.55, 62, 700), 0.57, 1.0), (rub(r, 0.4, 250, 1800, 2, 0.1), 0.65, 0.4))


def hearth(r, seconds, snaps=30):
    n = samples(seconds)
    roar = filtered(r.standard_normal(n), 90, 650, 1.5) * (0.6 + 0.4 * curve(n, r.random(max(4, int(seconds * 9)))))
    return mix(roar * envelope(n, 0.2, 0.4), (crackle(r, seconds, snaps, 600, 4500, 1.0), 0, 0.8))


def hearth_cast_a(r):
    x = hearth(r, 2.5, 60)
    return mix(x * curve(len(x), (0.35, 0.6, 1, 1, 0.9, 0.1)), (struck(r, "wood", 260, 0.12, 0.2), 0.7, 0.6), (struck(r, "wood", 210, 0.14, 0.2), 1.5, 0.7), (tone(98, 2.4, 9, (1, .7, .5, .3), 1.2), 0, 0.25))
def hearth_cast_b(r):
    toll = room(filtered(synth.bell(392, 0.3, r, 1.8), 100, 2600), 1.6, 0.5, 2200)
    return fit(mix((breath(r, 2.4, (350, 600, 450, 800), 0.5, 0.5), 0, 0.5), (toll, 0.05, 0.6), (toll, 1.15, 0.8), (hearth(r, 1.6, 14), 0.8, 0.25)), 2.6, 0.6)
def hearth_cast_c(r):
    table = np.zeros(samples(2.5))
    for _ in range(7):
        synth.add_at(table, murmur(r), int(r.uniform(0, 0.55) * len(table)), r.uniform(0.5, 1))
    table = filtered(table, 150, 1700)
    lute = notes(r, synth.lute, ((50, 0.0, 0.7), (57, 0.32, 0.6), (62, 0.64, 0.7), (65, 0.96, 0.6), (62, 1.28, 0.6), (69, 1.6, 0.8)), 0.6)
    return fit(room(mix((table / (np.abs(table).max() + 1e-9), 0, 0.5), (lute, 0, 0.8), (struck(r, "ceramic", 900, 0.1, 0.3), 1.05, 0.25), (hearth(r, 2.3, 12), 0, 0.15)), 0.5, 0.2), 2.6, 0.5)


def dungeon_enter_a(r):
    x = mix((breath(r, 1.9, (420, 260, 170, 130), 0.5, 0.15), 0, 1.2), (drop(r), 0.75, 1.3), (drop(r), 1.3, 0.9), (boot(_stone)(r), 0.05, 0.4))
    return fit(room(x, 1.8, 0.45, 2600), 2.6, 0.7)
def dungeon_enter_b(r): return fit(room(mix((grind(r, 0.9, 70, 1000), 0, 0.7), (boom(r, 0.9, 48, 700), 0.85, 1.0), (crackle(r, 0.7, 22, 500, 3000), 1.0, 0.35)), 2.0, 0.4, 1800), 2.7, 0.8)
def dungeon_enter_c(r):
    moan = throat(r, (92, 104, 84, 74), 1.7, (300, 420, 280), (780, 900, 650), 0.2, 0.9, 20, 0.02, 0.3)
    return fit(room(mix((chain(r, 0.7, 13, 900), 0, 0.7), (moan, 0.35, 0.55), (chain(r, 0.4, 5, 800), 1.35, 0.3)), 1.9, 0.5, 2000), 2.6, 0.7)

def dungeon_exit_a(r): return mix((breath(r, 1.6, (300, 700, 1200, 900), 0.6, 0.55), 0, 1.2), (filtered(bird(r), 500, 5000), 0.65, 1.3), (filtered(bird(r), 500, 4500), 1.05, 0.8), (_grass(r, 2.0), 0.1, 0.3))
def dungeon_exit_b(r): return mix((creak(r, 0.6, (26, 60, 40), (300, 720, 1500)), 0, 0.8), (room(thump(r, 65, 0.3, 0.5), 1.0, 0.4), 0.55, 1.0), (whoosh(r, 0.9, 200, 1500, 0.35), 0.6, 0.9))
def dungeon_exit_c(r): return mix((breath(r, 0.6, (900, 1500, 1900), 0.35, 0.7), 0, 0.8), (breath(r, 0.75, (1100, 750, 500), 0.35, 0.2), 0.7, 1.0), (boot(_grass)(r), 0.62, 0.5), (boot(_grass)(r), 1.15, 0.6))


# --- doors ------------------------------------------------------------------------
# A: iron latch and dry hinge. B: a wooden bar. C: a light door with a ring.

def ring_knocker(r): return hits(r, lambda r: struck(r, "iron", r.uniform(640, 720), 0.11, 0.35), (0, 0.07, 0.12), 0.6)

def door_open_a(r): return room(mix(latch(r), (creak(r, 0.6, (34, 75, 50), (430, 980, 2050)), 0.13, 0.8), (burst(r, 0.1, 150, 900), 0.12, 0.4)), 0.35, 0.18)
def door_open_b(r): return room(mix((rub(r, 0.26, 250, 1700, 1, 0.7), 0, 0.8), (struck(r, "hollow_wood", 240, 0.14, 0.25), 0.25, 1.0), (thump(r, 100, 0.12, 0.5), 0.25, 0.6), (creak(r, 0.5, (18, 34, 24), (240, 560, 1150)), 0.36, 0.9)), 0.5, 0.2)
def door_open_c(r): return room(mix(ring_knocker(r), (struck(r, "wood", 320, 0.08, 0.3), 0.02, 0.6), (whoosh(r, 0.42, 200, 1000, 0.4), 0.16, 0.9), (creak(r, 0.2, (90, 130), (700, 1500, 2600)), 0.2, 0.25)), 0.3, 0.15)

def door_close_a(r): return room(mix((creak(r, 0.26, (55, 90), (430, 980, 2050)), 0, 0.6), (slam(r), 0.27, 1.2), (latch(r, 850, 0.04), 0.33, 0.7)), 0.4, 0.2)
def door_close_b(r): return room(mix((slam(r, 58, 130, 0.3), 0, 1.0), (rub(r, 0.17, 250, 1700, 1, 0.7), 0.2, 0.7), (struck(r, "hollow_wood", 225, 0.15, 0.25), 0.37, 1.0), (thump(r, 95, 0.12, 0.5), 0.37, 0.6)), 0.55, 0.25)
def door_close_c(r): return room(mix((whoosh(r, 0.16, 250, 1000, 0.8), 0, 0.5), (struck(r, "wood", 250, 0.13, 0.35), 0.13, 1.0), (thump(r, 110, 0.12, 0.3), 0.13, 0.8), (ring_knocker(r), 0.15, 0.8)), 0.3, 0.15)


def door_heavy_a(r): return room(mix((grind(r, 1.45, 60, 1300), 0, 0.9), (tone((52, 44), 1.4, 6, (1, .8, .6, .4), 0.2), 0, 0.25), (boom(r, 0.6, 46, 800), 1.42, 1.1)), 1.5, 0.3, 2200)
def ratchet(r, seconds, count, f=620):
    return hits(r, lambda r: mix(struck(r, "iron", f * r.uniform(0.95, 1.05), 0.07, 0.4), (thump(r, 140, 0.06, 0.4), 0, 0.7)), tuple(np.linspace(0, seconds, count)))
def door_heavy_b(r): return room(mix((chain(r, 1.5, 46, 850), 0, 0.6), (ratchet(r, 1.35, 9), 0, 0.8), (struck(r, "iron", 260, 0.4, 0.4), 1.5, 0.9), (thump(r, 62, 0.3, 0.3), 1.5, 1.0)), 1.3, 0.3, 2600)
def door_heavy_c(r):
    groan = creak(r, 1.3, (48, 82, 64, 95), (210, 330, 520, 910), 0.05)
    return room(mix((groan, 0, 0.9), (rub(r, 1.2, 150, 900, 1, 0.6), 0, 0.3), (struck(r, "bronze", 150, 1.1, 0.25), 1.28, 0.9), (thump(r, 55, 0.35, 0.4), 1.28, 1.0)), 1.7, 0.35, 2000)

def door_seal_a(r): return room(mix((grind(r, 0.3, 80, 1500), 0, 0.7), (boom(r, 0.8, 42, 1000), 0.28, 1.2), (crackle(r, 0.7, 34, 400, 3500), 0.36, 0.5)), 1.5, 0.35, 2200)
def door_seal_b(r): return room(mix((chain(r, 0.32, 24, 1000), 0, 0.7), (struck(r, "iron", 230, 0.6, 0.6), 0.32, 1.0), (hits(r, lambda r: struck(r, "iron", 410, 0.2, 0.5), (0, 0.12, 0.2)), 0.36, 0.45), (thump(r, 55, 0.3, 0.2), 0.32, 1.2), (latch(r, 520, 0.1), 0.72, 0.8)), 1.3, 0.3, 3000)
def door_seal_c(r):
    n = samples(0.9)
    hum = tone((73, 71), 0.9, 2.5, (1, .8, .7, .5, .4, .2), 0.1) * (1 + 0.4 * np.sin(2 * np.pi * 7 * np.arange(n) / SR))
    return room(mix((struck(r, "bronze", 118, 1.2, 0.35), 0, 1.0), (thump(r, 50, 0.4, 0.3), 0, 1.2), (hum, 0.3, 0.45), (breath(r, 0.8, (900, 500, 250), 0.4, 0.4), 0.3, 0.5)), 1.8, 0.35, 1900)

def door_locked_a(r): return hits(r, lambda r: mix(struck(r, "iron", 560, 0.07, 0.45), (thump(r, 120, 0.09, 0.4), 0, 0.9), (struck(r, "iron", 800, 0.04, 0.4), 0.03, 0.4)), (0, 0.13, 0.24))
def door_locked_b(r): return room(mix(slam(r, 72, 150, 0.2), (slam(r, 78, 165, 0.16), 0.19, 0.7), (creak(r, 0.14, (40, 25), (300, 650, 1200)), 0.05, 0.4)), 0.4, 0.2)
def door_locked_c(r): return mix((chain(r, 0.35, 20, 1200, 1.3), 0, 0.8), (struck(r, "iron", 420, 0.1, 0.5), 0.02, 0.7), (struck(r, "wood", 240, 0.08, 0.2), 0.05, 0.6), (struck(r, "iron", 460, 0.09, 0.4), 0.22, 0.5))

def lock_open_a(r):
    pick = hits(r, lambda r: mix(struck(r, "iron", r.uniform(1900, 2400), 0.02, 0.4) * 0.6, (rub(r, 0.04, 1200, 4000, 1, 0.9), 0, 0.5)), (0, 0.08, 0.14, 0.23), 0.7)
    return mix(pick, (latch(r, 780, 0.035), 0.34, 1.2))
def lock_open_b(r): return mix((rub(r, 0.12, 500, 2600, 1, 0.6), 0, 0.6), (struck(r, "iron", 900, 0.05, 0.3), 0.08, 0.5), (creak(r, 0.13, (60, 110), (800, 1700), 0.1), 0.17, 0.3), (struck(r, "iron", 330, 0.16, 0.5), 0.32, 1.0), (thump(r, 100, 0.14, 0.4), 0.32, 1.0))
def lock_open_c(r): return mix((squeak(r, (620, 980), 0.26, 0.4, 0.9), 0, 0.55), (rub(r, 0.26, 500, 3200, 2, 1.0), 0, 0.5), (struck(r, "iron", 520, 0.12, 0.6), 0.29, 1.0), (crackle(r, 0.15, 9, 800, 3500), 0.3, 0.4), (thump(r, 130, 0.1, 0.3), 0.29, 0.7))

def lever_a(r): return mix((hits(r, lambda r: mix(struck(r, "wood", 420, 0.05, 0.35), (burst(r, 0.02, 500, 3000), 0, 0.5)), (0, 0.07, 0.13, 0.19, 0.25)), 0, 0.7), (creak(r, 0.3, (45, 70), (350, 800, 1600)), 0, 0.4), (slam(r, 85, 190, 0.25), 0.33, 1.0))
def lever_b(r): return room(mix((rub(r, 0.2, 400, 2600, 1, 0.8), 0, 0.5), (struck(r, "iron", 290, 0.28, 0.6), 0.19, 1.0), (thump(r, 78, 0.2, 0.3), 0.19, 1.0), (struck(r, "iron", 640, 0.1, 0.4), 0.33, 0.5)), 0.7, 0.2)
def lever_c(r): return room(mix((struck(r, "wood", 260, 0.07, 0.3), 0, 0.8), (creak(r, 0.35, (70, 120, 90), (500, 900), 0.2), 0.04, 0.45), (grind(r, 0.32, 80, 1100), 0.12, 0.7), (thump(r, 58, 0.25, 0.4), 0.43, 1.2), (struck(r, "stone", 330, 0.09, 0.4), 0.43, 0.7)), 0.9, 0.2)

def rung(r): return mix(struck(r, "hollow_wood", r.uniform(250, 330), 0.09, 0.2), (thump(r, 120, 0.08, 0.6), 0, 0.6))
def stairs_a(r): return mix(hits(r, rung, (0, 0.21, 0.42, 0.63)), (creak(r, 0.18, (30, 48), (380, 850, 1700)), 0.24, 0.4), (creak(r, 0.16, (34, 28), (330, 800, 1500)), 0.62, 0.35))
def stairs_b(r): return room(hits(r, boot(_stone, 0.6), (0, 0.27, 0.54)), 0.9, 0.16, 2600)
def stairs_c(r): return mix((creak(r, 0.75, (70, 130, 80, 140), (480, 880, 1500), 0.2), 0, 0.5), (hits(r, lambda r: mix(thump(r, 130, 0.07, 0.8), (rub(r, 0.1, 350, 2000, 1, 0.6), 0, 0.6)), (0.0, 0.3, 0.58)), 0, 0.9))


VERSIONS = {
    "step_grass": steps(_grass, "hierba aplastada", "roce de briznas", "hierba larga", 0.7),
    "step_dirt": steps(_dirt, "tierra prieta", "camino seco", "terrones sueltos"),
    "step_sand": steps(_sand, "se hunde", "arena fina", "arena que resbala", 0.6),
    "step_stone": steps(_stone, "tacón en losa", "toque seco", "gravilla en la losa", 0.6),
    "step_wood": steps(_wood, "tablón hondo", "tabla fina", "tarima arrastrada", 0.8),
    "step_snow": steps(_snow, "nieve prensada", "costra fina", "nieve honda", 0.6),
    "step_mud": steps(_mud, "se queda pegada", "barro ligero", "fango espeso", 0.7),
    "step_water": steps(_water, "agua que cede", "charco", "arrastra el agua", 0.6),
    "step_metal": steps(_metal, "plancha gruesa", "chapa fina", "latón con roce", 0.7),
    "step_flesh": steps(_flesh, "carne que cede", "piel tensa", "viscoso"),
    "step_leaves": steps(_leaves, "hojarasca honda", "hojas sueltas", "arrastra hojas", 0.6),
    "step_bone": steps(_bone, "huesos que parten", "huesecillos", "osario removido", 0.7),
    "step_ice": steps(_ice, "hielo macizo", "toque de hielo", "escarcha arrastrada", 0.4),
    "step_parchment": steps(_parchment, "pila de hojas", "una hoja gruesa", "papel arrugado", 0.5),
    "splash": {"A": ("Cuerpo pesado, mucha espuma", splash_a), "B": ("De pie, burbujas por debajo", splash_b), "C": ("Planchazo y lluvia de gotas", splash_c)},
    "swim": {"A": ("Brazada larga y suave", swim_a), "B": ("Palada honda con burbujas", swim_b), "C": ("Pataleo en la superficie", swim_c)},
    "swim_out": {"A": ("Emerge y chorrea", swim_out_a), "B": ("Ropa empapada", swim_out_b), "C": ("Sale andando por la orilla", swim_out_c)},
    "mount_horse": {"A": ("Silla que cruje y resoplido", mount_horse_a), "B": ("Estribo de hierro y cascos", mount_horse_b), "C": ("De un salto, relincho bajo", mount_horse_c)},
    "mount_off": {"A": ("Dos botas en tierra", mount_off_a), "B": ("Salto pesado con hebillas", mount_off_b), "C": ("Se desliza por la silla", mount_off_c)},
    "hoof_step": {"A": ("Casco en tierra", hoof_a), "B": ("Herradura en piedra", shod), "C": ("Casco hundido en hierba", hoof_c)},
    "wolf_mount_step": {"A": ("Zarpa con garras", paw_a), "B": ("Escarba la tierra", paw_b), "C": ("Almohadilla sorda y pelaje", paw_c)},
    "gallop": {"A": ("Un caballo por el camino", gallop_a), "B": ("Herraduras en el empedrado", gallop_b), "C": ("Carro de postas al trote", gallop_c)},
    "teleport": {"A": ("Pergamino que se pliega", teleport_a), "B": ("Campana al revés", teleport_b), "C": ("El aire se hunde y estalla", teleport_c)},
    "hearth_cast": {"A": ("Fuego que se aviva", hearth_cast_a), "B": ("Campana de la posada, lejos", hearth_cast_b), "C": ("Taberna y laúd", hearth_cast_c)},
    "dungeon_enter": {"A": ("Aire frío y goteras", dungeon_enter_a), "B": ("Losa que retumba", dungeon_enter_b), "C": ("Cadenas y un gemido hondo", dungeon_enter_c)},
    "dungeon_exit": {"A": ("Brisa y pájaros", dungeon_exit_a), "B": ("Puerta que cede al viento", dungeon_exit_b), "C": ("Respiro hondo en la hierba", dungeon_exit_c)},
    "door_open": {"A": ("Pestillo de hierro, bisagra seca", door_open_a), "B": ("Tranca de madera", door_open_b), "C": ("Puerta ligera con aldaba", door_open_c)},
    "door_close": {"A": ("Pestillo de hierro, bisagra seca", door_close_a), "B": ("Tranca de madera", door_close_b), "C": ("Puerta ligera con aldaba", door_close_c)},
    "door_heavy": {"A": ("Losa arrastrada", door_heavy_a), "B": ("Rastrillo con cadenas", door_heavy_b), "C": ("Portón de bronce que gime", door_heavy_c)},
    "door_seal": {"A": ("Cae una losa", door_seal_a), "B": ("Cae el rastrillo", door_seal_b), "C": ("Bronce y sello que zumba", door_seal_c)},
    "door_locked": {"A": ("Cerrojo que traquetea", door_locked_a), "B": ("Atrancada por dentro", door_locked_b), "C": ("Candado y cadena", door_locked_c)},
    "lock_open": {"A": ("Ganzúa fina y clac", lock_open_a), "B": ("Llave grande de hierro", lock_open_b), "C": ("Cerradura oxidada", lock_open_c)},
    "lever": {"A": ("Madera con muescas", lever_a), "B": ("Hierro, golpe seco", lever_b), "C": ("Cuerda y contrapeso de piedra", lever_c)},
    "stairs": {"A": ("Escalera de mano", stairs_a), "B": ("Peldaños de piedra", stairs_b), "C": ("Escala de cuerda", stairs_c)},
}
