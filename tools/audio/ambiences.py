"""The background of each place: loops that never seem to start again.

Each function returns 2 × samples (stereo). The noise is made in the
frequency domain and everything that sounds now and then is added going round
the loop, so the end always joins the start.
"""
import numpy as np

import synth
from synth import SR, add_round, decay, envelope, filtered, noise, rng, samples, slow_wave, times

LOOP = 32.0  # seconds


def _air(name, layers, seconds=LOOP):
    """Layers of noise: (low, high, level, whole turns of its swell, depth, slope)."""
    n = synth.round_size(samples(seconds))
    out = np.zeros((2, n))
    for i, (low, high, level, cycles, depth, slope) in enumerate(layers):
        random = rng("%s%d" % (name, i))
        shared = noise(n, random, low, high, slope)
        swell = slow_wave(n, random, cycles, depth)
        for side in (0, 1):
            own = noise(n, random, low, high, slope)
            # The swell reaches one ear a little before the other.
            out[side] += level * (0.7 * shared + 0.7 * own) * np.roll(swell, side * samples(0.35))
    return out


def _scatter(out, name, sound, count, low=0.4, high=1.0, room=0.25):
    """Puts a sound here and there: sound(random) gives a new one each time."""
    n = out.shape[1]
    random = rng(name + "scatter")
    send = np.zeros(n)
    for i in range(count):
        x = sound(random)
        start = int((i + random.random() * 0.85) / count * n)
        pan = random.uniform(-0.85, 0.85)
        level = random.uniform(low, high)
        add_round(out[0], x, start, level * np.cos((pan + 1) * np.pi / 4))
        add_round(out[1], x, start, level * np.sin((pan + 1) * np.pi / 4))
        add_round(send, x, start, level)
    if room > 0:
        out += room * synth.reverb(send, 1.6, 3500)


def _sweep(from_hz, to_hz, seconds, level=1.0, harmonics=(1.0,)):
    n = samples(seconds)
    f = np.geomspace(from_hz, to_hz, n)
    phase = 2 * np.pi * np.cumsum(f) / SR
    return level * sum(h * np.sin((k + 1) * phase) for k, h in enumerate(harmonics)) * envelope(n, seconds * 0.2, seconds * 0.4)


def bird(random):
    """One of four songs."""
    kind = int(random.integers(4))
    base = random.uniform(2300, 4200)
    gap = np.zeros(samples(random.uniform(0.04, 0.09)))
    parts = []
    if kind == 0:  # two notes, going down
        parts = [_sweep(base * 1.15, base * 1.1, 0.16), gap, _sweep(base * 0.92, base * 0.86, 0.24)]
    elif kind == 1:  # trill
        for _ in range(int(random.integers(5, 11))):
            parts += [_sweep(base, base * 1.22, 0.035), np.zeros(samples(0.028))]
    elif kind == 2:  # whistle that goes up and stays
        parts = [_sweep(base * 0.8, base * 1.1, 0.12), _sweep(base * 1.1, base * 1.08, 0.2), gap, _sweep(base * 1.25, base * 1.0, 0.1)]
    else:  # chatter
        for _ in range(int(random.integers(3, 6))):
            f = base * random.uniform(0.8, 1.3)
            parts += [_sweep(f * 1.3, f, 0.05), np.zeros(samples(random.uniform(0.03, 0.08)))]
    return np.concatenate(parts) * 0.13


def gull(random):
    base = random.uniform(1000, 1350)
    parts = []
    for i in range(int(random.integers(2, 5))):
        parts += [_sweep(base * 1.25, base * 0.85, 0.28 - 0.03 * i, 1.0, (1.0, 0.5, 0.3, 0.12)), np.zeros(samples(0.09))]
    return np.concatenate(parts) * 0.07


def cricket(random):
    f = random.uniform(4100, 5000)
    pulse = np.sin(2 * np.pi * f * times(0.016)) * envelope(samples(0.016), 0.004, 0.008)
    gap = np.zeros(samples(0.022))
    chirp = np.concatenate([pulse, gap] * 3 + [np.zeros(samples(0.16))])
    return np.tile(chirp, int(random.integers(3, 9))) * 0.06


def owl(random):
    f = random.uniform(330, 400)
    hoot = lambda s: _sweep(f * 1.03, f * 0.97, s, 1.0, (1.0, 0.12))
    return np.concatenate([hoot(0.28), np.zeros(samples(0.35)), hoot(0.12), np.zeros(samples(0.07)), hoot(0.13), np.zeros(samples(0.05)), hoot(0.5)]) * 0.16


def frog(random):
    f = random.uniform(95, 180)
    n = samples(random.uniform(0.16, 0.3))
    t = np.arange(n) / SR
    croak = np.maximum(0, np.sin(2 * np.pi * f * 0.28 * t)) ** 3 * np.sign(np.sin(2 * np.pi * f * 4.2 * t))
    one = filtered(croak, 280, 1300) * envelope(n, 0.02, 0.06)
    return np.concatenate([one, np.zeros(samples(0.1)), one] if random.random() < 0.6 else [one]) * 0.3


def drop(random):
    f = random.uniform(700, 1700)
    n = samples(0.13)
    t = np.arange(n) / SR
    return np.sin(2 * np.pi * np.cumsum(f * (1 + 0.7 * t / 0.13)) / SR) * decay(n, 0.1) * envelope(n, 0.002, 0.02) * 0.3


def creak(random):
    """Wood that gives: a rubbing whose pitch wanders."""
    seconds = random.uniform(0.5, 1.3)
    n = samples(seconds)
    f = np.interp(np.arange(n), np.linspace(0, n, 6), random.uniform(26, 70, 6))
    saw = (np.cumsum(f) / SR) % 1.0
    x = np.where(saw < 0.09, 1.0, 0.0) - 0.09
    x = filtered(x, 300, 1900) + 0.6 * filtered(x, 700, 900, 4)
    return x * envelope(n, seconds * 0.3, seconds * 0.4) * 0.5


def murmur(random):
    """Someone speaking far away: the vowels of nobody's language."""
    out = []
    pitch = random.uniform(95, 210)
    for _ in range(int(random.integers(3, 8))):
        n = samples(random.uniform(0.1, 0.24))
        f0 = pitch * random.uniform(0.9, 1.18)
        t = np.arange(n) / SR
        first, second = random.uniform(330, 750), random.uniform(900, 1900)
        x = np.zeros(n)
        for k in range(1, 18):
            hz = k * f0
            loud = np.exp(-0.5 * ((hz - first) / 110) ** 2) + 0.45 * np.exp(-0.5 * ((hz - second) / 160) ** 2)
            x += loud * np.sin(2 * np.pi * hz * t)
        out += [x * envelope(n, 0.03, 0.05), np.zeros(samples(random.uniform(0.02, 0.09)))]
    return np.concatenate(out) * 0.055


def hammer(random):
    n = samples(0.6)
    t = np.arange(n) / SR
    x = sum(a * np.sin(2 * np.pi * f * t) * decay(n, d) for f, a, d in ((1870, 1, .35), (2960, .6, .22), (4310, .4, .15), (610, .5, .1)))
    one = x * envelope(n, 0.001, 0.1) * 0.05
    out = np.zeros(samples(2.4))
    for i in range(int(random.integers(2, 5))):
        synth.add_at(out, one, samples(i * 0.55), random.uniform(0.7, 1.0))
    return out


def rumble(random):
    n = samples(3.2)
    return noise(n, random, 25, 110, 2) * envelope(n, 0.4, 2.2) * 0.35


# --- the places --------------------------------------------------------------

def wind():
    return _air("wind", [(120, 520, .5, (1, 3, 5), .75, 1.5), (500, 1500, .16, (2, 5, 7), .9, 1.5), (2500, 6000, .025, (3, 4), .8, 1)])


def wind_cold():
    """High in the mountains: it whistles."""
    out = _air("cold", [(150, 600, .45, (1, 2, 5), .8, 1.5), (780, 960, .17, (2, 3, 7), .97, 4), (1250, 1480, .09, (3, 5), .97, 4), (3000, 9000, .03, (2, 7), .9, 1)])
    return out


def sea():
    """Waves that come one after another, each with its own size."""
    out = _air("sea", [(60, 420, .32, (1, 3), .4, 1), (400, 1800, .05, (2, 3), .5, 1)])
    n = out.shape[1]
    random = rng("waves")
    for i in range(5):
        size = samples(7.5)
        x = np.arange(size) / size
        shape = np.where(x < 0.42, (x / 0.42) ** 2.2, np.exp(-(x - 0.42) * 6.5)) * np.clip((1 - x) / 0.1, 0, 1)
        start = int((i + random.uniform(-0.12, 0.12)) / 5 * n)
        for side in (0, 1):
            low = noise(size, random, 90, 900, 1) * shape * 0.36
            foam = noise(size, random, 1500, 7000, 1) * np.roll(shape, samples(0.35)) * shape * 0.13
            add_round(out[side], low + foam, start + samples(0.25) * side, random.uniform(0.7, 1.0))
    _scatter(out, "gulls", gull, 4, 0.25, 0.7)
    return out


def forest_day():
    out = _air("leaves", [(200, 900, .13, (1, 3, 4), .7, 1), (1800, 6500, .05, (2, 3, 5), .8, 1)])
    _scatter(out, "birds", bird, 26, 0.2, 1.0, 0.45)
    return out


def field_day():
    """Open land: more air and fewer birds."""
    out = _air("field", [(150, 700, .2, (1, 3, 4), .7, 1), (2500, 7000, .03, (2, 5), .8, 1)])
    _scatter(out, "larks", bird, 10, 0.2, 0.7, 0.3)
    return out


def night():
    out = _air("nightair", [(120, 500, .13, (1, 2), .5, 1), (4000, 8000, .008, (1, 3), .5, 1)])
    _scatter(out, "crickets", cricket, 22, 0.25, 0.9, 0.12)
    _scatter(out, "owls", owl, 2, 0.4, 0.7, 0.6)
    return out


def marsh():
    out = _air("marsh", [(100, 500, .13, (1, 2), .5, 1), (1500, 5000, .012, (1, 3), .6, 1)])
    _scatter(out, "frogs", frog, 24, 0.2, 1.0, 0.3)
    _scatter(out, "bubbles", drop, 12, 0.15, 0.5, 0.3)
    _scatter(out, "flies", cricket, 7, 0.1, 0.4, 0.1)
    return out


def desert():
    out = _air("dunes", [(250, 900, .3, (1, 2, 5), .85, 1.5), (3500, 9000, .07, (2, 3, 5), .9, 1), (560, 640, .05, (2, 5), .97, 4)])
    return out


def rift():
    """The torn Veil: a low note that beats against itself and things that breathe."""
    out = _air("rift", [(40, 160, .4, (1, 2), .5, 1.5), (500, 1100, .05, (1, 3), .9, 2)])
    n = out.shape[1]
    t = np.arange(n) / n
    seconds = n / SR
    for i, f in enumerate((55.0, 58.3, 82.5, 116.7)):
        whole = round(f * seconds)  # whole turns in the loop
        for side in (0, 1):
            out[side] += 0.13 / (1 + i * 0.5) * np.sin(2 * np.pi * (whole + side) * t) * (0.6 + 0.4 * np.sin(2 * np.pi * ((i + 1) * t + side * 0.2)))

    def breath(random):
        m = samples(2.6)
        return noise(m, random, 600, 1700, 1.5) * envelope(m, 1.9, 0.6) * 0.09
    _scatter(out, "breath", breath, 5, 0.4, 1.0, 1.2)
    return out


def rain():
    out = _air("rain", [(700, 9000, .17, (1, 3), .2, .8), (150, 600, .07, (2,), .3, 1)], 24)

    def splash(random):
        m = samples(0.03)
        return filtered(random.standard_normal(m) * decay(m, 0.02), random.uniform(900, 2500), 9000) * 0.5
    _scatter(out, "drops", splash, 420, 0.1, 0.7, 0)
    return out


def storm():
    out = _air("storm", [(300, 8000, .33, (1, 2, 5), .35, .7), (90, 420, .33, (2, 3), .7, 1.2)], 24)
    _scatter(out, "far thunder", rumble, 2, 0.4, 0.8, 0.5)
    return out


def cave():
    out = _air("cave", [(45, 190, .3, (1, 2), .4, 1.5), (300, 700, .02, (1, 3), .8, 1)])
    _scatter(out, "drips", drop, 15, 0.15, 0.8, 1.4)
    return out


def city():
    out = _air("city", [(150, 900, .07, (1, 3), .3, 1)])
    _scatter(out, "people", murmur, 46, 0.2, 1.0, 0.5)
    _scatter(out, "smith", hammer, 4, 0.25, 0.6, 0.6)
    _scatter(out, "sparrows", bird, 7, 0.1, 0.35, 0.3)
    return out


def tavern():
    out = _air("tavern", [(150, 700, .05, (1, 2), .3, 1)], 24)
    _scatter(out, "talk", murmur, 80, 0.3, 1.2, 0.3)

    def cup(random):
        m = samples(0.12)
        t = np.arange(m) / SR
        f = random.uniform(1500, 2600)
        return (np.sin(2 * np.pi * f * t) + 0.5 * np.sin(2 * np.pi * f * 2.3 * t)) * decay(m, 0.09) * envelope(m, 0.001, 0.02) * 0.07
    _scatter(out, "cups", cup, 9, 0.3, 1.0, 0.3)
    return out


def ship():
    out = _air("hull", [(50, 260, .3, (3, 4), .55, 1.5), (600, 2200, .035, (3,), .85, 1)])
    _scatter(out, "timbers", creak, 13, 0.3, 1.0, 0.5)
    return out


def whale():
    """Inside the whale: its heart, slow, and what moves around."""
    out = _air("gut", [(35, 130, .3, (2, 3), .5, 1.5), (250, 600, .03, (2, 5), .9, 1)], 27.2)
    n = out.shape[1]
    beats = 16
    m = samples(0.55)
    t = np.arange(m) / SR
    thump = np.sin(2 * np.pi * np.cumsum(46 * (1 + 0.7 * np.exp(-t / 0.05))) / SR) * decay(m, 0.5) * envelope(m, 0.012, 0.1)
    for i in range(beats):
        at = int(i * n / beats)
        for side in (0, 1):
            add_round(out[side], thump, at, 0.95)
            add_round(out[side], thump, at + samples(0.33), 0.6)
    _scatter(out, "gurgle", frog, 7, 0.1, 0.35, 1.0)

    def song(random):
        f = random.uniform(110, 170)
        return _sweep(f, f * random.uniform(1.3, 1.8), 2.8, 0.13, (1.0, 0.3, 0.12))
    _scatter(out, "song", song, 2, 0.6, 1.0, 1.5)
    return out


def clockwork():
    """A thousand clocks, a few of them in step."""
    out = _air("gears", [(60, 240, .12, (1, 2), .3, 1.5), (1800, 3500, .008, (4,), .7, 1)], 30)
    n = out.shape[1]
    random = rng("clocks")
    for per_loop, sound, level, pan in ((30, synth.tock, .9, -.1), (60, synth.tick, .45, .3), (96, synth.tick, .16, -.7), (75, synth.tock, .16, .75)):
        for i in range(per_loop):
            x = sound(random)
            at = int((i + (0.35 if per_loop > 60 else 0)) * n / per_loop)
            add_round(out[0], x, at, level * np.cos((pan + 1) * np.pi / 4))
            add_round(out[1], x, at, level * np.sin((pan + 1) * np.pi / 4))
    _scatter(out, "chain", creak, 5, 0.1, 0.35, 0.5)
    out += 0.4 * synth.reverb(out.mean(axis=0), 1.8, 3000)
    return out


# --- things with a place of their own (mono) ---------------------------------

def fire():
    n = synth.round_size(samples(8))
    random = rng("fire")
    x = noise(n, random, 60, 420, 1) * 0.22 * slow_wave(n, random, (5, 11, 17), 0.6)
    for _ in range(95):
        m = samples(random.uniform(0.004, 0.02))
        snap = filtered(random.standard_normal(m) * decay(m, 0.012), 900, 8000)
        add_round(x, snap, int(random.random() * n), random.uniform(0.1, 1.0) ** 2 * 0.9)
    return np.stack([x])


def forge():
    x = fire()[0] * 0.7
    random = rng("forge")
    for i in range(2):
        add_round(x, hammer(random), int((0.1 + i * 0.5) * len(x)), 2.4)
    return np.stack([x])


def water():
    n = synth.round_size(samples(8))
    random = rng("water")
    x = noise(n, random, 400, 4500, 1) * 0.12 * slow_wave(n, random, (3, 7), 0.3)
    for _ in range(150):
        add_round(x, drop(random), int(random.random() * n), random.uniform(0.1, 0.5))
    return np.stack([x])


def veil():
    """A rift seen from up close."""
    n = synth.round_size(samples(10))
    random = rng("veil")
    t = np.arange(n) / n
    seconds = n / SR
    x = sum(0.2 / (i + 1) * np.sin(2 * np.pi * round(f * seconds) * t) * (0.6 + 0.4 * np.sin(2 * np.pi * (i + 2) * t)) for i, f in enumerate((98, 104, 147, 311)))
    return np.stack([x + noise(n, random, 700, 2600, 1.5) * 0.06 * slow_wave(n, random, (2, 5), 0.9)])


AMBIENCES = {f.__name__: f for f in (wind, wind_cold, sea, forest_day, field_day, night, marsh, desert, rift, rain, storm,
                                     cave, city, tavern, ship, whale, clockwork)}
PLACES = {f.__name__: f for f in (fire, forge, water, veil)}
