"""Versiones de la familia bestias: 16 animals, three individuals of each (A, B, C).

An animal is an anatomy (beast: length of its throat, how rough, how much air)
and four gestures. voice() is a small model of a real throat: folds that open
and close one turn at a time, never two the same, and a tube that changes as
the mouth opens. What has no voice (spider, crab, moth) sounds with its body.
"""
from candidates.kit import *

# --- the throat ------------------------------------------------------------------

OVER = 4  # the folds are drawn finer than SR: a shrill voice would alias
SOUND_SPEED = 350.0


def _line(points, n, log=False):
    """A curve that goes through evenly spaced points, without corners."""
    p = np.atleast_1d(np.asarray(points, float))
    if len(p) == 1:
        return np.full(n, p[0])
    at = np.linspace(0, len(p) - 1, n)
    low = np.minimum(at.astype(int), len(p) - 2)
    u = at - low
    u = u * 0.4 + 0.6 * u * u * (3 - 2 * u)
    p = np.log(p) if log else p
    x = p[low] * (1 - u) + p[low + 1] * u
    return np.exp(x) if log else x


def _wander(r, n, seconds, rate):
    """A slow unsteadiness of about 1, as of a muscle that holds."""
    knots = r.standard_normal(max(4, int(seconds * rate) + 3))
    return _line(knots, n)


def _folds(r, hz, seconds, rough, sub, crack, open_part=0.62):
    """The pulses of the vocal folds and how open they are at each moment.

    Each turn lasts and sounds a bit different (rough); one of every two can be
    weaker (sub: the octave below of a growl); crack makes it jump register."""
    n = len(hz)
    rate = SR * OVER
    starts, periods, amounts = [], [], []
    at, turn, jump, left = 0.0, 0, 1.0, 0.0
    limp = 0.0
    while at < n:
        i = min(n - 1, int(at))
        rg = rough[i]
        if crack and left <= 0:
            jump = r.choice((0.5, 0.667, 1.5)) if r.random() < crack else 1.0
            left = r.uniform(0.02, 0.07)
        limp = 0.6 * limp + r.standard_normal()
        period = rate / (hz[i] * jump) * max(0.45, 1 + (0.004 + 0.085 * rg) * limp + sub * 0.09 * (-1) ** turn)
        starts.append(at)
        periods.append(period)
        amounts.append(max(0.08, 1 + (0.03 + 0.4 * rg) * r.standard_normal()) * (1 - sub * 0.6 * (turn % 2)))
        at += period
        left -= period / rate
        turn += 1
    where = np.arange(n)
    which = np.searchsorted(starts, where, side="right") - 1
    u = (where - np.array(starts)[which]) / np.array(periods)[which]
    rise, fall = open_part * 0.68, open_part * 0.32
    flow = np.where(u < rise, 0.5 - 0.5 * np.cos(np.pi * u / rise), np.where(u < rise + fall, np.cos(np.pi / 2 * np.clip((u - rise) / fall, 0, 1)), 0))
    push_ = np.where(u < rise, 0.5 * np.pi / rise * np.sin(np.pi * u / rise),
                     np.where(u < rise + fall, -np.pi / 2 / fall * np.sin(np.pi / 2 * np.clip((u - rise) / fall, 0, 1)), 0))
    amount = np.array(amounts)[which]
    return _thin(push_ * amount * open_part), _thin(flow * amount)


def _thin(x):
    """From the fine drawing to SR."""
    n = len(x) // OVER
    size = synth.round_size(n + 512)
    spectrum = np.fft.rfft(x, size * OVER)[:size // 2 + 1]
    return np.fft.irfft(spectrum, size)[:n] / OVER


def tube(r, x, length, mouth, shape=(1.0,), nose=0.0):
    """The throat as a tube of that length (in metres), closed or open (mouth 0-1).

    All its resonances move with the mouth. nose: the part that comes out
    through the nose, dull and with a hole in the middle."""
    size, hop, full = 1024, 256, 2048
    count = len(x) // hop + 5
    f = np.fft.rfftfreq(full, 1 / SR)
    m = np.interp(np.linspace(0, 1, count), np.linspace(0, 1, len(mouth)), mouth)
    first = SOUND_SPEED / 4 / length
    number = max(3, int(15000 / first / 2 + 1))
    gain = np.ones((count, len(f)), complex)
    for i in range(number):
        centre = first * (2 * i + 1) * r.uniform(0.96, 1.04) * (shape[i] if i < len(shape) else 1.0)
        moves = 0.5 + 0.75 * m if i == 0 else 0.8 + 0.28 * m if i == 1 else 0.94 + 0.09 * m
        c = (centre * moves)[:, None]
        width = 70 + 0.085 * c
        gain *= c * c / (c * c - f * f + 1j * f * width)
    # What the resonances that are left out would still add.
    gain *= np.exp(np.minimum(f, 15000) ** 2 * sum(1 / (first * (2 * i + 1)) ** 2 for i in range(number, number + 60)) * 0.8)
    # A closed mouth muffles.
    dark = 1100 * (0.18 / length) ** 0.5 * 2 ** (4.2 * m[:, None])
    gain /= 1 + 1j * f / dark
    if nose:
        hole = first * 2.2
        gain *= 1 - nose * 0.85 * np.exp(-0.5 * ((f - hole) / (hole * 0.25)) ** 2)
    window = np.sin(np.pi * (np.arange(size) + 0.5) / size) ** 2
    y = np.concatenate([np.zeros(size), x, np.zeros(size * 2)])
    out = np.zeros(count * hop + full + size)
    for i in range(count):
        part = y[i * hop:i * hop + size]
        if len(part) == size:
            out[i * hop:i * hop + full] += np.fft.irfft(np.fft.rfft(part * window, full) * gain[i], full)
    return out[size:size + len(x)] / 2


def voice(r, pitch, seconds, tract=0.18, mouth=(0.2, 0.8, 0.3), loud=(0.7, 1, 0.6), rough=0.2, breath=0.25, tense=0.6,
          sub=0.0, crack=0.0, shake=None, rattle=None, shape=(1.0,), nose=0.0, drive=1.5, voiced=1.0):
    """A cry. pitch, mouth, loud and rough are points along it.

    shake: (times per second, how much the pitch moves, how much the loudness).
    rattle: (times per second, how much), loose flesh that flaps. voiced 0: only air."""
    seconds = seconds * r.uniform(0.94, 1.06)
    n = samples(seconds)
    fine = n * OVER
    sway = np.sin(np.linspace(0, 1, fine) * seconds * 2 * np.pi * (shake[0] if shake else 1) + r.random() * 6 + 0.7 * _wander(r, fine, seconds, 5))
    hz = _line(pitch, fine, True) * r.uniform(0.96, 1.04) * (1 + 0.018 * _wander(r, fine, seconds, 9))
    if shake:
        hz = hz * (1 + shake[1] * sway)
    loudness = np.maximum(0, _line(loud, n)) * (1 + 0.1 * _wander(r, n, seconds, 14))
    if shake:
        loudness = loudness * (1 - shake[2] * (0.5 - 0.5 * sway[::OVER]))
    if rattle:
        turns = np.cumsum(rattle[0] * np.maximum(0.3, 1 + 0.25 * _wander(r, n, seconds, rattle[0]))) / SR
        loudness = loudness * (1 - rattle[1] * (turns % 1) ** 0.7)
    x = np.zeros(n)
    flow = np.full(n, 0.5)
    if voiced:
        pulses, flow = _folds(r, hz, seconds, np.maximum(0, _line(rough, fine)), sub, crack)
        # The louder, the harder the folds close: more high notes.
        middle = float(np.exp(np.log(hz).mean()))
        soft = filtered(pulses, 20, middle * 1.6, 1)
        hard = np.clip(tense * (0.45 + 0.65 * loudness), 0, 1)
        x = (pulses * hard + soft * (1 - hard)) / (pulses.std() + 1e-9) * voiced
    air = filtered(r.standard_normal(n), 250, 12000, 0.5)
    x = x + air * breath * (0.3 + 1.1 * flow)
    x = tube(r, x * loudness, tract, _line(mouth, 64), shape, nose)
    # A big chest keeps its weight, but it must also be heard in a small speaker.
    lift = float(np.clip(tract / 0.11, 1, 4))
    x = synth.spectrum_filter(synth.padded(x, 2000), lambda f: synth.band(45, 13000, 1)(f) * np.sqrt((1 + (f / 450) ** 2) / (1 + (f / 450 / lift) ** 2)))[:n]
    # Breath that does not burst out has no edge.
    gentle = not voiced and np.atleast_1d(loud)[0] < 0.7
    return push(x, drive) * envelope(n, 0.05 if gentle else 0.006, seconds * 0.16)


def beast(**anatomy):
    """An individual: its anatomy stays, each cry says the rest."""
    def cry(r, pitch, seconds, **gesture):
        return voice(r, pitch, seconds, **{**anatomy, **gesture})
    return cry


def tame(x, much=5.5):
    """Bends the lonely peaks: otherwise one grain silences all the rest."""
    top = much * np.sqrt(np.mean(x ** 2)) + 1e-9
    return np.tanh(x / top)


# --- the rest of the body --------------------------------------------------------

def air(r, seconds, tract, mouth=(0.3, 0.9, 0.4), loud=(1, 0.7, 0.2), flap=None, nose=0.0):
    """Breath without voice: snorts, panting, hisses. flap: lips that shake."""
    return voice(r, 100, seconds, tract, mouth, loud, breath=1.0, voiced=0.0, rattle=flap, nose=nose, drive=1.2)


def teeth(r, f=1500, weight=0.5):
    """Jaws that close."""
    return mix(struck(r, "bone", f * r.uniform(0.93, 1.07), 0.07, 0.8), (struck(r, "bone", f * 1.37, 0.05, 0.9), 0.007, 0.6), thump(r, 130, 0.09, 0.3) * weight)


def hoof(r, f=420, heavy=0.8):
    return mix(struck(r, "hollow_wood", f * r.uniform(0.92, 1.08), 0.09, 0.5) * 0.6, thump(r, 75, 0.16, 0.5) * heavy)


def fall(r, f=65, seconds=0.32):
    """A body that drops: weight and fur."""
    return mix(thump(r, f, seconds, 0.8), (rub(r, seconds, 200, 1800, 1, 0.4) * 0.25, 0.02, 1))


def row(r, count, step, piece, fade=0.0, uneven=0.15):
    """piece(r, i) several times, as an animal does: never on the beat."""
    parts, at = [], 0.0
    for i in range(count):
        parts.append((piece(r, i), at, (1 - fade * i / max(1, count - 1)) * r.uniform(0.85, 1)))
        at += step * r.uniform(1 - uneven, 1 + uneven)
    return mix(*parts)


def wings(r, seconds, beats, low, high, grain=0.3, slap=0.3):
    """Beats of wings: air that is pushed, and the skin that snaps tight."""
    one = seconds / beats

    def beat(r, i):
        n = samples(one * 1.15)
        x = filtered(r.standard_normal(n), low, high * r.uniform(0.8, 1.2), 1) * envelope(n, one * 0.3, one * 0.6)
        if grain:
            knots = np.abs(r.standard_normal(max(4, int(one * 500))))
            x = x * (1 - grain + grain * np.interp(np.linspace(0, len(knots) - 1, n), np.arange(len(knots)), knots))
        return mix(x, (thump(r, 150, 0.05, 0.2) * slap, one * 0.3, 1))
    return row(r, beats, one, beat, 0.2, 0.08)


def legs(r, seconds, count, material, f, bunch=1.0, hard=0.8):
    """Many points that touch the ground, in little runs."""
    return grains(r, seconds, count, lambda r: struck(r, material, f * np.exp(r.uniform(-0.35, 0.35)), r.uniform(0.02, 0.05), hard), bunch, 0.4)


# --- the Other World -------------------------------------------------------------

def hollow(x, f, much=0.7):
    """As if it came out of a pipe or an empty chest."""
    wide = synth.padded(x, samples(0.25))
    out = np.fft.irfft(np.fft.rfft(wide) / (1 - much * np.exp(-2j * np.pi * np.fft.rfftfreq(len(wide), 1 / SR) / f - np.fft.rfftfreq(len(wide), 1 / SR) / 6000)), len(wide))
    out = out[:len(x) + samples(0.12)] * envelope(len(x) + samples(0.12), 0.001, 0.12)
    return out / (np.abs(out).max() + 1e-9)


def warped(x, hz, much=0.5):
    """Its notes stop belonging together: as a bell, or something that imitates an animal."""
    t = np.arange(len(x)) / SR
    return x * (1 - much + much * 1.6 * np.sin(2 * np.pi * hz * t + 1.5 * np.sin(2 * np.pi * 3.1 * t)))


def omen(x, seconds=0.16, much=0.35):
    """The sound is heard arriving, backwards, before it happens."""
    before = swell(backwards(fit(x, seconds * 1.6, 0.05)))[-samples(seconds):]
    return mix(before * much, (x, seconds * 0.96, 1))


# --- wolf ------------------------------------------------------------------------

wolf_1 = beast(tract=0.19, rough=0.45, breath=0.3, tense=0.75, sub=0.4)
wolf_2 = beast(tract=0.27, rough=0.6, breath=0.35, tense=0.85, sub=0.7, drive=2.4)
wolf_3 = beast(tract=0.21, rough=0.06, breath=0.3, tense=0.5)


def wolf_alert_a(r):
    return room(mix(wolf_1(r, (82, 98, 90, 104, 84), 1.0, mouth=(0.1, 0.35, 0.3, 0.6, 0.2), loud=(0.5, 0.9, 0.7, 1, 0.3), rattle=(27, 0.55)),
                    (air(r, 0.22, 0.19, loud=(0.2, 0.8, 0.3)), 0.98, 0.18)), 0.4, 0.12)
def wolf_attack_a(r):
    return room(mix(wolf_1(r, (130, 230, 150), 0.24, mouth=(0.4, 1, 0.1), loud=(0.9, 1, 0.5), rough=0.6), (teeth(r, 1700), 0.2, 0.75)), 0.3, 0.12)
def wolf_hurt_a(r):
    return room(wolf_1(r, (480, 860, 690, 400), 0.24, mouth=(0.3, 1, 0.8, 0.2), loud=(0.8, 1, 0.6, 0.2), rough=(0.05, 0.1, 0.3), sub=0, breath=0.15), 0.3, 0.12)
def wolf_death_a(r):
    return room(mix(wolf_1(r, (640, 560, 400, 230), 0.62, mouth=(0.8, 0.6, 0.4, 0.2), loud=(1, 0.8, 0.5, 0.15), rough=(0.1, 0.15, 0.4), sub=0.1, crack=0.1),
                    (air(r, 0.42, 0.19, (0.4, 0.3, 0.1), (0.3, 0.8, 0.2)), 0.6, 0.3)), 0.4, 0.14)


def wolf_alert_b(r):
    return room(mix(wolf_2(r, (48, 60, 55, 74, 58), 1.25, mouth=(0.2, 0.4, 0.5, 0.95, 0.4), loud=(0.6, 0.8, 0.8, 1, 0.3), rattle=(19, 0.6)),
                    (teeth(r, 900, 0.8), 1.12, 0.5)), 0.6, 0.18)
def wolf_attack_b(r):
    return room(mix(wolf_2(r, (95, 165, 90), 0.36, mouth=(0.7, 1, 0.3), loud=(1, 1, 0.5)), thump(r, 70, 0.2) * 0.5, (teeth(r, 950, 1), 0.31, 0.9)), 0.5, 0.18)
def wolf_hurt_b(r):
    return room(wolf_2(r, (190, 330, 240, 120), 0.32, mouth=(0.5, 1, 0.8, 0.3), loud=(1, 1, 0.7, 0.3), rough=(0.3, 0.4, 0.8), crack=0.2), 0.5, 0.16)
def wolf_death_b(r):
    return room(mix(wolf_2(r, (210, 170, 100, 52, 38), 1.1, mouth=(1, 0.8, 0.5, 0.3, 0.1), loud=(1, 0.9, 0.6, 0.4, 0.1), rattle=(16, 0.5)), (fall(r, 55), 0.86, 0.7)), 0.6, 0.18)


def _howl(r, pitch, seconds, **more):
    """Two throats that are almost in tune, far away."""
    return mix(wolf_3(r, pitch, seconds, **more), (wolf_3(r, [p * 1.19 for p in pitch], seconds * 0.93, **more), 0.05, 0.55))
def wolf_alert_c(r):
    return room(_howl(r, (260, 410, 470, 455, 380), 1.15, mouth=(0.1, 0.45, 0.5, 0.45, 0.2), loud=(0.6, 1, 1, 0.8, 0.2), shape=(0.8, 0.8)), 1.6, 0.4, 2600)
def wolf_attack_c(r):
    return room(mix(omen(warped(wolf_1(r, (170, 420, 260), 0.22, mouth=(0.3, 1, 0.2)), 137, 0.5), 0.12, 0.5), (teeth(r, 2300, 0.3), 0.27, 0.7)), 0.8, 0.25)
def wolf_hurt_c(r):
    return room(_howl(r, (620, 780, 520), 0.26, mouth=(0.6, 0.8, 0.3), loud=(1, 0.8, 0.2), rough=0.25), 1.0, 0.3, 3000)
def wolf_death_c(r):
    return room(mix(_howl(r, (520, 500, 380, 210), 0.85, mouth=(0.6, 0.5, 0.3, 0.1), loud=(1, 0.8, 0.5, 0.1), crack=0.12), (air(r, 0.9, 0.21, (0.6, 0.3, 0.1), (0.2, 0.8, 0.1)), 0.2, 0.5)), 1.6, 0.4, 2600)


# --- black dog -------------------------------------------------------------------

dog_1 = beast(tract=0.2, rough=0.35, breath=0.25, tense=0.8, sub=0.25)
dog_2 = beast(tract=0.25, rough=0.5, breath=0.3, tense=0.8, sub=0.6, drive=2.2)
dog_3 = beast(tract=0.22, rough=0.4, breath=0.45, tense=0.7, sub=0.5, rattle=(23, 0.4))


def _bark(r, dog, f, seconds=0.19, **more):
    return dog(r, (f * 0.7, f * 1.15, f, f * 0.55), seconds, mouth=(0.05, 1, 0.7, 0.1), loud=(0.7, 1, 0.7, 0.2), **more)
def dog_alert_a(r):
    return room(row(r, 2, 0.36, lambda r, i: _bark(r, dog_1, (235, 265)[i], 0.2)), 0.5, 0.16)
def dog_attack_a(r):
    return room(mix(dog_1(r, (110, 210, 290, 160), 0.27, mouth=(0.2, 0.8, 1, 0.1), rough=0.6), (teeth(r, 1350, 0.7), 0.23, 0.8)), 0.4, 0.14)
def dog_hurt_a(r):
    return room(row(r, 2, 0.15, lambda r, i: dog_1(r, (520, 760 - 120 * i, 430), 0.13, mouth=(0.3, 0.9, 0.3), rough=0.12, sub=0, breath=0.15), 0.4), 0.4, 0.14)
def dog_death_a(r):
    return room(row(r, 3, 0.3, lambda r, i: dog_1(r, (560 - 90 * i, 500 - 90 * i, 330 - 60 * i), 0.27, mouth=(0.1, 0.35, 0.05), loud=(0.6, 1, 0.1), rough=0.15, sub=0, nose=0.7), 0.7), 0.5, 0.16)


def dog_alert_b(r):
    return room(hollow(mix(dog_2(r, (55, 66, 60, 70), 0.75, mouth=(0.1, 0.3, 0.5, 0.4), loud=(0.5, 0.8, 1, 0.7)), (_bark(r, dog_2, 125, 0.3), 0.72, 1)), 74, 0.6), 1.0, 0.2, 2200)
def dog_attack_b(r):
    return room(mix(hollow(_bark(r, dog_2, 140, 0.3), 92, 0.6), (teeth(r, 800, 1), 0.27, 0.8)), 0.9, 0.2, 2200)
def dog_hurt_b(r):
    return room(hollow(dog_2(r, (260, 380, 210), 0.27, mouth=(0.4, 1, 0.3), rough=0.35, sub=0.3), 118, 0.55), 0.9, 0.2, 2400)
def dog_death_b(r):
    return room(mix(hollow(dog_2(r, (230, 190, 110, 60), 0.95, mouth=(0.8, 0.7, 0.4, 0.1), loud=(1, 0.9, 0.5, 0.15)), 74, 0.65), (fall(r, 60), 0.78, 0.6)), 1.0, 0.24, 2000)


def _embers(r, seconds, count):
    return mix(crackle(r, seconds, count, 900, 6500, 1.1), filtered(r.standard_normal(samples(seconds)), 90, 700, 1) * envelope(samples(seconds), 0.05, seconds * 0.6) * 0.35)
def dog_alert_c(r):
    return room(mix(dog_3(r, (88, 70, 92, 66), 1.0, mouth=(0.3, 0.6, 0.8, 0.4), loud=(0.6, 1, 1, 0.3), voiced=0.7), _embers(r, 1.1, 34) * 0.55), 0.8, 0.2, 3000)
def dog_attack_c(r):
    return room(mix(dog_3(r, (150, 310, 180), 0.28, mouth=(0.4, 1, 0.5), rough=0.7), (_embers(r, 0.35, 22), 0.05, 0.7), whoosh(r, 0.32, 250, 1800) * 0.5), 0.7, 0.18)
def dog_hurt_c(r):
    return room(mix(dog_3(r, (420, 620, 300), 0.24, mouth=(0.4, 1, 0.4), rough=0.4, sub=0.2), (_embers(r, 0.3, 26), 0.04, 0.8)), 0.7, 0.18)
def dog_death_c(r):
    steam = filtered(r.standard_normal(samples(1.0)), 1500, 7000, 1) * envelope(samples(1.0), 0.25, 0.7) * 0.16
    return room(mix(dog_3(r, (300, 230, 120, 70), 0.75, mouth=(0.9, 0.6, 0.3, 0.1), loud=(1, 0.8, 0.4, 0.1)), (steam, 0.3, 1), _embers(r, 1.2, 40) * 0.5), 0.9, 0.22)


# --- fox -------------------------------------------------------------------------

fox_1 = beast(tract=0.125, rough=0.25, breath=0.3, tense=0.8)
fox_2 = beast(tract=0.14, rough=0.6, breath=0.45, tense=0.95, sub=0.4, drive=2.4)
fox_3 = beast(tract=0.11, rough=0.15, breath=0.35, tense=0.6)


def fox_alert_a(r):
    return room(row(r, 3, 0.2, lambda r, i: fox_1(r, (560, 830, 760, 480), 0.13, mouth=(0.1, 0.9, 0.7, 0.2), loud=(0.7, 1, 0.7, 0.2)), 0.2), 0.5, 0.14)
def fox_attack_a(r):
    return room(mix(fox_1(r, (330, 620, 420), 0.2, mouth=(0.3, 1, 0.2), rough=0.55, sub=0.4), (teeth(r, 2600, 0.25), 0.17, 0.6)), 0.3, 0.12)
def fox_hurt_a(r):
    return room(fox_1(r, (900, 1350, 1000, 700), 0.18, mouth=(0.4, 1, 0.8, 0.3), loud=(1, 1, 0.5, 0.2), rough=0.12), 0.3, 0.14)
def fox_death_a(r):
    return room(fox_1(r, (1150, 1000, 760, 480, 330), 0.7, mouth=(0.9, 0.7, 0.5, 0.3, 0.1), loud=(1, 0.7, 0.6, 0.3, 0.05), rough=(0.1, 0.2, 0.4), breath=0.4, crack=0.08), 0.5, 0.16)


def fox_alert_b(r):
    return room(fox_2(r, (520, 880, 960, 900, 620), 0.85, mouth=(0.3, 0.9, 1, 0.9, 0.4), loud=(0.5, 0.9, 1, 0.9, 0.3), crack=0.12), 0.9, 0.2)
def fox_attack_b(r):
    return room(mix(fox_2(r, (240, 480, 700, 380), 0.32, mouth=(0.4, 0.9, 1, 0.3), rattle=(34, 0.5)), (teeth(r, 2000, 0.4), 0.29, 0.7)), 0.5, 0.16)
def fox_hurt_b(r):
    return room(fox_2(r, (780, 1080, 640), 0.3, mouth=(0.7, 1, 0.5), loud=(1, 0.9, 0.3), crack=0.25), 0.5, 0.18)
def fox_death_b(r):
    return room(fox_2(r, (980, 900, 560, 260, 130), 1.0, mouth=(1, 0.9, 0.6, 0.3, 0.1), loud=(1, 0.9, 0.6, 0.35, 0.05), rough=(0.5, 0.6, 0.9), crack=0.15), 0.8, 0.2)


def _cackle(r, count, f, step, fade=0.2):
    """A quick chatter that is too much like a laugh."""
    return row(r, count, step, lambda r, i: fox_3(r, (f * 1.25, f * (1 - 0.03 * i), f * 0.7), step * 0.75, mouth=(0.3, 0.8, 0.4), loud=(1, 0.8, 0.2)), fade, 0.12)
def fox_alert_c(r):
    return room(warped(_cackle(r, 8, 640, 0.095), 61, 0.35), 1.2, 0.32, 3500)
def fox_attack_c(r):
    return room(mix(warped(_cackle(r, 3, 900, 0.065, 0), 61, 0.35), (teeth(r, 3100, 0.2), 0.2, 0.7)), 0.9, 0.24)
def fox_hurt_c(r):
    return room(warped(fox_3(r, (1500, 1150, 1700, 900), 0.21, mouth=(0.5, 1, 0.9, 0.4)), 61, 0.4), 1.0, 0.28)
def fox_death_c(r):
    return room(mix(warped(_cackle(r, 5, 720, 0.12, 0.6), 61, 0.4), (air(r, 0.55, 0.11, (0.7, 0.4, 0.1), (0.4, 0.8, 0.1)), 0.45, 0.4)), 1.3, 0.36, 3200)


# --- bear ------------------------------------------------------------------------

bear_1 = beast(tract=0.32, rough=0.4, breath=0.45, tense=0.65, sub=0.4)
bear_2 = beast(tract=0.38, rough=0.65, breath=0.5, tense=0.95, sub=0.7, drive=2.8)
bear_3 = beast(tract=0.45, rough=0.5, breath=0.5, tense=0.7, sub=0.8, drive=2.0)


def bear_alert_a(r):
    return room(mix(air(r, 0.24, 0.32, loud=(1, 0.8, 0.1), nose=0.5) * 0.7, (air(r, 0.2, 0.32, loud=(1, 0.7, 0.1), nose=0.5), 0.33, 0.55),
                    (bear_1(r, (72, 96, 82), 0.6, mouth=(0.1, 0.5, 0.2), loud=(0.5, 1, 0.3)), 0.58, 1)), 0.5, 0.14)
def bear_attack_a(r):
    return room(mix(bear_1(r, (90, 150, 105), 0.36, mouth=(0.3, 1, 0.3), loud=(1, 1, 0.4), rough=0.55), (teeth(r, 780, 0.9), 0.32, 0.6)), 0.4, 0.14)
def bear_hurt_a(r):
    return room(bear_1(r, (150, 220, 170, 110), 0.33, mouth=(0.3, 0.9, 0.7, 0.2), loud=(1, 1, 0.6, 0.2)), 0.4, 0.14)
def bear_death_a(r):
    return room(mix(bear_1(r, (170, 150, 105, 66), 0.9, mouth=(0.6, 0.6, 0.3, 0.1), loud=(1, 0.9, 0.6, 0.1), rough=(0.2, 0.4, 0.6)), (fall(r, 48, 0.4), 0.8, 0.8)), 0.6, 0.16)


def bear_alert_b(r):
    return room(bear_2(r, (70, 125, 150, 135, 75), 1.3, mouth=(0.3, 0.95, 1, 0.9, 0.4), loud=(0.6, 1, 1, 0.9, 0.3), crack=0.1), 1.0, 0.2)
def bear_attack_b(r):
    return room(mix(bear_2(r, (120, 210, 130), 0.44, mouth=(0.8, 1, 0.5), loud=(1, 1, 0.4)), whoosh(r, 0.3, 200, 1400) * 0.4, (thump(r, 55, 0.3), 0.28, 0.9)), 0.8, 0.18)
def bear_hurt_b(r):
    return room(bear_2(r, (240, 300, 150), 0.38, mouth=(0.8, 1, 0.4), loud=(1, 0.9, 0.3), crack=0.25), 0.8, 0.18)
def bear_death_b(r):
    return room(mix(bear_2(r, (200, 180, 110, 60, 40), 1.25, mouth=(1, 0.9, 0.6, 0.3, 0.1), loud=(1, 1, 0.6, 0.4, 0.1), rattle=(14, 0.5)), (fall(r, 42, 0.5), 1.05, 1)), 1.0, 0.22)


def bear_alert_c(r):
    low = bear_3(r, (44, 52, 46), 1.2, mouth=(0.2, 0.6, 0.2), loud=(0.7, 1, 0.3), rattle=(11, 0.6))
    return room(mix(hollow(low, 57, 0.6), (warped(bear_3(r, (131, 118, 126), 1.0, mouth=(0.1, 0.3, 0.1), rough=0.1, sub=0), 43, 0.4), 0.12, 0.45)), 1.8, 0.35, 1800)
def bear_attack_c(r):
    return room(omen(mix(hollow(bear_3(r, (85, 175, 70), 0.34, mouth=(0.5, 1, 0.2)), 57, 0.5), (struck(r, "stone", 240, 0.2, 0.7), 0.2, 0.5)), 0.13, 0.5), 1.2, 0.28, 2400)
def bear_hurt_c(r):
    return room(mix(hollow(bear_3(r, (120, 190, 90), 0.36, mouth=(0.4, 0.9, 0.2)), 57, 0.5), crackle(r, 0.3, 14, 500, 3500) * 0.5), 1.2, 0.28, 2400)
def bear_death_c(r):
    return room(mix(hollow(bear_3(r, (120, 92, 60, 36), 1.1, mouth=(0.8, 0.5, 0.2, 0), loud=(1, 0.8, 0.5, 0.1)), 57, 0.6),
                    (grains(r, 0.8, 14, lambda r: struck(r, "stone", r.uniform(300, 900), 0.06, 0.5), 0.8), 0.5, 0.4)), 1.8, 0.36, 1800)


# --- boar ------------------------------------------------------------------------

boar_1 = beast(tract=0.22, rough=0.5, breath=0.55, tense=0.7, sub=0.4, nose=0.5)
boar_2 = beast(tract=0.3, rough=0.65, breath=0.55, tense=0.9, sub=0.7, drive=2.5)
boar_3 = beast(tract=0.24, rough=0.45, breath=0.6, tense=0.7, sub=0.5, rattle=(21, 0.5))


def boar_alert_a(r):
    return room(row(r, 3, 0.25, lambda r, i: boar_1(r, (70, (105, 95, 130)[i], 75), (0.16, 0.14, 0.26)[i], mouth=(0.05, 0.45, 0.1), loud=(0.7, 1, 0.2)), uneven=0.25), 0.4, 0.12)
def boar_attack_a(r):
    return room(mix(boar_1(r, (95, 150, 110), 0.16, mouth=(0.2, 0.8, 0.3)), (boar_1(r, (620, 980, 700), 0.22, mouth=(0.6, 1, 0.5), nose=0, rough=0.35), 0.13, 0.8)), 0.3, 0.12)
def boar_hurt_a(r):
    return room(boar_1(r, (740, 1180, 1050, 820), 0.32, mouth=(0.5, 1, 1, 0.5), loud=(0.8, 1, 0.9, 0.3), rough=0.25, nose=0, sub=0.2, crack=0.06), 0.4, 0.14)
def boar_death_a(r):
    return room(mix(boar_1(r, (1100, 1020, 700, 300), 0.65, mouth=(1, 0.9, 0.6, 0.2), loud=(1, 0.9, 0.6, 0.2), rough=(0.25, 0.4, 0.8), nose=0, crack=0.12), (boar_1(r, (85, 62), 0.3, mouth=(0.3, 0), loud=(0.8, 0.1)), 0.68, 0.6)), 0.5, 0.14)


def boar_alert_b(r):
    grind = _comb(r, 0.35, 60, 38, 500, 3200) * 0.7  # tusk against tusk
    return room(mix(boar_2(r, (42, 58, 50, 66), 0.85, mouth=(0.1, 0.4, 0.3, 0.7), loud=(0.7, 1, 0.8, 0.9), rattle=(17, 0.65)), (grind, 0.45, 1), (hoof(r, 260, 1), 0.92, 0.8)), 0.6, 0.16)
def boar_attack_b(r):
    return room(mix(boar_2(r, (90, 190, 120), 0.38, mouth=(0.4, 1, 0.5), loud=(0.8, 1, 0.5)), (struck(r, "bone", 700, 0.12, 0.8), 0.3, 0.7), (thump(r, 60, 0.25), 0.3, 0.8)), 0.5, 0.16)
def boar_hurt_b(r):
    return room(boar_2(r, (210, 460, 380, 160), 0.36, mouth=(0.4, 1, 0.9, 0.3), loud=(1, 1, 0.7, 0.2), crack=0.3), 0.5, 0.16)
def boar_death_b(r):
    return room(mix(boar_2(r, (480, 400, 190, 70, 45), 1.05, mouth=(1, 0.9, 0.6, 0.3, 0.1), loud=(1, 0.9, 0.7, 0.4, 0.1), crack=0.15), (fall(r, 52, 0.4), 0.9, 0.9)), 0.6, 0.18)


def _mire(r, seconds, count): return water(r, seconds, count, 160, 700, 0.12)
def boar_alert_c(r):
    return room(mix(row(r, 2, 0.42, lambda r, i: boar_3(r, (62, 92, 58), 0.36, mouth=(0.05, 0.4, 0.1))), _mire(r, 0.95, 26) * 0.7), 0.9, 0.24, 2600)
def boar_attack_c(r):
    return room(mix(boar_3(r, (130, 330, 190), 0.3, mouth=(0.3, 1, 0.3)), (_mire(r, 0.35, 16), 0.06, 0.8), (thump(r, 80, 0.2, 0.9), 0.2, 0.6)), 0.7, 0.2)
def boar_hurt_c(r):
    cry = lambda k: boar_3(r, (560 * k, 820 * k, 420 * k), 0.3, mouth=(0.4, 0.9, 0.2), rough=0.3)
    return room(mix(cry(1), cry(1.41) * 0.6, (_mire(r, 0.3, 14), 0.05, 0.7)), 0.8, 0.22)
def boar_death_c(r):
    cry = lambda k: boar_3(r, (760 * k, 560 * k, 260 * k, 90 * k), 0.75, mouth=(0.9, 0.6, 0.3, 0), loud=(1, 0.8, 0.5, 0.15))
    return room(mix(cry(1), cry(1.41) * 0.5, (swell(_mire(r, 0.6, 30)[::-1])[::-1], 0.5, 0.9)), 1.0, 0.26, 2400)


# --- deer ------------------------------------------------------------------------

deer_1 = beast(tract=0.5, rough=0.35, breath=0.35, tense=0.7, sub=0.2)
deer_2 = beast(tract=0.62, rough=0.6, breath=0.45, tense=0.9, sub=0.6, drive=2.2)
deer_3 = beast(tract=0.42, rough=0.04, breath=0.25, tense=0.35)


def deer_alert_a(r):
    return room(deer_1(r, (95, 128, 138, 122, 90), 1.15, mouth=(0.2, 0.6, 0.8, 0.7, 0.3), loud=(0.5, 1, 1, 0.8, 0.2)), 0.9, 0.18)
def deer_attack_a(r):
    return room(mix(air(r, 0.24, 0.4, (0.5, 0.9, 0.3), (1, 0.8, 0.1), nose=0.4), (hoof(r, 480, 0.6), 0.2, 0.8)), 0.4, 0.14)
def deer_hurt_a(r):
    return room(deer_1(r, (290, 410, 340, 230), 0.3, tract=0.36, mouth=(0.3, 0.9, 0.8, 0.3), loud=(1, 1, 0.6, 0.2), rough=0.2, sub=0), 0.5, 0.16)
def deer_death_a(r):
    return room(mix(deer_1(r, (240, 205, 140, 85), 0.8, mouth=(0.8, 0.6, 0.4, 0.1), loud=(1, 0.9, 0.5, 0.1), rough=(0.15, 0.3, 0.6)), (air(r, 0.45, 0.5, (0.4, 0.2), (0.7, 0.1)), 0.75, 0.3)), 0.7, 0.18)


def deer_alert_b(r):
    return room(row(r, 4, 0.27, lambda r, i: deer_2(r, (62, 98 - 6 * i, 66), 0.21 if i < 3 else 0.42, mouth=(0.3, 0.9, 0.4), loud=(1, 1, 0.2)), uneven=0.12), 0.8, 0.18)
def deer_attack_b(r):
    return room(mix(deer_2(r, (75, 130, 80), 0.27, mouth=(0.5, 1, 0.3)), (struck(r, "bone", 460, 0.16, 0.7), 0.2, 0.9), (struck(r, "bone", 610, 0.13, 0.8), 0.24, 0.6), (thump(r, 65, 0.2), 0.2, 0.6)), 0.6, 0.16)
def deer_hurt_b(r):
    return room(mix(deer_2(r, (150, 230, 130), 0.33, mouth=(0.6, 1, 0.3), loud=(1, 0.9, 0.3), crack=0.2), (hoof(r, 340), 0.2, 0.4)), 0.6, 0.16)
def deer_death_b(r):
    return room(mix(deer_2(r, (165, 140, 90, 55, 42), 1.1, mouth=(0.9, 0.9, 0.5, 0.3, 0.1), loud=(1, 0.9, 0.6, 0.3, 0.1)), (fall(r, 50, 0.4), 0.86, 0.8), (struck(r, "bone", 420, 0.14, 0.5), 0.98, 0.5)), 0.8, 0.2)


def _bugle(r, pitch, seconds, loud, **more):
    """The whistle of the stag, and its chest far below at the same time."""
    return mix(deer_3(r, pitch, seconds, tract=0.13, mouth=(0.3, 0.7, 0.6, 0.2), loud=loud, **more),
               deer_3(r, [p * 0.093 for p in pitch], seconds, mouth=(0.2, 0.6, 0.3), loud=loud, rough=0.4, breath=0.4, tense=0.7) * 0.55)
def deer_alert_c(r):
    return room(_bugle(r, (720, 1180, 1560, 1620, 980), 1.1, (0.6, 1, 1, 0.8, 0.15)), 1.8, 0.4, 3000)
def deer_attack_c(r):
    return room(mix(_bugle(r, (900, 1700, 1100), 0.24, (1, 1, 0.3), rough=0.2), (struck(r, "glass", 880, 0.3, 0.6), 0.18, 0.35), (hoof(r, 520, 0.6), 0.18, 0.7)), 1.0, 0.26)
def deer_hurt_c(r):
    return room(_bugle(r, (1500, 1950, 1250), 0.28, (1, 0.9, 0.2), rough=0.18, crack=0.2), 1.1, 0.3)
def deer_death_c(r):
    return room(_bugle(r, (1650, 1450, 900, 520), 0.95, (1, 0.8, 0.45, 0.05), breath=0.5, crack=0.08), 1.9, 0.42, 2800)


# --- goat ------------------------------------------------------------------------

goat_1 = beast(tract=0.17, rough=0.2, breath=0.25, tense=0.85, shape=(1.15, 1.08), shake=(9.5, 0.04, 0.78))
goat_2 = beast(tract=0.23, rough=0.55, breath=0.4, tense=0.9, sub=0.5, shape=(1.1, 0.95), shake=(6.5, 0.05, 0.65), drive=2.0)
goat_3 = beast(tract=0.165, rough=0.12, breath=0.25, tense=0.75, shape=(1.25, 0.85))


def goat_alert_a(r):
    return room(goat_1(r, (330, 400, 385, 350, 300), 0.75, mouth=(0.1, 0.8, 0.8, 0.7, 0.4), loud=(0.7, 1, 0.9, 0.8, 0.3)), 0.5, 0.14)
def goat_attack_a(r):
    return room(mix(air(r, 0.12, 0.17, nose=0.6) * 0.7, goat_1(r, (300, 450, 330), 0.24, mouth=(0.3, 0.9, 0.3), shake=None, rough=0.4), (struck(r, "bone", 520, 0.12, 0.7), 0.2, 0.8)), 0.4, 0.14)
def goat_hurt_a(r):
    return room(goat_1(r, (480, 640, 560, 420), 0.3, mouth=(0.4, 1, 0.9, 0.4), loud=(1, 1, 0.8, 0.3), shake=(14, 0.05, 0.5)), 0.4, 0.14)
def goat_death_a(r):
    return room(goat_1(r, (520, 460, 360, 230), 0.85, mouth=(0.9, 0.8, 0.5, 0.1), loud=(1, 0.8, 0.5, 0.05), shake=(7, 0.06, 0.7), rough=(0.2, 0.3, 0.6)), 0.6, 0.16)


def goat_alert_b(r):
    return room(mix(goat_2(r, (120, 165, 150, 125), 0.8, mouth=(0.2, 0.8, 0.7, 0.4), loud=(0.8, 1, 0.9, 0.3)), (hoof(r, 620, 0.5), 0.72, 0.7), (hoof(r, 560, 0.5), 0.86, 0.5)), 0.7, 0.18)
def goat_attack_b(r):
    return room(mix(goat_2(r, (140, 210, 130), 0.2, mouth=(0.3, 0.8, 0.2), shake=None), (struck(r, "hollow_wood", 330, 0.24, 0.8), 0.16, 1), (struck(r, "bone", 480, 0.14, 0.9), 0.165, 0.8), (thump(r, 75, 0.2), 0.16, 0.8)), 0.8, 0.18)
def goat_hurt_b(r):
    return room(goat_2(r, (230, 330, 270, 160), 0.33, mouth=(0.5, 1, 0.8, 0.3), loud=(1, 1, 0.7, 0.2), shake=(11, 0.05, 0.5), crack=0.15), 0.6, 0.16)
def goat_death_b(r):
    return room(mix(goat_2(r, (260, 210, 140, 80), 1.0, mouth=(0.9, 0.7, 0.4, 0.1), loud=(1, 0.9, 0.6, 0.1), shake=(5, 0.08, 0.7)), (fall(r, 70), 0.85, 0.7), (struck(r, "hollow_wood", 300, 0.15, 0.4), 0.95, 0.5)), 0.7, 0.18)


def goat_alert_c(r):
    return room(warped(goat_3(r, (290, 420, 460, 440, 350), 0.95, mouth=(0.1, 0.7, 1, 0.9, 0.3), loud=(0.5, 0.9, 1, 0.9, 0.3), shake=(5, 0.02, 0.15), rough=(0.05, 0.1, 0.35)), 29, 0.25), 1.3, 0.3)
def goat_attack_c(r):
    return room(omen(goat_3(r, (380, 620, 540), 0.27, mouth=(0.5, 1, 0.7), loud=(0.9, 1, 0.5), rough=0.45), 0.11, 0.5), 0.9, 0.24)
def goat_hurt_c(r):
    return room(goat_3(r, (560, 790, 740, 480), 0.36, mouth=(0.6, 1, 1, 0.4), loud=(1, 1, 0.8, 0.2), rough=(0.05, 0.4, 0.5), crack=0.12), 1.0, 0.26)
def goat_death_c(r):
    return room(mix(goat_3(r, (600, 560, 390, 250, 180), 1.05, mouth=(1, 0.9, 0.7, 0.4, 0.1), loud=(1, 0.9, 0.6, 0.3, 0.05), rough=(0.1, 0.2, 0.5), breath=0.4),
                    (goat_3(r, (450, 420, 300, 190), 1.0, mouth=(0.6, 0.4, 0.1), loud=(0.8, 0.6, 0.1)), 0.08, 0.35)), 1.4, 0.34, 2800)


# --- hare ------------------------------------------------------------------------

hare_1 = beast(tract=0.065, rough=0.12, breath=0.3, tense=0.6)
hare_2 = beast(tract=0.09, rough=0.55, breath=0.6, tense=0.8, sub=0.5)
hare_3 = beast(tract=0.1, rough=0.1, breath=0.25, tense=0.65, shape=(1.2, 0.9))


def _drum(r, f=95): return mix(thump(r, f, 0.12, 0.7), rub(r, 0.08, 500, 3500, 1, 0.4) * 0.25)
def hare_alert_a(r):
    return room(mix(_drum(r) * 0.8, (_drum(r), 0.13, 0.7), (hare_1(r, (1250, 1700, 1350), 0.12, mouth=(0.1, 0.6, 0.2)), 0.3, 0.7), (hare_1(r, (1350, 1850, 1400), 0.1, mouth=(0.1, 0.6, 0.2)), 0.46, 0.55)), 0.3, 0.1)
def hare_attack_a(r):
    return room(mix(hare_1(r, (1100, 1600, 900), 0.14, mouth=(0.2, 0.8, 0.2), rough=0.4), (rub(r, 0.16, 900, 6000, 2, 0.7), 0.05, 0.5), (_drum(r, 130), 0.12, 0.6)), 0.3, 0.1)
def hare_hurt_a(r):
    return room(hare_1(r, (1800, 2300, 2050, 1500), 0.19, mouth=(0.4, 1, 0.9, 0.3), loud=(0.9, 1, 0.7, 0.2)), 0.3, 0.12)
def hare_death_a(r):
    return room(mix(hare_1(r, (2250, 2050, 1500, 900), 0.45, mouth=(0.9, 0.8, 0.5, 0.1), loud=(1, 0.8, 0.5, 0.05), rough=(0.1, 0.3), breath=0.4), (_drum(r, 80), 0.44, 0.35)), 0.4, 0.14)


def _gnash(r, count, f=2100, step=0.055): return row(r, count, step, lambda r, i: struck(r, "bone", f * r.uniform(0.85, 1.15), 0.04, 0.8), 0.2)
def hare_alert_b(r):
    return room(mix(hare_2(r, (190, 260, 200), 0.32, mouth=(0.1, 0.4, 0.1), loud=(0.7, 1, 0.3)), (_gnash(r, 6), 0.3, 0.6), (_drum(r, 70), 0.66, 1)), 0.4, 0.12)
def hare_attack_b(r):
    return room(mix(hare_2(r, (320, 520, 300), 0.18, mouth=(0.3, 0.9, 0.2)), (_drum(r, 85), 0.1, 0.8), (_gnash(r, 2, 1700, 0.05), 0.16, 0.8)), 0.3, 0.12)
def hare_hurt_b(r):
    return room(hare_2(r, (820, 1150, 640), 0.23, mouth=(0.4, 1, 0.3), loud=(1, 0.9, 0.3), rough=0.6, crack=0.2), 0.4, 0.12)
def hare_death_b(r):
    return room(mix(hare_2(r, (1050, 850, 480, 210), 0.55, mouth=(0.9, 0.7, 0.4, 0.1), loud=(1, 0.8, 0.5, 0.1), crack=0.15), (_drum(r, 70), 0.42, 0.7), (_drum(r, 65), 0.62, 0.35)), 0.4, 0.14)


def hare_alert_c(r):
    return room(row(r, 2, 0.42, lambda r, i: hare_3(r, (480, 640 + 50 * i, 590, 430), 0.36, mouth=(0.1, 0.9, 0.7, 0.2), loud=(0.6, 1, 0.8, 0.1), shake=(6, 0.02, 0.2))), 1.4, 0.34, 3200)
def hare_attack_c(r):
    return room(omen(hare_3(r, (700, 1200, 1500), 0.19, mouth=(0.4, 1, 0.9), loud=(0.8, 1, 0.6), rough=0.4), 0.12, 0.5), 0.9, 0.26)
def hare_hurt_c(r):
    return room(hare_3(r, (900, 1250, 1180, 760), 0.32, mouth=(0.5, 1, 1, 0.3), loud=(1, 1, 0.8, 0.2), rough=(0.05, 0.3), crack=0.1), 1.0, 0.28)
def hare_death_c(r):
    return room(row(r, 3, 0.29, lambda r, i: hare_3(r, (780 - 120 * i, 700 - 120 * i, 430 - 70 * i), 0.3, mouth=(0.7, 0.6, 0.1), loud=(1, 0.8, 0.1), breath=0.3 + 0.2 * i), 0.7), 1.5, 0.38, 2800)


# --- rat -------------------------------------------------------------------------

rat_1 = beast(tract=0.045, rough=0.15, breath=0.2, tense=0.6)
rat_2 = beast(tract=0.075, rough=0.6, breath=0.5, tense=0.9, sub=0.5, drive=2.2)


def rat_alert_a(r):
    return room(mix(row(r, 5, 0.1, lambda r, i: rat_1(r, (1900, 2700 * r.uniform(0.85, 1.15), 2100), r.uniform(0.04, 0.08), mouth=(0.2, 0.8, 0.3)), uneven=0.4), legs(r, 0.55, 14, "bone", 1500) * 0.22), 0.3, 0.12)
def rat_attack_a(r):
    return room(mix(rat_1(r, (1500, 2600, 1900), 0.15, mouth=(0.3, 1, 0.3), rough=0.4), (_gnash(r, 2, 3000, 0.045), 0.12, 0.6)), 0.3, 0.12)
def rat_hurt_a(r):
    return room(rat_1(r, (2400, 3300, 2900, 2200), 0.15, mouth=(0.5, 1, 0.8, 0.4), loud=(1, 1, 0.7, 0.2)), 0.3, 0.12)
def rat_death_a(r):
    return room(mix(rat_1(r, (3100, 2700, 2000, 1200), 0.4, mouth=(1, 0.8, 0.5, 0.1), loud=(1, 0.8, 0.5, 0.05), rough=(0.1, 0.4), crack=0.1), (legs(r, 0.2, 5, "bone", 1300, 1.0, 0.5), 0.4, 0.2)), 0.3, 0.14)


def rat_alert_b(r):
    return room(mix(rat_2(r, (230, 310, 260), 0.45, mouth=(0.2, 0.7, 0.3), loud=(0.7, 1, 0.4), rattle=(31, 0.5)), (_gnash(r, 5, 1500, 0.06), 0.42, 0.7)), 0.4, 0.14)
def rat_attack_b(r):
    return room(mix(rat_2(r, (420, 900, 600), 0.24, mouth=(0.4, 1, 0.3)), (teeth(r, 1900, 0.5), 0.2, 0.8)), 0.4, 0.14)
def rat_hurt_b(r):
    return room(rat_2(r, (1000, 1550, 900), 0.25, mouth=(0.5, 1, 0.4), loud=(1, 0.9, 0.3), crack=0.25), 0.4, 0.14)
def rat_death_b(r):
    gurgle = water(r, 0.4, 14, 300, 900, 0.1)
    return room(mix(rat_2(r, (1350, 1100, 600, 250), 0.65, mouth=(1, 0.8, 0.4, 0.1), loud=(1, 0.8, 0.5, 0.1), crack=0.12), (gurgle, 0.4, 0.5), (fall(r, 95, 0.18), 0.62, 0.5)), 0.4, 0.14)


def _nest(r, count, seconds, bend, low=1100, high=3400):
    """Many rats that are one: tied by the tail."""
    parts = []
    for i in range(count):
        f = np.exp(r.uniform(np.log(low), np.log(high)))
        parts.append((rat_1(r, (f, f * 1.25, f * bend), seconds * r.uniform(0.3, 0.6), tract=r.uniform(0.04, 0.08), mouth=(0.3, 0.9, 0.2), rough=0.35),
                      seconds * 0.5 * i / count, r.uniform(0.5, 1)))
    return mix(*parts)
def rat_alert_c(r):
    return room(mix(_nest(r, 9, 0.8, 0.8), legs(r, 0.8, 40, "bone", 1100) * 0.4), 0.9, 0.24, 3500)
def rat_attack_c(r):
    return room(mix(_nest(r, 6, 0.3, 1.1, 800), (_gnash(r, 5, 2300, 0.03), 0.1, 0.6), whoosh(r, 0.25, 400, 2500) * 0.3), 0.7, 0.2)
def rat_hurt_c(r):
    return room(_nest(r, 6, 0.3, 1.3, 1700, 3600), 0.7, 0.22)
def rat_death_c(r):
    return room(mix(_nest(r, 9, 1.0, 0.45, 1300, 3000), (legs(r, 0.7, 30, "bone", 1000, 1.4), 0.35, 0.4)), 1.0, 0.28, 3000)


# --- bat -------------------------------------------------------------------------

bat_1 = beast(tract=0.04, rough=0.15, breath=0.25, tense=0.6)
bat_2 = beast(tract=0.085, rough=0.65, breath=0.5, tense=0.95, sub=0.5, drive=2.2)


def _tick(r, i=0): return struck(r, "bone", r.uniform(3000, 4200), 0.012, 1)
def bat_alert_a(r):
    return room(mix(wings(r, 0.6, 7, 180, 1700, 0.3, 0.5) * 0.8, row(r, 7, 0.055, _tick) * 0.6, (bat_1(r, (3300, 2700), 0.05, mouth=(0.9, 0.4)), 0.42, 0.5)), 0.4, 0.14)
def bat_attack_a(r):
    return room(mix(bat_1(r, (2500, 3300, 2600), 0.11, mouth=(0.4, 1, 0.5), rough=0.35), (wings(r, 0.2, 2, 200, 2000, 0.3, 0.8), 0.04, 0.9), (teeth(r, 3300, 0.1), 0.13, 0.5)), 0.3, 0.12)
def bat_hurt_a(r):
    return room(mix(bat_1(r, (3200, 3700, 2900), 0.12, mouth=(0.7, 1, 0.4), loud=(1, 0.9, 0.2)), (wings(r, 0.12, 2, 200, 1800), 0.06, 0.5)), 0.3, 0.12)
def bat_death_a(r):
    return room(mix(row(r, 3, 0.13, lambda r, i: bat_1(r, (3300 - 500 * i, 2300 - 500 * i), 0.11, mouth=(0.8, 0.2), loud=(1, 0.2)), 0.5), wings(r, 0.5, 5, 160, 1300, 0.4, 0.5) * 0.7, (fall(r, 130, 0.12), 0.52, 0.4)), 0.4, 0.14)


def bat_alert_b(r):
    return room(mix(wings(r, 0.85, 3, 70, 900, 0.15, 1.2), (bat_2(r, (620, 980, 700), 0.4, mouth=(0.3, 1, 0.4), rattle=(29, 0.7)), 0.12, 0.8)), 0.8, 0.2, 2800)
def bat_attack_b(r):
    return room(mix(bat_2(r, (800, 1350, 900), 0.26, mouth=(0.5, 1, 0.4)), wings(r, 0.25, 1, 80, 1000, 0.15, 1.5) * 0.9, (teeth(r, 1700, 0.5), 0.25, 0.7)), 0.7, 0.18)
def bat_hurt_b(r):
    return room(bat_2(r, (1300, 1750, 1000), 0.24, mouth=(0.6, 1, 0.4), loud=(1, 0.9, 0.3), crack=0.25), 0.7, 0.2)
def bat_death_b(r):
    return room(mix(bat_2(r, (1500, 1200, 620, 300), 0.65, mouth=(1, 0.8, 0.4, 0.1), loud=(1, 0.8, 0.5, 0.1), rattle=(24, 0.5)), wings(r, 0.6, 2, 70, 700, 0.2, 1) * 0.6, (fall(r, 75, 0.25), 0.66, 0.7)), 0.8, 0.22)


def _echoes(r, piece, count, step, down=0.85):
    """The same cry coming back from walls that are not there, lower each time."""
    return mix(*[(faster(piece, down ** i), i * step, 0.72 ** i) for i in range(count)])
def bat_alert_c(r):
    call = mix(tone((5200, 1500), 0.05, 0.06, (1, .3)), bat_1(r, (3000, 1300), 0.07, mouth=(1, 0.3), breath=0.4) * 0.8)
    return room(_echoes(r, call, 6, 0.12, 0.84), 1.6, 0.36, 4500)
def bat_attack_c(r):
    call = mix(tone((1300, 4600), 0.09, 0.3, (1, .3)) * 0.6, bat_1(r, (1200, 3000), 0.1, mouth=(0.4, 1), rough=0.4), whoosh(r, 0.16, 500, 3000) * 0.5)
    return room(_echoes(r, call, 3, 0.07, 1.15), 1.0, 0.26, 4500)
def bat_hurt_c(r):
    return room(_echoes(r, warped(bat_1(r, (3600, 2100, 2800), 0.11, mouth=(1, 0.6, 0.9)), 410, 0.6), 3, 0.08, 0.9), 1.0, 0.28, 4500)
def bat_death_c(r):
    call = warped(bat_1(r, (3000, 2000, 1100), 0.16, mouth=(1, 0.5, 0.1), breath=0.5), 260, 0.4)
    return room(_echoes(r, call, 6, 0.13, 0.76), 1.8, 0.38, 3000)


# --- crow ------------------------------------------------------------------------

crow_1 = beast(tract=0.075, rough=0.5, breath=0.4, tense=0.95, shape=(1.05, 0.9), drive=2.0)
crow_2 = beast(tract=0.115, rough=0.45, breath=0.35, tense=0.9, sub=0.6, rattle=(38, 0.5), drive=2.2)
crow_3 = beast(tract=0.15, rough=0.2, breath=0.4, tense=0.6, shape=(1.1, 0.8))


def _caw(r, bird, f, seconds, **more):
    return bird(r, (f * 0.8, f * 1.1, f, f * 0.78), seconds, **{"mouth": (0.1, 0.9, 0.8, 0.3), "loud": (0.7, 1, 0.9, 0.2), **more})
def crow_alert_a(r):
    return room(row(r, 2, 0.36, lambda r, i: _caw(r, crow_1, 480, (0.24, 0.29)[i])), 0.8, 0.16)
def crow_attack_a(r):
    return room(mix(_caw(r, crow_1, 620, 0.17), wings(r, 0.24, 3, 400, 3500, 0.3, 0.3) * 0.6, (struck(r, "bone", 1700, 0.05, 0.9), 0.17, 0.6)), 0.4, 0.14)
def crow_hurt_a(r):
    return room(_caw(r, crow_1, 800, 0.17, loud=(1, 1, 0.6, 0.2), crack=0.2), 0.4, 0.14)
def crow_death_a(r):
    return room(mix(crow_1(r, (760, 680, 480, 260), 0.5, mouth=(0.9, 0.7, 0.4, 0.1), loud=(1, 0.9, 0.5, 0.1), rough=(0.4, 0.8)), (wings(r, 0.4, 5, 350, 2800, 0.4, 0.3), 0.25, 0.5), (fall(r, 120, 0.12), 0.66, 0.4)), 0.5, 0.16)


def crow_alert_b(r):
    return room(row(r, 3, 0.29, lambda r, i: _caw(r, crow_2, 215, 0.19, mouth=(0.05, 0.6, 0.5, 0.1))), 1.0, 0.22, 2800)
def crow_attack_b(r):
    return room(mix(_caw(r, crow_2, 290, 0.23, rough=0.7), wings(r, 0.3, 2, 130, 1600, 0.2, 0.9) * 0.8, (struck(r, "bone", 950, 0.08, 0.9), 0.23, 0.9)), 0.7, 0.18)
def crow_hurt_b(r):
    return room(_caw(r, crow_2, 400, 0.25, loud=(1, 1, 0.7, 0.2), crack=0.25, rough=0.6), 0.7, 0.18)
def crow_death_b(r):
    return room(mix(crow_2(r, (380, 330, 210, 100), 0.75, mouth=(0.9, 0.6, 0.3, 0.05), loud=(1, 0.9, 0.6, 0.1), rattle=(26, 0.7)), (fall(r, 85, 0.2), 0.7, 0.7)), 0.9, 0.22, 2800)


def crow_alert_c(r):
    # Two knocks of its beak, and a "word" with the vowels of a person.
    word = mix(crow_3(r, (150, 175, 140), 0.26, mouth=(0, 0.9, 0.2)), (crow_3(r, (165, 140, 105), 0.34, mouth=(0.1, 0.5, 0), shape=(0.8, 1.35)), 0.25, 0.9))
    return room(mix(row(r, 2, 0.1, lambda r, i: struck(r, "hollow_wood", 850, 0.06, 0.8)) * 0.6, (word, 0.24, 1)), 1.2, 0.3, 3200)
def crow_attack_c(r):
    return room(mix(crow_3(r, (170, 330, 240), 0.24, mouth=(0.1, 1, 0.4), rough=0.5), row(r, 3, 0.045, lambda r, i: struck(r, "hollow_wood", 1100, 0.05, 0.9)) * 0.7), 0.8, 0.24)
def crow_hurt_c(r):
    return room(mix(crow_3(r, (300, 430, 250), 0.25, mouth=(0.2, 1, 0.3), rough=0.35), crow_1(r, (740, 860, 520), 0.2) * 0.4), 0.9, 0.26)
def crow_death_c(r):
    return room(mix(crow_3(r, (240, 190, 130, 80), 0.85, mouth=(0.9, 0.3, 0.6, 0), loud=(1, 0.6, 0.6, 0.05), breath=0.8, rough=(0.2, 0.6)), (row(r, 3, 0.17, lambda r, i: struck(r, "hollow_wood", 700 - 90 * i, 0.07, 0.6), 0.5), 0.55, 0.5)), 1.4, 0.34, 2600)


# --- snake -----------------------------------------------------------------------

snake_2 = beast(tract=0.3, rough=0.7, breath=0.9, tense=0.7, sub=0.5)


def _hiss_of(r, seconds, tract, loud, bright=5200, mouth=(0.4, 0.8, 0.5)):
    """Air through a narrow slit: it grows, trembles and whistles a little."""
    n = samples(seconds)
    slit = filtered(r.standard_normal(n), bright * 0.55, bright * 1.5, 1.5)
    knots = _wander(r, n, seconds, 45)
    slit = slit * np.maximum(0, _line(loud, n)) * (1 + 0.22 * knots) * envelope(n, 0.008, seconds * 0.3)
    return mix(slit / (np.abs(slit).max() + 1e-9), air(r, seconds, tract, mouth, loud) * 0.25)
def _scales(r, seconds, low=500, high=3500): return tame(rub(r, seconds, low, high, 1.5, 1), 3)
def snake_alert_a(r):
    return room(mix(_hiss_of(r, 0.85, 0.1, (0.5, 1, 0.6, 0.8, 0.1)), _scales(r, 0.7) * 0.2), 0.3, 0.1)
def snake_attack_a(r):
    return room(mix(_hiss_of(r, 0.17, 0.1, (1, 0.8, 0.2), 4500), whoosh(r, 0.16, 500, 3000) * 0.6, (teeth(r, 2400, 0.4), 0.14, 0.7)), 0.3, 0.1)
def snake_hurt_a(r):
    return room(mix(_hiss_of(r, 0.24, 0.1, (1, 0.6, 0.1), 6000), _scales(r, 0.22) * 0.5, thump(r, 140, 0.08) * 0.4), 0.3, 0.1)
def snake_death_a(r):
    return room(mix(_hiss_of(r, 0.9, 0.12, (1, 0.6, 0.35, 0.05), 4200, (0.8, 0.4, 0.1)), (row(r, 3, 0.16, lambda r, i: _scales(r, 0.16), 0.6), 0.25, 0.5)), 0.4, 0.12)


def snake_alert_b(r):
    return room(mix(snake_2(r, (58, 72, 60), 1.1, mouth=(0.1, 0.5, 0.2), loud=(0.6, 1, 0.3), rattle=(24, 0.5)), _hiss_of(r, 1.1, 0.3, (0.3, 1, 0.8, 0.1), 2600) * 0.5, _scales(r, 1.0, 180, 1600) * 0.5), 0.7, 0.18, 2800)
def snake_attack_b(r):
    return room(mix(snake_2(r, (80, 130, 70), 0.28, mouth=(0.5, 1, 0.2)), _hiss_of(r, 0.25, 0.3, (1, 0.7, 0.1), 2800) * 0.6, whoosh(r, 0.25, 150, 1200) * 0.7, (teeth(r, 850, 1), 0.23, 0.8)), 0.6, 0.18)
def snake_hurt_b(r):
    return room(mix(snake_2(r, (130, 190, 90), 0.32, mouth=(0.5, 1, 0.2), loud=(1, 0.8, 0.2)), _hiss_of(r, 0.35, 0.3, (1, 0.5, 0.1), 3000) * 0.6, thump(r, 80, 0.15) * 0.6), 0.6, 0.18)
def snake_death_b(r):
    return room(mix(snake_2(r, (120, 85, 55, 40), 1.05, mouth=(0.9, 0.5, 0.2, 0), loud=(1, 0.7, 0.4, 0.05)), _hiss_of(r, 1.1, 0.3, (0.8, 0.7, 0.4, 0.05), 2300) * 0.5, (fall(r, 60, 0.3), 0.55, 0.5), (fall(r, 52, 0.3), 0.8, 0.6)), 0.7, 0.2, 2600)


def _rattle(r, seconds, start, end, f=2600):
    """Dry seeds in a tail, that hurry or tire."""
    count = int(seconds * (start + end) / 2)
    parts, at = [], 0.0
    for i in range(count):
        parts.append((struck(r, "bone", f * r.uniform(0.75, 1.3), 0.018, 1), at, r.uniform(0.4, 1)))
        at += 1 / (start + (end - start) * i / count) * r.uniform(0.9, 1.1)
    return mix(*parts)
def _whisper(r, seconds, loud=(0.4, 1, 0.3)):
    """Several mouths that say nothing."""
    return mix(*[(air(r, seconds * r.uniform(0.5, 0.8), r.uniform(0.14, 0.19), [r.uniform(0, 1) for _ in range(6)], loud), seconds * 0.12 * i, 0.7) for i in range(3)])
def snake_alert_c(r):
    return room(mix(_rattle(r, 0.9, 30, 48), _whisper(r, 1.0) * 0.6), 1.2, 0.3, 4000)
def snake_attack_c(r):
    return room(mix(_rattle(r, 0.22, 60, 90, 3000) * 0.8, _whisper(r, 0.3, (1, 0.6, 0.1)) * 0.8, (teeth(r, 2900, 0.3), 0.2, 0.9)), 0.8, 0.24)
def snake_hurt_c(r):
    return room(mix(_rattle(r, 0.28, 80, 40, 3400) * 0.7, air(r, 0.25, 0.15, (1, 0.3), (1, 0.3)), struck(r, "ceramic", 900, 0.1, 0.7) * 0.4), 0.9, 0.26)
def snake_death_c(r):
    return room(mix(_rattle(r, 1.0, 45, 7), (_whisper(r, 0.9, (0.8, 0.6, 0.1)), 0.05, 0.6)), 1.4, 0.34, 3200)


# --- spider: legs and jaws ---------------------------------------------------------

def _comb(r, seconds, start, end, low=1200, high=5000):
    """A leg that scrapes a ridge of the body: how a big spider warns."""
    n = samples(seconds)
    teeth_ = (np.cumsum(np.geomspace(start, end, n) * (1 + 0.12 * _wander(r, n, seconds, 40))) / SR) % 1
    return filtered(filtered(r.standard_normal(n), low, high, 1) * np.exp(-6 * teeth_), 300, 9000) * envelope(n, 0.01, seconds * 0.4)
def spider_alert_a(r):
    return room(mix(legs(r, 0.6, 26, "bone", 1700), (_comb(r, 0.4, 70, 110), 0.3, 0.5)), 0.4, 0.14)
def spider_attack_a(r):
    return room(mix(_comb(r, 0.16, 90, 170) * 0.5, legs(r, 0.16, 8, "bone", 1500) * 0.7, (teeth(r, 1900, 0.5), 0.15, 1), (_comb(r, 0.09, 190, 120, 2000, 6500), 0.17, 0.3)), 0.3, 0.12)
def spider_hurt_a(r):
    return room(mix(_comb(r, 0.24, 210, 120, 1800, 6500), struck(r, "bone", 760, 0.08, 0.6) * 0.6, (legs(r, 0.2, 9, "bone", 2000), 0.05, 0.6)), 0.3, 0.12)
def spider_death_a(r):
    return room(mix(_comb(r, 0.55, 150, 28), (legs(r, 0.7, 24, "bone", 1500, 1.7, 0.6), 0.1, 0.8), (air(r, 0.35, 0.06, (0.7, 0.2), (0.1, 0.8, 0.1)), 0.35, 0.25)), 0.4, 0.14)


def spider_alert_b(r):
    step = lambda r, i: mix(struck(r, "hollow_wood", 380 * r.uniform(0.85, 1.15), 0.08, 0.6), thump(r, 85, 0.1, 0.4) * 0.7)
    return room(mix(row(r, 7, 0.1, step, uneven=0.35), (air(r, 0.5, 0.25, loud=(0.2, 1, 0.2)), 0.35, 0.45)), 0.8, 0.2, 2600)
def spider_attack_b(r):
    return room(mix(air(r, 0.22, 0.22, loud=(1, 0.8, 0.2)) * 0.7, whoosh(r, 0.2, 200, 1500) * 0.5, (struck(r, "hollow_wood", 520, 0.12, 0.9), 0.16, 1), (teeth(r, 900, 1), 0.17, 0.9), (water(r, 0.2, 8, 300, 900, 0.2), 0.18, 0.3)), 0.6, 0.18)
def spider_hurt_b(r):
    return room(mix(struck(r, "hollow_wood", 300, 0.14, 0.7), _comb(r, 0.32, 75, 45, 500, 2800), water(r, 0.25, 9, 250, 800, 0.2) * 0.4), 0.6, 0.18)
def spider_death_b(r):
    fold = lambda r, i: struck(r, "hollow_wood", (420 - 25 * i) * r.uniform(0.9, 1.1), 0.09, 0.5)
    return room(mix(air(r, 0.9, 0.28, (0.8, 0.4, 0.1), (1, 0.6, 0.05)) * 0.6, row(r, 8, 0.075, fold, 0.5, 0.4), (fall(r, 60, 0.35), 0.5, 0.9)), 0.8, 0.22, 2400)


def _silk(r, f, seconds): return mix(synth.dulcimer(f, seconds * 0.5, r), synth.dulcimer(f * 1.06, seconds * 0.5, r) * 0.6)
def spider_alert_c(r):
    return room(mix(fit(_silk(r, 185, 0.9), 1.0, 0.5) * 0.7, (fit(_silk(r, 262, 0.6), 0.7, 0.4), 0.17, 0.5), legs(r, 0.7, 20, "glass", 2300) * 0.6), 1.5, 0.34)
def spider_attack_c(r):
    return room(mix(fit(faster(_silk(r, 320, 0.4), (0.7, 1.5)), 0.3, 0.15) * 0.8, legs(r, 0.14, 8, "glass", 2600) * 0.6, (struck(r, "glass", 1300, 0.14, 1), 0.14, 0.8)), 0.9, 0.24)
def spider_hurt_c(r):
    return room(mix(fit(faster(_silk(r, 480, 0.4), (1.6, 0.8)), 0.3, 0.15) * 0.8, struck(r, "glass", 1700, 0.16, 1) * 0.7, crackle(r, 0.2, 9, 2500, 8000) * 0.4), 1.0, 0.26)
def spider_death_c(r):
    snaps = row(r, 5, 0.17, lambda r, i: fit(faster(_silk(r, 330 - 42 * i, 0.3), (1.3, 0.7)), 0.25, 0.15), 0.55, 0.3)
    return room(mix(snaps, (legs(r, 0.6, 14, "glass", 1900, 1.4), 0.15, 0.5)), 1.6, 0.36, 3000)


# --- crab: shell and claws -----------------------------------------------------------

def _claw(r, f, seconds=0.09, material="ceramic"): return mix(struck(r, material, f, seconds, 0.9), (struck(r, material, f * 1.32, seconds * 0.7, 0.8), 0.012, 0.6))
def crab_alert_a(r):
    return room(mix(legs(r, 0.6, 16, "ceramic", 1250) * 0.6, row(r, 2, 0.17, lambda r, i: _claw(r, 900)), (water(r, 0.5, 16, 900, 2600, 0.03), 0.2, 0.35)), 0.3, 0.12)
def crab_attack_a(r):
    return room(mix(rub(r, 0.12, 900, 5000, 1, 0.9) * 0.4, (_claw(r, 1050, 0.1), 0.09, 1), (thump(r, 140, 0.08, 0.2), 0.09, 0.5)), 0.3, 0.12)
def crab_hurt_a(r):
    return room(mix(struck(r, "ceramic", 560, 0.12, 1), crackle(r, 0.16, 12, 1500, 6500) * 0.7, (water(r, 0.2, 9, 800, 2200, 0.05), 0.05, 0.4)), 0.3, 0.12)
def crab_death_a(r):
    return room(mix(struck(r, "ceramic", 480, 0.14, 0.9), crackle(r, 0.35, 20, 1200, 6000) * 0.6, (legs(r, 0.5, 14, "ceramic", 1100, 1.6, 0.5), 0.12, 0.6), (water(r, 0.6, 18, 700, 2200, 0.04), 0.3, 0.4)), 0.4, 0.14)


def crab_alert_b(r):
    step = lambda r, i: mix(struck(r, "stone", 330 * r.uniform(0.85, 1.2), 0.1, 0.6), thump(r, 65, 0.16, 0.4) * 0.8)
    return room(mix(row(r, 4, 0.2, step, uneven=0.3), (rub(r, 0.6, 150, 1500, 2, 1), 0.15, 0.7), (_claw(r, 420, 0.16, "stone"), 0.8, 1)), 0.8, 0.2, 2600)
def crab_attack_b(r):
    return room(mix(whoosh(r, 0.2, 150, 1100) * 0.6, (_claw(r, 360, 0.18, "stone"), 0.14, 1), (thump(r, 55, 0.28), 0.14, 1), (crackle(r, 0.15, 8, 700, 3500), 0.15, 0.5)), 0.7, 0.18)
def crab_hurt_b(r):
    return room(mix(struck(r, "stone", 260, 0.2, 0.8), thump(r, 75, 0.2) * 0.8, (_comb(r, 0.26, 40, 85, 300, 2400), 0.04, 0.8)), 0.7, 0.18)
def crab_death_b(r):
    return room(mix(_comb(r, 0.6, 75, 20, 250, 2200) * 0.8, struck(r, "stone", 230, 0.2, 0.9), (crackle(r, 0.5, 22, 500, 3500), 0.15, 0.7), (fall(r, 45, 0.45), 0.62, 1), (struck(r, "stone", 300, 0.15, 0.6), 0.64, 0.7)), 0.9, 0.22, 2400)


def _shell_sea(r, seconds, f=310):
    """The sea that is heard inside a shell."""
    n = samples(seconds)
    x = filtered(r.standard_normal(n), 250, 2400, 1) * envelope(n, seconds * 0.3, seconds * 0.5) * (1 + 0.3 * _wander(r, n, seconds, 4))
    return hollow(x, f, 0.85)
def crab_alert_c(r):
    return room(mix(_shell_sea(r, 0.95) * 0.7, row(r, 3, 0.2, lambda r, i: struck(r, "bronze", (520, 660, 590)[i], 0.35, 0.6)) * 0.7), 1.4, 0.32)
def crab_attack_c(r):
    return room(mix(_shell_sea(r, 0.25, 420) * 0.7, (_claw(r, 780, 0.24, "bronze"), 0.1, 1), (thump(r, 110, 0.12), 0.1, 0.5)), 0.9, 0.24)
def crab_hurt_c(r):
    return room(mix(struck(r, "bronze", 940, 0.3, 1) * 0.8, struck(r, "bronze", 997, 0.3, 1) * 0.5, crackle(r, 0.15, 8, 2000, 7000) * 0.5, _shell_sea(r, 0.3, 520) * 0.4), 1.0, 0.26)
def crab_death_c(r):
    return room(mix(row(r, 4, 0.16, lambda r, i: struck(r, "bronze", 620 * 0.84 ** i, 0.4, 0.6), 0.5) * 0.7, (backwards(_shell_sea(r, 0.9, 250)), 0.05, 0.7), (water(r, 0.6, 14, 300, 900, 0.05), 0.4, 0.35)), 1.5, 0.36, 2800)


# --- parchment moth: wings of paper ----------------------------------------------------

def _paper(r, seconds, stiff=0.7):
    """A sheet that bends: hundreds of tiny creases."""
    return mix(crackle(r, seconds, int(seconds * 220), 1000, 5500, 1.0) * stiff, rub(r, seconds, 700, 4500, 1, 0.6) * 0.5)
def _tear(r, seconds, start=90, end=260):
    """Parchment that rips, faster and faster."""
    return mix(_comb(r, seconds, start, end, 700, 5000), rub(r, seconds, 1200, 5500, 1, 1) * 0.3)
def moth_alert_a(r):
    return room(mix(wings(r, 0.75, 12, 600, 3800, 0.8, 0.12), _paper(r, 0.6) * 0.3), 0.3, 0.12)
def moth_attack_a(r):
    return room(mix(wings(r, 0.2, 4, 700, 4500, 0.7, 0.3), (_paper(r, 0.1, 1), 0.14, 0.9)), 0.3, 0.1)
def moth_hurt_a(r):
    return room(mix(_tear(r, 0.17), (wings(r, 0.12, 3, 700, 4000, 0.8, 0.1), 0.12, 0.5)), 0.3, 0.1)
def moth_death_a(r):
    return room(mix(row(r, 7, 0.075, lambda r, i: wings(r, 0.07 + 0.012 * i, 1, 600, 3600 - 300 * i, 0.8, 0.15), 0.6, 0.25), (_paper(r, 0.4, 0.8), 0.5, 0.45)), 0.4, 0.14)


def moth_alert_b(r):
    return room(mix(wings(r, 0.9, 4, 120, 1500, 0.4, 1.3), (_paper(r, 0.8, 1), 0.05, 0.4)), 0.7, 0.18, 2800)
def moth_attack_b(r):
    return room(mix(wings(r, 0.24, 1, 140, 1900, 0.4, 1.6), (struck(r, "wood", 260, 0.08, 0.7), 0.12, 0.6), (_paper(r, 0.16, 1), 0.1, 0.8)), 0.6, 0.16)
def moth_hurt_b(r):
    return room(mix(_tear(r, 0.32, 55, 150), thump(r, 130, 0.12, 0.4) * 0.7), 0.6, 0.16)
def moth_death_b(r):
    dust = filtered(r.standard_normal(samples(0.7)), 500, 3000, 1) * envelope(samples(0.7), 0.05, 0.6) * 0.3
    return room(mix(_tear(r, 0.5, 130, 35), wings(r, 0.6, 2, 110, 1200, 0.5, 1) * 0.6, (dust, 0.5, 1), (fall(r, 90, 0.2), 0.58, 0.5)), 0.7, 0.18, 2600)


def moth_alert_c(r):
    return room(mix(wings(r, 0.8, 9, 900, 4200, 0.6, 0) * 0.6, _whisper(r, 1.0) * 0.8, (struck(r, "glass", 1320, 0.6, 0.2), 0.05, 0.12)), 1.4, 0.34)
def moth_attack_c(r):
    return room(mix(omen(_whisper(r, 0.22, (1, 0.8, 0.1)), 0.1, 0.6), (_tear(r, 0.12, 200, 400), 0.12, 0.8)), 0.9, 0.26)
def moth_hurt_c(r):
    return room(mix(voice(r, (720, 940, 600), 0.22, 0.12, (0.4, 0.9, 0.3), (1, 0.7, 0.1), rough=0.1, breath=1.1, voiced=0.35), _tear(r, 0.16, 180, 320) * 0.7), 1.0, 0.3)
def moth_death_c(r):
    # The sheets fly away one by one and what was written goes with them.
    leaves = row(r, 6, 0.13, lambda r, i: whoosh(r, 0.17, 700, 3500 - 350 * i) * 0.7 + fit(_paper(r, 0.17, 0.7), 0.17) * 0.5, 0.5, 0.35)
    return room(mix(leaves, (_whisper(r, 1.0, (0.9, 0.6, 0.05)), 0.02, 0.8)), 1.6, 0.38, 3200)


# --- horse -----------------------------------------------------------------------

horse_1 = beast(tract=0.38, rough=0.15, breath=0.3, tense=0.75, shape=(1.2, 1.1))
horse_2 = beast(tract=0.5, rough=0.55, breath=0.5, tense=0.95, sub=0.4, drive=2.4)
horse_3 = beast(tract=0.42, rough=0.1, breath=0.4, tense=0.5)


def _snort(r, seconds, tract=0.4, flap=(26, 0.8)): return air(r, seconds, tract, (0.4, 0.8, 0.3), (1, 0.8, 0.1), flap, 0.3)
def horse_alert_a(r):
    return room(mix(horse_1(r, (520, 980, 900, 640, 380), 0.95, mouth=(0.3, 0.9, 0.8, 0.6, 0.2), loud=(0.7, 1, 0.9, 0.8, 0.3), shake=(11, 0.06, 0.5)), (_snort(r, 0.35), 0.93, 0.4)), 0.6, 0.16)
def horse_attack_a(r):
    return room(mix(horse_1(r, (780, 1250, 900), 0.24, mouth=(0.4, 1, 0.5), rough=0.4), (hoof(r, 460), 0.2, 0.9), (hoof(r, 410), 0.29, 0.6)), 0.4, 0.14)
def horse_hurt_a(r):
    return room(horse_1(r, (900, 1350, 1200, 780), 0.29, mouth=(0.5, 1, 0.9, 0.3), loud=(1, 1, 0.8, 0.2), rough=0.22, crack=0.06), 0.5, 0.14)
def horse_death_a(r):
    return room(mix(horse_1(r, (820, 700, 420, 190, 110), 0.85, mouth=(0.8, 0.7, 0.5, 0.2, 0.1), loud=(1, 0.8, 0.6, 0.4, 0.05), shake=(8, 0.07, 0.4), rough=(0.15, 0.3, 0.6)), (_snort(r, 0.5, 0.4, (18, 0.7)), 0.78, 0.4)), 0.6, 0.16)


def horse_alert_b(r):
    return room(mix(_snort(r, 0.45, 0.5, (19, 0.85)), (horse_2(r, (85, 135, 105), 0.6, mouth=(0.2, 0.7, 0.2), loud=(0.6, 1, 0.2), shake=(13, 0.05, 0.6)), 0.4, 1), (hoof(r, 270, 1.2), 0.98, 1)), 0.7, 0.18)
def horse_attack_b(r):
    return room(mix(horse_2(r, (260, 560, 380), 0.32, mouth=(0.4, 1, 0.5)), (hoof(r, 250, 1.3), 0.24, 1.1), (struck(r, "iron", 620, 0.16, 0.8), 0.245, 0.3)), 0.6, 0.18)
def horse_hurt_b(r):
    return room(horse_2(r, (420, 760, 640, 300), 0.36, mouth=(0.5, 1, 0.9, 0.3), loud=(1, 1, 0.8, 0.2), crack=0.25), 0.6, 0.16)
def horse_death_b(r):
    return room(mix(horse_2(r, (640, 520, 240, 95, 60), 1.0, mouth=(1, 0.8, 0.5, 0.2, 0.1), loud=(1, 0.9, 0.7, 0.4, 0.1), crack=0.12), (fall(r, 40, 0.5), 0.85, 1.1), (_snort(r, 0.4, 0.5, (13, 0.8)), 1.02, 0.4)), 0.8, 0.2)


def horse_alert_c(r):
    neigh = mix(horse_3(r, (430, 700, 830, 560, 330), 1.0, mouth=(0.2, 0.7, 0.8, 0.5, 0.1), loud=(0.6, 1, 1, 0.7, 0.1), shake=(8, 0.09, 0.4)),
                (horse_3(r, (610, 990, 1170, 790, 470), 0.95, mouth=(0.2, 0.6, 0.6, 0.1), loud=(0.5, 1, 0.8, 0.1), shake=(9, 0.09, 0.4)), 0.06, 0.5))
    return room(hollow(neigh, 165, 0.45), 1.8, 0.4, 2800)
def horse_attack_c(r):
    return room(omen(mix(warped(horse_3(r, (560, 1050, 700), 0.24, mouth=(0.4, 1, 0.3), rough=0.35), 190, 0.45), (struck(r, "bronze", 240, 0.4, 0.5), 0.15, 0.5), (hoof(r, 340), 0.15, 0.9)), 0.12, 0.5), 1.1, 0.28)
def horse_hurt_c(r):
    return room(hollow(warped(horse_3(r, (980, 1300, 720), 0.3, mouth=(0.6, 1, 0.3), loud=(1, 0.9, 0.2), rough=0.2), 190, 0.45), 165, 0.4), 1.2, 0.3)
def horse_death_c(r):
    steps = row(r, 4, 0.2, lambda r, i: hoof(r, 380 - 40 * i, 0.7), 0.7, 0.1)
    return room(mix(hollow(horse_3(r, (860, 680, 400, 210), 0.95, mouth=(0.8, 0.5, 0.2, 0), loud=(1, 0.7, 0.4, 0.05), breath=0.7, shake=(6, 0.1, 0.4)), 165, 0.5), (steps, 0.4, 0.4)), 1.9, 0.42, 2400)


# --- the list --------------------------------------------------------------------

INDIVIDUALS = {
    "wolf": ("Lobo de verdad", "Enorme, pecho hondo", "Aullido del otro lado"),
    "dog": ("Mastín, ladridos secos", "Hueco como una cripta", "Brasas en la garganta"),
    "fox": ("Gañido corto y agudo", "Grito desgarrado", "Risa que no es risa"),
    "bear": ("Resopla y gime", "Rugido a boca llena", "Viejo como la cueva"),
    "boar": ("Gruñido y chillido", "Colmillos y pecho enorme", "Ahogado en el fango"),
    "deer": ("Berrea ronca", "Macho viejo, a golpes", "Silbido entre la niebla"),
    "goat": ("Balido tembloroso", "Macho viejo, cuernos", "Casi grita una persona"),
    "hare": ("Mínima, con patadas", "Gruñe y rechina", "Llora como un niño"),
    "rat": ("Chirridos sueltos", "Rata gorda y ronca", "Un nudo de ratas"),
    "bat": ("Chasquidos y alas", "Grande, alas de cuero", "Ecos que se alejan"),
    "crow": ("Graznido áspero", "Cuervo grande y grave", "Imita una voz humana"),
    "snake": ("Siseo limpio", "Enorme, gruñe y arrastra", "Cascabel y susurros"),
    "spider": ("Patas secas y roce", "Pesada, mandíbulas húmedas", "Hilos tensos y cristal"),
    "crab": ("Pinzas y burbujas", "Roca que camina", "Caracola de bronce"),
    "moth": ("Aleteo de papel", "Pergamino grande y tieso", "Páginas que susurran"),
    "horse": ("Relincho y resoplido", "Caballo de guerra", "Relincho hueco y doble"),
}
# In a fight they step on each other: the tail of the room is cut in time.
LONGEST = {"alert": 1.7, "attack": 0.55, "hurt": 0.6, "death": 1.6}


def _version(name, what):
    cry = globals()[name]
    return lambda r: tame(fit(cry(r), LONGEST[what], 0.3))


VERSIONS = {
    "%s_%s" % (animal, what): {letter: (label, _version("%s_%s_%s" % (animal, what, letter.lower()), what)) for letter, label in zip("ABC", labels)}
    for animal, labels in INDIVIDUALS.items() for what in LONGEST
}
