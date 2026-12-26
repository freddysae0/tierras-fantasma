"""Versions of the family interfaz: what the hands touch in the windows of the game.

Each letter keeps to its own materials, so that a whole column can be chosen:
A is wood and strings, B parchment and quill, C leather, iron and wax.
"""
from candidates.kit import *
from synth import chime, dulcimer, flute, frame_drum, frame_tap, harp, horn, lute, choir, viol, war_drum


# --- tools ----------------------------------------------------------------------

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


def paper(r, seconds, creases=10, low=700, high=5200, strokes=1, bunch=1.0):
    """Parchment that moves: it rubs and its creases snap."""
    return layers((rub(r, seconds, low, high, strokes, 0.6), 0, 0.8), (crackle(r, seconds, creases, low * 1.4, high * 1.2, bunch), 0, 0.7))


def quill(r, seconds, strokes=1):
    """A pen that scratches the parchment on a table."""
    return layers((rub(r, seconds, 1600, 6000, strokes, 0.85), 0, 1), (rub(r, seconds, 300, 1100, strokes, 0.4), 0, 0.35))


def tear(r, seconds):
    """Fibres that give way one after another, faster and faster."""
    return layers((crackle(r, seconds, int(seconds * 260), 900, 7000, 0.8), 0, 1), (puff(r, seconds, 600, 4000, 0.3, 0.3), 0, 0.35))


def latch(r, f=1500, gap=0.022):
    """A little iron bolt: it slides and hits its stop."""
    return layers((struck(r, "iron", f * 1.3, 0.03, 0.7), 0, 0.5), (struck(r, "iron", f, 0.06, 0.6), gap, 1), (thump(r, 210, 0.05, 0.3), gap, 0.5))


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


def whisper(r, seconds, syllables=4):
    """Breath with the shape of a mouth, without voice."""
    n = samples(seconds)
    mouth = np.abs(r.standard_normal(syllables + 2)) + 0.5
    move = np.interp(np.linspace(0, len(mouth) - 1, n), np.arange(len(mouth)), mouth)
    return (synth.noise(n, r, 550, 950, 3) * move + synth.noise(n, r, 1700, 2700, 3) * 0.6 * move[::-1]) * envelope(n, seconds * 0.15, seconds * 0.5)


def gate(r, seconds, f=(170, 260)):
    """Old wood and a big hinge."""
    return layers((squeak(r, f, seconds, 0.25, 0.8), 0, 0.7), (puff(r, seconds, 80, 420, 0.2, 0.5), 0, 1))


def wood(r, f, seconds=0.08, hard=0.35):
    return layers((struck(r, "wood", f * r.uniform(0.96, 1.04), seconds, hard), 0, 1), (thump(r, f * 0.4, min(0.08, seconds), 0.4), 0, 0.45))


VERSIONS = {
    # --- buttons ------------------------------------------------------------------
    "ui_click": {
        "A": ("Toque de madera", lambda r: wood(r, 430, 0.06, 0.3)),
        "B": ("Dedo sobre pergamino", lambda r: layers((dab(r, 0.045, 700, 3800), 0, 1), (thump(r, 170, 0.045, 0.6), 0, 0.7))),
        "C": ("Pestillo de hierro", lambda r: latch(r, 1150, 0.018)),
    },
    "ui_hover": {
        "A": ("Uña en madera hueca", lambda r: layers((struck(r, "hollow_wood", r.uniform(500, 560), 0.045, 0.1), 0, 1), (dab(r, 0.03, 500, 2200), 0, 0.6))),
        "B": ("Roce de papel", lambda r: puff(r, 0.05, 1300, 4500, 0.15, 0.7)),
        "C": ("Roce de guante", lambda r: layers((puff(r, 0.07, 250, 1100, 0.2, 0.7), 0, 1), (dab(r, 0.03, 200, 600), 0.01, 0.6))),
    },
    "ui_tab": {
        "A": ("Dos tablillas", lambda r: layers((wood(r, 620, 0.05), 0, 0.6), (wood(r, 470, 0.08), 0.045, 1))),
        "B": ("Hoja que salta", lambda r: layers((paper(r, 0.13, 7), 0, 1), (dab(r, 0.04, 500, 3000), 0.08, 0.9))),
        "C": ("Correa de cuero", lambda r: layers((rub(r, 0.09, 300, 2200, 1, 0.5), 0, 0.7), (thump(r, 150, 0.07, 0.2), 0.055, 1), (struck(r, "iron", 1300, 0.05, 0.3), 0.06, 0.25))),
    },
    "ui_check": {
        "A": ("Clavija en su hueco", lambda r: layers((rub(r, 0.04, 500, 2500, 1, 0.3), 0, 0.4), (struck(r, "hollow_wood", 350, 0.08, 0.4), 0.025, 1))),
        "B": ("Marca de pluma", lambda r: layers((quill(r, 0.045), 0, 0.7), (quill(r, 0.09), 0.055, 1))),
        "C": ("Gancho de hierro", lambda r: layers((struck(r, "iron", 1900, 0.04, 0.4), 0, 0.5), (latch(r, 900, 0.03), 0.02, 1))),
    },
    "ui_slider": {
        "A": ("Trinquete de madera", lambda r: struck(r, "wood", r.uniform(780, 860), 0.03, 0.4)),
        "B": ("Cuenta de hueso", lambda r: layers((struck(r, "bone", r.uniform(1350, 1500), 0.022, 0.2), 0, 0.7), (dab(r, 0.02, 900, 4000), 0, 0.6))),
        "C": ("Rueda dentada", lambda r: layers((struck(r, "iron", r.uniform(1500, 1650), 0.018, 0.6), 0, 0.6), (struck(r, "iron", 2100, 0.02, 0.5), 0.017, 0.8), (thump(r, 260, 0.03, 0.4), 0.017, 0.5))),
    },
    "ui_error": {
        "A": ("Dos golpes sordos", lambda r: layers((struck(r, "wood", 165, 0.14, 0.1), 0, 0.8), (thump(r, 90, 0.14, 0.6), 0, 0.8), (struck(r, "wood", 140, 0.18, 0.1), 0.11, 1), (thump(r, 80, 0.16, 0.6), 0.11, 0.9))),
        "B": ("Cuerda apagada", lambda r: layers((synth.filtered(fit(lute(midi_hz(45), 0.1, r), 0.22), 60, 900), 0, 1), (synth.filtered(fit(lute(midi_hz(46), 0.1, r), 0.22), 60, 900), 0.006, 0.7), (dab(r, 0.07, 200, 1000), 0, 0.4))),
        "C": ("Cerrojo que no cede", lambda r: layers(*[(struck(r, "iron", 520 * r.uniform(0.97, 1.03), 0.07, 0.4), at, v) for at, v in ((0, .5), (.05, .6), (.1, .5))], (thump(r, 100, 0.2, 0.3), 0.1, 1))),
    },
    # --- windows --------------------------------------------------------------------
    "ui_open": {
        "A": ("Tapa de madera", lambda r: layers((wood(r, 330, 0.06), 0, 0.7), (squeak(r, (330, 520), 0.16, 0.2), 0.02, 0.3), (wood(r, 480, 0.09), 0.15, 0.7))),
        "B": ("Pergamino que se abre", lambda r: layers((faster(paper(r, 0.3, 16, strokes=2), (0.8, 1.35)), 0, 1), (dab(r, 0.05, 500, 2600), 0.2, 0.6))),
        "C": ("Hebilla y cuero", lambda r: layers((buckle(r), 0, 0.6), (rub(r, 0.22, 250, 1900, 1, 0.5), 0.03, 1), (thump(r, 140, 0.08, 0.6), 0.02, 0.5))),
    },
    "ui_close": {
        "A": ("Tapa que cae", lambda r: layers((squeak(r, (500, 330), 0.1, 0.2), 0, 0.3), (wood(r, 270, 0.13, 0.4), 0.075, 1), (thump(r, 90, 0.13, 0.4), 0.075, 0.6))),
        "B": ("Pergamino que se dobla", lambda r: layers((faster(paper(r, 0.16, 10), (1.3, 0.8)), 0, 0.8), (dab(r, 0.08, 300, 2400), 0.12, 1), (thump(r, 150, 0.07, 0.7), 0.12, 0.5))),
        "C": ("Cuero y hebilla", lambda r: layers((rub(r, 0.13, 250, 1700, 1, 0.5), 0, 0.8), (thump(r, 115, 0.12, 0.5), 0.09, 1), (buckle(r, 0.09), 0.13, 0.5))),
    },
    "map_open": {
        "A": ("Rollo sobre la mesa", lambda r: layers((wood(r, 300, 0.1), 0, 0.6), (faster(paper(r, 0.55, 34, 500, 4200, 5), (0.75, 1.3)), 0.04, 1), (wood(r, 240, 0.12), 0.56, 0.7), (dab(r, 0.08, 300, 2000), 0.56, 0.5))),
        "B": ("Pergamino enorme y tieso", lambda r: room(layers((paper(r, 0.3, 26, 450, 3800), 0, 1), (dab(r, 0.09, 250, 3000), 0.27, 1), (paper(r, 0.3, 14, 700, 4500), 0.33, 0.55)), 0.3, 0.2)),
        "C": ("Lona con correas", lambda r: layers((buckle(r), 0, 0.5), (rub(r, 0.2, 200, 1400, 1, 0.4), 0.05, 0.7), (whoosh(r, 0.3, 220, 1300, 0.6), 0.14, 0.9), (thump(r, 100, 0.16, 0.2), 0.36, 1), (rub(r, 0.2, 250, 1500, 1, 0.3), 0.4, 0.35))),
    },
    "map_close": {
        "A": ("Se enrolla y a la mesa", lambda r: layers((faster(paper(r, 0.4, 28, 500, 4200, 5), (1.0, 1.6)), 0, 1), (wood(r, 270, 0.12), 0.32, 0.9))),
        "B": ("Doblado en dos golpes", lambda r: layers((paper(r, 0.16, 14, 450, 3800), 0, 0.8), (dab(r, 0.09, 220, 2600), 0.13, 0.8), (paper(r, 0.12, 9, 450, 3500), 0.2, 0.6), (dab(r, 0.12, 180, 2000), 0.3, 1), (thump(r, 110, 0.12, 0.7), 0.3, 0.7))),
        "C": ("Lona y tirón de correa", lambda r: layers((rub(r, 0.26, 200, 1400, 2, 0.4), 0, 0.9), (thump(r, 100, 0.12, 0.4), 0.2, 0.7), (squeak(r, (420, 640), 0.12, 0.2, 0.9), 0.24, 0.3), (buckle(r), 0.35, 0.8))),
    },
    "page": {
        "A": ("Página gruesa y lenta", lambda r: layers((whoosh(r, 0.3, 500, 2400, 0.55), 0, 0.8), (paper(r, 0.3, 7, 600, 3500), 0, 0.6), (dab(r, 0.08, 250, 1800), 0.25, 0.7))),
        "B": ("Pasada con el dedo", lambda r: layers((dab(r, 0.03, 1200, 5200), 0, 0.7), (paper(r, 0.13, 9, 1100, 5500), 0.02, 0.8), (dab(r, 0.045, 700, 4500), 0.12, 1))),
        "C": ("Vitela tiesa que cruje", lambda r: layers((crackle(r, 0.34, 34, 700, 4200, 0.9), 0, 1), (rub(r, 0.34, 350, 1500, 2, 0.4), 0, 0.5), (thump(r, 160, 0.07, 0.8), 0.27, 0.4))),
    },
    # --- typing and messages ------------------------------------------------------
    "ui_type": {
        "A": ("Rasgueo de pluma", lambda r: quill(r, r.uniform(0.045, 0.06))),
        "B": ("Punta contra la mesa", lambda r: layers((dab(r, 0.02, 1200, 5000), 0, 0.7), (struck(r, "wood", r.uniform(500, 640), 0.035, 0.2), 0, 0.8))),
        "C": ("Punzón en cera", lambda r: layers((dab(r, 0.05, 250, 1300), 0, 1), (rub(r, 0.05, 700, 2400, 1, 0.9), 0.008, 0.5))),
    },
    "ui_message": {
        "A": ("Dos notas de arpa", lambda r: play(r, harp, ((69, 0, .8), (74, .11, 1)), 0.4, 0.75)),
        "B": ("Susurro y flauta", lambda r: layers((whisper(r, 0.4, 3), 0, 0.6), (play(r, flute, ((74, 0, .7), (81, .14, .9)), 0.13, 0.42), 0.06, 0.8))),
        "C": ("Nudillos y campanita", lambda r: layers((wood(r, 420, 0.06), 0, 0.6), (wood(r, 420, 0.06), 0.09, 0.6), (fit(chime(midi_hz(81), 0.2, r), 0.6, 0.35), 0.09, 0.8))),
    },
    "ui_mail": {
        "A": ("Buzón de madera", lambda r: layers((squeak(r, (420, 560), 0.12, 0.2), 0, 0.3), (rub(r, 0.16, 800, 4500, 1, 0.4), 0.08, 0.5), (wood(r, 260, 0.14), 0.24, 1), (play(r, harp, ((74, 0, .7), (81, .1, .8)), 0.4, 0.75), 0.36, 0.6), end=1.15)),
        "B": ("Lacre que se rompe", lambda r: layers((crackle(r, 0.05, 6, 600, 4500), 0, 1), (struck(r, "ceramic", 900, 0.04, 0.8), 0, 0.5), (paper(r, 0.3, 14), 0.08, 0.6), (fit(chime(midi_hz(86), 0.2, r), 0.7, 0.5), 0.34, 0.6))),
        "C": ("Sello y dos campanitas", lambda r: layers((stamp(r), 0, 1), (play(r, chime, ((78, 0, .8), (81, .15, .9)), 0.2, 0.85), 0.26, 0.55))),
    },
    # --- entering ----------------------------------------------------------------------
    "login_ok": {
        "A": ("Tranca y portón", lambda r: layers((wood(r, 170, 0.2, 0.5), 0, 1), (gate(r, 0.8), 0.14, 0.6), (thump(r, 70, 0.3, 0.6), 0.85, 0.7), (play(r, harp, ((50, 0, .9), (57, .07, .8), (62, .14, .8), (66, .21, .8)), 0.6, 1.2), 0.62, 0.8))),
        "B": ("Llave y fuego de hogar", lambda r: layers((latch(r, 760, 0.05), 0, 0.8), (latch(r, 620, 0.07), 0.19, 1), (gate(r, 0.35, (260, 380)), 0.32, 0.35), (crackle(r, 1.3, 22, 700, 4500, 1), 0.5, 0.35), (puff(r, 1.3, 90, 500, 0.3, 0.5), 0.5, 0.2), (play(r, lute, ((57, 0, .8), (62, .1, .8), (69, .2, .9)), 0.7, 1.2), 0.55, 0.8))),
        "C": ("Rastrillo de castillo", lambda r: room(layers(*[(struck(r, "iron", 300 * r.uniform(0.95, 1.05), 0.14, 0.4), i * 0.095, 0.6) for i in range(6)], (puff(r, 0.6, 70, 350, 0.1, 0.4), 0, 0.5), (thump(r, 62, 0.4, 0.4), 0.6, 1), (fit(horn(midi_hz(57), 0.7, r), 0.8, 0.3), 0.62, 0.35)), 0.9, 0.3)),
    },
    "enter_world": {
        "A": ("Coro que se abre", lambda r: layers((whoosh(r, 1.5, 180, 2600, 0.6), 0, 0.7), (choir(midi_hz(50), 1.9, r), 0.35, 0.8), (choir(midi_hz(57), 1.7, r), 0.55, 0.7), (choir(midi_hz(62), 1.5, r), 0.75, 0.7), (thump(r, 55, 0.7, 0.5), 0.9, 0.8), (play(r, horn, ((62, 0, .8), (69, .4, 1)), 0.6, 1.4), 1.0, 0.55), end=3.2)),
        "B": ("Velo que se rasga", lambda r: room(layers((tear(r, 0.75), 0, 0.8), (whisper(r, 1.1, 5), 0.3, 0.4), (boom(r, 0.9, 60, 700), 0.72, 0.6), (play(r, harp, tuple((m, i * .085, 1 - i * .06) for i, m in enumerate((86, 81, 79, 77, 74, 69, 67, 62))), 0.7, 1.9), 0.76, 0.8)), 1.6, 0.35)),
        "C": ("Niebla, campana y flauta", lambda r: room(layers((puff(r, 2.7, 160, 900, 0.12, 0.5), 0, 0.45), (fit(synth.bell(midi_hz(50), 0.5, r, 3.0), 2.6, 1.3), 0.05, 0.8), (play(r, flute, ((74, 0, .8), (81, .45, .9), (79, .95, .7), (81, 1.15, .8)), 0.45, 1.9), 0.75, 0.5)), 1.4, 0.3)),
    },
    "char_select": {
        "A": ("Bota sobre la peana", lambda r: layers((thump(r, 95, 0.18, 0.3), 0, 1), (struck(r, "stone", 520, 0.1, 0.5), 0, 0.6), (crackle(r, 0.25, 9, 900, 4500), 0.03, 0.3), (rub(r, 0.2, 250, 1500, 1, 0.3), 0.08, 0.3))),
        "B": ("Losa que gira", lambda r: layers((struck(r, "stone", 480, 0.06, 0.3), 0, 0.4), (rub(r, 0.34, 130, 1300, 1, 0.9), 0, 1), (crackle(r, 0.34, 16, 500, 3000, 1), 0, 0.4), (struck(r, "stone", 330, 0.16, 0.4), 0.32, 0.8), (thump(r, 80, 0.16, 0.5), 0.32, 0.7))),
        "C": ("Malla que se cuadra", lambda r: layers((grains(r, 0.26, 26, lambda r: struck(r, "iron", r.uniform(1300, 2600), 0.05, 0.4), 1.3), 0, 0.6), (struck(r, "stone", 380, 0.13, 0.6), 0.13, 0.9), (thump(r, 85, 0.17, 0.4), 0.13, 1))),
    },
    "char_create": {
        "A": ("Firma y cuerda cálida", lambda r: layers((dab(r, 0.03, 900, 4500), 0, 0.4), (quill(r, 0.55, 5), 0, 0.6), (quill(r, 0.16), 0.6, 0.6), (wood(r, 230, 0.13), 0.84, 0.8), (play(r, lute, ((50, 0, .9), (57, .05, .8), (62, .1, .8), (66, .15, .9)), 0.8, 1.2), 0.86, 0.9))),
        "B": ("Rúbrica y dos campanas", lambda r: layers((quill(r, 0.24, 2), 0, 0.6), (quill(r, 0.3, 1), 0.28, 0.7), (paper(r, 0.2, 9), 0.56, 0.5), (stamp(r), 0.76, 1), (play(r, chime, ((74, 0, .8), (81, .16, .9)), 0.2, 1.1), 0.9, 0.5))),
        "C": ("Lacre, sello y cuerno", lambda r: room(layers((quill(r, 0.35, 3), 0, 0.5), (water(r, 0.3, 7, 250, 600, 0.05), 0.33, 0.35), (stamp(r), 0.7, 1), (boom(r, 0.5, 70, 500), 0.7, 0.4), (play(r, horn, ((50, 0, .7), (57, 0, .8), (62, .02, .8)), 0.75, 1.0), 0.78, 0.6)), 0.9, 0.22)),
    },
    "faction_seal": {
        "A": ("Campana y espada", lambda r: layers((fit(synth.bell(midi_hz(62), 0.5, r, 2.6), 2.0, 1.1), 0, 1), (whoosh(r, 0.35, 1500, 5000, 0.8), 0.2, 0.3), (struck(r, "blade", 880, 1.1, 0.5), 0.45, 0.35))),
        "B": ("Voces de abadía", lambda r: room(layers((struck(r, "blade", 1250, 0.7, 0.8), 0, 0.5), *[(choir(midi_hz(m), 1.1, r), 0.02, v) for m, v in ((50, .8), (57, .8), (62, .8), (66, .6))], (fit(chime(midi_hz(74), 0.2, r), 1.2, 0.8), 0, 0.5)), 1.4, 0.35)),
        "C": ("Espada contra escudo", lambda r: room(layers((thump(r, 85, 0.25, 0.2), 0, 1), (struck(r, "iron", 420, 0.6, 0.8), 0, 0.7), (struck(r, "blade", 1000, 0.9, 0.8), 0.01, 0.5), (play(r, horn, ((50, 0, .8), (57, 0, .9)), 1.1, 1.3), 0.2, 0.6), (fit(synth.bell(midi_hz(57), 0.3, r, 2.0), 1.4, 0.8), 0.2, 0.5)), 0.9, 0.22)),
    },
    "faction_veil": {
        "A": ("Tambor y aliento", lambda r: layers((war_drum(r), 0, 1), (thump(r, 95, 0.25, 0.3), 0, 0.5), (whisper(r, 1.5, 6), 0.12, 0.7), (war_drum(r), 0.62, 0.7), (play(r, flute, ((62, 0, .7), (63, .4, .6)), 0.5, 1.0), 0.6, 0.3))),
        "B": ("Pandero y flauta triste", lambda r: room(layers((frame_drum(r), 0, 1), (frame_drum(r), 0.22, 0.6), (frame_drum(r), 0.44, 0.9), (play(r, flute, ((69, 0, .9), (67, .5, .7), (62, .72, .9)), 0.5, 1.5), 0.1, 0.8)), 1.3, 0.35)),
        "C": ("Voz del otro lado", lambda r: room(layers((boom(r, 0.8, 55, 500), 0, 0.9), (struck(r, "stone", 190, 0.3, 0.3), 0, 0.5), (throat(r, (147, 156, 139, 110), 1.4, (450, 700, 380), (950, 1300, 800), 0.4, 0.7, 24, 0.03, 0.3), 0.08, 0.7), (choir(midi_hz(50), 1.0, r), 0.2, 0.4)), 1.5, 0.35)),
    },
    # --- things ----------------------------------------------------------------------
    "bag": {
        "A": ("Saco con trastos", lambda r: layers((puff(r, 0.2, 300, 1900, 0.15, 0.6), 0, 0.8), (wood(r, 380, 0.07), 0.07, 0.7), (wood(r, 520, 0.06), 0.15, 0.5))),
        "B": ("Cordón y monedas", lambda r: layers((rub(r, 0.16, 900, 4200, 3, 0.4), 0, 0.8), (coins(r, (0.12, 0.17, 0.2), 0.15), 0, 0.4), (thump(r, 160, 0.08, 0.8), 0.1, 0.5))),
        "C": ("Solapa de cuero", lambda r: layers((thump(r, 125, 0.12, 0.35), 0, 1), (rub(r, 0.25, 220, 1700, 1, 0.6), 0.01, 0.8), (buckle(r, 0.1), 0.02, 0.45))),
    },
    "bag_full": {
        "A": ("Caja atestada", lambda r: layers((wood(r, 210, 0.16, 0.2), 0, 1), (grains(r, 0.25, 8, lambda r: struck(r, "wood", r.uniform(330, 700), 0.05, 0.2), 1.3), 0.03, 0.6), (wood(r, 180, 0.16, 0.1), 0.2, 0.8))),
        "B": ("Saco que ya no cede", lambda r: layers((puff(r, 0.18, 250, 1500, 0.2, 0.5), 0, 0.5), (thump(r, 85, 0.22, 0.9), 0.05, 1), (dab(r, 0.1, 200, 900), 0.05, 0.5), (thump(r, 75, 0.2, 0.9), 0.22, 0.6))),
        "C": ("Cuero tirante", lambda r: layers((squeak(r, (260, 390), 0.26, 0.25, 0.9), 0, 0.7), (rub(r, 0.26, 200, 1200, 2, 0.7), 0, 0.5), (thump(r, 105, 0.18, 0.5), 0.24, 1), (buckle(r, 0.08), 0.26, 0.25))),
    },
    "item_pick": {
        "A": ("Se levanta de la tabla", lambda r: layers((struck(r, "hollow_wood", 480, 0.1, 0.2), 0, 1), (puff(r, 0.09, 350, 1500, 0.2, 0.7), 0.01, 0.3))),
        "B": ("Tela ligera", lambda r: puff(r, 0.13, 800, 3800, 0.12, 0.75)),
        "C": ("Guante y anilla", lambda r: layers((rub(r, 0.11, 250, 1700, 1, 0.6), 0, 1), (struck(r, "iron", r.uniform(1500, 1700), 0.1, 0.2), 0.025, 0.35))),
    },
    "item_drop": {
        "A": ("Se posa en la tabla", lambda r: wood(r, 310, 0.11, 0.2)),
        "B": ("Cae sobre tela", lambda r: layers((dab(r, 0.12, 250, 2200), 0, 1), (thump(r, 130, 0.1, 0.9), 0, 0.6))),
        "C": ("Encaja en el cuero", lambda r: layers((thump(r, 145, 0.09, 0.3), 0, 0.9), (rub(r, 0.08, 300, 1900, 1, 0.6), 0.02, 0.5), (struck(r, "iron", r.uniform(1050, 1200), 0.12, 0.3), 0.03, 0.4))),
    },
    "item_destroy": {
        "A": ("Madera que se astilla", lambda r: layers((struck(r, "wood", 290, 0.12, 1), 0, 1), (crackle(r, 0.4, 34, 600, 5000, 2), 0, 0.9), (grains(r, 0.45, 9, lambda r: struck(r, "wood", r.uniform(500, 1100), 0.05, 0.4), 1), 0.1, 0.4))),
        "B": ("Papel roto que arde", lambda r: layers((tear(r, 0.26), 0, 0.9), (puff(r, 0.5, 150, 1100, 0.3, 0.6), 0.2, 0.6), (crackle(r, 0.5, 24, 800, 5500, 1), 0.22, 0.6))),
        "C": ("Barro hecho polvo", lambda r: layers((struck(r, "ceramic", 620, 0.12, 0.9), 0, 1), (thump(r, 110, 0.12, 0.3), 0, 0.6), (grains(r, 0.35, 16, lambda r: struck(r, "ceramic", r.uniform(900, 2200), 0.06, 0.5), 1.8), 0.02, 0.7), (puff(r, 0.45, 700, 3500, 0.2, 0.7), 0.1, 0.25))),
    },
    # --- group, duels and trade --------------------------------------------------------
    "countdown_tick": {
        "A": ("Taco de madera", lambda r: struck(r, "hollow_wood", 640, 0.14, 0.6)),
        "B": ("Vara contra el suelo", lambda r: layers((struck(r, "wood", 215, 0.17, 0.5), 0, 1), (thump(r, 90, 0.16, 0.3), 0, 0.8))),
        "C": ("Dos palos que chocan", lambda r: layers((struck(r, "wood", 1050, 0.09, 0.8), 0, 1), (synth.bones(r), 0, 0.6), (struck(r, "wood", 1240, 0.08, 0.5), 0.032, 0.6))),
    },
    "countdown_go": {
        "A": ("Un cuerno limpio", lambda r: layers((struck(r, "hollow_wood", 640, 0.14, 0.6), 0, 0.6), (play(r, horn, ((62, 0, 1),), 0.6, 0.8), 0, 1))),
        "B": ("Dos cuernos y tambor", lambda r: room(layers((war_drum(r), 0, 0.9), (struck(r, "wood", 215, 0.17, 0.5), 0, 0.5), (play(r, horn, ((50, 0, .8), (57, 0, 1), (62, .01, .7)), 0.65, 0.9), 0, 1)), 0.9, 0.22)),
        "C": ("Llamada en dos notas", lambda r: layers((frame_tap(r), 0, 0.6), (play(r, horn, ((62, 0, .8), (69, .15, 1)), 0.4, 0.75), 0, 1), (synth.tabor(r), 0.15, 0.7))),
    },
    "group_invite": {
        "A": ("Laúd que saluda", lambda r: play(r, lute, ((62, 0, .8), (69, .13, .9), (67, .26, .7), (69, .39, 1)), 0.4, 1.1)),
        "B": ("Cuerno a lo lejos", lambda r: room(synth.filtered(play(r, horn, ((57, 0, .8), (62, .22, 1)), 0.4, 0.8), 100, 1900), 1.0, 0.5)),
        "C": ("Llaman a la puerta", lambda r: layers(*[(wood(r, 230, 0.11, 0.4), at, v) for at, v in ((0, .8), (.13, .7), (.3, 1))], (play(r, dulcimer, ((62, 0, .7), (69, .1, .8)), 0.4, 0.8), 0.42, 0.55))),
    },
    "group_join": {
        "A": ("Laúd que sube", lambda r: play(r, lute, ((62, 0, .8), (66, .09, .8), (69, .18, 1)), 0.4, 0.8)),
        "B": ("Flauta que sube", lambda r: layers((play(r, flute, ((69, 0, .8), (74, .16, 1)), 0.2, 0.5), 0, 1), (puff(r, 0.3, 700, 2500, 0.2, 0.6), 0, 0.2))),
        "C": ("Jarras que chocan", lambda r: layers((struck(r, "ceramic", 700, 0.12, 0.4), 0, 0.9), (struck(r, "wood", 340, 0.1, 0.4), 0.01, 0.8), (play(r, dulcimer, ((62, 0, .8), (69, .09, 1)), 0.3, 0.7), 0.08, 0.6))),
    },
    "group_leave": {
        "A": ("Laúd que baja", lambda r: play(r, lute, ((69, 0, .9), (65, .1, .8), (62, .2, .8)), 0.4, 0.8)),
        "B": ("Flauta que baja", lambda r: layers((play(r, flute, ((74, 0, .9), (67, .16, .8)), 0.2, 0.5), 0, 1), (puff(r, 0.3, 500, 1800, 0.2, 0.6), 0.1, 0.25))),
        "C": ("Jarra que se deja", lambda r: layers((struck(r, "ceramic", 480, 0.1, 0.2), 0, 0.6), (thump(r, 120, 0.12, 0.5), 0, 0.9), (wood(r, 260, 0.12, 0.2), 0, 0.8), (play(r, dulcimer, ((62, 0, .8), (57, .11, .8)), 0.3, 0.7), 0.1, 0.55))),
    },
    "ready_check": {
        "A": ("Tambor y cuerdas", lambda r: layers((frame_drum(r), 0, 0.8), (frame_drum(r), 0.24, 0.8), (play(r, viol, ((57, 0, .9), (62, 0, .8), (69, .24, 1)), 0.6, 1.2), 0, 0.7))),
        "B": ("Campana de mano", lambda r: layers(*[(fit(chime(midi_hz(69), 0.2, r), 0.7, 0.4), at, v) for at, v in ((0, 1), (.2, .7), (.4, 1))], (wood(r, 380, 0.06), 0, 0.4), (wood(r, 380, 0.06), 0.4, 0.4))),
        "C": ("Pomo contra escudo", lambda r: room(layers(*[(layers((struck(r, "iron", 480, 0.22, 0.4), 0, 0.6), (thump(r, 110, 0.18, 0.3), 0, 1)), at, v) for at, v in ((0, .8), (.17, .7), (.42, 1))], (play(r, horn, ((57, 0, 1),), 0.45, 0.6), 0.44, 0.35)), 0.9, 0.22)),
    },
    "trade_open": {
        "A": ("Balanza de madera", lambda r: layers((squeak(r, (480, 390), 0.2, 0.3), 0, 0.4), (wood(r, 300, 0.1), 0, 0.8), (struck(r, "bronze", 900, 0.3, 0.3), 0.18, 0.6), (struck(r, "bronze", 1010, 0.25, 0.2), 0.32, 0.4))),
        "B": ("Tapete y bolsa", lambda r: layers((puff(r, 0.24, 400, 2600, 0.15, 0.6), 0, 0.8), (thump(r, 120, 0.14, 0.8), 0.22, 1), (coins(r, (0.0, 0.03, 0.08), 0.2), 0.22, 0.5))),
        "C": ("Cadenas y pesas", lambda r: layers((grains(r, 0.4, 16, lambda r: struck(r, "iron", r.uniform(1100, 1900), 0.06, 0.4), 1), 0, 0.6), (struck(r, "iron", 560, 0.25, 0.4), 0.16, 0.7), (struck(r, "iron", 470, 0.3, 0.4), 0.33, 1), (thump(r, 130, 0.12, 0.4), 0.33, 0.6))),
    },
    "trade_done": {
        "A": ("Palmada y bolsa llena", lambda r: layers((dab(r, 0.09, 350, 3200), 0, 1), (thump(r, 140, 0.12, 0.3), 0, 0.8), (coins(r, (0, .05, .09, .15), 0.25), 0.2, 0.6), (thump(r, 120, 0.12, 0.8), 0.22, 0.5))),
        "B": ("Trato firmado", lambda r: layers((quill(r, 0.2, 2), 0, 0.7), (stamp(r), 0.24, 1), (coin(r, 0.35), 0.4, 0.5), (coin(r, 0.35), 0.49, 0.4))),
        "C": ("Moneda que baila", lambda r: layers((rub(r, 0.12, 300, 1800, 1, 0.6), 0, 0.5), (thump(r, 125, 0.12, 0.4), 0.02, 0.9), (mix(*[(coin(r, 0.1), 0.85 * (1 - 0.82 ** i) / 1.0, 0.9 ** i) for i in range(13)]), 0.12, 0.7), end=1.1)),
    },
}
