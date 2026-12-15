"""Reusable skeletons for the creatures: quadruped, bird, humanoid, serpent,
ghost (and a few helpers). Each skeleton turns a set of body measures plus an
animation state into a Puppet (see gen_mobs_render.py); the creature files
only choose the measures, the colors and the extras (antlers, a saddle...).

Animation state (from `state(anim, frame)`):
    walk    phase 0..2pi over the 4 frames (legs, wings or body waves)
    attack  wind-up, lunge and recover: `lunge` -0.4..1, `open` (mouth/arm) 0..1
    hurt    `recoil` 1 then 0.5: the body jerks back
    death   `death` 0.25 .. 1: falls on its side (flyers fall to the ground)
"""

from __future__ import annotations

import math
from dataclasses import dataclass, field, replace

from gen_mobs_render import Capsule, Puppet, add, lerp, mul, norm, rot_x, rot_y, rot_z, sub

TAU = math.tau


@dataclass
class State:
    anim: str
    frame: int
    phase: float = 0.0
    lunge: float = 0.0
    open: float = 0.0
    recoil: float = 0.0
    death: float = 0.0
    facing: str = "front"


LUNGE = (-0.45, 0.55, 1.0, 0.35)
OPEN = (0.35, 1.0, 0.25, 0.0)
RECOIL = (1.0, 0.55)
DEATH = (0.3, 0.62, 0.9, 1.0)


def state(anim: str, frame: int, facing: str = "front") -> State:
    s = State(anim, frame, facing=facing)
    if anim == "walk":
        s.phase = frame / 4 * TAU
    elif anim == "attack":
        s.lunge, s.open = LUNGE[frame], OPEN[frame]
    elif anim == "hurt":
        s.recoil = RECOIL[frame]
    elif anim == "death":
        s.death = DEATH[frame]
    return s


def ease(t: float) -> float:
    return t * t * (3 - 2 * t)


# seen from the side a body rolls past its flank, so the legs stick up behind it
PROFILE_ROLL = 105


def fall_over(p: Puppet, s: State, degrees: float = 88, upright: bool = False) -> None:
    """Death: tip the whole body over until it lies on the ground.

    A body on two legs (`upright`) always ends up lying across the screen: along
    its own length it would be foreshortened and look as if it still stood. An
    animal falls on its flank. From the side the legs point away from the
    viewer: towards the viewer they would be drawn under the body, as if it
    stood on them."""
    t = s.death
    if t <= 0:
        return
    profile = s.facing in ("left", "right")
    if upright and profile:
        tip = ease(min(1.0, t)) * math.radians(degrees)
        p.transform(lambda q: rot_x(q, tip))
    else:
        if profile and not upright:
            degrees = max(degrees, PROFILE_ROLL)
        away = -1.0 if s.facing == "left" else 1.0
        roll = ease(min(1.0, t)) * math.radians(degrees) * away
        p.transform(lambda q: rot_y(q, roll))
    rest(p, t, whole_head=upright)
    if profile and not upright:     # rolling took it away from its place, in depth
        xs = [q[0] for part in p.parts for q in ([part.a, part.b] if isinstance(part, Capsule) else part.points)]
        back = (max(xs) + min(xs)) / 2 * ease(min(1.0, t))
        p.transform(lambda q: (q[0] - back, q[1], q[2]))
    cover_with_shadow(p, t)


def rest(p: Puppet, t: float, whole_head: bool = False) -> None:
    """Let the trunk (group 1) sink to the ground. What would end up under it
    (a head, antlers, the wing it fell on) lies flat on the ground instead.
    `whole_head`: face and hood (groups 6-10) rise together, so that the hood
    the head lies on does not swallow the face."""
    k = ease(min(1.0, t * 1.15))
    trunk = min(min(part.a[2] - part.ra, part.b[2] - part.rb) for part in p.parts
                if isinstance(part, Capsule) and part.group == 1)
    low = p.lowest()
    drop = (low + (trunk - low) * k) * k
    p.transform(lambda q: (q[0], q[1], q[2] - drop))
    if whole_head:
        head = [part for part in p.parts if isinstance(part, Capsule) and 6 <= part.group <= 10]
        up = max([0.0] + [r - q[2] for part in head for q, r in ((part.a, part.ra), (part.b, part.rb))]) * k
        for part in head:
            part.a, part.b = add(part.a, (0, 0, up)), add(part.b, (0, 0, up))
    for part in p.parts:
        if isinstance(part, Capsule):
            part.a, part.b = lift(part.a, part.ra), lift(part.b, part.rb)
        else:
            part.points = [lift(q, 0.3) for q in part.points]
    for dot in p.dots:
        dot.p = lift(dot.p, 0.3)


def lift(q, r: float):
    return (q[0], q[1], max(q[2], r))


def cover_with_shadow(p: Puppet, t: float) -> None:
    """The shadow follows the body to where it lies."""
    p.keep_in_cell = True
    xs, ys = [], []
    thick = 0.35 * max(part.ra for part in p.parts if isinstance(part, Capsule))
    for part in p.parts:
        if isinstance(part, Capsule):
            if max(part.ra, part.rb) < thick:
                continue           # ears, antlers and shins hardly cast any
            for q, r in ((part.a, part.ra), (part.b, part.rb)):
                xs += [q[0] - r, q[0] + r]
                ys += [q[1] - r, q[1] + r]
        else:
            xs += [q[0] for q in part.points]
            ys += [q[1] for q in part.points]
    k = ease(min(1.0, t))
    cx, cy, hx, hy = p.shadow
    bx, by = (max(xs) + min(xs)) / 2, (max(ys) + min(ys)) / 2
    bw, bl = (max(xs) - min(xs)) / 2 * 0.9, (max(ys) - min(ys)) / 2 * 0.9
    p.shadow = (cx + (bx - cx) * k, cy + (by - cy) * k, hx + (bw - hx) * k, hy + (bl - hy) * k)


def recoil(p: Puppet, s: State, pivot_z: float, amount: float = 0.22, back: float = 2.0) -> None:
    if s.recoil:
        p.transform(lambda q: rot_x(q, s.recoil * amount, (0, 0, pivot_z)))
        p.transform(lambda q: (q[0], q[1] - back * s.recoil, q[2]))


def eye(p: Puppet, s: State, at, color: str, closed: str, size: int = 1) -> None:
    """An eye that closes when the creature is hurt or dead."""
    shut = s.death >= 0.6 or (s.recoil >= 0.9)
    p.dot(at, closed if shut else color, size)


def on_sphere(center, r, direction):
    return add(center, mul(norm(direction), r))


# ================================================================ quadruped

@dataclass
class Quad:
    """Four legs: wolves, boars, deer, bears, horses, rats..."""
    length: float = 16          # shoulder to hip
    height: float = 10          # ground to shoulder joint
    chest_r: float = 6
    hip_r: float = 5.5
    body_w: float = 0.0         # broad bodies: two capsules this far apart (x)
    head_w: float = 0.0         # broad heads, the same way
    chest_drop: float = 0.0     # deep chest: the front of the body sits lower
    head_up_fb: float = 0.0     # seen from the front/back, the head is raised this much to read clearly
    squash: float = 0.6         # front/back views shorten the body this much (see Puppet.squash)
    width: float = 0.55         # leg spread, as a fraction of the body radius
    leg_r: float = 1.6
    thigh_r: float = 3.0
    foot_r: float = 1.6
    neck_len: float = 6
    neck_angle: float = 40      # degrees above forward
    neck_r: float = 3.5
    head_r: float = 4.5
    snout_len: float = 5
    snout_r: float = 2.2
    snout_drop: float = 1.2
    ear_len: float = 4
    ear_r: float = 1.5
    ear_spread: float = 0.55
    ear_back: float = 0.3       # ears lean back (0 = straight up)
    tail: tuple = (8, 1.8, 0.3)  # length, radius, lift (-1 down .. 1 up)
    stride: float = 3.5
    lift: float = 2.5
    bob: float = 0.8
    gait_pairs: bool = True     # trot (diagonal pairs) or walk (4 beats)
    hop: bool = False           # hares: front legs together, back legs together
    rear: tuple | None = None   # attack: the body rears up (radians per frame) and slams down
    mats: dict = field(default_factory=lambda: {"body": "body", "belly": "belly", "leg": "body",
                                                 "head": "body", "snout": "belly", "ear": "body",
                                                 "tail": "body", "foot": "body"})
    eye: str = "mob_eye_gold.3"
    eye_shut: str = "mob_dark.1"
    nose: str = "mob_dark.1"
    eye_size: int = 1
    jaw: bool = True            # opens its mouth to bite (or rams with the head)


def quadruped(q: Quad, s: State, extras=None) -> Puppet:
    p = Puppet()
    m = q.mats
    L, H = q.length, q.height
    fb = s.facing in ("front", "back")
    bob = q.bob * (1.6 if fb else 1.0) * abs(math.cos(s.phase)) if s.anim == "walk" else 0.0
    lunge = s.lunge
    # the body leans and moves with the attack
    body_y = lunge * 3.0
    pitch = -lunge * 0.12

    shoulder = (0.0, L / 2 + body_y, H + bob)
    hip = (0.0, -L / 2 + body_y, H + bob * 0.6)

    def lean(pt):
        return rot_x(pt, pitch, (0, body_y, H))

    shoulder, hip = lean(shoulder), lean(hip)
    chest = add(shoulder, (0, 0, q.chest_r * 0.25 - q.chest_drop))
    rump = add(hip, (0, -q.hip_r * 0.15, q.hip_r * 0.2))
    for side in ((-1, 1) if q.body_w else (0,)):
        dx = (side * q.body_w, 0, 0)
        p.cap(add(rump, dx), add(chest, dx), q.hip_r, q.chest_r, m["body"], 1, belly=m["belly"])

    # legs: front pair at the shoulder, back pair at the hip
    phases = {"fl": 0.0, "br": 0.0 if q.gait_pairs else math.pi * 0.5,
              "fr": math.pi, "bl": math.pi if q.gait_pairs else math.pi * 1.5}
    if q.hop:
        phases = {"fl": 0.0, "fr": 0.0, "bl": math.pi, "br": math.pi}
    for name, base, front in (("fl", shoulder, True), ("fr", shoulder, True),
                              ("bl", hip, False), ("br", hip, False)):
        side = -1 if name[1] == "l" else 1
        x = side * ((q.chest_r if front else q.hip_r) * q.width + q.body_w * 0.8)
        joint = (x, base[1], base[2] - 1.0)
        foot_y, foot_z = joint[1], 0.0
        if s.anim == "walk":
            ph = s.phase + phases[name]
            foot_y += q.stride * math.sin(ph)
            # seen from the front the stride is foreshortened: lift the feet more
            foot_z = q.lift * (1.8 if fb else 1.0) * max(0.0, math.cos(ph))
        elif s.anim == "attack" and front:
            foot_y += lunge * 2.5
            foot_z = max(0.0, lunge) * 1.2
        elif s.anim == "attack":
            foot_y -= max(0.0, lunge) * 1.5
        elif s.anim == "hurt":
            foot_y += (1.5 if front else -0.5) * s.recoil
        if s.death:
            # legs stiffen and splay as it falls
            foot_y += (2.5 if front else -2.5) * s.death
            foot_z += 1.5 * s.death
        foot = (x, foot_y, foot_z + q.foot_r * 0.6)
        mid = lerp(joint, foot, 0.5)
        bend = (0.6 if front else -1.4) + (0.6 if front else -0.4) * foot_z
        knee = add(mid, (0, bend, 0))
        group = 2 + ("fl", "fr", "bl", "br").index(name)
        top_r = q.thigh_r * (0.75 if front else 1.0)
        top = add(joint, (0, 0, top_r * 0.4))
        p.cap(top, knee, top_r, q.leg_r * 1.1, m["leg"], group)
        p.cap(knee, foot, q.leg_r, q.foot_r * 0.9, m["leg"], group)
        p.ball(add(foot, (0, 0.3, -0.2)), q.foot_r, m["foot"], group)

    # neck and head
    a = math.radians(q.neck_angle - lunge * 25 + s.recoil * 15)
    neck_base = add(chest, (0, q.chest_r * 0.35, q.chest_r * 0.35))
    head = add(neck_base, (0, q.neck_len * math.cos(a), q.neck_len * math.sin(a) + (q.head_up_fb if fb else 0.0)))
    p.cap(neck_base, head, q.neck_r, q.neck_r * 0.9, m["body"], 1, belly=m["belly"])
    for side in ((-1, 1) if q.head_w else (0,)):
        p.ball(add(head, (side * q.head_w, 0, 0)), q.head_r, m["head"], 6)
    jaw_open = s.open * 0.55 if q.jaw else 0.0
    snout_root = add(head, (0, q.head_r * 0.45, -q.head_r * 0.15))
    tip = add(snout_root, (0, q.snout_len, -q.snout_drop))
    p.cap(snout_root, tip, q.snout_r * 1.1, q.snout_r * 0.85, m["snout"], 6)
    if jaw_open > 0.05:
        jaw_tip = rot_x(tip, -jaw_open, snout_root)
        jaw_tip = add(jaw_tip, (0, 0, -q.snout_r * 0.6))
        p.ball(lerp(snout_root, tip, 0.55), q.snout_r * 0.7, "mouth", 6)
        p.cap(add(snout_root, (0, 0, -q.snout_r * 0.6)), jaw_tip, q.snout_r * 0.8, q.snout_r * 0.55,
              m["snout"], 7)
    p.dot(add(tip, (0, q.snout_r * 0.8, q.snout_r * 0.35)), q.nose, 2 if q.snout_r >= 2 else 1)

    # ears
    for side in (-1, 1):
        base = add(on_sphere(head, q.head_r * 0.85, (side * q.ear_spread, -0.1, 0.8)), (side * q.head_w, 0, 0))
        tip_e = add(base, (side * q.ear_len * 0.25, -q.ear_len * q.ear_back, q.ear_len))
        p.cap(base, tip_e, q.ear_r, 0.45, m["ear"], 8)

    # eyes
    for side in (-1, 1):
        e = add(on_sphere(head, q.head_r, (side * 0.5, 0.7, 0.3)), (side * q.head_w * 0.8, 0, 0))
        eye(p, s, e, q.eye, q.eye_shut, q.eye_size)

    # tail
    if q.tail and q.tail[0] > 0:
        tl, tr, tlift = q.tail
        sway = math.sin(s.phase) * 1.5 if s.anim == "walk" else 0.0
        t0 = add(rump, (0, -q.hip_r * 0.8, q.hip_r * 0.35))
        t1 = add(t0, (sway * 0.5, -tl * 0.55, tl * 0.25 * (tlift + 0.3)))
        t2 = add(t1, (sway, -tl * 0.4, tl * 0.5 * tlift - 0.5))
        p.chain([t0, t1, t2], [tr * 0.8, tr, tr * 0.6], m["tail"], 9)

    joints = {"shoulder": shoulder, "hip": hip, "chest": chest, "rump": rump, "head": head,
              "neck_base": neck_base, "snout_tip": tip, "snout_root": snout_root}
    if extras:
        extras(p, s, joints)

    p.squash = q.squash
    p.squash_pivot = neck_base[1]
    p.shadow = (0.0, body_y, q.chest_r * 1.0 + q.body_w, L / 2 + q.hip_r * 0.9)
    if q.rear and s.anim == "attack":
        angle = q.rear[s.frame]
        p.transform(lambda pt: rot_x(pt, angle, (0, -L / 2, 0)))
        low = min(0.0, p.lowest())
        p.transform(lambda pt: (pt[0], pt[1], pt[2] - low))
    recoil(p, s, H, amount=0.15)
    if s.death:
        fall_over(p, s)
    return p


# ================================================================ humanoid

@dataclass
class Humanoid:
    """Two legs and two arms, LPC proportions (about 2.5 heads tall)."""
    hip_z: float = 17           # ground to hip joint
    torso: float = 14           # hip joint to neck
    head_r: float = 8.0
    chest_r: float = 6.5
    waist_r: float = 5.5
    shoulder_w: float = 7.0
    hip_w: float = 3.2
    arm_r: float = 2.2
    arm_len: float = 13
    hand_r: float = 2.2
    leg_r: float = 2.8
    foot_r: float = 2.6
    stride: float = 0.45        # leg swing (radians)
    arm_swing: float = 0.4
    hunch: float = 0.0          # leans forward (radians)
    mats: dict = field(default_factory=lambda: {"skin": "skin", "torso": "torso", "arm": "torso",
                                                 "hand": "skin", "leg": "leg", "foot": "foot",
                                                 "head": "skin"})
    eye_size: int = 1
    eye: str = "mob_dark.0"
    eye_shut: str = "mob_dark.2"
    weapon_hand: int = 1        # 1 = right hand
    two_handed: bool = False
    crumble: bool = False       # dies falling apart in a heap (stone giant) instead of falling over


def _limb(origin, length, pitch, spread=0.0):
    """End of a limb hanging from `origin`, swung forward by `pitch` and out by `spread`."""
    down = (0.0, 0.0, -length)
    q = rot_x(down, pitch)
    q = rot_y(q, spread)
    return add(origin, q)


def humanoid(h: Humanoid, s: State, dress=None) -> Puppet:
    """`dress(p, s, joints)` adds clothes, hair, hats and the weapon."""
    p = Puppet()
    m = h.mats
    walk = s.anim == "walk"
    swing = math.sin(s.phase) if walk else 0.0
    bob = abs(math.cos(s.phase)) * (1.6 if s.facing in ("front", "back") else 1.0) if walk else 0.0
    lunge = s.lunge
    hip_c = (0.0, lunge * 2.5, h.hip_z - (1 - bob) * 0.8)
    lean = h.hunch + lunge * 0.18 - s.recoil * 0.0
    neck = add(hip_c, rot_x((0, 0, h.torso), -lean))
    joints = {"hip": hip_c, "neck": neck}

    # legs
    for side in (-1, 1):
        hip_j = add(hip_c, (side * h.hip_w, 0, 0))
        a = side * swing * h.stride
        if s.anim == "attack":
            a = (0.35 if side == -1 else -0.25) * max(0.0, lunge)
        knee_pitch = a + (0.35 * max(0.0, -side * swing) if walk else 0.0)
        knee = _limb(hip_j, h.hip_z * 0.5, a)
        # the leg moving forward is lifted; more so from the front, where the
        # swing itself is foreshortened
        fb = s.facing in ("front", "back")
        lift = max(0.0, side * math.cos(s.phase)) * (3.5 if fb else 2.0) if walk else 0.0
        foot = _limb(knee, h.hip_z * 0.5 - h.foot_r * 0.5, knee_pitch - 0.25 if lift else knee_pitch * 0.5)
        foot = (foot[0], foot[1], max(h.foot_r * 0.6, foot[2] + lift))
        g = 2 if side == -1 else 3
        p.cap(hip_j, knee, h.leg_r * 1.1, h.leg_r, m["leg"], g)
        p.cap(knee, foot, h.leg_r, h.leg_r * 0.9, m["leg"], g)
        p.cap(foot, add(foot, (0, h.foot_r * 0.9, -0.3)), h.foot_r, h.foot_r * 0.9, m["foot"], g)
        joints["foot" + ("L" if side == -1 else "R")] = foot

    # torso
    chest = lerp(hip_c, neck, 0.62)
    p.cap(hip_c, chest, h.waist_r, h.chest_r, m["torso"], 1)
    p.ball(add(neck, (0, 0, -1.0)), h.chest_r * 0.72, m["torso"], 1)
    joints["chest"] = chest

    # arms: the weapon arm follows the attack swing
    raise_ = {0: 0.0, 1: 0.0}
    for side in (-1, 1):
        sh = add(neck, (side * h.shoulder_w, 0, -1.5))
        pitch = -side * swing * h.arm_swing
        spread = side * 0.18
        armed = (side == h.weapon_hand) or h.two_handed
        if s.anim == "attack" and armed:
            # wind up high and out to the side, slash across, follow through
            pitch = {0: 2.5, 1: 1.8, 2: 0.8, 3: 0.4}[s.frame]
            spread = side * {0: 0.9, 1: 0.55, 2: -0.1, 3: 0.15}[s.frame]
        elif s.anim == "attack":
            pitch = 0.5
        if s.recoil:
            pitch -= 0.5 * s.recoil
            spread = side * (0.18 + 0.5 * s.recoil)
        elbow = _limb(sh, h.arm_len * 0.5, pitch, spread)
        hand = _limb(elbow, h.arm_len * 0.5, pitch + 0.35, spread)
        g = 4 if side == -1 else 5
        p.cap(sh, elbow, h.arm_r * 1.15, h.arm_r, m["arm"], g)
        p.cap(elbow, hand, h.arm_r, h.arm_r * 0.9, m["arm"], g)
        p.ball(hand, h.hand_r, m["hand"], g)
        key = "R" if side == 1 else "L"
        joints["shoulder" + key], joints["elbow" + key], joints["hand" + key] = sh, elbow, hand
        joints["pitch" + key] = pitch + 0.35
        joints["spread" + key] = spread

    # head
    head = add(neck, rot_x((0, 0, h.head_r * 0.92), -lean * 0.5))
    p.ball(head, h.head_r, m["head"], 6)
    joints["head"] = head
    for side in (-1, 1):
        e = on_sphere(head, h.head_r, (side * 0.38, 0.85, -0.05))
        eye(p, s, e, h.eye, h.eye_shut, h.eye_size)

    if dress:
        dress(p, s, joints)

    p.shadow = (0.0, hip_c[1], h.shoulder_w + 2, h.chest_r * 0.9)
    p.squash = 1.0
    recoil(p, s, 0.0, amount=0.18, back=1.5)
    if s.death and h.crumble:
        crumble(p, s)
    elif s.death:
        fall_over(p, s, upright=True)
    return p


def crumble(p: Puppet, s: State) -> None:
    """Death of a stone body: it slumps into a heap of its own blocks, spread
    across the screen."""
    e = ease(min(1.0, s.death))
    wide, long = (1.0, 1.7) if s.facing in ("left", "right") else (1.7, 1.0)
    p.transform(lambda q: (q[0] * (1 + (wide - 1) * e), q[1] * (1 + (long - 1) * e) + q[2] * (long - 1) * 0.5 * e, q[2]))
    for part in p.parts:       # every block drops to the ground on its own
        def fall(q, r):
            return (q[0], q[1], q[2] + (r - q[2]) * e)
        part.a, part.b = fall(part.a, part.ra), fall(part.b, part.rb)
    p.dots = []                # the fire inside goes out
    cover_with_shadow(p, s.death)


def weapon_dir(pitch: float, spread: float = 0.0) -> tuple:
    """Direction of a blade held in a hand whose arm is swung by `pitch` (and
    out by `spread`): forward when the arm hangs, up and back when raised."""
    return rot_y(rot_x((0.0, 0.0, -1.0), pitch + math.pi / 2), spread)


# ================================================================ bird

@dataclass
class Bird:
    """Wings and a beak: crows, bats (with membrane wings), the basilisk..."""
    body_len: float = 7
    body_r: float = 3.2
    head_r: float = 2.6
    beak_len: float = 2.8
    beak_r: float = 1.0
    wing_span: float = 10
    wing_chord: float = 5
    tail_len: float = 4.5
    tail_w: float = 3.0
    hover: float = 9            # height of the body when flying
    flap: float = 0.9           # flap amplitude (radians)
    leg_len: float = 2.5
    mats: dict = field(default_factory=lambda: {"body": "body", "wing": "wing", "beak": "beak",
                                                 "leg": "beak", "head": "body", "tail": "wing"})
    eye: str = "mob_eye_gold.3"
    eye_shut: str = "mob_dark.1"
    membrane: bool = False      # bat: wing with finger bones and a scalloped edge
    ears: float = 0.0
    neck: float = 0.0           # long neck (wyvern): the head sits this far ahead and up
    tail_chain: tuple | None = None   # (length, radius): a long tail instead of a feather fan
    walker: bool = False        # walks on the ground (basilisk): legs step, wings stay half folded
    dihedral: float = 0.35      # wings held up in a V, so they show from the front too


def bird(b: Bird, s: State, extras=None) -> Puppet:
    p = Puppet()
    m = b.mats
    t = s.death
    flying = 1.0 - ease(min(1.0, t * 1.3)) if t else 1.0
    z = b.hover * flying + b.body_r * (1 - flying) * 0.8
    if b.walker:
        z = b.leg_len + b.body_r * 0.6
        flying = 0.0
    if b.walker and s.anim == "walk":
        z += abs(math.sin(s.phase)) * 0.8
        flap = 0.25 + 0.15 * math.cos(s.phase)
    elif s.anim == "walk":
        z += math.sin(s.phase) * 1.2
        flap = math.cos(s.phase) * b.flap
    elif s.anim == "attack":
        z -= max(0.0, s.lunge) * 3.0
        flap = (0.9, -0.6, -0.9, 0.3)[s.frame] * b.flap
    elif s.anim == "hurt":
        flap = (1.2, 0.6)[s.frame] * b.flap
    else:
        # dead, the wings end up spread flat on the ground
        flap = (1.1, 0.7, 0.2, 0.0)[s.frame] - b.dihedral * ease(t) if t else 0.0
    dive = s.lunge * 0.35
    y0 = s.lunge * 3.0
    tail_end = (0.0, y0 - b.body_len * 0.5, z + dive * b.body_len * 0.5)
    front = (0.0, y0 + b.body_len * 0.5, z - dive * b.body_len * 0.5)
    p.cap(tail_end, front, b.body_r * 0.8, b.body_r, m["body"], 1, belly=m.get("belly"))
    head = add(front, (0, b.head_r * 0.6 + b.neck * 0.6, b.head_r * 0.9 + b.neck * 0.8))
    if b.neck:
        mid = add(front, (0, b.neck * 0.45, b.neck * 0.55 + b.body_r * 0.3))
        p.chain([add(front, (0, 0, b.body_r * 0.3)), mid, head], [b.body_r * 0.75, b.head_r * 0.85, b.head_r * 0.7],
                m["body"], 5, belly=m.get("belly"))
    p.ball(head, b.head_r, m["head"], 6)
    open_ = s.open * 0.5
    beak_root = add(head, (0, b.head_r * 0.7, -b.head_r * 0.1))
    beak_tip = add(beak_root, (0, b.beak_len, -b.beak_len * 0.25))
    p.cap(beak_root, beak_tip, b.beak_r, 0.35, m["beak"], 7)
    if open_ > 0.1:
        p.cap(add(beak_root, (0, 0, -0.6)), rot_x(beak_tip, -open_, beak_root), b.beak_r * 0.8, 0.3, m["beak"], 7)
    for side in (-1, 1):
        e = on_sphere(head, b.head_r, (side * 0.6, 0.55, 0.35))
        eye(p, s, e, b.eye, b.eye_shut)
        if b.ears:
            base = on_sphere(head, b.head_r * 0.9, (side * 0.5, 0, 0.8))
            p.cap(base, add(base, (side * 0.8, -0.3, b.ears)), 1.0, 0.3, m["head"], 8)
    if b.tail_chain:
        tl, tr = b.tail_chain
        sway = math.sin(s.phase) * 2.0 if s.anim == "walk" else 0.0
        pts = [tail_end] + [add(tail_end, (sway * k / 3, -tl * k / 3, -k * 1.2 + (k == 3) * 1.5)) for k in (1, 2, 3)]
        p.chain(pts, [tr, tr * 0.75, tr * 0.5, tr * 0.25], m["body"], 9, belly=m.get("belly"))
        tip = pts[-1]
        p.poly([add(tip, (0, 1.0, 0)), add(tip, (-2.2, -1.5, 0.3)), add(tip, (0, -3.5, 0)), add(tip, (2.2, -1.5, 0.3))],
               m["tail"], 9)
    else:
        tb = add(tail_end, (0, 0.5, 0.3))
        p.poly([add(tb, (-0.8, 0, 0)), add(tb, (-b.tail_w, -b.tail_len, 0.4)),
                add(tb, (b.tail_w, -b.tail_len, 0.4)), add(tb, (0.8, 0, 0))], m["tail"], 9)
    # wings: a fan of panels from the shoulder (feathers, or skin between
    # finger bones for bats and wyverns); the outer part bends more
    for side in (-1, 1):
        sh = add(lerp(tail_end, front, 0.62), (side * b.body_r * 0.6, 0, b.body_r * 0.4))
        span, chord = b.wing_span * 0.5, b.wing_chord

        def wing_pt(dx, dy):
            pt = add(sh, (side * dx * span, dy * chord, 0))
            bend = 0.3 * flap * dx
            return rot_y(pt, -side * (flap + bend + b.dihedral), sh)
        wrist, tip = wing_pt(0.45, 0.35), wing_pt(1.0, -0.15)
        f1, f2, f3 = wing_pt(0.82, -0.85), wing_pt(0.55, -1.0), wing_pt(0.22, -0.85)
        back = wing_pt(0.0, -0.45)
        g = 10 if side == -1 else 11
        p.poly([wrist, tip, f1], m["wing"], g)
        p.poly([sh, wrist, f1, f2], m["wing"], g)
        p.poly([sh, f2, f3, back], m["wing"], g)
        if b.membrane:
            bone = max(0.5, b.body_r * 0.12)
            p.cap(sh, wrist, bone * 1.4, bone * 1.2, m["body"], g)
            for end in (tip, f1, f2):
                p.cap(wrist, end, bone, bone * 0.6, m["body"], g)
    if b.leg_len and (flying < 0.5 or s.anim == "attack" or b.walker):
        for side in (-1, 1):
            hip = add(lerp(tail_end, front, 0.4), (side * b.body_r * 0.35, 0, -b.body_r * 0.6))
            step = math.sin(s.phase + (0 if side < 0 else math.pi)) if (b.walker and s.anim == "walk") else 0.0
            foot = (hip[0], hip[1] + 0.8 + step * b.leg_len * 0.45, max(0.4, 0.4 + max(0.0, step) * 1.2))
            if not b.walker:
                foot = add(hip, (0, 0.8, -b.leg_len))
            r = max(0.5, b.leg_len * 0.12)
            p.cap(hip, foot, r, r * 0.9, m["leg"], 12 + (side > 0))
            p.cap(foot, add(foot, (0, 1.6 * r + 0.6, 0)), r * 0.8, r * 0.5, m["leg"], 12 + (side > 0))
    if extras:
        extras(p, s, {"head": head, "front": front, "tail": tail_end, "z": z})
    p.shadow = (0.0, y0, b.wing_span * 0.35, b.body_len * 0.6)
    recoil(p, s, z, amount=0.2, back=1.5)
    if b.walker and t:
        fall_over(p, s)
    elif t:
        fall_over(p, s, degrees=180)   # on its back, legs up
    p.squash = 0.85
    return p


# ================================================================ serpent

@dataclass
class Serpent:
    """A body that slithers: vipers, the lindworm, a seal's body."""
    segments: int = 9
    seg_len: float = 2.6
    radius: float = 2.0
    taper: float = 0.35         # radius at the tail, as a fraction
    head_r: float = 2.6
    head_len: float = 3.0
    wave: float = 2.2           # side-to-side amplitude
    waves: float = 1.0          # how many waves along the body
    rear: float = 4.0           # how high the head rises when striking
    mats: dict = field(default_factory=lambda: {"body": "body", "belly": "belly", "head": "body"})
    eye: str = "mob_eye_gold.3"
    eye_shut: str = "mob_dark.1"
    pattern: str | None = None  # a dark zigzag along the back
    tongue: str | None = "mob_mouth.3"
    neck_up: float = 0.0        # the head is always held up a little
    vertical: bool = False      # waves up and down (a seal humping along) instead of side to side


def serpent_spine(sp: Serpent, s: State):
    """Points of the spine, head first."""
    n = sp.segments
    pts = []
    k = sp.waves * math.tau / n
    total = n * sp.seg_len
    for i in range(n + 1):
        y = total * 0.45 - i * sp.seg_len
        phase = s.phase if s.anim == "walk" else 0.6
        wave = sp.wave * math.sin(phase - i * k) * min(1.0, i / 2.5)
        r = sp.radius * (1 - (1 - sp.taper) * (i / n))
        z = r * 0.8
        x = 0.0 if sp.vertical else wave
        if sp.vertical:
            z += max(0.0, wave)
        pts.append([x, y, z, r])
    # rear up / strike: the first segments lift
    up = sp.neck_up * (1 - ease(s.death))
    if s.anim == "attack":
        up += sp.rear * (0.8, 1.0, 0.5, 0.3)[s.frame]
        fwd = (-1.5, 3.0, 4.0, 1.0)[s.frame]
    else:
        fwd = 0.0
    if s.recoil:
        up += sp.rear * 0.7 * s.recoil
        fwd -= 2 * s.recoil
    for i in range(min(4, n)):
        w = (4 - i) / 4
        pts[i][2] += up * w * w
        pts[i][1] += fwd * w
    return [((x, y, z), r) for x, y, z, r in pts]


def serpent(sp: Serpent, s: State, extras=None) -> Puppet:
    p = Puppet()
    m = sp.mats
    spine = serpent_spine(sp, s)
    for i, ((a, ra), (b, rb)) in enumerate(zip(spine, spine[1:])):
        p.cap(a, b, ra, rb, m["body"], 1 + (i // 3) % 2, belly=m.get("belly"))
        if sp.pattern and i % 1 == 0:
            mid = lerp(a, b, 0.5)
            off = 0.8 * (1 if i % 2 else -1) * ra * 0.5
            p.dot(add(mid, (off, 0, ra * 0.95)), sp.pattern)
    (h0, r0), (h1, _) = spine[0], spine[1]
    d0 = sub(h0, h1)
    # the head looks ahead even when the neck rises: keep it nearly level
    d = norm((d0[0], d0[1], d0[2] * 0.2)) if abs(d0[0]) + abs(d0[1]) > 0.3 else (0.0, 1.0, 0.0)
    head_c = add(h0, mul(d, sp.head_len * 0.3))
    snout = add(h0, mul(d, sp.head_len))
    # a wedge-shaped head: wide skull, flatter snout, and a jaw that opens
    p.ball(head_c, sp.head_r, m["head"], 6)
    flat = (0.0, 0.0, -sp.head_r * 0.15)
    p.cap(add(head_c, mul(d, sp.head_r * 0.3)), add(snout, flat), sp.head_r * 0.8, sp.head_r * 0.5, m["head"], 6)
    if s.open > 0.3:
        hinge = add(head_c, (0, 0, -sp.head_r * 0.5))
        jaw_tip = add(add(snout, (0, 0, -sp.head_r * 0.9 - s.open * sp.head_len * 0.35)), mul(d, -sp.head_len * 0.15))
        p.ball(lerp(hinge, snout, 0.55), sp.head_r * 0.55, "mouth", 7)
        p.cap(hinge, jaw_tip, sp.head_r * 0.6, sp.head_r * 0.35, m.get("belly") or m["head"], 7)
        if sp.tongue:
            p.cap(snout, add(snout, mul(d, sp.head_len * 0.5)), 0.4, 0.3, "mouth", 7)
    side_v = norm((d[1], -d[0], 0.0))
    for side in (-1, 1):
        e = add(add(head_c, mul(side_v, side * sp.head_r * 0.75)), (0, 0, sp.head_r * 0.45))
        eye(p, s, add(e, mul(d, 0.6)), sp.eye, sp.eye_shut)
    if extras:
        extras(p, s, {"spine": spine, "head": head_c, "snout": snout, "dir": d})
    ys = [pt[1] for pt, _ in spine]
    p.squash = 0.65 + 0.35 * ease(s.death)
    p.shadow = (0.0, (max(ys) + min(ys)) / 2, sp.wave + sp.radius, (max(ys) - min(ys)) / 2 + sp.radius)
    if s.death:
        if s.facing in ("front", "back"):   # end on, a long body would be just a lump
            turn = ease(s.death) * math.radians(75) * (1 if s.facing == "front" else -1)
            p.transform(lambda q: rot_z(q, turn))
        fall_over(p, s, degrees=180)        # belly up
    return p


# ================================================================ ghost and lights

@dataclass
class Ghost:
    """No legs: a hooded spectre floating over the ground (wraith). A tapering
    shroud that ends in rags trailing behind, wide sleeves with bony hands, and
    a dark hollow inside the hood where the eyes glow."""
    hover: float = 8
    body_h: float = 20
    top_r: float = 7.0
    bottom_r: float = 3.0
    head_r: float = 6.6
    arm_len: float = 12
    arm_r: float = 1.6
    rags: int = 5
    mats: dict = field(default_factory=lambda: {"robe": "robe", "hood": "robe", "inner": "inner",
                                                 "arm": "robe", "hand": "skin"})
    eye: str = "mob_wisp_blue.5"
    eye_shut: str = "mob_dark.1"


def ghost(g: Ghost, s: State, extras=None) -> Puppet:
    p = Puppet()
    m = g.mats
    t = s.death
    walk = s.anim == "walk"
    sway = math.sin(s.phase) if walk else 0.0
    z0 = g.hover + (math.sin(s.phase) * 1.5 if walk else 0.0)
    y0 = s.lunge * 3.0
    k = 1 - 0.15 * ease(t) if t else 1.0
    lean = 0.15 + 0.2 * max(0.0, s.lunge)
    base = (0.0, y0 - 1.5, z0)
    top = add(base, (0.0, 1.5 + g.body_h * math.sin(lean) * k, g.body_h * k))
    # the shroud: wide shoulders tapering down
    p.cap(base, lerp(base, top, 0.6), g.bottom_r * k, g.top_r * 0.95 * k, m["robe"], 1)
    p.cap(lerp(base, top, 0.55), top, g.top_r * k, g.top_r * 0.8 * k, m["robe"], 1)
    # ragged hem: strips of different lengths that trail behind and sway
    for i in range(g.rags):
        a = (i / (g.rags - 1) - 0.5) * 2
        length = (0.75 if i % 2 else 1.0) * g.hover * 0.95
        root = add(base, (a * g.bottom_r * 1.1, 0.5 - abs(a), 2.5))
        tip = add(root, (a * 1.5 + sway * (1.5 if i % 2 else -1.0), -2.5 - abs(a) * 1.5 - (2.0 if walk else 1.0),
                         -length))
        p.cap(root, tip, g.bottom_r * 0.6 * k, 0.5, m["robe"], 2 + i % 2)
    # hood with a dark hollow and glowing eyes
    head = add(top, (0, 1.2, g.head_r * 0.45))
    p.ball(head, g.head_r * k, m["hood"], 6)
    p.cap(add(head, (0, -g.head_r * 0.5, g.head_r * 0.2)), add(head, (0, -g.head_r * 1.5, g.head_r * 0.1)),
          g.head_r * 0.55 * k, 0.6, m["hood"], 6)
    hollow = add(head, (0, g.head_r * 0.55 * k, -g.head_r * 0.12))
    p.ball(hollow, g.head_r * 0.58 * k, m["inner"], 7)
    if t < 0.9:
        for side in (-1, 1):
            p.dot(add(hollow, (side * g.head_r * 0.24 - 0.5, g.head_r * 0.58, 0.8)), g.eye, 4, lift=6)
    # sleeves that widen to the cuff, and thin pale hands reaching out
    for side in (-1, 1):
        sh = add(top, (side * g.top_r * 0.8, 0, -1.5))
        reach = 1.0 + 0.3 * sway * side + (1.0 * max(0.0, s.lunge) if s.anim == "attack" else 0.0)
        reach -= 0.6 * s.recoil
        cuff = _limb(sh, g.arm_len * 0.8 * k, reach, side * 0.3)
        grp = 4 if side < 0 else 5
        p.cap(sh, cuff, g.arm_r * 1.4, g.arm_r * 2.3, m["arm"], grp)
        hand = _limb(cuff, g.arm_len * 0.3 * k, reach + 0.3, side * 0.3)
        p.cap(cuff, hand, g.arm_r * 0.8, g.arm_r * 0.6, m["hand"], grp)
        for f in (-1, 1):
            p.cap(hand, add(hand, (f * 0.9, 1.4, -1.2)), 0.5, 0.35, m["hand"], grp)
    if extras:
        extras(p, s, {"head": head, "top": top, "base": base, "shrink": k})
    p.shadow = (0.0, y0, g.top_r * 0.9 * k, g.top_r * 0.7 * k)
    recoil(p, s, z0, amount=0.25, back=2)
    if t:
        fall_over(p, s, upright=True)   # an empty shroud on the ground
    p.squash = 1.0
    return p


@dataclass
class Wisp:
    """A floating light: a bright core, a glow around it and a flame on top."""
    hover: float = 9
    core_r: float = 2.2
    glow_r: float = 4.2
    flame: float = 5.0
    mats: dict = field(default_factory=lambda: {"core": "core", "glow": "glow"})
    sparks: int = 3
    spark: str = "mob_wisp_green.5"   # color of the sparks


def wisp(w: Wisp, s: State) -> Puppet:
    p = Puppet()
    m = w.mats
    t = s.death
    z = w.hover + (math.sin(s.phase) * 1.6 if s.anim == "walk" else 0.0)
    y = s.lunge * 3.0
    k = 1.0 + 0.25 * max(0.0, s.lunge) - 0.25 * s.recoil
    if t:
        k *= max(0.15, 1 - ease(t))
        z -= ease(t) * w.hover * 0.6
    c = (0.0, y, z)
    flick = math.sin(s.phase * 2 + 1) if s.anim == "walk" else 0.3
    if k < 0.3:
        k = 0.0    # at the end only the sparks are left
    if k:
        p.ball(c, w.glow_r * k, m["glow"], 1)
        tip = add(c, (flick * 1.2, -0.8, w.flame * k + w.glow_r * k * 0.5))
        p.cap(add(c, (0, -0.2, w.glow_r * k * 0.3)), tip, w.glow_r * k * 0.7, 0.4, m["glow"], 1)
        p.ball(add(c, (0, 0.6 * k, 0)), w.core_r * k, m["core"], 2)
    # sparks: around it when alive, flying apart when it dies
    for i in range(w.sparks):
        a = i / w.sparks * math.tau + s.frame * 0.9
        rad = w.glow_r * (1.5 + (1.4 * ease(t) if t else 0.0))
        sp = add(c, (math.cos(a) * rad, math.sin(a) * rad * 0.6, (i % 2) * 2 - 1 + (3 * t if t else 0)))
        p.dot(sp, w.spark, 1 if t >= 1 else 4, lift=99, free=True)
    p.shadow = (0.0, y, w.glow_r * 0.8 * k, w.glow_r * 0.6 * k) if k else (0, 0, 0, 0)
    p.squash = 1.0
    return p
