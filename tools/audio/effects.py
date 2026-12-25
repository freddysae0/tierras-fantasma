"""Short sounds: steps, blows, spells, creatures and interface.

effects() lists them all: name -> (function of a random generator, how many
different takes, level of its loudest peak in dB). The game plays a take at
random, so the same blow never sounds twice the same.
"""
import numpy as np

import synth
from ambiences import creak
from synth import SR, add_at, decay, envelope, filtered, midi_hz, noise, samples


def _n(random, seconds):
    return random.standard_normal(samples(seconds))


def _sum(*sounds):
    """Several sounds at once: arrays, or (array, second it starts, volume)."""
    sounds = [s if isinstance(s, tuple) else (s, 0.0, 1.0) for s in sounds]
    out = np.zeros(max(len(x) + samples(at) for x, at, _ in sounds))
    for x, at, volume in sounds:
        add_at(out, x, samples(at), volume)
    return out


def _tone(f, seconds, fall=None, partials=(1.0,), attack=0.002):
    """A note that dies away; f can be a pair, from one frequency to the other."""
    n = samples(seconds)
    hz = np.geomspace(f[0], f[1], n) if isinstance(f, tuple) else np.full(n, float(f))
    phase = 2 * np.pi * np.cumsum(hz) / SR
    x = sum(p * np.sin((i + 1) * phase) for i, p in enumerate(partials))
    return x * decay(n, fall or seconds) * envelope(n, attack, min(0.05, seconds / 3))


def _metal(random, f, seconds, count=7):
    n = samples(seconds)
    t = np.arange(n) / SR
    x = np.zeros(n)
    for i in range(count):
        ratio = (1, 1.51, 2.16, 2.87, 3.63, 4.4, 5.72, 6.9)[i % 8] * random.uniform(0.985, 1.015)
        x += np.sin(2 * np.pi * f * ratio * t + random.random() * 6) * decay(n, seconds / (1 + 0.45 * i)) / (1 + 0.35 * i)
    return x * envelope(n, 0.001, 0.05)


def _whoosh(random, seconds, low, high, top=0.45):
    """Air that something cuts: the noise rises in pitch and falls again."""
    n = samples(seconds)
    x = np.zeros(n)
    steps = 6
    at = np.arange(n) / n
    for i in range(steps):
        center = i / (steps - 1)
        f = low * (high / low) ** (1 - abs(center - top) / max(top, 1 - top))
        part = filtered(random.standard_normal(n), f * 0.7, f * 1.4, 2)
        x += part * np.exp(-0.5 * ((at - center) / 0.13) ** 2) * (0.35 + 0.65 * (1 - abs(center - top)))
    return x * envelope(n, seconds * 0.25, seconds * 0.35)


# --- steps -------------------------------------------------------------------

def _step(random, low, high, seconds, thud, thud_hz=85, grains=0, grain_high=8000):
    x = filtered(_n(random, seconds), low, high) * decay(samples(seconds), seconds * 0.8) * envelope(samples(seconds), 0.006, seconds * 0.4)
    x = _sum(x, _tone((thud_hz * 1.4, thud_hz), 0.09, 0.07) * thud)
    for _ in range(grains):
        m = 0.012
        grain = filtered(_n(random, m), 1500, grain_high) * decay(samples(m), 0.012)
        add_at(x, grain, int(random.random() ** 1.5 * len(x) * 0.8), random.uniform(0.3, 1.2))
    return x


def step_grass(r): return _step(r, 900, 5500, 0.16, 0.35, grains=5)
def step_dirt(r): return _step(r, 200, 2200, 0.12, 0.8, grains=2, grain_high=4500)
def step_sand(r): return _step(r, 700, 4200, 0.2, 0.3)
def step_stone(r): return _sum(_step(r, 700, 5000, 0.06, 0.7, 120), _tone(r.uniform(850, 1100), 0.04, 0.03) * 0.25)
def step_wood(r): return _sum(_step(r, 300, 2500, 0.07, 0.9, 130), _tone(r.uniform(240, 300), 0.11, 0.1, (1, .5, .2)) * 0.7)
def step_snow(r): return _step(r, 500, 3500, 0.24, 0.35, 70, grains=16, grain_high=5000)
def step_mud(r): return _sum(_step(r, 150, 1100, 0.2, 0.7, 70), (_tone((260, 520), 0.09, 0.09) * 0.3, 0.09, 1.0))


def step_water(r):
    x = filtered(_n(r, 0.32), 500, 5000) * envelope(samples(0.32), 0.05, 0.22) * 0.8
    for _ in range(4):
        add_at(x, _tone((r.uniform(500, 800), r.uniform(900, 1500)), 0.07, 0.07), int(r.uniform(0.1, 0.7) * len(x)), 0.45)
    return x


def step_metal(r): return _sum(_step(r, 500, 4000, 0.05, 0.6, 110), _metal(r, r.uniform(380, 460), 0.22, 5) * 0.25)
def step_flesh(r): return _sum(_step(r, 120, 900, 0.22, 0.8, 60), (_tone((180, 330), 0.12, 0.1) * 0.4, 0.05, 1.0))


# --- blows -------------------------------------------------------------------

def swing(r): return _whoosh(r, r.uniform(0.2, 0.27), 350, 1900)


def hit_flesh(r):
    slap = filtered(_n(r, 0.12), 250, 2600) * decay(samples(0.12), 0.09)
    return _sum(slap, _tone((190, 70), 0.16, 0.14) * 1.5, (filtered(_n(r, 0.1), 1500, 6000) * decay(samples(0.1), 0.05), 0.012, 0.5))


def hit_blunt(r):
    return _sum(filtered(_n(r, 0.1), 120, 1200) * decay(samples(0.1), 0.08), _tone((150, 48), 0.24, 0.2) * 1.8)


def hit_armor(r):
    return _sum(_metal(r, r.uniform(620, 780), 0.4) * 0.5, filtered(_n(r, 0.05), 800, 7000) * decay(samples(0.05), 0.04), _tone((170, 80), 0.12, 0.1))


def hit_crit(r):
    return _sum(hit_flesh(r) * 1.3, hit_blunt(r), _metal(r, 900, 0.35) * 0.3, (_whoosh(r, 0.3, 300, 2400), 0.0, 0.8))


def parry(r): return _sum(_metal(r, r.uniform(1150, 1400), 0.6) * 0.7, _metal(r, r.uniform(1700, 2100), 0.4, 5) * 0.4, filtered(_n(r, 0.03), 2000, 10000) * 0.6)
def block(r): return _sum(_tone((240, 120), 0.18, 0.15, (1, .6, .3)) * 1.2, filtered(_n(r, 0.08), 300, 2500) * decay(samples(0.08), 0.06), _metal(r, 430, 0.25, 4) * 0.25)


def arrow_shot(r):
    string = synth._string(98, 0.25, r, 0.7, 0.3, 0.2)
    return _sum(string * 1.2, (_whoosh(r, 0.24, 900, 3200, 0.15), 0.02, 0.8))


def arrow_hit(r): return _sum(_tone((420, 210), 0.1, 0.08, (1, .5)) * 1.1, filtered(_n(r, 0.05), 700, 5000) * decay(samples(0.05), 0.04))


# --- spells: gathering it, letting it go and its arrival ----------------------

def _shimmer(r, notes, seconds, spread=0.5):
    x = np.zeros(samples(seconds))
    for f in notes:
        for _ in range(3):
            add_at(x, _tone(f * r.uniform(0.997, 1.003), seconds * 0.6, seconds * 0.5, (1, 0, .2), 0.004), samples(r.random() * seconds * spread), 0.3)
    return x


def _charge(r, seconds, low, high, tone, partials):
    """What sounds while the arms are up: it grows and stays in the air."""
    n = samples(seconds)
    grow = (np.arange(n) / n) ** 1.3 * envelope(n, 0.05, 0.25)
    x = filtered(r.standard_normal(n), low, high) * 0.5
    x += _tone((tone, tone * 1.5), seconds, 30, partials) * (1 + 0.4 * np.sin(2 * np.pi * 9 * np.arange(n) / SR)) * 0.5
    return x * grow


def _crackle(r, seconds, count, low, high):
    x = np.zeros(samples(seconds))
    for _ in range(count):
        m = r.uniform(0.004, 0.02)
        add_at(x, filtered(_n(r, m), low, high) * decay(samples(m), m), int(r.random() ** 1.6 * len(x)), r.uniform(0.3, 1.0))
    return x


SCALES = {"holy": (74, 78, 81, 86), "arcane": (76, 80, 82, 87), "frost": (86, 89, 93, 98), "nature": (69, 74, 76, 81)}


def _notes(school):
    return [midi_hz(m) for m in SCALES[school]]


def holy_cast(r): return _charge(r, 1.6, 2500, 9000, 440, (1, .3, .5, .2)) * 0.6 + _shimmer(r, _notes("holy"), 1.6, 0.8) * 0.5
def holy_go(r): return _sum(_shimmer(r, _notes("holy"), 0.8, 0.15), _whoosh(r, 0.4, 900, 4000) * 0.4)
def holy_hit(r): return _sum(synth.bell(midi_hz(74), 0.2, r, 1.4) * 2.2, _shimmer(r, _notes("holy"), 0.7, 0.2) * 0.6, filtered(_n(r, 0.12), 400, 5000) * decay(samples(0.12), 0.1) * 0.5)
def heal(r): return _sum(*[(_tone(midi_hz(m), 0.9, 0.8, (1, .25, .1), 0.02), i * 0.09, 0.5) for i, m in enumerate((74, 78, 81, 86))], _whoosh(r, 0.9, 1500, 5000) * 0.25)

def fire_cast(r): return _charge(r, 1.6, 100, 1300, 110, (1, .6, .4, .3)) + _crackle(r, 1.6, 30, 900, 7000) * 0.5
def fire_go(r): return _sum(_whoosh(r, 0.55, 220, 1500, 0.3) * 1.2, _crackle(r, 0.5, 14, 1000, 7000) * 0.5)
def fire_hit(r): return _sum(filtered(_n(r, 0.7), 60, 1500, 1) * decay(samples(0.7), 0.5), _tone((130, 38), 0.5, 0.4) * 1.5, _crackle(r, 0.7, 26, 900, 8000) * 0.6)

def nature_cast(r): return _charge(r, 1.6, 500, 3500, 196, (1, .2, .3)) * 0.7 + _shimmer(r, _notes("nature"), 1.6, 0.8) * 0.4
def nature_go(r): return _sum(_whoosh(r, 0.5, 500, 2600), _shimmer(r, _notes("nature"), 0.5, 0.3) * 0.4)
def nature_hit(r): return _sum(_crackle(r, 0.35, 30, 400, 4000), _tone((330, 160), 0.25, 0.2, (1, .5, .3)) * 0.9, _shimmer(r, _notes("nature")[:2], 0.4, 0.2) * 0.3)

def frost_cast(r): return _charge(r, 1.6, 3000, 11000, 880, (1, 0, .4)) * 0.6 + _shimmer(r, _notes("frost"), 1.6, 0.8) * 0.35
def frost_go(r): return _sum(_whoosh(r, 0.45, 1400, 6500), _shimmer(r, _notes("frost"), 0.4, 0.3) * 0.4)
def frost_hit(r): return _sum(_crackle(r, 0.45, 34, 2500, 12000) * 1.1, _metal(r, 1900, 0.5, 6) * 0.35, _tone((210, 90), 0.14, 0.1))

def shadow_cast(r): return _charge(r, 1.6, 80, 700, 73, (1, .8, .5, .5, .3)) + _whoosh(r, 1.6, 200, 900, 0.8) * 0.5
def shadow_go(r): return _sum(_whoosh(r, 0.6, 180, 900, 0.7), _tone((220, 82), 0.5, 0.4, (1, .5, .4)) * 0.6)
def shadow_hit(r): return _sum(_tone((160, 41), 0.7, 0.55, (1, .5, .3)) * 1.4, _whoosh(r, 0.6, 150, 1100, 0.2) * 0.8, _tone((233, 116), 0.6, 0.4, (1, .6, .4)) * 0.4)

def arcane_cast(r): return _charge(r, 1.6, 1500, 6000, 330, (1, .1, .6, .1, .3)) * 0.8 + _shimmer(r, _notes("arcane"), 1.6, 0.8) * 0.4
def arcane_go(r): return _sum(_tone((500, 1500), 0.3, 0.3, (1, 0, .4)) * 0.6, _whoosh(r, 0.4, 900, 4200), _shimmer(r, _notes("arcane"), 0.4, 0.3) * 0.4)
def arcane_hit(r): return _sum(_tone((1300, 180), 0.35, 0.3, (1, .3, .4)), _shimmer(r, _notes("arcane"), 0.5, 0.2) * 0.7, filtered(_n(r, 0.1), 500, 6000) * decay(samples(0.1), 0.08))

def physical_cast(r): return _whoosh(r, 0.7, 150, 700, 0.8) * 0.7
def physical_go(r): return _sum(_whoosh(r, 0.3, 250, 1700), _whoosh(r, 0.2, 600, 2500) * 0.4)


# --- creatures ----------------------------------------------------------------

def _throat(r, f, seconds, first, second, rough, breath, partials=26, wobble=0.03, width=0.22):
    """A voice: pulses of the throat through the shape of a mouth.
    f, first and second go through their values from the start to the end."""
    n = samples(seconds)
    line = lambda v: np.interp(np.linspace(0, 1, n), np.linspace(0, 1, len(v)), v)
    knots = r.standard_normal(max(4, int(seconds * 26)))
    hz = line(f) * (1 + wobble * np.interp(np.linspace(0, len(knots) - 1, n), np.arange(len(knots)), knots))
    # Every other pulse weaker: that is what makes a voice rough.
    phase = 2 * np.pi * np.cumsum(hz) / SR
    a, b = line(first), line(second)
    x = np.zeros(n)
    for k in range(1, partials + 1):
        here = k * hz
        loud = np.exp(-0.5 * ((here - a) / (a * width)) ** 2) + 0.6 * np.exp(-0.5 * ((here - b) / (b * width * 0.8)) ** 2) + 0.03
        x += loud * np.sin(k * phase + r.random() * 6) * (here < 9000)
        if rough > 0:
            x += loud * rough * np.sin((k - 0.5) * phase + r.random() * 6)
    air = filtered(r.standard_normal(n), a.mean() * 0.7, b.mean() * 1.6) * breath
    x = x / (np.abs(x).max() + 1e-9) + air
    return x * envelope(n, min(0.05, seconds * 0.2), seconds * 0.4)


def _hiss(r, seconds, low, high, tremble=0.0):
    n = samples(seconds)
    x = filtered(r.standard_normal(n), low, high) * envelope(n, seconds * 0.25, seconds * 0.5)
    return x * (1 - tremble * (0.5 + 0.5 * np.sin(2 * np.pi * 26 * np.arange(n) / SR)))


def canine_alert(r): return _throat(r, (75, 95, 80), 0.75, (420, 560, 430), (1100, 1500, 1100), 0.8, 0.35, 40)
def canine_hurt(r): return _throat(r, (620, 800, 480), 0.2, (900, 1200, 800), (2300, 2600, 2000), 0.2, 0.1, 9)
def canine_death(r): return _throat(r, (560, 640, 300, 170), 0.85, (850, 1000, 600), (2100, 2300, 1300), 0.3, 0.2, 14)
def boar_alert(r): return _sum(_throat(r, (95, 130, 90), 0.28, (350, 500, 300), (1300, 1500, 1100), 0.9, 0.5, 30), (_throat(r, (100, 140, 85), 0.35, (350, 520, 300), (1300, 1600, 1100), 0.9, 0.5, 30), 0.3, 1.0))
def boar_hurt(r): return _throat(r, (700, 980, 760), 0.28, (1200, 1500, 1200), (2800, 3200, 2600), 0.5, 0.2, 9)
def boar_death(r): return _throat(r, (900, 1050, 500, 160), 0.95, (1300, 1500, 700), (2900, 3000, 1500), 0.6, 0.3, 14)
def hoofed_alert(r): return _throat(r, (330, 390, 300), 0.45, (600, 750, 550), (1500, 1800, 1400), 0.4, 0.4, 14)
def hoofed_hurt(r): return _throat(r, (420, 520, 380), 0.3, (700, 900, 700), (1700, 2000, 1500), 0.4, 0.3, 12)
def hoofed_death(r): return _throat(r, (430, 380, 200), 0.9, (700, 650, 420), (1700, 1500, 1000), 0.5, 0.4, 14)
def small_alert(r): return _sum(*[(_throat(r, (2000, 2700, 2100), 0.07, (2400, 2600), (4600, 5200), 0.1, 0.2, 3), i * 0.1, 1.0) for i in range(3)])
def small_hurt(r): return _throat(r, (2300, 3000, 2200), 0.12, (2500, 2900), (5000, 5600), 0.1, 0.2, 3)
def small_death(r): return _throat(r, (2800, 2900, 1300), 0.4, (2700, 1700), (5200, 3000), 0.2, 0.2, 4)
def bird_alert(r): return _sum(*[(_throat(r, (520, 600, 470), 0.2, (1300, 1500, 1200), (2500, 2800, 2300), 0.7, 0.4, 14), i * 0.27, 1.0) for i in range(2)])
def bird_hurt(r): return _throat(r, (700, 850, 600), 0.16, (1500, 1700, 1300), (2700, 3000, 2500), 0.7, 0.4, 11)
def bird_death(r): return _throat(r, (760, 700, 350), 0.6, (1500, 1400, 800), (2800, 2600, 1500), 0.8, 0.5, 14)
def reptile_alert(r): return _hiss(r, 0.8, 2500, 9000, 0.3)
def reptile_hurt(r): return _sum(_hiss(r, 0.3, 1800, 8000), _throat(r, (260, 380, 240), 0.2, (800, 1000, 700), (2000, 2300, 1800), 0.6, 0.6, 16) * 0.5)
def reptile_death(r): return _sum(_hiss(r, 1.0, 1200, 7000, 0.6), _throat(r, (280, 200, 90), 0.8, (800, 600, 400), (1900, 1500, 900), 0.7, 0.5, 20) * 0.5)
def dragon_alert(r): return _sum(_throat(r, (62, 95, 88, 50), 1.5, (330, 620, 560, 300), (900, 1500, 1300, 800), 1.0, 0.6, 60), _throat(r, (124, 190, 170, 95), 1.4, (500, 900, 800, 400), (1500, 2100, 1900, 1100), 0.6, 0.3, 30) * 0.5)
def dragon_hurt(r): return _throat(r, (150, 230, 120), 0.5, (500, 800, 420), (1300, 1900, 1200), 0.9, 0.5, 34)
def dragon_death(r): return _throat(r, (140, 170, 90, 38), 2.1, (520, 700, 420, 240), (1500, 1800, 1100, 600), 1.0, 0.6, 50)
def giant_alert(r): return _throat(r, (52, 70, 60, 45), 1.2, (280, 480, 420, 260), (750, 1050, 900, 650), 0.8, 0.4, 50)
def giant_hurt(r): return _throat(r, (80, 100, 65), 0.45, (400, 520, 330), (900, 1150, 800), 0.8, 0.4, 36)
def giant_death(r): return _sum(_throat(r, (85, 90, 60, 34), 1.8, (430, 500, 340, 220), (950, 1050, 800, 500), 0.9, 0.4, 46), (hit_blunt(r) * 1.4, 1.35, 1.0))
def human_alert(r): return _throat(r, (150, 210, 180), 0.35, (560, 720, 620), (1150, 1300, 1150), 0.25, 0.15, 26)
def human_hurt(r): return _throat(r, (190, 220, 150), 0.24, (620, 760, 560), (1150, 1300, 1050), 0.3, 0.25, 24)
def human_death(r): return _throat(r, (210, 200, 130, 90), 0.95, (720, 700, 520, 400), (1250, 1200, 1000, 850), 0.35, 0.35, 30)
def undead_alert(r): return _throat(r, (88, 104, 92, 78), 1.3, (380, 520, 430, 330), (850, 1100, 1000, 800), 0.9, 0.7, 40, 0.06)
def undead_hurt(r): return _throat(r, (120, 130, 85), 0.4, (450, 560, 380), (950, 1200, 850), 0.9, 0.7, 30, 0.06)
def undead_death(r): return _sum(_throat(r, (125, 100, 70, 45), 1.5, (520, 450, 350, 250), (1100, 1000, 800, 600), 1.0, 0.9, 40, 0.07), *[(synth.bones(r) * 2.2, 0.9 + i * 0.09, r.uniform(0.4, 1)) for i in range(6)])
def ghost_alert(r): return _throat(r, (330, 520, 410, 300), 1.6, (700, 1000, 900, 600), (1700, 2100, 1900, 1500), 0.05, 0.6, 9, 0.02, 0.35)
def ghost_hurt(r): return _throat(r, (560, 720, 430), 0.5, (900, 1200, 800), (2000, 2400, 1800), 0.1, 0.6, 7, 0.03, 0.35)
def ghost_death(r): return _throat(r, (720, 820, 480, 190), 1.9, (1100, 1300, 800, 450), (2300, 2500, 1800, 1100), 0.1, 0.8, 10, 0.03, 0.35)
def goblin_alert(r): return _sum(_throat(r, (290, 400, 330), 0.16, (800, 1100, 900), (1900, 2300, 2000), 0.5, 0.2, 18), (_throat(r, (340, 470, 300), 0.24, (850, 1200, 800), (2000, 2500, 1900), 0.5, 0.2, 18), 0.2, 1.0))
def goblin_hurt(r): return _throat(r, (420, 560, 360), 0.2, (950, 1250, 850), (2100, 2500, 1900), 0.5, 0.3, 15)
def goblin_death(r): return _throat(r, (520, 560, 320, 170), 0.8, (1100, 1200, 800, 520), (2300, 2400, 1700, 1200), 0.6, 0.3, 20)
def insect_alert(r): return _crackle(r, 0.55, 30, 1800, 7000) + _hiss(r, 0.55, 3000, 9000, 0.8) * 0.5
def insect_hurt(r): return _sum(_hiss(r, 0.2, 2500, 9000, 0.5), _crackle(r, 0.2, 9, 1500, 6000))
def insect_death(r): return _sum(_hiss(r, 0.8, 1800, 8000, 0.8), _crackle(r, 0.8, 34, 1200, 6000), (hit_flesh(r), 0.1, 0.4))
def aquatic_alert(r): return _sum(_throat(r, (70, 120, 85), 0.8, (300, 480, 320), (800, 1000, 750), 0.7, 0.7, 34, 0.09), step_water(r) * 0.4)
def aquatic_hurt(r): return _sum(_throat(r, (130, 190, 110), 0.3, (420, 600, 380), (950, 1200, 900), 0.7, 0.7, 24, 0.09), step_water(r) * 0.6)
def aquatic_death(r): return _sum(_throat(r, (160, 130, 60), 1.2, (520, 420, 260), (1100, 900, 650), 0.8, 0.8, 34, 0.1), (step_water(r), 0.7, 1.0), (step_water(r), 0.95, 0.6))
def wisp_alert(r): return _sum(*[(_tone((r.uniform(900, 1300), r.uniform(1500, 2100)), 0.3, 0.3, (1, 0, .3), 0.03), i * 0.13, 0.7) for i in range(3)])
def wisp_hurt(r): return _tone((2100, 900), 0.25, 0.22, (1, 0, .4), 0.01)
def wisp_death(r): return _sum(_tone((1900, 260), 0.9, 0.7, (1, .2, .3), 0.01), _crackle(r, 0.8, 16, 3000, 11000) * 0.4)
def horror_alert(r): return _sum(_throat(r, (58, 71, 49), 1.4, (300, 700, 260), (900, 2100, 700), 1.0, 0.9, 60, 0.12), _tone((233, 247), 1.4, 3, (1, .5, .5, .3), 0.4) * 0.25)
def horror_hurt(r): return _throat(r, (110, 190, 70), 0.45, (500, 1100, 350), (1500, 2600, 900), 1.0, 0.9, 36, 0.14)
def horror_death(r): return _sum(_throat(r, (190, 140, 80, 30), 2.0, (900, 700, 420, 200), (2400, 1900, 1000, 500), 1.0, 1.0, 50, 0.14), (shadow_hit(r), 1.1, 0.6))


VOICES = ("canine", "boar", "hoofed", "small", "bird", "reptile", "dragon", "giant", "human", "undead", "ghost", "goblin",
          "insect", "aquatic", "wisp", "horror")


# --- things and interface -------------------------------------------------------

def _pluck(notes, gap, instrument=synth.harp, seconds=0.5, volume=1.0):
    return lambda r: _sum(*[(instrument(midi_hz(m), seconds, r), i * gap, volume) for i, m in enumerate(notes)])


def coin(r):
    return _metal(r, r.uniform(2300, 3000), 0.22, 5) * 0.5


def money(r): return _sum(*[(coin(r), at + r.uniform(0, 0.02), r.uniform(0.5, 1)) for at in (0, 0.06, 0.13, 0.17, 0.26)])
def loot_open(r): return _sum(filtered(_n(r, 0.22), 400, 3000) * envelope(samples(0.22), 0.08, 0.12) * 0.7, (_tone((180, 240), 0.1, 0.1, (1, .5, .3)), 0.08, 0.6))
def loot_item(r): return _sum(filtered(_n(r, 0.1), 500, 3500) * envelope(samples(0.1), 0.02, 0.07) * 0.6, (_tone((330, 480), 0.09, 0.09, (1, .3)), 0.03, 0.8))
def loot_rare(r): return _sum(_pluck((74, 81, 86, 90), 0.08)(r), _shimmer(r, _notes("holy"), 1.0, 0.5) * 0.3)
def page(r): return _sum(_whoosh(r, 0.2, 1200, 4500, 0.6), (filtered(_n(r, 0.05), 1000, 6000) * decay(samples(0.05), 0.04), 0.13, 0.7))
def bag(r): return _sum(filtered(_n(r, 0.16), 300, 1800) * envelope(samples(0.16), 0.04, 0.1), (coin(r) * 0.25, 0.06, 1.0))
def ui_click(r): return _sum(_tone((900, 620), 0.035, 0.03) * 0.8, filtered(_n(r, 0.012), 1500, 7000) * 0.5)
def ui_open(r): return _sum(_tone((300, 420), 0.09, 0.09, (1, .4)) * 0.7, _whoosh(r, 0.13, 700, 2600) * 0.5)
def ui_close(r): return _sum(_tone((420, 280), 0.09, 0.08, (1, .4)) * 0.7, _whoosh(r, 0.12, 600, 2000) * 0.4)
def ui_error(r): return _sum(_tone(147, 0.14, 0.12, (1, .6, .4)), (_tone(139, 0.16, 0.13, (1, .6, .4)), 0.1, 1.0))
def ui_message(r): return _pluck((81, 86), 0.09, synth.chime)(r)

def quest_accept(r): return _sum(page(r) * 0.4, (_pluck((62, 69, 74), 0.11, synth.lute)(r), 0.1, 1.0))
def quest_progress(r): return _pluck((74, 81), 0.08)(r)
def quest_ready(r): return _pluck((69, 74, 78, 81), 0.1)(r)
def quest_done(r): return _sum(_pluck((62, 66, 69, 74), 0.1, synth.lute, 0.8)(r), (synth.horn(midi_hz(62), 0.9, r), 0.42, 0.5), (synth.horn(midi_hz(69), 0.9, r), 0.42, 0.45), (synth.bell(midi_hz(74), 0.3, r, 2.2), 0.42, 0.6))
def quest_fail(r): return _pluck((65, 62, 57), 0.17, synth.lute, 0.8)(r)


def level_up(r):
    """The first notes of the theme of the Veil, with everything."""
    line = [(synth.horn(midi_hz(m), s, r), at, 0.6) for m, at, s in ((62, 0, .3), (69, .3, .45), (67, .78, .16), (66, .94, .16), (69, 1.1, 1.3))]
    chord = [(synth.choir(midi_hz(m), 1.5, r), 1.1, 0.8) for m in (50, 57, 62, 66)]
    return _sum(*line, *chord, (synth.bell(midi_hz(74), 0.5, r, 3.0), 1.1, 0.8), (synth.war_drum(r), 0, 0.8), (synth.war_drum(r), 1.1, 1.0), (_shimmer(r, _notes("holy"), 1.6, 0.7), 1.1, 0.3))


def achievement(r): return _sum(_pluck((67, 71, 74, 79), 0.1, synth.dulcimer)(r), (synth.bell(midi_hz(79), 0.3, r, 2.0), 0.4, 0.6))
def door_open(r): return _sum((_tone(190, 0.08, 0.07, (1, .5)), 0, 0.8), (_fit(creak(r), 0.8), 0.06, 1.6))
def door_close(r): return _sum((_fit(creak(r), 0.35), 0, 0.8), (_tone((130, 62), 0.3, 0.22, (1, .4)), 0.3, 1.5), (filtered(_n(r, 0.08), 200, 1800) * decay(samples(0.08), 0.06), 0.3, 1.0), (_metal(r, 700, 0.12, 4), 0.36, 0.3))
def door_heavy(r): return _sum((_fit(creak(r), 1.2), 0, 1.3), (noise(samples(1.3), r, 40, 300) * envelope(samples(1.3), 0.3, 0.4), 0, 0.35), (_tone((95, 36), 0.9, 0.6, (1, .4)), 1.15, 1.7), (filtered(_n(r, 0.2), 80, 900) * decay(samples(0.2), 0.15), 1.15, 1.0))


def _fit(x, seconds):
    n = min(len(x), samples(seconds))
    return x[:n] * envelope(n, 0.01, min(0.12, seconds / 3))


def bell_big(r): return synth.bell(midi_hz(45), 1.0, r, 7.0)
def bell_small(r): return synth.bell(midi_hz(69), 0.5, r, 2.6)


def danger(r):
    """An area on the ground is about to hurt: two low, rising beats."""
    one = _tone((98, 147), 0.3, 0.4, (1, .6, .4, .2), 0.02)
    return _sum(one, (one, 0.24, 1.2), (_whoosh(r, 0.6, 200, 1300, 0.9), 0, 0.5))


def danger_hit(r): return _sum(_tone((120, 34), 0.8, 0.6, (1, .3)) * 1.6, filtered(_n(r, 0.5), 60, 1800, 1) * decay(samples(0.5), 0.35))
def boss_start(r): return _sum((synth.horn(midi_hz(38), 1.8, r), 0, 1.0), (synth.horn(midi_hz(45), 1.7, r), 0.1, 0.8), (synth.horn(midi_hz(39), 1.1, r), 0.9, 0.7), (synth.war_drum(r), 0, 1.2), (synth.war_drum(r), 0.9, 1.4))
def boss_phase(r): return _sum((synth.horn(midi_hz(44), 0.9, r), 0, 0.9), (synth.horn(midi_hz(45), 0.9, r), 0, 0.7), (synth.war_drum(r), 0, 1.3))
def own_death(r): return _sum((synth.bell(midi_hz(50), 0.5, r, 4.5), 0, 0.9), (synth.choir(midi_hz(50), 2.0, r), 0.1, 0.9), (synth.choir(midi_hz(51), 1.2, r), 0.1, 0.4))
def resurrect(r): return _sum(_whoosh(r, 1.4, 500, 5000, 0.85) * 0.5, (_shimmer(r, _notes("holy"), 1.4, 0.4), 0.6, 0.6), (synth.choir(midi_hz(62), 1.2, r), 0.5, 0.6), (synth.choir(midi_hz(69), 1.2, r), 0.5, 0.5))
def teleport(r): return _sum(_whoosh(r, 1.0, 250, 4500, 0.8), (_shimmer(r, _notes("arcane"), 0.9, 0.3), 0.55, 0.5))
def gather_ore(r): return _sum(*[(_metal(r, r.uniform(1300, 1500), 0.25, 5) * 0.6 + np.pad(filtered(_n(r, 0.05), 500, 5000), (0, samples(0.25) - samples(0.05))), i * 0.5, 1.0) for i in range(2)])
def gather_herb(r): return _sum((step_grass(r), 0, 1), (step_grass(r), 0.17, 0.8), (_tone((300, 160), 0.07, 0.05), 0.24, 0.6))
def craft(r): return _sum(*[(_metal(r, 1000, 0.35, 6) * 0.5, i * 0.42, 1.0) for i in range(2)], (_tone((200, 90), 0.1, 0.08), 0, 0.6), (_tone((200, 90), 0.1, 0.08), 0.42, 0.6))
def gallop(r): return _sum(*[(step_dirt(r), i * 0.42 + d, 1.0) for i in range(4) for d in (0, 0.1, 0.2)])


def thunder(r):
    seconds = 4.0
    n = samples(seconds)
    x = noise(n, r, 28, 160, 1.5) * decay(n, 3.0)
    for _ in range(9):
        add_at(x, filtered(_n(r, 0.4), 60, 900, 1) * decay(samples(0.4), 0.3), int(r.random() ** 2 * n * 0.5), r.uniform(0.4, 1.4))
    return x * envelope(n, 0.02, 1.2)


def splash(r): return _sum(step_water(r) * 1.2, (step_water(r), 0.08, 0.9), _tone((140, 70), 0.15, 0.1))


def effects():
    table = {}

    def put(name, function, takes=1, peak_db=-4.0):
        table[name] = (function, takes, peak_db)

    for ground in ("grass", "dirt", "sand", "stone", "wood", "snow", "mud", "water", "metal", "flesh"):
        put("step_" + ground, globals()["step_" + ground], 4)
    for blow, takes in (("swing", 3), ("hit_flesh", 4), ("hit_blunt", 3), ("hit_armor", 3), ("hit_crit", 2), ("parry", 2), ("block", 2),
                        ("arrow_shot", 2), ("arrow_hit", 2)):
        put(blow, globals()[blow], takes)
    for school in ("physical", "holy", "fire", "nature", "frost", "shadow", "arcane"):
        put(school + "_cast", globals()[school + "_cast"])
        put(school + "_go", globals()[school + "_go"], 2)
        if school != "physical":
            put(school + "_hit", globals()[school + "_hit"], 2)
    put("heal", heal, 2)
    for voice in VOICES:
        put(voice + "_alert", globals()[voice + "_alert"], 2)
        put(voice + "_hurt", globals()[voice + "_hurt"], 2)
        put(voice + "_death", globals()[voice + "_death"])
    for name in ("loot_open", "loot_rare", "page", "bag", "ui_click", "ui_open", "ui_close", "ui_error", "ui_message", "quest_accept", "quest_progress",
                 "quest_ready", "quest_done", "quest_fail", "level_up", "achievement", "door_open", "door_close", "door_heavy", "bell_big",
                 "bell_small", "danger", "danger_hit", "boss_start", "boss_phase", "own_death", "resurrect", "teleport", "gather_ore",
                 "gather_herb", "craft", "gallop"):
        put(name, globals()[name])
    put("loot_item", loot_item, 2)
    put("money", money, 3)
    put("splash", splash, 2)
    put("thunder", thunder, 3, -2.0)
    return table
