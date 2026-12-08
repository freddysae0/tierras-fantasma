"""World and interface effects (catalog section 8): gathering, crafting,
the Breaches, weather, water, death, loot, quest marks and shadows.

    python tools/art/gen_fx_world.py   # rewrites art/sprites/fx/<effect>.sprite

Palette variants (fx.breach_particles, fx.breach_capture, fx.loot_glow) are
drawn once and swap their ramp: the base PNG is the first variant named in
the catalog row and the others come out as @name.

Screen layers (fx.mist, fx.rain, fx.snow) repeat without seams: they are
drawn on a wrapping canvas, and the rain and snow fall exactly one tile in
their 4 frames, so the loop has no jump. Their pixels are opaque (the only
translucency allowed is the cast shadow): the client draws the whole layer
with a lower opacity.
"""

from __future__ import annotations

import math

from gen_fx_lib import disc, glow, line, new, ring, rng, save, sparkle, star, thick_line


def g(ramp: str, i: int) -> str:
    return f"{ramp}.{i}"


# ---------------------------------------------------------------- gathering and crafting

def gather_sparks() -> list:
    """Sparks fly from the pick strike and fall."""
    frames = []
    sparks = [(-2.2, -3.0), (1.8, -3.4), (3.0, -1.6), (-3.2, -1.2), (0.6, -4.0)]
    for f in range(4):
        c = new(32, 32)
        if f == 0:
            star(c, 16, 24, 2, 6, 4, g("fire", 3), turn=45)
            disc(c, 16, 24, 1.5, g("fire", 5))
        for vx, vy in sparks:
            t = f + 1
            x = 16 + vx * t
            y = 24 + vy * t + 0.45 * t * t
            x0 = 16 + vx * (t - 0.6)
            y0 = 24 + vy * (t - 0.6) + 0.45 * (t - 0.6) ** 2
            line(c, x0, y0, x, y, g("fire", 3 if f < 2 else 2))
            c.set(round(x), round(y), g("fire", 5 if f < 3 else 4))
        frames.append(c)
    return frames


LEAF = ["aab.", "abbc", ".bcc"]


def gather_leaves() -> list:
    """Leaves come loose and swing down."""
    frames = []
    leaves = [(10, 6, 0), (20, 4, 1), (15, 12, 2), (24, 14, 3)]
    colors = {"a": "leaf.5", "b": "leaf.4", "c": "leaf.2"}
    for f in range(4):
        c = new(32, 32)
        for x, y, phase in leaves:
            px = x + round(math.sin((f + phase) * 1.4) * 3)
            py = y + f * 4
            flip = (f + phase) % 2
            glyph = LEAF if not flip else [r[::-1] for r in LEAF]
            c.stamp(px, py, glyph, colors)
        frames.append(c)
    return frames


def craft() -> list:
    """A flash when an item is finished: a four-point star and glints."""
    frames = []
    for f in range(6):
        c = new(32, 32)
        size = (3, 8, 12, 10, 6, 0)[f]
        if size:
            star(c, 16, 16, max(1, size * 0.18), size, 4, "fx_gold.2")
            star(c, 16, 16, max(1, size * 0.12), size * 0.7, 4, "fx_gold.3")
            disc(c, 16, 16, max(1.0, size * 0.18), "fx_gold.4")
        if f >= 2:
            for i, (x, y) in enumerate(((7, 8), (25, 9), (24, 24), (8, 23))):
                if (i + f) % 2 == 0:
                    sparkle(c, x, y, 1, "fx_gold.4", "fx_gold.2")
        if f == 5:
            sparkle(c, 16, 16, 1, "fx_gold.4", "fx_gold.3")
        frames.append(c)
    return frames


# ---------------------------------------------------------------- the Breaches

def breach_particles() -> list:
    """Motes of the Veil that rise, flicker and fade (16 x 16)."""
    frames = []
    motes = [(4, 13, 0), (10, 15, 2), (7, 9, 1)]
    for f in range(4):
        c = new(16, 16)
        for x, y, phase in motes:
            age = (f + phase) % 4
            py = y - age * 3
            px = x + (1 if (age + phase) % 2 else 0)
            if age < 3:
                c.stamp(px - 1, py - 1, [".b.", "bab", ".b."], {"a": "fx_breach.4", "b": "fx_breach.2"})
            else:
                c.set(px, py, "fx_breach.3")
        frames.append(c)
    return frames


def breach_capture() -> list:
    """A Breach changes side: a flash, then a shock wave that runs out and breaks up."""
    frames = []
    for f in range(8):
        c = new(128, 128)
        if f <= 1:
            glow(c, 64, 64, [(14 + f * 6, "fx_capture.2"), (9 + f * 4, "fx_capture.3"), (5 + f * 2, "fx_capture.4")])
        radius = 10 + f * 7.5
        width = max(2, 7 - f * 0.7)
        gaps = None
        if f >= 5:
            gaps = [(a, a + 8 + (f - 5) * 10) for a in range(0, 360, 45)]
        ring(c, 64, 64, radius, width, "fx_capture.1" if f > 4 else "fx_capture.2", gaps=gaps)
        if width >= 3:
            ring(c, 64, 64, radius - 1, width - 2, "fx_capture.3", gaps=gaps)
        if f < 6:
            ring(c, 64, 64, radius - width + 1, 1, "fx_capture.4", gaps=gaps)
        if 2 <= f <= 6:
            # shards thrown out ahead of the wave
            for i in range(10):
                a = math.radians(i * 36 + 12)
                d = radius + 4 + (i % 3) * 3
                x, y = 64 + math.cos(a) * d, 64 + math.sin(a) * d
                thick_line(c, x, y, x + math.cos(a) * 3, y + math.sin(a) * 3, 2, "fx_capture.3")
        if f >= 2:
            ring(c, 64, 64, max(4, radius * 0.45), 1, "fx_capture.2", gaps=[(a, a + 20) for a in range(f * 7, 360, 60)])
        frames.append(c)
    return frames


# ---------------------------------------------------------------- weather

def mist(seed: str) -> list:
    """Long wisps of fog drifting across the map, seamless on 128 x 128.

    Each wisp is a band that runs left to right and wraps around: its centre
    line waves gently and its thickness swells and thins (sums of sines whose
    periods divide 128, so both ends meet). Three tones: a pale rim, a body
    and a bright core only where the wisp is thickest."""
    c = new(128, 128, wrap=True)
    r = rng(seed)
    for i in range(5):
        y0 = i * 128 / 5 + r.uniform(-6, 6)  # spread over the height, so no empty strip
        waves = [(r.choice((1, 2)), r.uniform(0, 6.28), r.uniform(2.0, 5.0))]
        swells = [(1, r.uniform(0, 6.28)), (2, r.uniform(0, 6.28))]
        peak = r.uniform(6.0, 9.0)
        for x in range(128):
            t = x / 128 * 2 * math.pi
            centre = y0 + sum(a * math.sin(k * t + ph) for k, ph, a in waves)
            swell = sum(math.sin(k * t + ph) for k, ph in swells) / 2  # -1 .. 1
            half = peak * (swell + 0.55) / 1.55
            if half <= 0.8:
                continue  # the wisp breaks here
            for y in range(math.floor(centre - half), math.ceil(centre + half) + 1):
                d = abs(y - centre) / half
                if d > 1:
                    continue
                name = "fx_mist.2" if d < 0.3 and half > 3 else "fx_mist.1" if d < 0.7 else "fx_mist.0"
                c.set(x, y, name)
    return [c]


def rain() -> list:
    """Slanted streaks; each one falls 16 px per frame, 64 in the loop."""
    r = rng("rain")
    drops = [(r.randrange(64), r.randrange(64), r.randrange(3, 6)) for _ in range(22)]
    frames = []
    for f in range(4):
        c = new(64, 64, wrap=True)
        for x, y, length in drops:
            y0 = y + f * 16
            x0 = x - f * 4  # wind: 4 px to the left per frame, 16 in the loop
            for i in range(length):
                c.set(x0 - i // 2, y0 - i, "fx_rain.2" if i == 0 else "fx_rain.1" if i < 3 else "fx_rain.0")
        frames.append(c)
    return frames


def snow() -> list:
    """Flakes that drift down 16 px per frame and sway."""
    r = rng("snow")
    flakes = [(r.randrange(64), r.randrange(64), r.random() < 0.3) for _ in range(20)]
    frames = []
    for f in range(4):
        c = new(64, 64, wrap=True)
        for i, (x, y, big) in enumerate(flakes):
            sway = (0, 1, 0, -1)[(f + i) % 4]
            px, py = x + sway, y + f * 16
            if big:
                c.stamp(px, py, ["ab", "bb"], {"a": "leaf_snow.5", "b": "leaf_snow.3"})
            else:
                c.set(px, py, "leaf_snow.4")
                c.set(px + 1, py, "leaf_snow.3")
        frames.append(c)
    return frames


# ---------------------------------------------------------------- water, dust, death

def splash() -> list:
    """Something enters the water: a crown of drops, then rings."""
    frames = []
    for f in range(4):
        c = new(32, 32)
        if f < 3:
            height = (6, 10, 7)[f]
            for i, dx in enumerate((-6, -3, 0, 3, 6)):
                top = 22 - height + abs(dx) // 2 + (f == 2) * (i % 2) * 3
                thick_line(c, 16 + dx * (1 + f * 0.25), 22, 16 + dx * (1.2 + f * 0.35), top, 2, "water.4")
                c.set(round(16 + dx * (1.2 + f * 0.35)), top, "water.5")
        r = (5, 7, 9, 12)[f]
        ring(c, 16, 23, r, 2, "water.3", squash=0.4)
        ring(c, 16, 23, r - 1, 1, "water.5", squash=0.4)
        if f >= 1:
            for x, y in ((8, 10 + f * 3), (24, 9 + f * 3), (16, 6 + f * 2)):
                if y < 22:
                    disc(c, x, y, 1, "water.4")
                    c.set(x, y - 1, "water.5")
        frames.append(c)
    return frames


def footstep_dust() -> list:
    frames = []
    for f in range(4):
        c = new(16, 16)
        puffs = [((5, 11), (2.0, 3.0, 3.5, 3.0)), ((10, 11), (1.5, 2.5, 3.0, 2.5)), ((8, 9), (1.0, 2.0, 2.5, 1.5))]
        for (x, y), sizes in puffs:
            rad = sizes[f]
            py = y - f * 0.7
            if f == 3 and x == 8:
                continue
            disc(c, x + 0.5, py + 0.5, rad, "fx_dust.1")
            disc(c, x, py, rad - 0.6, "fx_dust.2")
            if rad > 2:
                disc(c, x - 0.6, py - 0.7, rad * 0.4, "fx_dust.3")
        frames.append(c)
    return frames


def death_soul() -> list:
    """The ghost of the fallen leaves the body and rises (32 x 64)."""
    frames = []
    for f in range(6):
        c = new(32, 64)
        y = 46 - f * 6
        fade = f >= 4
        # tail: a flame shape that waves
        for i in range(12):
            ty = y + 4 + i
            tx = 16 + math.sin(i * 0.6 + f * 1.3) * (i * 0.25)
            rad = 4.5 - i * 0.35
            if fade and i > 12 - (f - 3) * 4:
                break
            disc(c, tx, ty, max(rad, 0.6), "fx_soul.1")
            disc(c, tx - 0.5, ty, max(rad - 1.2, 0.4), "fx_soul.2")
        glow(c, 16, y, [(6, "fx_soul.1"), (5, "fx_soul.2"), (3.5, "fx_soul.3"), (1.8, "fx_soul.4")])
        # eyes: two calm dots
        c.set(14, y, "fx_soul.0")
        c.set(18, y, "fx_soul.0")
        if fade:
            ring(c, 16, y, 7 + (f - 4) * 2, 1, "fx_soul.3", gaps=[(0, 50), (120, 170), (240, 290)])
        frames.append(c)
    return frames


# ---------------------------------------------------------------- loot, quests, shadow

def loot_glow() -> list:
    """Glow of loot on the ground: a pool of light, beams and twinkles."""
    frames = []
    for f in range(4):
        c = new(32, 32)
        pulse = (9, 10, 11, 10)[f]
        glow(c, 16, 25, [(pulse, "fx_loot.1"), (pulse - 3, "fx_loot.2"), (pulse - 6, "fx_loot.3")], squash=0.4)
        for i, x in enumerate((11, 16, 21)):
            top = 8 + ((i * 5 + f * 3) % 9)
            line(c, x, top, x, 23, "fx_loot.2")
            line(c, x, top, x, top + 3, "fx_loot.4")
        for i, (x, y) in enumerate(((7, 12), (25, 10), (14, 5), (22, 18))):
            if (i + f) % 2 == 0:
                sparkle(c, x, y, 1, "fx_loot.4", "fx_loot.2")
        frames.append(c)
    return frames


QUEST_GLYPHS = {
    "available": [
        ".oooo.",
        "oaaabo",
        "oaaabo",
        "oaaabo",
        ".oabo.",
        ".oabo.",
        ".oabo.",
        "..oo..",
        "......",
        ".oooo.",
        ".oaao.",
        ".oaao.",
        ".oooo.",
    ],
    "question": [
        ".oooooo.",
        "oaaaaaao",
        "oaaoooao",
        "ooo.oaao",
        "...oaaao",
        "..oabbo.",
        "..oabo..",
        "..oabo..",
        "..oooo..",
        "........",
        "..oooo..",
        "..oaao..",
        "..oaao..",
        "..oooo..",
    ],
}


def quest_mark(kind: str) -> list:
    """A sign over the NPC that bobs 1 px (16 x 32): '!' available, grey '?'
    in progress, gold '?' to hand in."""
    ramp = "fx_quest_grey" if kind == "progress" else "fx_quest"
    glyph = QUEST_GLYPHS["available" if kind == "available" else "question"]
    colors = {"o": g(ramp, 0), "a": g(ramp, 3), "b": g(ramp, 2)}
    frames = []
    for f in range(2):
        c = new(16, 32)
        width = len(glyph[0])
        c.stamp((16 - width) // 2, 10 - f, glyph, colors)
        frames.append(c)
    return frames


def shadow_blob(rx: float, ry: float) -> list:
    """The round shadow under characters and creatures (the cast-shadow color)."""
    c = new(32, 16)
    disc(c, 15.5, 7.5, rx, "shadow", ry)
    return [c]


# ---------------------------------------------------------------- main

def main() -> None:
    total = 0
    total += save("fx.gather_sparks@sparks", "gather_sparks@sparks", gather_sparks())
    total += save("fx.gather_sparks@leaves", "gather_sparks@leaves", gather_leaves())
    total += save("fx.craft", "craft", craft())
    total += save("fx.breach_particles", "breach_particles", breach_particles(),
                  variants={"seal": {"fx_breach": "fx_breach_seal"}, "veil": {"fx_breach": "fx_breach_veil"}})
    total += save("fx.breach_capture", "breach_capture", breach_capture(),
                  variants={"veil": {"fx_capture": "fx_capture_veil"}})
    total += save("fx.mist@low", "mist@low", mist("mist low"), tags=["seamless"])
    total += save("fx.mist@banks", "mist@banks", mist("mist banks 2"), tags=["seamless"])
    total += save("fx.rain", "rain", rain(), tags=["seamless"])
    total += save("fx.snow", "snow", snow(), tags=["seamless"])
    total += save("fx.splash", "splash", splash())
    total += save("fx.footstep_dust", "footstep_dust", footstep_dust())
    total += save("fx.death_soul", "death_soul", death_soul())
    total += save("fx.loot_glow", "loot_glow", loot_glow(),
                  variants={"rare": {"fx_loot": "fx_loot_rare"}, "epic": {"fx_loot": "fx_loot_epic"}})
    for kind in ("available", "progress", "deliver"):
        total += save(f"fx.quest_mark@{kind}", f"quest_mark@{kind}", quest_mark(kind))
    for name, (rx, ry) in (("small", (6, 2.5)), ("medium", (10, 3.5)), ("large", (14, 5.5))):
        total += save(f"fx.shadow_blob@{name}", f"shadow_blob@{name}", shadow_blob(rx, ry))
    print(f"world effects: {total} frames")


if __name__ == "__main__":
    main()
