"""Winged, crawling and many-legged creatures of section 4: crow, bat, wyvern,
basilisk, viper, lindworm, selkie, giant spider and beach crab.
"""

from __future__ import annotations

import math

import gen_mobs_drawn as drawn
from gen_mobs import Mob
from gen_mobs_render import Material, Puppet, add, lerp, mul, norm, rot_x, rot_z
from gen_mobs_rigs import (Bird, Serpent, State, bird, ease, fall_over, recoil, serpent, state)


def m(ramp: str, tones=(1, 2, 3, 4), highlight=None) -> Material:
    return Material(ramp, tones, highlight=highlight)


def posed(rig, params, extras=None):
    def pose(anim, frame, facing):
        return rig(params, state(anim, frame, facing), extras)
    return pose


# ---------------------------------------------------------------- birds and bats

def crow() -> Mob:
    b = Bird(body_len=6, body_r=2.7, head_r=2.4, beak_len=3.6, beak_r=1.2, wing_span=15.5, wing_chord=8.0,
             tail_len=4.0, tail_w=2.0, hover=9, flap=0.6, dihedral=0.12, leg_len=2.4, eye="mob_dark.0", eye_shut="mob_crow.2",
             mats={"body": "body", "wing": "wing", "beak": "beak", "leg": "beak", "head": "body", "tail": "wing"})
    mats = {"body": m("mob_crow", (1, 2, 3, 4)), "wing": m("mob_crow", (1, 2, 3)), "beak": m("mob_horn", (3, 4, 5)),
            "mouth": m("mob_mouth", (1, 2, 3))}
    return Mob("mob.crow", 32, mats, posed(bird, b), ground=29, drawn=drawn.drawn(drawn.crow, drawn.CROW))


def bat() -> Mob:
    b = Bird(body_len=4.5, body_r=2.6, head_r=2.4, beak_len=0.8, beak_r=0.9, wing_span=17, wing_chord=8.5,
             tail_len=1.5, tail_w=1.5, hover=10, flap=0.65, dihedral=0.12, leg_len=1.5, eye="mob_eye_red.4", membrane=True, ears=2.6,
             mats={"body": "body", "wing": "wing", "beak": "body", "leg": "body", "head": "body", "tail": "wing"})
    mats = {"body": m("mob_bat", (1, 2, 3, 4)), "wing": m("mob_membrane", (1, 2, 3)), "mouth": m("mob_mouth", (1, 2, 3))}
    return Mob("mob.bat", 32, mats, posed(bird, b), ground=29, scale=0.9)


def wyvern() -> Mob:
    """The wyvern of the bestiaries: two legs, bat wings, a long neck and a barbed tail."""
    b = Bird(body_len=14, body_r=6.5, head_r=4.6, beak_len=6.0, beak_r=2.6, wing_span=46, wing_chord=15,
             hover=20, flap=0.85, leg_len=7, eye="mob_eye_gold.4", membrane=True, neck=9, tail_chain=(22, 4.0),
             mats={"body": "body", "belly": "belly", "wing": "wing", "beak": "body", "leg": "body",
                   "head": "body", "tail": "wing"})

    def extras(p, s, j):
        head = j["head"]
        for side in (-1, 1):
            base = add(head, (side * 2.2, -1.5, 3.0))
            p.cap(base, add(base, (side * 1.2, -5.0, 3.0)), 1.3, 0.4, "horn", 8)
        # hind legs with talons, tucked when flying
        for side in (-1, 1):
            hip = add(lerp(j["tail"], j["front"], 0.35), (side * 3.5, 0, -3.5))
            knee = add(hip, (side * 0.8, 3.0, -3.5))
            foot = add(knee, (0, -1.5, -3.0))
            g = 12 + (side > 0)
            p.cap(hip, knee, 3.0, 1.8, "body", g)
            p.cap(knee, foot, 1.8, 1.4, "body", g)
            p.cap(foot, add(foot, (0, 2.4, -0.4)), 1.2, 0.5, "horn", g)

    b.leg_len = 0
    mats = {"body": m("mob_scale_red", (1, 2, 3, 4)), "belly": m("mob_bone", (2, 3, 4)),
            "wing": m("mob_membrane", (1, 2, 3, 4)), "horn": m("mob_bone", (2, 3, 4)), "mouth": m("mob_mouth", (1, 2, 3))}
    return Mob("mob.wyvern", 128, mats, posed(bird, b, extras), scale=1.3)


def basilisk() -> Mob:
    """The basilisk of the bestiaries: a crowned cockerel's head and legs on a
    serpent's body, with small wings."""
    b = Bird(body_len=9, body_r=5.0, head_r=4.0, beak_len=3.2, beak_r=1.5, wing_span=15, wing_chord=6,
             leg_len=8, flap=0.3, walker=True, neck=5, tail_chain=(18, 3.4), eye="mob_eye_red.4",
             eye_shut="mob_dark.1",
             mats={"body": "body", "belly": "belly", "wing": "wing", "beak": "beak", "leg": "beak",
                   "head": "head", "tail": "scale"})

    def extras(p, s, j):
        head = j["head"]
        # red comb shaped like a crown, and wattles
        for k, dy in enumerate((-1.5, 0.5, 2.5)):
            p.cap(add(head, (0, dy, 3.0)), add(head, (0, dy - 0.4, 6.0 - abs(k - 1))), 1.3, 0.8, "comb", 8)
        p.ball(add(head, (0, 3.0, -3.2)), 1.5, "comb", 7)

    mats = {"body": m("mob_snake", (1, 2, 3, 4)), "belly": m("mob_cream", (2, 3, 4)),
            "head": m("mob_feather_gold", (1, 2, 3, 4)), "wing": m("mob_feather_gold", (1, 2, 3)),
            "beak": m("mob_eye_gold", (1, 2, 3)), "scale": m("mob_snake", (1, 2, 3)), "comb": m("mob_comb", (1, 2, 3)),
            "mouth": m("mob_mouth", (1, 2, 3))}
    return Mob("mob.basilisk", 64, mats, posed(bird, b, extras), scale=0.9)


# ---------------------------------------------------------------- crawling

def snake() -> Mob:
    sp = Serpent(segments=7, seg_len=2.1, radius=2.0, taper=0.35, head_r=2.4, head_len=2.8, wave=2.0,
                 waves=1.0, rear=3.5, pattern="mob_dark.1", eye="mob_eye_gold.4",
                 mats={"body": "body", "belly": "belly", "head": "body"})
    mats = {"body": m("mob_snake", (2, 3, 4)), "belly": m("mob_cream", (2, 3, 4)), "mouth": m("mob_mouth", (1, 2, 3))}
    return Mob("mob.snake", 32, mats, posed(serpent, sp), scale=1.3, drawn=drawn.drawn(drawn.snake, drawn.SNAKE))


def lindworm() -> Mob:
    """The Nordic lindworm: a huge serpent with two clawed forelegs and a horned head."""
    sp = Serpent(segments=11, seg_len=5.6, radius=6.5, taper=0.3, head_r=6.4, head_len=9.0, wave=9.0,
                 waves=1.3, rear=12.0, neck_up=5.0, pattern=None, eye="mob_eye_gold.4",
                 mats={"body": "body", "belly": "belly", "head": "body"})

    def extras(p, s, j):
        spine, head, d = j["spine"], j["head"], j["dir"]
        side_v = norm((d[1], -d[0], 0.0))
        for side in (-1, 1):
            base = add(head, add(mul(side_v, 3.5), (0, 0, 4.0)))
            p.cap(base, add(base, add(mul(d, -6.0), add(mul(side_v, 2.0 * side), (0, 0, 3.0)))), 1.8, 0.5, "horn", 8)
        # spines along the back
        for i in range(1, 9):
            (a, r) = spine[i]
            p.cap(add(a, (0, 0, r * 0.8)), add(a, (0, -1.5, r + 2.5)), 1.2, 0.3, "horn", 9)
        # two forelegs under the second segment
        (sh, r), (nx, _) = spine[2], spine[3]
        step = math.sin(s.phase) if s.anim == "walk" else 0.0
        for side in (-1, 1):
            g = 12 + (side > 0)
            shoulder = add(sh, (side * r * 0.8, 0, 0))
            st = step * side
            foot = (shoulder[0] + side * 4.0, shoulder[1] + 2.0 + st * 3.0, max(1.0, 1.0 + st * 1.5))
            elbow = add(lerp(shoulder, foot, 0.5), (side * 2.5, -1.0, 2.0))
            p.cap(shoulder, elbow, 3.0, 2.2, "body", g)
            p.cap(elbow, foot, 2.2, 1.8, "body", g)
            for k in (-1, 0, 1):
                p.cap(foot, add(foot, (k * 1.2, 2.4, -0.6)), 0.8, 0.4, "horn", g)

    mats = {"body": m("mob_scale_green", (1, 2, 3, 4), highlight=5), "belly": m("mob_bone", (2, 3, 4)),
            "horn": m("mob_bone", (2, 3, 4)), "mouth": m("mob_mouth", (1, 2, 3))}
    return Mob("mob.lindworm", 128, mats, posed(serpent, sp, extras), scale=1.1)


def selkie() -> Mob:
    """A selkie in seal shape, humping along the shore; dark eyes, whiskers."""
    sp = Serpent(segments=4, seg_len=4.2, radius=6.0, taper=0.4, head_r=3.8, head_len=4.0, wave=1.8,
                 waves=0.5, rear=5.0, neck_up=6.0, vertical=True, tongue=None, eye="mob_dark.0", eye_shut="mob_seal.1",
                 mats={"body": "body", "belly": "belly", "head": "body"})

    def extras(p, s, j):
        spine, d = j["spine"], j["dir"]
        side_v = norm((d[1], -d[0], 0.0))
        (c, r) = spine[1]
        paddle = math.sin(s.phase) * 0.6 if s.anim == "walk" else 0.0
        for side in (-1, 1):
            base = add(c, add(mul(side_v, side * r * 0.85), (0, 0, -r * 0.3)))
            tip = add(base, add(mul(side_v, side * 4.0), add(mul(d, -1.5 + paddle * 3), (0, 0, -2.0))))
            p.cap(base, tip, 2.0, 1.3, "flipper", 12 + (side > 0))
        (t, rt) = spine[-1]
        for side in (-1, 1):
            p.cap(t, add(t, add(mul(side_v, side * 3.0), add(mul(d, -4.0), (0, 0, -0.5)))), 1.8, 1.0, "flipper", 14)
        snout = j["snout"]
        p.ball(snout, 2.2, "belly", 7)          # pale muzzle
        p.dot(add(snout, add(mul(d, 2.0), (0, 0, 0.6))), "mob_dark.0", 2)
        # spots on the coat
        for i, (pt, rr) in enumerate(spine[1:-1]):
            p.dot(add(pt, (1.2 * (i % 2 * 2 - 1), 0, rr * 0.95)), "mob_seal.1", 2)

    mats = {"body": m("mob_seal", (1, 2, 3, 4)), "belly": m("mob_cream", (2, 3, 4)), "flipper": m("mob_seal", (1, 2, 3)),
            "mouth": m("mob_mouth", (1, 2, 3))}
    return Mob("mob.selkie", 64, mats, posed(serpent, sp, extras))


# ---------------------------------------------------------------- many legs

def legs_walk(p, s, roots, body_z, reach, lift, stride, r0, r1, mat, curl=0.0, group0=20):
    """Legs that walk in two alternating sets (spiders, crabs). Each root is
    (attach point, outward direction x, forward bias y)."""
    for i, (root, ox, oy) in enumerate(roots):
        ph = s.phase + (math.pi if i % 2 else 0.0)
        step = math.sin(ph) * stride if s.anim == "walk" else 0.0
        up = max(0.0, math.cos(ph)) * lift if s.anim == "walk" else 0.0
        foot = (root[0] + ox * reach * (1 - curl), root[1] + oy * reach * 0.7 + step, up + 0.6)
        knee = (root[0] + ox * reach * 0.55 * (1 - curl * 0.5), root[1] + oy * reach * 0.4 + step * 0.5,
                body_z + reach * 0.45 * (1 - curl))
        if curl:
            # bent under the body: they stick up once it is on its back
            foot = lerp(foot, add(root, (ox * body_z * 0.4, oy * body_z * 0.5, -body_z * 1.5)), curl)
            knee = lerp(knee, add(root, (ox * body_z * 1.1, oy * body_z * 0.8, -body_z * 0.8)), curl)
        g = group0 + i
        p.cap(root, knee, r0, r1, mat, g)
        p.cap(knee, foot, r1, r1 * 0.6, mat, g)


def spider_pose(anim, frame, facing):
    s = state(anim, frame, facing)
    p = Puppet()
    t = s.death
    y = s.lunge * 3.0
    z = 6.5 + (math.sin(s.phase * 2) * 0.5 if anim == "walk" else 0.0)
    ceph = (0.0, y + 3.0, z)
    abdomen = (0.0, y - 6.5, z + 2.5)
    p.ball(abdomen, 8.0, "body", 1, belly="belly")
    p.ball(ceph, 5.0, "body", 2)
    # hourglass mark on the abdomen
    for dz, dy in ((7.6, 0.0), (7.0, -2.2)):
        p.dot(add(abdomen, (0, dy, dz)), "mob_eye_red.3", 2)
    roots, curl = [], (ease(t) if t else 0.0)
    for side in (-1, 1):
        for k, oy in enumerate((1.1, 0.4, -0.3, -0.9)):
            roots.append((add(ceph, (side * 3.5, 1.5 - k * 1.3, 0.5)), side, oy))
    if anim == "attack" and frame in (1, 2):
        roots[0] = (roots[0][0], roots[0][1], 2.2)
        roots[4] = (roots[4][0], roots[4][1], 2.2)
    legs_walk(p, s, roots, z, 13.0, 2.5, 3.0, 1.6, 1.3, "leg", curl)
    head = add(ceph, (0, 4.0, 0.5))
    p.ball(head, 3.2, "body", 3)
    open_ = s.open
    for side in (-1, 1):
        p.cap(add(head, (side * 1.4, 2.0, -0.8)), add(head, (side * (1.0 + open_), 4.2, -3.0 - open_)), 1.2, 0.5, "fang", 4)
        for ex, ez in ((0.8, 1.6), (1.8, 1.0)):
            p.dot(add(head, (side * ex, 2.9, ez)), "mob_eye_red.4")
    p.shadow = (0.0, y - 1.5, 14.0, 12.0)
    recoil(p, s, z, amount=0.2, back=2)
    if t:
        fall_over(p, s, degrees=170)
    p.squash = 0.7
    return p


def giant_spider() -> Mob:
    mats = {"body": m("mob_spider", (1, 2, 3, 4)), "belly": m("mob_spider", (1, 2, 3)), "leg": m("mob_spider", (1, 2, 3, 4)),
            "fang": m("mob_bone", (2, 3, 4))}
    return Mob("mob.giant_spider", 64, mats, spider_pose, scale=0.75)


def crab_pose(anim, frame, facing):
    s = state(anim, frame, facing)
    p = Puppet()
    t = s.death
    y = s.lunge * 1.5
    z = 3.2 + (abs(math.sin(s.phase)) * 0.4 if anim == "walk" else 0.0)
    side_step = math.sin(s.phase) * 0.8 if anim == "walk" else 0.0
    c = (side_step, y, z)
    for side in (-1, 1):
        p.ball(add(c, (side * 1.8, 0, 0)), 3.6, "shell", 1)
    roots = []
    for side in (-1, 1):
        for k, oy in enumerate((0.3, -0.2, -0.7)):
            roots.append((add(c, (side * 3.8, -k * 1.4, -0.5)), side, oy))
    legs_walk(p, s, roots, z, 6.0, 1.4, 1.2, 0.8, 0.7, "shell", ease(t) if t else 0.0)
    # claws: raised and snapping when it attacks
    raise_ = (0.6, 1.2, 0.9, 0.3)[frame] if anim == "attack" else 0.2 - 0.3 * s.recoil
    for side in (-1, 1):
        sh = add(c, (side * 3.2, 2.2, 0.2))
        elbow = add(sh, (side * 2.2, 2.0, 1.0 + raise_ * 2.0))
        claw = add(elbow, (side * -0.4, 2.2, raise_ * 2.2))
        g = 30 + (side > 0)
        p.cap(sh, elbow, 1.0, 0.9, "shell", g)
        p.ball(claw, 2.1, "claw", g)
        p.cap(claw, add(claw, (side * -0.6, 2.4, 0.6 + s.open * 1.2)), 1.1, 0.4, "claw", g)
    for side in (-1, 1):
        stalk = add(c, (side * 1.4, 2.8, 2.2))
        p.cap(add(c, (side * 1.2, 2.2, 1.5)), stalk, 0.5, 0.5, "shell", 5)
        p.dot(add(stalk, (0, 0.2, 0.6)), "mob_dark.0" if t < 0.6 else "mob_crab.1")
    p.shadow = (side_step, y, 7.0, 4.5)
    recoil(p, s, z, amount=0.15, back=1)
    if t:
        fall_over(p, s, degrees=170)
    p.squash = 0.8
    return p


def crab() -> Mob:
    mats = {"shell": m("mob_crab", (1, 2, 3, 4)), "claw": m("mob_crab", (2, 3, 4, 5))}
    return Mob("mob.crab", 32, mats, crab_pose, scale=0.62,
               drawn=drawn.drawn(drawn.crab, drawn.CRAB, views=("back", "left", "front", "right")))


def wild() -> list[Mob]:
    return [crow(), bat(), wyvern(), basilisk(), snake(), lindworm(), selkie(), giant_spider(), crab()]
