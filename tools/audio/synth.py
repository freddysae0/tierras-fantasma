"""Instruments and tools of the sound synthesizer. Only numpy.

Everything is an array of floats at SR samples per second. Nothing here knows
about music (see score.py) or about files (see build.py). The same seed always
gives the same sound.
"""
import functools
import math

import numpy as np

SR = 44100


def rng(seed):
    """A random generator that only depends on the text given."""
    value = 2166136261
    for byte in str(seed).encode("utf-8"):
        value = ((value ^ byte) * 16777619) & 0xFFFFFFFF
    return np.random.Generator(np.random.PCG64(value))


def samples(seconds):
    return int(round(seconds * SR))


def times(seconds):
    return np.arange(samples(seconds)) / SR


def midi_hz(note):
    return 440.0 * 2.0 ** ((note - 69) / 12.0)


def envelope(n, attack, release, hold=1.0):
    """Goes up, stays and goes down, without corners that click."""
    e = np.full(n, hold)
    a = min(n, max(1, samples(attack)))
    r = min(n, max(1, samples(release)))
    e[:a] *= 0.5 - 0.5 * np.cos(np.pi * np.arange(a) / a)
    e[n - r:] *= 0.5 + 0.5 * np.cos(np.pi * (np.arange(r) + 1) / r)
    return e


def decay(n, seconds):
    """Falls 60 dB in that time."""
    return np.exp(-6.91 * np.arange(n) / SR / seconds)


# --- noise and filters -------------------------------------------------------

def spectrum_filter(x, gain):
    """Filters with a gain for each frequency, as if x went round in a circle:
    what was a loop is still one."""
    f = np.fft.rfftfreq(len(x), 1.0 / SR)
    return np.fft.irfft(np.fft.rfft(x) * gain(f), len(x))


def band(low, high, slope=2.0):
    """Lets through from low to high, falling 6 dB per octave for each unit of slope."""
    def gain(f):
        f = np.maximum(f, 1.0)
        return 1.0 / np.sqrt((1.0 + (low / f) ** (2 * slope)) * (1.0 + (f / high) ** (2 * slope)))
    return gain


def peak(center, width, boost):
    """A resonance: boost times louder around center."""
    return lambda f: 1.0 + (boost - 1.0) * np.exp(-0.5 * ((f - center) / width) ** 2)


def noise(n, random, low=20.0, high=16000.0, slope=2.0):
    """Coloured noise with a level of 1 (it also loops)."""
    x = spectrum_filter(random.standard_normal(n), band(low, high, slope))
    return x / (np.sqrt(np.mean(x ** 2)) + 1e-12)


def round_size(n):
    """The next length made of 2, 3 and 5: the FFT takes far less with them."""
    best = 1 << max(0, n - 1).bit_length()
    five = 1
    while five < best:
        three = five
        while three < best:
            left = -(-n // three)
            best = min(best, three << max(0, left - 1).bit_length())
            three *= 3
        five *= 5
    return best


def padded(x, extra):
    """x followed by silence, up to a length that the FFT likes."""
    return np.concatenate([x, np.zeros(round_size(len(x) + extra) - len(x))])


def filtered(x, low, high, slope=2.0):
    """As band(), for a single sound: it does not go round."""
    return spectrum_filter(padded(x, samples(0.1)), band(low, high, slope))[:len(x)]


def slow_wave(n, random, cycles, depth=1.0):
    """A wave between 1 - depth and 1 made of whole turns: it loops."""
    t = np.arange(n) / n
    x = sum(np.sin(2 * np.pi * (c * t + random.random())) for c in cycles) / len(cycles)
    return 1.0 - depth * (0.5 + 0.5 * x)


# --- instruments: f(frequency, seconds, random) ------------------------------

def _string(f, seconds, random, brightness, pick, ring):
    """Karplus-Strong: a burst of noise goes round a delay as long as the
    period, losing its high notes at each turn, like a plucked string."""
    period = SR / f
    whole = int(period - 0.5)
    exact = SR / (whole + 0.5)
    n = int(samples(seconds) * f / exact) + 4
    burst = random.uniform(-1, 1, whole + 1)
    # A softer plectrum has fewer high notes; where it plucks silences some.
    for _ in range(int(round((1.0 - brightness) * 6))):
        burst = 0.5 * (burst + np.roll(burst, 1))
    burst = burst - np.roll(burst, max(1, int((whole + 1) * pick)))
    burst -= burst.mean()
    burst /= np.abs(burst).max() + 1e-9
    loss = 10 ** (-3.0 / (ring * f))
    y = np.zeros(n + whole + 1)
    y[:whole + 1] = burst
    pos = whole + 1
    while pos < len(y):
        end = min(pos + whole, len(y))
        size = end - pos
        a = y[pos - whole:pos - whole + size]
        b = y[pos - whole - 1:pos - whole - 1 + size]
        y[pos:end] = loss * 0.5 * (a + b)
        pos = end
    # The delay only fits a whole number of samples: bring it to the exact note.
    out = np.interp(np.arange(samples(seconds)) * f / exact, np.arange(len(y)), y)
    out *= envelope(len(out), 0.001, min(0.06, seconds / 3))
    return out


def _body(x, resonances):
    """The wooden box of the instrument."""
    def gain(f):
        g = band(70, 7500, 1.5)(f)
        for center, width, boost in resonances:
            g = g * peak(center, width, boost)(f)
        return g
    return spectrum_filter(padded(x, 2048), gain)[:len(x)]


def lute(f, seconds, random):
    ring = min(3.2, 900.0 / f + 0.7)
    x = _string(f, seconds + 0.5, random, 0.45, 0.17, ring)
    return _body(x, [(130, 40, 1.8), (260, 60, 1.6), (520, 110, 1.4)]) * 1.8


def harp(f, seconds, random):
    x = _string(f, seconds + 1.4, random, 0.25, 0.45, min(5.0, 1500.0 / f + 1.0))
    return _body(x, [(200, 80, 1.4), (900, 300, 1.3)]) * 1.7


def dulcimer(f, seconds, random):
    """Struck strings, in pairs that are not quite in tune."""
    ring = min(4.0, 1200.0 / f + 0.8)
    a = _string(f * 1.0012, seconds + 0.9, random, 0.85, 0.12, ring)
    b = _string(f * 0.9988, seconds + 0.9, random, 0.85, 0.12, ring)
    return _body(a + b, [(400, 120, 1.3), (2400, 700, 1.4)]) * 1.05


def _harmonics(f, seconds, random, level, vibrato=0.0, rate=5.2, scoop=0.0, drift=0.0015, limit=9000.0):
    """Adds the harmonics of a held note; level(k, frequency) says how loud each is."""
    t = times(seconds)
    n = len(t)
    pitch = 1.0 + vibrato * np.sin(2 * np.pi * rate * t + random.random() * 6) * np.clip((t - 0.18) / 0.35, 0, 1)
    pitch -= scoop * np.exp(-t / 0.035)
    if drift:
        knots = random.standard_normal(max(3, int(seconds * 7) + 2)) * drift
        pitch += np.interp(np.linspace(0, len(knots) - 1, n), np.arange(len(knots)), knots)
    phase = 2 * np.pi * np.cumsum(f * pitch) / SR
    out = np.zeros(n)
    k = 1
    while k * f < limit and k < 48:
        amount = level(k, k * f)
        if amount > 0.0008:
            out += amount * np.sin(k * phase + random.random() * 6.28)
        k += 1
    return out


def flute(f, seconds, random):
    t = seconds + 0.08
    loud = {1: 1.0, 2: 0.28, 3: 0.11, 4: 0.05, 5: 0.02}
    x = _harmonics(f, t, random, lambda k, _hz: loud.get(k, 0.0), vibrato=0.005, scoop=0.018)
    breath = noise(len(x), random, f * 1.5, f * 5.0, 1.0)
    puff = np.exp(-np.arange(len(x)) / SR / 0.04)
    x = x + breath * (0.028 + 0.09 * puff)
    return x * envelope(len(x), 0.045, 0.09) * 0.5


def whistle(f, seconds, random):
    """A small, bright pipe for dances."""
    x = _harmonics(f, seconds + 0.03, random, lambda k, _hz: {1: 1.0, 2: 0.42, 3: 0.2, 4: 0.06}.get(k, 0.0), vibrato=0.003, scoop=0.03)
    x += noise(len(x), random, f * 2, f * 6, 1.0) * 0.035
    return x * envelope(len(x), 0.018, 0.04) * 0.5


def _reed(center, width, floor):
    return lambda k, hz: (floor + math.exp(-0.5 * ((hz - center) / width) ** 2)) / k ** 0.75


def shawm(f, seconds, random):
    """Chirimía: a double reed, nasal and loud."""
    x = _harmonics(f, seconds + 0.05, random, _reed(1250, 520, 0.24), vibrato=0.004, scoop=0.03, limit=7000)
    return x * envelope(len(x), 0.028, 0.06) * 0.3


def hurdy(f, seconds, random):
    """Zanfona: a wheel rubs the string all the time, with a slight tremble."""
    x = _harmonics(f, seconds + 0.04, random, _reed(1700, 900, 0.3), vibrato=0.0015, rate=6.5, drift=0.0022, limit=6500)
    wheel = 1.0 + 0.09 * np.sin(2 * np.pi * 5.7 * np.arange(len(x)) / SR)
    x = x * wheel + noise(len(x), random, 1500, 6000, 1.0) * 0.012
    return x * envelope(len(x), 0.03, 0.05) * 0.27


def viol(f, seconds, random):
    """A bowed string, slow to speak."""
    def level(k, hz):
        body = 0.35 + math.exp(-0.5 * ((hz - 480) / 260) ** 2) + 0.6 * math.exp(-0.5 * ((hz - 1500) / 600) ** 2)
        return body / k ** 1.1
    x = _harmonics(f, seconds + 0.18, random, level, vibrato=0.0045, rate=4.8, limit=5500)
    x += noise(len(x), random, 900, 4500, 1.0) * 0.012
    return x * envelope(len(x), min(0.16, seconds / 3), 0.2) * 0.33


def drone(f, seconds, random):
    """Bordón: three low strings rubbed together."""
    level = _reed(420, 380, 0.22)
    x = sum(_harmonics(f * d, seconds, random, level, drift=0.0007, limit=3200) for d in (0.9985, 1.0, 1.0017))
    return x * envelope(len(x), min(0.7, seconds / 4), min(0.9, seconds / 4)) * 0.12


def choir(f, seconds, random):
    """Voices that hold an "a": several people, none exactly in tune."""
    def level(k, hz):
        vowel = math.exp(-0.5 * ((hz - 640) / 150) ** 2) + 0.55 * math.exp(-0.5 * ((hz - 1080) / 170) ** 2) \
            + 0.14 * math.exp(-0.5 * ((hz - 2600) / 350) ** 2) + 0.05
        return vowel / k ** 0.35
    long = seconds + 0.5
    x = sum(_harmonics(f * (1 + random.normal(0, 0.0035)), long, random, level, vibrato=0.007, rate=4.6 + random.random(), limit=4000)
            for _ in range(5))
    x += noise(len(x), random, 500, 3000, 1.0) * 0.03
    return x * envelope(len(x), min(0.4, seconds / 2.5), 0.55) * 0.11


def horn(f, seconds, random):
    """A long horn: it opens as it gets louder."""
    dark = _harmonics(f, seconds + 0.1, random, lambda k, hz: math.exp((f - hz) / 420) * 0.9, scoop=0.012, limit=4000)
    random2 = rng("horn%d" % int(f))
    bright = _harmonics(f, seconds + 0.1, random2, lambda k, hz: math.exp((f - hz) / 1100) / k ** 0.4 * 0.8, scoop=0.012, limit=5000)
    n = len(dark)
    swell = np.sin(np.pi * np.clip(np.arange(n) / n, 0, 1)) ** 0.7
    return (dark * (1 - 0.6 * swell) + bright * swell * 0.7) * envelope(n, 0.07, 0.14) * 0.45


BELL = [(0.5, 0.55, 1.0), (1.0, 0.8, 0.7), (1.19, 0.55, 0.55), (1.5, 0.35, 0.45), (2.0, 0.7, 0.4), (2.51, 0.22, 0.28),
        (2.66, 0.2, 0.25), (3.01, 0.24, 0.2), (4.1, 0.14, 0.13), (5.4, 0.08, 0.09)]


def bell(f, seconds, random, ring=6.0):
    """A cast bell: its partials are not in tune with each other."""
    n = samples(max(seconds, 0.2) + ring * 0.8)
    t = np.arange(n) / SR
    x = np.zeros(n)
    for ratio, level, length in BELL:
        if f * ratio > 15000:
            continue
        beat = 1 + 0.15 * np.sin(2 * np.pi * (0.6 + random.random()) * t)
        x += level * np.sin(2 * np.pi * f * ratio * t + random.random() * 6.28) * decay(n, ring * length) * beat
    x += filtered(random.standard_normal(n) * decay(n, 0.03), 1500, 9000) * 0.25
    return x * envelope(n, 0.002, 0.3) * 0.34


def chime(f, seconds, random):
    return bell(f, 0.2, random, ring=2.4) * 0.8


# --- percussion: f(random) ---------------------------------------------------

def _skin(random, f, drop, length, slap, slap_low, slap_high):
    n = samples(length * 1.1)
    t = np.arange(n) / SR
    pitch = f * (1 + drop * np.exp(-t / 0.025))
    x = np.sin(2 * np.pi * np.cumsum(pitch) / SR) * decay(n, length)
    x += 0.35 * np.sin(2 * np.pi * np.cumsum(pitch * 1.59) / SR) * decay(n, length * 0.5)
    x += filtered(random.standard_normal(n), slap_low, slap_high) * decay(n, 0.06) * slap
    return x * envelope(n, 0.001, 0.03)


def frame_drum(random):
    return _skin(random, 92, 0.5, 0.45, 0.5, 200, 2500) * 0.75


def frame_tap(random):
    return _skin(random, 210, 0.3, 0.16, 0.9, 700, 5000) * 0.35


def tabor(random):
    return _skin(random, 165, 0.35, 0.2, 1.1, 500, 6000) * 0.42


def war_drum(random):
    return _skin(random, 56, 0.9, 0.9, 0.55, 90, 1400) * 1.0


def jingle(random):
    n = samples(0.22)
    x = noise(n, random, 5000, 14000, 2.0) * 0.12
    t = np.arange(n) / SR
    for f in (6300, 7900, 9400):
        x += 0.05 * np.sin(2 * np.pi * f * (1 + 0.01 * random.random()) * t)
    return x * decay(n, 0.18) * envelope(n, 0.002, 0.02) * 0.6


def tick(random):
    """An escapement: two very short, dry pieces of metal."""
    n = samples(0.09)
    t = np.arange(n) / SR
    x = sum(np.sin(2 * np.pi * f * t) * decay(n, d) for f, d in ((2100, 0.03), (3350, 0.02), (950, 0.045)))
    return (x * 0.2 + filtered(random.standard_normal(n) * decay(n, 0.01), 1000, 9000) * 0.3) * envelope(n, 0.0005, 0.02)


def tock(random):
    n = samples(0.12)
    t = np.arange(n) / SR
    x = sum(np.sin(2 * np.pi * f * t) * decay(n, d) for f, d in ((720, 0.06), (1480, 0.035), (410, 0.07)))
    return (x * 0.25 + filtered(random.standard_normal(n) * decay(n, 0.012), 400, 5000) * 0.3) * envelope(n, 0.0005, 0.02)


def bones(random):
    n = samples(0.07)
    t = np.arange(n) / SR
    x = np.sin(2 * np.pi * (1150 + 200 * random.random()) * t) * decay(n, 0.05)
    x += filtered(random.standard_normal(n) * decay(n, 0.02), 900, 5000) * 0.6
    return x * envelope(n, 0.0005, 0.02) * 0.3


# --- room --------------------------------------------------------------------

@functools.lru_cache(maxsize=16)
def _room(seconds, dark, channel):
    n = samples(seconds * 1.1)
    random = rng("room%s%s" % (seconds, channel))
    x = random.standard_normal(n) * decay(n, seconds)
    late = filtered(random.standard_normal(n) * decay(n, seconds * 0.45), 1500, 8000, 1.0)
    x = filtered(x, 160, dark, 1.0) + 0.5 * late
    x[:samples(0.012)] *= 0.2
    return x / np.sqrt(np.sum(x ** 2))


def reverb(dry, seconds, dark=2600, loop=True):
    """The echo of a room, in stereo. In a loop, the end echoes at the start."""
    n = len(dry)
    size = n if loop else n + samples(seconds * 1.1)
    out = []
    for channel in (0, 1):
        room = _room(seconds, dark, channel)
        if loop and len(room) > n:
            room = room[:n]
        out.append(np.fft.irfft(np.fft.rfft(dry, size) * np.fft.rfft(room, size), size))
    return np.stack(out)


def add_round(target, x, start, gain=1.0):
    """Adds x to a loop: what goes over the end continues at the start."""
    n = len(target)
    start %= n
    while len(x) > 0:
        size = min(len(x), n - start)
        target[start:start + size] += x[:size] * gain
        x = x[size:]
        start = 0


def add_at(target, x, start, gain=1.0):
    size = min(len(x), len(target) - start)
    if size > 0:
        target[start:start + size] += x[:size] * gain
