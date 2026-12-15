"""Four-legged creatures of section 4: wild animals, folklore beasts and mounts.

Each function returns a Mob: measures for the quadruped skeleton, colors and
the extras that make the species (a mane, tusks, antlers, a saddle).
"""

from __future__ import annotations

import math

import gen_mobs_drawn as drawn
from gen_mobs import Mob
from gen_mobs_render import Material, add, lerp, rot_x
from gen_mobs_rigs import Quad, quadruped, state

# materials every beast shares
COMMON = {
    "mouth": Material("mob_mouth", (1, 2, 3)),
    "bone": Material("mob_bone", (2, 3, 4)),
    "dark": Material("mob_dark", (1, 2, 3)),
}


def mats(**extra) -> dict[str, Material]:
    m = dict(COMMON)
    m.update(extra)
    return m


def fur(ramp: str, tones=(1, 2, 3, 4)) -> Material:
    return Material(ramp, tones)


def posed(q: Quad, extras=None):
    def pose(anim, frame, facing):
        return quadruped(q, state(anim, frame, facing), extras)
    return pose


# ---------------------------------------------------------------- shared extras

def mane(p, j, mat, r=1.6, back=0.6, group=1):
    """A crest of hair along the top of the neck (horses, the black dog)."""
    a, b = j["neck_base"], j["head"]
    pts = [add(lerp(a, b, t), (0, -back, 2.2 + r * 0.4)) for t in (0.0, 0.35, 0.7, 0.95)]
    p.chain(pts, [r * 1.1, r, r * 0.9, r * 0.6], mat, group)


def saddle(p, j, size=1.0, cloth="cloth", leather="leather", metal="metal", reins=True):
    """Blanket, seat, stirrups and reins on the back of a mount."""
    top = lerp(j["rump"], j["chest"], 0.55)
    r = j["side_r"]
    z = top[2] + r + 0.4                    # the top of the blanket
    y0, y1 = top[1] - 3.4 * size, top[1] + 3.4 * size
    # the blanket: a shell over the back that hangs down the flanks
    axis_z = top[2]
    p.cap((0, y0, axis_z), (0, y1, axis_z), r + 0.8, r + 0.8, cloth, 13, top_only=-0.15)
    for side in (-1, 1):
        strap_top = (side * (r * 0.8), top[1], z - 1.0)
        stirrup = (side * (r + 1.6), top[1] + 0.5, axis_z - r * 0.7 - 3 * size)
        p.cap(strap_top, stirrup, 0.6, 0.6, leather, 14)
        p.ball(stirrup, 1.2 * size, metal, 14)
    p.cap((-1.0, y0 + 1.2, z + 0.6), (-1.0, y1 - 1.4, z + 0.4), 2.4 * size, 2.2 * size, leather, 15)
    p.cap((1.0, y0 + 1.2, z + 0.6), (1.0, y1 - 1.4, z + 0.4), 2.4 * size, 2.2 * size, leather, 15)
    p.ball((0, y1 - 1.0, z + 2.2 * size), 1.6 * size, leather, 15)
    p.cap((-2.2, y0 + 0.8, z + 2.2 * size), (2.2, y0 + 0.8, z + 2.2 * size), 1.6 * size, 1.6 * size, leather, 15)
    if reins:
        p.cap((0, y1 - 1.0, z + 2.2 * size), j["snout_root"], 0.5, 0.5, leather, 16)


def ram_horns(p, j, r=1.8, size=1.0, mat="horn"):
    """Big horns that curl back, down and forward around the ears."""
    head = j["head"]
    for side in (-1, 1):
        pts = []
        for i in range(7):
            a = i / 6 * 1.6 * math.pi
            rad = (4.5 - i * 0.35) * size
            pts.append(add(head, (side * (3.0 + i * 0.45) * size, (-math.sin(a) * rad) - 0.5,
                                  (math.cos(a) * rad + 1.5 * size))))
        radii = [r * (1 - k * 0.09) for k in range(7)]
        p.chain(pts, radii, mat, 18)


# ---------------------------------------------------------------- wild animals

def wolf() -> Mob:
    q = Quad(length=17, height=13, chest_r=7.2, hip_r=5.6, body_w=1.6, chest_drop=1.5, leg_r=2.0,
             thigh_r=3.6, foot_r=2.1, neck_len=7, neck_angle=50, neck_r=4.8, head_r=5.4, head_w=1.4,
             snout_len=5.5, snout_r=2.7, ear_len=5.5, ear_r=2.2, ear_spread=0.6,
             tail=(12, 3.0, -0.6), stride=4)

    def extras(p, s, j):
        # a ruff of thicker fur on the neck and shoulders
        p.ball(add(j["chest"], (0, 1.5, 2.6)), 6.0, "body", 1, belly="belly")

    m = mats(body=fur("mob_wolf_grey"), belly=Material("mob_cream", (2, 3, 4)))
    return Mob("mob.wolf", 64, m, posed(q, extras), {"white": {"mob_wolf_grey": "mob_wolf_white"}})


def boar() -> Mob:
    q = Quad(length=15, height=9.5, head_up_fb=6.0, squash=0.35, chest_r=8.4, hip_r=7.4, body_w=2.2, chest_drop=0.5, leg_r=1.9,
             thigh_r=3.8, foot_r=1.8, neck_len=3.5, neck_angle=5, neck_r=6.2, head_r=6.0, head_w=1.2,
             snout_len=6.5, snout_r=3.2, snout_drop=2.2, ear_len=3.2, ear_r=1.8, ear_spread=0.7,
             ear_back=0.6, tail=(5, 1.1, 0.4), stride=3, lift=2.0, eye="mob_eye_red.3",
             nose="mob_pink.2",
             mats={"body": "body", "belly": "belly", "leg": "body", "head": "body", "snout": "body",
                   "ear": "body", "tail": "body", "foot": "dark"})

    def extras(p, s, j):
        # bristly ridge along the spine and the tusks
        hip, sh = j["hip"], j["shoulder"]
        for t in (0.15, 0.4, 0.65, 0.9):
            c = add(lerp(hip, sh, t), (0, 0, 7.6 + 0.8 * t))
            p.ball(c, 2.6 + 0.6 * t, "ridge", 1)
        root, tip = j["snout_root"], j["snout_tip"]
        for side in (-1, 1):
            base = add(lerp(root, tip, 0.65), (side * 2.6, 0, -1.4))
            p.cap(base, add(base, (side * 1.4, 0.8, 3.0)), 1.0, 0.4, "bone", 17)
        p.ball(add(tip, (0, 0.6, 0.2)), 2.4, "nose", 6)

    m = mats(body=fur("mob_boar"), belly=fur("mob_boar", (1, 2, 3)), ridge=Material("mob_dark", (2, 3, 4)),
             nose=Material("mob_pink", (1, 2, 3)))
    return Mob("mob.boar", 64, m, posed(q, extras))


def deer() -> Mob:
    q = Quad(length=15, height=17, chest_r=6.0, hip_r=5.6, body_w=1.0, chest_drop=0.5, leg_r=1.3,
             thigh_r=3.2, foot_r=1.3, neck_len=10, neck_angle=68, neck_r=3.0, head_r=4.0, head_w=0.6,
             snout_len=5.0, snout_r=2.0, snout_drop=1.8, ear_len=4.0, ear_r=1.6, ear_spread=1.0,
             ear_back=-0.1, tail=(3, 1.6, 0.6), stride=4.2, lift=3.0, eye="mob_dark.0",
             mats={"body": "body", "belly": "belly", "leg": "body", "head": "body", "snout": "body",
                   "ear": "body", "tail": "belly", "foot": "dark"})

    def extras(p, s, j):
        head = j["head"]
        for side in (-1, 1):
            base = add(head, (side * 1.8, -0.6, 3.4))
            beam = [base, add(base, (side * 2.5, -1.0, 4.0)), add(base, (side * 4.5, -2.6, 7.5)),
                    add(base, (side * 5.0, -1.8, 11.0))]
            p.chain(beam, [0.9, 0.8, 0.7, 0.5], "antler", 18)
            for k, (fwd, up) in enumerate(((1.6, 2.6), (1.4, 2.4))):
                b0 = beam[k + 1]
                p.cap(b0, add(b0, (side * 0.6, fwd, up)), 0.6, 0.4, "antler", 18)
        # the white rump patch
        p.ball(add(j["rump"], (0, -4.6, 1.0)), 2.6, "belly", 9)

    m = mats(body=fur("mob_deer"), belly=Material("mob_cream", (2, 3, 4)), antler=Material("mob_horn", (2, 3, 4)))
    return Mob("mob.deer", 64, m, posed(q, extras))


def bear() -> Mob:
    q = Quad(length=18, height=14, head_up_fb=7.0, squash=0.3, chest_r=9.0, hip_r=8.4, body_w=2.6, leg_r=3.0,
             thigh_r=4.8, foot_r=3.2, neck_len=5, neck_angle=25, neck_r=6.4, head_r=6.6, head_w=1.6,
             snout_len=4.6, snout_r=3.0, snout_drop=1.4, ear_len=2.8, ear_r=2.2, ear_spread=0.8,
             ear_back=0.1, tail=(3, 2.0, 0.3), stride=4.5, lift=3.0, bob=1.2, gait_pairs=False,
             rear=(0.75, 0.55, -0.05, 0.0), eye="mob_dark.0",
             mats={"body": "body", "belly": "body", "leg": "body", "head": "body", "snout": "snout",
                   "ear": "body", "tail": "body", "foot": "body"})

    def extras(p, s, j):
        fb = s.facing in ("front", "back")
        p.ball(add(j["shoulder"], (0, -1.5, 5.0 if fb else 7.0)), 5.6 if fb else 6.6, "body", 1)   # shoulder hump
        p.ball(add(j["snout_tip"], (0, -0.6, 0.6)), 2.6, "snout", 6)                           # pale muzzle

    m = mats(body=fur("mob_bear"), snout=fur("mob_horn", (2, 3, 4)))
    return Mob("mob.bear", 96, m, posed(q, extras), {"white": {"mob_bear": "mob_wolf_white"}}, scale=1.5)


def wild_goat() -> Mob:
    q = Quad(length=14, height=11, chest_r=6.8, hip_r=6.0, body_w=1.8, chest_drop=0.5, leg_r=1.6,
             thigh_r=3.4, foot_r=1.6, neck_len=6, neck_angle=55, neck_r=4.0, head_r=4.4, head_w=0.8,
             snout_len=4.5, snout_r=2.2, snout_drop=2.2, ear_len=3.0, ear_r=1.3, ear_spread=1.0,
             ear_back=-0.3, tail=(3, 1.4, 0.7), stride=3.6, lift=2.6, rear=(0.4, 0.25, -0.15, 0.0),
             eye="mob_eye_gold.3", jaw=False,
             mats={"body": "body", "belly": "belly", "leg": "body", "head": "body", "snout": "body",
                   "ear": "body", "tail": "body", "foot": "dark"})

    def extras(p, s, j):
        ram_horns(p, j, r=1.9, size=0.95)
        tip = j["snout_tip"]
        p.cap(add(tip, (0, -2.0, -1.8)), add(tip, (0, -2.4, -4.6)), 1.3, 0.6, "belly", 7)   # beard

    m = mats(body=fur("mob_goat"), belly=fur("mob_goat", (2, 3, 4)), horn=fur("mob_horn"))
    return Mob("mob.wild_goat", 64, m, posed(q, extras))


def fox() -> Mob:
    q = Quad(length=8, height=4.6, chest_r=3.2, hip_r=2.8, body_w=0.6, leg_r=0.9, thigh_r=1.6,
             foot_r=1.0, neck_len=3, neck_angle=45, neck_r=2.2, head_r=2.8, head_w=0.6, snout_len=3.0,
             snout_r=1.3, snout_drop=0.6, ear_len=3.2, ear_r=1.3, ear_spread=0.65, ear_back=0.0,
             tail=(7, 2.0, -0.1), stride=2.0, lift=1.4, bob=0.4, eye="mob_dark.0", nose="mob_dark.0",
             mats={"body": "body", "belly": "belly", "leg": "legs", "head": "body", "snout": "belly",
                   "ear": "body", "tail": "body", "foot": "legs"})

    def extras(p, s, j):
        p.ball(add(j["rump"], (0, -9.0, -0.8)), 1.6, "belly", 9)   # white tail tip

    m = mats(body=Material("mob_fox", (2, 3, 4)), belly=Material("mob_cream", (3, 4, 5)),
             legs=Material("mob_dark", (2, 3, 4)))
    return Mob("mob.fox", 32, m, posed(q, extras), {"arctic": {"mob_fox": "mob_wolf_white", "mob_dark": "mob_goat"}},
               scale=0.85)


def hare() -> Mob:
    q = Quad(length=6, height=3.2, chest_r=3.0, hip_r=3.6, body_w=0.6, leg_r=0.9, thigh_r=2.2,
             foot_r=1.1, neck_len=2.2, neck_angle=60, neck_r=2.0, head_r=2.6, head_w=0.4, snout_len=1.4,
             snout_r=1.4, snout_drop=0.4, ear_len=5.0, ear_r=1.0, ear_spread=0.35, ear_back=0.35,
             tail=(1.5, 1.4, 0.8), stride=2.4, lift=2.4, bob=1.6, hop=True, eye="mob_dark.0",
             nose="mob_pink.2", jaw=False,
             mats={"body": "body", "belly": "belly", "leg": "body", "head": "body", "snout": "belly",
                   "ear": "body", "tail": "belly", "foot": "body"})
    m = mats(body=Material("mob_hare", (2, 3, 4)), belly=Material("mob_cream", (3, 4, 5)))
    return Mob("mob.hare", 32, m, posed(q))


def plague_rat() -> Mob:
    q = Quad(length=6, height=2.6, chest_r=2.6, hip_r=3.2, body_w=0.4, leg_r=0.8, thigh_r=1.4,
             foot_r=0.9, neck_len=1.6, neck_angle=15, neck_r=2.0, head_r=2.3, snout_len=2.6,
             snout_r=1.1, snout_drop=0.6, ear_len=1.4, ear_r=1.2, ear_spread=0.75, ear_back=0.2,
             tail=(7, 0.8, -0.3), stride=1.8, lift=1.2, bob=0.3, gait_pairs=False, eye="mob_eye_red.4",
             nose="mob_pink.3",
             mats={"body": "body", "belly": "belly", "leg": "pink", "head": "body", "snout": "body",
                   "ear": "pink", "tail": "pink", "foot": "pink"})

    def extras(p, s, j):
        # mangy patches on the back: the plague
        p.dot(add(j["hip"], (0.6, 1.0, 3.2)), "mob_mouth.2")
        p.dot(add(j["shoulder"], (-0.8, -1.2, 2.8)), "mob_mouth.2")

    m = mats(body=Material("mob_rat", (2, 3, 4)), belly=Material("mob_rat", (3, 4, 5)),
             pink=Material("mob_pink", (2, 3, 4)))
    return Mob("mob.plague_rat", 32, m, posed(q, extras), scale=1.15,
               drawn=drawn.drawn(drawn.rat, drawn.RAT, falls={"front": "left", "back": "right"}))


# ---------------------------------------------------------------- folklore beasts

def black_dog() -> Mob:
    q = Quad(length=17, height=13, chest_r=7.6, hip_r=6.2, body_w=1.8, chest_drop=1.5, leg_r=2.2,
             thigh_r=3.8, foot_r=2.3, neck_len=6.5, neck_angle=40, neck_r=5.2, head_r=5.8, head_w=1.6,
             snout_len=5.0, snout_r=3.0, snout_drop=1.2, ear_len=4.0, ear_r=2.2, ear_spread=0.75,
             ear_back=0.9, tail=(11, 2.6, -0.8), stride=4, eye="mob_eye_red.4", eye_size=2,
             eye_shut="mob_eye_red.1",
             mats={"body": "body", "belly": "body", "leg": "body", "head": "body", "snout": "body",
                   "ear": "body", "tail": "body", "foot": "body"})

    def extras(p, s, j):
        p.ball(add(j["chest"], (0, 1.0, 3.0)), 6.6, "body", 1)   # shaggy ruff
        mane(p, j, "body", r=2.4, back=0.8)

    m = mats(body=fur("mob_black", (1, 2, 3, 4)))
    return Mob("mob.black_dog", 64, m, posed(q, extras))


def horse_quad(**over) -> Quad:
    base = dict(length=24, height=21, chest_r=8.4, hip_r=8.0, body_w=1.8, chest_drop=0.5, leg_r=2.0,
                thigh_r=5.0, foot_r=2.4, neck_len=12, neck_angle=58, neck_r=4.4, head_r=4.6, head_w=0.6,
                snout_len=7.5, snout_r=2.8, snout_drop=3.4, ear_len=3.6, ear_r=1.4, ear_spread=0.5,
                ear_back=0.2, tail=(14, 2.6, -1.2), stride=5.5, lift=4.0, bob=1.0, gait_pairs=False,
                rear=(0.4, 0.3, -0.05, 0.0), jaw=False, eye="mob_dark.0",
                mats={"body": "body", "belly": "body", "leg": "body", "head": "body", "snout": "body",
                      "ear": "body", "tail": "hair", "foot": "hoof"})
    base.update(over)
    return Quad(**base)


def pooka() -> Mob:
    """The Irish púca in its favourite shape: a wild black horse with golden eyes."""
    q = horse_quad(eye="mob_eye_gold.4", eye_size=2, eye_shut="mob_eye_gold.1")

    def extras(p, s, j):
        mane(p, j, "hair", r=1.9, back=1.4, group=19)
        # a long wild forelock over the face
        p.cap(add(j["head"], (0, 0.5, 3.6)), add(j["head"], (0.6, 4.0, 1.0)), 1.6, 0.6, "hair", 19)

    m = mats(body=fur("mob_black"), hair=Material("mob_dark", (1, 2, 3)), hoof=Material("mob_dark", (2, 3, 4)))
    return Mob("mob.pooka", 96, m, posed(q, extras), scale=1.15)


def nuckelavee() -> Mob:
    """Orkney's skinless horror: a horse body of raw flesh with a man's torso
    growing from its back, long arms that reach the ground and one red eye."""
    q = horse_quad(length=22, height=19, chest_r=8.6, hip_r=8.0, neck_len=10, neck_angle=40,
                   head_r=5.4, snout_len=7.0, snout_r=3.2, tail=(9, 2.2, -1.4), eye="mob_eye_red.4",
                   eye_size=4, eye_shut="mob_eye_red.1", rear=(0.35, 0.25, -0.1, 0.0),
                   mats={"body": "body", "belly": "body", "leg": "body", "head": "body",
                         "snout": "body", "ear": "body", "tail": "body", "foot": "hoof"})

    def extras(p, s, j):
        sh = j["shoulder"]
        waist = add(sh, (0, -2.0, 8.0))
        neck = add(waist, (0, 1.0 + max(0.0, s.lunge) * 2, 13.0))
        p.cap(waist, neck, 6.0, 6.8, "body", 20)
        head = add(neck, (0, 2.0, 6.0))
        p.ball(head, 6.4, "body", 21)
        p.dot(add(head, (0, 6.2, 0.5)), "mob_dark.0", 2)         # a gaping mouth
        for side in (-1, 1):
            p.dot(add(head, (side * 2.4, 5.6, 2.2)), "mob_eye_red.3")
            shoulder = add(neck, (side * 7.0, 0, -2.0))
            reach = 0.5 + (1.2 * max(0.0, s.lunge) if s.anim == "attack" else 0.25 * math.sin(s.phase) * side)
            elbow = add(shoulder, rot_x((side * 3.0, 0, -12.0), reach))
            hand = add(elbow, rot_x((side * 1.0, 0, -13.0), reach + 0.3))
            g = 22 if side < 0 else 23
            p.cap(shoulder, elbow, 2.4, 2.0, "body", g)
            p.cap(elbow, hand, 2.0, 1.6, "body", g)
            p.ball(hand, 2.2, "body", g)
        # yellow veins on the raw flesh
        for k, t in enumerate((0.2, 0.5, 0.8)):
            c = lerp(j["hip"], j["shoulder"], t)
            p.dot(add(c, (-8.3, 0, 3.0 - k)), "mob_eye_gold.3", 2)
            p.dot(add(c, (8.3, 0, 2.0 + k)), "mob_eye_gold.3", 2)
            p.dot(add(c, (0, 0, 9.0)), "mob_eye_gold.3", 2)

    m = mats(body=fur("mob_flesh"), hoof=Material("mob_dark", (1, 2, 3)))
    return Mob("mob.nuckelavee", 96, m, posed(q, extras), scale=1.1)


# ---------------------------------------------------------------- mounts

def horse_mount() -> Mob:
    q = horse_quad()

    def extras(p, s, j):
        mane(p, j, "hair", r=1.9, back=1.4, group=19)
        saddle(p, dict(j, body_r=q.chest_r, side_r=q.chest_r + q.body_w))

    m = mats(body=fur("mob_horse_brown"), hair=Material("mob_dark", (1, 2, 3)),
             hoof=Material("mob_dark", (2, 3, 4)), cloth=Material("mob_cloth_red", (2, 3, 4)),
             leather=Material("mob_leather", (1, 2, 3)), metal=Material("mob_metal", (2, 3, 4)))
    return Mob("mount.horse", 96, m, posed(q, extras),
               {"black": {"mob_horse_brown": "mob_black"},
                "white": {"mob_horse_brown": "mob_horse_white", "mob_dark": "mob_cloth_grey"}}, scale=1.15)


def ram_mount() -> Mob:
    q = Quad(length=19, height=15, chest_r=9.6, hip_r=9.0, body_w=2.6, chest_drop=0.5, leg_r=2.4,
             thigh_r=4.6, foot_r=2.4, neck_len=7, neck_angle=50, neck_r=5.5, head_r=5.6, head_w=1.0,
             snout_len=5.0, snout_r=3.0, snout_drop=2.6, ear_len=3.2, ear_r=1.5, ear_spread=1.0,
             ear_back=-0.3, tail=(3, 2.0, 0.5), stride=4.5, lift=3.4, rear=(0.4, 0.25, -0.12, 0.0),
             jaw=False, eye="mob_eye_gold.3",
             mats={"body": "wool", "belly": "wool", "leg": "face", "head": "face", "snout": "face",
                   "ear": "face", "tail": "wool", "foot": "dark"})

    def extras(p, s, j):
        ram_horns(p, j, r=2.6, size=1.3)
        p.ball(add(j["head"], (0, -1.0, 3.6)), 3.4, "wool", 6)     # woolly crown
        saddle(p, dict(j, body_r=q.chest_r, side_r=q.chest_r + q.body_w), size=1.0)

    m = mats(wool=fur("mob_wool"), face=fur("mob_goat", (1, 2, 3)), horn=fur("mob_horn"),
             cloth=Material("mob_cloth_blue", (2, 3, 4)), leather=Material("mob_leather", (1, 2, 3)),
             metal=Material("mob_gold", (2, 3, 4)))
    return Mob("mount.ram", 96, m, posed(q, extras), scale=1.4)


def wolf_mount() -> Mob:
    q = Quad(length=24, height=18, chest_r=10.0, hip_r=8.0, body_w=2.4, chest_drop=2.0, leg_r=2.8,
             thigh_r=5.0, foot_r=2.9, neck_len=9, neck_angle=45, neck_r=6.6, head_r=7.4, head_w=2.0,
             snout_len=7.5, snout_r=3.6, ear_len=7.0, ear_r=2.8, ear_spread=0.6, tail=(16, 4.0, -0.5),
             stride=5.5, lift=3.6, eye="mob_eye_gold.4", eye_size=2)

    def extras(p, s, j):
        p.ball(add(j["chest"], (0, 2.0, 3.6)), 8.4, "body", 1, belly="belly")
        saddle(p, dict(j, body_r=q.chest_r, side_r=q.chest_r + q.body_w), size=1.1)
        # spiked collar
        c = lerp(j["neck_base"], j["head"], 0.3)
        p.cap(add(c, (-5.6, 0, 0)), add(c, (5.6, 0, 0)), 1.4, 1.4, "leather", 24)
        for x in (-4.5, 0.0, 4.5):
            p.cap(add(c, (x, 0.5, 1.0)), add(c, (x * 1.2, 1.0, 3.4)), 0.8, 0.3, "metal", 24)

    m = mats(body=fur("mob_wolf_grey"), belly=Material("mob_cream", (2, 3, 4)),
             cloth=Material("mob_cloth_red", (2, 3, 4)), leather=Material("mob_leather", (1, 2, 3)),
             metal=Material("mob_metal", (2, 3, 4)))
    return Mob("mount.wolf", 96, m, posed(q, extras), scale=1.12)


def beasts() -> list[Mob]:
    return [wolf(), boar(), deer(), bear(), wild_goat(), fox(), hare(), plague_rat(), black_dog(),
            pooka(), nuckelavee(), horse_mount(), ram_mount(), wolf_mount()]
