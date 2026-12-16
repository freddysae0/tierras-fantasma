"""Two-legged enemies of section 4: highwaymen, plague cultists, the draugr,
the wild kobold, the stone giant and the warlock's imp.

They share the humanoid skeleton (LPC proportions, about 2.5 heads tall) and
are dressed with the helpers below: hoods, robes, cloaks and weapons.
"""

from __future__ import annotations

import math

from gen_mobs import Mob
from gen_mobs_render import Material, add, lerp, mul, norm, rot_x, sub
from gen_mobs_rigs import Humanoid, humanoid, on_sphere, state, weapon_dir


def m(ramp: str, tones=(1, 2, 3, 4), highlight=None) -> Material:
    return Material(ramp, tones, highlight=highlight)


def posed(h: Humanoid, dress):
    def pose(anim, frame, facing):
        return humanoid(h, state(anim, frame, facing), dress)
    return pose


# ---------------------------------------------------------------- clothes and weapons

def hood(p, j, r, mat, point=0.0, group=8):
    """A hood: a ball a bit bigger than the head, pulled back so the face shows."""
    head = j["head"]
    c = add(head, (0, -r * 0.42, r * 0.16))
    p.ball(c, r * 1.1, mat, group)
    if point:
        p.cap(add(c, (0, -r * 0.3, r * 0.7)), add(c, (0, -r * 0.9 - point * 0.4, r * 0.9 + point)), r * 0.55, 0.6, mat, group)


def cloak(p, j, mat, length=0.75, width=1.0, group=9):
    """A cloak down the back, from the shoulders."""
    sl, sr = j["shoulderL"], j["shoulderR"]
    lo = max(2.0, sl[2] * (1 - length))
    sway = 0.0
    p.poly([add(sl, (-0.5, -1.6, 1.0)), add(sr, (0.5, -1.6, 1.0)),
            (sr[0] + 3.0 * width, sr[1] - 4.5, lo), (sl[0] - 3.0 * width, sl[1] - 4.5, lo)], mat, group)


def robe(p, j, mat, r_top, r_bottom, group=1, hem=1.5):
    """A long robe from the waist to the ankles (hides the legs)."""
    hip = j["hip"]
    step = (j["footL"][1] + j["footR"][1]) / 2
    p.cap(add(hip, (0, 0, 2.0)), (0, step * 0.6 + hip[1] * 0.4, hem + r_bottom * 0.3), r_top, r_bottom, mat, group)


def blade(p, j, length, mat="metal", r=1.7, hand="R", guard="metal", group=12):
    """A sword or long knife in a hand, with its crossguard."""
    h = j["hand" + hand]
    d = weapon_dir(j["pitch" + hand], j["spread" + hand])
    tip = add(h, mul(d, length))
    p.cap(add(h, mul(d, 1.5)), tip, r, r * 0.55, mat, group)
    side = norm((d[1], -d[0], 0.0)) if abs(d[2]) < 0.95 else (1.0, 0.0, 0.0)
    gc = add(h, mul(d, 1.2))
    p.cap(add(gc, mul(side, -2.6)), add(gc, mul(side, 2.6)), 1.0, 1.0, guard, group)
    return tip


def haft(p, j, length, head_fn, hand="R", mat="wood", r=1.2, group=12):
    """A handle (axe, club, pick, sickle) whose head is drawn by head_fn(p, tip, dir)."""
    h = j["hand" + hand]
    d = weapon_dir(j["pitch" + hand], j["spread" + hand])
    base = add(h, mul(d, -2.5))
    tip = add(h, mul(d, length))
    p.cap(base, tip, r, r, mat, group)
    head_fn(p, tip, d)


def axe_head(mat="metal", size=1.0):
    def fn(p, tip, d):
        up = norm(rot_x(d, -math.pi / 2))
        p.poly([add(tip, mul(d, 0.5)), add(add(tip, mul(up, 4.0 * size)), mul(d, 1.2)),
                add(add(tip, mul(up, 4.6 * size)), mul(d, -3.6 * size)), add(tip, mul(d, -2.5 * size))], mat, 12)
    return fn


def pick_head(mat="metal"):
    def fn(p, tip, d):
        up = norm(rot_x(d, -math.pi / 2))
        p.cap(add(tip, mul(up, -4.5)), add(tip, mul(up, 5.0)), 1.5, 0.6, mat, 12)
    return fn


def sickle_head(mat="metal"):
    def fn(p, tip, d):
        up = norm(rot_x(d, -math.pi / 2))
        pts = [tip, add(add(tip, mul(up, 3.0)), mul(d, 2.0)), add(add(tip, mul(up, 5.5)), mul(d, -0.5)),
               add(add(tip, mul(up, 5.0)), mul(d, -4.0))]
        p.chain(pts, [1.6, 1.5, 1.2, 0.6], mat, 12)
    return fn


def round_shield(p, j, r, wood="wood", rim="metal", hand="L", group=13):
    """A round shield on the forearm: a flat disc facing forward and out."""
    side = -1.0 if hand == "L" else 1.0
    h, e = j["hand" + hand], j["elbow" + hand]
    c = add(lerp(h, e, 0.4), (side * 2.2, 1.5, 1.0))
    normal = norm((side * 0.8, 1.0, 0.1))
    up = (0.0, 0.0, 1.0)
    across = norm((normal[1] * up[2] - normal[2] * up[1], normal[2] * up[0] - normal[0] * up[2],
                   normal[0] * up[1] - normal[1] * up[0]))
    pts = [add(c, add(mul(up, math.sin(a) * r), mul(across, math.cos(a) * r)))
           for a in (k / 10 * math.tau for k in range(10))]
    p.poly(pts, wood, group)
    p.ball(add(c, mul(normal, 0.8)), r * 0.3, rim, group)


# ---------------------------------------------------------------- humans

def highwayman() -> Mob:
    h = Humanoid(chest_r=7.0, shoulder_w=7.8, eye_size=4,
                 mats={"skin": "skin", "torso": "tunic", "arm": "sleeve", "hand": "glove",
                       "leg": "pants", "foot": "boot", "head": "skin"})

    def dress(p, s, j):
        hood(p, j, h.head_r, "cloak")
        cloak(p, j, "cloak", length=0.7)
        # a scarf over the mouth and a belt
        head = j["head"]
        p.cap(add(head, (-3.6, 4.6, -3.2)), add(head, (3.6, 4.6, -3.2)), 2.4, 2.4, "scarf", 10)
        p.cap(add(j["hip"], (-5.0, 0.4, 2.4)), add(j["hip"], (5.0, 0.4, 2.4)), 1.4, 1.4, "boot", 11)
        blade(p, j, 15)

    mats = {"skin": m("mob_skin", (2, 3, 4)), "tunic": m("mob_cloth_brown", (1, 2, 3)),
            "cloak": m("mob_cloth_green"), "pants": m("mob_cloth_grey", (1, 2, 3)),
            "boot": m("mob_leather", (1, 2, 3)), "glove": m("mob_leather", (2, 3, 4)),
            "sleeve": m("mob_cloth_brown", (2, 3, 4)), "scarf": m("mob_dark", (2, 3, 4)),
            "metal": m("mob_metal", (2, 3, 4), highlight=5)}
    return Mob("mob.highwayman", 64, mats, posed(h, dress),
               {"red": {"mob_cloth_green": "mob_cloth_red", "mob_cloth_brown": "mob_cloth_grey",
                        "mob_cloth_grey": "mob_cloth_brown"},
                "grey": {"mob_cloth_green": "mob_cloth_grey", "mob_cloth_grey": "mob_cloth_blue"}})


def cultist() -> Mob:
    """A plague cultist: pointed hood, long robe, bone mask and a sickle."""
    h = Humanoid(hunch=0.15, mats={"skin": "mask", "torso": "robe", "arm": "robe", "hand": "skin",
                                   "leg": "robe", "foot": "robe", "head": "mask"},
                 eye="mob_eye_red.3", eye_size=4)

    def dress(p, s, j):
        robe(p, j, "robe", 5.4, 8.6)
        hood(p, j, h.head_r, "robe", point=5.0)
        p.cap(add(j["hip"], (-5.6, 0.4, 2.6)), add(j["hip"], (5.6, 0.4, 2.6)), 1.3, 1.3, "rope", 11)
        haft(p, j, 8, sickle_head())

    mats = {"mask": m("mob_bone", (2, 3, 4)), "robe": m("mob_robe_black"), "skin": m("mob_corpse", (2, 3, 4)),
            "rope": m("mob_horn", (2, 3, 4)), "wood": m("mob_wood", (1, 2, 3)), "metal": m("mob_metal", (2, 3, 4), highlight=5)}
    return Mob("mob.cultist", 64, mats, posed(h, dress), {"bile": {"mob_robe_black": "mob_robe_bile"}})


# ---------------------------------------------------------------- the north and the mines

def draugr() -> Mob:
    """A Norse walking dead: blue-grey corpse in rusted mail, helmet, axe and shield."""
    h = Humanoid(hunch=0.12, chest_r=7.0, shoulder_w=7.5,
                 mats={"skin": "skin", "torso": "mail", "arm": "skin", "hand": "skin",
                       "leg": "rag", "foot": "rag", "head": "skin"}, eye="mob_wisp_blue.5", eye_shut="mob_corpse.1")

    def dress(p, s, j):
        head = j["head"]
        p.cap(add(head, (0, -0.6, 1.6)), add(head, (0, -0.6, 2.6)), h.head_r * 1.02, h.head_r * 0.9, "metal", 8,
              top_only=0.15)
        p.cap(add(head, (0, h.head_r * 0.9, 1.0)), add(head, (0, h.head_r * 1.05, -3.0)), 0.8, 0.8, "metal", 8)
        p.cap(add(head, (0, 6.0, -5.0)), add(head, (0, 5.0, -10.0)), 2.6, 0.8, "beard", 10)   # ragged beard
        p.cap(add(j["hip"], (0, 0, 1.0)), add(j["hip"], (0, 0, -3.0)), 5.8, 5.2, "mail", 1)  # mail skirt
        round_shield(p, j, 6.0)
        haft(p, j, 9, axe_head(size=1.4))

    mats = {"skin": m("mob_corpse", (1, 2, 3, 4)), "mail": m("mob_metal", (1, 2, 3)), "rag": m("mob_cloth_grey", (1, 2, 3)),
            "metal": m("mob_metal", (2, 3, 4), highlight=5), "beard": m("mob_bone", (1, 2, 3)), "wood": m("mob_wood", (1, 2, 3, 4))}
    return Mob("mob.draugr", 64, mats, posed(h, dress))


def kobold() -> Mob:
    """A wild kobold of the mines: small, big ears and nose, pointed cap, a pick."""
    h = Humanoid(hip_z=11, torso=10, head_r=7.2, chest_r=5.2, waist_r=4.8, shoulder_w=5.4, hip_w=2.6,
                 arm_r=1.8, arm_len=10, hand_r=1.9, leg_r=2.2, foot_r=2.4, hunch=0.15,
                 mats={"skin": "skin", "torso": "tunic", "arm": "skin", "hand": "skin",
                       "leg": "tunic", "foot": "boot", "head": "skin"}, eye="mob_eye_gold.4")

    def dress(p, s, j):
        head = j["head"]
        for side in (-1, 1):
            base = add(head, (side * 6.0, 0, 0.5))
            p.cap(base, add(base, (side * 5.0, -1.5, 2.0)), 2.0, 0.5, "skin", 8)
        p.cap(add(head, (0, 6.5, -1.0)), add(head, (0, 9.0, -2.4)), 1.8, 1.2, "skin", 7)       # long nose
        p.cap(add(head, (0, -1.0, 4.0)), add(head, (0, -5.0, 12.0)), 6.0, 0.8, "cap", 9, top_only=-0.2)
        haft(p, j, 9, pick_head())

    mats = {"skin": m("mob_kobold", (1, 2, 3, 4)), "tunic": m("mob_cloth_brown", (1, 2, 3)),
            "boot": m("mob_dark", (1, 2, 3)), "cap": m("mob_cloth_red"), "wood": m("mob_wood", (1, 2, 3)),
            "metal": m("mob_metal", (2, 3, 4), highlight=5)}
    return Mob("mob.kobold", 64, mats, posed(h, dress))


# ---------------------------------------------------------------- big and small

def giant() -> Mob:
    """A world boss: a stone giant, rough blocks of rock with moss on its back."""
    h = Humanoid(hip_z=17, torso=15, head_r=6.5, chest_r=9.5, waist_r=7.0, shoulder_w=10.5, hip_w=4.0,
                 arm_r=3.6, arm_len=17, hand_r=4.2, leg_r=4.2, foot_r=4.0, hunch=0.25, two_handed=True, crumble=True,
                 stride=0.35, mats={"skin": "stone", "torso": "stone", "arm": "stone", "hand": "stone",
                                    "leg": "stone", "foot": "stone", "head": "stone"},
                 eye="mob_lava.5", eye_shut="mob_stone.1")

    def dress(p, s, j):
        for side in (-1, 1):
            p.ball(add(j["shoulder" + ("R" if side > 0 else "L")], (side * 0.5, -0.5, 2.5)), 5.2, "moss", 4 + (side > 0))
        p.ball(add(j["neck"], (0, -3.5, 0.5)), 6.0, "moss", 1)
        # the body is a pile of boulders: chest slabs, a heavy brow, rocky knees
        for dx, dz, r in ((-4.0, 2.0, 5.2), (4.0, 1.0, 5.0), (0.0, -4.5, 5.6)):
            p.ball(add(j["chest"], (dx, 3.2, dz)), r, "stone", 1)
        p.cap(add(j["head"], (-4.0, 4.5, 2.5)), add(j["head"], (4.0, 4.5, 2.5)), 2.4, 2.4, "stone", 7)
        for foot in ("footL", "footR"):
            knee = lerp(j["hip"], j[foot], 0.5)
            p.ball(add(knee, (0, 1.8, 0)), 4.6, "stone", 2 if foot == "footL" else 3)
        p.dot(add(j["chest"], (-2.0, 8.6, 2.0)), "mob_lava.4", 2)
        p.dot(add(j["chest"], (2.6, 8.4, -1.5)), "mob_lava.3")

    mats = {"stone": m("mob_stone", (1, 2, 3, 4), highlight=5), "moss": m("mob_moss", (1, 2, 3, 4), highlight=5)}
    return Mob("mob.giant", 160, mats, posed(h, dress), scale=2.45)


def warlock_imp() -> Mob:
    """The warlock's summoned helper: a little red devil with horns, wings and a tail."""
    h = Humanoid(hip_z=8, torso=7, head_r=5.6, chest_r=3.8, waist_r=3.2, shoulder_w=3.8, hip_w=1.8,
                 arm_r=1.3, arm_len=7, hand_r=1.4, leg_r=1.5, foot_r=1.5, hunch=0.1,
                 mats={"skin": "skin", "torso": "skin", "arm": "skin", "hand": "skin",
                       "leg": "skin", "foot": "dark", "head": "skin"}, eye="mob_eye_gold.4")

    def dress(p, s, j):
        head = j["head"]
        for side in (-1, 1):
            base = add(head, (side * 3.2, 0.5, 3.6))
            p.cap(base, add(base, (side * 1.6, -0.6, 3.4)), 1.2, 0.3, "horn", 8)
            sh = j["shoulder" + ("R" if side > 0 else "L")]
            flap = math.sin(s.phase * 2) * 0.5 if s.anim == "walk" else 0.3
            w0 = add(sh, (side * -1.5, -2.0, 1.0))
            p.poly([w0, add(w0, (side * 6.0, -1.5, 3.0 + flap * 3)), add(w0, (side * 5.0, -2.0, -1.5 + flap)),
                    add(w0, (side * 2.0, -1.0, -3.0))], "wing", 9)
        tail = [add(j["hip"], (0, -2.5, 0.5)), add(j["hip"], (1.5, -5.0, -1.5)), add(j["hip"], (2.5, -7.0, 1.0))]
        p.chain(tail, [0.9, 0.7, 0.5], "skin", 10)
        p.ball(add(tail[-1], (0.4, -0.4, 0.8)), 1.0, "dark", 10)

    mats = {"skin": m("mob_imp", (1, 2, 3, 4)), "dark": m("mob_dark", (1, 2, 3)), "horn": m("mob_bone", (2, 3, 4)),
            "wing": m("mob_membrane", (1, 2, 3))}
    return Mob("pet.warlock_imp", 32, mats, posed(h, dress), scale=0.9)


def folk() -> list[Mob]:
    return [highwayman(), cultist(), draugr(), kobold(), giant(), warlock_imp()]
