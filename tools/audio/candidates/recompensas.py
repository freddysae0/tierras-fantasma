"""Versions of the family recompensas: loot, quests and growing.

A ladder that can be heard: a common thing is only matter, an uncommon one
brings one note, a rare one a rising phrase, an epic one stops the world; and
going up a level is above everything. A is strings (lute, harp), B is bells and
parchment, C is horns, dulcimer and drums.
"""
from candidates.kit import *
from synth import chime, choir, dulcimer, flute, frame_drum, frame_tap, harp, horn, lute, tabor, viol, war_drum

# --- tools ----------------------------------------------------------------------

# The theme of the Veil: (note, beat it enters, beats it lasts).
VEIL = ((62, 0, 1), (69, 1, 1.5), (67, 2.5, .5), (65, 3, .5), (67, 3.5, .5), (69, 4, 4))


def layers(*parts, end=None):
    """Each part, (sound, second, volume), at the same height before its volume. end cuts it, fading."""
    out = mix(*[(x / (np.abs(x).max() + 1e-9), at, volume) for x, at, volume in parts])
    return out if end is None else fit(out, end, end * 0.45)


def puff(r, seconds, low, high, up=0.2, down=0.6):
    """Noise that comes and goes; up and down, as parts of its length."""
    n = samples(seconds)
    return synth.noise(n, r, low, high) * envelope(n, seconds * up, seconds * down)


def dab(r, seconds, low, high):
    """Something soft that lands: noise that only falls."""
    n = samples(seconds)
    return synth.noise(n, r, low, high) * decay(n, seconds) * envelope(n, 0.001, seconds / 3)


def paper(r, seconds, creases=10, low=700, high=5200, strokes=1):
    """Parchment that moves: it rubs and its creases snap."""
    return layers((rub(r, seconds, low, high, strokes, 0.6), 0, 0.8), (crackle(r, seconds, creases, low * 1.4, high * 1.2, 1), 0, 0.7))


def quill(r, seconds, strokes=1):
    """A pen that scratches the parchment on a table."""
    return layers((rub(r, seconds, 1600, 6000, strokes, 0.85), 0, 1), (rub(r, seconds, 300, 1100, strokes, 0.4), 0, 0.35))


def wood(r, f, seconds=0.08, hard=0.35):
    return layers((struck(r, "wood", f * r.uniform(0.96, 1.04), seconds, hard), 0, 1), (thump(r, f * 0.4, min(0.08, seconds), 0.4), 0, 0.45))


def buckle(r, seconds=0.12):
    return layers((struck(r, "iron", r.uniform(1700, 2000), seconds, 0.5), 0, 1), (struck(r, "iron", r.uniform(2300, 2600), seconds * 0.7, 0.4), 0.028, 0.5))


def coin(r, seconds=0.3):
    """Silver: a small disc, each of its notes split in two that beat."""
    n = samples(seconds)
    t = np.arange(n) / SR
    f = r.uniform(2300, 3300)
    x = sum(loud * np.sin(2 * np.pi * f * ratio * r.uniform(0.99, 1.01) * t + r.random() * 6) * decay(n, seconds * lasts)
            for ratio, loud, lasts in ((1, .8, 1), (1.012, .5, .9), (2.07, .7, .6), (2.09, .4, .5), (3.4, .35, .3)))
    return (x + synth.noise(n, r, 1500, 9000) * decay(n, 0.012)) * envelope(n, 0.0006, 0.04)


def coins(r, when, seconds=0.3):
    return layers(*[(coin(r, seconds * r.uniform(0.7, 1.1)), max(0, at + r.uniform(-0.008, 0.008)), r.uniform(0.5, 1)) for at in when])


def stamp(r):
    """The seal that goes into the warm wax: weight, table and something sticky."""
    return layers((thump(r, 95, 0.22, 0.5), 0, 1), (struck(r, "wood", 260, 0.12, 0.2), 0, 0.6), (rub(r, 0.12, 400, 1800, 1, 0.8), 0.05, 0.3))


def play(r, instrument, line, seconds, end):
    """line = (note, second, volume), ...; it dies away before end."""
    return fit(notes(r, instrument, line, seconds), end, end * 0.45)


def run(first, gap, *pitches, grow=0.0):
    """Notes one after another, evenly: a line for play()."""
    return tuple((m, first + i * gap, 0.8 + grow * i) for i, m in enumerate(pitches))


def chord(r, instrument, pitches, seconds, end):
    return play(r, instrument, tuple((m, 0.012 * i, 0.8) for i, m in enumerate(pitches)), seconds, end)


def veil(r, instrument, beat, up=0, last=None, end=None):
    """The theme of the Veil with an instrument that holds its notes, or that plucks them."""
    parts = [(instrument(midi_hz(m + up), (last if last and i == 5 else length * beat) * 0.95, r), at * beat, 0.8 + 0.04 * i)
             for i, (m, at, length) in enumerate(VEIL)]
    out = mix(*parts)
    return out if end is None else fit(out, end, end * 0.3)


def ring(r, note, end, lasts=2.5):
    return fit(synth.bell(midi_hz(note), 0.3, r, lasts), end, end * 0.55)


def dust(r, seconds, count=14, material="glass", low=1500, high=3200):
    """Little lights: tiny pieces that ring, each in its own place."""
    return grains(r, seconds, count, lambda r: struck(r, material, r.uniform(low, high), r.uniform(0.08, 0.25), 0.15), 1, 0.6)


def flame(r, seconds):
    """A flame that catches: air that rises and embers."""
    return layers((whoosh(r, seconds, 200, 1500, 0.3), 0, 1), (crackle(r, seconds, int(seconds * 40), 900, 5500, 1), 0, 0.5))


def rings(r, seconds, count=30, low=1200, high=2600, bunch=1.2):
    """Mail: many little iron rings that fall one over another."""
    return grains(r, seconds, count, lambda r: struck(r, "iron", r.uniform(low, high), r.uniform(0.03, 0.07), 0.4), bunch, 0.5)


def tear(r, seconds):
    """Cloth that rips: its threads give way one after another."""
    return layers((crackle(r, seconds, int(seconds * 260), 800, 5500, 0.8), 0, 1), (puff(r, seconds, 500, 3000, 0.3, 0.3), 0, 0.4))


def gulp(r, deep=1.0):
    """A swallow: the throat closes and a bubble goes down."""
    return layers((thump(r, 120 * deep, 0.1, 0.7), 0, 1), (bubble(r, 330 * deep, 0.09), 0.02, 0.8), (bubble(r, 520 * deep, 0.05), 0.07, 0.4), (puff(r, 0.09, 350, 1500, 0.2, 0.6), 0, 0.25))


def bite(r, seconds=0.16, dry=1.0):
    """A mouthful: the crust breaks and gives way."""
    return layers((crackle(r, seconds, int(26 * dry), 500, 3500, 1.8), 0, 1), (dab(r, seconds, 200, 1500), 0, 0.5), (thump(r, 150, 0.08, 0.7), 0, 0.5))


def cork(r):
    return layers((squeak(r, (500, 800), 0.07, 0.2), 0, 0.3), (struck(r, "hollow_wood", 480, 0.07, 0.3), 0.06, 1), (dab(r, 0.04, 300, 1800), 0.06, 0.7))


VERSIONS = {
    # --- loot ------------------------------------------------------------------------
    "loot_open": {
        "A": ("Tirón de tela y hebilla", lambda r: layers((dab(r, 0.04, 400, 2600), 0, 0.6), (rub(r, 0.2, 450, 3200, 2, 0.3), 0, 0.9), (thump(r, 130, 0.1, 0.7), 0.17, 0.7), (buckle(r, 0.14), 0.18, 0.7))),
        "B": ("Cofrecillo de madera", lambda r: layers((struck(r, "iron", 1000, 0.06, 0.5), 0, 0.6), (wood(r, 290, 0.09), 0.03, 1), (squeak(r, (300, 460), 0.18, 0.25), 0.07, 0.35), (wood(r, 400, 0.09, 0.2), 0.25, 0.6))),
        "C": ("Cuero duro y plata", lambda r: layers((rub(r, 0.24, 220, 1700, 2, 0.7), 0, 0.9), (thump(r, 110, 0.12, 0.3), 0, 0.8), (coins(r, (0.1, 0.15, 0.2), 0.18), 0.02, 0.45))),
    },
    "loot_item": {
        "A": ("Tela y cuerda tapada", lambda r: layers((dab(r, 0.08, 450, 2800), 0, 0.6), (thump(r, 150, 0.08, 0.7), 0, 0.5), (fit(lute(midi_hz(62), 0.1, r), 0.16, 0.12), 0.015, 1))),
        "B": ("Atrapado en el guante", lambda r: layers((dab(r, 0.05, 400, 3500), 0, 1), (thump(r, 190, 0.08, 0.3), 0, 0.8), (struck(r, "iron", r.uniform(1400, 1600), 0.12, 0.2), 0.03, 0.4))),
        "C": ("Tac de hueso y madera", lambda r: layers((struck(r, "hollow_wood", 410, 0.09, 0.4), 0, 1), (struck(r, "bone", 850, 0.08, 0.3), 0.055, 0.7))),
    },
    "loot_uncommon": {
        "A": ("Chispa y nota de arpa", lambda r: layers((crackle(r, 0.12, 12, 1500, 6500, 2), 0, 0.6), (puff(r, 0.16, 450, 3000, 0.1, 0.7), 0, 0.4), (play(r, harp, ((74, 0, 1), (81, .07, .5)), 0.3, 0.75), 0.04, 0.9))),
        "B": ("Una campanita", lambda r: layers((dab(r, 0.05, 400, 3500), 0, 0.6), (thump(r, 190, 0.08, 0.3), 0, 0.5), (fit(chime(midi_hz(81), 0.2, r), 0.8, 0.5), 0.03, 0.9))),
        "C": ("Salterio y hueso", lambda r: layers((struck(r, "hollow_wood", 410, 0.09, 0.4), 0, 0.7), (play(r, dulcimer, ((69, 0, .8), (74, .08, 1)), 0.3, 0.65), 0.05, 0.9))),
    },
    "loot_rare": {
        "A": ("Arpa que sube", lambda r: layers((puff(r, 0.16, 450, 3000, 0.1, 0.7), 0, 0.3), (play(r, harp, run(0, .075, 62, 69, 74, 78, 81, 86, grow=.05), 0.5, 1.5), 0.02, 1), (dust(r, 0.8, 12), 0.35, 0.18))),
        "B": ("Acero que sale y campanas", lambda r: layers((rub(r, 0.3, 1200, 6000, 1, 0.3), 0, 0.4), (struck(r, "blade", 760, 0.9, 0.4), 0.2, 0.4), (play(r, chime, ((74, 0, .8), (78, .11, .8), (81, .22, 1)), 0.2, 1.2), 0.22, 0.8))),
        "C": ("Salterio y cuerno suave", lambda r: layers((frame_tap(r), 0, 0.5), (play(r, dulcimer, run(0, .06, 62, 66, 69, 74, 78, grow=.05), 0.4, 1.0), 0, 0.9), (play(r, horn, ((62, 0, .8), (69, 0, .7)), 0.7, 0.85), 0.28, 0.5))),
    },
    "loot_epic": {
        "A": ("Silencio y arpa del Velo", lambda r: room(layers((boom(r, 0.5, 58, 600), 0, 1), (puff(r, 0.3, 450, 3000, 0.1, 0.7), 0, 0.3), (veil(r, harp, 0.16, 12, 0.9, 2.2), 0.42, 0.9),
                                                             (choir(midi_hz(50), 1.4, r), 0.75, 0.5), (choir(midi_hz(57), 1.3, r), 0.85, 0.5)), 1.4, 0.25)),
        "B": ("Aire que se traga y gran campana", lambda r: room(layers((swell(puff(r, 0.6, 300, 3500, 0.5, 0.03), 0.8), 0, 0.6), (dab(r, 0.06, 300, 2500), 0, 0.4), (ring(r, 50, 2.4, 3.5), 0.66, 1), (ring(r, 74, 1.8), 0.66, 0.5),
                                                                       *[(choir(midi_hz(m), 1.3, r), 0.68, 0.4) for m in (57, 62, 66)]), 1.2, 0.2)),
        "C": ("Tambor, cuernos y salterio", lambda r: room(layers((war_drum(r), 0, 1), (war_drum(r), 0.2, 0.7), (war_drum(r), 0.62, 1), (play(r, dulcimer, run(0, .05, 50, 57, 62, 66, 69, 74, 78, 81, grow=.03), 0.7, 1.5), 0.22, 0.7),
                                                            *[(horn(midi_hz(m), 1.3, r), 0.62, v) for m, v in ((50, .5), (57, .6), (62, .6), (69, .6))], end=2.4), 0.9, 0.22)),
    },
    # --- money ----------------------------------------------------------------------------
    "money": {
        "A": ("Puñado de plata", lambda r: coins(r, (0, .045, .08, .14, .19, .27), 0.28)),
        "B": ("Bolsa que pesa", lambda r: layers((thump(r, 115, 0.16, 0.6), 0, 1), (rub(r, 0.2, 250, 1700, 1, 0.5), 0, 0.5), (grains(r, 0.3, 16, lambda r: coin(r, 0.08), 1.5), 0.005, 0.7))),
        "C": ("Contadas sobre la mesa", lambda r: layers(*[(layers((coin(r, 0.16), 0, 0.7), (wood(r, 420, 0.07), 0, 0.9)), at + r.uniform(0, 0.012), v) for at, v in ((0, .8), (.13, .85), (.26, 1), (.36, .7))])),
    },
    "money_spend": {
        "A": ("Se deslizan y se van", lambda r: layers((rub(r, 0.3, 500, 3200, 1, 0.7), 0, 0.8), (coins(r, (0, .06, .14), 0.2), 0, 0.7))),
        "B": ("Sale de la bolsa", lambda r: layers((rub(r, 0.16, 250, 1700, 2, 0.5), 0, 0.9), (coin(r, 0.1), 0.05, 0.4), (coin(r, 0.22), 0.2, 0.6), (dab(r, 0.08, 300, 2200), 0.2, 0.7))),
        "C": ("Golpe en el mostrador", lambda r: layers((thump(r, 130, 0.12, 0.3), 0, 0.8), (wood(r, 240, 0.13, 0.5), 0, 1), (coins(r, (0, .015, .05), 0.22), 0, 0.5))),
    },
    # --- quests ----------------------------------------------------------------------------
    "quest_accept": {
        "A": ("Pergamino y laúd", lambda r: layers((dab(r, 0.04, 600, 4000), 0, 0.4), (paper(r, 0.28, 14), 0, 0.6), (play(r, lute, ((62, 0, .8), (69, .15, 1)), 0.5, 0.9), 0.17, 0.9))),
        "B": ("Firma y sello", lambda r: layers((quill(r, 0.26, 3), 0, 0.6), (stamp(r), 0.34, 1), (fit(chime(midi_hz(74), 0.2, r), 0.7, 0.5), 0.4, 0.4))),
        "C": ("Cuerno que te envía", lambda r: room(layers((frame_drum(r), 0, 0.7), (play(r, horn, ((57, 0, .7), (62, .2, 1)), 0.42, 0.8), 0.02, 0.9), (frame_drum(r), 0.22, 0.6)), 0.9, 0.22)),
    },
    "quest_progress": {
        "A": ("Dos cuerdas de laúd", lambda r: layers((wood(r, 420, 0.06), 0, 0.4), (play(r, lute, ((69, 0, .8), (74, .08, 1)), 0.25, 0.5), 0, 0.9))),
        "B": ("Pluma que tacha", lambda r: layers((quill(r, 0.14), 0, 0.8), (fit(chime(midi_hz(81), 0.2, r), 0.45, 0.35), 0.1, 0.5))),
        "C": ("Paso y salterio", lambda r: layers((frame_tap(r), 0, 0.9), (thump(r, 130, 0.12, 0.4), 0, 0.6), (play(r, dulcimer, ((62, 0, .8),), 0.25, 0.45), 0.01, 0.7))),
    },
    "quest_ready": {
        "A": ("Laúd que pregunta", lambda r: play(r, lute, ((62, 0, .7), (69, .11, .8), (67, .22, .8), (74, .36, 1)), 0.5, 1.1)),
        "B": ("Pluma y dos campanas", lambda r: layers((quill(r, 0.12), 0, 0.5), (ring(r, 69, 0.8, 2.0), 0.08, 0.8), (ring(r, 74, 1.0, 2.2), 0.3, 1))),
        "C": ("Tamboril y salterio", lambda r: layers((tabor(r), 0, 0.6), (tabor(r), 0.13, 0.4), (tabor(r), 0.26, 0.7), (play(r, dulcimer, ((62, 0, .8), (66, .13, .8), (69, .26, 1), (74, .26, .7)), 0.4, 0.95), 0, 0.9))),
    },
    "quest_done": {
        "A": ("Laúd, flauta y plata", lambda r: layers((play(r, lute, run(0, .09, 50, 57, 62, 66, grow=.05), 0.9, 1.8), 0, 1), (play(r, flute, ((74, 0, .8), (78, .18, .8), (81, .36, 1)), 0.5, 1.2), 0.36, 0.5), (coins(r, (0, .06, .1, .18), 0.25), 0.4, 0.2))),
        "B": ("Campanas y coro cálido", lambda r: room(layers((stamp(r), 0, 0.8), (ring(r, 62, 1.7), 0.02, 0.8), (ring(r, 69, 1.5), 0.2, 0.6), (ring(r, 78, 1.3), 0.38, 0.5), *[(choir(midi_hz(m), 0.9, r), 0.2, 0.4) for m in (50, 57, 62, 66)]), 1.0, 0.2)),
        "C": ("Cuernos de vuelta a casa", lambda r: room(layers((war_drum(r), 0, 0.7), (play(r, horn, ((57, 0, .7), (62, .16, .8)), 0.2, 0.5), 0, 0.7), *[(horn(midi_hz(m), 0.95, r), 0.36, 0.55) for m in (50, 57, 62, 66)], (war_drum(r), 0.36, 0.9),
                                                          (play(r, dulcimer, run(0, .07, 62, 66, 69, 74), 0.6, 1.2), 0.36, 0.6), end=1.9), 0.9, 0.22)),
    },
    "quest_fail": {
        "A": ("Cuerda que se afloja", lambda r: layers((thump(r, 100, 0.14, 0.7), 0, 0.5), (faster(play(r, lute, ((57, 0, .9), (62, .02, .8)), 0.7, 0.95), (1, 1, 0.86, 0.72)), 0, 1))),
        "B": ("Pergamino roto", lambda r: layers((crackle(r, 0.3, 75, 900, 6000, 0.8), 0, 0.8), (paper(r, 0.3, 8), 0, 0.4), (ring(r, 50, 1.1, 2.0), 0.3, 0.8))),
        "C": ("Viola y tambor flojo", lambda r: layers((thump(r, 75, 0.35, 0.8), 0, 1), (play(r, viol, ((53, 0, .9), (50, .38, .9)), 0.4, 1.1), 0.02, 0.8), (thump(r, 68, 0.35, 0.9), 0.4, 0.7))),
    },
    # --- growing ------------------------------------------------------------------------------
    "xp_gain": {
        "A": ("Aliento con arpa", lambda r: layers((puff(r, 0.32, 600, 2800, 0.2, 0.6), 0, 0.7), (play(r, harp, ((74, 0, 1),), 0.1, 0.38), 0.03, 0.5))),
        "B": ("Polvo de luz", lambda r: layers((dust(r, 0.32, 12, "glass", 1300, 2600), 0, 0.8), (puff(r, 0.25, 1200, 4500, 0.1, 0.7), 0, 0.4))),
        "C": ("Calor en el pecho", lambda r: layers((thump(r, 120, 0.2, 1.0), 0, 0.5), (fit(choir(midi_hz(57), 0.12, r), 0.42, 0.25), 0, 0.9))),
    },
    "level_up": {
        "A": ("Cuernos, coro y campanas", lambda r: room(layers((war_drum(r), 0, 0.8), (veil(r, horn, 0.27, 0, 1.7), 0, 1), (veil(r, horn, 0.27, -12, 1.7), 0, 0.4), (war_drum(r), 0.81, 0.6), (war_drum(r), 1.08, 1.0),
                                                                *[(choir(midi_hz(m), 1.9, r), 1.08, 0.5) for m in (50, 57, 62, 66)], (ring(r, 62, 2.4, 3.5), 1.08, 0.7), (ring(r, 74, 2.0, 3.0), 1.35, 0.4)), 1.6, 0.2)),
        "B": ("Arpa y flauta que se elevan", lambda r: room(layers((play(r, harp, run(0, .045, 38, 45, 50, 57, 62), 1.0, 2.0), 0, 0.7), (veil(r, flute, 0.3, 12, 1.4), 0.1, 0.7), (veil(r, harp, 0.3, 0, 1.6), 0.1, 0.7),
                                                                   (play(r, harp, run(0, .06, 62, 66, 69, 74, 78, 81, 86), 0.9, 2.0), 1.3, 0.7), *[(choir(midi_hz(m), 1.6, r), 0.9, 0.45) for m in (50, 57, 66, 69)], (dust(r, 1.6, 22), 1.35, 0.12)), 2.0, 0.3)),
        "C": ("Fiesta de campanas y salterio", lambda r: room(layers((veil(r, dulcimer, 0.2, 0, 1.6), 0, 1), (veil(r, dulcimer, 0.2, 12, 1.6), 0, 0.5), *[(frame_drum(r), i * 0.2, v) for i, v in ((0, .7), (1, .4), (2, .5), (3, .6), (4, .9))],
                                                               *[(fit(viol(midi_hz(m), 1.7, r), 1.88, 1.0), 0.8, 0.35) for m in (50, 57, 62, 66)], *[(ring(r, m, 1.8), 0.8 + i * 0.2, 0.45) for i, m in enumerate((74, 69, 66, 62, 69, 74))],
                                                               *[(tabor(r), 0.8 + i * 0.1, v) for i, v in ((2, .25), (3, .25), (4, .4), (6, .25), (7, .25), (8, .5))], end=3.6), 0.9, 0.22)),
    },
    "talent_learn": {
        "A": ("Runa de piedra que encaja", lambda r: layers((struck(r, "stone", 600, 0.05, 0.3), 0, 0.35), (rub(r, 0.3, 150, 1500, 1, 0.9), 0, 0.7), (struck(r, "stone", 420, 0.18, 0.6), 0.28, 1), (thump(r, 85, 0.2, 0.4), 0.28, 0.9), (play(r, harp, ((62, 0, .9), (69, .03, .8), (74, .06, .8)), 0.5, 0.9), 0.31, 0.6))),
        "B": ("Llave que gira", lambda r: layers(*[(struck(r, "iron", f, 0.09, 0.6), at, v) for f, at, v in ((1100, 0, .5), (900, .09, .6), (700, .2, .9))], (thump(r, 130, 0.14, 0.3), 0.2, 0.8), (ring(r, 74, 0.9, 2.0), 0.22, 0.7))),
        "C": ("Marca al rojo", lambda r: room(layers((thump(r, 90, 0.2, 0.3), 0, 1), (struck(r, "bone", 700, 0.1, 0.5), 0, 0.6), (hiss(r, 0.6, 1500, 5500), 0.0, 0.4), (crackle(r, 0.6, 24, 800, 5000), 0.03, 0.5), (play(r, horn, ((50, 0, .8), (57, 0, .8)), 0.6, 0.75), 0.15, 0.6)), 0.9, 0.22)),
    },
    "spell_learn": {
        "A": ("Página que prende", lambda r: layers((paper(r, 0.24, 10), 0, 0.7), (flame(r, 0.6), 0.2, 0.7), (play(r, harp, run(0, .07, 62, 69, 74, 77, 81), 0.5, 1.1), 0.32, 0.7))),
        "B": ("La pluma escribe sola", lambda r: layers((quill(r, 0.55, 6), 0, 0.6), (dust(r, 0.8, 16), 0.25, 0.3), (play(r, chime, ((69, 0, .8), (74, .14, .8), (81, .28, .8)), 0.2, 0.95), 0.42, 0.6))),
        "C": ("Libro que respira", lambda r: room(layers((thump(r, 90, 0.25, 0.5), 0, 0.9), (dab(r, 0.1, 250, 2200), 0, 0.6), (puff(r, 0.8, 500, 2200, 0.4, 0.5), 0.05, 0.4), (choir(midi_hz(57), 0.6, r), 0.12, 0.6), (choir(midi_hz(62), 0.5, r), 0.25, 0.6)), 0.9, 0.25)),
    },
    "achievement": {
        "A": ("Laúd y arpa con brío", lambda r: layers((frame_drum(r), 0, 0.6), (chord(r, lute, (55, 62, 67), 0.5, 0.7), 0, 0.8), (chord(r, lute, (55, 62, 67), 0.4, 0.6), 0.16, 0.6), (chord(r, lute, (55, 62, 67, 71, 74), 0.9, 1.5), 0.36, 1), (frame_drum(r), 0.36, 0.9),
                                                       (play(r, harp, run(0, .05, 67, 71, 74, 79, 83), 0.7, 1.4), 0.38, 0.6))),
        "B": ("Repique de torre", lambda r: room(layers(*[(ring(r, m, 1.5, 2.6), i * 0.15, 0.7 + 0.08 * i) for i, m in enumerate((79, 74, 71, 67))], (ring(r, 55, 1.6, 3.0), 0.45, 0.8)), 1.0, 0.2)),
        "C": ("Escudos y cuernos", lambda r: room(layers(*[(layers((struck(r, "iron", 450, 0.25, 0.5), 0, 0.5), (thump(r, 95, 0.22, 0.3), 0, 1)), at, v) for at, v in ((0, .7), (.18, .7), (.36, 1))], (play(r, horn, ((62, 0, .8), (67, .18, .9)), 0.2, 0.42), 0, 0.6),
                                                    *[(horn(midi_hz(m), 0.95, r), 0.36, 0.55) for m in (55, 62, 71, 74)], (war_drum(r), 0.36, 0.7)), 0.9, 0.22)),
    },
    "reputation_up": {
        "A": ("Reverencia de violas", lambda r: layers((puff(r, 0.25, 300, 1800, 0.15, 0.6), 0, 0.3), (play(r, viol, ((55, 0, .8), (62, 0, .8), (57, .3, .8), (66, .3, .9)), 0.4, 1.05), 0, 0.9))),
        "B": ("Sello y campana sobria", lambda r: layers((stamp(r), 0, 1), (paper(r, 0.2, 7), 0.1, 0.25), (ring(r, 62, 1.2, 2.4), 0.14, 0.7))),
        "C": ("Bastón de heraldo", lambda r: room(layers((wood(r, 200, 0.18, 0.5), 0, 1), (wood(r, 200, 0.18, 0.5), 0.2, 0.9), (play(r, horn, ((57, 0, .9), (62, 0, .9)), 0.6, 0.75), 0.24, 0.5)), 0.9, 0.22)),
    },
    "zone_discover": {
        "A": ("Flauta en la cumbre", lambda r: room(layers((frame_drum(r), 0, 0.5), (puff(r, 2.0, 250, 1500, 0.25, 0.6), 0, 0.35), (play(r, harp, run(0, .06, 50, 57, 62, 69), 0.8, 1.6), 0, 0.7), (play(r, flute, ((69, 0, .8), (74, .3, .9), (81, .6, 1)), 0.65, 1.5), 0.25, 0.7)), 1.6, 0.3)),
        "B": ("Campana lejana y coro", lambda r: room(layers((ring(r, 57, 2.0, 3.5), 0, 0.8), (ring(r, 69, 1.6, 3.0), 0.3, 0.5), *[(choir(midi_hz(m), 1.2, r), 0.15 + 0.12 * i, 0.5) for i, m in enumerate((50, 57, 62, 69))]), 1.8, 0.35)),
        "C": ("Cuerno de valle a valle", lambda r: room(layers((play(r, horn, ((50, 0, .7), (57, .25, .8), (62, .5, 1)), 0.75, 1.35), 0, 1), (synth.filtered(play(r, horn, ((57, 0, .8), (62, .25, .8)), 0.5, 0.8), 100, 1100), 1.05, 0.35)), 1.8, 0.4)),
    },
    # --- wearing ----------------------------------------------------------------------------------
    "equip_cloth": {
        "A": ("Capa sobre los hombros", lambda r: layers((whoosh(r, 0.32, 250, 1500, 0.35), 0, 1), (dab(r, 0.1, 200, 1300), 0.18, 0.7))),
        "B": ("Lino que se ajusta", lambda r: layers((dab(r, 0.03, 700, 3500), 0, 0.5), (rub(r, 0.14, 900, 4500, 1, 0.1), 0, 0.8), (rub(r, 0.12, 700, 3800, 1, 0.1), 0.17, 1))),
        "C": ("Lana y lazo prieto", lambda r: layers((rub(r, 0.2, 180, 1200, 1, 0.3), 0, 1), (squeak(r, (330, 520), 0.09, 0.2, 0.9), 0.15, 0.3), (thump(r, 140, 0.09, 0.6), 0.23, 0.8))),
    },
    "equip_leather": {
        "A": ("Correa y hebilla", lambda r: layers((rub(r, 0.2, 280, 2000, 1, 0.6), 0, 0.9), (dab(r, 0.03, 300, 2000), 0, 0.5), (buckle(r), 0.19, 0.8), (thump(r, 140, 0.09, 0.4), 0.2, 0.6))),
        "B": ("Cuero nuevo que cruje", lambda r: layers((squeak(r, (240, 330), 0.18, 0.35, 0.9), 0, 0.7), (squeak(r, (310, 230), 0.15, 0.35, 0.9), 0.18, 0.6), (rub(r, 0.34, 250, 1500, 2, 0.6), 0, 0.6))),
        "C": ("Palmada en el peto", lambda r: layers((thump(r, 115, 0.14, 0.2), 0, 1), (dab(r, 0.06, 400, 3000), 0, 0.8), (rub(r, 0.22, 250, 1700, 1, 0.5), 0.08, 0.5))),
    },
    "equip_mail": {
        "A": ("Anillas que caen", lambda r: layers((rings(r, 0.42, 44), 0, 1), (thump(r, 120, 0.12, 0.7), 0.02, 0.5))),
        "B": ("Cota pesada y cinto", lambda r: layers((rings(r, 0.24, 26, 800, 1700), 0, 0.8), (thump(r, 90, 0.16, 0.5), 0.2, 1), (rings(r, 0.16, 14, 800, 1700, 2), 0.2, 0.7), (buckle(r, 0.09), 0.36, 0.5))),
        "C": ("Dos sacudidas", lambda r: layers((rings(r, 0.13, 20, 1500, 2900, 1.6), 0, 0.8), (rings(r, 0.2, 26, 1500, 2900, 1.6), 0.17, 1), (puff(r, 0.35, 300, 1500, 0.1, 0.6), 0, 0.3))),
    },
    "equip_plate": {
        "A": ("Peto que encaja", lambda r: layers((struck(r, "iron", 520, 0.2, 0.4), 0, 0.5), (thump(r, 85, 0.2, 0.3), 0.14, 1), (struck(r, "iron", 360, 0.4, 0.5), 0.14, 0.8), (struck(r, "iron", 1200, 0.07, 0.5), 0.27, 0.35))),
        "B": ("Láminas una a una", lambda r: layers(*[(struck(r, "iron", f, 0.14, 0.5), at, v) for f, at, v in ((900, 0, .6), (780, .08, .7), (660, .16, .8), (520, .25, 1))], (rub(r, 0.3, 700, 3500, 1, 0.6), 0, 0.35), (thump(r, 120, 0.12, 0.4), 0.25, 0.7))),
        "C": ("Guantelete contra el pecho", lambda r: layers((struck(r, "iron", 300, 0.3, 0.8), 0, 0.8), (thump(r, 78, 0.24, 0.2), 0, 1), (rub(r, 0.25, 250, 1600, 1, 0.6), 0.1, 0.4), (struck(r, "iron", 430, 0.2, 0.3), 0.22, 0.4))),
    },
    "equip_weapon": {
        "A": ("Hoja que sale de la vaina", lambda r: layers((rub(r, 0.24, 1300, 6000, 1, 0.3), 0, 0.7), (dab(r, 0.03, 300, 2000), 0, 0.4), (struck(r, "blade", 700, 0.4, 0.4), 0.18, 0.5))),
        "B": ("Agarre firme de cuero", lambda r: layers((thump(r, 150, 0.09, 0.3), 0, 0.9), (rub(r, 0.16, 300, 1900, 1, 0.7), 0.03, 0.8), (whoosh(r, 0.24, 350, 1800, 0.6), 0.15, 0.8))),
        "C": ("Hierro pesado al hombro", lambda r: layers((rub(r, 0.2, 350, 2300, 1, 0.9), 0, 0.6), (struck(r, "iron", 450, 0.28, 0.4), 0.16, 0.8), (thump(r, 90, 0.18, 0.4), 0.17, 1))),
    },
    "equip_jewel": {
        "A": ("Cadenita que se posa", lambda r: layers((grains(r, 0.22, 16, lambda r: struck(r, "iron", r.uniform(2300, 3400), 0.04, 0.2), 1.3), 0, 0.8), (dab(r, 0.08, 400, 2200), 0.16, 0.5), (coin(r, 0.2), 0.16, 0.4))),
        "B": ("Anillo de cristal fino", lambda r: layers((puff(r, 0.1, 500, 2500, 0.1, 0.7), 0, 0.4), (struck(r, "glass", 1480, 0.35, 0.2), 0.05, 0.8), (struck(r, "iron", 2300, 0.06, 0.3), 0.05, 0.4))),
        "C": ("Estuche y oro", lambda r: layers((wood(r, 560, 0.06), 0, 0.8), (squeak(r, (600, 760), 0.07, 0.15), 0.03, 0.15), (struck(r, "bronze", 1700, 0.3, 0.3), 0.13, 0.7), (rub(r, 0.12, 300, 1600, 1, 0.3), 0.13, 0.3))),
    },
    "unequip": {
        "A": ("Tela que se retira", lambda r: layers((puff(r, 0.2, 350, 2200, 0.08, 0.7), 0, 1), (thump(r, 125, 0.12, 0.8), 0.18, 0.8))),
        "B": ("Hebilla suelta", lambda r: layers((buckle(r, 0.09), 0, 0.7), (rub(r, 0.2, 250, 1800, 1, 0.6), 0.05, 0.9))),
        "C": ("Colgado en la percha", lambda r: layers((rub(r, 0.12, 300, 2000, 1, 0.4), 0, 0.6), (wood(r, 300, 0.12), 0.14, 1), (wood(r, 340, 0.08, 0.2), 0.22, 0.35))),
    },
    "item_broken": {
        "A": ("Hoja que se parte", lambda r: layers((struck(r, "blade", 620, 0.12, 1), 0, 0.9), (dab(r, 0.05, 700, 6000), 0, 0.8), (thump(r, 120, 0.12, 0.2), 0, 0.7), (struck(r, "iron", 950, 0.14, 0.5), 0.24, 0.5), (struck(r, "iron", 1100, 0.1, 0.4), 0.35, 0.3))),
        "B": ("Hierro que se dobla", lambda r: layers((squeak(r, (190, 330), 0.34, 0.4, 1.0), 0, 0.7), (rub(r, 0.34, 400, 2600, 2, 0.9), 0, 0.5), (struck(r, "iron", 310, 0.25, 0.9), 0.33, 0.9), (thump(r, 85, 0.2, 0.3), 0.33, 1))),
        "C": ("Remaches que saltan", lambda r: layers((struck(r, "iron", 700, 0.08, 0.9), 0, 0.9), (struck(r, "iron", 840, 0.07, 0.9), 0.09, 0.8), (tear(r, 0.16), 0.12, 0.5), (grains(r, 0.35, 10, lambda r: struck(r, "iron", r.uniform(1300, 2400), 0.07, 0.5), 1), 0.2, 0.5))),
    },
    "repair": {
        "A": ("Tres martillazos y agua", lambda r: layers(*[(layers((struck(r, "iron", 780, 0.3, 0.9), 0, 0.8), (thump(r, 125, 0.12, 0.2), 0, 1)), at, v) for at, v in ((0, .9), (.2, .8), (.4, 1))], (hiss(r, 0.55, 1200, 5500), 0.55, 0.4))),
        "B": ("Piedra de afilar", lambda r: layers((struck(r, "stone", 700, 0.06, 0.4), 0, 0.4), (rub(r, 0.32, 1100, 5200, 1, 0.7), 0, 0.8), (rub(r, 0.36, 1300, 5800, 1, 0.7), 0.38, 0.9), (struck(r, "blade", 780, 0.45, 0.3), 0.66, 0.35))),
        "C": ("Remache y paño", lambda r: layers(*[(layers((struck(r, "iron", 1250, 0.1, 0.6), 0, 0.7), (wood(r, 260, 0.08), 0, 0.8)), at, 0.8) for at in (0, .11, .22, .33)], (rub(r, 0.4, 500, 2600, 3, 0.1), 0.47, 0.5))),
    },
    # --- using --------------------------------------------------------------------------------------
    "drink_potion": {
        "A": ("Corcho, tragos y cristal", lambda r: layers((cork(r), 0, 1), (gulp(r), 0.24, 0.9), (gulp(r, 0.92), 0.43, 0.8), (struck(r, "glass", 1250, 0.3, 0.2), 0.66, 0.35), (dust(r, 0.4, 7), 0.66, 0.2))),
        "B": ("Frasco que burbujea", lambda r: layers((cork(r), 0, 0.7), (water(r, 0.55, 26, 300, 1100, 0.15), 0.1, 0.9), (gulp(r, 0.85), 0.5, 1), (play(r, harp, ((74, 0, .8), (81, .06, .7)), 0.2, 0.5), 0.62, 0.35))),
        "C": ("De un trago, y calor", lambda r: layers((struck(r, "ceramic", 800, 0.06, 0.3), 0, 0.5), (gulp(r, 0.75), 0.06, 1), (puff(r, 0.55, 250, 1400, 0.25, 0.6), 0.2, 0.5), (fit(choir(midi_hz(57), 0.25, r), 0.6, 0.35), 0.24, 0.45))),
    },
    "eat": {
        "A": ("Corteza de pan", lambda r: layers((bite(r, 0.2, 1.6), 0, 1), (bite(r, 0.12, 0.7), 0.36, 0.5), (bite(r, 0.12, 0.6), 0.58, 0.45), (bite(r, 0.11, 0.5), 0.8, 0.4))),
        "B": ("Manzana jugosa", lambda r: layers((crackle(r, 0.12, 40, 900, 5500, 2.2), 0, 1), (thump(r, 170, 0.08, 0.3), 0, 0.6), *[(layers((water(r, 0.13, 6, 400, 1200, 0.5), 0, 0.7), (dab(r, 0.09, 400, 2600), 0, 0.6)), at, 0.5) for at in (.3, .5, .7)])),
        "C": ("Guiso en cuenco", lambda r: layers((struck(r, "wood", 520, 0.09, 0.3), 0, 0.8), (rub(r, 0.12, 400, 1800, 1, 0.4), 0.05, 0.4), (puff(r, 0.2, 700, 2600, 0.7, 0.15), 0.26, 0.5), (gulp(r, 0.95), 0.5, 0.8), (struck(r, "wood", 470, 0.1, 0.3), 0.82, 0.6))),
    },
    "drink": {
        "A": ("Tragos y jarra a la mesa", lambda r: layers((gulp(r), 0, 0.8), (gulp(r, 0.95), 0.22, 0.85), (gulp(r, 0.88), 0.44, 0.9), (struck(r, "ceramic", 420, 0.14, 0.3), 0.8, 0.7), (wood(r, 230, 0.13), 0.8, 0.9))),
        "B": ("Se sirve y se bebe", lambda r: layers((faster(water(r, 0.55, 34, 350, 1200, 0.3), (0.85, 1.25)), 0, 0.9), (gulp(r), 0.62, 0.9), (gulp(r, 0.9), 0.84, 0.8))),
        "C": ("Odre de cuero", lambda r: layers((squeak(r, (260, 340), 0.13, 0.3, 0.9), 0, 0.4), (rub(r, 0.16, 250, 1500, 1, 0.6), 0, 0.6), (water(r, 0.5, 16, 250, 700, 0.25), 0.14, 0.7), (gulp(r, 0.8), 0.42, 1), (puff(r, 0.3, 500, 2000, 0.1, 0.8), 0.72, 0.3))),
    },
    "bandage": {
        "A": ("Venda rasgada y nudo", lambda r: layers((tear(r, 0.32), 0, 0.9), (rub(r, 0.2, 500, 2800, 1, 0.2), 0.42, 0.6), (rub(r, 0.2, 500, 2800, 1, 0.2), 0.66, 0.6), (squeak(r, (300, 460), 0.12, 0.2, 0.9), 0.92, 0.25), (thump(r, 140, 0.1, 0.7), 1.02, 0.7))),
        "B": ("Vueltas de lino", lambda r: layers((dab(r, 0.05, 400, 2500), 0, 0.5), *[(rub(r, 0.24, 450 + 90 * i, 2600 + 350 * i, 1, 0.15), i * 0.26, 0.7 + 0.1 * i) for i in range(4)], (dab(r, 0.1, 250, 1500), 1.05, 0.7))),
        "C": ("Ungüento y tela", lambda r: layers((struck(r, "ceramic", 750, 0.08, 0.3), 0, 0.7), (water(r, 0.3, 9, 250, 650, 0.15), 0.12, 0.5), (rub(r, 0.34, 250, 1300, 2, 0.5), 0.12, 0.5), (tear(r, 0.16), 0.55, 0.6), (rub(r, 0.28, 400, 2300, 1, 0.2), 0.74, 0.7), (thump(r, 125, 0.12, 0.8), 1.02, 0.7))),
    },
    "scroll_use": {
        "A": ("Se lee y arde", lambda r: layers((paper(r, 0.22, 12), 0, 0.8), (flame(r, 0.7), 0.2, 1), (crackle(r, 0.4, 14, 700, 4000, 1), 0.6, 0.35))),
        "B": ("Se deshace en luz", lambda r: layers((dab(r, 0.05, 600, 4000), 0, 0.6), (crackle(r, 0.75, 60, 800, 4500, 1.4), 0, 0.6), (dust(r, 0.8, 20), 0.15, 0.4), (play(r, chime, ((69, 0, .8), (76, .12, .7)), 0.2, 0.75), 0.25, 0.6))),
        "C": ("Sello roto que susurra", lambda r: room(layers((struck(r, "ceramic", 850, 0.05, 0.8), 0, 0.8), (crackle(r, 0.06, 7, 600, 4500), 0, 0.8), (puff(r, 0.6, 500, 1100, 0.4, 0.4), 0.08, 0.7), (puff(r, 0.5, 1700, 2700, 0.4, 0.4), 0.2, 0.4), (boom(r, 0.5, 70, 600), 0.6, 0.8)), 0.7, 0.25)),
    },
}
