"""Simulador de equilibrio: cada clase, del nivel 1 al 60, contra una criatura normal de su nivel.

Lee los mismos datos que el servidor (atributos, objetos, hechizos, criaturas) y
repite sus fórmulas (docs/sistemas/03, 05 y 06). No tiene azar: usa valores
medios. El equipo es "el de su nivel": la mitad de las ranuras con piezas poco
comunes del último tramo y la otra mitad con comunes, y ningún talento. El
jugador usa lo que ha podido aprender y elige en cada momento lo que más daño
hace por segundo; se protege si puede y se cura si baja del 45 %.

    python tools/content/balance.py             tabla cada 5 niveles y horas del 1 al 60
    python tools/content/balance.py --full      los 60 niveles
    python tools/content/balance.py --check     falla si alguien no gana con holgura
                                                 o una clase va el doble de rápida que otra
"""
import json
import math
import sys
from functools import lru_cache
from pathlib import Path

DATA = Path(__file__).resolve().parents[2] / "server" / "data"
CLASSES = {1: "Guerrero", 2: "Paladín", 3: "Cazador", 4: "Pícaro", 5: "Sacerdote", 6: "Chamán", 7: "Mago", 8: "Brujo", 9: "Druida", 10: "Monje"}
CASTERS = {5, 6, 7, 8, 9}
# What each class wears: weapon, armor before and from level 40, stat profile.
WEARS = {1: ("greatsword", 3, 4), 2: ("greatsword", 3, 4), 3: ("longbow", 2, 3), 4: ("sword", 2, 2), 5: ("staff", 1, 1), 6: ("staff", 2, 3),
         7: ("staff", 1, 1), 8: ("staff", 1, 1), 9: ("staff", 2, 2), 10: ("polearm", 2, 2)}
WEAPON_SUBCLASS = {"greatsword": 1, "longbow": 10, "sword": 0, "staff": 8, "polearm": 7}
ARMOR_SLOTS = (1, 3, 5, 6, 7, 8, 9, 10)
STEP_MS, GCD_MS, MAX_MS = 100, 1500, 180_000
MELEE_START, RANGED_START = 0.6, 8.0  # tiles from the creature
CREATURE_SPEED = 3.6
ABILITY_DAMAGE = 1.25  # what the abilities of a zone creature (a hit every 8-10 s, a bleed) add to its attacks
MIN_HEALTH_LEFT = 0.30   # "winning comfortably": health left, no talents, average luck
MAX_SPEED_RATIO = 2.0    # slowest class / fastest class at the same level
KILL_OVERHEAD_S = 14.0   # walking to the next creature and looting
QUEST_XP_SHARE = 0.70    # S3: quests and their kills give at least this
QUEST_KILL_SHARE = 0.45  # of that, how much comes from the kills they ask for
QUEST_XP_PER_HOUR_FACTOR = 1.0  # quest walking and talking: extra time per hour of combat


SPELL_CRIT = 2.0            # s03_stats/power_types.json, base_spell_crit_pct


def load(path):
    data = json.loads((DATA / path).read_text(encoding="utf-8"))
    folder = DATA / path.removesuffix(".json")
    for extra in sorted(folder.glob("*.json")) if folder.is_dir() else []:
        for key, value in json.loads(extra.read_text(encoding="utf-8")).items():
            if key not in data:
                data[key] = value
            elif isinstance(value, list):
                data[key] = data[key] + value
            elif isinstance(value, dict):
                data[key] = {**value, **data[key]}
    return data


def creature_damage_by_level():
    """Average hit per level: the table has some levels and the rest are in a straight line."""
    rows = {r["level"]: (r["damage_min"] + r["damage_max"]) / 2 for r in load("s08_creatures/creature_damage.json")["rows"]}
    marks = sorted(rows)
    out = {}
    for level in range(1, 64):
        low = max(m for m in marks if m <= level)
        high = min((m for m in marks if m >= level), default=low)
        out[level] = rows[low] + (rows[high] - rows[low]) * (level - low) / (high - low) if high > low else rows[low]
    return out


@lru_cache(None)
def tables():
    base = {(r["class_id"], r["level"]): r for r in load("s03_stats/class_level_stats.json")["rows"]}
    conversion = {(r["class_id"], r["level"]): r for r in load("s03_stats/stat_conversion.json")["rows"]}
    creature = {r["level"]: r for r in load("s03_stats/creature_level_stats.json")["rows"]}
    damage = creature_damage_by_level()
    ratings = load("s03_stats/combat_ratings.json")["points_per_percent"]
    return base, conversion, creature, damage, ratings


@lru_cache(None)
def class_spells():
    spells, by_class = {}, {c: [] for c in CLASSES}
    learned = {}
    for trainer in load("s06_spells/trainers.json")["trainers"]:
        for s in trainer.get("spells", []):
            learned[s["spell_id"]] = s["required_level"]
    for path in sorted((DATA / "s06_spells/spells").glob("*.json")):
        for s in json.loads(path.read_text(encoding="utf-8"))["spells"]:
            spells[s["spell_id"]] = s
            if s.get("learn_on_create") and s.get("class_id"):
                learned[s["spell_id"]] = 1
    for spell_id, level in learned.items():
        s = spells[spell_id]
        if s.get("class_id") in by_class:
            by_class[s["class_id"]].append((level, s))
    return spells, by_class


@lru_cache(None)
def equipment():
    return [i for i in load("s09_items/items.json")["items"] if i["item_class"] in (2, 3) and i["quality"] in (1, 2)]


def profile_of(item):
    """2 caster, 1 physical, 0 any: what the piece is for."""
    stats = {s["type"] for s in item.get("stats", [])}
    return 2 if "energy" in stats else 1 if stats & {"attack", "crit"} else 0


@lru_cache(None)
def gear(class_id, level):
    """The best piece that fits per slot: uncommon in even slots, common in the rest."""
    weapon, armor, armor_40 = WEARS[class_id]
    material = armor_40 if level >= 40 else armor
    wanted = 2 if class_id in CASTERS else 1
    ranged = weapon == "longbow"
    slots = [("armor", t) for t in ARMOR_SLOTS] + [("other", 4), ("other", 2), ("other", 11), ("other", 11), ("other", 12), ("weapon", 0)]
    out = []
    for n, (kind, inventory_type) in enumerate(slots):
        quality = 2 if n % 2 == 0 or kind != "armor" else 1
        best = None
        for i in equipment():
            if i.get("required_level", 1) > level or i["quality"] > quality or i["entry"] >= 5000:
                continue
            if kind == "weapon":
                if i["item_class"] != 2 or i["item_subclass"] != WEAPON_SUBCLASS[weapon]:
                    continue
            elif i["item_class"] != 3 or i.get("inventory_type") != inventory_type:
                continue
            elif kind == "armor" and i["item_subclass"] != material:
                continue
            rank = (profile_of(i) in (0, wanted), i["item_level"], i["quality"], profile_of(i) == wanted)
            if best is None or rank > best[0]:
                best = (rank, i)
        if best and best[0][0]:
            out.append(best[1])
    return out, ranged


def fighter(class_id, level, extra=None):
    base, conversion, _, _, ratings = tables()
    row, conv = base[class_id, level], conversion[class_id, level]
    pieces, ranged = gear(class_id, level)
    total = {}
    armor, weapon = 0, None
    for i in pieces:
        armor += i.get("armor", 0)
        if i["item_class"] == 2:
            weapon = i
        for s in i.get("stats", []):
            total[s["type"]] = total.get(s["type"], 0) + s["value"]
    extra = extra or {}
    strength = row["strength"] + extra.get("STRENGTH", 0)
    agility = row["agility"] + extra.get("AGILITY", 0)
    stamina = row["stamina"] + total.get("health", 0) + extra.get("STAMINA", 0)
    intellect = row["intellect"] + total.get("energy", 0) + extra.get("INTELLECT", 0)
    spirit = row["spirit"] + total.get("energy_regen", 0) + extra.get("SPIRIT", 0)
    attack = total.get("attack", 0)
    if class_id in (1, 2, 6, 9):
        ap = 2 * strength + 2 * level - 20
    elif class_id in (4, 10):
        ap = strength + agility + 2 * level - 20
    else:
        ap = strength - 10
    if ranged:
        ap = 2 * agility + 2 * level - 10
    per_crit = ratings["CRIT_MELEE"][level - 1]
    crit = 5 + agility / conv["agi_per_crit"] + total.get("crit", 0) / per_crit
    spell_crit = (SPELL_CRIT + intellect / conv["int_per_spell_crit"] + total.get("crit", 0) / ratings["CRIT_SPELL"][level - 1]) if row["base_mana"] else 0
    dodge = 5 + agility / conv["agi_per_dodge"]
    return {
        "strength": strength, "intellect": intellect, "spirit": spirit, "ap": max(0, ap) + 2 * attack + extra.get("ap", 0), "sp": attack + extra.get("sp", 0),
        "crit": crit + extra.get("crit", 0), "spell_crit": spell_crit + extra.get("crit", 0) if row["base_mana"] else 0,
        "avoid": 5 + dodge + (5 if class_id in (1, 2, 4, 10, 6) else 0),
        "health": row["base_health"] + min(stamina, 20) + 10 * max(0, stamina - 20) + extra.get("max_health", 0),
        "mana": row["base_mana"] + min(intellect, 20) + 15 * max(0, intellect - 20) if row["base_mana"] else 0,
        "base_mana": row["base_mana"], "armor": armor + 2 * agility + 10 * total.get("defense", 0), "weapon": weapon, "ranged": ranged,
    }


def reduction(armor, attacker_level):
    return min(0.75, armor / (armor + 400 + 85 * attacker_level)) if armor > 0 else 0.0


def value(effect, spell, me, level):
    v = effect.get("base_points", 0) + effect.get("die_sides", 0) / 2
    v += effect.get("points_per_level", 0) * max(0, min(level, spell.get("max_level", 60)) - spell.get("spell_level", 1))
    v += effect.get("ap_coef", 0) * me["strength"] + effect.get("attack_power_coef", 0) * me["ap"]
    v += effect.get("sp_coef", 0) * (me["intellect"] + me["sp"])
    return v


STAT_MODS = {5: "max_health", 7: "armor", 8: "ap", 9: "ap", 10: "sp"}


def self_buff(spell):
    """Effects of a spell that only helps its caster (or group), or None."""
    if spell.get("target_type") not in ("SELF", "ALLY") or "NEGATIVE" in spell.get("attributes", []):
        return None
    out = [e for e in spell["effects"] if e.get("aura") and not e["aura"].startswith("PERIODIC") and e["aura"] not in ("ABSORB", "STEALTH", "INVISIBILITY", "DUMMY")]
    return out or None


def fight(class_id, level, creature_level=None, log=None):
    """Average fight: seconds to kill and health left (0-1), or None if the player falls."""
    creature_level = creature_level or level
    _, _, creature_stats, creature_damage, _ = tables()
    spells, by_class = class_spells()
    known = [s for learned, s in by_class[class_id] if learned <= level]
    me = fighter(class_id, level)

    buffs = {"done": 0.0, "taken": 0.0, "haste": 0.0, "armor": 0.0}
    extra, groups, long_buffs = {}, set(), []
    for s in sorted(known, key=lambda s: -s["spell_level"]):  # buffs cast before the fight
        effects = self_buff(s)
        if not effects or 0 < s.get("duration_ms", 0) < 60_000 or s.get("cooldown_ms", 0) > 60_000:
            continue
        auras = {e["aura"]: e.get("base_points", 0) for e in effects}
        if auras.get("MOD_DAMAGE_DONE_PCT", 0) < 0 or "MOD_THREAT_PCT" in auras or (s.get("exclusive_group") or s["spell_id"]) in groups:
            continue
        groups.add(s.get("exclusive_group") or s["spell_id"])
        long_buffs.append(s)
        for e in effects:
            v = value(e, s, me, level)
            if e["aura"] == "MOD_STAT":
                key = e.get("stat") or STAT_MODS.get(e.get("stat_mod"), "other")
                extra[key] = extra.get(key, 0) + v
            elif e["aura"] in ("MOD_ATTACK_POWER", "MOD_SPELL_POWER", "MOD_MAX_HEALTH", "MOD_CRIT_PCT"):
                key = {"MOD_ATTACK_POWER": "ap", "MOD_SPELL_POWER": "sp", "MOD_MAX_HEALTH": "max_health", "MOD_CRIT_PCT": "crit"}[e["aura"]]
                extra[key] = extra.get(key, 0) + v
            elif e["aura"] == "MOD_DAMAGE_DONE_PCT":
                buffs["done"] += v
            elif e["aura"] == "MOD_DAMAGE_TAKEN_PCT":
                buffs["taken"] += v
            elif e["aura"] == "MOD_HASTE_PCT":
                buffs["haste"] += v
            elif e["aura"] == "MOD_ARMOR_PCT":
                buffs["armor"] += v
    me = fighter(class_id, level, extra)
    caster = class_id in CASTERS

    enemy_max = enemy = float(creature_stats[creature_level]["base_health"])
    enemy_armor = creature_stats[creature_level]["base_armor"]
    enemy_hit = creature_damage[creature_level]
    health, shield, resource, secondary = float(me["health"]), 0.0, 100.0, 0
    kind = "MANA" if me["mana"] else {1: "RAGE", 3: "FOCUS"}.get(class_id, "ENERGY")
    resource = {"MANA": me["mana"], "RAGE": 0.0}.get(kind, 100.0)
    cap = me["mana"] if kind == "MANA" else 100.0
    distance = RANGED_START if caster or me["ranged"] else MELEE_START
    now, gcd_until, busy_until, pending = 0, 0, 0, None
    cooldowns, dots, temp, slow_until, held_until, debuff = {}, [], [], 0, 0, []
    swing_at, enemy_swing_at = 0, 0

    def hit_multiplier(physical):
        m = 1 + (buffs["done"] + sum(v for k, v, end in temp if k == "done" and end > now)) / 100
        m *= 1 + sum(v for k, v, end in debuff if k == "taken" and end > now) / 100
        if physical:
            armor = enemy_armor * (1 + sum(v for k, v, end in debuff if k == "armor" and end > now) / 100)
            m *= 1 - reduction(armor, level)
        return m

    def average_crit(physical):
        """Direct damage and heals of the player (05, R7): blows x2, spells and heals x1.5."""
        return 1 + me["crit"] / 100 if physical else 1 + 0.5 * me["spell_crit"] / 100

    def cost(s):
        c = s.get("power_cost", 0) + int(cap * s.get("power_cost_pct", 0) / 100)
        return c

    def castable(s):
        if s.get("requires_behind") or s.get("requires_stealth") or "NOT_IN_COMBAT" in s.get("attributes", []) or "PASSIVE" in s.get("attributes", []):
            return False
        if cooldowns.get(s["spell_id"], 0) > now or cost(s) > resource or secondary < s.get("secondary_cost", 0):
            return False
        if s.get("target_type") == "ENEMY" and (distance > s["range"] + 0.3 or distance < s.get("min_range", 0)):
            return False
        below = s.get("requires_target_health_below_pct", 0)
        return not below or enemy * 100 < enemy_max * below

    def damage_of(s):
        """Total damage of one cast, counting what is left of the creature."""
        points = secondary if any(e["type"] == "SPEND_SECONDARY" for e in s["effects"]) else 1
        total = 0.0
        for e in s["effects"]:
            radius_ok = not str(e.get("target", "")).startswith("AREA_AROUND_CASTER") or distance <= e.get("radius", 0) + 0.3
            if not radius_ok:
                continue
            if e["type"] in ("WEAPON_DAMAGE", "SCHOOL_DAMAGE"):
                physical = e["type"] == "WEAPON_DAMAGE" or s.get("school", "PHYSICAL") == "PHYSICAL"
                total += value(e, s, me, level) * points * hit_multiplier(physical) * average_crit(physical)
            elif e.get("aura") in ("PERIODIC_DAMAGE", "PERIODIC_LEECH") and not any(d[0] == s["spell_id"] and d[4] > now for d in dots):
                ticks = s["duration_ms"] // e["period_ms"]
                total += value(e, s, me, level) * ticks * hit_multiplier(s.get("school", "PHYSICAL") == "PHYSICAL")
        return total

    def apply(s):
        nonlocal enemy, health, shield, resource, secondary, distance, held_until, slow_until
        resource -= cost(s)
        secondary -= s.get("secondary_cost", 0)
        if s.get("cooldown_ms"):
            cooldowns[s["spell_id"]] = now + s["cooldown_ms"]
        points = 1
        if any(e["type"] == "SPEND_SECONDARY" for e in s["effects"]):
            points, secondary = secondary, 0
        end = now + s.get("duration_ms", 0)
        for e in s["effects"]:
            v = value(e, s, me, level)
            if str(e.get("target", "")).startswith("AREA_AROUND_CASTER") and distance > e.get("radius", 0) + 0.3:
                continue
            aura = e.get("aura")
            negative = "NEGATIVE" in s.get("attributes", [])
            if e["type"] in ("WEAPON_DAMAGE", "SCHOOL_DAMAGE"):
                physical = e["type"] == "WEAPON_DAMAGE" or s.get("school", "PHYSICAL") == "PHYSICAL"
                enemy -= v * points * hit_multiplier(physical) * average_crit(physical)
            elif e["type"] == "ENERGIZE":
                resource = min(cap, resource + v)
            elif e["type"] == "ADD_SECONDARY":
                secondary = min(5, secondary + int(v))
            elif e["type"] == "HEAL":
                health = min(me["health"], health + (me["health"] * v / 100 if e.get("pct_of_max_health") else v) * average_crit(False))
            elif aura in ("PERIODIC_DAMAGE", "PERIODIC_LEECH", "PERIODIC_HEAL", "PERIODIC_ENERGIZE"):
                if e.get("pct_of_max_health"):
                    v = me["health"] * v / 100
                dots[:] = [d for d in dots if not (d[0] == s["spell_id"] and d[1] == aura)]
                dots.append([s["spell_id"], aura, v, now + e["period_ms"], end, e["period_ms"], s.get("school", "PHYSICAL") == "PHYSICAL"])
            elif aura == "ABSORB":
                shield = max(shield, v)
            elif aura in ("STUN", "INCAPACITATE", "SLEEP", "FEAR") and negative:
                held_until = max(held_until, min(end, now + 2000) if aura in ("INCAPACITATE", "SLEEP", "FEAR") else end)
            elif aura == "MOD_SPEED_PCT" and negative:
                slow_until = max(slow_until, end)
            elif aura == "MOD_DAMAGE_TAKEN_PCT" and negative:
                debuff.append(("taken", v, end))
            elif aura == "MOD_ARMOR_PCT" and negative:
                debuff.append(("armor", v, end))
            elif aura == "MOD_DAMAGE_DONE_PCT" and negative:
                debuff.append(("weak", v, end))
            elif aura == "MOD_DAMAGE_DONE_PCT":
                temp.append(("done", v, end))
            elif aura == "MOD_DAMAGE_TAKEN_PCT":
                temp.append(("taken", v, end))
            elif aura == "MOD_HASTE_PCT" and not negative:
                temp.append(("haste", v, end))
        if log is not None:
            log.append((now, s["spell_id"], round(enemy), round(health), round(resource)))

    def choose():
        ready = [s for s in known if castable(s)]
        if health < me["health"] * 0.45:
            heals = [s for s in ready if any((e["type"] == "HEAL" or e.get("aura") == "PERIODIC_HEAL") for e in s["effects"])
                     and s.get("target_type") in ("SELF", "ALLY") and not any(d[0] == s["spell_id"] and d[4] > now for d in dots)]
            if heals:
                return max(heals, key=lambda s: sum(value(e, s, me, level) * (1 if e["type"] == "HEAL" else s["duration_ms"] // e["period_ms"]) for e in s["effects"]
                                                    if e["type"] == "HEAL" or e.get("aura") == "PERIODIC_HEAL") / max(GCD_MS, s.get("cast_time_ms", 0)))
        for s in ready:  # shields and short boosts, when there is fight left for them
            auras = {e.get("aura"): e.get("base_points", 0) for e in s["effects"]}
            if "ABSORB" in auras and shield <= 0 and enemy > enemy_max * 0.3 and s.get("target_type") in ("SELF", "ALLY"):
                return s
            if s in long_buffs or "NEGATIVE" in s.get("attributes", []) or enemy < enemy_max * 0.5:
                continue
            if s.get("target_type") == "SELF" and (auras.get("MOD_DAMAGE_DONE_PCT", 0) > 0 or auras.get("MOD_HASTE_PCT", 0) > 0) and s.get("cooldown_ms"):
                return s
        best, best_rate = None, 0.0
        for s in ready:
            finisher = any(e["type"] == "SPEND_SECONDARY" for e in s["effects"])
            total = damage_of(s)
            if finisher and secondary < 4 and total < enemy:
                continue
            total = min(total, max(enemy, 1))
            rate = total / max(GCD_MS if s.get("gcd_ms", 1500) else 100, s.get("cast_time_ms", 0))
            if any(e["type"] == "ADD_SECONDARY" for e in s["effects"]):
                rate *= 1.4
            if kind in ("RAGE", "ENERGY", "FOCUS") and cost(s):
                rate *= 0.5 + 0.5 * total / cost(s) / max(1e-6, max((damage_of(o) / cost(o) for o in ready if cost(o)), default=1))
            if kind == "MANA" and cost(s):  # the mana has to last until the creature falls
                rate *= min(1.0, resource / (max(1.0, enemy / max(total, 1)) * cost(s)))
            if rate > best_rate:
                best, best_rate = s, rate
        return best

    while now < MAX_MS:
        haste = 1 + (buffs["haste"] + sum(v for k, v, end in temp if k == "haste" and end > now)) / 100
        dt = STEP_MS / 1000
        if kind == "ENERGY":
            resource = min(cap, resource + 10 * dt * (1.1 if class_id == 10 else 1))
        elif kind == "FOCUS":
            resource = min(cap, resource + 5 * dt)
        elif kind == "MANA":
            resource = min(cap, resource + me["base_mana"] * 0.02 / 2 * dt)
        for d in dots:
            while d[3] <= now and d[3] <= d[4]:
                d[3] += d[5]
                if d[1] in ("PERIODIC_DAMAGE", "PERIODIC_LEECH"):
                    dealt = d[2] * hit_multiplier(d[6])
                    enemy -= dealt
                    if d[1] == "PERIODIC_LEECH":
                        health = min(me["health"], health + dealt)
                elif d[1] == "PERIODIC_HEAL":
                    health = min(me["health"], health + d[2])
                else:
                    resource = min(cap, resource + d[2])
        if pending and now >= busy_until:
            apply(pending)
            pending = None
        if not pending and now >= gcd_until and enemy > 0:
            s = choose()
            if s:
                gcd_until = now + (GCD_MS if s.get("gcd_ms", 1500) else 200)
                if s.get("cast_time_ms"):
                    pending, busy_until = s, now + s["cast_time_ms"] / haste
                    gcd_until = max(gcd_until, busy_until)
                else:
                    apply(s)
        weapon = me["weapon"]
        if weapon and now >= swing_at and (me["ranged"] or distance <= 1.8):
            speed = weapon["weapon_speed_ms"] / haste
            swing_at = now + speed
            average = (weapon["damage_min"] + weapon["damage_max"]) / 2 + me["ap"] / 14 * weapon["weapon_speed_ms"] / 1000
            enemy -= average * 0.95 * 0.90 * (1 + me["crit"] / 100) * hit_multiplier(True)
            if kind == "RAGE":
                resource = min(cap, resource + 2.5 * weapon["weapon_speed_ms"] / 1000)
        if enemy <= 0:
            return {"seconds": max(now, 1000) / 1000, "left": max(0.0, health / me["health"]), "resource": resource / cap}
        if now >= held_until:
            if distance > MELEE_START:
                rooted = 0.55 if now < slow_until else 1.0
                distance = max(MELEE_START, distance - CREATURE_SPEED * rooted * dt)
            elif now >= enemy_swing_at:
                enemy_swing_at = now + 2000
                armor = me["armor"] * (1 + buffs["armor"] / 100)
                hit = enemy_hit * ABILITY_DAMAGE * (1 - me["avoid"] / 100) * 1.05 * (1 - reduction(armor, creature_level))
                hit *= 1 + (buffs["taken"] + sum(v for k, v, end in temp if k == "taken" and end > now)) / 100
                hit *= 1 + sum(v for k, v, end in debuff if k == "weak" and end > now) / 100
                soaked = min(shield, hit)
                shield -= soaked
                health -= hit - soaked
                if kind == "RAGE":
                    resource = min(cap, resource + min(15, math.ceil(50 * hit / me["health"])))
                if health <= 0:
                    return None
        now += STEP_MS
    return None


def xp_to_next():
    return {r["level"]: r["xp_to_next"] for r in load("s04_experience/player_xp_for_level.json")["levels"]}


def hours(results):
    """Hours from 1 to 60 of an average class."""
    total = 0.0
    for level, xp in xp_to_next().items():
        if level >= 60:
            continue
        fights = [r for r in (results[c, level] for c in CLASSES) if r]
        seconds = sum(f["seconds"] for f in fights) / len(fights)
        rest = sum(max(0.0, 0.75 - f["left"]) for f in fights) / len(fights) * 40  # seconds eating or drinking per fight
        cycle = seconds + rest + KILL_OVERHEAD_S
        kills = xp * (1 - QUEST_XP_SHARE + QUEST_XP_SHARE * QUEST_KILL_SHARE) / (45 + 5 * level)
        total += kills * cycle * (1 + QUEST_XP_PER_HOUR_FACTOR * QUEST_XP_SHARE * (1 - QUEST_KILL_SHARE))
    return total / 3600


def problems(results):
    out = []
    for (class_id, level), r in results.items():
        if r is None:
            out.append(f"{CLASSES[class_id]} de nivel {level}: pierde contra una criatura de su nivel")
        elif r["left"] < MIN_HEALTH_LEFT:
            out.append(f"{CLASSES[class_id]} de nivel {level}: gana con solo un {r['left']:.0%} de salud")
    for level in range(1, 61):
        times = {c: results[c, level]["seconds"] for c in CLASSES if results[c, level]}
        if times and max(times.values()) > MAX_SPEED_RATIO * min(times.values()):
            slow, fast = max(times, key=times.get), min(times, key=times.get)
            out.append(f"nivel {level}: {CLASSES[slow]} ({times[slow]:.0f} s) tarda más del doble que {CLASSES[fast]} ({times[fast]:.0f} s)")
    return out


def main():
    sys.stdout.reconfigure(encoding="utf-8")
    results = {(c, level): fight(c, level) for c in CLASSES for level in range(1, 61)}
    if "--check" not in sys.argv:
        levels = range(1, 61) if "--full" in sys.argv else (1, 5, 10, 15, 20, 25, 30, 35, 40, 45, 50, 55, 60)
        print("segundos por muerte / % de salud que queda")
        print("clase      " + "".join(f"{level:>8}" for level in levels))
        for c, name in CLASSES.items():
            cells = [results[c, level] for level in levels]
            print(f"{name:<11}" + "".join(f"{r['seconds']:>4.0f}/{r['left'] * 100:<3.0f}" if r else "    cae " for r in cells))
        if all(results.values()):
            print(f"horas estimadas del 1 al 60: {hours(results):.0f}")
    bad = problems(results)
    for line in bad:
        print("ERROR " + line)
    if not bad:
        print("equilibrio: correcto")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
