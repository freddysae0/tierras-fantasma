"""Versions of the family armas: swings, blows, parries, arrows and falls.

Everyday blows are dry and short because they are heard all the time; hit_crit
is the only one with two impacts, saturation and a room. clases_a uses the
building blocks of the first half.
"""
from candidates.kit import *


# --- building blocks ----------------------------------------------------------

def lay(seconds, *parts, warm=0.0, place=0.0, wet=0.2, end=0.08):
    """Layers at their own volume: each (sound, second, volume) is levelled first.
    warm saturates the whole; place is the size of the room where it is."""
    parts = [p if isinstance(p, tuple) else (p, 0.0, 1.0) for p in parts]
    x = mix(*[(x / (np.abs(x).max() + 1e-9), at, volume) for x, at, volume in parts])
    if warm:
        x = push(x, warm)
    if place:
        x = room(x, place, wet)
    return fit(x, seconds, end)


def burst(r, seconds, low, high):
    """Noise that is loudest at its first instant."""
    n = samples(seconds)
    return filtered(r.standard_normal(n), low, high) * decay(n, seconds) * envelope(n, 0.0006, seconds / 4)


def flutter(x, hz, depth=0.7):
    """Something that spins or shakes; hz can go from one speed to another."""
    a, b = hz if isinstance(hz, tuple) else (hz, hz)
    phase = np.cumsum(np.linspace(a, b, len(x))) / SR
    return x * (1 - depth * (0.5 + 0.5 * np.cos(2 * np.pi * phase)))


def scrape(r, seconds, f, glide=(1.0, 1.25), ring=110):
    """Steel that slides: noise that only leaves the notes of a blade."""
    n = samples(seconds * 1.4)
    modes = [(f * ratio * r.uniform(0.98, 1.02), loud) for ratio, loud, _ in MATERIALS["blade"] if f * ratio < 11000]
    x = synth.spectrum_filter(synth.padded(r.standard_normal(n), 2000), lambda hz: 0.14 * synth.band(1200, 8000)(hz)
                              + sum(loud * np.exp(-0.5 * ((hz - mode) / ring) ** 2) for mode, loud in modes))[:n]
    x = faster(x, glide)[:samples(seconds)]
    return x * envelope(len(x), seconds * 0.12, seconds * 0.3)


def cloth(r, seconds, strokes=1): return rub(r, seconds, 350, 3200, strokes, 0.15)
def leather(r, seconds, strokes=1): return rub(r, seconds, 220, 1800, strokes, 0.6)
def gravel(r, seconds): return rub(r, seconds, 700, 5000, 1, 1.0)


def fade(x):
    """What rubs after a blow is loudest at the blow, not half way."""
    return x * decay(len(x), len(x) / SR * 1.3)


def chain(r, seconds, count, f=2000, bunch=1.3):
    return grains(r, seconds, count, lambda r: struck(r, "iron", f * r.uniform(0.7, 1.5), r.uniform(0.03, 0.09), 0.6), bunch)


def pebbles(r, seconds, count, f=1100):
    return grains(r, seconds, count, lambda r: struck(r, "stone", f * r.uniform(0.6, 1.8), r.uniform(0.02, 0.05), 0.6), 1.5)


def splinters(r, seconds, count, f=1100):
    return grains(r, seconds, count, lambda r: struck(r, "wood", f * r.uniform(0.6, 1.8), r.uniform(0.015, 0.04), 0.9), 1.6)


def quiver(r, seconds, f, shake=27):
    """The shaft of an arrow that has stuck and still trembles."""
    x = tone((f * 1.05, f), seconds, seconds * 0.9, (1, .7, .5, .35, .2)) + burst(r, seconds, f * 2, f * 9) * 0.5
    return flutter(x, (shake, shake * 1.3), 0.85)


def string(r, f, seconds=0.25, bright=0.6): return synth._string(f, seconds, r, bright, 0.3, 0.22)


def breath(r, seconds, first=(500, 1200), last=(400, 1000), rise=0.25, fall=0.6):
    """Air through a mouth that goes from one vowel to another."""
    n = samples(seconds)
    x = synth.padded(r.standard_normal(n), 2000)

    def mouth(a, b):
        return synth.spectrum_filter(x, lambda hz: synth.band(200, 5000)(hz) * (0.25 + np.exp(-0.5 * ((hz - a) / 160) ** 2)
                                     + 0.7 * np.exp(-0.5 * ((hz - b) / 260) ** 2)))[:n]
    at = np.arange(n) / n
    return (mouth(*first) * (1 - at) + mouth(*last) * at) * envelope(n, seconds * rise, seconds * fall)


def heart(r, f=58, gap=0.27):
    return mix((thump(r, f, 0.24, 0.9), 0, 1.0), (thump(r, f * 1.2, 0.2, 0.9), gap, 0.7))


def shield(r, f=140, seconds=0.25):
    """A round shield of boards that takes a blow."""
    return mix(struck(r, "hollow_wood", f, seconds, 0.4), (thump(r, f * 0.6, seconds, 0.4), 0, 0.8), (burst(r, 0.04, 400, 3000), 0, 0.6))


def wide(r, low, high, seconds=0.3):
    """The voice of a crowd: six throats that do not start together."""
    return mix(*[(throat(r, (low * k, high * k, low * k * 0.9), seconds * r.uniform(0.8, 1.1), (560, 740, 600), (1100, 1350, 1100), 0.5, 0.3),
                  r.uniform(0, 0.05), r.uniform(0.5, 1)) for k in r.uniform(0.8, 1.35, 6)])


# --- the versions ----------------------------------------------------------------

VERSIONS = {
    # Swings: only air and what the arm wears.
    "swing": {
        "A": ("Hoja que silba", lambda r: lay(.26, whoosh(r, .24, 700, 4000, .4), (whoosh(r, .2, 3000, 7000, .5), .02, .3), (scrape(r, .16, 1300), .05, .12))),
        "B": ("Brazo ancho, con tela", lambda r: lay(.3, whoosh(r, .29, 200, 950, .4), (cloth(r, .2), 0, .4))),
        "C": ("Correas y hebilla", lambda r: lay(.25, whoosh(r, .22, 320, 1800, .5), (leather(r, .14), 0, .6), (chain(r, .1, 4, 2300), .1, .22))),
    },
    "swing_dagger": {
        "A": ("Silbido fino", lambda r: lay(.14, whoosh(r, .13, 1800, 6000, .4), (scrape(r, .1, 1900), .02, .15))),
        "B": ("Manga rápida", lambda r: lay(.14, whoosh(r, .13, 450, 2200, .35), (cloth(r, .1), 0, .7))),
        "C": ("Doble tajo", lambda r: lay(.19, (whoosh(r, .09, 900, 3600, .35), 0, .8), (whoosh(r, .1, 1300, 5000, .35), .08, 1))),
    },
    "swing_heavy": {
        "A": ("Aire grueso", lambda r: lay(.42, whoosh(r, .42, 130, 800, .45), (whoosh(r, .34, 500, 2200, .5), .05, .4))),
        "B": ("Hierro que zumba", lambda r: lay(.44, flutter(whoosh(r, .44, 260, 1500, .5), (16, 30), .75), (flutter(tone((70, 125), .4, 3, (1, .8, .7, .5, .4, .3), .12), (16, 30)), 0, .4),
                                                (scrape(r, .3, 620), .1, .2))),
        "C": ("Con esfuerzo", lambda r: lay(.42, whoosh(r, .36, 220, 1500, .55), (throat(r, (105, 125, 88), .26, (480, 600, 430), (1050, 1200, 950), .5, .6), .0, .45), (cloth(r, .3, 2), 0, .35))),
    },
    "swing_staff": {
        "A": ("Vara que vibra", lambda r: lay(.3, flutter(whoosh(r, .3, 450, 2300, .45), (34, 48), .8))),
        "B": ("Manos en la madera", lambda r: lay(.3, (struck(r, "hollow_wood", 330, .07, .2), 0, .55), (whoosh(r, .27, 260, 1300, .4), .02, 1), (struck(r, "wood", 410, .05, .3), .2, .3))),
        "C": ("Dos puntas", lambda r: lay(.34, (whoosh(r, .17, 260, 1200, .4), 0, 1), (whoosh(r, .17, 700, 3200, .4), .15, .9))),
    },
    "swing_fist": {
        "A": ("Manga de lana", lambda r: lay(.15, rub(r, .13, 250, 1700, 1, .1), (whoosh(r, .13, 200, 800, .4), 0, .5))),
        "B": ("Soplo entre dientes", lambda r: lay(.15, breath(r, .13, (900, 2600), (700, 2200), .1, .6), (whoosh(r, .13, 700, 3000, .35), 0, .6))),
        "C": ("Guante tenso", lambda r: lay(.17, leather(r, .09), (whoosh(r, .12, 400, 1700, .4), 0, .6), (burst(r, .035, 500, 3500), .09, .7))),
    },
    # Blows: skin of the sound, weight and what is hit.
    "hit_flesh": {
        "A": ("Sordo, contra el jubón", lambda r: lay(.2, thump(r, 80, .19, .9), (burst(r, .07, 180, 1000), 0, .8), (fade(cloth(r, .1)), .02, .25), warm=1.6)),
        "B": ("Cuero y costilla", lambda r: lay(.2, thump(r, 115, .14, .3), (struck(r, "bone", 430, .06, .5), .004, .5), (fade(leather(r, .13)), .03, .5), warm=1.4)),
        "C": ("Palmada dura", lambda r: lay(.2, burst(r, .07, 700, 4500), (burst(r, .12, 400, 2600), .014, .8), (thump(r, 125, .17, .2), .004, .8), warm=1.7)),
    },
    "hit_slash": {
        "A": ("Tajo limpio", lambda r: lay(.27, burst(r, .03, 1800, 8000), (fade(rub(r, .16, 1200, 6000, 1, .4)), .005, .8), (thump(r, 105, .15, .5), .012, .8), (scrape(r, .16, 1500), .05, .2), warm=1.3)),
        "B": ("Hacha que muerde", lambda r: lay(.28, thump(r, 68, .24, .3), (burst(r, .05, 400, 3000), 0, .8), (struck(r, "wood", 210, .09, .8), .006, .5), (splinters(r, .1, 7, 700), .02, .35), warm=2.2)),
        "C": ("Raja la tela", lambda r: lay(.26, (crackle(r, .22, 48, 900, 6000, 1.2), 0, 1), (thump(r, 125, .1, .6), 0, .6), (fade(cloth(r, .22)), .01, .5))),
    },
    "hit_stab": {
        "A": ("Entra y para", lambda r: lay(.2, (burst(r, .02, 1500, 6500), 0, .7), (fade(rub(r, .07, 900, 4000, 1, .3)), .004, .6), (thump(r, 135, .12, .3), .05, 1), warm=1.4)),
        "B": ("Honda y blanda", lambda r: lay(.2, thump(r, 78, .18, 1), (fade(rub(r, .13, 180, 1100, 1, .5)), .01, .7), warm=1.7)),
        "C": ("Rompe la malla", lambda r: lay(.21, struck(r, "iron", 1500, .05, .8), (chain(r, .15, 9, 2600), .01, .7), (thump(r, 120, .11, .5), .008, .9))),
    },
    "hit_blunt": {
        "A": ("Saco de grano", lambda r: lay(.3, thump(r, 56, .28, .8), (fade(rub(r, .2, 500, 3500, 1, 1)), .01, .4), (burst(r, .06, 150, 900), 0, .8), warm=2)),
        "B": ("Cruje por dentro", lambda r: lay(.28, thump(r, 85, .2, .4), (struck(r, "bone", 260, .1, .7), 0, .7), (crackle(r, .12, 12, 500, 3500), .012, .6), warm=1.8)),
        "C": ("Maza de hierro", lambda r: lay(.32, thump(r, 68, .24, .3), (struck(r, "iron", 250, .24, .7), 0, .6), (burst(r, .04, 500, 5000), 0, .6), warm=1.9)),
    },
    "hit_fist": {
        "A": ("Nudillos", lambda r: lay(.18, struck(r, "bone", 480, .08, .6), (burst(r, .07, 400, 3000), 0, .7), (thump(r, 115, .16, .3), .002, 1), warm=1.7)),
        "B": ("Guante de cuero", lambda r: lay(.2, burst(r, .06, 250, 1500), (thump(r, 100, .13, .8), 0, .8), (fade(leather(r, .13)), .03, .5), warm=1.3)),
        "C": ("Patada con bota", lambda r: lay(.24, thump(r, 66, .2, .5), (struck(r, "hollow_wood", 190, .07, .5), 0, .5), (fade(gravel(r, .13)), .04, .35), warm=2)),
    },
    "hit_claw": {
        "A": ("Tres garras", lambda r: lay(.27, *[(fade(rub(r, .11, 900 + 500 * i, 5500, 1, .5)) + 0.6 * burst(r, .11, 1200, 6000), i * .045, 1 - .15 * i) for i in range(3)], (thump(r, 120, .13, .5), 0, .7))),
        "B": ("Dentellada", lambda r: lay(.28, struck(r, "bone", 620, .05, .9), (struck(r, "bone", 810, .05, .9), .028, .8), (thump(r, 110, .13, .4), .01, .8),
                                          (throat(r, (120, 95), .22, (520, 420), (1300, 1050), .9, .6, 30), .03, .45))),
        "C": ("Zarpazo pesado", lambda r: lay(.33, thump(r, 62, .26, .4), (fade(rub(r, .24, 250, 1900, 1, .7)), .01, .9), (burst(r, .05, 300, 2500), 0, .7), warm=2)),
    },
    "hit_armor": {
        "A": ("Chapa que se abolla", lambda r: lay(.24, struck(r, "iron", 290, .16, .7), (struck(r, "ceramic", 610, .07, .9), .008, .6), (thump(r, 105, .13, .3), 0, .8), warm=2.4)),
        "B": ("Cota de malla", lambda r: lay(.27, chain(r, .24, 30, 2300, 1.8), (thump(r, 95, .15, .7), 0, 1), (burst(r, .05, 400, 3000), 0, .6))),
        "C": ("Peto que resuena", lambda r: lay(.38, struck(r, "bronze", 410, .34, .6), (struck(r, "iron", 830, .22, .6), 0, .4), (thump(r, 125, .12, .4), 0, .6))),
    },
    "hit_stone": {
        "A": ("Salta la esquirla", lambda r: lay(.36, struck(r, "stone", 850, .08, 1), (pebbles(r, .33, 11, 1500), .03, .55), (thump(r, 130, .1, .3), 0, .6))),
        "B": ("Roca maciza", lambda r: lay(.3, thump(r, 72, .22, .4), (struck(r, "stone", 215, .16, .5), 0, .9), (burst(r, .05, 300, 2200), 0, .6), warm=1.8)),
        "C": ("El acero rebota", lambda r: lay(.36, struck(r, "blade", 720, .3, .8), (struck(r, "stone", 480, .1, .9), 0, .9), (thump(r, 120, .13, .3), 0, .8), (struck(r, "blade", 760, .12, .6), .11, .3))),
    },
    "hit_wood": {
        "A": ("Tablón macizo", lambda r: lay(.2, struck(r, "wood", 185, .15, .5), (thump(r, 90, .13, .4), 0, .7), (burst(r, .03, 400, 2600), 0, .5), warm=1.4)),
        "B": ("Saltan astillas", lambda r: lay(.27, struck(r, "wood", 380, .07, 1), (splinters(r, .24, 18, 1200), .008, .8), (burst(r, .04, 900, 6000), 0, .7), (thump(r, 140, .08, .3), 0, .5))),
        "C": ("Muñeco de paja", lambda r: lay(.24, thump(r, 78, .16, .9), (fade(rub(r, .2, 1200, 5500, 1, .7)), .005, .55), (struck(r, "hollow_wood", 150, .13, .2), 0, .5))),
    },
    "hit_bone": {
        "A": ("Hueso seco", lambda r: lay(.24, struck(r, "bone", 620, .13, .9), (struck(r, "bone", 860, .1, .8), .05, .55), (thump(r, 130, .13, .3), 0, .7), warm=1.5)),
        "B": ("Baja por las costillas", lambda r: lay(.3, *[(struck(r, "bone", f * r.uniform(.96, 1.04), .05, .7), i * .038, 1 - .13 * i) for i, f in enumerate((1050, 930, 800, 690, 590, 500))], (thump(r, 120, .08, .5), 0, .5))),
        "C": ("Cráneo hueco", lambda r: lay(.26, struck(r, "ceramic", 330, .13, .5), (struck(r, "hollow_wood", 240, .16, .4), 0, .8), (crackle(r, .12, 6, 1200, 5000), .03, .35))),
    },
    "hit_ghost": {
        "A": ("Suspiro helado", lambda r: lay(.5, burst(r, .06, 900, 5000), (whoosh(r, .45, 700, 3800, .15), 0, .9), (breath(r, .42, (700, 1900), (400, 900), .1, .8), .02, .8))),
        "B": ("Cristal bajo el agua", lambda r: lay(.5, struck(r, "glass", 430, .3, .1), (struck(r, "glass", 610, .25, .1), .05, .5), (faster(water(r, .4, 9, 250, 700, .2), (1.3, .8)), .01, .6), place=.5, wet=.3)),
        "C": ("Tela en el vacío", lambda r: lay(.45, thump(r, 95, .16, 1), (fade(cloth(r, .3, 2)), 0, .7), (throat(r, (240, 170, 110), .4, (600, 480, 350), (1300, 1000, 800), .1, .9, 14), .03, .5))),
    },
    # The only blow with two impacts and a place around it.
    "hit_crit": {
        "A": ("Doble impacto", lambda r: lay(.5, thump(r, 75, .2, .2), (burst(r, .04, 600, 6000), 0, .8), (thump(r, 48, .34, .3), .07, 1.2), (struck(r, "iron", 240, .24, .8), .07, .7), (burst(r, .08, 300, 4000), .07, .9), warm=3, place=.9, wet=.45)),
        "B": ("Acero que canta", lambda r: lay(.6, struck(r, "blade", 560, .5, 1), (struck(r, "blade", 840, .4, .9), .05, .6), (thump(r, 62, .25, .3), 0, 1.1), (burst(r, .05, 700, 7000), 0, .8), warm=2.4, place=.9, wet=.35)),
        "C": ("Trueno y madera rota", lambda r: lay(.55, boom(r, .5, 50, 1300), (struck(r, "wood", 170, .12, 1), 0, .8), (splinters(r, .3, 22, 800), .02, .6), (crackle(r, .16, 14, 800, 6000), .01, .6), warm=2.6)),
    },
    # Defence.
    "parry": {
        "A": ("Filo que resbala", lambda r: lay(.42, struck(r, "blade", 830, .45, .9), (struck(r, "blade", 990, .36, .8), .012, .6), (thump(r, 150, .1, .3), 0, .4), (scrape(r, .24, 1250, (1, 1.5)), .03, .45), (burst(r, .025, 1200, 7000), 0, .6))),
        "B": ("Pesada, con chispas", lambda r: lay(.42, struck(r, "iron", 390, .3, .9), (thump(r, 125, .13, .3), 0, .8), (crackle(r, .32, 22, 3000, 9000), .02, .45), (burst(r, .04, 600, 5000), 0, .7), warm=1.8)),
        "C": ("Seca, en la guarda", lambda r: lay(.28, struck(r, "iron", 690, .14, .9), (struck(r, "wood", 270, .11, .7), .003, .8), (struck(r, "iron", 910, .12, .8), .055, .5), (thump(r, 120, .14, .3), 0, .8), warm=1.7)),
    },
    "block": {
        "A": ("Roble y cuero", lambda r: lay(.32, shield(r, 135, .18), (squeak(r, (210, 170), .16, .3), .08, .2), (leather(r, .16), .05, .35), warm=1.5)),
        "B": ("Umbo de hierro", lambda r: lay(.36, struck(r, "iron", 320, .3, .7), (shield(r, 170, .14), 0, .8), (burst(r, .03, 900, 6000), 0, .4), warm=1.4)),
        "C": ("Pavés que retumba", lambda r: lay(.42, struck(r, "hollow_wood", 82, .32, .2), (thump(r, 55, .3, .5), 0, .9), (splinters(r, .16, 8, 420), .05, .5), (burst(r, .06, 300, 2600), 0, .8), (struck(r, "wood", 260, .14, .7), 0, .6), warm=2.4, place=.3, wet=.2)),
    },
    "dodge": {
        "A": ("Capa al vuelo", lambda r: lay(.28, cloth(r, .26, 2), (whoosh(r, .22, 300, 1300, .35), 0, .7))),
        "B": ("Paso y giro", lambda r: lay(.25, (gravel(r, .15), 0, .8), (thump(r, 120, .08, .6), 0, .6), (whoosh(r, .18, 500, 2200, .5), .05, .6))),
        "C": ("Por los pelos", lambda r: lay(.2, whoosh(r, .18, 1100, 4800, .25), (cloth(r, .08), .09, .35))),
    },
    "miss": {
        "A": ("Aire que se apaga", lambda r: lay(.27, whoosh(r, .27, 170, 850, .12))),
        "B": ("Roza la ropa", lambda r: lay(.2, rub(r, .1, 900, 4500, 1, .3), (whoosh(r, .18, 400, 1800, .4), .01, .6))),
        "C": ("La hoja se pasa", lambda r: lay(.3, whoosh(r, .24, 800, 3400, .6), (scrape(r, .18, 1100, (1.2, 1)), .08, .3), (leather(r, .1), .17, .3))),
    },
    # Bows and crossbows.
    "arrow_shot": {
        "A": ("Tejo y tendón", lambda r: lay(.32, string(r, 82, .22), (struck(r, "wood", 230, .08, .4), 0, .7), (whoosh(r, .24, 900, 3200, .15), .03, .5))),
        "B": ("Latigazo", lambda r: lay(.3, burst(r, .03, 900, 6000), (string(r, 165, .1, .9), 0, .6), (whoosh(r, .27, 1700, 5500, .12), .01, .9))),
        "C": ("Arco largo de guerra", lambda r: lay(.36, thump(r, 88, .16, .4), (string(r, 49, .3, .5), 0, 1), (leather(r, .07), 0, .4), (whoosh(r, .28, 350, 1500, .2), .03, .6), warm=1.7)),
    },
    "crossbow_shot": {
        "A": ("Nuez y golpe", lambda r: lay(.32, (struck(r, "iron", 950, .03, .8), 0, .7), (thump(r, 100, .15, .3), .03, 1), (struck(r, "wood", 210, .1, .7), .03, .8), (whoosh(r, .22, 1000, 3600, .15), .05, .4), warm=1.5)),
        "B": ("Verga de acero", lambda r: lay(.4, struck(r, "iron", 175, .3, .6), (flutter(struck(r, "iron", 350, .3, .3), (40, 30), .8), .01, .7), (burst(r, .03, 700, 5000), 0, .8), warm=1.5)),
        "C": ("Seca, sin eco", lambda r: lay(.24, struck(r, "hollow_wood", 270, .13, .9), (string(r, 130, .14, .8), 0, .6), (burst(r, .07, 500, 3500), 0, .8), (thump(r, 115, .16, .3), 0, .8), (struck(r, "wood", 520, .08, .6), .07, .3), warm=1.8)),
    },
    "arrow_hit": {
        "A": ("Madera que vibra", lambda r: lay(.3, struck(r, "wood", 270, .08, .7), (quiver(r, .28, 105), .01, .55), (burst(r, .02, 800, 5000), 0, .5))),
        "B": ("Cuero y carne", lambda r: lay(.16, thump(r, 110, .12, .7), (burst(r, .05, 300, 2200), 0, .9), (leather(r, .08), .02, .4), warm=1.4)),
        "C": ("Punta en la malla", lambda r: lay(.22, struck(r, "iron", 1150, .07, .9), (chain(r, .16, 8, 2700), .01, .4), (struck(r, "hollow_wood", 210, .09, .5), .004, .9))),
    },
    "arrow_miss": {
        "A": ("Tierra blanda", lambda r: lay(.4, thump(r, 95, .11, .8), (burst(r, .08, 250, 1700), 0, .8), (quiver(r, .37, 88, 22), .015, .6))),
        "B": ("Rebota en la piedra", lambda r: lay(.42, struck(r, "stone", 900, .1, 1), (thump(r, 135, .1, .3), 0, .7), (burst(r, .06, 500, 4000), 0, .5), (struck(r, "hollow_wood", 440, .1, .6), .1, .7), (struck(r, "hollow_wood", 520, .09, .6), .2, .5), (struck(r, "hollow_wood", 480, .08, .6), .27, .35), (pebbles(r, .2, 5), .03, .3))),
        "C": ("Entre la hierba", lambda r: lay(.36, rub(r, .16, 1500, 6000, 1, .8) + .5 * burst(r, .16, 1200, 6000), (quiver(r, .3, 165, 34), .03, .5), (thump(r, 130, .07, .7), .03, .5))),
    },
    # Drawing and sheathing: the same scabbard in each letter.
    "weapon_draw": {
        "A": ("Acero que canta", lambda r: lay(.65, (scrape(r, .3, 880, (.9, 1.35)), 0, .9), (struck(r, "blade", 1010, .36, .3), .26, .6), (leather(r, .12), 0, .35))),
        "B": ("Cuero viejo", lambda r: lay(.42, leather(r, .32, 2), (squeak(r, (260, 380), .22, .3), .04, .2), (struck(r, "iron", 640, .07, .4), .3, .55), (thump(r, 140, .08, .6), .3, .4))),
        "C": ("De un tirón", lambda r: lay(.34, (struck(r, "wood", 420, .05, .8), 0, .6), (scrape(r, .13, 1300, (.8, 1.7), 120), .02, 1), (whoosh(r, .2, 700, 3500, .4), .11, .6))),
    },
    "weapon_sheathe": {
        "A": ("Acero que se calla", lambda r: lay(.46, (scrape(r, .3, 880, (1.35, .85)), 0, .9), (struck(r, "iron", 520, .08, .5), .29, .8), (thump(r, 130, .1, .6), .29, .6))),
        "B": ("Cuero viejo", lambda r: lay(.42, leather(r, .3), (struck(r, "iron", 430, .06, .3), .27, .45), (thump(r, 105, .12, .8), .27, .7))),
        "C": ("De un empujón", lambda r: lay(.36, (scrape(r, .15, 1300, (1.6, .8), 120), 0, .8), (struck(r, "wood", 300, .14, .8), .14, 1), (thump(r, 110, .14, .5), .14, .8), (struck(r, "iron", 820, .12, .7), .145, .5))),
    },
    # Warnings about the fight: low, so that they do not cover the blows.
    "combat_enter": {
        "A": ("Tambor y acero", lambda r: lay(.8, synth.war_drum(r), (burst(r, .06, 200, 1600), 0, .4), (scrape(r, .5, 640, (.8, 1.5), 160), .06, .2), (synth.war_drum(r), .3, .5), warm=1.8)),
        "B": ("Cuerno ahogado", lambda r: lay(.8, (synth.horn(midi_hz(41), .6, r), 0, 1), (synth.horn(midi_hz(42), .5, r), .08, .4), (thump(r, 65, .25, .6), 0, .8))),
        "C": ("Puño que aprieta", lambda r: lay(.72, (breath(r, .36, (400, 1000), (700, 1900), .6, .2), 0, .6), (squeak(r, (150, 210), .3, .3), .1, .35), (thump(r, 60, .3, .6), .36, 1), (leather(r, .2), .3, .5), warm=1.3)),
    },
    "combat_leave": {
        "A": ("Tambor que se aleja", lambda r: lay(1.0, (synth.frame_drum(r), 0, .9), (synth.frame_drum(r), .3, .45), (cloth(r, .3), .05, .15), place=.9, wet=.35, end=.3)),
        "B": ("Cuerno que baja", lambda r: lay(1.0, (synth.horn(midi_hz(48), .35, r), 0, .8), (synth.horn(midi_hz(41), .6, r), .3, .9), end=.25)),
        "C": ("Suelta el aire", lambda r: lay(.9, breath(r, .8, (650, 1300), (350, 850), .08, .8), (leather(r, .3), .12, .3), (thump(r, 90, .15, .9), .3, .35), end=.2)),
    },
    "low_health": {
        "A": ("Corazón cercano", lambda r: lay(.8, heart(r, 55), (burst(r, .1, 200, 1100), 0, .5), (burst(r, .08, 200, 900), .27, .35), warm=2.4)),
        "B": ("Con aliento corto", lambda r: lay(1.0, heart(r, 66, .22), (breath(r, .28, (500, 1300), (650, 1700), .5, .4), .28, .4), (breath(r, .36, (650, 1500), (400, 1000), .2, .7), .58, .45))),
        "C": ("Sangre en los oídos", lambda r: lay(1.0, flutter(rub(r, .95, 180, 900, 2, .1), 2.1, .4), (synth.frame_drum(r), .02, .9), (synth.frame_drum(r), .3, .6))),
    },
    # Falls.
    "knockdown": {
        "A": ("Rodillas y hierro", lambda r: lay(.55, (thump(r, 100, .14, .4), 0, .7), (thump(r, 58, .28, .5), .14, 1.1), (struck(r, "iron", 460, .1, .6), .15, .5), (chain(r, .3, 14, 1700), .15, .4), warm=1.7)),
        "B": ("De espaldas, sin aire", lambda r: lay(.5, thump(r, 52, .3, .4), (burst(r, .09, 150, 1300), 0, .8), (throat(r, (170, 125, 90), .26, (620, 500, 400), (1200, 1050, 900), .3, .7), .04, .55), warm=1.6)),
        "C": ("Resbala por la grava", lambda r: lay(.6, thump(r, 78, .2, .4), (gravel(r, .5) * np.linspace(1.4, .5, samples(.5)), .03, .8), (pebbles(r, .3, 8), .2, .3))),
    },
    "body_fall": {
        "A": ("Ropa y peso", lambda r: lay(.62, (thump(r, 92, .15, .8), 0, .6), (cloth(r, .3), .03, .45), (thump(r, 54, .32, .7), .2, 1.1), (burst(r, .1, 150, 900), .2, .5), warm=1.4)),
        "B": ("Con toda la malla", lambda r: lay(.75, (chain(r, .22, 10, 1900, 1), 0, .4), (thump(r, 60, .3, .5), .1, 1), (fade(chain(r, .6, 34, 1700, 2)), .1, .8), (struck(r, "iron", 330, .12, .4), .12, .4))),
        "C": ("Suelta el arma", lambda r: lay(.85, thump(r, 66, .28, .6), (burst(r, .1, 180, 1200), 0, .5), (burst(r, .06, 250, 2500), .27, .5), (struck(r, "iron", 430, .24, .8), .27, .6), (struck(r, "blade", 590, .2, .6), .275, .3), (struck(r, "iron", 480, .2, .7), .4, .45), (struck(r, "iron", 450, .16, .6), .48, .28))),
    },
    "duel_win": {
        "A": ("Cuerno corto", lambda r: lay(1.5, (synth.horn(midi_hz(57), .22, r), 0, .8), (synth.horn(midi_hz(62), .85, r), .24, 1), (synth.horn(midi_hz(69), .8, r), .28, .5), (synth.war_drum(r), .24, .8), place=.8, wet=.2, end=.3)),
        "B": ("Escudos y vítores", lambda r: lay(1.4, (shield(r, 140), 0, .8), (shield(r, 150), .2, .8), (shield(r, 120), .4, 1), (wide(r, 135, 215, .8), .42, .8), place=.4, wet=.2, end=.25)),
        "C": ("Salterio y campana", lambda r: lay(1.7, (notes(r, synth.dulcimer, ((62, 0, .7), (69, .12, .8), (74, .24, 1), (78, .36, .8)), .6), 0, 1), (synth.bell(midi_hz(74), .2, r, 1.8), .36, .5), (synth.tabor(r), 0, .5), (synth.tabor(r), .36, .7), end=.5)),
    },
}
