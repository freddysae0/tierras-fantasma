"""Small creatures drawn by hand, pixel by pixel, seen from the front and the back.

The puppets of gen_mobs_render.py need room: a rat seen end on is six pixels
wide there, all outline. So the rat, the crow, the viper and the crab have
these drawings for the front and the back (the crab, which walks sideways and
always faces the viewer, for the profiles too). The other views are puppets.

A drawing is a list of rows. Each letter is a colour of its legend and '.' is
empty. `half` drawings only have the left side and the centre column.
"""

from __future__ import annotations

from dataclasses import dataclass

SHADOW_ROWS = 2     # half height of the shadow ellipse


def half(rows: str) -> list[str]:
    return [row + row[-2::-1] for row in rows.split()]


def full(rows: str) -> list[str]:
    return rows.split()


def swap(rows: list[str], letters: str, into: str) -> list[str]:
    return [row.translate(str.maketrans(letters, into)) for row in rows]


@dataclass
class Pose:
    rows: list[str]
    up: int = 0          # pixels over the ground
    dx: int = 0
    shadow: float = 6    # half width


def paint(pose: Pose, legend: dict[str, str], size: int, ground: int) -> list[list[str]]:
    """One cell: the drawing centred, with its last row on the ground line."""
    width = len(pose.rows[0])
    if any(len(row) != width for row in pose.rows):
        raise ValueError(f"ragged drawing: {[len(row) for row in pose.rows]}")
    cell = [["clear"] * size for _ in range(size)]
    for y in range(size):
        for x in range(size):
            if ((x + 0.5 - size / 2) / pose.shadow) ** 2 + ((y + 0.5 - ground) / SHADOW_ROWS) ** 2 <= 1:
                cell[y][x] = "shadow"
    left, top = (size - width) // 2 + pose.dx, ground + 1 - len(pose.rows) - pose.up
    for y, row in enumerate(pose.rows):
        for x, letter in enumerate(row):
            if letter != ".":
                cell[top + y][left + x] = legend[letter]
    return cell


# ---------------------------------------------------------------- plague rat

RAT = {"o": "mob_rat.0", "1": "mob_rat.1", "2": "mob_rat.2", "3": "mob_rat.3", "4": "mob_rat.4", "5": "mob_rat.5",
       "p": "mob_pink.3", "P": "mob_pink.2", "q": "mob_pink.1", "r": "mob_eye_red.4", "e": "mob_eye_red.3",
       "t": "mob_bone.5", "m": "mob_mouth.2"}

# big round ears, red eyes, a pointed snout with long teeth
RAT_HEAD = """
..ooo...
.opppo..
opPPPooo
opPPo344
.opo3444
..oo3344
..oer334
...oe344
...o2345
....o34P
....oopp
.....ott
"""
RAT_SHUT = RAT_HEAD.replace("oer3", "o113").replace("oe34", "o234")
# chest and paws, under the head; the tail curls out to one side
RAT_BODY = ["..o2oo1tt1oo2o..qq.", "..o2333333332oo...q", ".o223333333322o...q", ".o223o33333o22oqqq.",
            "..oppo.ooo.oppo....", "..oooo.....oooo...."]

RAT_BACK = """
..ooo...
.opppo..
oPPPPooo
oPPPo233
.oPo2333
..oo2334
..o22334
.o223344
.o233m44
o2233344
o2223334
o1222333
.o11222q
.oppo1oq
..oo.oqq
"""
RAT_TAIL = [".......qq......", "........qqq....", "..........q...."]


def rat_front(shut: bool = False, step: int = 0) -> list[str]:
    head = [row + "...." for row in half(RAT_SHUT if shut else RAT_HEAD)]
    body = list(RAT_BODY)
    if step:      # one paw lifted
        body[-2:] = ["..oppo.ooo.oooo....", "..oooo............."] if step > 0 else ["..oooo.ooo.oppo....", "...........oooo...."]
    return head[:-1] + body


def rat(anim: str, frame: int, facing: str) -> Pose:
    step = {1: 1, 3: -1}.get(frame, 0) if anim == "walk" else 0
    if facing == "front":
        lunge = (1, -1, -2, 0)[frame] if anim == "attack" else 0
        return Pose(rat_front(anim in ("hurt", "death") and frame == 0, step), up=lunge + (anim == "walk" and frame % 2),
                    dx=2, shadow=8)   # the tail is only on one side
    rows = half(RAT_BACK)
    tail = RAT_TAIL if step >= 0 else [row[::-1] for row in RAT_TAIL]
    return Pose(rows[:-1] + tail, up=(-2 if anim != "attack" else (-3, 0, 1, -1)[frame]) + (frame % 2 if anim == "walk" else 0), shadow=8)


# ---------------------------------------------------------------- crow

CROW = {"o": "mob_crow.0", "1": "mob_crow.1", "2": "mob_crow.2", "3": "mob_crow.3", "4": "mob_crow.4", "5": "mob_crow.5",
        "w": "mob_bone.5", "k": "mob_dark.0", "b": "mob_horn.5", "B": "mob_horn.4", "l": "mob_horn.2"}

# round head with a strong beak, claws, the tail fan under them
CROW_BODY = full("""
.........ooo
........o344
........owk4
........o3bb
........oobB
.......o22oB
.......o233o
.......o2233
........o223
........ollo
.........oo3
..........oo
""")
# each wing, and the row of the body where it starts
CROW_UP = -4, full("""
oo.......
o3oo.....
o432o....
.o4332o..
.o43322o.
..o43322o
...o33222
....o2222
.....oo22
.......oo
""")
CROW_LEVEL = 4, full("""
.oooooo..
o444333oo
o34433322
.o2o32222
...oo2222
.....oooo
""")
CROW_DOWN = 4, full("""
......ooo
....oo433
...o44332
..o443322
.o4433222
.o3332oo.
.o322o...
..oo.....
""")


def crow_rows(wing: tuple[int, list[str]], back: bool, shut: bool) -> list[str]:
    start, feathers = wing
    body = CROW_BODY
    if back:      # no face, and the tail in full
        body = swap(body, "wkbBl", "34332")
        body = body[:4] + full("........o333 .......o2233 .......o2233 ........o223 ........o223 .........o23 ........o234 .......oo2oo")
    elif shut:
        body = swap(body, "wk", "11")
    rows = [["."] * 12 for _ in range(len(body) + max(0, -start))]
    for first, part in ((start, feathers), (0, body)):
        for y, row in enumerate(part, first - min(0, start)):
            for x, letter in enumerate(row):
                if letter != ".":
                    rows[y][x] = letter
    return half("\n".join("".join(row) for row in rows))


CROW_FLIGHT = {"walk": (CROW_UP, CROW_LEVEL, CROW_DOWN, CROW_LEVEL), "attack": (CROW_UP, CROW_DOWN, CROW_DOWN, CROW_LEVEL),
               "hurt": (CROW_UP, CROW_LEVEL)}
CROW_HEIGHT = {"walk": (6, 8, 10, 8), "attack": (9, 5, 3, 6), "hurt": (7, 7)}


def crow(anim: str, frame: int, facing: str) -> Pose:
    wing, up = (CROW_UP, 5) if anim == "death" else (CROW_FLIGHT[anim][frame], CROW_HEIGHT[anim][frame])
    return Pose(crow_rows(wing, facing == "back", anim in ("hurt", "death")), up=up, shadow=6)


# ---------------------------------------------------------------- viper

SNAKE = {"o": "mob_snake.0", "1": "mob_snake.1", "2": "mob_snake.2", "3": "mob_snake.3", "4": "mob_snake.4", "5": "mob_snake.5",
         "g": "mob_eye_gold.4", "k": "mob_dark.0", "r": "mob_eye_red.3", "c": "mob_cream.4", "C": "mob_cream.3", "z": "mob_dark.1"}

# the neck raised over two coils with the dark zigzag, the tongue out
SNAKE_HEAD = full("""
......ooooo......
....oo34443oo....
...o344444443o...
...ogk44444kgo...
...ogg44444ggo...
...o334444433o...
....oo33333oo....
.....oocrcoo.....
......ocrco......
.....orcCcro.....
......oCcCo......
""")
SNAKE_COILS = full("""
..ooooocccoooooo.
.o34zoocCcooz443o
o34zz4oocoo4zz43o
o3z44zz434zz44z3o
o23zz3344433zz32o
.oo2233333332oo..
.o4zooooooooo3zo.
o344z44zz44z443o.
.o2233zz33z322o..
..ooooooooooooo..
""")


def snake(anim: str, frame: int, facing: str) -> Pose:
    head, coils = list(SNAKE_HEAD), SNAKE_COILS
    if anim == "walk" and frame in (1, 2):      # the coils slide one way, the neck the other
        coils = [row[::-1] for row in coils]
    sway = (0, 1, 0, -1)[frame] if anim == "walk" else 0
    if anim == "attack":
        head = head[:-2] if frame == 2 else head + [head[-1]] * (2, 1, 0, 1)[frame]
    if (anim == "walk" and frame % 2) or facing == "back":      # the tongue goes in and out
        head = swap(head, "r", "c")
        head[9 if len(head) > 9 else -1] = "......ocCco......"
    if anim in ("hurt", "death"):
        head = swap(head, "gk", "11")
    if facing == "back":
        head = swap(head, "gkcC", "4433")
        head = [row.replace("44444", "44z44") if i % 2 else row for i, row in enumerate(head)]
        coils = swap(coils, "cC", "33")
    head = [("." * sway + row)[:17] if sway > 0 else (row + "." * -sway)[-17:] for row in head]
    joined = head + coils[2:]
    return Pose(joined, shadow=10)


# ---------------------------------------------------------------- beach crab

CRAB = {"o": "mob_crab.0", "1": "mob_crab.1", "2": "mob_crab.2", "3": "mob_crab.3", "4": "mob_crab.4", "5": "mob_crab.5",
        "w": "mob_bone.5", "k": "mob_dark.0"}

# a claw seen from the front, open or shut, and the shell between two of them
CLAW_OPEN = full("""
.oo.oo.
o5o.o4o
o54o44o
o54444o
.o443o.
..o3o..
""")
CLAW_SHUT = full("""
..ooo..
.o544o.
o544o4o
o54444o
.o443o.
..o3o..
""")
SHELL = half("""
....oo...
....wk...
....ww...
.oooooooo
o34455555
o34444455
o33444444
.o3344444
.oo233k22
...oooooo
""")
SHELL_BACK = half("""
.........
.........
....ooooo
.ooo44555
o34444555
o33444444
o33344444
.o2333344
.oo222222
...oooooo
""")
LEGS = (full("""
.o3o.o3oo.......oo3o.o3o.
o3o.o3o...........o3o.o3o
o2..o2.............2o..2o
"""), full("""
o3o..o3oo.......oo3o..o3o
o2o.o3o...........o3o.o2o
....o2.............2o....
"""))


def crab_rows(left: list[str], right: list[str], left_down: int, right_down: int, legs: int, back: bool, shut: bool) -> list[str]:
    width, height = 25, 17
    grid = [["."] * width for _ in range(height)]

    def stamp(rows, x0, y0):
        for y, row in enumerate(rows):
            for x, letter in enumerate(row):
                if letter != ".":
                    grid[y0 + y][x0 + x] = letter
    stamp(LEGS[legs], 0, 14)
    shell = SHELL_BACK if back else SHELL
    stamp(swap(shell, "wk", "44") if shut and not back else shell, 4, 5)
    stamp(left, 0, 1 + left_down)
    stamp([row[::-1] for row in right], width - 7, 1 + right_down)
    return ["".join(row) for row in grid]


def crab(anim: str, frame: int, facing: str) -> Pose:
    back = facing == "back"
    # the claw on the side it goes to is the one held up
    downs = {"left": (1, 4), "right": (4, 1)}.get(facing, (2, 2))
    left = right = CLAW_OPEN
    up, dx = 0, 0
    if anim == "walk":
        up = frame % 2
        left, right = ((CLAW_SHUT, CLAW_OPEN), (CLAW_OPEN, CLAW_OPEN), (CLAW_OPEN, CLAW_SHUT), (CLAW_OPEN, CLAW_OPEN))[frame]
    elif anim == "attack":
        downs = ((0, 0), (0, 0), (3, 3), (2, 2))[frame]
        left = right = CLAW_OPEN if frame < 2 else CLAW_SHUT
        dx = {"left": -1, "right": 1}.get(facing, 0) * (0, 1, 2, 1)[frame]
        up = (1, 0, 0, 0)[frame]
    elif anim == "hurt" or anim == "death" and frame == 0:
        left = right = CLAW_SHUT
        downs = (4, 4)
    elif anim == "death":        # on its back, with the legs up
        rows = crab_rows(CLAW_SHUT, CLAW_SHUT, 5, 5, 0, True, True)
        rows = [row for row in rows if set(row) != {"."}]
        return Pose(swap(rows[::-1], "345", "234"), shadow=11)
    return Pose(crab_rows(left, right, *downs, frame % 2, back, anim in ("hurt", "death")), up=up, dx=dx, shadow=10)


# ---------------------------------------------------------------- what is left of a wisp

# a handful of pale ash with a dark rim, and some coals that still glow
EMBER = full("""
......ooo..oo..
..ooo.o55oo4o..
.o4455454gg45o.
o34gG4445443g4o
.o33343g4333oo.
...ooo.oooo....
""")


def ember(ramp: str):
    """For Mob.drawn: the puppet goes out, and from the third frame of the death
    only the ember is left, the same from every side."""
    legend = {"o": "mob_stone.0", "3": "mob_stone.3", "4": "mob_stone.4", "5": "mob_stone.5",
              "g": f"{ramp}.3", "G": f"{ramp}.4"}
    hot = swap(EMBER, "g", "G")

    def cell(anim: str, frame: int, facing: str, size: int, ground: float):
        if anim != "death" or frame < 2:
            return facing
        return paint(Pose(hot if frame == 2 else EMBER, shadow=8.5), legend, size, int(ground))
    return cell


# ----------------------------------------------------------------

def drawn(creature, legend: dict[str, str], views=("front", "back"), falls=None):
    """The function that Mob.drawn expects: (anim, frame, facing, size, ground)
    -> a painted cell, or the direction of the puppet to use instead.

    The fall is the puppet's, after the first frame. `falls` says which of its
    views to use, when from the front there would be little to see."""
    def cell(anim: str, frame: int, facing: str, size: int, ground: float):
        if facing not in views:
            return facing
        if anim == "death" and frame and len(views) == 2:
            return (falls or {}).get(facing, facing)
        return paint(creature(anim, frame, facing), legend, size, int(ground))
    return cell
