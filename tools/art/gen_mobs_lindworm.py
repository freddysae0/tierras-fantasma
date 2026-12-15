"""The lindworm (catalog section 4), the first boss: the Cuélebre.

A huge serpent with two clawed forelegs that holds its horned dragon head high.
It has its own puppet instead of the serpent rig: seen end on, that one is a
lump. Here the body is laid out for each direction, so that its coils always
show: across the screen from the front and the back, behind it from the side.
Units are pixels.
"""

from __future__ import annotations

import math

from gen_mobs import Mob
from gen_mobs_render import Material, Puppet, add, lerp, mul, norm
from gen_mobs_rigs import State, cover_with_shadow, ease, state

BODY, NECK, HEAD, JAW, HORN, CREST = 1, 2, 6, 7, 8, 9

# The body on the ground from the chest to the tip of the tail: x, y, height, radius.
COILED = [(0, 2, 0, 12), (17, -2, 0, 11.5), (33, -11, 0, 10.5), (29, -24, 0, 9.5), (9, -29, 0, 9), (-14, -28, 0, 8),
          (-33, -20, 0, 6.5), (-43, -8, 1, 5), (-48, 2, 7, 3.4), (-50, 5, 16, 1.6)]
STRETCHED = [(0, 18, 0, 12), (0, 5, 3, 11.5), (0, -8, 5, 10.5), (0, -20, 1, 9.5), (0, -31, 0, 8), (0, -41, 3, 6.5),
             (0, -49, 5, 5), (0, -55, 9, 3.2), (0, -58, 17, 1.6)]
# The neck over the chest: how far forward, how high and how thick.
RAISED = [(2, 14, 11.5), (3, 26, 10), (-1, 38, 8.8), (-2, 49, 8), (4, 58, 7.5)]
NECK_LENGTH = 11.5


def body_points(s: State, profile: bool, flat: float):
    layout = STRETCHED if profile else COILED
    points = []
    for i, (x, y, z, r) in enumerate(layout):
        wave = 2.2 * math.sin(s.phase - i * 0.9) * min(1.0, i / 2) if s.anim == "walk" else 0.0
        if profile:
            z = z * (1 - flat) + max(0.0, wave) * 1.2
        else:
            z, y = z * (1 - flat), y + wave
        points.append(((x, y, z + r * 0.92), r))
    return points


def neck_points(s: State, profile: bool, chest, flat: float):
    """Up from the chest; dying, it comes down to the ground."""
    back, up = 0.0, 0.0
    if s.anim == "attack":
        back, up = ((-7, 3), (9, -9), (13, -15), (3, -3))[s.frame]
    back -= 8 * s.recoil
    up -= 4 * s.recoil
    sway = 4.0 * math.sin(s.phase) if s.anim == "walk" else 0.0
    points = []
    for i, (y, z, r) in enumerate(RAISED):
        k = (i / (len(RAISED) - 1)) ** 1.5
        standing = (sway * k * (0.0 if profile else 1.0), chest[1] + y + back * k, z + up * k + sway * 0.4 * k * profile)
        reach = (i + 1) * NECK_LENGTH * 0.82
        if profile:
            lying = (0.0, chest[1] + reach * 0.42, r * 0.95)
        else:       # it falls in front of the coils, to one side
            lying = (-reach * 0.62, chest[1] + 9 + i * 2.2, r * 0.95)
        points.append((lerp(standing, lying, flat), r))
    return points


def head(p: Puppet, s: State, at, way, flat: float) -> None:
    """A dragon's head at the end of the neck, looking along `way` (on the ground plane)."""
    # it lifts the muzzle to bite, so that the open mouth shows from the front
    d = norm((way[0], way[1], (0.45 * s.open - 0.12) * (1 - flat)))
    side = norm((d[1], -d[0], 0.0))
    up = (0.0, 0.0, 1.0)
    jaw_drop = s.open * 7.0 + 2.5 * flat + 1.5 * s.recoil

    roll = math.radians(62) * flat      # dead, the head lies on one cheek

    def spot(forward, sideways, high):
        sideways, high = (sideways * math.cos(roll) + high * math.sin(roll),
                          high * math.cos(roll) - sideways * math.sin(roll))
        return add(add(at, mul(d, forward)), add(mul(side, sideways), mul(up, high)))
    p.ball(spot(1, 0, 2), 9.5, "body", HEAD)
    p.cap(spot(5, 0, 0.5), spot(18, 0, -2.5), 7.0, 4.6, "body", HEAD)           # snout
    for k in (-1, 1):
        p.cap(spot(3, 5.6 * k, 6.5), spot(10, 4.0 * k, 4.5), 2.6, 1.6, "body", HEAD)   # brows
        p.ball(spot(19.5, 2.4 * k, 0.2), 1.9, "body", HEAD)                       # nostrils
    # jaw, with the mouth and the fangs
    p.cap(spot(3, 0, -5), spot(15, 0, -6.0 - jaw_drop), 5.2, 3.0, "belly", JAW)
    if jaw_drop > 2:
        p.cap(spot(5, 0, -4), spot(16, 0, -4.5 - jaw_drop * 0.45), 4.6, 2.8, "mouth", JAW)
        p.cap(spot(13, 0, -4 - jaw_drop * 0.6), spot(25, 0, -6 - jaw_drop), 1.1, 0.7, "tongue", JAW)
    for k in (-1, 1):
        p.cap(spot(19, 3.4 * k, -4.5), spot(19.5, 3.4 * k, -9.5), 1.2, 0.5, "horn", JAW)
    # long horns swept back and up, and a spiny frill at the cheeks
    for k in (-1, 1):
        root, bend, tip = spot(-1, 6 * k, 8), spot(-8, 13 * k, 15), spot(-9, 16 * k, 26)
        p.cap(root, bend, 3.0, 2.3, "horn", HORN)
        p.cap(bend, tip, 2.3, 0.7, "horn", HORN)
        for high, out in ((3, 17), (-3, 16), (-8, 12)):
            p.poly([spot(1, 7 * k, high + 3), spot(-5, out * k, high + 2), spot(1, 7 * k, high - 4)], "frill", HORN)
    # the eyes, under the brows, with a slit pupil
    for k in (-1, 1):
        at_eye = spot(9.5, 5.4 * k, 4.2)
        shut = s.death >= 0.6 or s.recoil >= 0.9
        # dots are drawn to the right of their point: centre them on the eye
        left = add(at_eye, (1.0 if s.facing == "front" else -1.0, 0, 0))
        if shut:
            p.dot(left, "mob_dark.1", 2, lift=5)
            continue
        p.dot(add(left, (0, 0, 2.2)), "mob_dark.1", 2, lift=8)     # the angry shade of the brow
        p.dot(left, "mob_eye_gold.4", 4, lift=8)
        p.dot(add(at_eye if k > 0 else left, (0, 0, -1.15)), "mob_dark.0", 1, lift=9)
    for k in (-1, 1):
        p.dot(spot(21, 2.4 * k, 1.0), "mob_dark.1", 1, lift=4)


def lindworm_pose(anim: str, frame: int, facing: str) -> Puppet:
    s = state(anim, frame, facing)
    p = Puppet()
    p.squash = 1.0
    profile = facing in ("left", "right")
    flat = ease(min(1.0, s.death * 1.1))
    body = body_points(s, profile, flat)
    chest = body[0][0]
    neck = neck_points(s, profile, chest, flat)
    for (a, ra), (b, rb) in zip(body, body[1:]):
        p.cap(a, b, ra, rb, "body", BODY, belly="belly")
        if flat > 0.5:      # it has rolled over: the pale belly is up
            for half in (0.0, 0.5):
                low, r = lerp(a, b, half), ra + (rb - ra) * half
                p.cap(add(low, (0, 0, r * 0.45)), add(lerp(a, b, half + 0.5), (0, 0, r * 0.45)), r * 0.6, r * 0.74,
                      "belly", BODY)
    p.cap(chest, neck[0][0], body[0][1], neck[0][1], "body", BODY)
    for (a, ra), (b, rb) in zip(neck, neck[1:]):
        p.cap(a, b, ra, rb, "body", NECK)
    # the pale plates of the throat, each one overlapping the next
    line = [(chest, 12.0)] + neck
    for (a, ra), (b, rb) in zip(line, line[1:]):
        for half in (0.0, 0.5):
            low, r = lerp(a, b, half), ra + (rb - ra) * half
            high = lerp(a, b, half + 0.5)
            front = (0.0, r * 0.42, 0.0) if flat < 0.5 else (0.0, r * 0.3, r * 0.2)
            p.cap(add(low, front), add(high, front), r * 0.62, r * 0.76, "belly", NECK)
    # a crest of spines from the neck to the tail
    ridge = neck[::-1] + body
    for i, (q, r) in enumerate(ridge[1:-1]):
        on_neck = i < len(neck) - 1
        if flat > 0.5 and not on_neck:
            continue
        out = norm((0.0, -1.0, 0.5 + 2 * flat)) if on_neck else (0.0, -0.2, 1.0)
        tall = 5.0 if i < 8 else 3.5
        p.cap(add(q, mul(out, r * 0.8)), add(q, mul(out, r + tall)), 2.0, 0.5, "frill", CREST)
    # two forelegs with claws, planted in front
    step = math.sin(s.phase) if anim == "walk" else 0.0
    for side in (-1, 1):
        g = 4 if side < 0 else 5
        shoulder = add(chest, (side * 9, 4, 6 - 9 * flat))
        lifted = max(0.0, step * side) * 3
        strike = {0: 6.0, 1: 4.0}.get(frame, 0.0) if anim == "attack" else 0.0
        foot = (side * (17 + 8 * flat), chest[1] + 15 + step * side * 4 - 13 * flat, 2.6 + (lifted + strike) * (1 - flat))
        elbow = add(lerp(shoulder, foot, 0.45), (side * 5, -3, 3 * (1 - flat)))
        p.cap(shoulder, elbow, 5.5, 4.0, "body", g)
        p.cap(elbow, foot, 4.0, 3.0, "body", g)
        for toe in (-1, 0, 1):
            p.cap(add(foot, (toe * 2.6, 1, 0)), add(foot, (toe * 4.0, 6, -1.6)), 1.5, 0.6, "horn", g)
    # from behind it looks to one side: the muzzle and an eye show over the neck
    end, _ = neck[-1]
    way = {"front": (0.0, 1.0), "back": (0.92, 0.38)}.get(facing, (0.0, 1.0))
    if not profile:
        way = (way[0] + (-0.45 - way[0] * 1.6) * flat, way[1])
    head(p, s, (end[0], end[1], max(end[2] + 3, 9.5)), way, flat)
    # nothing under the ground
    for part in p.parts:
        if hasattr(part, "ra"):
            part.a = (part.a[0], part.a[1], max(part.a[2], part.ra))
            part.b = (part.b[0], part.b[1], max(part.b[2], part.rb))
    p.shadow = (0.0, -14.0, 40.0, 26.0) if not profile else (0.0, -12.0, 15.0, 46.0)
    if s.death:
        cover_with_shadow(p, s.death)
    return p


def lindworm() -> Mob:
    def m(ramp, tones=(1, 2, 3, 4), highlight=None):
        return Material(ramp, tones, highlight=highlight)
    materials = {"body": m("mob_scale_green", (1, 2, 3, 4), highlight=5), "belly": m("mob_bone", (2, 3, 4)),
                 "horn": m("mob_horn", (3, 4, 5)), "frill": m("mob_mouth", (1, 2, 3)),
                 "mouth": m("mob_mouth", (1, 1, 2)), "tongue": m("mob_mouth", (3, 3, 4))}
    # a little over the usual line (112), so that the nearest coil fits in the cell
    return Mob("mob.lindworm", 128, materials, lindworm_pose, ground=107)
