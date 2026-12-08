"""Armor icons (catalog 5.4), used by gen_icons_gear.py.

Eight slots x four types (cloth, leather, mail, plate). Each piece is drawn
once and comes out in 3 tones by palette: apprentice, officer and master.
Roles: the main material ("c" cloth, "l" leather, "m" metal), "t" the trim or
second material and "g" the fittings (buckles, rivets, embroidery).

Symmetric pieces are written as their left half (16 characters per row) and
mirrored with M(); the light still comes from the top-left because the shading
is computed afterwards from the edges of each region.
Jewels, bags and the quiver live in gen_icons_gear_kit.py.
"""

from __future__ import annotations

import math

from gen_icons_gear import Drawing, save_icon
from gen_icons_gear_weapons import area, strip, taper


def M(rows: list[str]) -> list[str]:
    """Mirror left halves into full 32-pixel rows."""
    return [row.ljust(16, ".")[:16] + row.ljust(16, ".")[:16][::-1] for row in rows]


def pad(rows: list[str], top: int = 0) -> list[str]:
    return ["." * 32] * top + [row.ljust(32, ".") for row in rows]


def draw(rows: list[str], legend: dict[str, tuple[str, int | str | None]], dim_y: int = 21) -> Drawing:
    d = Drawing(dim_y=dim_y)
    return d.grid(rows, legend)



# ----------------------------------------------------------------- belts

BELT_CX, BELT_CY = 15.5, 11.0


def belt_y(x: int) -> int:
    """Top of the front of the belt loop at column x."""
    t = (x - BELT_CX) / 13.5
    return round(BELT_CY + 4.5 * math.sqrt(max(0.0, 1 - t * t)))


def loop(d: Drawing, back: str, front: str, plaques: bool = False) -> Drawing:
    """A belt closed in a loop, seen from a little above: the back of the band
    (its inner side, in shadow) and the front, 4 px tall."""
    for y in range(2, 30):
        for x in range(2, 30):
            t = (x - BELT_CX) / 13.5
            if abs(t) > 1:
                continue
            arc = math.sqrt(1 - t * t)
            top_back = BELT_CY - 5 * arc
            if top_back - 0.5 <= y <= top_back + 3 and y < BELT_CY:
                d.put(x, y, back, None, "back")
            front_top = belt_y(x)
            if front_top <= y <= front_top + 3 or (abs(t) > 0.85 and top_back <= y <= front_top + 3):
                row = y - front_top
                tone = 4 if row <= 0 else (3 if row <= 2 else 2)
                if plaques and (x - 2) % 4 == 3:
                    tone = 1        # the gap between two plaques
                d.put(x, y, front, tone, "front")
    return d


def buckle_front(d: Drawing) -> Drawing:
    """The buckle at the front and the strap end hanging from it."""
    y0 = belt_y(16) - 1
    for y in range(y0, y0 + 6):
        for x in range(12, 19):
            frame = y in (y0, y0 + 5) or x in (12, 18)
            if frame:
                d.put(x, y, "g", None, "buckle")
            elif x == 15:
                d.put(x, y, "g", 3, "tongue")
    for y in range(y0 + 6, min(29, y0 + 13)):
        for x in range(17, 21):
            d.put(x + (y - y0 - 6) // 3, y, d.cells[y0 + 2][20][0] if d.cells[y0 + 2][20] else "t", None, "end")
    return d


def CURVE(s: int) -> int:
    """Belts lie in a gentle S, so they read as leather and not as a stick."""
    return round(5 * math.sin(s / 9))


def band_tone(i: int, j: int) -> int:
    return 4 if i <= 1 else (3 if j >= 2 else 2)


def holes(d: Drawing, positions: tuple[int, ...]) -> None:
    for s0 in positions:
        area(d, lambda s, c, s0=s0: s0 <= s <= s0 + 1 and -1 <= c - CURVE(s) <= 0, "l",
             lambda s, c: 1, "hole")


def buckle(d: Drawing, s0: int) -> None:
    """A square buckle frame across the strap with its tongue."""
    def inside(s: int, c: int) -> bool:
        c -= CURVE(s)
        if not (s0 <= s <= s0 + 7 and -6 <= c <= 5):
            return False
        frame = s in (s0, s0 + 1, s0 + 6, s0 + 7) or c in (-6, -5, 4, 5)
        return frame or (-1 <= c <= 0)
    area(d, inside, "g", lambda s, c: 4 if c < 0 else 2, "buckle")


# ======================================================================= cloth

CLOTH = {k: ("c", None) for k in "ABCDEFH"}
CLOTH.update({"T": ("t", None), "U": ("t", None), "G": ("g", None), "d": ("c", 1), "e": ("c", 0),
              "s": ("c", 2), "l": ("c", 4), "o": ("g", 5)})


def cloth_hood() -> Drawing:
    """A hood with its shoulder cape, dagged at the hem."""
    return draw(pad(M([
        "............HHHH",
        "..........HHHHHH",
        ".........HHHHHHH",
        "........HHHHHHHH",
        ".......HHHHHHHHH",
        ".......HHHHHHHHH",
        "......HHHHHHHeee",
        "......HHHHHHeddd",
        "......HHHHHHeddd",
        "......HHHHHHeddd",
        "......HHHHHHeddd",
        "......HHHHHHHddd",
        ".....HHHHHHHHHdd",
        ".....HHHHHHHHHHH",
        "....CCCCDDDDCCCC",
        "...CCCCCDDDDCCCC",
        "...CCCCCDDDDCCCC",
        "..CCCCCCDDDDCCCC",
        "..CCCCCCDDDDCCCC",
        "..CCCCCCDDDDCCCC",
        "..TTTTTTTTTTTTTT",
        "..CC..CCC..CCCCC",
        "..C....C....CCCC",
    ]), 3), CLOTH, dim_y=14)



def cloth_mantle() -> Drawing:
    """A short shoulder cape (mantle) closed with a round clasp, falling in folds."""
    return draw(pad(M([
        "..........TTTTTT",
        ".........TTeeeee",
        "........CTTeeeee",
        "......CCCCTTTTTT",
        ".....CCCCCCCCCGG",
        "....CCCCCCCCCCGo",
        "...CCCCCCCCCCCGG",
        "...CCCCCCCCCCCCC",
        "..AAAABBBBAAAABB",
        "..AAAABBBBAAAABB",
        "..AAAABBBBAAAABB",
        "..AAAABBBBAAAABB",
        "..AAAABBBBAAAABB",
        "..TTTTTTTTTTTTTT",
    ]), 8), {**CLOTH, "A": ("c", None), "B": ("c", None)}, dim_y=18)



def cloth_robe() -> Drawing:
    """A long robe with wide sleeves, embroidered neck and hem."""
    return draw(pad(M([
        "..........TTTT..",
        "........CCTTTTee",
        "......CCCCCTTTee",
        "....CCCCCCCCTTTe",
        "...AAACCCCCCCTTT",
        "..AAAAACCCCCCCTT",
        "..AAAAACCCCCCCCT",
        "..AAAAAACCCCCCCC",
        "..AAAAAACCCCCCCC",
        "..AAAAAACCCCCCCC",
        "..TTTTTTDCCCCCCC",
        "..TTTTTTDCCCCCCC",
        "........DCCCCCCC",
        "........GGGGGGGG",
        "........DDDDDDDD",
        "........DDDDDDDD",
        ".......DDDDDDDDD",
        ".......DDDDDDDDD",
        "......DDDDDDDDDD",
        "......DDDDDDDDDD",
        ".....DDDDDDDDDDD",
        ".....TTTTTTTTTTT",
        ".....TTTTTTTTTTT",
    ]), 4), CLOTH)


def cloth_gloves() -> Drawing:
    """A cloth glove, fingers together, with an embroidered cuff."""
    return draw(pad([
        "...........AA.BB.DD.............",
        "..........AAAABBBBDDDD..........",
        "..........AAAABBBBDDDDEE........",
        "..........AAAABBBBDDDDEEE.......",
        "..........AAAABBBBDDDDEEE.......",
        "..........AAAABBBBDDDDEEE.......",
        "..........AAAABBBBDDDDEEE.......",
        ".........CCCCCCCCCCCCCEEE.......",
        "......FF.CCCCCCCCCCCCCCEE.......",
        ".....FFFFCCCCCCCCCCCCCCC........",
        ".....FFFFFCCCCCCCCCCCCCC........",
        "......FFFFFCCCCCCCCCCCCC........",
        ".......FFFFFCCCCCCCCCCCC........",
        "........FFFFCCCCCCCCCCCC........",
        ".........FFCCCCCCCCCCCC.........",
        "..........CCCCCCCCCCCCC.........",
        "..........CCCCCCCCCCCC..........",
        ".........UUUUUUUUUUUUUU.........",
        "........TTTTTTTTTTTTTTTT........",
        "........TTTTTTTTTTTTTTTT........",
    ], 3), CLOTH, dim_y=18)


def cloth_hose() -> Drawing:
    """A pair of hose (calzas) joined at the waist band."""
    return draw(pad(M([
        "......TTTTTTTTTT",
        "......TTTTTTTTTT",
        "......CCCCCCCCCC",
        "......CCCCCCCCCC",
        "......CCCCCCCCCs",
        ".....CCCCCCCCCs.",
        ".....CCCCCCCCC..",
        ".....CCCCCCCCC..",
        ".....CCCCCCCC...",
        ".....CCCCCCCC...",
        ".....DDDDDDDD...",
        ".....DDDDDDDD...",
        "......DDDDDDD...",
        "......DDDDDDD...",
        "......DDDDDD....",
        "......DDDDDD....",
        "......DDDDDD....",
        "......DDDDDD....",
        ".....EEEEEEE....",
        "...EEEEEEEEE....",
        "..EEEEEEEEEE....",
    ]), 5), CLOTH)


def cloth_shoes() -> Drawing:
    """A soft shoe with the long pointed toe of the 14th century (poulaine)."""
    return draw(pad([
        "................................",
        "...........TTTTTT...............",
        "..........TTTTTTTT..............",
        "..........CCCCCCCC..............",
        "..........CCCCCCCC..............",
        "..........CCCCCCCCC.............",
        "..........CCCCCCCCCC............",
        ".........CCCCCCCCCCCC...........",
        ".........CCCCCCCCCCCCCC.........",
        ".........CCCCCCCCCCCCCCCC.......",
        "........CCCCCCCCCCCCCCCCCCCC....",
        "........CCCCCCCCCCCCCCCCCCCCCC..",
        "........DDDDDDDDDDDDDDDDDDDDDD..",
        "........sssssssssssssssssss.....",
    ], 9), CLOTH)


def cloth_sash() -> Drawing:
    """A sash knotted at the side, its ends hanging."""
    return draw(pad([
        "..CCCCCCCCCCCCCCCCCCCCCCCCCCCC..",
        "..CCCCCCCCCCCCCCCCCCCCCCCCCCCC..",
        "..CCCCCCCCCCCCCCCCCCCCCCCCCCCC..",
        "..DDDDDDDDDDDDDDDDDDDDDDDDDDDD..",
        "..DDDDDDDDDDDDDDDDDDDDDDDDDDDD..",
        "...............GGGG.............",
        "..............GGGGGG............",
        "..............GGGGGG............",
        "...............GGGG.............",
        "..............AA..EE............",
        ".............AAA..EEE...........",
        ".............AAA...EEE..........",
        "............AAA....EEE..........",
        "............AAA.....EEE.........",
        "...........AAA......EEE.........",
        "...........AAA.......EEE........",
        "..........TTT........TTT........",
        "..........T.T.........T.T.......",
    ], 7), {**CLOTH, "G": ("c", None)})


def cloak_rows(collar: str) -> list[str]:
    """A cloak hanging from the shoulders, open at the front to show its lining."""
    c = collar
    return pad(M([
        "............" + c * 4,
        "..........." + c * 5,
        ".........." + c * 6,
        ".........CCCCCGG",
        "........CCCCCCGo",
        "........CCCCCCGG",
        ".......CCCCCCCUU",
        ".......AAABBBCUU",
        ".......AAABBBCUU",
        "......AAAABBBCUU",
        "......AAAABBBCUU",
        "......AAAABBBCUU",
        ".....AAAAABBBBUU",
        ".....AAAAABBBBUU",
        ".....AAAAABBBBUU",
        "....AAAAAABBBBUU",
        "....AAAAAABBBBUU",
        "....AAAAAABBBBUU",
        "...AAAAAAABBBBUU",
        "...AAAAAAABBBBUU",
        "...TTTTTTTTTTTUU",
        "...TTTTTTTTTTTUU",
    ]), 4)


def cloth_cloak() -> Drawing:
    """A long cloak with its hood down, closed with a clasp at the neck."""
    return draw(cloak_rows("H"), {**CLOTH, "A": ("c", None), "B": ("c", None), "U": ("t", None)}, dim_y=18)


# ======================================================================= leather

LEATHER = {k: ("l", None) for k in "ABCDEFHJK"}
LEATHER.update({"T": ("t", None), "U": ("t", None), "G": ("g", None), "d": ("l", 1), "e": ("l", 0),
                "s": ("l", 2), "o": ("g", 5), "x": ("g", 4), "k": ("t", 2)})


def leather_hood() -> Drawing:
    """A leather coif with a seam over the crown, laced under the chin."""
    return draw(pad(M([
        "............HHTT",
        "..........HHHHTT",
        ".........HHHHHTT",
        "........HHHHHHTT",
        ".......HHHHHHHTT",
        ".......HHHHHHHTT",
        "......HHHHHHHeee",
        "......HHHHHHeddd",
        "......HHHHHHeddd",
        "......HHHHHHeddd",
        "......JJJJJJeddd",
        "......JJJJJJJddd",
        "......JJJJJJJJGx",
        ".......JJJJJJJGx",
        "......CCCCCCCCCC",
        ".....CCCCCCCCCCC",
        "....CCCCCCCCCCCC",
        "....CCCCCCCCCCCC",
        "....TTTTTTTTTTTT",
    ]), 4), LEATHER, dim_y=16)



def leather_spaulders() -> Drawing:
    """A boiled-leather spaulder: a riveted cap over laced lames."""
    d = shell(Drawing(), rivets=True)
    d.cells = [[(("l",) + c[1:]) if c and c[0] == "m" else c for c in row] for row in d.cells]
    return d



def leather_jerkin() -> Drawing:
    """A riveted leather jerkin in the cut of a brigandine."""
    return draw(pad(M([
        ".........TTTTTTT",
        ".......AATTTTTkk",
        ".....AAAAATTTkkk",
        "....AAAAAAAATTkk",
        "...AAAAAAAAAAATk",
        "...AAAAAAAAAAAAA",
        "...AAAooAAAooAAA",
        "...AAAAAAAAAAAAA",
        "...AAAAAAAAAAAAA",
        "...AAAAAAAAAAAAA",
        "....BBBBBBBBBBBB",
        "....BBBBBBBBBBBB",
        "....BBBooBBBooBB",
        "....BBBBBBBBBBBB",
        "....GGGGGGGGGGGG",
        "....DDDDDDDDDDDD",
        "....DDDooDDDooDD",
        "....DDDDDDDDDDDD",
        "....DDDDDDDDDDDD",
        "....TTTTTTTTTTTT",
    ]), 5), LEATHER, dim_y=16).dim_below(16)


def leather_gloves() -> Drawing:
    """A leather riding glove with a flared cuff."""
    return draw(pad([
        "...........AA.BB.DD.............",
        "..........AAAABBBBDDDD..........",
        "..........AAAABBBBDDDDEE........",
        "..........AAAABBBBDDDDEEE.......",
        "..........AAAABBBBDDDDEEE.......",
        "..........AAAABBBBDDDDEEE.......",
        ".........CCCCCCCCCCCCCEEE.......",
        "......FF.CCCCCCCCCCCCCCEE.......",
        ".....FFFFCCCCCCCCCCCCCCC........",
        ".....FFFFFCCCCCCCCCCCCCC........",
        "......FFFFFCCCCCxCCCCCCC........",
        ".......FFFFFCCCCCCCCCCCC........",
        "........FFFFCCCCCCCCCCCC........",
        ".........FFCCCCCCCCCCCC.........",
        "..........GGGGGGGGGGGGG.........",
        ".........HHHHHHHHHHHHHHH........",
        "........HHHHHHHHHHHHHHHHH.......",
        ".......HHHHHHHHHHHHHHHHHHH......",
        "......HHHHHHHHHHHHHHHHHHHHH.....",
        "......HHHHHHHHHHHHHHHHHHHHH.....",
        "......TTTTTTTTTTTTTTTTTTTTT.....",
    ], 5), LEATHER)


def leather_leggings() -> Drawing:
    """Leather leggings with knee guards and side lacing."""
    return draw(pad(M([
        "......GGGGGGGGGG",
        "......AAAAAAAAAA",
        "......AAAAAAAAAA",
        "......AAAAAAAAAd",
        ".....AAAAAAAAAd.",
        ".....AAAAAAAAA..",
        ".....AAAAAAAAA..",
        ".....AAAAAAAA...",
        ".....KKKKKKKK...",
        ".....KKKKKKKK...",
        ".....KKKKKKKK...",
        ".....BBBBBBBB...",
        "......BBBBBBB...",
        "......BBBBBBB...",
        "......BBBBBB....",
        "......BBBBBB....",
        "......BBBBBB....",
        "......TTTTTT....",
        "......TTTTTT....",
    ]), 6), LEATHER)


def leather_boots() -> Drawing:
    """A tall leather boot with a turned-down cuff and a strap."""
    return draw(pad([
        "..........TTTTTTTTTT............",
        "..........TTTTTTTTTT............",
        "..........TTTTTTTTTT............",
        "...........AAAAAAAA.............",
        "...........AAAAAAAA.............",
        "...........AAAAAAAA.............",
        "...........GGGGGGxG.............",
        "...........AAAAAAAA.............",
        "...........AAAAAAAA.............",
        "...........AAAAAAAA.............",
        "...........AAAAAAAAA............",
        "...........AAAAAAAAAA...........",
        "..........AAAAAAAAAAAAA.........",
        "..........AAAAAAAAAAAAAAA.......",
        "..........AAAAAAAAAAAAAAAAA.....",
        "..........AAAAAAAAAAAAAAAAAA....",
        "..........DDDDDDDDDDDDDDDDDD....",
        "..........ssssssssssssssssss....",
    ], 7), LEATHER)


def leather_belt() -> Drawing:
    """A belt buckled in a loop, the strap end hanging, holes along it."""
    d = loop(Drawing(dim_y=19), "l", "l")
    for x in (5, 8, 23, 26):
        d.put(x, belt_y(x) + 2, "l", 1, "hole")
    return buckle_front(d)



def leather_cloak() -> Drawing:
    """A traveller's cloak of hide with a fur collar."""
    rows = [r.replace("T", "D") for r in cloak_rows("F")]
    return draw(rows, {**LEATHER, "F": ("t", None), "A": ("l", None), "B": ("l", None), "U": ("t", None)}, dim_y=18)


# ======================================================================= mail

MAIL = {k: ("m", "mail") for k in "ABCDEFHJK"}
MAIL.update({"T": ("t", None), "U": ("t", None), "G": ("g", None), "d": ("m", 1), "e": ("m", 0),
             "o": ("g", 5), "P": ("m", None), "Q": ("t", None)})


def mail_coif() -> Drawing:
    """A mail coif (almófar): hood and shoulder cape of rings in one piece."""
    return draw(pad(M([
        "............HHHH",
        "..........HHHHHH",
        ".........HHHHHHH",
        "........HHHHHHHH",
        ".......HHHHHHHHH",
        ".......HHHHHHHHH",
        "......HHHHHHHeee",
        "......HHHHHHeddd",
        "......HHHHHHeddd",
        "......HHHHHHeddd",
        "......HHHHHHeddd",
        "......HHHHHHHddd",
        ".....HHHHHHHHHdd",
        ".....HHHHHHHHHHH",
        "....CCCCCCCCCCCC",
        "...CCCCCCCCCCCCC",
        "..CCCCCCCCCCCCCC",
        "..CCCCCCCCCCCCCC",
        "..CCCCCCCCCCCCCC",
        "..TTTTTTTTTTTTTT",
    ]), 4), MAIL)



def mail_mantle() -> Drawing:
    """A mail tippet over the shoulders on a leather collar."""
    return draw(pad(M([
        "..........TTTTTT",
        ".........TTeeeee",
        "........TTTeeeee",
        "......AATTTTTTTT",
        ".....AAAAAAAAAGG",
        "....AAAAAAAAAAGo",
        "...AAAAAAAAAAAGG",
        "...AAAAAAAAAAAAA",
        "..AAAAAAAAAAAAAA",
        "..AAAAAAAAAAAAAA",
        "..AAAAAAAAAAAAAA",
        "..AAAAAAAAAAAAAA",
        "..AAAAAAAAAAAAAA",
        "..TTTTTTTTTTTTTT",
    ]), 8), {**MAIL, "e": ("t", 1)})



def mail_hauberk() -> Drawing:
    """A long-sleeved hauberk (cota de malla) with a split skirt."""
    return draw(pad(M([
        ".........TTTTTTT",
        ".......AAAAAAAAA",
        ".....AAAAAAAAAAA",
        "....AAAAAAAAAAAA",
        "...BBBAAAAAAAAAA",
        "..BBBBBAAAAAAAAA",
        "..BBBBBAAAAAAAAA",
        "..BBBBBAAAAAAAAA",
        "..BBBBBAAAAAAAAA",
        "..BBBBBAAAAAAAAA",
        "..BBBBBAAAAAAAAA",
        "..TTTTTAAAAAAAAA",
        ".......AAAAAAAAA",
        ".......GGGGGGGGG",
        ".......DDDDDDDDD",
        "......DDDDDDDDDD",
        "......DDDDDDDDDD",
        "......DDDDDDDDD.",
        ".....DDDDDDDDDD.",
        ".....DDDDDDDDD..",
        ".....TTTTTTTTT..",
    ]), 5), MAIL)


def mail_mittens() -> Drawing:
    """A mail mitten with a leather palm and cuff strap."""
    return draw(pad([
        "...........AAAAAAAAA............",
        "..........AAAAAAAAAAAA..........",
        "..........AAAAAAAAAAAAA.........",
        "..........AAAAAAAAAAAAA.........",
        "..........AAAAAAAAAAAAA.........",
        "......FF..AAAAAAAAAAAAA.........",
        ".....FFFF.AAAAAAAAAAAAA.........",
        ".....FFFFFAAAAAAAAAAAAA.........",
        "......FFFFFAAAAAAAAAAAA.........",
        ".......FFFFFAAAAAAAAAAA.........",
        "........FFFFAAAAAAAAAAA.........",
        ".........FFAAAAAAAAAAA..........",
        "..........AAAAAAAAAAAA..........",
        "..........GGGGGGGGGGGG..........",
        "..........CCCCCCCCCCCC..........",
        ".........CCCCCCCCCCCCCC.........",
        ".........CCCCCCCCCCCCCC.........",
        "........CCCCCCCCCCCCCCCC........",
        "........TTTTTTTTTTTTTTTT........",
    ], 6), MAIL)


def mail_chausses() -> Drawing:
    """Mail chausses: leggings of rings tied to the belt with laces."""
    return draw(pad(M([
        "......TTTTTTTTTT",
        "......TT..TT..TT",
        "......AAAAAAAAAA",
        "......AAAAAAAAAA",
        "......AAAAAAAAAd",
        ".....AAAAAAAAAd.",
        ".....AAAAAAAAA..",
        ".....AAAAAAAAA..",
        ".....AAAAAAAA...",
        ".....AAAAAAAA...",
        ".....AAAAAAAA...",
        "......AAAAAAA...",
        "......AAAAAAA...",
        "......AAAAAA....",
        "......AAAAAA....",
        "......AAAAAA....",
        ".....AAAAAAA....",
        "...AAAAAAAAA....",
        "..AAAAAAAAAA....",
    ]), 7), MAIL)


def mail_sabatons() -> Drawing:
    """A mail-covered foot with a leather sole and a spur strap."""
    return draw(pad([
        "..........AAAAAAAA..............",
        "..........AAAAAAAA..............",
        "..........AAAAAAAA..............",
        "..........AAAAAAAA..............",
        "..........AAAAAAAAA.............",
        "..........GGGGGGGGGG............",
        ".........AAAAAAAAAAAA...........",
        ".........AAAAAAAAAAAAAA.........",
        ".........AAAAAAAAAAAAAAAA.......",
        "........AAAAAAAAAAAAAAAAAAA.....",
        "........AAAAAAAAAAAAAAAAAAAA....",
        "........TTTTTTTTTTTTTTTTTTTT....",
        "........TTTTTTTTTTTTTTTTTTT.....",
    ], 10), MAIL)


def mail_belt() -> Drawing:
    """A sword belt in a loop with metal mounts and a long strap end."""
    d = loop(Drawing(dim_y=19), "t", "t")
    for x0 in (4, 9, 21, 25):
        for x in (x0, x0 + 1):
            for y in range(belt_y(x), belt_y(x) + 4):
                if d.cells[y][x]:
                    d.put(x, y, "g", 4 if y - belt_y(x) <= 1 else 2, "mount")
    return buckle_front(d)



def mail_surcoat() -> Drawing:
    """A sleeveless surcoat over mail: rings show at the arms and the hem."""
    return draw(pad(M([
        ".........AAAAAAA",
        ".......AAAAAAAAA",
        ".....AAAATTTTTTT",
        "....AAAAATTTTTTT",
        "...AAAAAATTTTTTT",
        "..AAAAAAATTTTTGG",
        "..AAAAAAATTTTTGG",
        "..AAAAAAATTTTTGG",
        "..AAAAAAATTTGGGG",
        "..AAAAAAATTTGGGG",
        "..AAAAAAATTTTTGG",
        "........TTTTTTGG",
        "........UUUUUUUU",
        "........TTTTTTGG",
        ".......TTTTTTTGG",
        ".......TTTTTTTGG",
        "......TTTTTTTTGG",
        "......TTTTTTTTGG",
        "......DDDDDDDDDD",
        "......DDDDDDDDDD",
    ]), 5), {**MAIL, "U": ("g", None)})


# ======================================================================= plate

PLATE = {k: ("m", None) for k in "ABCDEFHJKNPR"}
PLATE.update({"T": ("t", None), "U": ("t", None), "G": ("g", None), "d": ("m", 1), "e": ("m", 0),
              "v": ("m", 0), "o": ("m", 1), "x": ("g", 5)})


def plate_helm() -> Drawing:
    """A great helm: flat crown, eye slits and a cross of reinforcement."""
    return draw(pad(M([
        "..........HHHHHH",
        "........HHHHHHHH",
        ".......HHHHHHHGG",
        "......HHHHHHHHGG",
        "......HHHHHHHHGG",
        ".....HHHHHHHHHGG",
        ".....HHHHHHHHHGG",
        ".....HHHHHHHHHGG",
        ".....GGGGGGGGGGG",
        ".....vvvvvvvvvGG",
        ".....JJJJJJJJJGG",
        ".....JJJJJJJJJGG",
        ".....JJJJJJJJJGG",
        ".....JJJJJoJoJGG",
        ".....JJJJJoJoJGG",
        ".....JJJJJJJJJGG",
        ".....JJJJJJJJJGG",
        "......JJJJJJJJGG",
        "......JJJJJJJJGG",
        ".......JJJJJJJGG",
        ".......KKKKKKKKK",
        "........KKKKKKKK",
    ]), 4), PLATE)


def shell(d: Drawing, lames: int = 3, rivets: bool = False) -> Drawing:
    """A shoulder guard seen from the front-left: a domed cap at the top-left
    and lames fanning out below it like the ribs of a shell."""
    cx, cy = 9.0, 6.0
    for y in range(2, 30):
        for x in range(2, 30):
            r = math.hypot(x - cx, y - cy)
            a = math.degrees(math.atan2(y - cy, x - cx))
            if not -12 <= a <= 112:
                continue
            if r <= 8.5:
                glow = math.hypot(x - cx + 2, y - cy + 1)   # highlight up and left of the centre
                d.put(x, y, "m", 5 if glow < 2.5 else 4 if glow < 5.5 else 3 if r < 7.5 else 2, "cap")
            elif r <= 8.5 + 3.5 * lames:
                k = int((r - 8.5) // 3.5)
                rr = r - 8.5 - 3.5 * k
                if -8 + 5 * k <= a <= 108 - 5 * k:
                    tone = 4 if rr < 1.3 else (3 if rr < 2.5 else 2)
                    d.put(x, y, "m", tone - (1 if y >= 22 and tone > 2 else 0), f"lame{k}")
    if rivets:
        for x, y in ((10, 7), (13, 10), (7, 11)):
            d.put(x, y, "g", 5, "rivet")
            d.put(x + 1, y, "g", 5, "rivet")
    return d


def plate_pauldrons() -> Drawing:
    """A plate pauldron seen from the front-left: a domed cap with a rolled
    edge, three lames sweeping down toward the arm."""
    d = shell(Drawing())
    for x in range(2, 30):           # a gilt rolled edge on the cap
        for y in range(2, 30):
            if 7.5 <= math.hypot(x - 9, y - 6) <= 8.5 and d.cells[y][x]:
                d.put(x, y, "g", 4 if math.atan2(y - 6, x - 9) < 0.8 else 3, "roll")
    return d



def plate_breastplate() -> Drawing:
    """A breastplate with a central ridge, a lower plackart and fauld lames."""
    return draw(pad(M([
        "......GGGG.....G",
        ".....AAAAAAAAAAG",
        "....AAAAAAAAAAAG",
        "....AAAAAAAAAAAG",
        "...AAAAAAAAAAAAG",
        "...AAAAAAAAAAAAG",
        "...AAAAAAAAAAAAG",
        "...AAAAAAAAAAAAG",
        "...AAAAAAAAAAAAG",
        "....AAAAAAAAAAAG",
        "....AAAAAAAAAAAG",
        ".....BBBBBBBBBBB",
        ".....BBBBBBBBBBB",
        ".....CCCCCCCCCCC",
        ".....CCCCCCCCCCC",
        "....DDDDDDDDDDDD",
        "....DDDDDDDDDDDD",
        "....TTTTTTTTTTTT",
    ]), 6), PLATE)


def plate_gauntlets() -> Drawing:
    """An hourglass gauntlet with jointed finger plates."""
    return draw(pad([
        "..........AAAABBBBDDDD..........",
        "..........AAAABBBBDDDDEE........",
        "..........NNNNPPPPRRRREEE.......",
        "..........AAAABBBBDDDDEEE.......",
        "..........NNNNPPPPRRRREEE.......",
        "..........AAAABBBBDDDDEEE.......",
        ".........CCCCCCCCCCCCCEEE.......",
        "......FF.CCCCCCCCCCCCCCEE.......",
        ".....FFFFCCCCCCCCCCCCCCC........",
        ".....FFFFFCCCCCCCCCCCCCC........",
        "......FFFFFCCCCCCCCCCCCC........",
        ".......FFFFFCCCCCCCCCCCC........",
        "........FFFKKKKKKKKKKKK.........",
        ".........FFKKKKKKKKKKK..........",
        "..........GGGGGGGGGGGG..........",
        ".........HHHHHHHHHHHHHH.........",
        "........HHHHHHHHHHHHHHHH........",
        ".......HHHHHHHHHHHHHHHHHH.......",
        "......HHHHHHHHHHHHHHHHHHHH......",
        "......JJJJJJJJJJJJJJJJJJJJ......",
    ], 6), PLATE)


def plate_cuisses() -> Drawing:
    """Leg harness: cuisses on the thighs, knee cops with their wings, greaves."""
    return draw(pad(M([
        "......TTTTTTTTTT",
        "......AAAAAAAAAA",
        "......AAAAAAAAAA",
        "......AAAAAAAAAd",
        ".....AAAAAAAAAd.",
        ".....BBBBBBBBB..",
        ".....BBBBBBBBB..",
        "...GGKKKKKKKK...",
        "...GGKKKKKKKK...",
        "....GKKKKKKKK...",
        ".....DDDDDDDD...",
        "......EEEEEEE...",
        "......EEEEEEE...",
        "......EEEEEE....",
        "......EEEEEE....",
        "......EEEEEE....",
        "......EEEEEE....",
        ".....FFFFFFF....",
        "...FFFFFFFFF....",
        "..FFFFFFFFFF....",
    ]), 6), PLATE)



def plate_sabatons() -> Drawing:
    """A pointed sabaton: the greave's foot, lames over the instep, a long toe."""
    return draw(pad([
        "...........AAAAAAA..............",
        "...........AAAAAAA..............",
        "...........AAAAAAA..............",
        "...........AAAAAAA..............",
        "..........BBBBBBBBB.............",
        "..........BBBBBBBBBBB...........",
        ".........CCCCCCCCCCCCCC.........",
        ".........CCCCCCCCCCCCCCCC.......",
        "........DDDDDDDDDDDDDDDDDDD.....",
        "........DDDDDDDDDDDDDDDDDDDDDD..",
        "........TTTTTTTTTTTTTTTTTTTTT...",
    ], 10), PLATE, dim_y=15)



def plate_belt() -> Drawing:
    """A knightly hip belt: square plaques all round a leather band."""
    d = loop(Drawing(dim_y=19), "m", "m", plaques=True)
    return buckle_front(d).dim_below(14)



def plate_surcoat() -> Drawing:
    """A fitted surcoat (jupon) over plate, with a heraldic cross."""
    return draw(pad(M([
        ".......AAA......",
        ".....AAAAATTTTTT",
        "....AAAAATTTTTTT",
        "...AAAAAATTTTTTT",
        "...AAAAAATTTTTGG",
        "...AAAAAATTTTTGG",
        "...AAAAAATTTTTGG",
        "......TTTTTTTTGG",
        "......TTTTTGGGGG",
        "......TTTTTGGGGG",
        "......TTTTTTTTGG",
        "......TTTTTTTTGG",
        ".....UUUUUUUUUUU",
        ".....TTTTTTTTTGG",
        ".....TTTTTTTTTGG",
        "....TTTTTTTTTTGG",
        "....TTTTTTTTTTGG",
        "....TT.TTTT.TTTT",
    ]), 6), {**PLATE, "U": ("g", None)})


# ======================================================================= tones

TYPES = {
    "cloth": ({"hood": cloth_hood, "mantle": cloth_mantle, "robe": cloth_robe, "gloves": cloth_gloves,
               "hose": cloth_hose, "shoes": cloth_shoes, "sash": cloth_sash, "cloak": cloth_cloak}, {
        "apprentice": {"c": "gear_linen", "t": "gear_tan", "g": "iron"},
        "officer": {"c": "gear_blue", "t": "gear_linen", "g": "gear_steel"},
        "master": {"c": "gear_crimson", "t": "gear_gold", "g": "gear_gold"},
    }),
    "leather": ({"hood": leather_hood, "spaulders": leather_spaulders, "jerkin": leather_jerkin,
                 "gloves": leather_gloves, "leggings": leather_leggings, "boots": leather_boots,
                 "belt": leather_belt, "cloak": leather_cloak}, {
        "apprentice": {"l": "gear_tan", "t": "gear_leather", "g": "iron"},
        "officer": {"l": "gear_leather", "t": "gear_green", "g": "gear_bronze"},
        "master": {"l": "gear_oxblood", "t": "gear_crimson", "g": "gear_gold"},
    }),
    "mail": ({"coif": mail_coif, "mantle": mail_mantle, "hauberk": mail_hauberk, "mittens": mail_mittens,
              "chausses": mail_chausses, "sabatons": mail_sabatons, "belt": mail_belt,
              "surcoat": mail_surcoat}, {
        "apprentice": {"m": "iron", "t": "gear_leather", "g": "iron"},
        "officer": {"m": "gear_steel", "t": "gear_blue", "g": "gear_bronze"},
        "master": {"m": "gear_silver", "t": "gear_crimson", "g": "gear_gold"},
    }),
    "plate": ({"helm": plate_helm, "pauldrons": plate_pauldrons, "breastplate": plate_breastplate,
               "gauntlets": plate_gauntlets, "cuisses": plate_cuisses, "sabatons": plate_sabatons,
               "belt": plate_belt, "surcoat": plate_surcoat}, {
        "apprentice": {"m": "iron", "t": "gear_leather", "g": "iron"},
        "officer": {"m": "gear_steel", "t": "gear_blue", "g": "gear_bronze"},
        "master": {"m": "gear_silver", "t": "gear_crimson", "g": "gear_gold"},
    }),
}


def write_all() -> int:
    count = 0
    for kind, (pieces, tones) in TYPES.items():
        for piece, make in pieces.items():
            drawing = make()
            for tone, ramps in tones.items():
                save_icon(f"icon.armor_{kind}@{piece}_{tone}", drawing, ramps)
                count += 1
    import gen_icons_gear_kit
    return count + gen_icons_gear_kit.write_all()
