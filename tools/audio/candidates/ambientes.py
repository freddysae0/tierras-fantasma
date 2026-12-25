"""Versions of the family ambientes: the backgrounds, in loops without a cut.

A Place goes round: its noises are circular, its notes make whole turns and what
happens now and then goes on at the beginning if it passes the end. Things
happen at uneven moments, near or far, and at last the loop is turned so that it
joins in a calm moment. In each sound the letters are three places of the same kind.
"""
import numpy as np

import synth
from ambiences import bird, creak, cricket, drop, frog, gull, owl
from candidates.kit import *


def line(points, n):
    """Goes through those values, evenly spaced, in n steps."""
    points = np.asarray(points, float)
    return np.interp(np.linspace(0, 1, n), np.linspace(0, 1, len(points)), points)


def rough_line(r, n, per_second, low, high):
    return line(r.uniform(low, high, max(3, int(n / SR * per_second) + 2)), n)


def swell(r, n, fast, depth=1.0, power=1.0):
    """Something that comes and goes without a rhythm, up to fast times a loop: from 1 - depth to 1."""
    t = np.arange(n) / n
    x = sum(r.uniform(.3, 1) / c ** .3 * np.sin(2 * np.pi * (c * t + r.random())) for c in range(1, fast + 1))
    x = (x - x.min()) / (x.max() - x.min())
    return 1 - depth + depth * x ** power


def loudest(x):
    """At level 1 in its loudest moment, whatever it is made of."""
    size = min(samples(.03), x.shape[-1])
    mono = (np.atleast_2d(x) ** 2).mean(axis=0)
    return x / (np.sqrt(np.convolve(mono, np.ones(size) / size, "same").max()) + 1e-9)


class Place:
    def __init__(self, r, seconds):
        self.r, self.n = r, synth.round_size(samples(seconds))
        self.seconds = self.n / SR
        self.out = np.zeros((2, self.n))
        self.send = np.zeros(self.n)

    def air(self, low, high, loud, fast=4, depth=.5, slope=1.5, power=1.0, move=None, echo=0.0):
        """Noise all around. move: a swell made before, for several airs that move together."""
        move = swell(self.r, self.n, fast, depth, power) if move is None else move
        shared = synth.noise(self.n, self.r, low, high, slope)
        for side in (0, 1):
            own = synth.noise(self.n, self.r, low, high, slope)
            # What moves reaches one ear a little before the other.
            self.out[side] += loud * .71 * (shared + own) * np.roll(move, side * samples(.3))
        self.send += shared * move * loud * echo
        return self

    def wind(self, loud, low=130, high=5000, fast=9, power=1.6, floor=.15):
        """Gusts: the stronger, the more high notes they carry."""
        gust = swell(self.r, self.n, fast, 1 - floor, power)
        middle = np.sqrt(low * high)
        self.air(low, low * 3.5, loud, move=.35 + .65 * gust)
        self.air(low * 3, middle * 1.6, loud * .5, move=gust ** 1.4)
        self.air(middle * 1.5, high, loud * .22, move=gust ** 2.3)
        return gust

    def whistle(self, f, loud, wide=12, reach=.25, fast=7, power=2.0, move=None):
        """Air that sings through a crack: its note goes up with the gust."""
        gust = swell(self.r, self.n, fast, 1, 1) if move is None else move
        phase = np.cumsum(f * 2 ** (reach * (gust - .5) * 2)) / SR
        phase *= max(1, round(phase[-1])) / phase[-1]
        for side in (0, 1):
            a, b = (synth.noise(self.n, self.r, .3, wide, 2.5) for _ in range(2))
            x = a * np.cos(2 * np.pi * phase) + b * np.sin(2 * np.pi * phase)
            self.out[side] += x * loud * .7 * np.roll(gust ** power, side * samples(.2))
        return self

    def hum(self, f, loud, partials=(1, .4, .2), fast=4, depth=.6, beat=1, loose=2.0):
        """A held note whose partials come and go apart; each ear hears another one, beat turns away."""
        t = np.arange(self.n) / self.n
        for k, amount in enumerate(partials, 1):
            turns = round(f * k * self.seconds)
            bend = loose * swell(self.r, self.n, 11)
            for side in (0, 1):
                self.out[side] += loud * amount * 1.4 * np.sin(2 * np.pi * (turns + side * beat) * t + bend + k) * swell(self.r, self.n, fast, depth)
        return self

    def some(self, sound, count, near=.2, far=.05, high=9000, echo=.3, side=.85, pool=0, calm=.35):
        """count times, at uneven moments: sound(r). near and far, how loud it is at each
        distance; the farther, the darker. pool: how many different ones, if there are a lot."""
        r = self.r
        made = [loudest(sound(r)) for _ in range(pool)]
        gaps = calm + r.exponential(1, count)
        starts = (np.cumsum(gaps) / gaps.sum() + r.random()) * self.n
        for start in starts.astype(int):
            x = made[r.integers(pool)] if pool else loudest(sound(r))
            where = r.random() ** .7
            loud = near * (far / near) ** where
            if not pool:
                dark = high * (1600 / high) ** (where * .8)
                x = np.stack([filtered(s, 40, dark, 1.2) for s in x]) if x.ndim == 2 else filtered(x, 40, dark, 1.2)
            pan = r.uniform(-side, side)
            pair = x if x.ndim == 2 else (x, x)
            late = int(pan * 24)
            for ear in (0, 1):
                gain = .75 if x.ndim == 2 else (np.cos, np.sin)[ear]((pan + 1) * np.pi / 4)
                synth.add_round(self.out[ear], pair[ear], start + max(0, late if ear == 0 else -late), loud * gain)
            if echo:
                synth.add_round(self.send, pair[0], start, loud * echo * (.5 + where))
        return self

    def end(self, room=1.2, dark=3000, wet=1.0):
        """The echo of the place, and the loop turned to join where it is calm."""
        out = self.out
        if room:
            out = out + wet * synth.reverb(self.send, room, dark)
        size = samples(.25)
        heard = np.stack([synth.spectrum_filter(side, synth.band(28, 15000, 1.5)) for side in out])
        power = 10 * np.log10((heard ** 2).mean(axis=0)[:self.n // size * size].reshape(-1, size).mean(axis=1) + 1e-12)
        before = np.roll(power, 1)
        at = int(np.argmin(np.maximum(power, before) + 4 * np.abs(power - before)))
        return np.roll(out, -at * size, axis=1)


# --- what happens now and then: f(r) ----------------------------------------------

def warble(r):
    """A blackbird: slow, round notes and a hurried end."""
    base, parts = r.uniform(1500, 2100), []
    for _ in range(int(r.integers(3, 6))):
        n = samples(r.uniform(.09, .24))
        f = base * line(r.uniform(.8, 1.35, 4), n)
        x = np.sin(2 * np.pi * np.cumsum(f) / SR) + .12 * np.sin(4 * np.pi * np.cumsum(f) / SR)
        parts += [x * envelope(n, .02, .05), np.zeros(samples(r.uniform(.02, .09)))]
    for _ in range(int(r.integers(2, 7))):
        n = samples(r.uniform(.025, .05))
        parts += [np.sin(2 * np.pi * np.cumsum(base * r.uniform(1.5, 2.4) * line((1.2, .9), n)) / SR) * envelope(n, .006, .015) * .4, np.zeros(samples(.02))]
    return np.concatenate(parts)


def tit(r):
    f, one = r.uniform(3300, 4300), []
    for _ in range(int(r.integers(2, 5))):
        one += [_note(r, f * 1.18, .09), np.zeros(samples(.025)), _note(r, f, .12), np.zeros(samples(r.uniform(.05, .08)))]
    return np.concatenate(one)


def _note(r, f, seconds):
    n = samples(seconds)
    return np.sin(2 * np.pi * np.cumsum(f * line(r.uniform(.98, 1.03, 4), n)) / SR) * envelope(n, .012, seconds * .5)


def dove(r):
    f = r.uniform(420, 500)
    parts = []
    for seconds, up in ((.22, 1), (.5, 1.12), (.3, .98)):
        n = samples(seconds)
        x = np.sin(2 * np.pi * np.cumsum(f * up * line((.94, 1.04, 1, .95), n)) / SR) * (1 + .25 * np.sin(2 * np.pi * 24 * np.arange(n) / SR))
        parts += [(x + filtered(r.standard_normal(n), 300, 900) * .25) * envelope(n, .06, .12), np.zeros(samples(.08))]
    return np.concatenate(parts)


def crow(r):
    f, parts = r.uniform(430, 540), []
    for _ in range(int(r.integers(1, 4))):
        parts += [throat(r, (f, f * 1.1, f * .85), r.uniform(.22, .34), (1050, 1250, 950), (1900, 2100, 1700), .9, .35, 14, .05), np.zeros(samples(r.uniform(.15, .4)))]
    return np.concatenate(parts)


def pecker(r):
    f, x = r.uniform(620, 900), np.zeros(samples(.9))
    for i in range(int(r.integers(8, 14))):
        synth.add_at(x, struck(r, "hollow_wood", f, .05, .6), samples(.055 * i + .0006 * i * i), 1 - .05 * i)
    return x


def bittern(r):
    n, f = samples(.9), r.uniform(125, 150)
    x = push(np.sin(2 * np.pi * np.cumsum(f * line((.8, 1.03, 1, .95), n)) / SR), 1.8)
    return (x + filtered(r.standard_normal(n), 90, 400) * .2) * envelope(n, .25, .4)


def buzz(r, f=None, seconds=None):
    """A bee or a fly that passes by and turns."""
    n = samples(seconds or r.uniform(1, 3.2))
    f = (f or r.uniform(170, 240)) * rough_line(r, n, 3, .9, 1.12)
    phase = np.cumsum(f) / SR
    x = sum(np.sin(2 * np.pi * k * phase + k) / k ** .8 for k in range(1, 9)) * rough_line(r, n, 30, .7, 1)
    return x * np.sin(np.pi * np.arange(n) / n) ** 2 * rough_line(r, n, 2, .3, 1)


def hopper(r):
    """A grasshopper: legs that scrape in the grass."""
    n = samples(r.uniform(.6, 2))
    beat = (np.arange(n) / SR * r.uniform(11, 18)) % 1
    return filtered(r.standard_normal(n), 4200, 7600, 2) * np.exp(-beat * 4) * envelope(n, .15, .2) * rough_line(r, n, 8, .5, 1)


def rustle(r, seconds=None, low=1300, high=6500):
    seconds = seconds or r.uniform(.3, 1.3)
    return rub(r, seconds, low, high, r.integers(1, 4), .9) + crackle(r, seconds, int(30 * seconds) + 3, low, high, 1) * .8


def twig(r):
    return mix(crackle(r, .1, int(r.integers(2, 6)), 700, 5000, 2.5), struck(r, "wood", r.uniform(320, 600), .08, .8) * .6)


def heavy_step(r):
    """Something big that puts its foot down with care."""
    return mix(thump(r, r.uniform(48, 62), .35, .8), (rustle(r, .5, 700, 3500), .02, .5), (twig(r), r.uniform(.05, .3), .4))


def howl(r):
    n, f = samples(r.uniform(2.2, 3.4)), r.uniform(330, 430)
    hz = f * line((.7, 1.1, 1.18, 1.15, 1.12, .8), n) * rough_line(r, n, 9, .993, 1.007)
    phase = 2 * np.pi * np.cumsum(hz) / SR
    return (np.sin(phase) + .35 * np.sin(2 * phase) + .12 * np.sin(3 * phase)) * envelope(n, .35, 1.0)


def bark(r):
    f, parts = r.uniform(210, 300), []
    for _ in range(int(r.integers(1, 4))):
        parts += [throat(r, (f, f * 1.5, f * .8), .15, (600, 950, 550), (1300, 1700, 1200), .6, .5, 20), np.zeros(samples(r.uniform(.2, .5)))]
    return np.concatenate(parts)


def bell_wether(r):
    """The bell of a sheep that grazes."""
    f = r.uniform(620, 900)
    return mix(*[(struck(r, "bronze", f, .5, .5), i * .27 + r.uniform(0, .12), r.uniform(.3, 1)) for i in range(int(r.integers(1, 4)))])


def bell_far(r):
    return filtered(synth.bell(r.uniform(210, 240), .3, r, 4), 100, 1500)


# Water.

def wave(r, seconds=7.0, foam=.5, low=80):
    """It grows, breaks and goes back dragging what it finds."""
    n = samples(seconds * r.uniform(.8, 1.25))
    at, top = np.arange(n) / n, r.uniform(.33, .46)
    body = np.where(at < top, (at / top) ** 2.4, np.exp(-(at - top) * 7)) * np.clip((1 - at) / .1, 0, 1)
    broken = np.where(at < top, np.clip(at / top, 0, 1) ** 9, np.exp(-(at - top) * 5)) * np.clip((1 - at) / .1, 0, 1)
    back = np.exp(-((at - top - .27) / .13) ** 2) * np.clip((1 - at) / .1, 0, 1)
    sides = []
    for _ in range(2):
        x = filtered(r.standard_normal(n), low, 480, 1) * body + filtered(r.standard_normal(n), 350, 3000, 1) * broken * foam
        sides.append(x + filtered(r.standard_normal(n), 2200, 8000, 1) * (broken * .5 + back * .45) * foam)
    return np.stack(sides)


def slap(r):
    """Water against something hard."""
    return mix(thump(r, r.uniform(70, 110), .3, .7), (water(r, .9, 14, 250, 1100, .7), .02, 1.1))


def pebbles(r):
    """Little stones that the water drags."""
    seconds = r.uniform(1.2, 2.4)
    x = np.zeros(samples(seconds))
    for _ in range(int(90 * seconds)):
        at = r.beta(2, 2.6)
        synth.add_at(x, struck(r, "stone", r.uniform(1100, 2600), .025, .4), int(at * len(x)), r.uniform(.1, 1) * np.sin(np.pi * at))
    return x


def plop(r): return mix(bubble(r, r.uniform(250, 480), .14), (water(r, .3, 5, 400, 1000, .15), .04, .6))
def gurgle(r): return grains(r, r.uniform(.5, 1.4), int(r.integers(6, 16)), lambda r: bubble(r, r.uniform(140, 420), r.uniform(.06, .16)), 1, .3)
def splash(r): return filtered(r.standard_normal(samples(.03)) * decay(samples(.03), .02), r.uniform(900, 2500), 8000)
def leaf_drop(r): return filtered(r.standard_normal(samples(.05)), 350, r.uniform(1200, 3000)) * decay(samples(.05), .03)
def tile_drop(r): return struck(r, "ceramic", r.uniform(900, 1900), .05, .5)


def thunder(r):
    n = samples(r.uniform(4, 6))
    x = filtered(r.standard_normal(n), 28, 210, 1.3) * rough_line(r, n, 3, .1, 1) + filtered(r.standard_normal(n), 120, 700, 1.3) * rough_line(r, n, 6, 0, .35)
    return x * envelope(n, .25, n / SR * .7)


# Fire.

def snap(r):
    m = samples(r.uniform(.003, .02))
    return filtered(r.standard_normal(m) * decay(m, .012), r.uniform(500, 1800), r.uniform(4000, 8000))


def pop(r): return mix(snap(r), struck(r, "wood", r.uniform(260, 520), .07, .7) * .7, (crackle(r, .35, 9, 1200, 7000, 2), .02, .5))
def sap(r): return hiss(r, r.uniform(.5, 1.8), r.uniform(2200, 3500), 7000)


def flames(p, loud, fast=70, low=60, high=480):
    """The fire that licks: it flutters several times a second."""
    move = swell(p.r, p.n, fast, .75) * swell(p.r, p.n, 5, .4)
    return p.air(low, high, loud, move=move, slope=1.2).air(high, high * 5, loud * .22, move=move ** 2)


# Wood, metal and paper.

def knock(r): return struck(r, "hollow_wood", r.uniform(130, 260), .16, .4) + thump(r, 90, .16, .6) * .5
def old_step(r): return mix(thump(r, 85, .2, .6), struck(r, "wood", r.uniform(170, 240), .14, .4) * .7, (creak(r), .05, .25))
def steps(r): return mix(*[(old_step(r), i * r.uniform(.6, .75), r.uniform(.6, 1)) for i in range(int(r.integers(2, 6)))])
def stone_steps(r): return mix(*[(mix(struck(r, "stone", r.uniform(420, 560), .06, .5), thump(r, 100, .1, .5) * .6), i * r.uniform(.5, .58), r.uniform(.6, 1)) for i in range(int(r.integers(3, 8)))])


def chain(r):
    seconds = r.uniform(.4, 1.3)
    return grains(r, seconds, int(16 * seconds) + 4, lambda r: struck(r, "iron", r.uniform(900, 2100), .07, .6), 1, .3)


def anvil(r):
    f, x = r.uniform(900, 1250), np.zeros(samples(3))
    beat, at = r.uniform(.42, .6), 0.0
    for _ in range(int(r.integers(2, 7))):
        synth.add_at(x, struck(r, "iron", f, .4, .8), samples(at), r.uniform(.6, 1))
        at += beat * r.uniform(.93, 1.07)
    return x


def pickaxe(r):
    x, at = np.zeros(samples(4.5)), 0.0
    for _ in range(int(r.integers(2, 5))):
        synth.add_at(x, mix(struck(r, "iron", 1350, .16, .8) * .6, struck(r, "stone", 620, .1, .8), (grains(r, .4, 8, lambda r: struck(r, "stone", r.uniform(900, 1800), .03, .5), 1.6), .04, .4)), samples(at), r.uniform(.6, 1))
        at += r.uniform(.85, 1.1)
    return x


def saw(r):
    x, at = np.zeros(samples(4)), 0.0
    for i in range(int(r.integers(3, 7))):
        stroke = rub(r, .34, 500 if i % 2 else 800, 3600, 1, .7)
        synth.add_at(x, stroke * (1 + .5 * np.sign(np.sin(2 * np.pi * 95 * np.arange(len(stroke)) / SR))), samples(at), r.uniform(.6, 1))
        at += .42
    return x


def cart(r):
    """A cart on the stones: wheels, boards and an axle without grease."""
    seconds = r.uniform(3, 5)
    x = grains(r, seconds, int(9 * seconds), lambda r: mix(thump(r, r.uniform(70, 120), .12, .4), struck(r, "wood", r.uniform(180, 300), .08, .4) * .6), 1, 0)
    x = mix(x, (filtered(r.standard_normal(len(x)), 120, 900), 0, .12), (squeak(r, 620, .4, .2), r.uniform(.3, 1), .12), (squeak(r, 640, .4, .2), r.uniform(1.6, 2.4), .1))
    return x * np.sin(np.pi * np.arange(len(x)) / len(x)) ** .8


def mug(r): return mix(struck(r, "ceramic", r.uniform(520, 900), .12, .4), (struck(r, "ceramic", r.uniform(560, 950), .1, .4), r.uniform(.03, .2), .7), thump(r, 120, .1, .7) * .5)
def dice(r): return mix(rub(r, .5, 700, 3500, 4, .9) * .4, (grains(r, .5, 9, lambda r: struck(r, "bone", r.uniform(1100, 1700), .035, .7), 1.5), .5, 1))
def bone(r): return struck(r, "bone", r.uniform(700, 1300), .08, .6)
def bones(r): return grains(r, r.uniform(.3, .9), int(r.integers(3, 9)), bone, 1, .3)
def tiny_bell(r): return struck(r, "blade", r.uniform(1100, 1700), .9, .1)
def page(r): return rub(r, r.uniform(.35, .7), 900, 6500, 1, .75)


def quill(r):
    """A pen that writes: down strokes that press and up strokes that hardly touch."""
    x, at = np.zeros(samples(3.4)), 0.0
    for _ in range(int(r.integers(5, 16))):
        long = r.uniform(.05, .16)
        synth.add_at(x, rub(r, long, 1700, r.uniform(4500, 7000), 1, .8), samples(at), r.uniform(.3, 1))
        at += long + r.uniform(.02, .06) + (r.uniform(.15, .35) if r.random() < .2 else 0)
    return x


def ice(r):
    """The ice that gives, far below: a note that falls."""
    n = samples(r.uniform(.5, 1.1))
    f = r.uniform(500, 1100) * np.exp(-np.arange(n) / SR * 5) + r.uniform(70, 110)
    return mix(np.sin(2 * np.pi * np.cumsum(f) / SR) * decay(n, .9), crackle(r, .12, 8, 900, 6000, 2) * .7)


def rockfall(r): return grains(r, r.uniform(.5, 1.5), int(r.integers(6, 20)), lambda r: struck(r, "stone", r.uniform(500, 1500), .05, .5), 1.7)
def flap(r): return mix(*[(filtered(r.standard_normal(samples(.09)), 150, 1800) * envelope(samples(.09), .02, .06), i * r.uniform(.09, .13), r.uniform(.4, 1)) for i in range(int(r.integers(3, 9)))])


def bats(r):
    x = flap(r) * .5
    for _ in range(int(r.integers(4, 10))):
        synth.add_at(x, _note(r, r.uniform(4500, 7000), .02), int(r.random() * len(x) * .9), r.uniform(.1, .4))
    return x


def cloth(r): return rub(r, r.uniform(.5, 1.2), 250, 2200, r.integers(2, 6), .3)


def ratchet(r):
    x, at = np.zeros(samples(2.2)), 0.0
    step = r.uniform(.06, .12)
    for i in range(int(r.integers(5, 16))):
        synth.add_at(x, struck(r, "iron", 780, .05, .7), samples(at), r.uniform(.5, 1))
        at += step * (1 + .03 * i)
    return x


def gear(r):
    """An enormous wheel takes one more tooth."""
    return mix(thump(r, 62, .5, .4), struck(r, "iron", r.uniform(150, 210), .8, .5) * .8, (struck(r, "hollow_wood", 170, .2, .5), .06, .8), (chain(r), .1, .15))


def spring(r):
    n = samples(1.6)
    f = r.uniform(180, 260)
    x = sum(np.sin(2 * np.pi * f * k * (1 + .0025 * k * k) * np.arange(n) / SR + r.random() * 6) * decay(n, 1.4 / k ** .5) / k for k in range(1, 12))
    return x * (1 + .4 * np.sin(2 * np.pi * r.uniform(7, 12) * np.arange(n) / SR)) * envelope(n, .002, .2)


# People and what is no longer people.

def talk(r, pitch=None, syllables=None, whisper=False, slow=1.0, mouth=1.0):
    """Someone who talks over there: nobody's language."""
    pitch = pitch or (r.uniform(95, 150) if r.random() < .6 else r.uniform(175, 250))
    mouth = mouth * (1 if pitch < 165 else .86)
    parts, count = [], syllables or int(r.integers(4, 12))
    for i in range(count):
        n = samples(r.uniform(.1, .22) * slow)
        if whisper:
            x = r.standard_normal(n)
        else:
            f = pitch * (1.12 - .25 * i / count) * line(r.uniform(.9, 1.15, 3), n)
            phase = np.cumsum(f * (1 + .02 * r.standard_normal(n // 200 + 1)[np.arange(n) // 200])) / SR
            x = (phase % 1 < .12).astype(float) * 4 - .48 + r.standard_normal(n) * .12
        halves = []
        for _ in range(2):
            first, second = r.uniform(320, 760) / mouth, r.uniform(850, 2100) / mouth
            shape = lambda hz, a=first, b=second: (np.exp(-.5 * ((hz - a) / 100) ** 2) + .5 * np.exp(-.5 * ((hz - b) / 150) ** 2) + .12 * np.exp(-.5 * ((hz - 2700) / 300) ** 2) + .015) / (1 + (hz / 5000) ** 4)
            halves.append(synth.spectrum_filter(synth.padded(x, 1500), shape)[:n])
        go = np.arange(n) / n
        parts.append((halves[0] * (1 - go) + halves[1] * go) * envelope(n, .025, .05) * r.uniform(.5, 1))
        if r.random() < .3:
            m = samples(r.uniform(.03, .08))
            parts.append(filtered(r.standard_normal(m), 2200, 6000) * envelope(m, .01, .02) * .12 * np.abs(parts[-1]).max())
        elif r.random() < .25:
            parts.append(np.zeros(samples(r.uniform(.05, .25))))
    return np.concatenate(parts)


def whispering(r): return talk(r, 120, int(r.integers(4, 10)), True)
def slow_voice(r): return talk(r, r.uniform(85, 130), int(r.integers(3, 7)), False, 2.6)
def backwards_talk(r): return backwards(talk(r, None, int(r.integers(3, 8)), r.random() < .5, 1.5))
def chuckle(r):
    f = r.uniform(130, 260)
    return mix(*[(throat(r, (f * 1.1, f * .85), .11, (650, 560), (1250, 1150), .2, .4, 16), i * .17, 1 - .13 * i) for i in range(int(r.integers(3, 6)))])


def goblin_talk(r): return talk(r, r.uniform(260, 380), int(r.integers(4, 12)), False, .7, .78)


def breath_out(r, seconds=2.6, low=350, high=1500):
    n = samples(seconds * r.uniform(.8, 1.25))
    return filtered(r.standard_normal(n), low, high, 1.5) * envelope(n, n / SR * .55, n / SR * .43)


def chant(r, notes_of=(98, 110, 116.5), seconds=3.2, mouth=(480, 850)):
    """Some monks, or some orcs, on one vowel."""
    n = samples(seconds * r.uniform(.8, 1.2))
    f = notes_of[r.integers(len(notes_of))]
    x = sum(throat(r, (f * a, f * a * 1.005, f * a * .995), n / SR, mouth[:1] * 2, mouth[1:] * 2, .1, .12, 16, .008)[:n] for a in (.995, 1, 1.006))
    return x[:n] * envelope(len(x[:n]), .5, 1)


def beat_heart(r, f=46):
    return mix(tone((f * 1.8, f), .4, .35, (1, .5, .25, .1), .012), (tone((f * 2.1, f * 1.2), .3, .25, (1, .5, .25), .012), .31, .6))


def drums(r):
    """A few bars of far drums; they never play the same."""
    x, step = np.zeros(samples(6)), r.uniform(.2, .26)
    figure = r.random(8) < .45
    figure[0] = True
    for i in range(int(r.integers(12, 24))):
        if figure[i % 8] or r.random() < .1:
            synth.add_at(x, synth.war_drum(r) if i % 8 == 0 or r.random() < .2 else synth.frame_drum(r) * .7, samples(i * step * r.uniform(.985, 1.015)), r.uniform(.6, 1))
    return x


def far_note(r, notes_of, instrument, seconds=1.5):
    return instrument(notes_of[r.integers(len(notes_of))], seconds, r)


def groan(r, f=60, seconds=2.5):
    """Something enormous that gives: wood, meat or stone."""
    n = samples(seconds * r.uniform(.7, 1.3))
    hz = f * rough_line(r, n, 3, .75, 1.35)
    x = ((np.cumsum(hz) / SR) % 1) ** 3 - .25
    return filtered(x, 90, 900) * envelope(n, .5, .9) * rough_line(r, n, 9, .4, 1)


# --- open country --------------------------------------------------------------------

def field_a(r):
    p = Place(r, 24)
    gust = p.wind(.1, 150, 5500, 8)
    p.air(2600, 7500, .02, move=gust ** 2 * swell(r, p.n, 60, .6))
    return p.some(bird, 5, .05, .012).some(warble, 2, .04, .015).some(hopper, 3, .025, .01, 8000).end(.6)


def field_b(r):
    p = Place(r, 24).air(140, 600, .05, 5, .6).air(1800, 5000, .008, 6, .7)
    return p.some(buzz, 5, .07, .02, 4000, 0).some(hopper, 9, .035, .008, 8000, 0).some(bell_wether, 4, .035, .01, 4000).some(cricket, 3, .02, .008, 7000, 0).end(.8)


def field_c(r):
    p = Place(r, 24)
    gust = p.wind(.17, 90, 2600, 6, 1.3, .3)
    p.whistle(310, .015, 25, .2, move=gust)
    return p.some(crow, 3, .05, .015, 4000, .6).some(lambda r: rustle(r, 1.4, 900, 4000), 3, .04, .02).end(1.4, 2000)


def forest_a(r):
    p = Place(r, 24)
    gust = p.wind(.08, 180, 3000, 7)
    p.air(1500, 6500, .05, move=gust ** 1.5 * swell(r, p.n, 90, .5) + .08)
    return p.some(warble, 5, .06, .015).some(tit, 3, .04, .01).some(bird, 4, .04, .01).some(pecker, 1, .03, .02).some(creak, 2, .03, .015, 1500).end(1.3)


def forest_b(r):
    p = Place(r, 24).air(90, 420, .07, 3, .4).air(700, 2300, .012, 5, .6)
    p.some(leaf_drop, 110, .09, .015, 3500, .2, pool=30, calm=.1).some(drop, 5, .05, .02, 2500, .5)
    return p.some(dove, 3, .05, .02, 2000, .7).some(frog, 3, .03, .012, 1500).some(warble, 1, .02, .01, 2500, .9).end(1.8, 1800)


def forest_c(r):
    p = Place(r, 24).air(50, 210, .11, 3, .7).air(400, 1300, .012, 5, .9)
    p.whistle(520, .008, 40, .15)
    return p.some(twig, 4, .11, .03, 5000, .5).some(heavy_step, 2, .12, .06, 1500, .5).some(rustle, 3, .05, .02, 4500).some(lambda r: breath_out(r, 2.2, 120, 700), 2, .07, .03).some(bird, 1, .02, .01).end(1.6, 2000)


def night_a(r):
    p = Place(r, 24).air(150, 600, .035, 3, .4)
    p.air(4200, 5600, .008, 7, .4, 3)
    return p.some(cricket, 17, .055, .008, 7500, .1).some(hopper, 5, .03, .008, 8000, .1).some(rustle, 2, .025, .01).some(frog, 2, .02, .01, 1500).end(.6)


def night_b(r):
    p = Place(r, 24)
    p.whistle(430, .02, 30, .3, move=p.wind(.12, 110, 2600, 6))
    return p.some(owl, 2, .07, .025, 2500, .7).some(creak, 2, .03, .015, 1500).some(cricket, 2, .02, .008, 6000).end(1.8, 2200)


def night_c(r):
    p = Place(r, 24).air(60, 260, .06, 3, .5).air(900, 3000, .005, 5, .7)
    return p.some(howl, 1, .03, .02, 1500, 1).some(twig, 2, .06, .02, 4000).some(flap, 2, .05, .02, 2500).some(cricket, 3, .022, .008, 6500).some(rustle, 2, .03, .012).end(2.4, 2000)


def sea_a(r):
    p = Place(r, 24).air(60, 380, .06, 3, .4).air(500, 2500, .012, 4, .5)
    return p.some(lambda r: wave(r, 8.5, .55, 60), 4, .26, .16, 9000, 0, calm=1.2).some(gull, 1, .02, .012).end(0)


def sea_b(r):
    p = Place(r, 24).air(50, 320, .1, 6, .5).air(600, 3500, .02, 8, .6)
    return p.some(lambda r: wave(r, 4, .9, 50), 5, .24, .1, 9000, .2, calm=.8).some(slap, 6, .2, .06, 5000, .3).some(gurgle, 7, .08, .02, 2000, .3).some(gull, 3, .03, .01).end(1.2, 2500)


def sea_c(r):
    p = Place(r, 24).air(90, 500, .025, 4, .5).air(2500, 6500, .005, 5, .6)
    return p.some(lambda r: wave(r, 5, .3, 130), 5, .1, .05, 7000, 0, calm=1).some(pebbles, 5, .085, .03, 7000, .1).some(plop, 6, .05, .015, 3000, .1).end(.5)


def marsh_a(r):
    p = Place(r, 24).air(110, 480, .03, 3, .4)
    return p.some(frog, 26, .12, .012, 3500, .3, calm=.05).some(cricket, 5, .02, .006, 7000).some(plop, 4, .05, .015, 2500).end(1)


def marsh_b(r):
    p = Place(r, 24).air(60, 260, .06, 3, .5).air(500, 1400, .006, 5, .8)
    return p.some(gurgle, 9, .13, .03, 2000).some(plop, 6, .1, .02, 2200).some(lambda r: buzz(r, r.uniform(260, 380)), 8, .05, .012, 5000, 0).some(lambda r: groan(r, 48, 1.4), 2, .05, .02, 700).end(.7, 1600)


def marsh_c(r):
    p = Place(r, 24)
    gust = p.wind(.055, 170, 3500, 7)
    p.air(2400, 6800, .035, move=gust ** 2 * swell(r, p.n, 70, .7) + .05)
    return p.some(bittern, 2, .06, .03, 900, .6).some(plop, 3, .05, .015).some(flap, 2, .04, .015, 3000).some(warble, 1, .02, .01).end(1.4, 2200)


def desert_a(r):
    p = Place(r, 24)
    gust = p.wind(.09, 200, 3500, 7, 1.8)
    p.air(3000, 8000, .055, move=gust ** 1.7 * swell(r, p.n, 50, .4) + .06, slope=1)
    return p.end(0)


def desert_b(r):
    """Some dunes hum when the sand slides."""
    p = Place(r, 24).air(120, 500, .05, 5, .7).air(3000, 7000, .008, 6, .8)
    move = swell(r, p.n, 5, .8)
    for f, loud in ((84, .1), (168, .08), (253, .035), (337, .015)):
        p.whistle(f, loud, 4, .06, move=move, power=1.3)
    return p.end(1.6, 1500)


def desert_c(r):
    p = Place(r, 24).air(200, 800, .016, 4, .6)
    p.air(4300, 6200, .007, 6, .9, 3)
    grain = lambda r: grains(r, r.uniform(.6, 1.6), 40, lambda r: struck(r, "stone", r.uniform(1600, 3200), .012, .4), 1.3)
    return p.some(hopper, 6, .035, .008, 7500, 0).some(grain, 4, .035, .012, 6500, 0).some(lambda r: struck(r, "stone", r.uniform(500, 900), .06, .7), 4, .05, .015).some(buzz, 2, .03, .012, 3500, 0).end(.5)


def wind_a(r):
    p = Place(r, 24)
    gust = p.wind(.14, 130, 4200, 8)
    p.air(1700, 5200, .03, move=gust ** 1.6 * swell(r, p.n, 80, .6))
    return p.some(rustle, 3, .03, .015, 5000).end(0)


def wind_b(r):
    """It is calm, and then it comes all at once."""
    p = Place(r, 24).air(70, 260, .05, 3, .4)
    p.wind(.24, 100, 3600, 11, 3.2, .04)
    return p.some(cloth, 2, .05, .03, 2000).end(0)


def wind_c(r):
    p = Place(r, 24)
    gust = p.wind(.08, 150, 2200, 7)
    for f, loud in ((233, .06), (349, .045), (471, .018)):
        p.whistle(f, loud, 9, .07, move=np.roll(gust, int(r.random() * samples(2))))
    return p.some(rockfall, 2, .035, .015, 4000, .5).end(1.8, 1800)


def cold_a(r):
    p = Place(r, 24)
    gust = p.wind(.11, 170, 5500, 9)
    p.whistle(840, .045, 14, .35, move=gust).whistle(1330, .018, 18, .3, move=np.roll(gust, samples(.8)))
    return p.end(1.6, 3000)


def cold_b(r):
    p = Place(r, 24)
    gust = p.wind(.15, 110, 5000, 12, 1.1, .35)
    p.air(3200, 8000, .05, move=gust ** 1.5 * swell(r, p.n, 160, .6), slope=1)
    return p.some(snap, 260, .05, .008, 7000, 0, pool=40, calm=.05).end(0)


def cold_c(r):
    p = Place(r, 24).air(45, 190, .1, 4, .5).air(300, 900, .015, 6, .8)
    p.whistle(610, .012, 8, .2)
    return p.some(ice, 5, .11, .03, 3000, .8).some(lambda r: groan(r, 42, 2), 2, .06, .03, 600, .6).end(3, 2600)


# --- the other world --------------------------------------------------------------------

def rift_a(r):
    p = Place(r, 24).air(40, 170, .1, 3, .5).hum(55, .05, (1, .7, .3, .15))
    return p.some(lambda r: breath_out(r, 3.4), 4, .12, .06, 2500, .5, calm=1).some(lambda r: backwards(breath_out(r, 2, 700, 2600)), 3, .05, .02, 4000, .8).end(2.6, 2200)


def rift_b(r):
    p = Place(r, 24).air(90, 420, .07, 9, .8, power=2)
    p.hum(73, .045, (1, .2, .6, .1, .3), 7, .9, 3)
    tear = lambda r: rub(r, r.uniform(.4, 1.3), 700, 5000, 1, 1)
    return p.some(tear, 6, .09, .02, 5500, .6).some(lambda r: crackle(r, r.uniform(.3, 1), 24, 1200, 6500), 7, .06, .015, 7000, .3).some(cloth, 4, .06, .02, 1800, .4).end(1.6)


def rift_c(r):
    p = Place(r, 24).air(120, 700, .05, 5, .6).hum(110, .012, (1, .5))
    voices = lambda r: chant(r, (220, 233, 293.7, 311), 4.5, (420, 1000))
    return p.some(lambda r: voices(r) if r.random() < .6 else backwards(voices(r)), 8, .07, .02, 2500, 1, calm=.6).some(whispering, 4, .03, .01, 5000, .7).end(4, 2400)


def veil_heart_a(r):
    """On one side, a morning; on the other, what answers it."""
    p = Place(r, 24)
    here, there = np.zeros(p.n), p.send
    p.send = here
    p.some(warble, 4, .06, .025, 8000, 1).some(bird, 3, .04, .02, 8000, 1)
    p.send = there + backwards(np.roll(here, samples(5))) * .9
    p.air(160, 900, .03, 5, .6)
    p.hum(49, .05, (1, .6, .3, .15))
    return p.some(lambda r: breath_out(r, 3), 3, .07, .04, 1500, .6).end(3, 2600)


def veil_heart_b(r):
    p = heart_beats(Place(r, 24).air(40, 150, .08, 3, .4), 1.9, .17, 46, 1200)
    p.whistle(185, .05, 10, .3, 5).whistle(277, .03, 12, .3, 5)
    return p.some(lambda r: rub(r, 1.2, 500, 3500, 1, 1), 3, .05, .02, 4000, .7).some(whispering, 3, .03, .012, 4000, .8).end(2.2, 1800)


def veil_heart_c(r):
    p = Place(r, 24).air(120, 600, .03, 5, .6).air(500, 2400, .012, 6, .8)
    for f, loud in ((146.8, .04), (220.4, .03), (311, .022), (466.5, .014), (622.5, .008)):
        p.whistle(f, loud * 1.4, 2.5, .006, 6, .8).whistle(2.76 * f, loud * .2, 4, .006, 7)
    return p.some(lambda r: struck(r, "glass", r.uniform(500, 1100), 1.4, .1), 5, .035, .012, 5000, 1).some(ice, 2, .04, .02, 2500, 1).end(4.5, 3500)


def ghost_a(r):
    """The world is still there, but behind a wall of water."""
    p = Place(r, 24).air(50, 240, .09, 4, .5)
    return p.some(talk, 5, .06, .02, 520, .8).some(bell_far, 1, .05, .04, 500, 1).some(bird, 4, .02, .008, 1900, 1).some(lambda r: thump(r, 60, .4, .9), 4, .06, .02, 400, .8).end(3, 900)


def ghost_b(r):
    p = Place(r, 24)
    gust = p.wind(.07, 200, 3000, 6)
    p.whistle(390, .035, 10, .4, move=gust).whistle(585, .02, 12, .4, move=np.roll(gust, samples(1.5)))
    return p.some(backwards_talk, 7, .055, .015, 3000, 1).end(3.5, 2600)


def ghost_c(r):
    p = heart_beats(Place(r, 24).air(60, 200, .03, 3, .5), 2.7, .06, 52, 600)
    p.hum(1244, .003, (1,), 5, .9).hum(311, .01, (1, .3), 4, .8)
    return p.some(lambda r: breath_out(r, 2.8, 400, 2000), 3, .035, .02, 2500, .8).end(3, 1500)


def veil_a(r):
    p = Place(r, 12).air(150, 600, .03, 6, .7)
    for f, loud in ((98, .06), (147, .04), (196, .03), (311, .02)):
        p.whistle(f, loud * 1.2, 3, .012, 6, .9).whistle(2 * f, loud * .4, 5, .012, 8)
    return p.some(lambda r: breath_out(r, 1.8, 600, 2400), 3, .06, .03, 3500, .6).end(1.8, 2600)


def veil_b(r):
    p = Place(r, 12).air(90, 300, .04, 5, .6)
    return p.some(whispering, 9, .1, .03, 6500, .4, calm=.1).some(backwards_talk, 3, .05, .02, 3000, .8).end(1.6, 3000)


def veil_c(r):
    p = Place(r, 12)
    move = swell(r, p.n, 80, .8) * swell(r, p.n, 7, .7)
    p.air(120, 700, .1, move=move).air(900, 4500, .03, move=move ** 2)
    return p.some(lambda r: rub(r, .7, 600, 5000, 1, 1), 5, .08, .03, 6000, .3).some(snap, 60, .07, .015, 7000, 0, pool=20, calm=.05).end(.8)


# --- water from the sky ------------------------------------------------------------------

def rain_a(r):
    p = Place(r, 20).air(350, 2900, .07, 5, .25, 1.2).air(150, 500, .02, 3, .3)
    return p.some(leaf_drop, 420, .11, .02, 4000, 0, pool=60, calm=.05).some(drop, 6, .03, .01, 2500).end(0)


def rain_b(r):
    p = Place(r, 20).air(900, 7000, .055, 4, .2, .8).air(200, 700, .03, 3, .3)
    gutter = lambda r: water(r, r.uniform(.8, 1.8), 22, 400, 1500, .1)
    return p.some(tile_drop, 380, .08, .012, 6000, .1, pool=60, calm=.05).some(gutter, 9, .06, .025, 3500, .2, .4).end(.5)


def rain_c(r):
    p = Place(r, 20).air(1800, 7500, .016, 4, .3, 1).air(120, 420, .025, 4, .5)
    puddle = lambda r: mix(bubble(r, r.uniform(500, 1500), .06), splash(r) * .5)
    return p.some(puddle, 110, .1, .012, 6000, .2, pool=50, calm=.1).some(drop, 8, .06, .02, 3000, .4).end(.7)


def storm_a(r):
    p = Place(r, 20).air(300, 4200, .16, 6, .3, .9).air(80, 350, .05, 4, .4)
    return p.some(splash, 300, .15, .03, 7000, 0, pool=50, calm=.05).some(thunder, 2, .2, .12, 600, .5).end(1.8, 1500)


def storm_b(r):
    """The wind throws the rain in sheets."""
    p = Place(r, 20)
    gust = p.wind(.2, 90, 2600, 11, 1.4, .2)
    p.air(700, 7500, .15, move=np.roll(gust, samples(.3)) ** 1.5 + .12, slope=.8)
    p.whistle(520, .03, 20, .4, move=gust)
    return p.some(creak, 2, .08, .05, 1500).some(thunder, 1, .14, .12, 400, .5).end(1.5, 1500)


def storm_c(r):
    p = Place(r, 20).air(1200, 6500, .05, 6, .4, .9).air(100, 420, .06, 5, .5)
    hail = lambda r: mix(struck(r, "wood", r.uniform(350, 900), .05, .8), snap(r) * .6)
    return p.some(hail, 520, .16, .025, 6500, 0, pool=60, calm=.03).some(thunder, 1, .16, .14, 700, .4).end(1.2, 1800)


# --- towns --------------------------------------------------------------------------------

def city_a(r):
    p = Place(r, 24).air(200, 900, .02, 4, .3)
    p.some(talk, 34, .07, .008, 5000, .5, calm=.1).some(chuckle, 3, .04, .015, 4000).some(anvil, 2, .03, .012, 5000, .8)
    return p.some(flap, 2, .04, .02, 3000).some(stone_steps, 5, .05, .015, 5000).some(mug, 2, .03, .01).end(1, 2800)


def city_b(r):
    p = Place(r, 24).air(150, 650, .022, 4, .3)
    p.some(anvil, 5, .08, .02, 6500, .5).some(saw, 3, .055, .02, 4500, .3).some(cart, 2, .09, .05, 4000, .3)
    return p.some(talk, 7, .04, .01, 3500, .5).some(knock, 6, .06, .015, 3000, .4).end(.9, 2800)


def city_c(r):
    p = Place(r, 24).air(110, 480, .035, 4, .5)
    p.some(stone_steps, 3, .07, .02, 4500, .7).some(bark, 2, .035, .015, 1800, .8).some(lambda r: squeak(r, (480, 560), .5, .2), 2, .03, .015, 2500, .6)
    return p.some(bell_far, 1, .03, .025, 1200, .8).some(talk, 3, .025, .012, 1500, .7).some(owl, 1, .02, .015, 2000, .8).end(1.8, 2200)


def city_veil_a(r):
    p = Place(r, 24)
    flames(p, .05, 150)
    p.some(drums, 3, .13, .06, 900, .5, .5, calm=1).some(snap, 90, .05, .01, 6000, 0, pool=40, calm=.05)
    return p.some(lambda r: talk(r, r.uniform(65, 100), None, False, 1.2, 1.25), 6, .05, .015, 2500, .4).end(1.8, 1600)


def city_veil_b(r):
    p = Place(r, 24).air(180, 800, .02, 4, .4)
    p.some(goblin_talk, 24, .07, .012, 5500, .4, calm=.1).some(chain, 5, .05, .015, 6000).some(lambda r: grains(r, .5, 8, lambda r: struck(r, "blade", r.uniform(1300, 1900), .1, .3)), 4, .035, .012, 6500)
    return p.some(lambda r: talk(r, r.uniform(65, 95), None, False, 1.2, 1.25), 7, .06, .02, 2500).some(knock, 5, .05, .02, 3000).some(gull, 1, .015, .01).end(.8, 2600)


def city_veil_c(r):
    p = Place(r, 24).air(90, 420, .04, 5, .6).whistle(196, .015, 8, .2)
    p.hum(65.4, .025, (.6, 1, .5, .4, .2, .12), 6, .9)
    p.some(lambda r: chant(r, (65.4, 73.4, 98), 4.5, (420, 750)), 5, .09, .04, 1700, .7, calm=.8)
    return p.some(chain, 3, .04, .015, 4000, .6).some(howl, 1, .025, .02, 1300, 1).some(pop, 5, .04, .015, 5000).end(2.6, 1800)


def tavern_a(r):
    p = Place(r, 20).air(250, 1000, .03, 5, .3)
    p.some(talk, 62, .1, .015, 5000, .3, calm=.05).some(chuckle, 8, .09, .03, 4500).some(mug, 9, .08, .025, 6000)
    return p.some(old_step, 6, .06, .02, 2500).some(knock, 3, .08, .04, 2500).end(.45, 2400)


def tavern_b(r):
    p = Place(r, 20)
    flames(p, .045, 120)
    p.some(snap, 80, .09, .015, 7000, .1, .3, pool=40, calm=.05).some(pop, 3, .1, .05, 6000, .1, .3)
    return p.some(lambda r: talk(r, r.uniform(90, 135)), 9, .045, .02, 2200, .2).some(mug, 2, .05, .025, 5000).some(creak, 3, .03, .015, 1800).end(.4, 2000)


def tavern_c(r):
    p = Place(r, 20).air(200, 800, .02, 4, .3)
    p.some(dice, 4, .09, .04, 6500, .2).some(lambda r: hiss(r, r.uniform(.8, 2), 1800, 6000), 4, .04, .02, 6000, .1).some(gurgle, 5, .04, .02, 2000, .1)
    p.some(lambda r: mix(*[(struck(r, "wood", 420, .05, .7), i * .17, r.uniform(.6, 1)) for i in range(int(r.integers(4, 10)))]), 3, .06, .03, 4000, .2)
    return p.some(talk, 16, .06, .02, 4000, .3).some(chuckle, 3, .06, .03, 4000).some(steps, 3, .05, .025, 2000).end(.4, 2300)


# --- below ground and inside ----------------------------------------------------------------

def cave_a(r):
    p = Place(r, 24).air(45, 190, .06, 3, .4).air(300, 800, .004, 5, .7)
    return p.some(drop, 13, .11, .02, 4500, .9, calm=.15).some(plop, 2, .06, .03, 2000, .9).end(3.2, 3000)


def cave_b(r):
    p = Place(r, 24).air(55, 230, .06, 4, .5)
    p.some(pickaxe, 3, .045, .018, 3500, .9).some(creak, 5, .08, .025, 1800, .4).some(rockfall, 4, .06, .02, 4500, .6)
    return p.some(drop, 4, .05, .02, 3500, .6).some(chain, 2, .04, .015, 4500, .7).some(cart, 1, .05, .04, 900, .7).end(1.8, 2200)


def cave_c(r):
    p = Place(r, 24).air(110, 700, .06, 7, .4, 1, echo=.4).air(900, 2600, .01, 9, .5, echo=.4)
    p.whistle(175, .025, 12, .2, 5)
    return p.some(gurgle, 9, .08, .02, 2200, .5).some(bats, 3, .06, .02, 7000, .6).some(drop, 3, .05, .02, 3500, .8).end(2.4, 2200)


def ship_a(r):
    p = Place(r, 24).air(50, 240, .09, 5, .6)
    p.air(400, 1500, .015, 5, .8)
    return p.some(creak, 11, .1, .025, 2500, .4).some(lambda r: groan(r, 38, 2.6), 3, .1, .05, 800, .4).some(slap, 3, .06, .025, 700, .3).end(.8, 1800)


def ship_b(r):
    p = Place(r, 24)
    gust = p.wind(.14, 80, 2400, 9, 1.3, .25)
    p.whistle(440, .03, 14, .3, move=gust).whistle(655, .015, 16, .3, move=np.roll(gust, samples(.6)))
    p.some(lambda r: wave(r, 5, .7, 45), 4, .24, .14, 3500, .1, calm=1).some(cloth, 5, .1, .04, 2500, .1)
    return p.some(creak, 6, .1, .04, 2500, .3).some(thunder, 1, .1, .09, 350).end(.9, 1800)


def ship_c(r):
    """There is nobody, and somebody walks overhead."""
    p = Place(r, 24).air(55, 210, .055, 4, .6)
    p.some(steps, 2, .1, .06, 1100, .6).some(chain, 4, .06, .02, 4500, .5).some(lambda r: struck(r, "bronze", 610, 1.2, .1), 2, .035, .015, 3000, .7)
    return p.some(creak, 5, .06, .02, 2000, .4).some(knock, 3, .06, .025, 1500, .6).some(drop, 4, .04, .015, 3500, .5).end(1.2, 2000)


def scriptorium_a(r):
    p = Place(r, 24).air(40, 230, .09, 5, .7)
    p.some(lambda r: wave(r, 7, .1, 45), 3, .1, .06, 420, 0, calm=1).some(quill, 5, .05, .018, 6500, .4)
    return p.some(page, 3, .05, .02, 6000, .4).some(lambda r: groan(r, 44, 2), 2, .05, .025, 600, .5).end(1.6, 2600)


def scriptorium_b(r):
    p = Place(r, 24).air(60, 320, .045, 4, .5)
    p.some(drop, 14, .09, .02, 4500, .6, calm=.1).some(gurgle, 7, .07, .02, 1800, .5).some(lambda r: water(r, 1.6, 30, 500, 1500, .15), 3, .05, .025, 3500, .5)
    return p.some(lambda r: rub(r, .9, 300, 1800, 2, .6), 3, .05, .02, 2500, .4).some(quill, 2, .025, .015, 5000, .7).end(2.2, 2400)


def scriptorium_c(r):
    p = Place(r, 24).air(120, 500, .02, 3, .4)
    p.some(quill, 22, .05, .007, 7000, .4, calm=.05).some(page, 6, .045, .015, 6500, .4)
    return p.some(whispering, 6, .035, .012, 5000, .7).some(lambda r: struck(r, "glass", 900, .25, .3), 3, .03, .015, 5500, .6).end(1.9, 2800)


def heart_beats(p, every, loud, f, high):
    """A heart: slow, and never quite even."""
    count = round(p.seconds / every)
    for i in range(count):
        x = loudest(filtered(beat_heart(p.r, f), 35, high, 1.2)) * loud * p.r.uniform(.8, 1.05)
        at = int((i + p.r.uniform(-.04, .04)) * p.n / count)
        for side in (0, 1):
            synth.add_round(p.out[side], x, at + 20 * side)
        synth.add_round(p.send, x, at, .3)
    return p


def whale_a(r):
    p = heart_beats(Place(r, 24).air(35, 150, .07, 4, .5), 2.4, .24, 44, 420)
    return p.some(gurgle, 4, .05, .02, 900, .6).some(lambda r: groan(r, 40, 2.4), 2, .05, .03, 500, .6).end(1.8, 1100)


def whale_b(r):
    p = heart_beats(Place(r, 24).air(45, 260, .06, 7, .7), 3, .08, 48, 250)
    wet = lambda r: rub(r, r.uniform(.5, 1.4), 180, 1300, 2, .8)
    return p.some(gurgle, 15, .16, .03, 1600, .4, calm=.1).some(wet, 7, .09, .03, 1600, .4).some(plop, 6, .09, .03, 1800, .5).some(drop, 4, .05, .02, 2500, .6).end(1.3, 1400)


def whale_c(r):
    p = heart_beats(Place(r, 24).air(40, 190, .035, 3, .4), 4, .07, 42, 220)
    tide = swell(r, p.n, 5, .88, 1.6)
    p.air(70, 480, .13, move=tide).air(350, 1200, .03, move=np.roll(tide, samples(1.2)))

    def song(r):
        n = samples(r.uniform(2.8, 4.5))
        f = r.uniform(120, 210) * line(r.uniform(.75, 1.5, 5), n)
        phase = 2 * np.pi * np.cumsum(f * rough_line(r, n, 12, .99, 1.01)) / SR
        return (np.sin(phase) + .45 * np.sin(2 * phase) + .2 * np.sin(3 * phase) + filtered(r.standard_normal(n), 150, 900) * .12) * envelope(n, .8, 1.5)
    return p.some(song, 3, .1, .04, 1200, 1, calm=1).end(3.5, 1300)


def ossuary_a(r):
    p = Place(r, 24)
    p.whistle(262, .02, 12, .25, move=p.wind(.07, 120, 1900, 6))
    return p.some(owl, 2, .045, .02, 2000, .9).some(flap, 2, .05, .02, 2500, .8).some(cricket, 2, .015, .007, 6000).some(lambda r: squeak(r, (300, 380), 1, .3), 1, .035, .03, 1800, .8).end(2.8, 2400)


def ossuary_b(r):
    p = Place(r, 24).air(70, 300, .045, 3, .4)
    p.some(bones, 8, .09, .02, 5500, .7).some(rockfall, 3, .045, .015, 4000, .7).some(lambda r: rub(r, 1.1, 400, 2600, 1, .9), 4, .04, .015, 3000, .7)
    return p.some(snap, 25, .03, .008, 5500, .2, pool=15).some(drop, 2, .03, .015, 3000, .8).end(2.2, 2600)


def ossuary_c(r):
    """The dance is over, or is about to begin."""
    p = Place(r, 24).air(100, 420, .035, 4, .6)
    rebec = lambda r: filtered(far_note(r, (146.8, 174.6, 220, 233.1), synth.viol, r.uniform(1.2, 2.6)), 180, 1700)
    p.some(rebec, 4, .04, .018, 1700, 1, calm=.8).some(crow, 2, .035, .015, 2500, .8)
    return p.some(lambda r: mix(*[(knock(r), i * r.uniform(.36, .42), 1) for i in range(3)]), 2, .06, .03, 1800, .8).some(bones, 3, .05, .02, 4500, .8).some(bell_far, 1, .03, .025, 900, 1).end(3.4, 2200)


def cathedral_a(r):
    p = Place(r, 24).air(60, 260, .04, 3, .4, echo=.4).air(700, 2400, .003, 5, .6)
    return p.some(snap, 26, .03, .008, 5500, .4, pool=20, calm=.1).some(stone_steps, 1, .04, .03, 2500, 1).some(knock, 2, .05, .02, 1200, 1).some(cloth, 2, .025, .012, 2500, .9).end(5, 2600)


def cathedral_b(r):
    """The wind goes in through a broken window and plays the pipes."""
    p = Place(r, 24)
    gust = p.wind(.06, 110, 2600, 6)
    for f, loud in ((130.8, .04), (196.4, .03), (261.9, .016), (311.6, .012)):
        p.whistle(f, loud, 3, .015, move=np.roll(gust, int(r.random() * samples(4))), power=2.5)
    return p.some(lambda r: grains(r, .4, 5, lambda r: struck(r, "glass", r.uniform(1300, 2300), .12, .3)), 3, .035, .012, 6000, .9).end(4.5, 2400)


def cathedral_c(r):
    p = Place(r, 24).air(45, 220, .055, 4, .6)
    prayer = lambda r: talk(r, r.uniform(92, 112), int(r.integers(10, 20)), False, .9)
    p.some(prayer, 9, .05, .015, 1600, 1, .5, calm=.2).some(lambda r: chant(r, (98, 110, 130.8), 4), 2, .035, .02, 1400, 1)
    return p.some(tiny_bell, 1, .025, .02, 4000, 1).some(lambda r: wave(r, 7, .1, 45), 2, .05, .03, 350, 0).end(5, 2000)


def clocks(p, sound, count, loud, high, pan, uneven=.0):
    """A clock of its own: count beats a loop, tick and tock."""
    made = [loudest(filtered(sound(p.r), 60, high, 1.2)) for _ in range(6)]
    offset, move = p.r.random(), swell(p.r, p.n, 3, .5)
    for i in range(count):
        at = int((i + offset + p.r.normal(0, uneven)) * p.n / count) % p.n
        x = made[2 * int(p.r.integers(3)) + i % 2] * loud * move[at] * (1 if i % 2 else .75)
        synth.add_round(p.out[0], x, at, np.cos((pan + 1) * np.pi / 4))
        synth.add_round(p.out[1], x, at, np.sin((pan + 1) * np.pi / 4))
        synth.add_round(p.send, x, at, .3)
    return p


def clockwork_a(r):
    p = Place(r, 24).air(70, 260, .02, 3, .3)
    for count, sound, loud, high, pan in ((24, synth.tock, .09, 4000, -.1), (47, synth.tick, .06, 7000, .4), (62, synth.tock, .025, 4000, -.7), (83, synth.tick, .02, 6500, .8),
                                          (101, synth.tick, .013, 5000, -.4), (37, synth.tock, .03, 2500, .6), (71, synth.tick, .012, 4000, .1)):
        clocks(p, sound, count, loud, high, pan, .02)
    return p.some(ratchet, 2, .03, .015, 5000).some(lambda r: struck(r, "bronze", 780, 1, .2), 1, .025, .02, 3500).end(1.6, 2800)


def clockwork_b(r):
    p = Place(r, 24).air(40, 200, .08, 11, .5).air(300, 1200, .012, 17, .7)
    clocks(p, gear, 13, .2, 2600, -.2, .03)
    clocks(p, lambda r: mix(struck(r, "iron", r.uniform(310, 340), .3, .4), thump(r, 90, .2, .5)), 31, .05, 2200, .5, .02)
    return p.some(chain, 5, .06, .02, 4500, .5).some(lambda r: groan(r, 55, 2.2), 3, .07, .03, 1000, .5).end(2, 1800)


def clockwork_c(r):
    """Almost everything has stopped."""
    p = Place(r, 24).air(55, 230, .045, 3, .4)
    clocks(p, synth.tock, 15, .05, 3000, .3, .05)
    return p.some(spring, 2, .06, .025, 3500, .8).some(ratchet, 3, .055, .02, 5000, .8).some(chain, 3, .045, .015, 4500, .8).some(gear, 1, .09, .07, 1500, .9).end(3.6, 2600)


# --- things with a place of their own -----------------------------------------------------

def fire_a(r):
    p = Place(r, 12)
    flames(p, .13, 85)
    return p.some(snap, 150, .16, .02, 8000, 0, .5, pool=60, calm=.03).some(pop, 6, .2, .06, 7000, 0, .4).end(0)


def fire_b(r):
    p = Place(r, 12)
    flames(p, .03, 50, 80, 350)
    p.some(snap, 45, .07, .012, 7000, 0, .4, pool=30, calm=.05)
    return p.some(lambda r: bubble(r, r.uniform(180, 420), r.uniform(.05, .11)), 95, .08, .02, 2000, .1, .25, pool=40, calm=.1).some(lambda r: struck(r, "iron", 480, .15, .1), 2, .04, .02, 3000, .1).end(.3, 2000)


def fire_c(r):
    p = Place(r, 12)
    flames(p, .06, 60)
    return p.some(sap, 7, .08, .025, 7000, 0, .4).some(snap, 60, .1, .02, 7500, 0, .5, pool=30, calm=.03).some(pop, 2, .15, .08, 6000, 0, .3).some(lambda r: squeak(r, (1300, 1900), .5, .3, .2), 2, .02, .01, 5000, 0).end(0)


def bellows(r):
    """It opens and creaks, and blows on the coals."""
    n = samples(1.5)
    blow = filtered(r.standard_normal(n), 150, 1700, 1.2) * envelope(n, .35, .8) + filtered(r.standard_normal(n), 60, 260) * envelope(n, .5, .8)
    draw = filtered(r.standard_normal(samples(.8)), 500, 2600) * envelope(samples(.8), .3, .4)
    return mix(draw * .3, (creak(r)[:samples(.7)], .05, .3), (knock(r), .82, .4), (blow, .9, 1))


def forge_a(r):
    p = Place(r, 12)
    flames(p, .04, 70)
    return p.some(bellows, 3, .2, .15, 5000, .2, .3, calm=6).some(snap, 60, .07, .012, 7000, 0, .4, pool=30, calm=.03).end(.5, 2200)


def forge_b(r):
    p = Place(r, 12)
    flames(p, .06, 80)
    quench = lambda r: mix(hiss(r, 1.8, 1500, 6500), water(r, 1.2, 24, 300, 900, .3) * .5)
    return p.some(anvil, 2, .14, .08, 6500, .3, .4, calm=1).some(quench, 1, .12, .1, 6500, .2, .4).some(bellows, 1, .1, .08, 3500, .2, .3).some(snap, 40, .06, .015, 7000, 0, pool=25).end(.6, 2500)


def forge_c(r):
    p = Place(r, 12).air(45, 260, .15, 30, .35, 1).air(260, 1100, .05, 45, .5, 1)
    return p.some(chain, 2, .07, .04, 4500, .3).some(lambda r: thump(r, 55, .4, .5), 3, .12, .06, 900, .4).some(snap, 50, .05, .015, 6000, 0, pool=25).end(.9, 1500)


def drops_of_water(p, count, low, high, near, far=.01, long=(.02, .08), side=.4):
    note = lambda r: bubble(r, np.exp(r.uniform(np.log(low), np.log(high))), r.uniform(*long))
    return p.some(note, count, near, far, 8000, .15, side, pool=90, calm=.02)


def fountain_a(r):
    p = Place(r, 12).air(600, 4500, .03, 12, .3, 1).air(200, 600, .02, 9, .4, 1)
    return drops_of_water(p, 420, 380, 1300, .1).some(plop, 6, .07, .03, 3000, .2, .3).end(.5, 2800)


def fountain_b(r):
    p = Place(r, 12).air(1800, 7000, .025, 15, .3, 1).air(400, 1700, .016, 12, .3, 1)
    return drops_of_water(p, 620, 900, 2800, .07, .008, (.012, .04), .8).end(.7, 3500)


def fountain_c(r):
    p = Place(r, 12).air(250, 1100, .012, 9, .5)
    spit = lambda r: water(r, r.uniform(.3, .9), 16, 260, 900, .25)
    return drops_of_water(p, 90, 300, 900, .07).some(spit, 9, .13, .05, 3500, .2, .25, calm=.2).some(gurgle, 5, .1, .04, 1200, .3, .3).end(.5, 2000)


def river_a(r):
    p = Place(r, 12).air(70, 420, .1, 14, .35, 1).air(400, 1500, .035, 22, .4, 1)
    return drops_of_water(p, 150, 200, 600, .07, .012, (.05, .13), .9).some(gurgle, 5, .08, .03, 1200, 0).end(0)


def river_b(r):
    p = Place(r, 12).air(700, 3800, .034, 17, .4, 1).air(160, 700, .025, 13, .4, 1)
    drops_of_water(p, 520, 420, 1700, .09, .01, (.03, .09), .9)
    return p.some(gurgle, 9, .08, .02, 2200, 0).some(lambda r: struck(r, "stone", r.uniform(500, 800), .05, .3), 2, .04, .02, 2500, 0).end(0)


def river_c(r):
    p = Place(r, 12).air(120, 900, .1, 25, .5, .8).air(900, 6500, .09, 35, .5, .8)
    return drops_of_water(p, 260, 300, 1200, .12, .03, (.03, .08), .9).some(slap, 5, .17, .08, 6000, 0).end(0)


def fall_a(r):
    p = Place(r, 12).air(40, 260, .17, 14, .3, 1).air(260, 2200, .09, 24, .25, .8).air(2200, 7000, .025, 20, .3, 1)
    return p.some(slap, 5, .14, .07, 1500, .2).end(1.2, 1500)


def fall_b(r):
    p = Place(r, 12).air(1500, 7500, .055, 18, .3, .8).air(400, 1500, .02, 14, .4)
    p.some(splash, 320, .11, .02, 7500, 0, .7, pool=60, calm=.03)
    return drops_of_water(p, 220, 700, 2200, .08, .015, (.015, .05), .7).end(.4)


def fall_c(r):
    p = Place(r, 12).air(70, 700, .12, 12, .3, .9, echo=.35).air(700, 1600, .02, 16, .4, echo=.35)
    return p.some(drop, 9, .11, .03, 4000, .9).some(plop, 3, .09, .04, 2500, .8).end(2.4, 1500)


def torch_a(r):
    p = Place(r, 8)
    flames(p, .08, 65, 110, 600)
    return p.some(snap, 28, .07, .015, 7000, 0, .2, pool=20, calm=.05).end(0)


def torch_b(r):
    p = Place(r, 8)
    gust = swell(r, p.n, 9, .9, 1.8)
    p.air(90, 480, .16, move=gust * swell(r, p.n, 100, .8)).air(500, 2600, .05, move=gust ** 2 * swell(r, p.n, 110, .8))
    return p.some(lambda r: rub(r, .35, 120, 900, 3, .1), 5, .15, .07, 1800, 0, .3).end(0)


def torch_c(r):
    p = Place(r, 8)
    flames(p, .025, 45, 150, 700)
    return p.some(snap, 110, .1, .012, 8000, 0, .2, pool=40, calm=.02).some(sap, 6, .07, .025, 7000, 0, .2).end(0)


VERSIONS = {
    "field_day": {"A": ("Trigal con brisa", field_a), "B": ("Prado, abejas y esquilas", field_b), "C": ("Loma vacía y cuervos", field_c)},
    "forest_day": {"A": ("Robles con brisa", forest_a), "B": ("Húmedo y cerrado", forest_b), "C": ("Algo te observa", forest_c)},
    "night": {"A": ("Verano, grillos", night_a), "B": ("Viento frío y búho", night_b), "C": ("Callada, algo pasa", night_c)},
    "sea": {"A": ("Playa de olas largas", sea_a), "B": ("Rocas y resaca", sea_b), "C": ("Cala mansa de guijarros", sea_c)},
    "marsh": {"A": ("Coro de ranas", marsh_a), "B": ("Fango que burbujea, moscas", marsh_b), "C": ("Juncos y ave escondida", marsh_c)},
    "desert": {"A": ("Arena que corre", desert_a), "B": ("Dunas que cantan", desert_b), "C": ("Calor quieto, piedras", desert_c)},
    "wind": {"A": ("Brezo y viento medio", wind_a), "B": ("Calma y rachas fuertes", wind_b), "C": ("Entre ruinas huecas", wind_c)},
    "wind_cold": {"A": ("Cumbre que silba", cold_a), "B": ("Ventisca con nieve dura", cold_b), "C": ("Glaciar que cruje", cold_c)},
    "rift": {"A": ("Respira despacio", rift_a), "B": ("Tela que se rasga", rift_b), "C": ("Coro del otro lado", rift_c)},
    "rain": {"A": ("Sobre hojas y tierra", rain_a), "B": ("Tejado y canalón", rain_b), "C": ("Llovizna en charcos", rain_c)},
    "storm": {"A": ("Aguacero y truenos lejanos", storm_a), "B": ("Lluvia a rachas", storm_b), "C": ("Granizo sobre madera", storm_c)},
    "city": {"A": ("Plaza llena de gente", city_a), "B": ("Barrio de oficios", city_b), "C": ("Calles casi vacías", city_c)},
    "city_veil": {"A": ("Tambores y hogueras", city_veil_a), "B": ("Mercado goblin", city_veil_b), "C": ("Canto grave de orcos", city_veil_c)},
    "tavern": {"A": ("Llena a reventar", tavern_a), "B": ("Tranquila, junto al hogar", tavern_b), "C": ("Dados y cocina", tavern_c)},
    "cave": {"A": ("Goteo y mucho eco", cave_a), "B": ("Mina con picos lejanos", cave_b), "C": ("Río oculto y murciélagos", cave_c)},
    "ship": {"A": ("Casco que gime", ship_a), "B": ("Temporal en cubierta", ship_b), "C": ("Pasos sin tripulación", ship_c)},
    "scriptorium": {"A": ("Mar tras los muros", scriptorium_a), "B": ("Goteras y papel mojado", scriptorium_b), "C": ("Muchas plumas, susurros", scriptorium_c)},
    "whale": {"A": ("Corazón enorme", whale_a), "B": ("Tripas y jugos", whale_b), "C": ("Respira y canta", whale_c)},
    "ossuary": {"A": ("Iglesia sin techo, búho", ossuary_a), "B": ("Huesos que se asientan", ossuary_b), "C": ("Rabel perdido y cuervos", ossuary_c)},
    "clockwork": {"A": ("Mil relojes pequeños", clockwork_a), "B": ("Engranajes gigantes", clockwork_b), "C": ("Casi parado", clockwork_c)},
    "cathedral": {"A": ("Vacía, solo velas", cathedral_a), "B": ("Viento en el órgano", cathedral_b), "C": ("Rezos lejanos y mar", cathedral_c)},
    "veil_heart": {"A": ("Mañana y su reverso", veil_heart_a), "B": ("Late y tira", veil_heart_b), "C": ("Cristal suspendido", veil_heart_c)},
    "ghost_world": {"A": ("Mundo bajo el agua", ghost_a), "B": ("Viento y voces al revés", ghost_b), "C": ("Casi nada, tu corazón", ghost_c)},
    "fire": {"A": ("Hoguera grande", fire_a), "B": ("Brasas y olla", fire_b), "C": ("Leña verde que silba", fire_c)},
    "forge": {"A": ("Fuelle y brasas", forge_a), "B": ("Yunque y temple", forge_b), "C": ("Horno que ruge", forge_c)},
    "water": {"A": ("Chorro en pila de piedra", fountain_a), "B": ("Hilos finos", fountain_b), "C": ("Caño viejo a borbotones", fountain_c)},
    "veil": {"A": ("Nota que te llama", veil_a), "B": ("Susurros", veil_b), "C": ("Tela tensa que chispea", veil_c)},
    "river": {"A": ("Ancho y hondo", river_a), "B": ("Arroyo entre piedras", river_b), "C": ("Rápidos", river_c)},
    "waterfall": {"A": ("Enorme y grave", fall_a), "B": ("Fina sobre roca", fall_b), "C": ("Desde detrás, en cueva", fall_c)},
    "torch": {"A": ("Llama viva", torch_a), "B": ("Con viento", torch_b), "C": ("Resina que chisporrotea", torch_c)},
}
