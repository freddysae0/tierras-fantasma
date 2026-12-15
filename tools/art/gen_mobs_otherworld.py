"""Creatures of the Otherworld and the deep (section 4): the wraith from the
Breaches, the marsh and Otherworld lights, the Breach horror and Hafgufa,
the sea monster of the sagas.
"""

from __future__ import annotations

import math

from gen_mobs import Mob
from gen_mobs_drawn import ember
from gen_mobs_render import Material, Puppet, add, lerp, mul
from gen_mobs_rigs import Ghost, Wisp, cover_with_shadow, ease, ghost, recoil, rest, state, wisp


def m(ramp: str, tones=(1, 2, 3, 4), flat=False, highlight=None) -> Material:
    return Material(ramp, tones, flat=flat, highlight=highlight)


def wraith() -> Mob:
    """A spectre out of a Breach: a ragged hooded shroud, no legs, cold eyes."""
    g = Ghost(hover=10, body_h=19, top_r=7.0, bottom_r=3.4, head_r=6.8, arm_len=12, arm_r=1.6, rags=5,
              mats={"robe": "robe", "hood": "robe", "inner": "void", "arm": "robe", "hand": "skin"},
              eye="mob_wisp_blue.5")

    def pose(anim, frame, facing):
        return ghost(g, state(anim, frame, facing))

    # pale, glowing shroud; the hollow of the hood is almost black
    mats = {"robe": m("mob_ghost", (2, 3, 4, 5)), "void": m("mob_shroud", (0, 1, 1)), "skin": m("mob_bone", (3, 4, 5))}
    return Mob("mob.wraith", 64, mats, pose)


def light(mob_id: str, core: str, glow: str, **size) -> Mob:
    w = Wisp(mats={"core": "core", "glow": "glow"}, spark=f"{core}.5", **size)

    def pose(anim, frame, facing):
        return wisp(w, state(anim, frame, facing))

    # a light has no black outline: its rim is the darkest tone of its own glow
    mats = {"core": Material(core, (4, 5), outline=3), "glow": Material(glow, (2, 3, 4), outline=1)}
    return Mob(mob_id, 32, mats, pose, drawn=ember(core))


def bog_wisp() -> Mob:
    """A marsh light: a sickly green flame that drifts over the bog."""
    return light("mob.bog_wisp", "mob_wisp_green", "mob_wisp_green", hover=9, core_r=2.0, glow_r=4.0, flame=5.0)


def will_o_wisp() -> Mob:
    """A light of the Otherworld: cold blue, brighter, with sparks around it."""
    return light("mob.will_o_wisp", "mob_wisp_blue", "mob_wisp_blue", hover=10, core_r=2.4, glow_r=4.6, flame=6.0,
                 sparks=4)


# ---------------------------------------------------------------- bosses

def horror_pose(anim, frame, facing):
    """A floating mass of the Otherworld: one huge eye, a toothed maw, a crown
    of spines and tentacles that hang and reach."""
    s = state(anim, frame, facing)
    p = Puppet()
    t = s.death
    bob = math.sin(s.phase) * 2.0 if anim == "walk" else 0.0
    sink = ease(t) * 16 if t else 0.0
    k = 1 - 0.35 * ease(t) if t else 1.0
    y = s.lunge * 5.0
    c = (0.0, y, 30.0 + bob - sink)
    p.ball(c, 17 * k, "body", 1, belly="dark")
    p.ball(add(c, (0, -6, 9 * k)), 11 * k, "body", 1)
    # crown of spines
    for i in range(7):
        a = (i / 6 - 0.5) * 2.6
        base = add(c, (math.sin(a) * 12 * k, -4 - math.cos(a) * 3, 13 * k))
        p.cap(base, add(base, (math.sin(a) * 6 * k, -3.0, 9 * k - abs(a) * 2)), 2.2 * k, 0.5, "spine", 2)
    # the eye
    eye_c = add(c, (0, 14.5 * k, 3 * k))
    p.ball(eye_c, 6.5 * k, "eye_white", 3)
    shut = t >= 0.6 or s.recoil >= 0.9
    if not shut:
        p.ball(add(eye_c, (0, 4.6 * k, 0.5)), 3.4 * k, "iris", 4)
        p.dot(add(eye_c, (0, 8.2 * k, 0.8)), "mob_dark.0", 4, lift=3)
    else:
        p.cap(add(eye_c, (-5.5 * k, 3.5, 0)), add(eye_c, (5.5 * k, 3.5, 0)), 1.6, 1.6, "dark", 4)
    # the maw, wider when it attacks
    maw = add(c, (0, 13 * k, -8 * k))
    open_ = 2.5 + 4.0 * s.open
    p.ball(maw, open_ * k + 1.5, "maw", 5)
    for i in range(5):
        x = (i - 2) * 2.6 * k
        p.cap(add(maw, (x, 2.0, open_ * 0.7)), add(maw, (x, 2.6, open_ * 0.2)), 0.9, 0.3, "spine", 6)
        p.cap(add(maw, (x, 2.0, -open_ * 0.7)), add(maw, (x, 2.6, -open_ * 0.2)), 0.9, 0.3, "spine", 6)
    # tentacles
    for i in range(6):
        a = i / 6 * math.tau + 0.4
        root = add(c, (math.cos(a) * 11 * k, math.sin(a) * 8 * k, -10 * k))
        wave = math.sin(s.phase + i) * 3.0 if anim == "walk" else 0.0
        reach = (8.0 * max(0.0, s.lunge) if (anim == "attack" and math.sin(a) > 0) else 0.0)
        pts = [root]
        for j in range(1, 5):
            pts.append(add(root, (math.cos(a) * j * 2.2 + wave * j / 4, math.sin(a) * j * 2.0 + reach * j / 4,
                                  -j * 5.5 * k + (reach * j / 5 if reach else 0))))
        p.chain(pts, [3.4 * k, 2.8 * k, 2.1 * k, 1.4 * k, 0.6], "body", 10 + i, belly="dark")
    p.shadow = (0.0, y, 20 * k, 16 * k)
    recoil(p, s, c[2], amount=0.15, back=3)
    if t:           # it deflates, and the tentacles spread on the ground
        e = ease(t)
        p.transform(lambda q: (q[0] * (1 + 0.5 * e), y + (q[1] - y) * (1 + 0.5 * e), q[2] * (1 - 0.85 * e)))
        rest(p, t)
        cover_with_shadow(p, t)
    p.squash = 1.0
    return p


def veil_horror() -> Mob:
    mats = {"body": m("mob_horror_veil", (1, 2, 3, 4)), "dark": m("mob_horror_veil", (1, 2, 3)),
            "spine": m("mob_bone", (2, 3, 4)), "eye_white": m("mob_bone", (3, 4, 5)), "iris": m("mob_glow_veil", (2, 3, 4)),
            "maw": m("mob_mouth", (1, 1, 2))}
    return Mob("mob.veil_horror", 128, mats, horror_pose,
               {"sea": {"mob_horror_veil": "mob_horror_sea", "mob_glow_veil": "mob_glow_sea"},
                "blood": {"mob_horror_veil": "mob_horror_blood", "mob_glow_veil": "mob_glow_blood"}}, scale=1.2)


def kraken_pose(anim, frame, facing):
    """Hafgufa rising from the sea: only the head and the tentacles show
    above the water; a foam line marks where they break the surface."""
    s = state(anim, frame, facing)
    p = Puppet()
    t = s.death
    sway = math.sin(s.phase) if anim == "walk" else 0.0
    sink = ease(t) * 26 if t else 0.0
    y = s.lunge * 4.0
    head = (0.0, y, 12.0 + sway * 1.2 - sink)
    p.ball(head, 15, "body", 1, belly="under")
    p.cap(head, add(head, (0, -8, 16)), 14, 8, "body", 1)          # the long mantle, leaning back
    for side in (-1, 1):
        e = add(head, (side * 7.5, 11.5, 3.0))
        p.ball(e, 3.2, "eye_white", 3)
        if t < 0.6 and s.recoil < 0.9:
            p.dot(add(e, (side * 0.3, 3.0, 0.2)), "mob_dark.0", 4, lift=3)
    # tentacles out of the water around the head: they rise, arch and curl
    for i in range(6):
        a = (i / 5 - 0.5) * 3.2
        root = (math.sin(a) * 22, y + math.cos(a) * 10 - 4, -3.0)
        out = (math.sin(a), math.cos(a) * 0.4)
        h = 30 + 6 * math.sin(s.phase + i * 1.3) if anim == "walk" else 32
        slam = (1.0, 1.4, -0.7, 0.2)[frame] if (anim == "attack" and i in (2, 3)) else 0.0
        pts = []
        for j in range(8):
            f = j / 7
            rise = h * math.sin(f * math.pi * 0.8) * (1 - 0.3 * slam) - sink * 1.2
            reach = 9 * f + 6 * f * f
            pts.append(add(root, (out[0] * reach + sway * 3 * f, out[1] * reach + slam * 22 * f * f + 2 * f, rise)))
        radii = [4.6 - 0.6 * j for j in range(8)]
        p.chain(pts, [max(0.6, r) for r in radii], "body", 10 + i, belly="under")
        for j in (2, 4):
            p.dot(add(pts[j], (0, 0, -radii[j] * 0.6)), "mob_pink.4", 2)
    p.shadow = (0.0, 0.0, 0.0, 0.0)
    p.clip_below = 0.0
    p.foam = "mob_foam.5"
    recoil(p, s, head[2], amount=0.12, back=3)
    p.squash = 1.0
    return p


def kraken() -> Mob:
    mats = {"body": m("mob_kraken", (1, 2, 3, 4), highlight=5), "under": m("mob_pink", (1, 2, 3)), "eye_white": m("mob_eye_gold", (2, 3, 4))}
    return Mob("mob.kraken", 160, mats, kraken_pose, scale=1.7, ground=118)


def otherworld() -> list[Mob]:
    return [wraith(), bog_wisp(), will_o_wisp(), veil_horror(), kraken()]
