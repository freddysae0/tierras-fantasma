"""Versions of the family monstruos: monsters, spirits and people.

First comes the anatomy: a throat that is a real one (each pulse is different,
the mouth moves, the air goes out with each pulse) and what is not a throat
(bones, springs, rocks, ink). Then, each creature: three individuals, and each
of them has its four voices: it sees you, it attacks, it is hurt, it dies.
"""
import numpy as np

import synth
from candidates.kit import *

# Where a human mouth resonates with each vowel, and how open it is.
VOWELS = {"a": (730, 1200, 2550, 1), "e": (540, 1800, 2550, .8), "i": (300, 2250, 3000, .6), "o": (500, 900, 2450, .75),
          "u": (330, 740, 2300, .5), "m": (250, 1050, 2250, .12), "A": (950, 1450, 2800, 1), "r": (480, 1250, 1750, .7)}


# --- the throat ---------------------------------------------------------------

def line(points, n):
    """Goes through those values, evenly spaced, in n steps."""
    points = np.atleast_1d(np.asarray(points, float))
    return np.interp(np.linspace(0, 1, n), np.linspace(0, 1, len(points)), points) if len(points) > 1 else np.full(n, points[0])


def shape(x, *loud):
    return x * line(loud, len(x))


def level(x):
    return x / (np.abs(x).max() + 1e-9)


def _tract(x, hz, mouth, size, width):
    """x through a throat and a mouth that moves. Each resonance is a real one
    (it rings after each pulse, never before), so it is filtered in pieces."""
    piece, hop, turns = 1024, 256, 3072
    n = len(x)
    x = np.concatenate([np.zeros(piece), x, np.zeros(piece)])
    starts = np.arange(0, len(x) - piece, hop)
    at = np.clip((starts - piece / 2) / n, 0, 1)
    f = np.fft.rfftfreq(turns, 1 / SR)[None, :]
    keys = np.array([VOWELS[v] for v in mouth], float)
    keys = np.stack([np.interp(at, np.linspace(0, 1, len(keys)), keys[:, i]) for i in range(4)]) if len(keys) > 1 else np.repeat(keys.T, len(at), 1)
    note = np.interp(at, np.linspace(0, 1, n), hz)
    # Whoever shouts high opens the mouth until it resonates with the note.
    first = np.maximum(keys[0] / size, note * 1.03)
    second = np.maximum(keys[1] / size, first * 1.25)
    centres = [first, second, np.maximum(keys[2] / size, second * 1.2)]
    k = 4
    while (2 * k - 1) * 500 / size < 11000:
        centres.append(np.full(len(at), (2 * k - 1) * 500 / size))
        k += 1
    gain = 1 / (1 + 1j * f / (500 / size ** .5 + 7000 * keys[3][:, None]))
    for c in centres:
        c = c[:, None]
        wide = (55 / size ** .5 + .075 * c) * width
        gain = gain * c ** 2 / (c ** 2 - f ** 2 + 1j * f * wide)
    window = .5 - .5 * np.cos(2 * np.pi * np.arange(piece) / piece)
    parts = np.fft.irfft(np.fft.rfft(np.stack([x[s:s + piece] for s in starts]) * window, turns) * gain * (.3 + .7 * keys[3][:, None]), turns)
    out = np.zeros(len(x) + turns)
    for s, part in zip(starts, parts):
        out[s:s + turns] += part
    return out[piece:piece + n]


def voice(r, f, seconds, mouth="a", size=1.0, loud=(1,), jitter=.02, shimmer=.15, sub=0.0, press=.5, air=.2, grit=0.0, drift=.025, shake=None,
          attack=.012, release=.35, width=1.0):
    """A throat. f and loud go through their values; mouth, through its vowels.

    size    length of the throat: 1 a man, .6 a goblin, 3 a giant
    jitter, shimmer   how different each pulse is in time and in strength
    sub     every other pulse weaker: the roar of the false cords
    press   0 loose and airy, 1 tight and bright
    grit    phlegm: the voice breaks off for moments
    shake   (times per second, depth) of a neigh, a sob or a laugh"""
    seconds *= r.uniform(.96, 1.04)
    n = samples(seconds)
    slow = np.interp(np.linspace(0, 1, 2 * n), np.linspace(0, 1, max(4, int(seconds * 9))), r.standard_normal(max(4, int(seconds * 9))))
    hz = line(f, 2 * n) * r.uniform(.97, 1.03) * (1 + drift * slow)
    beat = 1.0
    if shake:
        wave = np.sin(2 * np.pi * shake[0] * np.arange(2 * n) / (2 * SR) * (1 + .1 * slow) + r.random() * 6)
        hz = hz * (1 + shake[1] * wave)
        beat = 1 - min(.85, shake[1] * 3) * (.5 - .5 * wave)
    turn = np.floor(np.cumsum(hz) / (2 * SR)).astype(int)
    hz = hz * (1 + jitter * np.clip(r.standard_normal(turn[-1] + 2), -2.5, 2.5)[turn])
    phase = np.cumsum(hz) / (2 * SR)
    turn = np.floor(phase).astype(int)
    strong = np.clip(1 + shimmer * r.standard_normal(turn[-1] + 2), .1, 2)
    strong[1::2] *= 1 - sub
    strong[2::3] *= 1 - sub * .35
    lasts = .85 - .5 * press
    a = (phase % 1) / lasts
    flow = np.where(a < 1, 6.75 * a ** 2 * (1 - a), 0) * strong[turn] * beat
    pulse = np.where(a < 1, 2 * a - 3 * a ** 2, 0) * strong[turn] * beat
    # Made twice as fine, so that high notes do not fold; a tight throat is brighter.
    bright = np.arange(n // 2 + 1) * SR / n * size ** .5 / 1800
    pulse = np.fft.irfft(np.fft.rfft(pulse)[:n // 2 + 1] * (1 + (1 + 4 * press) * bright) / (1 + bright), n)
    flow, hz = flow[::2], hz[::2]
    wind = filtered(r.standard_normal(n), 250 / size, 9000) * (.3 + .7 * flow)
    if grit:
        knots = np.clip(1.25 - 1.5 * grit * r.random(max(4, int(seconds * 75))), .04, 1)
        broken = np.interp(np.linspace(0, 1, n), np.linspace(0, 1, len(knots)), knots)
        pulse, wind = pulse * broken, wind * (.5 + .5 * broken)
    x = level(_tract(pulse, hz, mouth, size, width)) + air * level(_tract(wind, hz * 0, mouth, size, width))
    return shape(x, *loud) * envelope(n, attack, seconds * release)


def breath(r, seconds, mouth="a", size=1.0, loud=(.2, 1, 0), width=1.0, grit=0.0):
    """Air without a voice, through the same mouth."""
    n = samples(seconds * r.uniform(.96, 1.04))
    x = filtered(r.standard_normal(n), 200 / size, 9000)
    if grit:
        x = x * np.clip(line(1.2 - 1.5 * grit * r.random(max(4, int(seconds * 60))), n), .05, 1)
    return shape(level(_tract(x, np.zeros(n), mouth, size, width)), *loud) * envelope(n, .008, seconds * .3)


def being(**nature):
    """An individual: a voice that always has the same throat."""
    return lambda r, f, seconds, mouth="a", **now: voice(r, f, seconds, mouth, **{**nature, **now})


def babble(r, say, line_, gap, vowels, each=.09, **now):
    """Syllables that are not words: one for each note of the line."""
    return mix(*[(say(r, (f * 1.08, f, f * .92), each * r.uniform(.8, 1.3), "m" + "".join(r.choice(list(vowels), 2)), **now), i * gap * r.uniform(.93, 1.07), r.uniform(.7, 1))
                 for i, f in enumerate(line_)])


def snort(r, seconds, size=1.6, rate=27):
    """The lips of a horse, that flap with the air."""
    x = breath(r, seconds, "mum", size, (.7, 1, .5, .1), 1.6)
    t = np.arange(len(x)) / SR
    return mix(level(x * (.15 + .85 * np.abs(np.sin(np.pi * rate * t * (1 - .25 * t / seconds))) ** 2)), (thump(r, 70, seconds, .8), 0, .25))


# --- what is not a throat -------------------------------------------------------

def run(r, seconds, rates, piece, loud=(1, 1), uneven=.12):
    """A piece again and again, as many times per second as the rates say."""
    x = np.zeros(samples(seconds + .25))
    at = 0.0
    while at < seconds:
        here = at / seconds
        synth.add_at(x, piece(r), samples(at), np.interp(here, np.linspace(0, 1, len(loud)), loud) * r.uniform(.65, 1))
        at += r.uniform(1 - uneven, 1 + uneven) / np.interp(here, np.linspace(0, 1, len(rates)), rates)
    return x


def bone(r, low=700, high=1700, seconds=.09):
    return struck(r, "bone", r.uniform(low, high), seconds * r.uniform(.7, 1.3), .7)


def collapse(r, seconds, count, piece, thud=70):
    """Something loose that comes apart and falls: a lot at once, and the last ones roll."""
    late = lambda i: seconds * (i / count) ** 1.9
    return mix((thump(r, thud, .2, .6), .02, .7), *[(piece(r), late(i) + r.uniform(0, .02), (1 - .75 * i / count) * r.uniform(.5, 1)) for i in range(count)])


def body(r, at_knee=.0, heavy=80):
    """Someone who falls: knees, body and clothes."""
    return mix((thump(r, heavy * 1.4, .16, .7), at_knee, .6), (thump(r, heavy, .28, .6), at_knee + .16, 1), (rub(r, .3, 300, 2600, 1, .5), at_knee + .12, .25))


def wet(r, seconds, count, low=180, high=900, foam=.1):
    return level(water(r, seconds, count, low, high, foam))


def gurgle(r, x, amount=.6, low=150, high=700):
    """A voice with water in the throat: bubbles interrupt it and sound in it."""
    n = len(x)
    gates = np.clip(1.3 - 1.6 * amount * r.random(max(5, int(n / SR * 24))), .05, 1)
    return level(x * line(gates, n)) + wet(r, n / SR, int(n / SR * 26) + 3, low, high, .05)[:n] * amount * envelope(n, .005, .05)


def under(x, high=700):
    """Behind a lot of water."""
    return level(filtered(x, 50, high, 1.5))


def rocks(r, seconds, count, low=140, high=520, bunch=1.0, hard=.55):
    def one(r):
        f = np.exp(r.uniform(np.log(low), np.log(high)))
        return struck(r, "stone", f, 30 / f * r.uniform(.7, 1.3), hard)
    return level(grains(r, seconds, count, one, bunch, .4))


def grind(r, seconds, low=90, high=1800, loud=(.4, 1, .3)):
    """Stone against stone, slowly: it catches and lets go."""
    n = samples(seconds)
    catches = line(np.abs(r.standard_normal(max(5, int(seconds * 55)))) ** 1.6, n)
    x = level(filtered(r.standard_normal(n), low, high, 1.2) * catches) + rocks(r, seconds, int(seconds * 45), low * 1.5, high / 2.5) * .7
    return shape(x, *loud) * envelope(n, .01, seconds * .25)


def spring(r, f, seconds, wobble=16):
    """A steel spring that jumps: its partials are far apart and they all sway."""
    n = samples(seconds)
    t = np.arange(n) / SR
    sway = np.cumsum(1 + .07 * np.exp(-3 * t / seconds) * np.sin(2 * np.pi * wobble * t * (1 + .6 * t / seconds))) / SR
    x = sum(np.sin(2 * np.pi * f * k ** 1.7 * r.uniform(.98, 1.02) * sway + r.random() * 6) * decay(n, seconds / k ** .5) / k ** .7 for k in range(1, 9) if f * k ** 1.7 < 11000)
    return level(x + filtered(r.standard_normal(n), 1200, 8000) * decay(n, .02) * 2) * envelope(n, .0008, seconds * .3)


def cog(r, f=1500):
    """A tooth of a wheel against its catch."""
    return mix((struck(r, "iron", f * r.uniform(.95, 1.05), .05, .8), 0, .7), (struck(r, "wood", f * .3, .04, .6), .002, .7))


def rubbed(r, f, seconds, partials=(1, .35, .15), dirt=.12, loud=(0, 1, .7, 0)):
    """Glass or metal with a finger or a bow round its edge."""
    n = samples(seconds)
    hz = line(f, n) * (1 + .014 * line(r.standard_normal(max(4, int(seconds * 18))), n))
    x = sum(p * np.sin(2 * np.pi * np.cumsum(hz * (1, 2.32, 4.25, 6.6)[i]) / SR + r.random() * 6) for i, p in enumerate(partials))
    trembling = 1 - .3 * np.abs(line(r.standard_normal(max(4, int(seconds * 40))), n)).clip(0, 1.5)
    scrape = level(filtered(r.standard_normal(n), np.mean(f) * 1.5, np.mean(f) * 5 + 2000))
    return shape(level(x * trembling) + dirt * scrape, *loud) * envelope(n, .006, seconds * .3)


def flap(r, seconds=.28, big=1.0):
    """A stroke of a skin wing: the air it pushes and the skin that tightens."""
    return mix((level(whoosh(r, seconds, 90 / big, 900 / big, .4)), 0, 1), (thump(r, 62 / big, .16, .8), seconds * .35, .7), (rub(r, .08, 500, 3500, 1, .4), seconds * .4, .35))


def pop(r, f=300):
    """A sucker that comes off."""
    return mix((bubble(r, f, .07), 0, 1), (filtered(r.standard_normal(samples(.02)), 500, 4500) * decay(samples(.02), .015), 0, .35))


def tail(x, seconds=.8, wet_=.3, dark=3000):
    return room(x, seconds, wet_, dark)


# --- people -----------------------------------------------------------------------

def clink(r):
    """The rings of a coat of mail."""
    return grains(r, .16, 9, lambda r: struck(r, "iron", r.uniform(2300, 4200), .05, .4), 1.2) * .8


brute = being(size=1.12, sub=.35, press=.75, air=.14, grit=.25, jitter=.03)
lad = being(size=.94, press=.4, air=.35, jitter=.02)
veteran = being(size=1.03, sub=.55, press=.6, air=.7, grit=.65, jitter=.06, shimmer=.35)

HIGHWAYMAN = (
    ("Bruto de pecho ancho", {
        "alert": lambda r: mix((brute(r, (105, 165, 120), .3, "eao", loud=(.8, 1, .4)), 0, 1), (rub(r, .25, 300, 2500), .12, .15)),
        "attack": lambda r: mix((brute(r, (120, 150, 88), .27, "ao", loud=(1, .8, .2)), 0, 1), (breath(r, .16, "ao", 1.1, (.8, 0)), .2, .25)),
        "hurt": lambda r: brute(r, (150, 175, 105), .2, "oam", loud=(1, .9, .2)),
        "death": lambda r: mix((brute(r, (165, 150, 100, 68), .7, "aaou", loud=(1, .8, .5, .1), grit=.45), 0, 1), (breath(r, .4, "ou", 1.1, (.6, .2, 0)), .58, .3), (body(r), .5, .8))}),
    ("Joven y asustado", {
        "alert": lambda r: mix((breath(r, .16, "ie", .92, (.2, 1)), 0, .55), (lad(r, (185, 290, 240), .22, "ea", loud=(.7, 1, .4)), .15, 1)),
        "attack": lambda r: lad(r, (230, 280, 190), .24, "iae", press=.7, loud=(.7, 1, .2)),
        "hurt": lambda r: mix((lad(r, (290, 400, 270), .16, "iai"), 0, 1), (breath(r, .16, "e", .92, (.1, 1, 0)), .16, .4)),
        "death": lambda r: mix((lad(r, (340, 300, 190), .3, "ae", loud=(1, .7, .2)), 0, 1), (breath(r, .18, "o", .92, (.1, 1)), .33, .35),
                               (lad(r, (190, 165, 120), .42, "eum", air=.8, loud=(.7, .5, .05)), .52, .7), (body(r, 0, 95), .72, .6))}),
    ("Veterano ronco, con malla", {
        "alert": lambda r: mix((veteran(r, (78, 92, 74), .38, "mrm", loud=(.6, 1, .5)), 0, 1), (breath(r, .14, "e", 1, (1, .1)), .34, .4), (clink(r), .2, .3)),
        "attack": lambda r: mix((veteran(r, (98, 118, 76), .32, "erao", loud=(.6, 1, .3)), 0, 1), (clink(r), .1, .4)),
        "hurt": lambda r: mix((veteran(r, (118, 96), .16, "em", press=.9), 0, 1), (breath(r, .22, "ie", 1, (1, .4, 0), grit=.4), .1, .6), (clink(r), .02, .5)),
        "death": lambda r: mix((veteran(r, (112, 98, 70, 44), .95, "arou", loud=(1, .6, .6, .1), grit=.85), 0, 1), (body(r, 0, 70), .62, .8), (clink(r), .8, .6), (clink(r), .92, .35))}),
)

mumbler = being(size=1.0, press=.35, air=.55, jitter=.012, drift=.01)
cantor = being(size=1.1, press=.5, air=.1, jitter=.008, shimmer=.08, drift=.012)
drinker = being(size=.98, press=.75, air=.5, sub=.3, grit=.35)

CULTIST = (
    ("Reza entre dientes, deprisa", {
        "alert": lambda r: mix((babble(r, mumbler, (112, 112, 118, 112, 112, 106, 126), .088, "eiou"), 0, 1), (breath(r, .2, "ie", 1, (.1, 1)), .66, .4)),
        "attack": lambda r: babble(r, mumbler, (125, 132, 185), .085, "ieo", press=.7),
        "hurt": lambda r: mix((mumbler(r, (190, 150), .11, "ei", press=.7), 0, 1), (babble(r, mumbler, (118, 112), .07, "iu", .06), .13, .5)),
        "death": lambda r: mix((mumbler(r, (200, 150), .2, "ae", press=.7), 0, 1), (babble(r, mumbler, (118, 112, 106, 95, 82), .13, "ouu", .11, air=1.1), .24, .75), (breath(r, .4, "eu", 1, (.8, 0)), .9, .4), (body(r), .8, .6))}),
    ("Canta y desafina, en su cripta", {
        "alert": lambda r: tail(mix((cantor(r, (110, 111, 110, 104, 98), .8, "ooau", attack=.03), 0, 1), (cantor(r, (156, 155, 156, 166, 170), .75, "uoo", attack=.04), .04, .6)), 1.4, .35),
        "attack": lambda r: tail(mix((cantor(r, (147, 150, 208), .3, "oa", press=.75), 0, 1), (cantor(r, (208, 212, 220), .3, "ua", press=.7), 0, .6)), .8, .2),
        "hurt": lambda r: tail(cantor(r, (220, 233, 156), .22, "oau", press=.8, jitter=.04), .8, .2),
        "death": lambda r: tail(mix((cantor(r, (165, 160, 139, 104, 78), 1.1, "aoou", loud=(1, .8, .6, .1)), 0, 1), (cantor(r, (233, 220, 208, 131), .9, "aou", loud=(1, .5, .1)), 0, .6), (body(r), .85, .6)), 1.8, .35)}),
    ("Voz tragada hacia dentro", {
        "alert": lambda r: mix((backwards(drinker(r, (95, 130, 175, 150), .5, "uoea", release=.6)), 0, 1), (drinker(r, (150, 92), .22, "ao"), .52, .9)),
        "attack": lambda r: mix((breath(r, .1, "ie", .95, (.3, 1)), 0, .5), (drinker(r, (240, 175, 120), .2, "eao"), .09, 1)),
        "hurt": lambda r: mix((backwards(drinker(r, (280, 420), .16, "ia", release=.7)), 0, 1), (breath(r, .1, "u", 1, (1, 0)), .15, .5)),
        "death": lambda r: mix((backwards(drinker(r, (210, 160, 300), .4, "iea", release=.7)), 0, .9), (drinker(r, (165, 120, 60), .55, "aoum", grit=.7, loud=(1, .6, .1)), .42, 1), (body(r), .75, .65))}),
)

# --- the dead -----------------------------------------------------------------------

drowned = being(size=1.35, sub=.6, press=.5, air=.35, grit=.4, jitter=.05, shimmer=.3)
croaker = being(size=1.15, sub=.3, press=.95, air=.55, jitter=.22, shimmer=.5, drift=.08, width=.7)
sunken = being(size=1.1, press=.6, air=.1, jitter=.03, sub=.2)


def bubbles(r, seconds, count, low=200, high=800):
    return level(grains(r, seconds, count, lambda r: bubble(r, r.uniform(low, high), r.uniform(.04, .13)), 1, .4))


DRAUGR = (
    ("Pulmones encharcados", {
        "alert": lambda r: gurgle(r, drowned(r, (62, 84, 78, 58), 1.0, "uoau", loud=(.4, 1, .8, .2), attack=.05), .6),
        "attack": lambda r: gurgle(r, drowned(r, (88, 118, 72), .42, "oau"), .45),
        "hurt": lambda r: mix((gurgle(r, drowned(r, (125, 92), .24, "au"), .5), 0, 1), (wet(r, .2, 7, 300, 1100, .2), .12, .5)),
        "death": lambda r: mix((gurgle(r, drowned(r, (112, 95, 66, 40), 1.1, "aouu", loud=(1, .8, .5, .1)), .8), 0, 1), (body(r, 0, 60), .8, .8), (wet(r, .6, 26, 250, 1300, .5), .98, .7))}),
    ("Garganta seca de sal", {
        "alert": lambda r: mix((croaker(r, (24, 38, 30, 20), .95, "eaar", loud=(.6, 1, .7, .4), attack=.02), 0, 1), (breath(r, .8, "ae", 1.1, (.1, .8, 0), grit=.4), .15, .3)),
        "attack": lambda r: mix((croaker(r, (46, 78, 40), .36, "eA"), 0, 1), (breath(r, .3, "ea", 1.1, (1, .4, 0)), .02, .45)),
        "hurt": lambda r: mix((croaker(r, (85, 48), .2, "ae"), 0, 1), (crackle(r, .15, 8, 900, 4500), .02, .4)),
        "death": lambda r: mix((croaker(r, (62, 44, 26, 11), 1.25, "Aaeu", loud=(1, .9, .7, .5)), 0, 1), (breath(r, .9, "aeu", 1.1, (.9, .5, 0)), .5, .4), (body(r, 0, 95), 1.1, .7),
                               (rub(r, .5, 1500, 6000, 1, 1), 1.25, .2))}),
    ("Grita desde debajo del agua", {
        "alert": lambda r: mix((under(sunken(r, (120, 175, 160, 105), .85, "uaou", attack=.03), 750), 0, 1), (bubbles(r, .9, 16), .1, .5)),
        "attack": lambda r: mix((under(sunken(r, (170, 245, 150), .32, "oao"), 1000), 0, 1), (bubbles(r, .32, 9, 300, 1000), .03, .6)),
        "hurt": lambda r: mix((under(sunken(r, (250, 170), .17, "au"), 1100), 0, 1), (bubbles(r, .28, 9, 400, 1400), .05, .7)),
        "death": lambda r: mix((under(sunken(r, (235, 200, 120, 75), .95, "aaou", loud=(1, .8, .4, .1)), 800), 0, 1), (bubbles(r, .9, 34, 220, 900), .15, .7), *[(bubble(r, 420 - 60 * i, .12), 1.1 + .17 * i, .5 - .1 * i) for i in range(4)])}),
)


def teeth(r):
    return bone(r, 1300, 2300, .045)


def big_bone(r):
    return mix((struck(r, "hollow_wood", r.uniform(260, 520), .16, .55), 0, .8), (bone(r, 500, 900, .1), 0, .6))


def sinew(r, f, seconds):
    """A dry tendon: it does not slide, it goes in little jerks and loses fibres."""
    x = level(squeak(r, f, seconds, .35, .8))
    jerks = line(np.abs(r.standard_normal(max(5, int(seconds * 85)))).clip(.1, 1.6), len(x))
    return level(x * jerks + .5 * level(rub(r, seconds, 700, 4500, 1, 1))[:len(x)])


SKELETON = (
    ("Castañetea los dientes", {
        "alert": lambda r: mix((run(r, .28, (19, 24), teeth, (.6, 1)), 0, 1), (run(r, .3, (26, 15), teeth, (1, .5)), .4, 1), (bone(r, 500, 700, .12), .38, .7)),
        "attack": lambda r: mix((run(r, .14, (30, 40), teeth, (.4, .8)), 0, .8), (bone(r, 750, 900, .12), .15, 1), (struck(r, "bone", 1900, .06, 1), .155, .9)),
        "hurt": lambda r: mix((bone(r, 850, 1100, .1), 0, 1), (run(r, .12, (34, 20), teeth, (.8, .3)), .03, .7)),
        "death": lambda r: mix((run(r, .4, (32, 9), teeth, (1, .7)), 0, .8), (collapse(r, .7, 24, lambda r: bone(r, 700, 1900)), .42, 1), (run(r, .25, (12, 5), teeth, (.5, .2)), 1.15, .5))}),
    ("Huesos grandes y huecos", {
        "alert": lambda r: tail(mix(*[(struck(r, "hollow_wood", f, .24, .5), at, v) for f, at, v in ((230, 0, .8), (310, .15, .6), (275, .24, .7), (410, .46, 1))], (grains(r, .5, 9, big_bone), .05, .4)), .4, .15),
        "attack": lambda r: mix((whoosh(r, .2, 250, 1300, .7), 0, .7), (big_bone(r), 0, .5), (struck(r, "hollow_wood", 240, .24, .8), .15, 1), (big_bone(r), .19, .8)),
        "hurt": lambda r: mix((struck(r, "hollow_wood", 340, .15, .9), 0, 1), (big_bone(r), .05, .7), (big_bone(r), .1, .4)),
        "death": lambda r: tail(mix((collapse(r, 1.1, 20, big_bone, 55), 0, 1), *[(struck(r, "hollow_wood", 380 + 14 * i, .09, .5), .95 + .3 * (1 - .72 ** i), .6 * .8 ** i) for i in range(9)]), .5, .15)}),
    ("Tendones secos que rechinan", {
        "alert": lambda r: mix((sinew(r, (170, 420), .42), 0, .7), (run(r, .4, (7, 16), lambda r: bone(r, 1000, 1500, .05)), .12, .6), (sinew(r, (520, 380), .16), .5, .8), (bone(r, 900, 1300, .06), .64, 1)),
        "attack": lambda r: mix((sinew(r, (260, 760), .17), 0, .9), (struck(r, "bone", 1250, .07, 1), .16, 1), (crackle(r, .12, 7, 1200, 6000), .16, .6)),
        "hurt": lambda r: mix((crackle(r, .16, 11, 900, 5500), 0, 1), (sinew(r, (800, 520), .13), .03, .7), (bone(r, 1100, 1500, .06), 0, .8)),
        "death": lambda r: mix((sinew(r, (700, 240), .5), 0, .8), (crackle(r, .5, 26, 900, 6000), .05, .7), *[(synth._string(f, .22, r, .7, .3, .15), at, .8) for f, at in ((190, .3), (143, .48))], (collapse(r, .55, 30, lambda r: bone(r, 1200, 2700, .05), 110), .52, .9))}),
)

mourner = being(size=.85, press=.25, air=.45, jitter=.008, shimmer=.06, drift=.02)
frozen = being(size=.95, press=.3, air=.25, jitter=.01, drift=.008)


def moan_wind(r, seconds, mouth, loud, size=1.0):
    """Wind that has a mouth: air with resonances so narrow that they whistle."""
    return mix((level(breath(r, seconds, mouth, size, loud, .16)), 0, 1), (breath(r, seconds, mouth, size * 1.7, loud, .5), 0, .35))


def cluster(r, seconds, f, steps, mouth, loud):
    return mix(*[(frozen(r, tuple(np.array(f) * 2 ** (s / 12)), seconds * r.uniform(.9, 1), mouth, loud=loud, attack=.03), r.uniform(0, .03), 1) for s in steps])


WRAITH = (
    ("Mujer que llora lejos", {
        "alert": lambda r: tail(mourner(r, (310, 470, 440, 330), 1.1, "uoau", loud=(.3, 1, .8, .1), attack=.05, shake=(6, .025)), 1.6, .5),
        "attack": lambda r: tail(mourner(r, (420, 690, 560), .45, "uae", press=.55, loud=(.6, 1, .2)), .9, .35),
        "hurt": lambda r: tail(mourner(r, (720, 560), .24, "ao", shake=(11, .06)), .9, .35),
        "death": lambda r: tail(mourner(r, (620, 660, 430, 300, 205), 1.6, "aaouu", loud=(.8, 1, .7, .4, 0), shake=(5.5, .05), air=.7), 2.2, .55)}),
    ("Viento con boca, sin voz", {
        "alert": lambda r: tail(moan_wind(r, 1.1, "uoaeu", (.25, 1, .7, .9, 0)), 1.0, .25),
        "attack": lambda r: moan_wind(r, .45, "uai", (.5, 1, 0), .9),
        "hurt": lambda r: moan_wind(r, .28, "iau", (1, .6, 0), .8),
        "death": lambda r: tail(mix((moan_wind(r, 1.5, "aeoum", (1, .8, .9, .4, 0), 1.1), 0, 1), (breath(r, .5, "e", 1, (0, 1, 0)), 1.2, .15)), 1.6, .35)}),
    ("Varios helados a la vez", {
        "alert": lambda r: tail(mix((cluster(r, 1.0, (220, 226, 208), (0, 1, 6.5), "uoo", (.4, 1, .1)), 0, 1), (crackle(r, .8, 14, 4000, 11000), .1, .25)), 1.3, .35),
        "attack": lambda r: tail(mix((cluster(r, .4, (300, 340, 250), (0, 1.2, 7), "oao", (1, .9, .1)), 0, 1), (crackle(r, .3, 12, 3500, 11000), 0, .5)), .7, .25),
        "hurt": lambda r: tail(mix((cluster(r, .22, (430, 330), (0, 1, 6), "ao", (1, .4)), 0, 1), (struck(r, "glass", 2100, .16, .7), 0, .35)), .7, .25),
        "death": lambda r: tail(mix((cluster(r, 1.4, (330, 300, 210, 130), (0, 1.1, 6.6, 12.4), "aoou", (1, .9, .6, 0)), 0, 1), (crackle(r, 1.2, 40, 2500, 10000, 1), .3, .45), *[(struck(r, "glass", r.uniform(1500, 3000), .25, .6), 1 + .07 * i, .3) for i in range(5)]), 1.6, .35)}),
)

# --- small ones ----------------------------------------------------------------------


def flicker(r, seconds, low=500, high=3500, loud=(.4, 1, 0)):
    """A small flame moved by the air."""
    n = samples(seconds)
    return shape(level(filtered(r.standard_normal(n), low, high) * line(r.random(max(5, int(seconds * 32))) ** 1.5, n)), *loud) * envelope(n, .006, seconds * .3)


def jingle(r, line_, seconds=.45):
    """Small bells of bronze, never in tune with each other."""
    return mix(*[(mix((struck(r, "bronze", f * r.uniform(.98, 1.02), seconds, .3), 0, .8), (struck(r, "glass", f * 1.03, seconds * .5, .1), .004, .3)), at, v) for f, at, v in line_])


def spit(r, f, seconds, loud=(1, .6, 0)):
    """A flame that whistles: it has a note, but mostly air."""
    n = samples(seconds)
    note = np.sin(2 * np.pi * np.cumsum(line(f, n) * (1 + .03 * line(r.standard_normal(max(4, int(seconds * 45))), n))) / SR)
    breathy = level(filtered(r.standard_normal(n), min(f) * .8, max(f) * 1.6)) * (.4 + .6 * np.abs(note))
    return shape(note * .45 + breathy * .7, *loud) * envelope(n, .006, seconds * .35)


WISP = (
    ("Campanillas que tropiezan", {
        "alert": lambda r: tail(jingle(r, ((1050, 0, .8), (1490, .13, .7), (1112, .2, .8), (1580, .41, 1))), .8, .25),
        "attack": lambda r: mix((jingle(r, ((1580, 0, .7), (1112, .06, .8), (1675, .12, 1)), .28), 0, 1), (flicker(r, .3), .02, .4)),
        "hurt": lambda r: jingle(r, ((1490, 0, 1), (1580, .03, .9)), .22),
        "death": lambda r: tail(jingle(r, ((1580, 0, 1), (1490, .1, .9), (1112, .23, .8), (1050, .41, .7), (742, .68, .8)), .6), 1.2, .3)}),
    ("Cristal frotado que llama", {
        "alert": lambda r: tail(mix((rubbed(r, (690, 735, 930, 925), .9), 0, 1), (rubbed(r, (975, 980, 1240), .7), .2, .4)), 1.0, .3),
        "attack": lambda r: mix((rubbed(r, (800, 1500), .32, loud=(.6, 1, 0), dirt=.35), 0, 1), (struck(r, "glass", 1500, .16, .8), .22, .7)),
        "hurt": lambda r: mix((struck(r, "glass", 1250, .2, .9), 0, .8), (rubbed(r, (1300, 1050), .22, loud=(1, 0), dirt=.4), 0, .7)),
        "death": lambda r: tail(mix((rubbed(r, (930, 900, 610, 330), 1.1, loud=(.9, 1, .7, 0), dirt=.2), 0, 1), *[(struck(r, "glass", r.uniform(1300, 3200), .2, .8), .8 + .05 * i, .5 - .06 * i) for i in range(6)]), 1.0, .25)}),
    ("Llama que silba y se ríe", {
        "alert": lambda r: mix((spit(r, (700, 1050, 980), .28), 0, 1), *[(spit(r, (1250 - 90 * i, 950 - 80 * i), .09), .3 + .11 * i, .9) for i in range(4)], (flicker(r, .8), 0, .5)),
        "attack": lambda r: mix((spit(r, (600, 1700), .26, (.6, 1, 0)), 0, 1), (flicker(r, .4, 300, 3000, (.3, 1, 0)), .05, .9)),
        "hurt": lambda r: mix((spit(r, (1600, 900), .13), 0, 1), (crackle(r, .16, 9, 2000, 8000), 0, .7)),
        "death": lambda r: mix((spit(r, (1400, 1100, 420), .6, (1, .7, 0)), 0, 1), (flicker(r, .9, 250, 2600, (1, .6, 0)), 0, .7), (hiss(r, .6, 2500, 8000), .5, .35), (crackle(r, .5, 8, 1500, 6000), .55, .4))}),
)

chatter = being(size=.62, press=.8, air=.12, jitter=.02, sub=.12, width=.8)
miner = being(size=.78, press=.85, air=.3, jitter=.06, sub=.5, grit=.4, shimmer=.3)
mite = being(size=.42, press=.6, air=.2, jitter=.015, drift=.04)


def tongue(r):
    return mix((struck(r, "hollow_wood", r.uniform(900, 1300), .035, .5), 0, 1), (bubble(r, 900, .03), .004, .5))


KOBOLD = (
    ("Charlatán de nariz tapada", {
        "alert": lambda r: babble(r, chatter, (310, 390, 340, 470, 360, 520), .1, "iea"),
        "attack": lambda r: mix((chatter(r, (380, 460), .07, "mi"), 0, .8), (chatter(r, (430, 620, 450), .22, "iae", sub=.35), .09, 1)),
        "hurt": lambda r: chatter(r, (520, 710, 430), .18, "ieim", sub=.3),
        "death": lambda r: mix((chatter(r, (640, 700, 420), .32, "iae", sub=.3), 0, 1), (babble(r, chatter, (380, 330, 270, 200), .13, "eou", .1), .34, .7))}),
    ("Viejo cascarrabias de mina", {
        "alert": lambda r: mix((tongue(r), 0, .7), (tongue(r), .1, .6), (miner(r, (170, 225, 150), .26, "mrar"), .2, 1), (miner(r, (190, 140), .18, "rem"), .5, .8)),
        "attack": lambda r: mix((miner(r, (200, 270, 165), .32, "rAr", grit=.55), 0, 1), (tongue(r), .33, .5)),
        "hurt": lambda r: mix((miner(r, (300, 210), .16, "ar"), 0, 1), (tongue(r), .17, .5)),
        "death": lambda r: mix((miner(r, (290, 230, 150, 90), .75, "Arou", grit=.7, loud=(1, .8, .6, .1)), 0, 1), (tongue(r), .85, .4), (thump(r, 120, .18), .78, .6), (rocks(r, .25, 6, 500, 1100), .86, .35))}),
    ("Diminuto, como una rata lista", {
        "alert": lambda r: mix((mite(r, (780, 1050, 900), .08, "ie"), 0, .8), (mite(r, (820, 1180, 940), .09, "ei"), .13, .9), (mite(r, (900, 1450, 1250, 700), .22, "iaei"), .28, 1)),
        "attack": lambda r: mix((mite(r, (1150, 1550, 900), .2, "ia", sub=.4, press=.9), 0, 1), (run(r, .08, (38, 45), lambda r: bone(r, 2500, 3400, .02)), .19, .6)),
        "hurt": lambda r: mite(r, (1300, 1750, 1250), .13, "ii"),
        "death": lambda r: mix((mite(r, (1650, 1700, 1100), .24, "iai"), 0, 1), (mite(r, (1150, 900, 520), .3, "ieu", loud=(.8, .6, .1), air=.5), .3, .7), (thump(r, 190, .1), .62, .4))}),
)

sneerer = being(size=.6, press=.55, air=.9, jitter=.03, grit=.2)
cackler = being(size=.7, press=.95, air=.35, jitter=.09, sub=.55, shimmer=.35)
ember = being(size=.75, press=.7, air=.15, jitter=.03, sub=.25)


def two_ember(r, f, seconds, mouth, **now):
    """The same small devil, and another one, bigger, that says it with it."""
    low = {**now, "size": 1.7, "sub": .5}
    return mix((ember(r, f, seconds, mouth, **now), 0, 1), (ember(r, tuple(np.array(f) * .372), seconds, mouth, **low), .012, .8))


IMP = (
    ("Risita entre dientes", {
        "alert": lambda r: mix(*[(mix((sneerer(r, (430 - 20 * i, 360 - 20 * i), .06, "ie"), 0, .8), (hiss(r, .07, 3500, 9000), 0, .35)), .095 * i, .65 + .35 * (i % 3 == 1)) for i in range(6)]),
        "attack": lambda r: mix((hiss(r, .12, 3000, 9000), 0, .6), (sneerer(r, (450, 640, 520), .2, "iei", press=.8), .07, 1)),
        "hurt": lambda r: mix((sneerer(r, (680, 520), .11, "ei", press=.8), 0, 1), (hiss(r, .15, 3500, 9000), .06, .5)),
        "death": lambda r: mix((sneerer(r, (700, 560), .18, "ae", press=.8), 0, 1), *[(sneerer(r, (420 - 55 * i, 340 - 50 * i), .08, "ieu"[i % 3]), .25 + i * (.1 + .018 * i), .8 - .13 * i) for i in range(5)], (hiss(r, .4, 2500, 8000), .85, .35))}),
    ("Carcajada de cuervo", {
        "alert": lambda r: mix(*[(cackler(r, f, d, "Aa"), at, v) for f, d, at, v in (((330, 440, 300), .15, 0, 1), ((320, 390, 290), .09, .19, .8), ((310, 370, 270), .09, .3, .75), ((290, 350, 240), .13, .41, .8))]),
        "attack": lambda r: cackler(r, (360, 560, 330), .27, "eAa", grit=.3),
        "hurt": lambda r: cackler(r, (610, 420), .14, "Ae"),
        "death": lambda r: mix((cackler(r, (560, 600, 380), .3, "Aa", grit=.3), 0, 1), (cackler(r, (330, 260), .11, "a"), .37, .7), (cackler(r, (270, 200), .13, "ao"), .53, .6), (cackler(r, (205, 90), .3, "ou", grit=.7), .72, .55))}),
    ("Dos voces con brasas", {
        "alert": lambda r: mix((two_ember(r, (350, 420, 300), .12, "ea"), 0, .9), (two_ember(r, (380, 470, 290), .3, "oau"), .16, 1), (crackle(r, .6, 22, 1200, 7000), 0, .4)),
        "attack": lambda r: mix((two_ember(r, (380, 540, 320), .28, "oae"), 0, 1), (flicker(r, .4, 200, 2600, (.5, 1, 0)), .04, .7), (crackle(r, .35, 14, 1200, 7000), .05, .4)),
        "hurt": lambda r: mix((two_ember(r, (590, 400), .16, "ae"), 0, 1), (crackle(r, .2, 12, 1500, 8000), 0, .5)),
        "death": lambda r: mix((two_ember(r, (560, 480, 280, 170), .6, "aaou", loud=(1, .8, .5, .1)), 0, 1), (whoosh(r, .5, 250, 2600, .3), .5, .8), (crackle(r, .8, 34, 1000, 7000), .3, .5), (hiss(r, .5, 2000, 7000), .7, .25))}),
)

# --- between beast and person ----------------------------------------------------------

pup = being(size=1.0, press=.6, air=.25, jitter=.025, sub=.15, width=.8)
singer = being(size=.87, press=.35, air=.22, jitter=.006, shimmer=.05, drift=.012)
bull_seal = being(size=1.6, press=.8, air=.4, jitter=.06, sub=.6, shimmer=.3, grit=.3)

SELKIE = (
    ("Foca joven que casi canta", {
        "alert": lambda r: mix((pup(r, (290, 380, 300), .15, "mao"), 0, .8), (pup(r, (300, 440, 495, 440, 392), .6, "moaou", sub=0, shake=(6, .02)), .2, 1), (wet(r, .3, 7, 400, 1500), .1, .15)),
        "attack": lambda r: mix((pup(r, (330, 520, 300), .22, "oAo", sub=.4), 0, 1), (pup(r, (300, 400, 260), .13, "oa", sub=.4), .22, .7)),
        "hurt": lambda r: pup(r, (520, 640, 430), .22, "oau", sub=.25),
        "death": lambda r: tail(mix((pup(r, (560, 600, 440), .35, "aou", sub=.3), 0, 1), (pup(r, (392, 440, 350, 247), .75, "ouum", sub=0, loud=(.8, .7, .4, 0), shake=(5, .02)), .38, .75), (wet(r, .5, 14), .8, .3)), .9, .2)}),
    ("Mujer en una cueva marina", {
        "alert": lambda r: tail(mix((singer(r, (294, 294, 440, 415, 349), 1.0, "uoaou", loud=(.5, .8, 1, .7, .1), attack=.04, shake=(5.4, .018)), 0, 1), (wet(r, .8, 7, 700, 1700, 0), .2, .15)), 1.8, .5),
        "attack": lambda r: tail(mix((singer(r, (440, 622, 587), .32, "oae", press=.65), 0, 1), (bull_seal(r, (150, 190, 120), .24, "oa", size=1.2), .05, .5)), .9, .25),
        "hurt": lambda r: tail(singer(r, (698, 554), .2, "aeo", press=.6, jitter=.02), .9, .3),
        "death": lambda r: tail(mix((singer(r, (587, 554, 440, 370, 294), 1.3, "aaoum", loud=(1, .8, .7, .4, 0), shake=(5, .025), air=.4), 0, 1), (wet(r, .8, 22, 300, 1300, .6), 1.0, .45)), 2.0, .45)}),
    ("Macho viejo que ladra", {
        "alert": lambda r: mix(*[(bull_seal(r, (105, 150, 95), .2, "uAo"), at, v) for at, v in ((0, .8), (.27, 1))], (snort(r, .3, 1.7, 22), .55, .5)),
        "attack": lambda r: mix((bull_seal(r, (120, 195, 105), .34, "oAo", grit=.45), 0, 1), (wet(r, .3, 12, 300, 1200, .5), .08, .45)),
        "hurt": lambda r: mix((bull_seal(r, (210, 145), .18, "Ao"), 0, 1), (snort(r, .15, 1.6, 30), .15, .5)),
        "death": lambda r: mix((bull_seal(r, (190, 170, 105, 58), .9, "Aaou", grit=.5, loud=(1, .9, .6, .1)), 0, 1), (thump(r, 55, .35), .85, 1), (wet(r, .7, 30, 250, 1300, .7), .88, .7))}),
)

colt = being(size=1.35, press=.75, air=.25, jitter=.03, sub=.2)
black = being(size=1.75, press=.65, air=.35, jitter=.04, sub=.5)
donkey = being(size=1.3, press=.9, air=.25, jitter=.05, sub=.4, grit=.2)


def neigh(r, say, high, low, seconds, rate=11, depth=.11, **now):
    """It starts very high and comes down shaking, and the chest comes in at the end."""
    f = (high * .8, high, high * .85, (high * low) ** .5, low)
    return say(r, f, seconds, "ieaou", shake=(rate, depth), loud=(.6, 1, .9, .7, .15), **now)


def chuckle(r, say, f, count, gap=.12, mouth="ao"):
    return mix(*[(say(r, (f * (1.1 - .05 * i), f * (.8 - .04 * i)), gap * .72, mouth), i * gap, 1 - .1 * i) for i in range(count)])


POOKA = (
    ("Relincho que acaba en risa", {
        "alert": lambda r: mix((neigh(r, colt, 980, 480, .65), 0, 1), (chuckle(r, colt, 330, 4), .62, .85)),
        "attack": lambda r: mix((neigh(r, colt, 1150, 620, .32, 14), 0, 1), (snort(r, .18), .28, .6)),
        "hurt": lambda r: colt(r, (850, 1200, 800), .2, "iae", shake=(17, .07)),
        "death": lambda r: mix((neigh(r, colt, 1050, 260, 1.0, 9, .13), 0, 1), (chuckle(r, colt, 210, 3, .17, "ou"), 1.02, .5), (thump(r, 60, .3), .95, .6))}),
    ("Caballo negro, risa honda", {
        "alert": lambda r: mix((snort(r, .34, 1.9, 24), 0, .9), (chuckle(r, black, 118, 4, .15, "oa"), .36, 1)),
        "attack": lambda r: mix((black(r, (150, 290, 130), .36, "oAo", grit=.35), 0, 1), (struck(r, "stone", 420, .1, .8), .3, .5)),
        "hurt": lambda r: mix((black(r, (330, 210), .17, "Ao"), 0, 1), (snort(r, .2, 1.8, 30), .13, .6)),
        "death": lambda r: mix((neigh(r, black, 430, 95, .95, 8, .12, grit=.3), 0, 1), (snort(r, .5, 1.9, 17), .9, .6), (thump(r, 48, .4), .92, .9))}),
    ("Rebuzno burlón", {
        "alert": lambda r: mix((backwards(donkey(r, (640, 760, 700), .2, "ii", air=.6)), 0, .6), (donkey(r, (250, 300, 220), .24, "Aa"), .2, 1), (backwards(donkey(r, (700, 820, 720), .15, "ie", air=.6)), .45, .55), (donkey(r, (240, 280, 180), .26, "Aao"), .6, .95)),
        "attack": lambda r: mix((backwards(donkey(r, (760, 600), .1, "i")), 0, .5), (donkey(r, (290, 390, 230), .26, "aAo", grit=.4), .09, 1)),
        "hurt": lambda r: mix((donkey(r, (520, 380), .11, "Ae"), 0, 1), (backwards(donkey(r, (680, 820), .1, "i", air=.7)), .12, .5)),
        "death": lambda r: mix(*[(mix((backwards(donkey(r, (560 - 90 * i, 700 - 90 * i), .13, "ie", air=.8)), 0, .5), (donkey(r, (290 - 45 * i, 200 - 45 * i), .24 + .05 * i, "Aou"), .13, 1)), .37 * i + .03 * i * i, 1 - .27 * i) for i in range(3)], (thump(r, 65, .3), 1.2, .6))}),
)

raw_man = being(size=1.1, press=.7, air=.3, sub=.4, grit=.35, jitter=.05)
raw_horse = being(size=1.8, press=.7, air=.4, sub=.55, grit=.4, jitter=.06, shimmer=.3)


def meat(r, seconds, loud=(.5, 1, 0)):
    """Something wet and bare that moves."""
    n = samples(seconds)
    x = filtered(r.standard_normal(n), 180, 1500) * line(np.abs(r.standard_normal(max(5, int(seconds * 22)))) ** 1.4, n)
    return shape(level(x) + wet(r, seconds, int(seconds * 22) + 3, 160, 650, .05)[:n] * .8, *loud) * envelope(n, .008, seconds * .25)


NUCKELAVEE = (
    ("Caballo y hombre a la vez", {
        "alert": lambda r: mix((neigh(r, raw_horse, 560, 190, 1.05, 8, .1), 0, 1), (raw_man(r, (120, 172, 158, 92), 1.0, "oaAo", loud=(.4, 1, .9, .1)), .06, .9)),
        "attack": lambda r: mix((raw_horse(r, (300, 480, 210), .36, "iAo"), 0, .9), (raw_man(r, (170, 235, 130), .3, "Aao"), .03, 1)),
        "hurt": lambda r: mix((raw_horse(r, (620, 400), .2, "ia"), 0, .8), (raw_man(r, (230, 160), .2, "am"), .02, 1)),
        "death": lambda r: mix((neigh(r, raw_horse, 600, 80, 1.5, 7, .13), 0, 1), (raw_man(r, (240, 215, 140, 85), .9, "Aaou", loud=(1, .9, .5, .1)), .1, .9), (thump(r, 45, .45), 1.25, 1), (meat(r, .5), 1.25, .5))}),
    ("Aliento húmedo, carne desnuda", {
        "alert": lambda r: mix((breath(r, .5, "uae", 1.9, (.1, .6, 1), grit=.3), 0, .8), (snort(r, .45, 2.1, 19), .5, 1), (meat(r, .8), .1, .45)),
        "attack": lambda r: mix((snort(r, .22, 1.7, 31), 0, .9), (meat(r, .3, (1, .5, 0)), .06, .8), (breath(r, .3, "Aa", 1.6, (1, .5, 0), grit=.5), .1, .7)),
        "hurt": lambda r: mix((meat(r, .24, (1, .4, 0)), 0, 1), (snort(r, .24, 1.6, 34), .04, .8)),
        "death": lambda r: mix((snort(r, .4, 1.9, 24), 0, .9), (breath(r, .5, "ea", 1.9, (.2, 1), grit=.4), .42, .5), (snort(r, .8, 2.3, 13), .9, .8), (thump(r, 45, .45), 1.0, 1), (meat(r, .8, (1, .5, 0)), 1.02, .7))}),
    ("Relincho podrido y lento", {
        "alert": lambda r: gurgle(r, neigh(r, raw_horse, 250, 62, 1.35, 5.5, .16, size=2.4), .4, 120, 450),
        "attack": lambda r: gurgle(r, raw_horse(r, (105, 215, 78), .5, "uAo", size=2.4, shake=(9, .1)), .35, 120, 500),
        "hurt": lambda r: gurgle(r, raw_horse(r, (260, 135), .3, "Ao", size=2.3), .35, 150, 550),
        "death": lambda r: mix((gurgle(r, neigh(r, raw_horse, 290, 36, 1.9, 4.5, .17, size=2.5), .65, 110, 420), 0, 1), (thump(r, 40, .5), 1.55, 1), (bubbles(r, .7, 12, 130, 400), 1.6, .6))}),
)

child = being(size=.62, press=.3, air=.35, jitter=.008)
swarm = being(size=.55, press=.9, air=.2, jitter=.12, sub=.4)
deep = being(size=3.4, press=.7, air=.5, sub=.6, jitter=.08, shimmer=.35, grit=.3)


def many(r, count, low, high, seconds, bend, mouth, spread=.12):
    """A lot of small throats, each one with its note and its hurry."""
    x = mix(*[(swarm(r, tuple(np.exp(r.uniform(np.log(low), np.log(high))) * np.array(bend)), seconds * r.uniform(.6, 1), mouth, size=r.uniform(.45, 1.6)), r.uniform(0, spread), r.uniform(.4, 1)) for _ in range(count)])
    return level(x)


def bell_back(r, f, seconds):
    return backwards(fit(synth.bell(f, .2, r, seconds), seconds, .1)) / .5


HORROR = (
    ("Niño, campana y huesos", {
        "alert": lambda r: mix((bell_back(r, 233, .7), 0, .7), (child(r, (370, 392, 277), .55, "uom", attack=.03), .03, .7), (run(r, .35, (9, 34), bone), .55, .9), (deep(r, (45, 38), .5, "u"), .5, .5)),
        "attack": lambda r: mix((run(r, .12, (45, 60), bone), 0, .8), (child(r, (420, 930), .2, "uA", press=.8, sub=.5), .08, 1), (struck(r, "bronze", 247, .3, .7), .22, .8)),
        "hurt": lambda r: mix((struck(r, "bronze", 311, .3, .9), 0, .8), (backwards(child(r, (620, 880), .2, "ia")), 0, .8), (bone(r), .06, .9)),
        "death": lambda r: tail(mix((child(r, (880, 740, 415, 104), 1.0, "Aaou", loud=(1, .9, .7, .3), sub=.3), 0, .9), (bell_back(r, 220, .9), .1, .8), (struck(r, "bronze", 110, 1.0, .7), 1.0, 1), (collapse(r, .5, 22, bone), 1.05, .7)), 1.2, .25)}),
    ("Enjambre de gargantas", {
        "alert": lambda r: mix((many(r, 11, 90, 700, .9, (.7, 1.2, 1), "uia", .25), 0, 1), (run(r, .7, (25, 60), teeth, (.2, 1)), .2, .5)),
        "attack": lambda r: mix((many(r, 9, 150, 900, .36, (1, 1.7, .8), "oAi", .06), 0, 1), (run(r, .15, (60, 70), teeth), .2, .6)),
        "hurt": lambda r: many(r, 9, 300, 1300, .24, (1.4, .8), "ia", .05),
        "death": lambda r: mix((many(r, 13, 160, 1100, 1.2, (1.3, 1, .35), "Aiou", .45), 0, 1), (run(r, 1.1, (70, 4), teeth, (1, .4)), .3, .6), (swarm(r, (300, 90), .25, "um"), 1.6, .25))}),
    ("Respira al revés, muy hondo", {
        "alert": lambda r: mix((backwards(deep(r, (34, 52, 70), .8, "Aou", release=.7)), 0, 1), (rubbed(r, (1480, 1390, 1570), .7, dirt=.6), .15, .22), (deep(r, (64, 40), .45, "oA"), .8, .9)),
        "attack": lambda r: mix((backwards(level(deep(r, (60, 95), .22, "aA", release=.8))), 0, .9), (rubbed(r, (900, 1700), .2, dirt=.8, loud=(.3, 1)), .03, .35), (boom(r, .3, 58, 1200), .2, .7)),
        "hurt": lambda r: mix((backwards(deep(r, (120, 70), .24, "oA", size=2.6, release=.8)), 0, 1), (rubbed(r, (2100, 1500), .22, dirt=.8, loud=(1, 0)), 0, .4)),
        "death": lambda r: mix((deep(r, (95, 82, 50, 26), 1.0, "Aaou"), 0, 1), (backwards(deep(r, (110, 60, 30), .8, "Aou", release=.8)), .85, .9), (rubbed(r, (1600, 1450, 700, 260), 1.5, dirt=.5), .1, .25), (thump(r, 45, .3), 1.64, .9))}),
)

# --- the enormous ones -------------------------------------------------------------------

monitor = being(size=1.9, press=.5, air=1.1, sub=.5, grit=.5, jitter=.08, shimmer=.4)
rooster = being(size=1.0, press=.95, air=.25, sub=.45, jitter=.05, grit=.25, width=.8)
croc = being(size=2.6, press=.85, air=.3, sub=.35, jitter=.1, shimmer=.45, width=.8)


def scales(r, seconds, loud=(.4, 1, .2)):
    return shape(level(rub(r, seconds, 900, 4800, 2, 1)), *loud)


BASILISK = (
    ("Siseo con grava", {
        "alert": lambda r: mix((hiss(r, .85, 1800, 6500, .5), 0, 1), (monitor(r, (58, 72, 50), .8, "eao", attack=.04), .05, .6), (rocks(r, .7, 14, 350, 1000), .1, .4)),
        "attack": lambda r: mix((breath(r, .28, "ea", 1.5, (1, .8, 0), grit=.3), 0, 1), (monitor(r, (95, 130, 70), .28, "eA"), .02, .7), (rocks(r, .16, 6, 400, 1000), .2, .7)),
        "hurt": lambda r: mix((monitor(r, (170, 110), .2, "ea"), 0, .9), (hiss(r, .22, 1800, 7000), 0, .7), (rocks(r, .15, 4, 450, 1100), .02, .5)),
        "death": lambda r: mix((monitor(r, (130, 100, 62, 34), 1.1, "Aeou", loud=(1, .8, .5, .1)), 0, 1), (hiss(r, 1.1, 1200, 5500, .6), .2, .6), (rocks(r, .7, 26, 200, 900, 1.5), .95, .9))}),
    ("Gallo de piedra", {
        "alert": lambda r: mix((rooster(r, (420, 560), .1, "oa"), 0, .8), (rooster(r, (480, 720, 690, 380), .5, "oAAo", loud=(.8, 1, .9, .1)), .14, 1), (grind(r, .5, 200, 2200), .25, .45)),
        "attack": lambda r: mix((rooster(r, (560, 860, 470), .22, "aAe", grit=.45), 0, 1), (struck(r, "stone", 520, .1, 1), .18, .9), (scales(r, .15), .05, .3)),
        "hurt": lambda r: mix((rooster(r, (900, 640), .13, "Ae"), 0, 1), (struck(r, "stone", 780, .07, .9), 0, .6)),
        "death": lambda r: mix((rooster(r, (700, 780, 560, 290, 140), .85, "AAaou", grit=.5, loud=(.9, 1, .8, .5, .1)), 0, 1), (grind(r, .8, 150, 1800, (.1, 1, .5)), .45, .7), (struck(r, "stone", 170, .3, .7), 1.2, 1), (rocks(r, .4, 12, 300, 900, 1.6), 1.24, .6))}),
    ("Caimán que se va cuajando", {
        "alert": lambda r: mix((croc(r, (21, 30, 26, 19), 1.05, "oaou", attack=.03), 0, 1), (crackle(r, .8, 12, 700, 4000, 1), .2, .4)),
        "attack": lambda r: mix((croc(r, (40, 66), .22, "uA"), 0, .8), (struck(r, "hollow_wood", 210, .16, 1), .2, 1), (struck(r, "stone", 480, .08, 1), .203, .7)),
        "hurt": lambda r: mix((croc(r, (74, 46), .24, "Ao"), 0, 1), (crackle(r, .16, 9, 800, 5000), 0, .7)),
        "death": lambda r: mix((croc(r, (60, 42, 24, 9), 1.35, "Aaou", loud=(1, .9, .8, .5)), 0, 1), (crackle(r, 1.2, 46, 600, 4500, .7), .1, .7), (grind(r, .5, 120, 1500, (.2, 1, 0)), .95, .6), (struck(r, "stone", 130, .35, .5), 1.42, 1))}),
)

serpent = being(size=3.0, press=.75, air=.45, sub=.6, jitter=.05, shimmer=.3, grit=.2)
hisser = being(size=2.5, press=.4, air=1.6, sub=.4, jitter=.06, grit=.4)


def layered(r, say, f, seconds, mouth, **now):
    """An enormous animal: several bodies of air that do not move together."""
    f = np.array(f, float)
    return mix((say(r, tuple(f), seconds, mouth, **now), 0, 1), (say(r, tuple(f * 1.93), seconds * .93, mouth, **{**now, "size": 1.7}), .03, .5),
               (say(r, tuple(f * .52), seconds, mouth, **{**now, "size": 4.2, "press": .9}), .015, .6))


def wind_whistle(r, f, seconds, loud=(.4, 1, .8, 0)):
    """The old whistle of the snake in its cave: a note with much air round it."""
    n = samples(seconds)
    hz = line(f, n) * (1 + .03 * line(r.standard_normal(max(4, int(seconds * 12))), n))
    phase = 2 * np.pi * np.cumsum(hz) / SR
    air_ = level(filtered(r.standard_normal(n), 300, 7000))
    return shape(np.sin(phase) * (.75 + .25 * air_) + .18 * np.sin(2 * phase) + .28 * air_, *loud) * envelope(n, .02, seconds * .3)


LINDWORM = (
    ("Rugido hondo con escamas", {
        "alert": lambda r: tail(mix((push(layered(r, serpent, (48, 78, 72, 42), 1.5, "oAao", loud=(.5, 1, .9, .1), attack=.04), 1.6), 0, 1), (scales(r, 1.3), .1, .25)), 1.4, .25),
        "attack": lambda r: mix((push(layered(r, serpent, (75, 128, 62), .55, "oAo"), 1.8), 0, 1), (scales(r, .4), .05, .35)),
        "hurt": lambda r: push(layered(r, serpent, (135, 165, 85), .42, "Aao"), 1.5),
        "death": lambda r: tail(mix((push(layered(r, serpent, (120, 132, 78, 48, 26), 2.0, "AAaou", loud=(1, .9, .7, .5, .1)), 1.6), 0, 1), (boom(r, .8, 42, 700), 1.7, 1), (scales(r, .9, (1, .5, 0)), 1.75, .4)), 1.6, .25)}),
    ("Siseo de caverna y alas", {
        "alert": lambda r: tail(mix((hisser(r, (40, 55, 38), 1.3, "uae", loud=(.3, 1, .2), attack=.05), 0, 1), (hiss(r, 1.2, 1200, 5500, .35), .05, .5), (flap(r, .36, 1.4), .35, .8), (flap(r, .36, 1.4), .85, .9)), 1.6, .3),
        "attack": lambda r: mix((flap(r, .3, 1.3), 0, .9), (hisser(r, (80, 110, 60), .42, "eAa", loud=(.8, 1, .1)), .1, 1), (hiss(r, .4, 1500, 6000), .1, .5)),
        "hurt": lambda r: mix((hisser(r, (160, 105), .3, "Ae", press=.7), 0, 1), (flap(r, .26, 1.2), .08, .7)),
        "death": lambda r: tail(mix((hisser(r, (120, 95, 58, 30), 1.7, "Aaeu", loud=(1, .8, .6, 0)), 0, 1), *[(flap(r, .3 + .05 * i, 1.4), .25 + .3 * i + .06 * i * i, .9 - .15 * i) for i in range(4)], (boom(r, .7, 45, 600), 1.75, .9)), 1.6, .3)}),
    ("Silbido antiguo de la cueva", {
        "alert": lambda r: tail(mix((wind_whistle(r, (520, 880, 830, 990, 620), 1.2), 0, 1), (serpent(r, (38, 46, 36), 1.2, "uou"), .1, .7)), 2.0, .4),
        "attack": lambda r: mix((wind_whistle(r, (700, 1650, 1100), .4, (.8, 1, 0)), 0, .8), (serpent(r, (90, 130, 60), .45, "oAo"), .06, 1)),
        "hurt": lambda r: mix((wind_whistle(r, (1700, 1150), .26, (1, .7, 0)), 0, .9), (serpent(r, (140, 90), .28, "ao"), .01, .8)),
        "death": lambda r: tail(mix((wind_whistle(r, (1350, 1250, 780, 420, 210), 1.8, (1, .9, .8, .5, 0)), 0, .9), (serpent(r, (88, 72, 48, 30), 1.6, "Aaou", loud=(.7, 1, .5, .1)), .15, .9), (boom(r, .7, 42, 500), 1.6, .8)), 2.2, .4)}),
)

eagle = being(size=.95, press=.85, air=.45, jitter=.03, sub=.25, drift=.03)
vulture = being(size=1.5, press=.9, air=.7, jitter=.1, sub=.6, shimmer=.4, grit=.45)
bat = being(size=.7, press=.8, air=.25, jitter=.02, drift=.02)


def twice(r, f, seconds, mouth, ratio=1.19, **now):
    """The two sides of a bird's throat, each one with its note."""
    return mix((bat(r, f, seconds, mouth, **now), 0, 1), (bat(r, tuple(np.array(f) * ratio), seconds * .95, mouth, size=1.0, **now), .01, .8))


WYVERN = (
    ("Águila gigante", {
        "alert": lambda r: tail(mix((eagle(r, (900, 1420, 1300, 1050, 700), .85, "iAAae", loud=(.6, 1, .9, .6, .05)), 0, 1), (vulture(r, (170, 230, 140), .7, "aAo"), .04, .45)), 1.3, .3),
        "attack": lambda r: mix((eagle(r, (1100, 1650, 900), .32, "iAa", sub=.45), 0, 1), (vulture(r, (220, 300, 160), .3, "aAo"), .01, .5)),
        "hurt": lambda r: mix((eagle(r, (1700, 1250), .18, "Ae", sub=.4), 0, 1), (vulture(r, (300, 200), .2, "Ao"), 0, .5)),
        "death": lambda r: tail(mix((eagle(r, (1550, 1500, 1050, 620, 330), 1.3, "AAaou", loud=(1, .9, .7, .4, 0), shake=(8, .05)), 0, 1), (vulture(r, (260, 210, 95), 1.1, "Aao", loud=(1, .6, .1)), .05, .55), (boom(r, .5, 55, 800), 1.25, .8)), 1.3, .3)}),
    ("Rapaz ronca, a aletazos", {
        "alert": lambda r: mix((flap(r, .28), 0, .7), (vulture(r, (240, 370, 330, 210), .6, "eAae"), .12, 1), (flap(r, .28), .5, .8)),
        "attack": lambda r: mix((vulture(r, (300, 470, 250), .34, "eAa", grit=.55), 0, 1), (flap(r, .24, .9), .08, .8)),
        "hurt": lambda r: mix((vulture(r, (520, 340), .19, "Ae"), 0, 1), (flap(r, .2, .8), .06, .6)),
        "death": lambda r: mix((vulture(r, (480, 420, 240, 110), 1.0, "Aaeo", loud=(1, .8, .6, .1)), 0, 1), *[(flap(r, .2 + .03 * i, .9), .3 + .2 * i, .8 - .15 * i) for i in range(4)], (boom(r, .5, 58, 800), 1.15, .9))}),
    ("Chasquidos y grito doble", {
        "alert": lambda r: tail(mix((run(r, .3, (14, 45), lambda r: struck(r, "bone", 1900, .025, 1), (.5, 1)), 0, .8), (twice(r, (900, 1250, 1180, 860), .5, "eAae", loud=(.7, 1, .8, .1)), .3, 1)), .9, .25),
        "attack": lambda r: mix((run(r, .08, (50, 60), lambda r: struck(r, "bone", 2100, .02, 1)), 0, .7), (twice(r, (1000, 1500, 1050), .26, "eAe", sub=.3), .06, 1)),
        "hurt": lambda r: twice(r, (1550, 1150), .15, "Ae", 1.12, sub=.3),
        "death": lambda r: tail(mix((twice(r, (1400, 1330, 900, 480), 1.0, "AAou", 1.12, loud=(1, .9, .6, .1)), 0, 1), (run(r, .7, (40, 5), lambda r: struck(r, "bone", 1500, .03, 1), (.9, .3)), .85, .6), (boom(r, .45, 60, 700), 1.2, .7)), .9, .25)}),
)

boulder = being(size=2.9, press=.8, air=.25, sub=.4, jitter=.08, shimmer=.4, grit=.6)
mountain = being(size=3.8, press=.55, air=.3, sub=.15, jitter=.02, shimmer=.1, drift=.02)


def stony(r, x, high=2000):
    """A voice made by stones that rub: the grinding follows the voice."""
    n = len(x)
    follow = np.sqrt(np.maximum(filtered(level(x) ** 2, 1, 18), 0))
    return level(x) + level(grind(r, n / SR + .01, 80, high, (1, 1))[:n] * follow) * .8


def slab(r, f, seconds=.35):
    """A big flat stone that settles."""
    return mix((struck(r, "stone", f, seconds, .6), 0, .8), (thump(r, f * .45, seconds * .8, .5), 0, .8), (rocks(r, .15, 4, 400, 1000), .02, .25))


GIANT = (
    ("Peñas que gruñen", {
        "alert": lambda r: mix((stony(r, boulder(r, (46, 68, 60, 42), 1.15, "uoau", loud=(.5, 1, .8, .2), attack=.04)), 0, 1), (rocks(r, .5, 9, 200, 700), .8, .4)),
        "attack": lambda r: mix((stony(r, boulder(r, (66, 98, 52), .48, "oAo")), 0, 1), (slab(r, 190, .2), .32, .6)),
        "hurt": lambda r: mix((stony(r, boulder(r, (105, 68), .3, "ao")), 0, 1), (rocks(r, .25, 8, 300, 900, 1.6), 0, .7)),
        "death": lambda r: mix((stony(r, boulder(r, (90, 82, 54, 30), 1.4, "Aaou", loud=(1, .9, .6, .2))), 0, 1), (boom(r, .9, 40, 800), 1.35, 1), (rocks(r, 1.0, 34, 130, 700, 1.7), 1.35, .9))}),
    ("Montaña hueca que canta", {
        "alert": lambda r: tail(push(mix((mountain(r, (55, 55, 82, 73), 1.3, "uuoo", attack=.05), 0, 1), (mountain(r, (110, 110, 123, 110), 1.2, "uoa", size=2.4), .05, .6)), 1.8), 1.8, .4),
        "attack": lambda r: tail(mix((mountain(r, (82, 123, 78), .5, "oAo", press=.85, sub=.4), 0, 1), (thump(r, 48, .4), .1, .7)), 1.2, .35),
        "hurt": lambda r: tail(mountain(r, (130, 98), .34, "ao", press=.8, sub=.3), 1.2, .35),
        "death": lambda r: tail(mix((mountain(r, (110, 98, 73, 55, 36), 1.9, "Aaoum", loud=(1, .9, .7, .5, .1), sub=.3), 0, 1), (boom(r, .9, 38, 700), 1.6, .9)), 1.8, .35)}),
    ("Solo losas y grava, sin voz", {
        "alert": lambda r: mix((slab(r, 175), 0, .8), (slab(r, 230), .24, .7), (grind(r, .5, 120, 1500), .32, .7), (slab(r, 145, .45), .8, 1)),
        "attack": lambda r: mix((grind(r, .24, 150, 2200, (.4, 1)), 0, .8), (slab(r, 135, .35), .2, 1), (rocks(r, .22, 7, 350, 1000, 1.5), .22, .5)),
        "hurt": lambda r: mix((struck(r, "stone", 310, .16, 1), 0, 1), (rocks(r, .28, 12, 400, 1300, 1.7), .01, .9)),
        "death": lambda r: mix((grind(r, .7, 90, 1300, (.3, 1, .8)), 0, .8), *[(slab(r, f, .4), at, v) for f, at, v in ((210, .55, .7), (160, .8, .85), (120, 1.02, 1), (185, 1.2, .6))], (rocks(r, 1.0, 40, 250, 1100, 1.5), .9, .7))}),
)

whale = being(size=3.6, press=.45, air=.12, jitter=.008, shimmer=.06, drift=.035, width=.7)


def hull(r, f, seconds):
    """A ship that the sea squeezes: wood that sticks and lets go, very low."""
    if len(f) == 3:
        return mix((hull(r, f[:2], seconds * .6), 0, 1), (hull(r, f[1:], seconds * .55), seconds * .45, .9))
    return level(squeak(r, f, seconds, .5, 1.2)) + level(squeak(r, tuple(np.array(f) * .51), seconds, .5, 1.5)) * .8


def beak(r):
    return mix((struck(r, "hollow_wood", 330, .1, .9), 0, 1), (struck(r, "bone", 980, .06, .9), .001, .7))


KRAKEN = (
    ("Canto de ballena enfadada", {
        "alert": lambda r: tail(mix((whale(r, (95, 160, 300, 210, 120), 1.5, "muaou", attack=.05), 0, 1), (whale(r, (52, 60, 46), 1.4, "uou", size=5, sub=.4), 0, .7), (bubbles(r, 1.2, 14, 120, 420), .2, .3)), 2.4, .5),
        "attack": lambda r: tail(mix((whale(r, (150, 390, 190), .5, "uAo", press=.75, sub=.4), 0, 1), (wet(r, .4, 22, 180, 800, .5), .1, .6)), 1.2, .3),
        "hurt": lambda r: tail(mix((whale(r, (460, 260), .3, "Au", press=.7, sub=.25), 0, 1), (bubbles(r, .3, 9, 200, 700), .03, .5)), 1.2, .3),
        "death": lambda r: tail(mix((whale(r, (400, 440, 260, 130, 62), 2.1, "Aaouu", loud=(1, .9, .8, .5, 0)), 0, 1), (whale(r, (72, 58, 34), 1.9, "aou", size=5, sub=.5), .1, .8), (bubbles(r, 1.6, 50, 100, 500), .6, .7)), 1.8, .4)}),
    ("Pico y ventosas", {
        "alert": lambda r: mix((run(r, .35, (6, 13), beak), 0, 1), (run(r, .6, (9, 26), lambda r: pop(r, r.uniform(180, 480)), (.5, 1)), .3, .9), (meat(r, .8), .15, .5)),
        "attack": lambda r: mix((meat(r, .24, (.5, 1)), 0, .6), (run(r, .12, (45, 60), lambda r: pop(r, r.uniform(250, 600))), .04, .7), (beak(r), .24, 1), (thump(r, 60, .2), .24, .8)),
        "hurt": lambda r: mix((run(r, .18, (55, 25), lambda r: pop(r, r.uniform(300, 800)), (1, .5)), 0, 1), (beak(r), .02, .7)),
        "death": lambda r: mix((run(r, .4, (18, 7), beak, (1, .5)), 0, .9), (run(r, 1.2, (50, 5), lambda r: pop(r, r.uniform(140, 520)), (1, .4)), .2, .9), (meat(r, 1.2, (.6, 1, 0)), .3, .7), (thump(r, 42, .5), 1.1, 1), (wet(r, .7, 30, 180, 900, .8), 1.12, .7))}),
    ("Casco que el mar aplasta", {
        "alert": lambda r: tail(mix((hull(r, (48, 82, 56), 1.3), 0, 1), (synth.noise(samples(1.3), r, 45, 260) * envelope(samples(1.3), .2, .6), 0, .25), (bubbles(r, .9, 10, 130, 420), .4, .4)), 1.8, .35),
        "attack": lambda r: tail(mix((hull(r, (90, 190), .28), 0, .9), (boom(r, .5, 48, 900), .16, 1), (wet(r, .35, 16, 250, 1100, .7), .18, .5)), .9, .2),
        "hurt": lambda r: mix((crackle(r, .2, 12, 400, 2800), 0, .9), (struck(r, "hollow_wood", 150, .24, .9), 0, 1), (hull(r, (210, 130), .26), .02, .6)),
        "death": lambda r: tail(mix((hull(r, (150, 38), 1.5), 0, 1), (crackle(r, 1.3, 40, 300, 2600, .8), .2, .8), (boom(r, 1.0, 36, 600), 1.3, 1), (bubbles(r, 1.3, 44, 90, 480), 1.0, .7)), 1.4, .3)}),
)

# --- things that move by themselves -----------------------------------------------------------


def comb(r, line_, seconds=.6):
    """The steel comb of a music box."""
    return mix(*[(mix((tone(f * r.uniform(.997, 1.003), seconds, seconds * .7, (1, .12), .001), 0, .7), (struck(r, "blade", f * 2.1, seconds * .3, .3), 0, .22), (cog(r, 2100), 0, .12)), at, v) for f, at, v in line_])


def bellows(r, f, seconds, loud=(.6, 1, .2), wheeze=.4):
    """A leather bag that blows a reed of brass."""
    n = samples(seconds)
    x = synth._harmonics(np.mean(f), seconds, r, lambda k, hz: (.2 + np.exp(-((hz - 1100) / 600) ** 2)) / k ** .6, drift=.006, limit=7000)
    x = faster(np.concatenate([x, x]), tuple(np.array(f) / np.mean(f)))[:n]
    x = level(np.pad(x, (0, n - len(x))))
    return shape(x + wheeze * level(filtered(r.standard_normal(n), 400, 5000)), *loud) * envelope(n, .015, seconds * .25)


AUTOMATON = (
    ("Muelle que salta", {
        "alert": lambda r: mix((run(r, .5, (12, 34), cog, (.5, 1)), 0, .8), (spring(r, 240, .55), .5, 1)),
        "attack": lambda r: mix((run(r, .08, (45, 45), cog), 0, .6), (spring(r, 310, .3, 24), .07, 1), (struck(r, "iron", 520, .2, .9), .1, .8)),
        "hurt": lambda r: mix((struck(r, "iron", 640, .22, .9), 0, 1), (spring(r, 420, .24, 30), .02, .6)),
        "death": lambda r: mix((spring(r, 330, .4, 22), 0, .9), (run(r, .9, (55, 4), cog, (1, .5)), .2, .9), (spring(r, 150, .8, 9), .7, .8), (collapse(r, .5, 14, lambda r: struck(r, "iron", r.uniform(500, 1900), .14, .7), 90), 1.1, .8))}),
    ("Caja de música torcida", {
        "alert": lambda r: mix((run(r, .8, (15, 15), lambda r: cog(r, 1900), (.8, .8), .03), 0, .3), (comb(r, ((587, 0, .8), (880, .16, .8), (831, .32, 1), (622, .52, .9))), 0, 1)),
        "attack": lambda r: mix((comb(r, ((880, 0, .8), (932, .035, .8), (1245, .07, 1)), .3), 0, 1), (struck(r, "iron", 780, .16, .9), .1, .8)),
        "hurt": lambda r: mix((comb(r, ((1109, 0, 1), (1175, .006, .9), (784, .012, .7)), .22), 0, 1), (cog(r, 1300), 0, .8)),
        "death": lambda r: mix((run(r, 1.4, (17, 3), lambda r: cog(r, 1700), (.8, .8), .04), 0, .35), (comb(r, tuple((f, at, .9 - .05 * i) for i, (f, at) in enumerate(((880, 0), (831, .13), (698, .29), (587, .5), (554, .78), (415, 1.2)))), .7), 0, 1), (struck(r, "iron", 260, .4, .5), 1.5, .8))}),
    ("Fuelle y lengüeta de latón", {
        "alert": lambda r: mix((bellows(r, (175, 233, 228), .35), 0, .9), (cog(r, 700), .36, .8), (bellows(r, (277, 262, 196), .42), .42, 1)),
        "attack": lambda r: mix((bellows(r, (220, 370, 330), .3, (.8, 1, .1), .6), 0, 1), (struck(r, "wood", 210, .15, .9), .2, .8), (struck(r, "iron", 900, .1, .7), .2, .4)),
        "hurt": lambda r: mix((bellows(r, (415, 311), .2, (1, .8, 0), .8), 0, 1), (struck(r, "wood", 320, .1, .8), 0, .8)),
        "death": lambda r: mix((bellows(r, (330, 300, 200, 110, 70), 1.3, (1, .9, .7, .5, 0), .7), 0, 1), (rub(r, .8, 400, 2500, 1, .5), .7, .3), (struck(r, "wood", 130, .3, .6), 1.25, 1), (struck(r, "iron", 480, .3, .5), 1.32, .4))}),
)

sayer = being(size=1.0, press=.2, air=2.2, jitter=.05)


def blob(r, f=170, seconds=.13):
    """A thick bubble: it rises slowly and bursts with a little slap."""
    n = samples(seconds)
    hz = line((f, f * 1.25, f * 2.4), n) * r.uniform(.85, 1.2)
    x = np.sin(2 * np.pi * np.cumsum(hz) / SR) * line((.2, 1, .6, 0), n)
    return mix((np.tanh(x * 2.2), 0, .8), (level(filtered(r.standard_normal(samples(.03)), 400, 3200)) * decay(samples(.03), .025), seconds * .8, .35))


def scratch(r, seconds, low=1300, high=5200):
    """A quill that bites the parchment."""
    return level(rub(r, seconds, low, high, 1, 1)) + level(squeak(r, (1500, 2100), seconds, .3, .5)) * .18


def drip(r, f=750):
    return mix((bubble(r, f, .08), .012, 1), (filtered(r.standard_normal(samples(.012)), 1000, 6000) * decay(samples(.012), .01), 0, .4))


def blots(r, seconds, count, low=130, high=300, bunch=1.0):
    return level(grains(r, seconds, count, lambda r: blob(r, r.uniform(low, high), r.uniform(.08, .16)), bunch, .3))


INK = (
    ("Tinta espesa que hierve", {
        "alert": lambda r: mix((run(r, .75, (6, 17), lambda r: blob(r, r.uniform(140, 300)), (.6, 1)), 0, 1), (meat(r, .7), .05, .25)),
        "attack": lambda r: mix((blob(r, 150, .12), 0, .8), (blob(r, 230, .1), .07, .8), (thump(r, 110, .16, .3), .15, .8), (wet(r, .25, 14, 350, 1300, .4), .15, .9)),
        "hurt": lambda r: mix((blob(r, 330, .08), 0, 1), (blots(r, .2, 6, 260, 520), .02, .8)),
        "death": lambda r: mix((blots(r, .8, 22, 130, 340), 0, 1), (blob(r, 85, .35), .75, 1), (wet(r, .5, 24, 250, 1100, .5), 1.05, .6), (drip(r, 600), 1.45, .4))}),
    ("Pluma que rasga y gotea", {
        "alert": lambda r: mix((scratch(r, .12), 0, .8), (scratch(r, .07), .16, .7), (scratch(r, .26, 1000, 4500), .27, 1), (drip(r), .58, .9), (drip(r, 1000), .72, .5)),
        "attack": lambda r: mix((scratch(r, .2, 900, 5500), 0, 1), (rub(r, .16, 1200, 6500, 1, .2), .1, .7), (drip(r, 600), .24, .8)),
        "hurt": lambda r: mix((scratch(r, .09, 1800, 6500), 0, 1), (drip(r, 1100), .06, .9), (drip(r, 800), .13, .6)),
        "death": lambda r: mix((scratch(r, .5, 800, 4500), 0, .9), (rub(r, .4, 900, 5500, 3, .4), .4, .8), *[(drip(r, 950 - 110 * i), .75 + .14 * i + .02 * i * i, .8 - .1 * i) for i in range(5)])}),
    ("Letras que susurran", {
        "alert": lambda r: mix((babble(r, sayer, (140, 150, 135, 160, 130, 120), .11, "ieao", .1), 0, 1), (backwards(babble(r, sayer, (190, 210, 180, 200), .13, "eiu", .1)), .1, .5), (blots(r, .6, 6, 250, 500), .1, .35)),
        "attack": lambda r: mix((babble(r, sayer, (180, 220), .08, "ia", .09), 0, .9), (breath(r, .22, "iea", .9, (.8, 1, 0)), .13, 1), (blob(r, 260, .1), .2, .7)),
        "hurt": lambda r: mix((backwards(sayer(r, (280, 200), .16, "ae")), 0, 1), (blob(r, 380, .07), .02, .8)),
        "death": lambda r: mix((babble(r, sayer, (200, 180, 160, 140, 120, 100, 90), .12, "aeou", .12), 0, 1), (backwards(babble(r, sayer, (230, 200, 170, 140), .17, "iou", .13)), .15, .6), (blots(r, .8, 12, 140, 380), .5, .6), (breath(r, .5, "eum", 1, (.8, .4, 0)), .9, .5))}),
)

CREATURES = {
    "highwayman": HIGHWAYMAN, "cultist": CULTIST, "draugr": DRAUGR, "skeleton": SKELETON, "wraith": WRAITH, "wisp": WISP, "kobold": KOBOLD, "imp": IMP,
    "selkie": SELKIE, "pooka": POOKA, "nuckelavee": NUCKELAVEE, "horror": HORROR, "basilisk": BASILISK, "lindworm": LINDWORM, "wyvern": WYVERN,
    "giant": GIANT, "kraken": KRAKEN, "automaton": AUTOMATON, "ink": INK,
}

VERSIONS = {"%s_%s" % (who, what): {letter: (label, acts[what]) for letter, (label, acts) in zip("ABC", three)}
            for who, three in CREATURES.items() for what in ("alert", "attack", "hurt", "death")}
