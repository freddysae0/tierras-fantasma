"""Versions of the family voces: the players of each race and the people around.

First comes a human voice: vocal cords whose pulses are never equal, air that
goes out with them, and a throat and a mouth that move. Then the gestures (a
blow, a pain, an end, a laugh), and last the people: three of each race, a man
and a woman with their own bodies, who do not make the same gesture either.
"""
import dataclasses

import numpy as np

import synth
from candidates.kit import *

# Where a mouth resonates with each vowel, and how open it is. V is the vowel of
# "uh", w a mouth that is wide open, m a closed one, z teeth together.
VOWELS = {"a": (760, 1180, 2500, 1.0), "w": (930, 1380, 2700, 1.0), "e": (530, 1800, 2500, .8), "i": (310, 2230, 2950, .6),
          "o": (510, 890, 2420, .75), "u": (340, 760, 2280, .5), "V": (620, 1230, 2450, .8), "m": (260, 1080, 2200, .13), "z": (400, 1650, 2550, .4)}


@dataclasses.dataclass(frozen=True)
class Body:
    f: float            # the note of an effort, in Hz
    throat: float       # length of the throat (1, a man): moves the first resonance
    mouth: float        # length of the mouth: moves the others
    press: float = .5   # 0 loose and soft, 1 tight and bright
    air: float = .15    # breath that escapes
    rough: float = .25  # how different each pulse is from the one before
    growl: float = 0.0  # every other pulse is weaker: the false cords
    nose: float = 0.0   # how much goes through the nose
    chest: float = 0.0  # how much the ribs resonate
    drop: float = 0.0   # pulses that never come: a throat that is dry
    pace: float = 1.0   # above 1, slower
    cave: float = 0.0   # seconds of echo in that chest


# --- the voice ----------------------------------------------------------------

def line(points, n):
    """Goes through those values, evenly spaced, in n steps."""
    points = np.atleast_1d(np.asarray(points, float))
    return np.interp(np.linspace(0, 1, n), np.linspace(0, 1, len(points)), points) if len(points) > 1 else np.full(n, points[0])


def wander(r, n, per_second, depth):
    """Something alive that never stays still: 1 ± depth."""
    knots = r.standard_normal(max(4, int(n / SR * per_second) + 2))
    return 1 + depth * line(knots, n)


def level(x):
    """The same loudness for what is short, long, clean or rough."""
    size = samples(0.03)
    power = np.convolve(x ** 2, np.ones(size) / size, "same") if len(x) > size else x ** 2
    return x / (np.sqrt(power.max()) + 1e-9)


def _cords(r, hz, b, press, rough):
    """The pulses of the vocal cords and how open they are, twice as fast as SR."""
    turn = np.floor(np.cumsum(hz) / (2 * SR)).astype(int)
    count = turn[-1] + 3
    uneven = np.clip(r.standard_normal(count), -2.5, 2.5)
    # Odd and even turns take turns: that is what makes a voice hoarse or growl.
    odd = (np.arange(count) % 2) * 2 - 1
    hz = hz * (1 + (.008 + .05 * rough ** 1.5) * uneven + .05 * b.growl * odd)[turn]
    phase = np.cumsum(hz) / (2 * SR)
    turn = np.minimum(np.floor(phase).astype(int), count - 1)
    p = phase % 1
    strong = np.clip(1 + (.05 + .35 * rough) * r.standard_normal(count), .1, 1.9) * (1 - .38 * b.growl * (1 + odd))
    strong *= r.random(count) >= b.drop
    opened = np.clip((.74 - .32 * press) * (1 + .07 * r.standard_normal(count)), .25, .85)[turn]
    # The air grows, is cut at once and what is left closes softly.
    u = p / opened
    grow = np.exp(2.1 * (np.minimum(u, 1) - 1)) * np.sin(1.3 * np.pi * np.minimum(u, 1)) / .81
    back = .012 + .07 * (1 - press) ** 2
    pulse = np.where(u < 1, grow, -np.exp(-(p - opened) / back))
    return pulse * strong[turn], np.where(u < 1, np.sin(np.pi * np.minimum(u, 1)), 0.06)


def _half(x):
    """From twice the speed to SR, without the high notes that do not fit."""
    X = np.fft.rfft(x)
    return np.fft.irfft(X[:len(x) // 4 + 1], len(x) // 2) / 2


def _tract(x, hz, mouth, b, nose, effort):
    """x through a throat and a mouth that move. Each resonance rings after its
    pulse and never before, so it goes in small overlapping pieces."""
    piece, hop, turns = 768, 192, 3072
    n = len(x)
    x = np.concatenate([np.zeros(piece), x, np.zeros(piece)])
    starts = np.arange(0, len(x) - piece, hop)
    at = np.clip((starts - piece / 2) / n, 0, 1)
    f = np.fft.rfftfreq(turns, 1 / SR)[None, :]
    table = np.array([VOWELS[v] for v in mouth], float)
    keys = [np.interp(at, np.linspace(0, 1, len(table)), table[:, i]) if len(table) > 1 else np.full(len(at), table[0, i]) for i in range(4)]
    note = np.interp(at, np.linspace(0, 1, n), hz)
    # Whoever shouts high opens the mouth until it resonates with the note.
    first = np.maximum(keys[0] / b.throat, note * 1.04)
    second = np.maximum(keys[1] / b.mouth, first * 1.22)
    centres = [first, second, np.maximum(keys[2] / b.mouth, second * 1.18)]
    size = (b.throat + b.mouth) / 2
    k = 4
    while (2 * k - 1) * 500 / size < 10500:
        centres.append(np.full(len(at), (2 * k - 1) * 505 / size))
        k += 1
    opened = keys[3][:, None]
    gain = (.25 + .75 * opened) / (1 + 1j * f / (600 + 9000 * opened))
    # The harder the shout, the brighter: that is what sets a shout apart from a loud note.
    gain = gain * (1 + 3.4 * np.interp(at, np.linspace(0, 1, n), effort)[:, None] * f ** 2 / (f ** 2 + 2300 ** 2))
    for c in centres:
        c = c[:, None]
        wide = 60 + .07 * c + 25 * opened
        gain = gain * c ** 2 / (c ** 2 - f ** 2 + 1j * f * wide)
    if nose:
        # The nose adds a hum and eats a band just above it.
        eaten, hum, edge = 620 / size, 290 / size, 1050 / size
        gain = gain * (1 - nose + nose * 1.7 * (eaten ** 2 - f ** 2 + 1j * f * 160) / (hum ** 2 - f ** 2 + 1j * f * 110) * (hum / eaten) ** 2
                       * (1 + 2.2 * np.exp(-.5 * ((f - edge) / 170) ** 2)))
    if b.chest:
        ribs = 150 / size
        gain = gain * (1 + 1.6 * b.chest * np.exp(-.5 * ((f - ribs) / (ribs * .5)) ** 2) + .7 * b.chest * np.exp(-.5 * ((f - ribs * 2.7) / ribs) ** 2))
    window = .5 - .5 * np.cos(2 * np.pi * np.arange(piece) / piece)
    parts = np.fft.irfft(np.fft.rfft(np.stack([x[s:s + piece] for s in starts]) * window, turns) * gain, turns)
    out = np.zeros(len(x) + turns)
    for s, part in zip(starts, parts):
        out[s:s + turns] += part
    return out[piece:piece + n]


def voice(r, b, f, seconds, mouth, loud=(1, .8, 0), start="stop", press=0.0, air=0.0, rough=0.0, voiced=(1,), shake=None):
    """A voice. f (times the note of that body), loud and voiced go through their
    values; mouth, through its vowels.

    start    "stop", the throat opens at once; "h", with air first; "soft"
    voiced   0 only air, 1 the cords sound
    press, air, rough   more or less than what that body has
    shake    (times per second, depth) of a sob"""
    n = samples(seconds * b.pace * r.uniform(.94, 1.06))
    n += n % 2
    tail = samples(.08)
    whole = n + tail
    press, rough = np.clip(b.press + press, 0, 1), np.clip(b.rough + rough, 0, 1)
    # After the voice, the cords open and a little air still comes out.
    after = lambda points, m, end: np.concatenate([line(points, m * n), np.full(m * tail, float(np.atleast_1d(points)[-1])) if end else np.zeros(m * tail)])
    strength = line(loud, 2 * n)
    strength = np.concatenate([strength, strength[-1] * np.exp(-np.arange(2 * tail) / (2 * SR * .012))])
    hz = b.f * after(f, 2, True) * r.uniform(.96, 1.05) * wander(r, 2 * whole, 14, .022)
    if start == "stop":
        hz = hz * (1 - .18 * np.exp(-np.arange(2 * whole) / (2 * SR * .018)))
    if shake:
        wave = np.sin(2 * np.pi * np.cumsum(shake[0] * wander(r, 2 * whole, 5, .2)) / (2 * SR) + r.random() * 6)
        hz, strength = hz * (1 + shake[1] * wave), strength * (1 - min(.8, 3 * shake[1]) * (.5 - .5 * wave))
    pulses, opened = _cords(r, hz, b, press, rough)
    first = {"stop": .003, "h": .05, "soft": .04}[start]
    cords = pulses * strength * after(voiced, 2, True) * wander(r, 2 * whole, 25, .08) * envelope_in(2 * whole, 2 * first)
    air = max(0.0, b.air + air)
    whisper = 1 - after(voiced, 1, True)
    blow = np.maximum(line(loud, n), .02) ** .8
    blow = np.concatenate([blow, max(blow[-1], .1 * blow.max()) * np.exp(-np.arange(tail) / (SR * .022))])
    breath = filtered(r.standard_normal(whole), 350, 7500, 1) * blow
    breath = breath * (air * (.35 + 1.1 * _half(opened)) + whisper * (.35 + air))
    if start == "h":
        breath += filtered(r.standard_normal(whole), 500, 6500, 1) * np.exp(-(np.arange(whole) / SR / .045) ** 2) * (.45 + air)
    x = _half(cords) + breath * .55
    if start == "stop":
        x[:samples(.004)] += r.standard_normal(samples(.004)) * .5
    x = _tract(x, _half(hz), mouth, b, b.nose, press * after(loud, 1, True))
    return x * envelope(whole, .002, .03)


def envelope_in(n, seconds):
    """Only the beginning."""
    return envelope(n, seconds, 1 / SR)


def teeth(r, seconds, low=2600, high=7000, loud=(.3, 1, 0)):
    """Air between the teeth."""
    n = samples(seconds)
    return level(filtered(r.standard_normal(n), low, high) * line(loud, n) * wander(r, n, 40, .2)) * .5


def inhale(r, b, seconds, mouth="Va", squeak=0.0):
    """Air that goes in; with squeak, the cords catch on something."""
    x = voice(r, b, (1.3, 1.9), seconds, mouth, (.1, .7, 1, .2), "soft", voiced=(squeak * .3, squeak, 0), air=.25)
    return level(x)


# --- the gestures: a function of r and a body ------------------------------------

def hah(r, b): return voice(r, b, (1, 1.22, 1.05, .7), .27, "Vwa", (.5, 1, .8, .15), "h", air=.12)
def hup(r, b): return voice(r, b, (.95, 1.12, .8), .17, "oum", (1, .9, .1), press=.1)
def yah(r, b): return voice(r, b, (.95, 1.45, 1.35, .9), .3, "iawV", (.5, 1, .9, .1), "soft", press=.12)
def heh(r, b): return voice(r, b, (1.15, 1.05, .75), .18, "eV", (1, .7, .05), press=.2, rough=.1)
def ngh(r, b): return voice(r, b, (.85, .95, 1.2, .8), .28, "mmVa", (.5, .7, 1, .1), press=.35, rough=.12)
def rah(r, b): return voice(r, dataclasses.replace(b, growl=max(.55, b.growl)), (.85, 1.12, 1, .7), .3, "Vaaw", (.6, 1, .95, .1), press=.15, rough=.25)
def kya(r, b): return voice(r, b, (1.5, 2.0, 1.55), .23, "iew", (.8, 1, .1), press=.2)
def hoh(r, b): return voice(r, b, (1.05, .95, .65), .25, "oou", (.9, 1, .1), "h", press=-.1)
def tsa(r, b): return mix(teeth(r, .09, loud=(.6, 1, .2)), (level(voice(r, b, (1.1, 1.2, .8), .19, "eaV", (1, .8, .05))), .06, 1))
def hss(r, b): return voice(r, b, (1, 1.1, .8), .26, "ezV", (.7, 1, .1), "h", air=.35, voiced=(.1, .45, .15))


def ugh(r, b): return voice(r, b, (1.2, .95, .6), .22, "VVu", (1, .75, .05), press=.05, rough=.12)
def ah(r, b): return voice(r, b, (1.35, 1.65, 1.1), .24, "awV", (1, .9, .05), press=.15)
def nnh(r, b): return voice(r, b, (1.1, 1.35, .95), .28, "mzzm", (.9, 1, .1), press=.4, rough=.1)
def ow(r, b): return voice(r, b, (1.25, 1.55, 1.15, .75), .28, "awou", (.9, 1, .6, .05))
def yip(r, b): return voice(r, b, (1.7, 2.25, 1.5), .16, "iew", (1, .8, .05), press=.1)
def eeh(r, b): return voice(r, b, (1.5, 1.75, 1.6, 1.1), .28, "ezeV", (.9, 1, .7, .05), press=.3, rough=.15)
def grr(r, b): return voice(r, dataclasses.replace(b, growl=max(.7, b.growl)), (.9, 1, .7), .28, "zeV", (1, .9, .1), press=.25, rough=.35)
def oof(r, b): return mix(voice(r, b, (1,), .1, "ou", (1, .5), "h", voiced=(.2, 0), air=.3) * 1.3, (voice(r, b, (1.05, .7), .15, "uV", (.8, .05), "soft"), .07, .9))
def gasp(r, b): return mix(inhale(r, b, .15, "Vw", .5) * .7, (level(voice(r, b, (1.5, 1.2, .9), .15, "eV", (1, .6, .05))), .15 * b.pace, .9))


def fall(r, b):
    """The voice goes down until it is only pulses, and then only air."""
    return mix(voice(r, b, (1.3, 1.6, 1.25, .8, .42), .8, "awaou", (.9, 1, .8, .4, .15), rough=.12, voiced=(1, 1, 1, .8, .3)),
               (level(voice(r, b, (.4, .3), .3, "um", (.7, .05), "soft", voiced=(.2, 0))), .72 * b.pace, .22))


def choke(r, b):
    """The cry is cut and something wet stays."""
    wet = dataclasses.replace(b, drop=max(.3, b.drop))
    return mix(level(voice(r, b, (1.4, 1.75, 1.3), .24, "awV", (1, 1, .3))), (level(voice(r, wet, (.55, .45, .5, .3), .5, "VomV", (.6, 1, .5, .05), rough=.4, air=.1)), .3 * b.pace, .5))


def sigh(r, b):
    """A groan and the last air."""
    return mix(level(voice(r, b, (1, 1.12, .85, .6), .42, "mVoo", (.6, 1, .8, .2), rough=.1)),
               (level(voice(r, b, (.6, .5), .6, "aVu", (.7, .8, .3, 0), "h", voiced=(.25, .05, 0), air=.2)), .4 * b.pace, .38))


def wail(r, b): return voice(r, b, (1.2, 1.8, 1.95, 1.3, .75), .95, "eawau", (.6, 1, .9, .5, .05), "soft", shake=(6.5, .05), voiced=(1, 1, 1, .7, .3), air=.08)


def rattle(r, b):
    """Pulses that come slower and slower."""
    dry = dataclasses.replace(b, drop=max(.2, b.drop), growl=max(.4, b.growl))
    return mix(level(voice(r, b, (1.1, .9), .2, "Vu", (1, .4))), (level(voice(r, dry, (.6, .5, .36, .2), .85, "Vaou", (.8, 1, .7, .3), "soft", press=.3, rough=.4)), .17 * b.pace, .8))


def sobbed(r, b):
    """Air goes in twice, and the third time it only goes out."""
    parts, at = [], 0.0
    for i, seconds in enumerate((.16, .13)):
        parts.append((level(voice(r, b, (1.5 - .2 * i, 1.7 - .3 * i, 1.1), seconds, "eV", (1, .8, .1), rough=.1)), at, 1 - .3 * i))
        at += seconds * b.pace + .02
        parts.append((inhale(r, b, .13, "Va", .3), at, .3))
        at += .14 * b.pace
    return mix(*parts, (level(voice(r, b, (1, .8, .5), .5, "aou", (.9, .6, 0), "h", voiced=(.8, .4, 0), air=.12)), at, .6))


def laugh(count, beat, mouth, f=(1.2, .8), start="h", slower=.1, press=0.0, air=.08, voiced=1.0, breath=None, bounce=.08):
    """Syllables that lose air: count of them, every beat seconds."""
    def sound(r, b):
        parts, at = [], 0.0
        many = count
        for i in range(many):
            where = i / max(1, many - 1)
            note = f[0] * (f[1] / f[0]) ** where * r.uniform(1 - bounce, 1 + bounce)
            long = beat * r.uniform(.6, .78)
            one = voice(r, b, (note * .97, note * 1.08, note * .85), long, mouth, (.9, 1, .1), start, press=press, air=air + .1 * where, voiced=(voiced, voiced, voiced * .3))
            parts.append((level(one), at, (.75 if i == 0 else 1 - .55 * where) * r.uniform(.85, 1.1)))
            at += beat * b.pace * (1 + slower * i) * r.uniform(.9, 1.12)
        if breath is not None:
            parts.append((inhale(r, b, .2, "Va", breath), at + .02, .3))
        return mix(*parts)
    return sound


# --- the people -----------------------------------------------------------------

def both(man, he, woman, she):
    """He, a moment of silence, and she: this is how the page plays them."""
    return people((man, he), (woman, she))


def people(*who):
    """Some bodies, each with its gesture, one after the other."""
    def sound(r):
        parts, at = [], 0.0
        for body, gesture in who:
            x = level(gesture(r, body))
            loud = np.nonzero(np.abs(x) > np.abs(x).max() * .02)[0]
            x = x[max(0, loud[0] - 60):loud[-1] + 1]
            x = x * envelope(len(x), .001, .02)
            if body.cave:
                x = room(x, body.cave, .22, 1600)
            parts.append((x, at, 1))
            at += len(x) / SR + r.uniform(.14, .17)
        return mix(*parts)
    return sound


# race: letter: (who they are, his body, her body, attack, hurt, death, laugh); of each, his and hers.
PEOPLE = {
    "human": {
        "A": ("Soldado y capitana", Body(165, 1, 1, .5, .15, .25), Body(285, .88, .85, .5, .17, .2), (hah, yah), (ugh, ah), (fall, sigh),
              (laugh(4, .19, "Va", (1.15, .8)), laugh(5, .16, "ae", (1.25, .85)))),
        "B": ("Veteranos roncos", Body(128, 1.05, 1.02, .7, .2, .6, .3), Body(212, .92, .88, .65, .25, .6, .2), (ngh, heh), (nnh, grr), (rattle, choke),
              (laugh(3, .25, "mV", (.95, .75), "stop", press=.1), laugh(4, .21, "Vo", (1, .75), "stop", breath=.2))),
        "C": ("Jóvenes, con miedo", Body(215, .95, .94, .35, .3, .15), Body(345, .84, .81, .35, .32, .12), (tsa, kya), (ow, gasp), (sobbed, wail),
              (laugh(6, .13, "ei", (1.35, 1.1), air=.2, breath=.5), laugh(5, .14, "iV", (1.5, 1.1), air=.2, breath=.7))),
    },
    "dwarf": {
        "A": ("Pecho de tonel", Body(112, .98, 1.08, .5, .1, .3, .15, 0, 1), Body(178, .9, .96, .5, .12, .25, .1, 0, .8), (hoh, hah), (oof, ugh), (fall, sigh),
              (laugh(4, .24, "ao", (1.1, .75)), laugh(4, .21, "oa", (1.2, .8)))),
        "B": ("Mineros, voz de grava", Body(92, .95, 1.1, .75, .18, .8, .5, 0, .9), Body(150, .87, .98, .7, .2, .7, .4, 0, .7), (rah, ngh), (grr, nnh), (rattle, rattle),
              (laugh(5, .19, "VV", (1, .8), "stop", press=.15), laugh(3, .27, "mo", (1.05, .7), "stop"))),
        "C": ("Brutos de taberna", Body(142, .93, 1.02, .85, .06, .2, 0, .25, .7), Body(232, .85, .92, .85, .08, .15, 0, .2, .6), (heh, yah), (ow, ah), (choke, wail),
              (laugh(6, .17, "wa", (1.45, .95), breath=.4), laugh(6, .15, "ea", (1.5, 1), breath=.6))),
    },
    "elf": {
        "A": ("Aire limpio", Body(205, 1.06, .97, .25, .34, .04), Body(355, .93, .84, .22, .36, .03), (hah, hss), (ah, gasp), (sigh, sigh),
              (laugh(3, .2, "ea", (1.15, .95), air=.2), laugh(4, .17, "ie", (1.25, 1), air=.25))),
        "B": ("Fríos, entre dientes", Body(178, 1.08, 1, .6, .12, .06), Body(310, .95, .87, .6, .12, .05), (tsa, heh), (nnh, eeh), (choke, fall),
              (laugh(3, .23, "mz", (.95, .8), "soft", press=.1), laugh(3, .2, "mm", (1.1, .85), "soft"))),
        "C": ("Agudos, como un canto", Body(262, 1, .93, .4, .2, .02), Body(455, .88, .8, .35, .22, .02), (yah, kya), (ow, yip), (wail, wail),
              (laugh(5, .15, "aV", (1.1, 1.5), "soft"), laugh(6, .13, "ai", (1.4, 1.05), "soft"))),
    },
    "gnome": {
        "A": ("Vivos y saltarines", Body(330, .72, .68, .5, .14, .12), Body(470, .64, .59, .45, .16, .1, pace=.95), (yah, hup), (yip, ow), (fall, wail),
              (laugh(6, .115, "ie", (1.2, 1.1)), laugh(6, .1, "ei", (1.1, 1.35)))),
        "B": ("Viejos inventores", Body(248, .76, .74, .75, .22, .55, .15, .2), Body(335, .69, .66, .7, .25, .5, .1, .15), (heh, tsa), (ugh, nnh), (choke, sigh),
              (laugh(4, .16, "Ve", (1.1, .85), "stop", breath=.6), laugh(5, .14, "eV", (1.2, .9), "stop"))),
        "C": ("Robustos y tapados", Body(285, .68, .78, .3, .08, .2, 0, .55, .5), Body(395, .6, .69, .3, .1, .15, 0, .5, .4), (hup, hoh), (oof, ugh), (sobbed, choke),
              (laugh(4, .15, "mo", (1.05, .8), "soft"), laugh(3, .17, "um", (1.2, .85), "soft"))),
    },
    "orc": {
        "A": ("Guerreros que rugen", Body(98, 1.22, 1.18, .65, .18, .65, .65, 0, .8), Body(152, 1.08, 1.03, .65, .18, .55, .55, 0, .6), (rah, rah), (grr, ugh), (fall, choke),
              (laugh(4, .23, "aV", (1.1, .8), press=.1), laugh(4, .2, "Va", (1.2, .8), press=.1))),
        "B": ("Secos, de garganta", Body(118, 1.18, 1.25, .9, .08, .4, .2, 0, .4), Body(188, 1.02, 1.08, .9, .08, .35, .15, 0, .3), (hup, heh), (nnh, oof), (rattle, sigh),
              (laugh(3, .29, "uo", (.95, .75), "stop"), laugh(3, .25, "mV", (1, .7), "stop"))),
        "C": ("Rabia que se rompe", Body(148, 1.12, 1.08, .8, .4, .95, .35, 0, .3), Body(236, .98, .94, .8, .38, .85, .3, 0, .2), (yah, tsa), (ow, eeh), (choke, wail),
              (laugh(5, .18, "ea", (1.3, .9), breath=.3), laugh(6, .15, "wV", (1.35, .9), breath=.5))),
    },
    "troll": {
        "A": ("Cueva honda", Body(68, 1.6, 1.55, .45, .2, .4, .25, 0, 1, pace=1.2, cave=.35), Body(108, 1.4, 1.34, .45, .22, .35, .2, 0, .8, pace=1.15, cave=.3), (hoh, hah), (ugh, ow), (fall, sigh),
              (laugh(3, .32, "ou", (1.05, .8)), laugh(3, .29, "oV", (1.15, .8)))),
        "B": ("Piedra que raspa", Body(54, 1.5, 1.7, .85, .25, .9, .75, 0, .7, .12, pace=1.12), Body(86, 1.32, 1.48, .8, .28, .8, .6, 0, .6, .1, pace=1.08), (rah, ngh), (grr, oof), (rattle, rattle),
              (laugh(4, .26, "VV", (1, .8), "stop"), laugh(3, .3, "Vm", (1.1, .75), "stop"))),
        "C": ("Narigudos del pinar", Body(92, 1.42, 1.3, .6, .1, .2, 0, .75, .3, pace=1.15), Body(146, 1.24, 1.12, .6, .12, .15, 0, .7, .2, pace=1.1), (ngh, yah), (nnh, eeh), (sobbed, wail),
              (laugh(4, .25, "ae", (1.2, 1.35), breath=.3), laugh(5, .21, "ea", (1.35, 1), breath=.5))),
    },
    "goblin": {
        "A": ("Nariz y mala uva", Body(262, .8, .74, .8, .1, .3, .1, .75), Body(372, .72, .66, .8, .1, .25, .05, .75), (heh, yah), (eeh, ow), (fall, wail),
              (laugh(6, .12, "ei", (1.2, .95), "stop"), laugh(6, .11, "ie", (1.35, 1.05), "stop"))),
        "B": ("Estibadores roncos", Body(182, .86, .82, .7, .28, .85, .5, .45), Body(258, .78, .74, .7, .3, .8, .4, .45), (rah, tsa), (ugh, grr), (rattle, choke),
              (laugh(4, .17, "aV", (1.05, .8), breath=.4), laugh(4, .15, "Ve", (1.15, .85), breath=.6))),
        "C": ("Flacos que chillan", Body(385, .7, .62, .6, .2, .45, 0, .35, pace=.95), Body(540, .62, .55, .55, .22, .4, 0, .35, pace=.92), (kya, hss), (yip, gasp), (choke, sobbed),
              (laugh(5, .12, "zi", (1.1, 1.4), air=.25, voiced=.7, breath=.9), laugh(4, .13, "iz", (1.3, 1), air=.25, voiced=.7, breath=1))),
    },
    "undead": {
        "A": ("Cuerdas secas", Body(84, 1.02, 1, .95, .03, .7, .3, 0, 0, .28), Body(134, .9, .87, .95, .03, .65, .25, 0, 0, .25), (ngh, heh), (nnh, eeh), (rattle, rattle),
              (laugh(4, .22, "Ve", (1, .8), "stop"), laugh(5, .18, "eV", (1.1, .85), "stop"))),
        "B": ("Solo un susurro", Body(110, 1, 1, .4, .5, .5, 0, 0, 0, .2), Body(180, .88, .85, .4, .5, .45, 0, 0, 0, .2), (hss, hss), (oof, gasp), (sigh, sobbed),
              (laugh(4, .19, "az", (1, .8), air=.3, voiced=.12), laugh(5, .16, "ei", (1.1, .9), air=.3, voiced=.15, breath=.3))),
        "C": ("Ahogados y huecos", Body(66, 1.2, 1.28, .3, .1, .45, .6, .4, .8, .06, pace=1.1, cave=.3), Body(112, 1.05, 1.1, .3, .1, .4, .5, .4, .6, .06, pace=1.1, cave=.3), (hoh, rah), (ugh, oof), (choke, fall),
              (laugh(3, .28, "um", (.95, .75), "soft"), laugh(3, .25, "uo", (1.1, .8), "soft"))),
    },
}


# --- the people of the towns ------------------------------------------------------

HOST = Body(118, 1, 1.02, .35, .16, .12, chest=.6)
WOMAN = Body(208, .87, .84, .35, .2, .08)
OLD = Body(158, .93, .9, .6, .3, .55, .15, .25)


def murmur(r, b, line_of):
    """Speech without words: (second, how long, note, mouth, volume), quiet and with the mouth hardly open."""
    return mix(*[(level(voice(r, b, note, long, mouth, (.6, 1, .8, .1), "soft", press=-.1)), at, loud) for at, long, note, mouth, loud in line_of])


def hello_a(r): return murmur(r, HOST, [(0, .13, (.95, 1), "mm", .8), (.15, .25, (1.05, 1.4, 1.35), "meV", 1)])
def hello_b(r): return murmur(r, WOMAN, [(0, .4, (1.05, 1.5, 1.15), "aeia", 1)])
def hello_c(r): return murmur(r, OLD, [(0, .1, (1.2, 1.1), "Vz", 1), (.12, .1, (1.05, 1.1), "ze", .8), (.25, .22, (1.25, 1.5, 1.2), "oum", .9)])
def bye_a(r): return murmur(r, HOST, [(0, .12, (1.2, 1.15), "mm", .9), (.13, .25, (1.1, .9, .75), "Vom", 1)])
def bye_b(r): return murmur(r, WOMAN, [(0, .38, (1.45, 1.2, .9), "aeou", 1)])
def bye_c(r): return murmur(r, OLD, [(0, .1, (1.4, 1.2), "eV", 1), (.12, .26, (1.15, .95, .7), "zoum", .9)])


def coin(r): return struck(r, "blade", r.uniform(1500, 2100), .16, .4) * r.uniform(.5, 1)


def shop_a(r):
    return mix(struck(r, "hollow_wood", 210, .16, .4), (thump(r, 110, .14, .5), 0, .7), *[(coin(r), .16 + i * r.uniform(.06, .09), .4) for i in range(4)])


def shop_b(r):
    cloth = rub(r, .42, 500, 4200, 2, .15)
    return mix((cloth, 0, 1.2), (struck(r, "ceramic", 640, .2, .3), .3, .45), (struck(r, "ceramic", 790, .18, .3), .41, .35), (thump(r, 130, .12, .8), .02, .5))


def shop_c(r):
    scale = squeak(r, (520, 430), .22, .25, .4)
    return mix(struck(r, "iron", 520, .3, .5) * .7, (scale, .1, .12), (struck(r, "iron", 690, .28, .4), .27, .5), (struck(r, "wood", 260, .14, .5), .42, .9))


def mourner_a(r):
    b = Body(262, .88, .85, .3, .28, .12, nose=.4)
    return mix((level(voice(r, b, (1.1, 1.3, 1.15, .85), .6, "mmVm", (.4, 1, .8, .1), "soft", shake=(7, .05))), 0, 1), (inhale(r, b, .16, "me", .3), .64, .35),
               (level(voice(r, b, (1.05, 1.12, .8), .4, "mVm", (.7, .8, 0), "soft", shake=(7.5, .06))), .82, .6))


def mourner_b(r):
    b = Body(300, .87, .84, .35, .4, .2)
    parts, at = [], 0.0
    for i in range(4):
        parts.append((inhale(r, b, .09, "ez", .8), at, .45 - .05 * i))
        at += r.uniform(.11, .15)
    return mix(*parts, (level(voice(r, b, (1.25, 1.35, 1, .7), .62, "eVum", (.8, 1, .5, 0), "h", voiced=(1, .9, .5, 0), air=.1)), at, 1))


def mourner_c(r):
    b = Body(196, .92, .9, .3, .2, .15)
    song = level(voice(r, b, (1, 1, 1.19, 1.12, 1.12, 1, .94), 1.05, "mumVum", (.4, .9, 1, .7, .9, .3), "soft", shake=(5.2, .015)))
    return mix(song, (level(voice(r, b, (1.3, 1.5, .9), .2, "eV", (.8, .7, 0), "h", rough=.2, air=.2)), .98, .5))


def somebody(r, child=.15):
    """A body of the crowd."""
    kind = r.random()
    if kind < child:
        return Body(r.uniform(330, 420), .7, .68, .4, .2, .1)
    if kind < .55:
        return Body(r.uniform(215, 290), .88, .85, r.uniform(.4, .7), .2, r.uniform(.1, .4))
    return Body(r.uniform(120, 190), 1, 1, r.uniform(.4, .8), .18, r.uniform(.1, .6))


def far(r, x, high):
    return filtered(x, 150, high, 1.2)


def crowd(r, count, spread, call, high=6000):
    return mix(*[(far(r, level(call(r, somebody(r))), r.uniform(.4, 1) * high), spread * r.random() ** 1.4, r.uniform(.3, 1)) for _ in range(count)])


def clap(r): return filtered(r.standard_normal(samples(.05)), 700, 4500) * decay(samples(.05), .035)


def cheer_a(r):
    def shout(r, b): return voice(r, b, (1.3, r.uniform(1.6, 2.1), 1.6, 1.1), r.uniform(.7, 1.3), ("Vwwa", "ewaa", "oaw")[r.integers(3)], (.5, 1, .8, .4, 0), "h")
    return room(mix(crowd(r, 34, .7, shout), (shape_noise(r, 1.9), 0, .5)), 1.1, .35)


def shape_noise(r, seconds):
    """What so many throats are from far away."""
    n = samples(seconds)
    return filtered(r.standard_normal(n), 450, 2300) * line((.3, 1, 1, .7, .3, 0), n) * wander(r, n, 12, .15)


def cheer_b(r):
    def shout(r, b): return voice(r, b, (1.2, 1.7, 1.3), r.uniform(.3, .6), ("ew", "iaw", "oe")[r.integers(3)], (.7, 1, .7, 0), "h")
    claps = mix(*[(clap(r), r.uniform(.05, 1.75), r.uniform(.3, 1)) for _ in range(60)])
    whistle = tone((1500, 2500), .22, 2, (1, .1), .03)
    return room(mix(claps * 1.2, crowd(r, 9, .9, shout, 9000), (whistle, .55, .16), (tone((2400, 1700), .2, 2, (1, .1), .02), .8, .14)), .5, .2)


def cheer_c(r):
    def shout(r, b): return voice(r, dataclasses.replace(b, f=min(b.f, 210) * .85, throat=1.05, mouth=1.03), (1.1, 1.25, .9), .34, "oaoV", (1, 1, .1), "h", rough=.2)
    parts = []
    for at in (0, .62, 1.24):
        parts += [(crowd(r, 13, .05, shout, 5000), at, 1), (thump(r, 90, .3, .3), at, 2.6), (struck(r, "hollow_wood", 190, .2, .6), at + .01, 1.8), (struck(r, "iron", 420, .3, .5), at + .015, .6)]
    return room(mix(*parts), .9, .3)


def gasp_a(r):
    return room(crowd(r, 26, .12, lambda r, b: inhale(r, b, r.uniform(.3, .5), ("Vw", "ea", "oa")[r.integers(3)], .15), 8000), .7, .25)


def gasp_b(r):
    def ooh(r, b): return voice(r, b, (1, 1.15, .75), r.uniform(.45, .7), "uou", (.4, 1, .7, 0), "soft", press=-.15)
    return room(mix((crowd(r, 10, .06, lambda r, b: inhale(r, b, .22, "oa"), 6000), 0, .8), (crowd(r, 22, .15, ooh, 3500), .12, 1)), .8, .3)


def gasp_c(r):
    def cry(r, b): return voice(r, b, (1.5, 2.0, 1.4), r.uniform(.16, .3), "iwV", (1, 1, .1), press=.1)
    return room(mix(crowd(r, 7, .1, cry, 9000), (crowd(r, 9, .15, lambda r, b: inhale(r, b, .3, "ew", .5), 9000), .02, .5), (crowd(r, 6, .2, hah, 5000), .35, .35)), .5, .2)


# --- the list ---------------------------------------------------------------------

VERSIONS = {}
for _race, _people in PEOPLE.items():
    for _i, _what in enumerate(("attack", "hurt", "death", "laugh")):
        VERSIONS["%s_%s" % (_race, _what)] = {
            _letter: (_who, both(_man, _all[_i][0], _woman, _all[_i][1])) for _letter, (_who, _man, _woman, *_all) in _people.items()}

# In the game each one has their own file: race_m_what and race_f_what.
APART = {("%s_%s_%s" % (_race, _sex, _what)): {_letter: people((_who[1 + _k], _who[3 + _i][_k])) for _letter, _who in _people.items()}
         for _race, _people in PEOPLE.items() for _i, _what in enumerate(("attack", "hurt", "death", "laugh")) for _k, _sex in enumerate("mf")}

VERSIONS.update({
    "npc_hello": {"A": ("Posadero, boca cerrada", hello_a), "B": ("Mujer que se alegra", hello_b), "C": ("Vieja parlanchina", hello_c)},
    "npc_bye": {"A": ("Posadero, boca cerrada", bye_a), "B": ("Mujer que se alegra", bye_b), "C": ("Vieja parlanchina", bye_c)},
    "npc_shop": {"A": ("Madera y monedas", shop_a), "B": ("Paños y tarros", shop_b), "C": ("Balanza y pesas", shop_c)},
    "npc_mourner": {"A": ("Llora sin abrir la boca", mourner_a), "B": ("Hipo y suspiro", mourner_b), "C": ("Nana que se quiebra", mourner_c)},
    "crowd_cheer": {"A": ("Plaza llena", cheer_a), "B": ("Pocos, palmas y silbidos", cheer_b), "C": ("Guerreros a una", cheer_c)},
    "crowd_gasp": {"A": ("Todos cogen aire", gasp_a), "B": ("Un oh que recorre", gasp_b), "C": ("Con gritos sueltos", gasp_c)},
})
