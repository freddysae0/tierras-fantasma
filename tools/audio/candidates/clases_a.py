"""Versions of the family clases_a: what the warrior, paladin, hunter, rogue
and monk sound like.

Each class keeps to its own materials, so that it is recognised in the middle
of a battle: throat, shield and ground; bronze and light; string and wood;
edge and cloth; air, body and bell.
"""
from candidates.armas import (breath, burst, chain, cloth, fade, flutter, gravel, lay, leather, pebbles, quiver, scrape, shield,
                              splinters, string, wide)
from candidates.kit import *


# --- building blocks ----------------------------------------------------------

def boot(r, f=85): return mix((thump(r, f, 0.14, 0.4), 0, 1.0), (burst(r, 0.07, 250, 2200), 0, 0.6), (chain(r, 0.08, 3, 1900), 0.01, 0.15))


def shout(r, points, seconds, rough=0.7):
    """A man's throat that opens from "o" to "a"."""
    return throat(r, points, seconds, (480, 720, 700, 520), (950, 1250, 1200, 1000), rough, 0.35, 34)


def flag(r, seconds, first=13, last=7):
    """Heavy cloth that the wind shakes and lets go."""
    n = samples(seconds)
    x = filtered(r.standard_normal(n), 180, 2400) * decay(n, seconds * 1.6)
    return flutter(x, (first, last), 0.9) * envelope(n, 0.02, seconds * 0.3)


def light(r, line, seconds, rise=0.05, gap=0.05):
    """Light on metal: little bronzes that are rubbed more than struck, and air."""
    parts = []
    for i, note in enumerate(line):
        x = struck(r, "bronze", midi_hz(note), seconds * 0.9, 0.0)
        parts.append((x * envelope(len(x), rise, seconds * 0.3), i * gap, 0.6))
    return mix(*parts, (whoosh(r, seconds, 1800, 6000, 0.2), 0, 0.25))


def voices(r, line, seconds): return mix(*[(synth.choir(midi_hz(m), seconds, r), 0, 1.0) for m in line])


def arrows(r, seconds, count, low=900, high=4200):
    """Many arrows that go by, each with its own note."""
    return mix(*[(whoosh(r, r.uniform(0.16, 0.3), low * k, high * k, 0.25), seconds * (i + r.uniform(0, 0.8)) / count, r.uniform(0.4, 1)) for i, k in enumerate(r.uniform(0.7, 1.3, count))])


def hits(r, seconds, count, piece, start=0.0):
    """Blows that arrive when they want."""
    return [(piece(r), start + seconds * (i + r.uniform(0, 0.8)) / count, r.uniform(0.45, 1)) for i in range(count)]


def slap(r, f=130): return mix((burst(r, 0.07, 500, 3500), 0, 1.0), (thump(r, f, 0.13, 0.3), 0.002, 0.9))
def coins(r, count=5, gap=0.05): return [(metal(r, r.uniform(1900, 2900), 0.16, 5), i * gap + r.uniform(0, 0.02), r.uniform(0.4, 0.8)) for i in range(count)]


# --- the versions ----------------------------------------------------------------

VERSIONS = {
    # Warrior: throat, shield and ground.
    "warrior_shout": {
        "A": ("Un solo grito ronco", lambda r: lay(1.0, shout(r, (115, 185, 175, 105), .85), (shield(r, 120), 0, .7), (thump(r, 60, .25, .4), 0, .6), warm=1.8, place=.5, wet=.2, end=.2)),
        "B": ("Toda la mesnada", lambda r: lay(1.15, (wide(r, 120, 185, .75), .02, 1), (wide(r, 95, 150, .7), .05, .7), (shield(r, 130), 0, .7), (shield(r, 150), .19, .5), (shield(r, 110), .38, .7), place=.6, wet=.2, end=.25)),
        "C": ("Tres golpes de escudo", lambda r: lay(1.0, (shield(r, 150), 0, .8), (shield(r, 150), .22, .8), (shield(r, 95, .35), .44, 1.2), (struck(r, "iron", 300, .3, .6), .44, .4),
                                                     (shout(r, (150, 170, 120, 95), .35), .44, .9), warm=1.7)),
    },
    "warrior_charge": {
        "A": ("Botas y choque", lambda r: lay(.9, *[(boot(r, 80 + 5 * i), at, .45 + .12 * i) for i, at in enumerate((0, .17, .31, .42))], (shield(r, 110, .3), .53, 1.4), (struck(r, "iron", 260, .28, .8), .53, .8), warm=2)),
        "B": ("Grito y embestida", lambda r: lay(.9, (shout(r, (105, 140, 185, 215), .52), 0, .7), (whoosh(r, .5, 250, 2000, .9), .02, .6), (thump(r, 52, .32, .3), .5, 1.5), (burst(r, .1, 300, 4500), .5, 1), warm=2)),
        "C": ("El suelo se acerca", lambda r: lay(1.0, (flutter(burst(r, .55, 60, 700)[::-1], (9, 17), .8), 0, .6), (chain(r, .55, 22, 1700, .8), 0, .3), (boot(r), 0, .5), (boom(r, .5, 48, 1200), .5, 1.4), warm=2.2)),
    },
    "warrior_whirl": {
        "A": ("Tres vueltas de acero", lambda r: lay(.85, *[(mix(whoosh(r, d, 380 + 90 * i, 2400 + 500 * i, .4), (scrape(r, d * .8, 900 + 90 * i), .02, .12)), at, .7 + .15 * i) for i, (at, d) in enumerate(((0, .32), (.24, .29), (.45, .36)))])),
        "B": ("Siega y alcanza", lambda r: lay(.8, whoosh(r, .7, 300, 1700, .4), *[(mix((thump(r, 95, .13, .4), 0, 1), (rub(r, .08, 900, 5000, 1, .4), 0, .6), (struck(r, "iron", 620 + 60 * i, .1, .6), 0, .3)), .1 + .19 * i, .9) for i in range(3)], warm=1.5)),
        "C": ("Rueda de hierro", lambda r: lay(.85, flutter(mix(whoosh(r, .8, 160, 900, .7), (scrape(r, .75, 480, (.8, 1.3), 160), 0, .5)), (6, 15), .92), (struck(r, "iron", 280, .2, .6), 0, .6), warm=1.6, end=.15)),
    },
    "warrior_slam": {
        "A": ("Trueno bajo los pies", lambda r: lay(1.0, boom(r, .9, 46, 700), (burst(r, .08, 300, 4000), 0, .6), (fade(rub(r, .8, 90, 700, 3, .5)), .03, .7), warm=2.6, end=.25)),
        "B": ("Losa que se parte", lambda r: lay(.85, thump(r, 64, .3, .3), (struck(r, "stone", 170, .22, .9), 0, 1), (crackle(r, .3, 18, 400, 4500), .02, .7), (pebbles(r, .7, 24, 800), .08, .6), warm=1.8)),
        "C": ("Maza y eco de sala", lambda r: lay(1.2, synth.war_drum(r), (struck(r, "iron", 190, .4, .8), 0, .7), (burst(r, .07, 300, 3500), 0, .8), warm=2.2, place=1.1, wet=.45, end=.35)),
    },
    "warrior_execute": {
        "A": ("Baja el hacha", lambda r: lay(.65, (whoosh(r, .2, 350, 3000, .75), 0, .55), (thump(r, 50, .36, .3), .15, 1.4), (struck(r, "wood", 130, .2, 1), .15, 1), (burst(r, .06, 400, 5000), .15, .9), warm=2.3)),
        "B": ("Un golpe y silencio", lambda r: lay(.75, thump(r, 44, .3, .2), (burst(r, .1, 150, 2500), 0, 1.2), (shout(r, (170, 150, 110, 90), .16), 0, .5), (chain(r, .22, 8, 1300), .42, .22), warm=3.2)),
        "C": ("Acero y campana muda", lambda r: lay(.8, struck(r, "bronze", 105, .6, .6), (struck(r, "blade", 480, .4, 1), 0, .6), (thump(r, 62, .25, .3), 0, 1), (scrape(r, .1, 1500), 0, .4), warm=2, place=.6, wet=.25, end=.25)),
    },
    "warrior_banner": {
        "A": ("Asta en tierra y tela", lambda r: lay(1.15, thump(r, 72, .25, .6), (struck(r, "wood", 165, .16, .6), 0, .8), (burst(r, .09, 250, 1800), 0, .6), (flag(r, .95), .12, .65), end=.2)),
        "B": ("Con anillas de hierro", lambda r: lay(1.1, struck(r, "stone", 330, .12, .8), (struck(r, "iron", 520, .3, .6), 0, .6), (thump(r, 95, .16, .4), 0, .9), (chain(r, .8, 22, 1500, 1.5), .05, .5), (flag(r, .7, 9, 5), .15, .3), end=.2)),
        "C": ("Tambor y cuerno", lambda r: lay(1.3, synth.war_drum(r), (struck(r, "wood", 150, .14, .6), 0, .5), (synth.horn(midi_hz(50), .85, r), .1, .5), (synth.horn(midi_hz(57), .8, r), .16, .35), (flag(r, .9), .15, .3), end=.3)),
    },
    # Paladin: bronze and light.
    "paladin_hammer": {
        "A": ("Vuela girando y da", lambda r: lay(.95, (flutter(whoosh(r, .4, 350, 2300, .75), (15, 24), .85), 0, .7), (struck(r, "bronze", 240, .55, .7), .34, 1.1), (thump(r, 75, .22, .3), .34, 1.1), (burst(r, .05, 600, 5000), .34, .6), warm=1.6, end=.2)),
        "B": ("Yunque de la orden", lambda r: lay(.9, struck(r, "bronze", 175, .7, .9), (struck(r, "iron", 530, .4, .9), 0, .6), (thump(r, 68, .25, .3), 0, 1), (light(r, (74, 81), .6), .08, .3), warm=1.6, end=.25)),
        "C": ("Revienta en luz", lambda r: lay(1.0, boom(r, .45, 62, 1600), (struck(r, "bronze", 330, .3, .5), 0, .5), (light(r, (69, 74, 78, 81), .8, .02, .035), .05, .8), (whoosh(r, .5, 900, 5000, .15), .03, .4), end=.25)),
    },
    "paladin_judgement": {
        "A": ("Mazo de juez", lambda r: lay(1.1, struck(r, "wood", 175, .15, 1), (thump(r, 85, .18, .3), 0, .9), (struck(r, "wood", 160, .17, 1), .2, 1.1), (thump(r, 70, .24, .3), .2, 1.1), (synth.bell(midi_hz(62), .2, r, 1.1), .2, .7), warm=1.4, end=.3)),
        "B": ("Cae la campana", lambda r: lay(1.25, synth.bell(midi_hz(50), .3, r, 1.7), (struck(r, "iron", 290, .5, .9), 0, .8), (struck(r, "bronze", 440, .7, .7), 0, .5), (boom(r, .4, 52, 1800), 0, .9), warm=1.8, end=.4)),
        "C": ("Habla el tribunal", lambda r: lay(1.2, struck(r, "hollow_wood", 130, .2, .6), (thump(r, 60, .28, .4), 0, .9), (voices(r, (50, 57, 62), .55), 0, 1), (voices(r, (51,), .3), 0, .3), place=1.0, wet=.3, end=.35)),
    },
    "paladin_shield": {
        "A": ("Puerta de bronce", lambda r: lay(1.15, struck(r, "bronze", 118, .75, .3), (thump(r, 66, .28, .5), 0, 1), (struck(r, "iron", 420, .1, .6), .09, .4), (light(r, (69, 74), .8), .1, .45), warm=1.4, end=.3)),
        "B": ("Se levanta la luz", lambda r: lay(1.2, light(r, (62, 69, 74, 78, 81), .85, .03, .07), (whoosh(r, .7, 500, 4000, .7), 0, .5), (struck(r, "glass", 590, .5, .1), .36, .3), end=.35)),
        "C": ("Roble y coro", lambda r: lay(1.2, shield(r, 125), (shield(r, 105), .11, .8), (voices(r, (57, 62, 69), .6), .08, .9), place=.8, wet=.2, end=.35)),
    },
    "paladin_consecrate": {
        "A": ("Brasas de altar", lambda r: lay(1.6, struck(r, "bronze", 147, .8, .2), (whoosh(r, .9, 150, 1100, .2), 0, .9), (crackle(r, 1.5, 55, 900, 7000, 1.3), .03, .45), (thump(r, 60, .3, .6), 0, .7), end=.5)),
        "B": ("Incensario y campana", lambda r: lay(1.7, synth.bell(midi_hz(69), .2, r, 1.6), (chain(r, .35, 14, 2100, 1), 0, .4), (chain(r, .3, 9, 1900, 1), .55, .25), (hiss(r, 1.3, 1500, 6000), .05, .35), end=.5)),
        "C": ("El suelo canta", lambda r: lay(1.8, thump(r, 54, .35, .5), (struck(r, "stone", 150, .2, .3), 0, .6), (voices(r, (45, 52, 57), 1.0), .02, 1), (crackle(r, 1.2, 18, 1200, 6000, 1), .2, .2), place=1.2, wet=.3, end=.5)),
    },
    "paladin_aura": {
        "A": ("Coro breve", lambda r: lay(1.5, voices(r, (57, 62, 66), .8), (synth.bell(midi_hz(74), .2, r, 1.1), .05, .25), place=1.2, wet=.3, end=.5)),
        "B": ("Cuerno y destello", lambda r: lay(1.3, (synth.horn(midi_hz(50), .9, r), 0, .8), (synth.horn(midi_hz(57), .85, r), .06, .7), (light(r, (74, 78, 81), .8), .22, .4), end=.4)),
        "C": ("Cuencos de bronce", lambda r: lay(1.5, *[(struck(r, "bronze", midi_hz(m) * k, 1.2, .1) * envelope(samples(1.2), .03, .5), at, .8) for m, at in ((50, 0), (57, .14), (62, .28)) for k in (1, 1.006)], (cloth(r, .3), 0, .2), end=.5)),
    },
    # Hunter: string and wood.
    "hunter_aim": {
        "A": ("Cuerda que cruje", lambda r: lay(.95, squeak(r, (170, 330), .85, .35), (rub(r, .8, 400, 2600, 1, .9), 0, .5), (string(r, 98, .15, .4), 0, .3))),
        "B": ("La madera se dobla", lambda r: lay(.95, (grains(r, .85, 26, lambda r: struck(r, "hollow_wood", r.uniform(190, 420), r.uniform(.03, .08), .5), .8, .2), 0, .9), (squeak(r, (95, 140), .8, .5, .9), 0, .45), (struck(r, "wood", 300, .06, .4), 0, .6))),
        "C": ("Aliento contenido", lambda r: lay(1.0, (struck(r, "wood", 520, .06, .5), 0, .6), (breath(r, .6, (450, 1300), (750, 2000), .5, .15), .03, .7), (leather(r, .5), .15, .4), (string(r, 73, .3, .3), .62, .55), end=.2)),
    },
    "hunter_shot": {
        "A": ("Silba y se clava", lambda r: lay(.62, string(r, 88, .2), (burst(r, .03, 700, 5000), 0, .6), (whoosh(r, .3, 1400, 5000, .2), .02, .6), (struck(r, "wood", 260, .09, .8), .33, .6), (quiver(r, .24, 110), .335, .35))),
        "B": ("Cuerda gruesa, seca", lambda r: lay(.45, thump(r, 82, .2, .2), (string(r, 62, .3, .8), 0, 1), (struck(r, "wood", 190, .12, .8), 0, .9), (burst(r, .04, 500, 5000), 0, .8), (whoosh(r, .3, 600, 2400, .15), .02, .5), warm=2.4)),
        "C": ("La flecha zumba", lambda r: lay(.6, struck(r, "wood", 330, .07, .7), (burst(r, .04, 900, 6000), 0, .7), (flutter(whoosh(r, .52, 700, 3000, .12), (62, 38), .85), .01, 1), (flutter(tone((330, 190), .5, .45, (1, .6, .5, .3), .02), (62, 38)), .01, .3))),
    },
    "hunter_volley": {
        "A": ("Nube que cae en tierra", lambda r: lay(1.7, burst(r, .06, 600, 4000), (arrows(r, .7, 16), 0, .8), *hits(r, .85, 13, lambda r: mix((thump(r, r.uniform(90, 140), .1, .7), 0, 1), (burst(r, .06, 300, 2400), 0, .8)), .5), end=.2)),
        "B": ("Virotes contra escudos", lambda r: lay(1.6, struck(r, "iron", 850, .05, .7), (arrows(r, .5, 9, 700, 2800), .02, .5), *hits(r, 1.1, 14, lambda r: mix((struck(r, "hollow_wood", r.uniform(150, 260), .12, .7), 0, 1), (struck(r, "iron", r.uniform(900, 1500), .05, .8), 0, .35)), .2), end=.2)),
        "C": ("Fila de arqueros", lambda r: lay(1.7, *[(mix((string(r, r.uniform(75, 110), .2), 0, 1), (burst(r, .04, 600, 4500), 0, .6)), i * .055 + r.uniform(0, .02), r.uniform(.6, 1)) for i in range(8)], (arrows(r, .6, 14, 1100, 5000), .15, .8), (gravel(r, .6), .8, .3), *hits(r, .65, 9, lambda r: mix((thump(r, r.uniform(90, 130), .1, .8), 0, 1), (burst(r, .05, 300, 2200), 0, .6)), .85), end=.2)),
    },
    "hunter_trap": {
        "A": ("Dientes de hierro", lambda r: lay(.55, struck(r, "iron", 370, .22, 1), (struck(r, "iron", 560, .16, 1), .024, .9), (burst(r, .04, 700, 7000), 0, .9), (thump(r, 100, .15, .3), 0, .8), (chain(r, .4, 12, 1400), .06, .4), warm=1.9)),
        "B": ("Muelle y cadena", lambda r: lay(.75, (struck(r, "iron", 900, .04, .7), 0, .6), (flutter(struck(r, "iron", 230, .5, .6), (30, 18), .8), .05, 1), (thump(r, 85, .15, .4), .05, .8), (chain(r, .55, 26, 1100, 1), .1, .5))),
        "C": ("Lazo y estaca", lambda r: lay(.6, struck(r, "wood", 240, .1, 1), (struck(r, "hollow_wood", 170, .16, .7), .05, 1), (squeak(r, (200, 420), .25, .4), .06, .4), (rub(r, .3, 500, 3000, 1, .9), .06, .5), (string(r, 70, .2, .5), .3, .5), warm=1.4)),
    },
    "hunter_net": {
        "A": ("Cuerda que envuelve", lambda r: lay(.75, flutter(whoosh(r, .4, 250, 1500, .4), 13, .6), (rub(r, .45, 350, 2600, 3, .9), .22, .8), (thump(r, 95, .15, .9), .25, .6))),
        "B": ("Con plomos que caen", lambda r: lay(.8, whoosh(r, .35, 350, 1900, .4), (cloth(r, .3), .15, .4), *hits(r, .32, 9, lambda r: mix((struck(r, "stone", r.uniform(300, 520), .06, .4), 0, 1), (thump(r, 120, .08, .7), 0, .8)), .26))),
        "C": ("Se tensa de golpe", lambda r: lay(.65, whoosh(r, .22, 500, 2500, .5), (squeak(r, (150, 480), .24, .3), .15, .5), (string(r, 65, .22, .6), .36, .9), (burst(r, .06, 300, 3000), .36, .8), (thump(r, 90, .2, .4), .36, .8), warm=1.4)),
    },
    "hunter_mark": {
        "A": ("Silbido entre dedos", lambda r: lay(.8, mix((synth.whistle(midi_hz(83), .12, r), 0, .8), (faster(synth.whistle(midi_hz(84), .42, r), (.9, 1.18, .95)), .15, 1)), (breath(r, .5, (1500, 3000), (1200, 2600), .1, .5), 0, .3), place=.5, wet=.25, end=.2)),
        "B": ("Reclamo de madera", lambda r: lay(.85, *[(throat(r, (330, 420, 300), .19, (700, 950, 650), (1500, 1800, 1400), .35, .5, 12) + .5 * rub(r, .19, 500, 2500, 1, .8), at, v) for at, v in ((0, .7), (.24, .9), (.48, 1))], (struck(r, "hollow_wood", 420, .06, .4), 0, .5), place=.4, wet=.2)),
        "C": ("Cuerno de montería", lambda r: lay(1.0, (synth.horn(midi_hz(62), .14, r), 0, .8), (synth.horn(midi_hz(62), .1, r), .2, .7), (synth.horn(midi_hz(69), .4, r), .36, 1), place=.8, wet=.25, end=.3)),
    },
    "hunter_feign": {
        "A": ("Rodillas y a tierra", lambda r: lay(.85, thump(r, 105, .14, .6), (leather(r, .35), .05, .4), (thump(r, 60, .3, .7), .28, 1.2), (gravel(r, .2), .29, .4), (struck(r, "hollow_wood", 260, .08, .3), .42, .4), warm=1.4)),
        "B": ("Suspiro teatral", lambda r: lay(1.0, (throat(r, (210, 230, 150, 85), .5, (650, 700, 520, 420), (1200, 1250, 1050, 900), .15, .55), 0, .9), (cloth(r, .35), .35, .4), (thump(r, 72, .25, .8), .52, .9), (burst(r, .1, 150, 1000), .52, .4), end=.2)),
        "C": ("Se le cae el arco", lambda r: lay(.9, thump(r, 66, .28, .7), (cloth(r, .25), 0, .4), (struck(r, "wood", 340, .1, .7), .27, .7), (string(r, 105, .25, .5), .27, .5), (struck(r, "wood", 390, .08, .6), .41, .5), (struck(r, "wood", 370, .07, .5), .5, .3))),
    },
    # Rogue: edge and cloth. Going in and coming out go together in each letter.
    "rogue_stealth": {
        "A": ("Se cierra la capa", lambda r: lay(.8, cloth(r, .3), (faster(whoosh(r, .6, 250, 1700, .1), (1.2, .9)), .05, .8), (thump(r, 105, .12, 1), .2, .3), end=.3)),
        "B": ("Se deshace en humo", lambda r: lay(1.0, burst(r, .9, 150, 1500), (hiss(r, .7, 1500, 6000, .3), .02, .3), (thump(r, 80, .25, 1), 0, .6), end=.5)),
        "C": ("Guarda el filo", lambda r: lay(.75, (scrape(r, .3, 1050, (1.3, .8)), 0, .5), (leather(r, .3), 0, .5), (breath(r, .4, (700, 1800), (350, 900), .1, .8), .28, .7), end=.25)),
    },
    "rogue_unstealth": {
        "A": ("Se abre la capa", lambda r: lay(.42, cloth(r, .2), (burst(r, .06, 500, 4000), .12, .9), (whoosh(r, .28, 400, 2300, .3), .1, .8))),
        "B": ("Se rasga el humo", lambda r: lay(.5, swell(burst(r, .24, 200, 2500)[::-1] + .4 * hiss(r, .24, 1500, 6000), .3), (thump(r, 90, .18, .6), .22, 1), (burst(r, .14, 300, 3500), .22, .7))),
        "C": ("Asoma el filo", lambda r: lay(.5, (scrape(r, .17, 1050, (.8, 1.5)), 0, .8), (struck(r, "blade", 1180, .28, .3), .15, .4), (leather(r, .15), 0, .5), (breath(r, .16, (500, 1400), (800, 2200), .3, .5), .1, .4))),
    },
    "rogue_backstab": {
        "A": ("Siseo y golpe hondo", lambda r: lay(.45, (whoosh(r, .13, 1400, 5500, .7), 0, .5), (thump(r, 70, .28, .4), .1, 1.3), (burst(r, .04, 700, 6000), .1, .9), (fade(rub(r, .18, 500, 2800, 1, .5)), .11, .5), warm=2.2)),
        "B": ("Capa, filo, silencio", lambda r: lay(.5, (cloth(r, .16), 0, .7), (thump(r, 125, .14, .4), .15, 1), (scrape(r, .1, 1600, (.9, 1.4)), .13, .5), (struck(r, "blade", 1050, .3, .5), .16, .4), warm=1.4)),
        "C": ("Dos veces, seco", lambda r: lay(.36, thump(r, 115, .14, .3), (burst(r, .05, 600, 5000), 0, .9), (thump(r, 78, .2, .3), .13, 1.3), (struck(r, "bone", 380, .1, .7), .13, .7), (burst(r, .05, 400, 4000), .13, .9), warm=2.4)),
    },
    "rogue_poison": {
        "A": ("Gotas en el acero", lambda r: lay(.9, *[(mix((bubble(r, f, .09), 0, 1), (burst(r, .02, 1500, 6000), 0, .25), (struck(r, "blade", 760, .16, .2), 0, .25)), at, .8) for f, at in ((750, 0), (900, .17), (680, .3))], (scrape(r, .45, 980, (.9, 1.2)), .34, .45), (cloth(r, .5), .3, .2), end=.15)),
        "B": ("Corcho, frasco y trapo", lambda r: lay(.95, (struck(r, "hollow_wood", 520, .05, .6), 0, .8), (bubble(r, 380, .07), .005, .8), (struck(r, "ceramic", 900, .1, .4), .09, .4), (water(r, .3, 7, 400, 1100, .2), .15, .6), (cloth(r, .42, 3), .45, .7))),
        "C": ("Hierve espeso", lambda r: lay(.9, water(r, .85, 26, 160, 520, .15), (hiss(r, .8, 1800, 6500, .5), 0, .35), (scrape(r, .25, 700), 0, .2), end=.25)),
    },
    "rogue_blind": {
        "A": ("Puñado de tierra", lambda r: lay(.55, whoosh(r, .2, 500, 2500, .3), (rub(r, .4, 1000, 6000, 1, 1), .05, .8), (pebbles(r, .35, 14, 1700), .12, .4))),
        "B": ("Bolsa que revienta", lambda r: lay(.7, thump(r, 125, .14, .5), (burst(r, .06, 400, 3500), 0, .9), (burst(r, .6, 700, 5000), .01, .6), (cloth(r, .1), 0, .4), warm=1.4, end=.3)),
        "C": ("Polvo y tos", lambda r: lay(.75, burst(r, .22, 900, 6000), *[(mix((throat(r, (165, 130), .13, (600, 480), (1300, 1100), .6, .9), 0, 1), (burst(r, .06, 400, 3000), 0, .8)), at, v) for at, v in ((.2, .9), (.38, .7))])),
    },
    "rogue_knives": {
        "A": ("Abanico que silba", lambda r: lay(.65, *[(mix((whoosh(r, .1, 900 + 150 * i, 3600 + 280 * i, .3), 0, 1), (struck(r, "blade", 800 + 60 * i, .14, .4), .01, .4)), i * .085, .7 + .05 * i) for i in range(7)])),
        "B": ("Se clavan en madera", lambda r: lay(.8, whoosh(r, .25, 900, 4000, .3), *[(mix((struck(r, "wood", r.uniform(230, 360), .1, .9), 0, 1), (struck(r, "blade", r.uniform(700, 900), .14, .5), 0, .3), (burst(r, .03, 800, 5000), 0, .5)), .17 + i * .075 + r.uniform(0, .02), r.uniform(.6, 1)) for i in range(6)], warm=1.3)),
        "C": ("Rueda de filos", lambda r: lay(.75, (flutter(scrape(r, .65, 760, (.8, 1.5), 150), (12, 26), .9), 0, .8), (flutter(whoosh(r, .65, 500, 2600, .6), (12, 26), .7), 0, .8), (leather(r, .1), 0, .5), end=.15)),
    },
    "rogue_steal": {
        "A": ("Dedos y monedas", lambda r: lay(.5, (cloth(r, .3, 3), 0, .5), *[(x, at + .16, v) for x, at, v in coins(r, 5, .045)])),
        "B": ("Corta la bolsa", lambda r: lay(.55, (scrape(r, .06, 1700, (.9, 1.5)), 0, .7), (burst(r, .025, 1200, 6000), .05, .6), (thump(r, 145, .11, .8), .2, .9), (leather(r, .16), .18, .5), *[(x, at + .2, v * .45) for x, at, v in coins(r, 5, .03)])),
        "C": ("Llaves en el cuero", lambda r: lay(.5, leather(r, .4, 2), (chain(r, .3, 9, 1500, 1), .08, .5), (struck(r, "iron", 780, .12, .4), .3, .35))),
    },
    # Monk: air, body and bell.
    "monk_palm": {
        "A": ("Palma y aire", lambda r: lay(.42, slap(r), (whoosh(r, .36, 350, 2200, .12), .01, .6), warm=1.6)),
        "B": ("Onda hueca", lambda r: lay(.45, thump(r, 62, .3, .7), (struck(r, "hollow_wood", 115, .28, .2), 0, .9), (burst(r, .05, 250, 1600), 0, .7), (breath(r, .22, (700, 1500), (400, 900), .05, .8), .01, .35), warm=1.9)),
        "C": ("Un eco de bronce", lambda r: lay(.6, slap(r, 110), (struck(r, "bronze", 262, .5, .2), .004, .45), (whoosh(r, .4, 500, 2600, .12), .01, .35), end=.2)),
    },
    "monk_flurry": {
        "A": ("Ráfaga que acelera", lambda r: lay(1.1, *[(slap(r, r.uniform(115, 165)), .86 * (1 - (1 - i / 11) ** 1.5), r.uniform(.55, .8)) for i in range(11)], (thump(r, 68, .24, .3), .88, 1.3), (burst(r, .07, 400, 4500), .88, 1), warm=1.7)),
        "B": ("Mangas al viento", lambda r: lay(1.0, *[(mix((cloth(r, .1), 0, 1), (burst(r, .035, 600, 4500), .05, 1.2), (thump(r, 140, .08, .6), .05, 1.2), (whoosh(r, .1, 500, 2500, .5), 0, .5)), i * .1, r.uniform(.6, 1)) for i in range(9)])),
        "C": ("Muñeco de madera", lambda r: lay(1.05, *[(mix((struck(r, "hollow_wood", (190, 250, 215, 320)[i % 4] * r.uniform(.97, 1.03), .1, .6), 0, 1), (thump(r, 130, .08, .5), 0, .6)), at, .7 + .3 * (at > .85)) for i, at in enumerate((0, .09, .18, .32, .41, .5, .59, .7, .78, .92))], warm=1.4)),
    },
    "monk_kick": {
        "A": ("Hábito y choque", lambda r: lay(.6, (flutter(cloth(r, .3), 14, .7), 0, .8), (whoosh(r, .3, 350, 1900, .7), 0, .7), (thump(r, 68, .28, .3), .26, 1.4), (burst(r, .07, 350, 4000), .26, 1), warm=1.8)),
        "B": ("Voz y golpe", lambda r: lay(.6, (throat(r, (190, 270, 220), .2, (600, 820, 700), (1200, 1450, 1250), .3, .4, 24), 0, .7), (struck(r, "wood", 175, .14, .9), .16, .9), (thump(r, 85, .24, .4), .16, 1.3), (burst(r, .06, 400, 3500), .16, .8), warm=1.6, place=.4, wet=.2)),
        "C": ("Los dos pies", lambda r: lay(.6, (whoosh(r, .2, 700, 3200, .5), 0, .5), (slap(r, 120), .13, .9), (slap(r, 80), .23, 1.2), (gravel(r, .25), .33, .4), (thump(r, 100, .12, .7), .4, .5), warm=1.6)),
    },
    "monk_bell": {
        "A": ("Campana del claustro", lambda r: lay(1.9, synth.bell(midi_hz(57), .3, r, 2.2), (slap(r, 100), 0, .8), (thump(r, 70, .25, .6), 0, .7), end=.6)),
        "B": ("Cuenco que tiembla", lambda r: lay(1.9, *[(struck(r, "bronze", 196 * k, 1.7, .1), 0, .8) for k in (1, 1.012, .5)], (struck(r, "hollow_wood", 210, .12, .3), 0, .8), (breath(r, 1.0, (600, 1300), (350, 850), .1, .8), .05, .25), end=.6)),
        "C": ("Bronce enorme y ronco", lambda r: lay(1.9, struck(r, "bronze", 98, 1.6, .6), (struck(r, "iron", 131, .9, .5), 0, .6), (boom(r, .5, 50, 900), 0, .8), warm=2.4, place=1.2, wet=.3, end=.6)),
    },
    "monk_stone": {
        "A": ("Losas que encajan", lambda r: lay(.95, (rub(r, .55, 120, 1100, 1, .9), 0, .8), (struck(r, "stone", 260, .09, .5), 0, .5), (struck(r, "stone", 160, .2, .6), .5, 1.1), (thump(r, 60, .3, .5), .5, 1.2), warm=1.6)),
        "B": ("Raíz de montaña", lambda r: lay(1.0, boom(r, .85, 50, 450), (struck(r, "stone", 130, .3, .3), 0, .8), (pebbles(r, .7, 14, 600), .12, .45), warm=2.2, end=.25)),
        "C": ("La piel se endurece", lambda r: lay(1.0, (breath(r, .5, (600, 1400), (350, 800), .1, .5), 0, .6), (grains(r, .65, 34, lambda r: struck(r, "stone", r.uniform(350, 1300), r.uniform(.02, .06), .6), .7, 0), .03, .7), (struck(r, "stone", 230, .16, .6), .68, .9), (thump(r, 85, .2, .5), .68, .8))),
    },
    "monk_breath": {
        "A": ("Exhala largo", lambda r: lay(1.6, breath(r, 1.55, (720, 1350), (330, 750), .12, .75), (cloth(r, .5), .1, .15), end=.5)),
        "B": ("Aire y campanilla", lambda r: lay(1.9, (breath(r, 1.1, (500, 1700), (400, 1000), .15, .7), 0, .6), (synth.bell(midi_hz(74), .2, r, 1.7), 0, 1), (synth.bell(midi_hz(69), .2, r, 1.5), .5, .6), end=.6)),
        "C": ("Voz grave de claustro", lambda r: lay(1.9, (voices(r, (45, 45, 52), 1.1), 0, 1), (breath(r, 1.3, (450, 900), (350, 700), .2, .6), 0, .3), place=1.6, wet=.35, end=.6)),
    },
}
