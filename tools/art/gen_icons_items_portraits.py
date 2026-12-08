"""Icons of catalog section 5.6: the race portraits of the character creation
screen (icon.race), a man and a woman of each of the 8 races, 64 x 64.

Each portrait is a head and shoulders seen from the front, built from the
same parts (shoulders, neck, head, ears, hair, eyes, nose, mouth) with the
traits of each race in docs/lore/razas.md: the survivors of the plague, the
bearded miners of Frislanda, the old elves of the mists, the curious gnomes
with their lenses, the freed orcs of Thule, the stone-skinned trolls of Buss,
the goblin traders of the Seven Cities and the drowned dead of the Isle of
Demons. Engine and ramps: gen_icons_items.py.
"""

from __future__ import annotations

from gen_icons_items import Icon, arc, ellipse, grow, line, outline_of, poly, rect, ring

CX = 32


def bust(i: Icon, cloth: str, collar: str | None = None, wide: float = 25) -> None:
    i.add(ellipse(CX, 63, wide, 16) - rect(0, 63, 64, 2), cloth, levels=(1, 2, 3, 3), reach=4, bias=0.4)
    if collar:
        i.add(ellipse(CX, 50, 12, 4.5), collar, levels=(2, 3, 4, 4), reach=2)


def head(i: Icon, skin: str, cy: float, rx: float, ry: float, jaw: float = 0.75, neck: int = 9) -> None:
    i.add(rect(CX - neck // 2, int(cy + ry * 0.6), neck, 11), skin, levels=(1, 1, 2, 2), reach=2, bias=0.2)
    face = ellipse(CX, cy, rx, ry) | ellipse(CX, cy + ry * 0.35, rx * jaw, ry * 0.75)
    i.add(face, skin, levels=(2, 3, 3, 4), reach=4, bias=0.45, cuts=(-0.3, 0.0, 0.5))
    chin = max(y for _, y in face)
    i.paint(rect(CX - neck // 2, chin + 1, neck, 2) - face, f"{skin}.1")       # the chin's shadow on the neck
    i.paint({(CX + int(rx * 0.55) + dx, int(cy + ry * 0.35) + dy) for dx, dy in ((0, 0), (1, 0), (0, 1))},
            f"{skin}.2")                                                         # cheek in shade (right)


def eyes(i: Icon, cy: int, gap: int, iris: str, white: str = "it_white.4", wide: int = 3, brow: str | None = None,
         brow_tilt: int = 0, socket: str | None = None, lid: str | None = None) -> None:
    for side in (-1, 1):
        x0 = CX + side * gap - (wide // 2) - (1 if side < 0 else 0)
        if socket:
            i.paint(rect(x0 - 1, cy - 1, wide + 2, 4), socket)
        i.paint(rect(x0, cy, wide, 2), white)
        ix = x0 + (wide - 2 if side < 0 else 0)
        i.paint(rect(ix, cy, 2, 2), iris)
        i.px(ix, cy, "it_white.5")                                # a glint in the eye
        if lid:
            i.paint(line([(x0 - 1, cy - 1), (x0 + wide - 1, cy - 1)]), lid)   # upper lid and lashes
        if brow:
            i.paint(line([(x0 - 1, cy - 2 - (brow_tilt if side < 0 else 0)),
                          (x0 + wide, cy - 2 - (brow_tilt if side > 0 else 0))]), brow)


def nose_mouth(i: Icon, skin: str, cy: int, nose_len: int = 4, mouth_y: int = 0, mouth_w: int = 5,
               lips: str | None = None, big_nose: float = 0) -> None:
    if big_nose:
        i.add(ellipse(CX + 0.5, cy + nose_len, big_nose, big_nose * 0.85), skin, levels=(2, 3, 4, 4), reach=2)
    else:
        i.paint(line([(CX + 1, cy), (CX + 1, cy + nose_len)]), f"{skin}.2")
        i.px(CX - 1, cy + nose_len - 1, f"{skin}.4")                      # lit tip
        i.paint(rect(CX - 1, cy + nose_len + 1, 3, 1), f"{skin}.1")
    my = mouth_y or cy + nose_len + 5
    i.paint(line([(CX - mouth_w // 2, my), (CX + mouth_w // 2, my)]), lips or f"{skin}.1")


def strands(i: Icon, mask: set, ramp: str, top: float, bottom: float, spread: float) -> None:
    """Locks of hair: dark lines that fan out from the crown, a lit streak on
    the left (light from the top left). Only inside the hair, off its outline."""
    inside = mask - outline_of(mask)
    for k, dx in enumerate(range(-int(spread), int(spread) + 1, 3)):
        lock = line([(CX + dx * 0.35, top), (CX + dx * 0.8, (top + bottom) / 2), (CX + dx, bottom)])
        if dx < -spread * 0.3 and k % 2 == 0:
            i.detail(shift_x(lock, 1) & inside, f"{ramp}.4")
        i.detail(lock & inside, f"{ramp}.{1 if k % 2 else 2}")


def shift_x(mask: set, dx: int) -> set:
    return {(x + dx, y) for x, y in mask}


def hair_short(i: Icon, ramp: str, cy: float, rx: float, ry: float) -> None:
    cap = ellipse(CX, cy - 2, rx + 1.5, ry + 0.5) - ellipse(CX, cy + 5, rx - 1, ry - 1) \
        - rect(0, int(cy + 2), 64, 40)
    mask = cap | rect(int(CX - rx - 1), int(cy - 3), 3, 7) | rect(int(CX + rx - 2), int(cy - 3), 3, 7)
    i.add(mask, ramp, levels=(1, 2, 3, 4), reach=3, bias=0.5)
    strands(i, mask, ramp, cy - ry - 1, cy + 3, rx + 2)


def hair_long(i: Icon, ramp: str, cy: float, rx: float, ry: float, length: int = 22, behind: bool = True) -> None:
    if behind:
        mask = rect(int(CX - rx - 2), int(cy - 2), int(rx * 2 + 5), length) | ellipse(CX, cy - 1, rx + 2.5, ry + 1)
        i.add(mask, ramp, levels=(1, 1, 2, 3), reach=2)
        for side in (-1, 1):   # locks hanging down the sides
            for k in range(3):
                x = CX + side * (rx + 1 - k * 2)
                i.detail(line([(x, cy + 2), (x + side, cy + length - 4)]) & (mask - outline_of(mask)),
                         f"{ramp}.{1 if k % 2 else 3}")


def hair_front(i: Icon, ramp: str, cy: float, rx: float, ry: float, part: int = 0) -> None:
    cap = ellipse(CX, cy - 2, rx + 2, ry + 0.5) - ellipse(CX + part, cy + 6, rx - 1.5, ry - 1) - rect(0, int(cy + 1),
                                                                                                    64, 40)
    i.add(cap, ramp, levels=(1, 2, 3, 4), reach=3, bias=0.5)
    strands(i, cap, ramp, cy - ry - 1, cy + 2, rx + 2)


def ears_pointed(i: Icon, skin: str, cy: float, rx: float, length: float, up: float) -> None:
    for side in (-1, 1):
        x = CX + side * (rx - 1)
        i.add(poly([(x, cy - 2), (x + side * length, cy - up), (x, cy + 4)]), skin, levels=(2, 3, 3, 4), reach=1)
        i.paint(line([(x + side * 1, cy), (x + side * length * 0.7, cy - up * 0.7)]), f"{skin}.1")


def ears_round(i: Icon, skin: str, cy: float, rx: float, r: float) -> None:
    for side in (-1, 1):
        i.add(ellipse(CX + side * (rx + r * 0.3), cy + 1, r * 0.7, r), skin, levels=(2, 3, 3, 4), reach=1)
        i.paint(line([(CX + side * (rx + r * 0.3), cy - r * 0.4 + 1), (CX + side * (rx + r * 0.3), cy + r * 0.4 + 1)]),
                f"{skin}.1")


# ---------------------------------------------------------------- races

def human(female: bool) -> Icon:
    i = Icon(64)
    skin, cy, rx, ry = "it_skin_human", 27, 12, 14
    hair = "it_hair_blond" if female else "it_hair_brown"
    if female:
        hair_long(i, hair, cy, rx, ry, 24)
    bust(i, "it_blue", "it_linen")
    head(i, skin, cy, rx - (1 if female else 0), ry, jaw=0.7 if female else 0.8)
    ears_round(i, skin, cy, rx - 1, 3)
    if female:
        hair_front(i, hair, cy, rx, ry, part=-3)
    else:
        hair_short(i, hair, cy, rx, ry)
        i.paint(rect(CX - 6, cy + 11, 13, 2), f"{hair}.2")       # a short beard shadow
    eyes(i, cy + 2, 5, "it_hair_brown.1", brow=f"{hair}.1", lid=f"{skin}.0")
    nose_mouth(i, skin, cy + 4, 4, lips="it_berryred.3" if female else None)
    return i


def dwarf(female: bool) -> Icon:
    i = Icon(64)
    skin, cy, rx, ry = "it_skin_dwarf", 28, 14, 13
    hair = "it_hair_red" if not female else "it_hair_brown"
    bust(i, "it_iron", "it_leather", wide=28)
    head(i, skin, cy, rx, ry, jaw=0.85, neck=12)
    ears_round(i, skin, cy, rx - 1, 3)
    if female:
        for side in (-1, 1):   # two thick braids over the shoulders
            i.add(line([(CX + side * 12, cy + 2), (CX + side * 14, cy + 16), (CX + side * 13, cy + 28)], 5), hair,
                  levels=(1, 2, 3, 4), reach=2)
            for k in range(3):
                i.paint(line([(CX + side * 12 - 2, cy + 8 + k * 6), (CX + side * 12 + 2, cy + 9 + k * 6)]),
                        f"{hair}.1")
        hair_front(i, hair, cy, rx, ry)
        nose_mouth(i, skin, cy + 4, 3, big_nose=3, lips="it_berryred.3")
    else:
        hair_front(i, hair, cy, rx, ry)
        beard = poly([(CX - 14, cy + 2), (CX + 14, cy + 2), (CX + 12, cy + 18), (CX + 5, cy + 27), (CX, cy + 30),
                       (CX - 5, cy + 27), (CX - 12, cy + 18)]) - ellipse(CX, cy + 1, 9, 5)
        i.add(beard, hair, levels=(1, 2, 3, 4), reach=3, bias=0.5)
        for x in (-6, 0, 6):
            i.paint(line([(CX + x, cy + 14), (CX + x, cy + 24 - abs(x))]), f"{hair}.1")
        nose_mouth(i, skin, cy + 3, 3, big_nose=3.4, mouth_y=cy + 11)
        i.paint(line([(CX - 6, cy + 9), (CX - 1, cy + 8)]) | line([(CX + 1, cy + 8), (CX + 6, cy + 9)]), f"{hair}.3")
    eyes(i, cy + 1, 6, "it_sapphire.2", brow=f"{hair}.1", lid=f"{skin}.0")
    return i


def elf(female: bool) -> Icon:
    i = Icon(64)
    skin, cy, rx, ry = "it_skin_elf", 26, 11, 15
    hair = "it_hair_white" if female else "it_hair_blond"
    hair_long(i, hair, cy, rx, ry, 30 if female else 24)
    bust(i, "it_leaf_dark", "it_leaf", wide=22)
    ears_pointed(i, skin, cy, rx, 10, 9)
    head(i, skin, cy, rx, ry, jaw=0.62)
    hair_front(i, hair, cy, rx, ry, part=4)
    i.add(rect(CX - 10, int(cy - 9), 21, 2), "it_silver", levels=(3, 4, 4, 5), reach=1)    # a silver circlet
    i.add(ellipse(CX + 0.5, cy - 8, 1.6), "it_emerald", levels=(3, 4, 5, 5), reach=1)
    eyes(i, cy + 2, 5, "it_emerald.2", brow=f"{hair}.2", brow_tilt=1, lid=f"{skin}.0")
    nose_mouth(i, skin, cy + 4, 4, mouth_w=4, lips="it_berryred.3" if female else None)
    return i


def gnome(female: bool) -> Icon:
    i = Icon(64)
    skin, cy, rx, ry = "it_skin_gnome", 30, 14, 13
    hair = "it_hair_red" if female else "it_hair_white"
    if female:
        for side in (-1, 1):   # pigtails
            i.add(ellipse(CX + side * 17, cy + 6, 4, 7), hair, levels=(1, 2, 3, 4), reach=2)
    bust(i, "it_leather_light", "it_linen", wide=22)
    ears_round(i, skin, cy, rx, 5)
    head(i, skin, cy, rx, ry, jaw=0.8, neck=8)
    if female:
        hair_front(i, hair, cy, rx, ry, part=-4)
    else:
        for side in (-1, 1):   # white tufts above the ears
            i.add(ellipse(CX + side * 13, cy - 4, 4, 5), hair, levels=(2, 3, 4, 4), reach=2)
    # brass goggles pushed up on the forehead: the alchemists of Alambique
    i.add(rect(CX - 14, int(cy - 9), 29, 3), "it_leather", levels=(1, 2, 2, 3), reach=1)
    for side in (-1, 1):
        i.add(ellipse(CX + side * 6 + 0.5, cy - 8, 4.5), "it_bronze", levels=(2, 3, 4, 5), reach=1)
        i.add(ellipse(CX + side * 6 + 0.5, cy - 8, 2.6), "it_glass", levels=(3, 4, 4, 5), reach=1, outline=False)
    eyes(i, cy + 1, 6, "it_sapphire.3", wide=4, brow=f"{hair}.2", lid=f"{skin}.0")
    nose_mouth(i, skin, cy + 2, 4, big_nose=3.6, mouth_y=cy + 10, lips="it_berryred.3" if female else None)
    if not female:
        i.add(ellipse(CX, cy + 12, 6, 3), hair, levels=(2, 3, 4, 4), reach=1)   # moustache
    return i


def orc(female: bool) -> Icon:
    i = Icon(64)
    skin, cy, rx, ry = "it_skin_orc", 28, 13, 14
    hair = "it_hair_black"
    if female:
        hair_long(i, hair, cy, rx, ry, 26)
    bust(i, "it_fur", "it_fur", wide=28)
    i.add(ring(CX, 50, 11, 8, 4, 2), "it_iron", levels=(2, 3, 4, 4), reach=1)   # a broken chain collar
    ears_pointed(i, skin, cy, rx, 5, 4)
    head(i, skin, cy, rx, ry, jaw=0.95 if not female else 0.8, neck=13)
    if female:
        hair_front(i, hair, cy, rx, ry, part=0)
    else:
        i.add(ellipse(CX, cy - 13, 5, 4) | rect(CX - 2, int(cy - 18), 5, 5), hair, levels=(1, 2, 3, 4), reach=2)
    i.paint(rect(CX - 10, cy - 1, 21, 2), f"{skin}.1")       # heavy brow
    eyes(i, cy + 2, 5, "it_red.3", white="it_fat.3", lid=f"{skin}.0")
    nose_mouth(i, skin, cy + 4, 4, mouth_y=cy + 11, mouth_w=9)
    for side in (-1, 1):   # tusks from the lower jaw, over the lip
        h = 4 if female else 6
        tusk = poly([(CX + side * 2.5, cy + 13), (CX + side * 4, cy + 12 - h), (CX + side * 6, cy + 13)])
        i.add(tusk, "it_bone", flat=4, outline=False, inner=False)
        i.paint({(round(CX + side * 4) - (side > 0), cy + 13 - h)}, "it_bone.5")
        i.paint({(round(CX + side * 6) - (side > 0), y) for y in range(cy + 13 - h + 2, cy + 13)}, "it_bone.2")
    if not female:
        i.paint(line([(CX + 5, cy - 6), (CX + 9, cy + 5)]), f"{skin}.1")   # an old scar
    return i


def troll(female: bool) -> Icon:
    i = Icon(64)
    skin, cy, rx, ry = "it_skin_troll", 27, 14, 15
    hair = "it_hair_moss"
    if female:
        hair_long(i, hair, cy, rx, ry, 28)
    bust(i, "it_leaf_dark", "it_fur_grey", wide=29)
    ears_round(i, skin, cy, rx, 5)
    head(i, skin, cy, rx, ry, jaw=0.9, neck=14)
    if female:
        hair_front(i, hair, cy, rx, ry, part=2)
    else:
        hair_short(i, hair, cy, rx, ry)
        beard = poly([(CX - 12, cy + 8), (CX + 12, cy + 8), (CX + 8, cy + 18), (CX, cy + 22), (CX - 8, cy + 18)]) \
            - ellipse(CX, cy + 9, 6, 3)
        i.add(beard, hair, levels=(1, 2, 3, 4), reach=2)
    i.paint(rect(CX - 11, cy - 1, 23, 3), f"{skin}.1")       # stone brow
    eyes(i, cy + 3, 6, "it_topaz.3", white="it_fat.2", lid=f"{skin}.0")
    # the long nose of the folk tales, and the cracks of stone on the skin
    i.add(poly([(CX - 2, cy + 2), (CX + 3, cy + 2), (CX + 5, cy + 12), (CX + 1, cy + 14), (CX - 3, cy + 11)]), skin,
          levels=(2, 3, 4, 4), reach=2)
    if female:
        i.paint(line([(CX - 4, cy + 16), (CX + 5, cy + 16)]), f"{skin}.0")
    i.paint(line([(CX - 10, cy + 4), (CX - 8, cy + 8), (CX - 9, cy + 11)]) | line([(CX + 9, cy - 5), (CX + 11, cy - 2)]),
            f"{skin}.1")
    if female:
        for x, y in ((CX - 9, cy - 11), (CX + 8, cy - 12), (CX - 15, cy + 2)):
            i.add(ellipse(x, y, 3), "it_flower_white", levels=(3, 4, 4, 5), reach=1)
            i.px(x, y, "it_flower_yellow.4")
    else:
        i.add(ellipse(CX - 7, cy - 11, 3, 2) | ellipse(CX + 9, cy - 9, 2.6, 2), "it_flower_yellow",
              levels=(2, 3, 3, 4), reach=1)   # lichen
    return i


def goblin(female: bool) -> Icon:
    i = Icon(64)
    skin, cy, rx, ry = "it_skin_goblin", 29, 12, 12
    if female:
        hair_long(i, "it_hair_black", cy, rx, ry, 18)
    bust(i, "it_red", "it_gold", wide=22)
    ears_pointed(i, skin, cy, rx, 13, 7)
    head(i, skin, cy, rx, ry, jaw=0.6, neck=7)
    # a trader's cap
    i.add(ellipse(CX, cy - 9, 13, 5) | poly([(CX - 9, cy - 10), (CX + 4, cy - 20), (CX + 12, cy - 9)]), "it_red",
          levels=(1, 2, 3, 4), reach=2)
    i.add(rect(CX - 12, int(cy - 9), 25, 2), "it_gold", levels=(3, 4, 4, 5), reach=1)
    eyes(i, cy + 1, 5, "it_gold.3", white="it_fat.4", brow=f"{skin}.0", brow_tilt=-1, lid=f"{skin}.0")
    i.add(poly([(CX - 1, cy + 2), (CX + 2, cy + 2), (CX + 8, cy + 9), (CX + 1, cy + 8)]), skin, levels=(2, 3, 4, 4),
          reach=1)   # long pointed nose
    i.paint(line([(CX - 5, cy + 11), (CX - 1, cy + 12), (CX + 4, cy + 11), (CX + 6, cy + 9)]), f"{skin}.0")   # grin
    if female:
        for side in (-1, 1):
            i.add(ring(CX + side * 13, cy + 5, 2, 0.8), "it_gold", levels=(3, 4, 4, 5), reach=1)
    return i


def undead(female: bool) -> Icon:
    i = Icon(64)
    skin, cy, rx, ry = "it_skin_undead", 27, 11, 15
    hair = "it_hair_white"
    if female:
        hair_long(i, hair, cy, rx, ry, 30)
    bust(i, "it_ash", "it_fur_grey", wide=24)
    ears_round(i, skin, cy, rx - 1, 3)
    head(i, skin, cy, rx, ry, jaw=0.6, neck=7)
    if female:
        hair_front(i, hair, cy, rx, ry, part=3)
    else:
        # thin, receding hair: strands on the sides, a bare crown
        for side in (-1, 1):
            i.add(line([(CX + side * 9, cy - 10), (CX + side * 12, cy), (CX + side * 11, cy + 8)], 3), hair,
                  levels=(1, 2, 3, 3), reach=1)
        i.paint(line([(CX - 5, cy - 9), (CX - 1, cy - 4)]) | line([(CX + 3, cy - 10), (CX + 6, cy - 6)]), f"{skin}.2")
    # drowned in the plague ships: sunken eyes with a cold light, hollow cheeks
    eyes(i, cy + 2, 5, "it_eye_glow.5", white="it_skin_undead.0", socket="it_skin_undead.1", lid=f"{skin}.0")
    i.paint(line([(CX - 8, cy + 7), (CX - 6, cy + 11)]) | line([(CX + 8, cy + 7), (CX + 6, cy + 11)]), f"{skin}.1")
    nose_mouth(i, skin, cy + 4, 4, mouth_w=5)
    i.paint(rect(CX - 2, cy + 10, 5, 1), f"{skin}.0")
    seaweed = line([(CX - 10, cy - 4), (CX - 12, cy + 6), (CX - 10, cy + 16)], 2) if female else \
        line([(CX + 4, cy + 18), (CX + 7, cy + 24)], 2)
    i.add(seaweed, "it_leaf_dark", levels=(2, 3, 3, 4), reach=1)
    return i


RACES = (("human", human), ("dwarf", dwarf), ("elf", elf), ("gnome", gnome), ("orc", orc), ("troll", troll),
         ("goblin", goblin), ("undead", undead))


def build(writer, only=""):
    if not ("icon.race".startswith(only) or only.startswith("icon.race@") or only == "icon.race"):
        return
    for name, fn in RACES:
        for sex, female in (("male", False), ("female", True)):
            writer.save(f"icon.race@{name}_{sex}", fn(female))
