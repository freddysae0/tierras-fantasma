"""The music of the game. Notation: score.py. How they are made: docs/arte/audio.md.

The theme of the Veil (1 5 | 4 3 4 5) opens the menu and comes back, changed,
in the cities, the Torn Lands, the bosses and the victory.
"""
from score import Piece, Section as S

PIECES = [
    Piece(
        name="menu", tonic=62, mode="dorian", tempo=76, beats=4, room=2.8,
        about="El tema del Velo: un laúd solo, luego la flauta, luego todos.",
        parts={
            "intro": "r___ | r___ | r___ | r___",
            "a": "1_ 5_ | 4/ 3/ 4 5_ | 7 6/ 5/ 4 5 | 5___ | 1'_ 7/ 6/ 5 | 6 5/ 4/ 3_ | 2 3/ 4/ 2 7, | 1___",
            "b": "5 1' 2'_ | 3'/ 2'/ 1' 7_ | 6 7/ 1'/ 5_ | 4__ 5 | 3_ 4/ 5/ 6 | 5 4/ 3/ 2_ | 3 2/ 1/ 7, 2 | 1___",
        },
        chords={"intro": "1 4 7 1", "a": "1 4-1 7 1 1 4-1 7 1", "b": "1 3 4-1 4 3 1-5 1-7 1"},
        form=[
            S("intro", comp=("lute", "arp", -1, .7), drone=(-2, .5)),
            S("a", lead=(("lute", 0, .9),), comp=("lute", "slow", -1, .45), drone=(-2, .6)),
            S("a", lead=(("flute", 0, .75),), comp=("lute", "arp", -1, .6), bass=("viol", -2, .5), drone=(-2, .5), vary=True),
            S("b", lead=(("viol", 0, .8), ("flute", 0, .55, 5, 8)), comp=("harp", "arp", -1, .65), bass=("viol", -2, .5), drums=("D......t",), drums_volume=.5),
            S("a", lead=(("flute", 0, .75),), second=("viol", 0, .5, 2), comp=("lute", "arp", -1, .6), held=("choir", -1, .5), bass=("viol", -2, .5),
              drums=("D..t D.t.",), drums_volume=.55, vary=True),
        ]),
    Piece(
        name="coast", tonic=67, mode="mixolydian", tempo=196, beats=6, room=1.8,
        about="Costa: una canción de marineros en 6/8, con el vaivén de las olas.",
        parts={
            "intro": "r_____ | r_____ | r_____ | r_____",
            "a": "5,_ 1 1_ 2 | 3_ 4 5__ | 6_ 5 4_ 3 | 2_____ | 3_ 4 5_ 6 | 5_ 3 1_ 3 | 2_ 3 2_ 7, | 1_____",
            "b": "5_ 6 7_ 6 | 5_ 3 5__ | 4_ 5 6_ 4 | 5_____ | 1'_ 7 6_ 5 | 6_ 5 4_ 2 | 3_ 4 2_ 7, | 1_____",
            "c": "1__ 5,__ | 1_ 2 3__ | 2__ 7,__ | 5,_____ | 4__ 3__ | 2_ 1 7,__ | 1_ 2 7,_ 5, | 1_____",
        },
        chords={"intro": "1 1 7 1", "a": "1 1 4 5 1 1 7 1", "b": "5 1 4 1 1-4 4 1-7 1", "c": "1 1 7 5 4-1 7 1-5 1"},
        form=[
            S("intro", comp=("harp", "arp", -1, .7), drone=(-2, .5)),
            S("a", lead=(("flute", 0, .7),), comp=("harp", "arp", -1, .65), drone=(-2, .5)),
            S("a", lead=(("flute", 0, .7),), second=("viol", 0, .4, 2), comp=("lute", "jig", -1, .55), bass=("viol", -2, .5), drums=("D.....t.....",), drums_volume=.5, vary=True),
            S("b", lead=(("hurdy", 0, .7), ), comp=("lute", "jig", -1, .6), bass=("viol", -2, .5), drums=("D...t.D...t.",), drums_volume=.6),
            S("c", lead=(("viol", 0, .8),), comp=("harp", "arp", -1, .65), drone=(-2, .5)),
            S("b", lead=(("flute", 0, .65),), second=("hurdy", 0, .35, 2), comp=("lute", "jig", -1, .6), bass=("viol", -2, .5), drums=("D...t.D...t.",), drums_volume=.6),
            S("a", lead=(("flute", 0, .7),), comp=("harp", "arp", -1, .65), drone=(-2, .5)),
        ]),
    Piece(
        name="forest", tonic=64, mode="dorian", tempo=98, beats=3, room=2.4,
        about="Bosque: flauta y arpa que se contestan, sin prisa.",
        parts={
            "intro": "r__ | r__ | r__ | r__",
            "a": "1 3 5 | 6_ 5 | 4 5/ 4/ 3 | 2__ | 3 5 7 | 1'_ 7 | 6 4 5 | 5__",
            "a2": "1 3 5 | 6_ 5 | 4 5/ 4/ 3 | 2_ 7, | 1 2 3 | 4_ 3/ 2/ | 3 2 7, | 1__",
            "b": "5 1' 2' | 3'_ 2' | 1' 7 6 | 5__ | 4 6 1' | 7_ 5 | 6 5/ 4/ 3 | 2__",
        },
        chords={"intro": "1 4 1 4", "a": "1 4 4 5 3 1 4 5", "a2": "1 4 4 7 1 4 7 1", "b": "1 3 4 1 4 5 4 7"},
        form=[
            S("intro", comp=("harp", "arp", -1, .75)),
            S("a", lead=(("flute", 0, .7),), comp=("harp", "arp", -1, .7)),
            S("a2", lead=(("viol", 0, .75),), comp=("harp", "arp", -1, .65), bass=("viol", -2, .35)),
            S("b", lead=(("flute", 0, .65),), comp=("harp", "arp", -1, .7), held=("viol", -1, .22), bass=("viol", -2, .4)),
            S("a2", lead=(("flute", 0, .7),), second=("viol", 0, .4, 2), comp=("harp", "arp", -1, .65), bass=("viol", -2, .4), vary=True),
            S("intro", comp=("harp", "waltz", -1, .7), drums=("..t..t",), drums_volume=.4),
            S("b", lead=(("harp", 0, .9, 1, 4), ("flute", 0, .7, 5, 8)), comp=("lute", "waltz", -1, .5), bass=("viol", -2, .4), drums=("D.t..t",), drums_volume=.35),
            S("a2", lead=(("flute", 0, .7), ("harp", 1, .35)), comp=("harp", "arp", -1, .65), held=("choir", -1, .3), bass=("viol", -2, .4)),
        ]),
    Piece(
        name="mountain", tonic=57, mode="aeolian", tempo=74, beats=4, room=3.6, dark=2200,
        about="Montaña y nieve: una trompa que llama desde un valle y otra que responde.",
        parts={
            "call": "1_ 5_ | 5___ | r___ | r___",
            "a": "1__ 2 | 3_ 2 1 | 7,_ 1 2 | 5,___ | 1__ 3 | 5_ 4 3 | 4 3 2 7, | 1___",
            "b": "5__ 6 | 7_ 6 5 | 4_ 5 6 | 5___ | 1'__ 7 | 6_ 5 4 | 3 4 2 7, | 1___",
        },
        chords={"call": "1o 1o 7 1o", "a": "1 3-1 7 5 1 1-4 7 1", "b": "1 3-4 4-1 1 6 4-1 1-7 1"},
        form=[
            S("call", lead=(("horn", 0, .8),), drone=(-1, .6)),
            S("a", lead=(("viol", 1, .75),), comp=("lute", "slow", -0, .6), drone=(-1, .5)),
            S("call", lead=(("horn", 0, .8),), drone=(-1, .6), drums=("W.......",), drums_volume=.5),
            S("b", lead=(("horn", 0, .75),), comp=("lute", "slow", 0, .55), bass=("viol", -1, .55), held=("choir", 0, .35), drums=("W...w...",), drums_volume=.55),
            S("a", lead=(("flute", 1, .6),), second=("viol", 1, .5, 2), comp=("lute", "slow", 0, .6), bass=("viol", -1, .5), drums=("W......w",), drums_volume=.45),
        ]),
    Piece(
        name="moor", tonic=62, mode="aeolian", tempo=66, beats=4, room=3.2, dark=2200,
        about="Páramo y estepa: una flauta sola sobre un bordón; mucho aire entre frases.",
        parts={
            "a": "r 5 6 5 | 4_ 3_ | r 3 4 3 | 2___ | r 5 1' 7 | 6_ 5_ | 4 3 2 3 | 1___",
            "b": "1'_ 7/ 6/ 5 | 6__ 5 | 4_ 5/ 4/ 3 | 5___ | r 4 5 6 | 5_ 3_ | 2 3/ 2/ 1 7, | 1___",
            "rest": "r___ | r___",
        },
        chords={"a": "1o 7-1 6 7 1 4-1 7 1o", "b": "1 4 4-1 5 4 1 7 1o", "rest": "1o 1o"},
        form=[
            S("rest", drone=(-2, .8), comp=("lute", "sparse", -1, .7)),
            S("a", lead=(("flute", 0, .7),), drone=(-2, .8), comp=("lute", "sparse", -1, .6)),
            S("rest", drone=(-2, .8), comp=("lute", "slow", -1, .6)),
            S("b", lead=(("viol", 0, .8),), drone=(-2, .7), comp=("lute", "slow", -1, .6)),
            S("a", lead=(("flute", 0, .7, 1, 4), ("viol", 0, .8, 5, 8)), drone=(-2, .8), comp=("lute", "sparse", -1, .6), drums=("d.......",), drums_volume=.5, vary=True),
        ]),
    Piece(
        name="marsh", tonic=64, mode="phrygian", tempo=108, beats=5, room=2.6, dark=2000,
        about="Marisma: un paso cojo de cinco tiempos, con la zanfona medio hundida.",
        parts={
            "intro": "r____ | r____",
            "a": "1 2 1_ 5, | 1 2 3__ | 4 3 2_ 1 | 2____ | 5 4 3_ 2 | 3 2 1__ | 7, 1 2_ 7, | 1____",
            "b": "5__ 6 5 | 4 3 4__ | 3__ 4 3 | 2____ | 5__ 1' 7 | 6 5 4__ | 3 2 1_ 2 | 1____",
        },
        chords={"intro": "1o 1o", "a": "1 3 2 2 3 1 7 1o", "b": "1 4 3 7 1 4 1o 1o"},
        form=[
            S("intro", comp=("lute", "limp", -1, .7), drone=(-2, .6)),
            S("a", lead=(("hurdy", 0, .55),), comp=("lute", "limp", -1, .65), drone=(-2, .5)),
            S("a", lead=(("flute", 0, .6),), comp=("lute", "limp", -1, .65), bass=("viol", -2, .45), drums=("D...o.d.o.",), drums_volume=.5, vary=True),
            S("intro", comp=("dulcimer", "limp", -1, .5), drone=(-2, .6), drums=("D...o.d.o.",), drums_volume=.5),
            S("b", lead=(("viol", 0, .75),), comp=("dulcimer", "limp", -1, .45), drone=(-2, .5), drums=("D...o.d.o.",), drums_volume=.5),
            S("a", lead=(("hurdy", 0, .5),), second=("viol", 0, .4, 2), comp=("lute", "limp", -1, .65), drone=(-2, .5), drums=("D...o.d.o.",), drums_volume=.5),
        ]),
    Piece(
        name="desert", tonic=57, mode="hijaz", tempo=104, beats=4, room=1.8,
        about="Desierto: laúd de Al-Ándalus y pandero; la chirimía pregunta y el laúd contesta.",
        parts={
            "riff": "1/ 1/ 2/ 3/ 4/ 3/ 2/ 1/ | 2 1/ 7,/ 1_ | 1/ 1/ 2/ 3/ 4/ 5/ 4/ 3/ | 2 3/ 2/ 1_",
            "a": "5 5/ 6/ 5 4 | 3/ 4/ 5 4/ 3/ 2 | 3 4/ 3/ 2 1 | 2___ | 5 5/ 6/ 7 6 | 5/ 6/ 5/ 4/ 3 2 | 3/ 4/ 3/ 2/ 1 7, | 1___",
            "b": "1'_ 7/ 6/ 5 | 6_ 5/ 4/ 3 | 4/ 5/ 6 5 4 | 3___ | 5 6/ 7/ 1' 7/ 6/ | 5_ 4/ 3/ 2 | 3/ 2/ 1 2 7, | 1___",
        },
        chords={"riff": "1o 2-1o 1o 2-1o", "a": "1 1-2 1-2 2 1-7 1-2 1-7 1o", "b": "1 4-1 4 1 1-6 1-2 1-7 1o"},
        form=[
            S("riff", lead=(("lute", 0, 1.0),), drone=(-1, .5)),
            S("a", lead=(("lute", 1, .85),), comp=("lute", "sparse", 0, .55), drone=(-1, .5), drums=("D..tD.t.",), drums_volume=.55),
            S("riff", lead=(("lute", 0, 1.0),), drone=(-1, .5), drums=("D.ttD.t.",), drums_volume=.65),
            S("b", lead=(("shawm", 1, .55, 1, 4), ("lute", 1, .9, 5, 8)), comp=("lute", "sparse", 0, .55), drone=(-1, .5), drums=("D.ttD.t.", "j.j.j.j."), drums_volume=.6),
            S("a", lead=(("flute", 1, .6),), second=("lute", 1, .5, 0), comp=("lute", "sparse", 0, .5), drone=(-1, .5), drums=("D.ttD.tt", "j.j.j.j."), drums_volume=.6, vary=True),
            S("riff", lead=(("lute", 0, 1.0), ("shawm", 1, .4)), drone=(-1, .5), drums=("D.ttD.tt", "j.j.j.j."), drums_volume=.65),
            S("riff", lead=(("lute", 0, 1.0),), drone=(-1, .5), drums=("D...D...",), drums_volume=.5),
        ]),
    Piece(
        name="rift", tonic=60, mode="phrygian", tempo=60, beats=4, room=4.5, dark=1900,
        about="Tierras rasgadas: el tema del Velo, lento y torcido, con voces y campanas.",
        parts={
            "a": "1_ 5_ | b5 4 3_ | 2___ | r___ | 1_ 6_ | 5 b5 4_ | 3 2_ 7, | 1___",
            "b": "r 1' 7_ | 6 5 6_ | b5___ | r___ | r 5 4_ | 3 2 3_ | 2___ | 1___",
        },
        chords={"a": "1o 1o 2 2 6 1o-4 7 1o", "b": "1o-7 6 2 2 1o-4 3 2 1o"},
        form=[
            S("a", lead=(("viol", 0, .8),), held=("choir", -1, .7), drone=(-2, .8)),
            S("b", lead=(("bell", 0, .45),), held=("choir", -1, .6), drone=(-2, .8), drums=("W.......|......w.",), drums_volume=.4),
            S("a", lead=(("flute", 0, .5), ("viol", -1, .6)), comp=("dulcimer", "sparse", 0, .4), held=("choir", -1, .6), drone=(-2, .8), drums=("W.......",), drums_volume=.4),
        ]),
    Piece(
        name="city_seal", tonic=65, mode="mixolydian", tempo=92, beats=4, room=2.6,
        about="Ciudad del Sello: una pavana de plaza con campanas y chirimías.",
        parts={
            "intro": "r___ | r___ | r___ | r___",
            "a": "1_ 5/ 5/ 5 | 4/ 3/ 4 5_ | 6 5 4 3 | 2_ 5,_ | 1_ 3/ 4/ 5 | 6/ 5/ 4 3_ | 2/ 3/ 4 2 7, | 1___",
            "b": "5_ 6/ 7/ 6 | 5 4 3_ | 4_ 5/ 6/ 5 | 4 3 2_ | 5_ 1'/ 7/ 6 | 5/ 6/ 5 4_ | 3 4/ 3/ 2 7, | 1___",
        },
        chords={"intro": "1 7 4 5", "a": "1 4-1 4 5 1 4-1 5 1", "b": "1-4 1 4-1 4-5 1 1-4 1-5 1"},
        form=[
            S("intro", comp=("lute", "strum", -1, .6), drums=("b..bb.b.",), drums_volume=.5),
            S("a", lead=(("flute", 0, .7),), comp=("lute", "strum", -1, .55), bass=("viol", -2, .5), drums=("b..bb.b.",), drums_volume=.5),
            S("b", lead=(("viol", 0, .8),), comp=("harp", "arp", -1, .6), bass=("viol", -2, .5), drums=("D...b.b.",), drums_volume=.5),
            S("a", lead=(("shawm", 0, .5),), second=("horn", 0, .35, 2), comp=("lute", "strum", -1, .55), bass=("viol", -2, .5), drums=("D..bb.bb",), drums_volume=.6, vary=True),
            S("b", lead=(("flute", 0, .65), ("dulcimer", 0, .5)), comp=("lute", "strum", -1, .55), held=("choir", -1, .3), bass=("viol", -2, .5), drums=("D..bb.bb",), drums_volume=.6),
        ],
        extra=(("bell", 0, .16, "intro_bells", 0), ("bell", 0, .16, "intro_bells", 20))),
    Piece(
        name="city_veil", tonic=62, mode="phrygian", tempo=100, beats=4, room=2.6, dark=2200,
        about="Ciudad del Velo: tambores de tres, tres y dos, zanfona y un coro grave.",
        parts={
            "intro": "r___ | r___ | r___ | r___",
            "a": "1 5 4/ 3/ 4 | 5_ 3/ 2/ 1 | 4 3/ 2/ 3 1 | 2___ | 1 5 6/ 5/ 4 | 5 4/ 3/ 2_ | 3/ 2/ 1 2 7, | 1___",
            "b": "5_ 7 6/ 5/ | 6 5/ 4/ 5_ | 4 6 5/ 4/ 3 | 4___ | 1'_ 7/ 6/ 5 | 6/ 5/ 4 3 2 | 3 2/ 1/ 2 7, | 1___",
        },
        chords={"intro": "1o 1o 7 1o", "a": "1o-4 3 4-1o 2 1o-4 3-7 1o-7 1o", "b": "1-3 6-1o 4-1o 4 6-1o 4-3 1o-7 1o"},
        form=[
            S("intro", drone=(-2, .7), drums=("W..W..W.", "..t..t.t"), drums_volume=.55),
            S("a", lead=(("hurdy", 0, .6),), drone=(-2, .6), comp=("lute", "sparse", -1, .6), drums=("W..W..W.", "..t..t.t"), drums_volume=.5),
            S("b", lead=(("viol", 0, .8),), comp=("dulcimer", "slow", -1, .5), bass=("viol", -2, .5), drums=("W.....W.", "...t..t."), drums_volume=.5),
            S("a", lead=(("shawm", 0, .5),), second=("hurdy", 0, .35, 3), drone=(-2, .6), held=("choir", -2, .55), drums=("W..W..W.", "o.ot.ot."), drums_volume=.55, vary=True),
            S("b", lead=(("hurdy", 0, .55),), second=("viol", 0, .5, 2), comp=("lute", "strum", -1, .5), held=("choir", -2, .5), bass=("viol", -2, .5), drums=("W..W..W.", "o.ot.ot."), drums_volume=.55),
        ]),
    Piece(
        name="inn", tonic=67, mode="mixolydian", tempo=330, beats=6, room=1.0, dark=3500,
        about="Posada: una jiga para dar palmas, con pipa, zanfona y pandereta.",
        parts={
            "a": "1_ 3 5_ 3 | 6_ 5 3_ 1 | 2_ 4 6_ 4 | 5 4 3 2_ 5, | 1_ 3 5_ 3 | 6_ 7 1'_ 6 | 5_ 3 4 3 2 | 1__ 1_ r",
            "b": "1'_ 1' 7_ 5 | 6_ 7 5__ | 4_ 4 3_ 1 | 2 3 4 5__ | 1'_ 1' 7_ 5 | 6 7 6 5_ 3 | 4_ 2 3 2 7, | 1__ 1_ r",
            "c": "5_ 5 5 6 5 | 4_ 3 4__ | 3_ 3 3 4 3 | 2_ 1 2__ | 5_ 5 5 6 5 | 4 5 6 7__ | 1'_ 6 5 4 2 | 1__ 1_ r",
        },
        chords={"a": "1 4-1 2 5 1 4 5 1", "b": "1-5 4-1 4-1 5 1-5 4-1 4-5 1", "c": "1 7 1 5 1 7 4-5 1"},
        form=[
            S("a", lead=(("hurdy", 0, .6),), comp=("lute", "jig", -1, .6), drone=(-2, .4), drums=("D.....t.....",), drums_volume=.55),
            S("a", lead=(("whistle", 1, .5),), comp=("lute", "jig", -1, .6), drone=(-2, .4), drums=("D...t.D...t.", "j...j.j...j."), drums_volume=.6),
            S("b", lead=(("whistle", 0, .55), ("hurdy", 0, .4)), comp=("lute", "jig", -1, .6), bass=("viol", -2, .45), drums=("D...t.D...t.", "j...j.j...j."), drums_volume=.6),
            S("b", lead=(("whistle", 0, .55), ("hurdy", 0, .4)), comp=("lute", "jig", -1, .6), bass=("viol", -2, .45), drums=("D...t.D.t.t.", "j...j.j...j."), drums_volume=.6),
            S("c", lead=(("lute", 0, .95),), comp=("lute", "jig", -1, .45), bass=("viol", -2, .4), drums=("D.....d.....",), drums_volume=.5),
            S("c", lead=(("dulcimer", 0, .8),), comp=("lute", "jig", -1, .55), bass=("viol", -2, .45), drums=("D...t.D...t.",), drums_volume=.55),
            S("a", lead=(("hurdy", 0, .55), ("whistle", 1, .4)), comp=("lute", "jig", -1, .6), drone=(-2, .4), drums=("D...t.D.t.t.", "j...j.j...j."), drums_volume=.65),
            S("b", lead=(("whistle", 0, .55), ("viol", 0, .5)), second=("hurdy", 0, .3, 2), comp=("lute", "jig", -1, .6), bass=("viol", -2, .45), drums=("D...t.D.t.t.", "j...j.j...j."), drums_volume=.65),
        ]),
    Piece(
        name="dungeon_deep", tonic=57, mode="phrygian", tempo=56, beats=4, room=5.0, dark=1700,
        about="Mazmorra honda: un canto de monjes que alguien contesta desde muy abajo.",
        parts={
            "a": "1__ 2 | 1___ | 3_ 2 1 | 2___ | 4__ 3 | 2_ 3_ | 2 1 7,_ | 1___",
            "b": "r___ | 5_ b5_ | r___ | 4_ 3_ | r___ | 2_ 3_ | 2___ | 1___",
        },
        chords={"a": "1o 1o 3-1o 2 4 2-3 7 1o", "b": "1o 1o 6 4-1o 4 2-3 2 1o"},
        form=[
            S("a", lead=(("choir", 0, .8),), second=("choir", 0, .5, 3), drone=(-1, .8)),
            S("b", lead=(("viol", 0, .7), ("chime", 1, .3)), drone=(-1, .8), drums=("W.......|......w.",), drums_volume=.45),
            S("a", lead=(("viol", 1, .6),), held=("choir", 0, .45), drone=(-1, .8), comp=("lute", "sparse", 0, .45), drums=("W.......",), drums_volume=.45),
        ]),
    Piece(
        name="dungeon_dance", tonic=62, mode="dorian", tempo=112, beats=3, room=3.2, dark=2400,
        about="Mazmorra de compás: una danza macabra con huesos, péndulo y campanillas.",
        parts={
            "intro": "r__ | r__ | r__ | r__",
            "a": "1 5 b5 | 4_ 3 | 2 3 4 | 3__ | 1 5 b5 | 6_ 5 | 4 3 #7, | 1__",
            "b": "1' 7 6 | 5_ 3 | 6 5 4 | 3_ 1 | 5 4 3 | 2_ 4 | 3 2 #7, | 1__",
        },
        chords={"intro": "1o 1o 1o 1o", "a": "1 4 7 3 1 4 5o 1", "b": "4 1 4 1 3 5o 5o 1"},
        form=[
            S("intro", drums=("k.K.K.",), drums_volume=.9, drone=(-2, .5)),
            S("a", lead=(("dulcimer", 0, .85),), drums=("k.K.K.",), drums_volume=.7, drone=(-2, .5)),
            S("a", lead=(("viol", 0, .8),), comp=("lute", "waltz", -1, .6), drums=("k.K.K.", "o..o.o"), drums_volume=.65, drone=(-2, .4)),
            S("b", lead=(("flute", 0, .65),), comp=("lute", "waltz", -1, .6), bass=("viol", -2, .5), drums=("D.o.oo",), drums_volume=.6),
            S("b", lead=(("viol", 0, .7),), second=("dulcimer", 1, .4, 0), comp=("lute", "waltz", -1, .6), bass=("viol", -2, .5), held=("choir", -1, .3), drums=("D.o.oo",), drums_volume=.65),
            S("a", lead=(("dulcimer", 0, .8), ("flute", 1, .4)), comp=("lute", "waltz", -1, .55), held=("choir", -1, .4), drums=("k.K.K.", "D.o.oo"), drums_volume=.6),
            S("intro", drums=("k.K.K.",), drums_volume=.9, drone=(-2, .5), comp=("dulcimer", "waltz", 0, .35)),
        ]),
    Piece(
        name="boss", tonic=62, mode="phrygian", tempo=144, beats=4, room=2.2, dark=2600, level=-18.0,
        about="Jefe: tambores de guerra, un galope de laúd y el tema del Velo a gritos.",
        parts={
            "drums": "r___ | r___",
            "a": "1_ 5_ | 4/ 3/ 4 5_ | 6_ 5 4 | 5___ | 1_ 5_ | 4/ 3/ 4 2_ | 3 2 1 7, | 1___",
            "b": "1'_ 7 6 | 5_ 6/ 5/ 4 | 5_ 4 3 | 4_ 2_ | 1'_ 7 6 | 5 6 7_ | 6 5 4 2 | 1___",
            "c": "1 1 2/ 1/ 7, | 1_ r_ | 1 1 3/ 2/ 1 | 2_ r_ | 4 4 5/ 4/ 3 | 2 3 4_ | 3 2 1 2 | 1___",
        },
        chords={"drums": "1o 1o", "a": "1o 4-1o 6-1o 1o 1o 4-2 1o-7 1o", "b": "1o-3 1o-4 1o-4 2 1o-3 5o-7 4-2 1o", "c": "1o-7 1o 1o-3 2 4-3 7 1o 1o"},
        form=[
            S("drums", drums=("W..wW.W.", "b.bb.bbb"), drums_volume=.8, drone=(-2, .6)),
            S("c", lead=(("horn", -1, .8),), comp=("lute", "gallop", -1, .6), drums=("W..wW.W.", "b.bb.bbb"), drums_volume=.7, drone=(-2, .5)),
            S("a", lead=(("shawm", 0, .6),), comp=("lute", "gallop", -1, .6), bass=("viol", -2, .6), drums=("W..wW.W.", "b.bb.bbb"), drums_volume=.7),
            S("a", lead=(("shawm", 0, .55), ("horn", -1, .6)), comp=("lute", "gallop", -1, .6), held=("choir", -1, .5), bass=("viol", -2, .6), drums=("W.wWW.W.", "b.bb.bbb"), drums_volume=.7),
            S("c", lead=(("horn", -1, .8), ("viol", 0, .6)), comp=("dulcimer", "gallop", 0, .4), drums=("W..wW.W.", "o.oo.ooo"), drums_volume=.7, drone=(-2, .5)),
            S("b", lead=(("shawm", 0, .5), ("viol", 0, .7)), comp=("lute", "gallop", -1, .6), held=("choir", -1, .6), bass=("viol", -2, .6), drums=("W.wWW.W.", "b.bb.bbb"), drums_volume=.75),
            S("drums", drums=("W..wW.W.", "b.bb.bbb"), drums_volume=.8, drone=(-2, .6)),
        ]),
    Piece(
        name="victory", tonic=62, mode="mixolydian", tempo=112, beats=4, room=2.6,
        about="Victoria: el tema del Velo en modo mixolidio, con trompas y campanas.",
        parts={
            "fanfare": "5,/ 5,/ 1_ 5/ 5/ | 4/ 3/ 4 5_ | 6/ 5/ 6 7_ | 1'___",
            "a": "1_ 5_ | 4/ 3/ 4 5_ | 6 5/ 4/ 5 3 | 2_ 5,_ | 1_ 5_ | 6/ 7/ 1' 5_ | 4 3/ 2/ 3 7, | 1___",
        },
        chords={"fanfare": "1 4-1 4-7 1", "a": "1 4-1 4-1 5 1 4-1 4-5 1"},
        form=[
            S("fanfare", lead=(("horn", 0, .8), ("shawm", 0, .45)), bass=("viol", -2, .6), drums=("B.bbB.B.", "W...W..."), drums_volume=.7),
            S("a", lead=(("flute", 0, .6), ("horn", 0, .5)), comp=("lute", "strum", -1, .6), held=("choir", -1, .45), bass=("viol", -2, .5), drums=("D..bb.bb",), drums_volume=.6),
            S("a", lead=(("viol", 0, .8), ("flute", 1, .4)), comp=("harp", "arp", -1, .65), bass=("viol", -2, .5), drums=("D..bb.bb",), drums_volume=.5, vary=True),
            S("fanfare", lead=(("horn", 0, .7), ("shawm", 0, .4)), held=("choir", -1, .5), bass=("viol", -2, .6), drums=("B.bbB.B.", "W...W..."), drums_volume=.65),
            S("a", lead=(("flute", 0, .6),), comp=("harp", "arp", -1, .65), held=("choir", -1, .35), drone=(-2, .4)),
        ],
        extra=(("bell", 0, .2, "bells", 3), ("bell", 0, .16, "bells", 23))),
]

# Bells over the bars of another part: they only play in "extra".
for piece in PIECES:
    if piece.name == "city_seal":
        piece.parts["intro_bells"] = "1_ 5,_ | 1_ 5,_ | 4_ 1_ | 2_ 5,_"
    if piece.name == "victory":
        piece.parts["bells"] = "1' 5 3 1 | 1' 5 3 1"
