"""Comprueba el contenido del juego (server/data): referencias, ids, textos,
iconos, economía y las condiciones de S3 (odd/tasks/juego-completo.md).

    python tools/content/check.py                  errores (salida 1) y huecos de misiones (aviso)
    python tools/content/check.py --strict-quests  los huecos de misiones también cuentan como error
    python tools/content/check.py --icons DIR      carpeta client/assets de otra copia del repositorio

Un ERROR es algo roto que el jugador se encontraría. Un HUECO es sitio donde
faltan misiones. Cada comprobación es una función que recibe el contenido
(`Content`) y devuelve sus problemas en texto.
"""
import argparse
import json
import sys
from collections import Counter, defaultdict
from functools import cached_property
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from zones import CAPITALS, START_ZONES, ZONES, base_entry  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
MAX_LEVEL = 60
SIDES = {"SEAL": "Sello", "VEIL": "Velo"}
RACES_OF = {"SEAL": (1, 2, 3, 4), "VEIL": (5, 6, 7, 8)}
RANK_XP = {0: 1, 1: 2, 2: 3, 3: 5, 4: 2}
QUEST_XP_SHARE = 0.70        # S3: quests and the kills they ask for, per bracket of 10 levels
KILLS_PER_COLLECTED = 2      # a quest item usually takes this many kills
GEAR_STEP = 5                # levels a slot can wait for a better piece
LEARN_STEP = 5               # levels without anything new to learn
TRAINING_SHARE = 0.40        # training costs at most this share of what a bracket gives
INERT = {"SUMMON", "SCRIPT", "STANCE", "DETECT_STEALTH"}  # the server does not do them (SpellBook::validate refuses to start)
HEARTHSTONE_EFFECT = 1       # the pilgrim's badge: 17 does it, it is not a spell


class Content:
    """Every content file, each one joined with the files of its folder, like ContentStore::load_merged."""

    def __init__(self, data=ROOT / "server/data", assets=ROOT / "client/assets"):
        self.data, self.assets = Path(data), Path(assets)

    def load(self, path):
        base = self.data / path
        if not base.exists():
            return {}
        out = json.loads(base.read_text(encoding="utf-8"))
        folder = base.with_suffix("")
        for extra in sorted(folder.glob("*.json")) if folder.is_dir() else []:
            merge(out, json.loads(extra.read_text(encoding="utf-8")))
        return out

    def load_folder(self, path):
        out = {}
        for file in sorted((self.data / path).glob("*.json")):
            merge(out, json.loads(file.read_text(encoding="utf-8")))
        return out

    @cached_property
    def creature_rows(self):
        return self.load("s08_creatures/creature_templates.json").get("templates", [])

    @cached_property
    def creatures(self):
        return {c["entry"]: c for c in self.creature_rows}

    @cached_property
    def item_rows(self):
        return self.load("s09_items/items.json").get("items", [])

    @cached_property
    def items(self):
        return {i["entry"]: i for i in self.item_rows}

    @cached_property
    def item_texts(self):
        return self.load("s09_items/item_texts.es-ES.json").get("items", {})

    @cached_property
    def spell_rows(self):
        return self.load_folder("s06_spells/spells").get("spells", [])

    @cached_property
    def spells(self):
        return {s["spell_id"]: s for s in self.spell_rows}

    @cached_property
    def talents(self):
        return self.load_folder("s06_spells/spells").get("talents", [])

    @cached_property
    def spell_texts(self):
        return self.load("s06_spells/texts_es.json")

    @cached_property
    def trainers(self):
        return self.load("s06_spells/trainers.json").get("trainers", [])

    @cached_property
    def loot_rows(self):
        """With what the quests add to the tables of other files ("additions")."""
        data = self.load_folder("s12_loot")
        extra = defaultdict(list)
        for a in data.get("additions", []):
            extra[a["loot_id"]] += a["entries"]
        return [{**t, "entries": t["entries"] + extra.get(t["loot_id"], [])} for t in data.get("tables", [])]

    @cached_property
    def additions(self):
        return self.load_folder("s12_loot").get("additions", [])

    @cached_property
    def marks(self):
        """{key of the place: names of its marks}."""
        plans = {f.stem: set(json.loads(f.read_text(encoding="utf-8"))["marks"]) for f in (self.data / "s22_worldgen/structures").glob("*.json")}
        places = self.load("s22_worldgen/places.json").get("places", [])
        return {p["key"]: plans.get(p.get("plan"), set()) for p in places}

    @cached_property
    def scripts(self):
        """{name of the script: script}, those of the bosses."""
        return {f.stem: json.loads(f.read_text(encoding="utf-8")) for f in sorted((self.data / "s08_creatures/scripts").glob("*.json"))}

    @cached_property
    def spawned(self):
        """Creatures that are somewhere in the world."""
        return {r["entry"] for r in self.spawns.get("fixed", [])} | {e["entry"] for r in self.spawns.get("rules", []) for e in r["entries"]}

    @cached_property
    def loot(self):
        return {t["loot_id"]: t for t in self.loot_rows}

    @cached_property
    def vendors(self):
        return self.load("s11_economy/vendors.json").get("vendors", [])

    @cached_property
    def recipes(self):
        return self.load("s13_professions/recipes.json").get("recipes", [])

    @cached_property
    def node_types(self):
        return self.load("s13_professions/nodes.json").get("node_types", [])

    @cached_property
    def node_rules(self):
        return self.load("s13_professions/nodes.json").get("spawns", {}).get("region_rules", [])

    @cached_property
    def quests(self):
        return self.load("s16_quests/quests.json").get("quests", [])

    @cached_property
    def quest_texts(self):
        return self.load("s16_quests/texts.es-ES.json").get("quests", {})

    @cached_property
    def spawns(self):
        return self.load("s08_creatures/creature_spawns.json")

    @cached_property
    def zone_spawns(self):
        return self.load("s08_creatures/zone_spawns.json")

    @cached_property
    def xp_to_next(self):
        return {r["level"]: r["xp_to_next"] for r in self.load("s04_experience/player_xp_for_level.json").get("levels", [])}

    @cached_property
    def proficiency(self):
        return self.load("s09_items/proficiency.json")

    @cached_property
    def icons(self):
        folder = self.assets / "icons"
        return {p.stem for p in folder.glob("icon.*.png")} if folder.is_dir() else None

    @cached_property
    def sheets(self):
        path = self.assets / "manifest.json"
        return path.read_text(encoding="utf-8") if path.exists() else None


def merge(base, extra):
    for key, value in extra.items():
        if key not in base:
            base[key] = value
        elif isinstance(base[key], list) and isinstance(value, list):
            base[key] = base[key] + value
        elif isinstance(base[key], dict) and isinstance(value, dict):
            merge(base[key], value)


# --- helpers ------------------------------------------------------------------

def creature_side(faction):
    return {"SEAL": "SEAL", "VEIL": "VEIL"}.get(faction)


def zone_of(zone_id):
    return ZONES.get(zone_id) or START_ZONES.get(zone_id) or CAPITALS.get(zone_id)


def zones_of_side(side):
    return {k for k, z in {**ZONES, **START_ZONES}.items() if z["side"] in (side, "DISPUTED")}


def kill_xp(level, rank=0):
    return (45 + 5 * level) * RANK_XP.get(rank, 1)


def reward_items(quest):
    return [r["item"] for key in ("reward_items", "reward_choice") for r in quest.get(key, [])]


def start_items(quest):
    return [r["item"] if isinstance(r, dict) else r for key in ("start_items", "provided_items") for r in quest.get(key, [])]


def expected_loot(c, loot_id, value_of, depth=0):
    """Average value of one roll of a loot table."""
    table, total = c.loot.get(loot_id), 0.0
    if not table or depth > 4:
        return 0.0
    groups = defaultdict(list)
    for e in table["entries"]:
        amount = (e.get("min", 1) + e.get("max", 1)) / 2
        worth = value_of(e["item"]) * amount if "item" in e else expected_loot(c, e["reference"], value_of, depth + 1)
        if e.get("group"):
            groups[e["group"]].append((e.get("chance", 0), worth))
        else:
            total += e.get("chance", 0) / 100_000 * worth
    for rows in groups.values():
        equal = [w for chance, w in rows if not chance]
        rest = max(0.0, 1 - sum(chance for chance, _ in rows) / 100_000)
        total += sum(chance / 100_000 * w for chance, w in rows) + (rest * sum(equal) / len(equal) if equal else 0)
    return total


# --- checks -------------------------------------------------------------------

def check_duplicates(c):
    out = []
    for name, rows, key in (("criatura", c.creature_rows, "entry"), ("objeto", c.item_rows, "entry"), ("hechizo", c.spell_rows, "spell_id"),
                            ("tabla de botín", c.loot_rows, "loot_id"), ("vendedor", c.vendors, "creature_entry"), ("receta", c.recipes, "recipe_id"),
                            ("nodo", c.node_types, "node_type"), ("misión", c.quests, "id"), ("instructor", c.trainers, "trainer_id")):
        out += [f"{name} {i}: id repetido" for i, n in Counter(r[key] for r in rows).items() if n > 1]
    return out


def check_id_ranges(c):
    """New content (the files inside each folder) stays in the ranges of the contract."""
    out = []

    def rows(folder, key):
        for file in sorted((c.data / folder).glob("*.json")):
            yield from json.loads(file.read_text(encoding="utf-8")).get(key, [])

    for r in rows("s08_creatures/creature_templates", "templates"):
        if not (2000 <= r["entry"] <= 6999 or 10100 <= r["entry"] < 15000):
            out.append(f"criatura {r['entry']}: fuera de 2000-6999 y de 10100-14999 (relatos)")
    for r in rows("s09_items/items", "items"):
        if not (2000 <= r["entry"] <= 7999 or 10100 <= r["entry"] < 15000):
            out.append(f"objeto {r['entry']}: fuera de 2000-7999 y de 10100-14999 (relatos)")
    for s in c.spell_rows:
        i, class_id = s["spell_id"], s.get("class_id", 0)
        if class_id and i // 1000 != class_id:
            out.append(f"hechizo {i}: no está en el rango de su clase ({class_id * 1000}-{class_id * 1000 + 999})")
        if not class_id and not s.get("race_id") and i >= 60000 and not 60000 <= i <= 61999:
            out.append(f"hechizo {i}: fuera de 60000-61999")
    for s in c.zone_spawns.get("spawns", []):
        zone = zone_of(s["zone"])
        if zone and 2000 <= s["entry"] <= 2999 and not base_entry(zone) <= s["entry"] < base_entry(zone) + 20:
            out.append(f"aparición de {s['entry']}: no es del rango de la zona {s['zone']}")
    for q in c.quests:
        if q["id"] >= 10000 and not (10100 <= q["id"] < 10900 or 11100 <= q["id"] < 11900 or 20000 <= q["id"] < 25000 or 30100 <= q["id"] < 30900 or 40100 <= q["id"] < 45000):
            out.append(f"misión {q['id']}: fuera de los rangos del contrato")
    return out


def check_creatures(c):
    out = []
    menus = {m["menu_id"] for m in c.load("s08_creatures/gossip_menus.json").get("menus", [])}
    vendors = {v["creature_entry"] for v in c.vendors}
    trainers = {t["trainer_id"] for t in c.trainers}
    for entry, t in c.creatures.items():
        where = f"criatura {entry} ({t.get('name', '')})"
        if not t.get("name"):
            out.append(f"{where}: sin nombre")
        if t["level_min"] > t["level_max"] or t["level_max"] > 63:
            out.append(f"{where}: niveles {t['level_min']}-{t['level_max']}")
        for key, known in (("loot_id", c.loot), ("skinning_loot_id", c.loot), ("vendor_entry", vendors), ("trainer_id", trainers), ("gossip_menu_id", menus)):
            if t.get(key) and t[key] not in known:
                out.append(f"{where}: {key} {t[key]} no existe")
        if "VENDOR" in t.get("npc_flags", []) and not t.get("vendor_entry"):
            out.append(f"{where}: es vendedor y no vende nada")
        for s in t.get("spells", []):
            spell = c.spells.get(s["spell_id"])
            if not spell:
                out.append(f"{where}: hechizo {s['spell_id']} no existe")
            elif s.get("target", "victim") not in ("victim", "random", "self", "lowest_ally"):
                out.append(f"{where}: objetivo de hechizo desconocido '{s['target']}'")
            elif spell.get("target_type") == "ENEMY" and s.get("target", "victim") in ("self", "lowest_ally"):
                out.append(f"{where}: el hechizo {s['spell_id']} es para enemigos y apunta a los suyos")
            elif (spell.get("target_type") == "SELF") != (s.get("target", "victim") == "self"):
                out.append(f"{where}: el hechizo {s['spell_id']} es {spell.get('target_type')} y apunta a '{s.get('target', 'victim')}'")
            elif s["cooldown_ms"] <= 0:
                out.append(f"{where}: hechizo {s['spell_id']} sin recarga")
        if c.sheets and t["sprite_key"].startswith("mob.") and f'"{t["sprite_key"]}"' not in c.sheets:
            out.append(f"{where}: no hay dibujo {t['sprite_key']}")
    return out


def summoned_by(script):
    """Creatures that some action of the script calls, at any depth."""
    if isinstance(script, list):
        return {e for part in script for e in summoned_by(part)}
    if not isinstance(script, dict):
        return set()
    own = {script["entry"]} if script.get("action") == "summon" else set()
    return own.union(*(summoned_by(part) for part in script.values()))


def check_summoned(c):
    """Starting the fight again calls them again: with experience or loot they would be endless."""
    out, callers = [], defaultdict(set)
    for name in {t["script"] for t in c.creature_rows if t.get("script")} & set(c.scripts):
        for entry in summoned_by(c.scripts[name]):
            callers[entry].add(name)
    for entry, names in sorted(callers.items()):
        t = c.creatures.get(entry)
        where = f"criatura {entry}: la invoca el guion {', '.join(sorted(names))}"
        if not t:
            out.append(f"{where} y no existe")
            continue
        missing = {"NO_XP", "NO_LOOT"} - set(t.get("flags_extra", []))
        if missing:
            out.append(f"{where} y le falta {' y '.join(sorted(missing))}")
        if t.get("loot_id") or t.get("skinning_loot_id"):
            out.append(f"{where} y tiene loot_id: su botín va en el jefe")
        elif entry in c.loot:
            out.append(f"{where}: la tabla de botín {entry} sobra")
        if t.get("money_max"):
            out.append(f"{where} y lleva monedas: van en el jefe")
    for q in c.quests:
        out += [f"misión {q['id']}: pide matar a {o['target']}, que solo sale al invocarla un guion"
                for o in q.get("objectives", []) if o["type"] == "kill" and o["target"] in callers]
    return out


def check_anchor(c, where, anchor):
    place, mark = anchor.get("place"), anchor.get("mark")
    if not place or not c.marks:
        return []
    if place not in c.marks:
        return [f"{where}: el lugar {place} no existe"]
    return [f"{where}: {place} no tiene la marca {mark}"] if mark and mark not in c.marks[place] else []


def check_spawns(c):
    out = []
    for r in c.spawns.get("fixed", []):
        if r["entry"] not in c.creatures:
            out.append(f"aparición fija: criatura {r['entry']} no existe")
        out += check_anchor(c, f"aparición fija de {r['entry']}", r["anchor"])
    seen = set()
    for r in c.spawns.get("rules", []):
        if r["rule_id"] in seen:
            out.append(f"regla de aparición {r['rule_id']}: repetida")
        seen.add(r["rule_id"])
        out += check_anchor(c, f"regla de aparición {r['rule_id']}", r["anchor"])
        out += [f"regla de aparición {r.get('rule_id')}: criatura {e['entry']} no existe" for e in r["entries"] if e["entry"] not in c.creatures]
    for s in c.zone_spawns.get("spawns", []):
        where = f"aparición de {s['entry']} en la zona {s['zone']}"
        zone, t = zone_of(s["zone"]), c.creatures.get(s["entry"])
        if not zone:
            out.append(f"{where}: la zona no existe")
        if not t:
            out.append(f"{where}: la criatura no existe")
        if min(s["count"], s["radius"], s["respawn_s"]) <= 0:
            out.append(f"{where}: count, radius y respawn_s tienen que ser mayores que 0")
        if zone and t and (t["level_min"] < zone["min"] or t["level_max"] > zone["max"]):
            out.append(f"{where}: nivel {t['level_min']}-{t['level_max']} fuera de {zone['min']}-{zone['max']}")
        if s["zone"] in CAPITALS and t and not {"CRITTER", "NO_XP"} <= set(t.get("flags_extra", [])):
            out.append(f"{where}: en una capital solo hay animales pacíficos y sin experiencia")
    for n in c.zone_spawns.get("npcs", []):
        if n["entry"] not in c.creatures:
            out.append(f"aparición de PNJ: criatura {n['entry']} no existe")
    return out


def check_loot(c):
    out = [f"botín añadido a {a['loot_id']}: esa tabla no existe" for a in c.additions if a["loot_id"] not in c.loot]
    for t in c.loot_rows:
        where = f"botín {t['loot_id']}"
        if t["source"] == "CREATURE" and t["loot_id"] not in c.creatures:
            out.append(f"{where}: no hay criatura con ese id")
        for e in t["entries"]:
            if "item" in e and e["item"] not in c.items:
                out.append(f"{where}: objeto {e['item']} no existe")
            if "reference" in e and e["reference"] not in c.loot:
                out.append(f"{where}: referencia {e['reference']} no existe")
            if not 0 <= e.get("chance", 0) <= 100_000:
                out.append(f"{where}: probabilidad {e['chance']}")
            if e.get("min", 1) > e.get("max", 1):
                out.append(f"{where}: mínimo mayor que el máximo")
    return out


def check_vendors(c):
    out = []
    for v in c.vendors:
        where = f"vendedor {v['creature_entry']}"
        if "VENDOR" not in c.creatures.get(v["creature_entry"], {}).get("npc_flags", []):
            out.append(f"{where}: la criatura no existe o no es vendedor")
        for i in v["items"]:
            if i["item_entry"] not in c.items:
                out.append(f"{where}: objeto {i['item_entry']} no existe")
    return out


def check_professions(c):
    out = []
    for r in c.recipes:
        for i in [r["result_item"], r.get("tool_item", 0)] + [g["item_id"] for g in r["reagents"]]:
            if i and i not in c.items:
                out.append(f"receta {r['recipe_id']}: objeto {i} no existe")
    types = {n["node_type"] for n in c.node_types}
    for n in c.node_types:
        out += [f"nodo {n['node_type']}: objeto {e['item_id']} no existe" for e in n["loot"] if e["item_id"] not in c.items]
    used = {t for r in c.node_rules for t in r["node_types"]}
    out += [f"reglas de nodos: el tipo {t} no existe" for t in sorted(used - types)]
    out += [f"nodo {t}: no aparece en ninguna región" for t in sorted(types - used)]
    return out


def check_spells(c):
    out = []
    for i, s in c.spells.items():
        where = f"hechizo {i}"
        text = c.spell_texts.get(str(i), {})
        if not text.get("name"):
            out.append(f"{where}: sin nombre")
        if not text.get("description") and s.get("class_id"):
            out.append(f"{where}: sin descripción")
        for e in s["effects"]:
            if e.get("trigger_spell_id") and e["trigger_spell_id"] not in c.spells:
                out.append(f"{where}: lanza el hechizo {e['trigger_spell_id']}, que no existe")
            if e.get("proc_spell_id") and e["proc_spell_id"] not in c.spells:
                out.append(f"{where}: espera al hechizo {e['proc_spell_id']}, que no existe")
            if {e["type"], e.get("aura")} & INERT:
                out.append(f"{where}: usa un efecto que el servidor todavía no hace")
    names = Counter((s.get("class_id"), c.spell_texts.get(str(i), {}).get("name")) for i, s in c.spells.items()
                    if s.get("class_id") and i % 1000 < 900)  # 900+: hidden effects, named after their talent
    out += [f"clase {class_id}: dos hechizos se llaman '{name}'" for (class_id, name), n in names.items() if n > 1 and name]
    for t in c.trainers:
        for s in t.get("spells", []):
            spell = c.spells.get(s["spell_id"])
            if not spell:
                out.append(f"instructor {t['trainer_id']}: hechizo {s['spell_id']} no existe")
            elif s["required_level"] < spell.get("spell_level", 1):
                out.append(f"instructor {t['trainer_id']}: enseña {s['spell_id']} antes de su nivel")
    return out


def check_item_effects(c):
    """What an item does when used is a spell with the id of its use_effect_id (09)."""
    out, used = [], set()
    for i in c.item_rows:
        effect = i.get("use_effect_id", 0)
        if effect in (0, HEARTHSTONE_EFFECT):
            continue
        used.add(effect)
        where, spell = f"objeto {i['entry']}", c.spells.get(effect)
        if not spell:
            out.append(f"{where}: su efecto de uso {effect} no es un hechizo")
            continue
        if spell.get("cast_time_ms"):
            out.append(f"{where}: el hechizo {effect} no es instantáneo, y el objeto se gasta al empezar")
        if "ITEM" not in spell.get("attributes", []):
            out.append(f"{where}: al hechizo {effect} le falta el atributo ITEM")
        if spell.get("target_type", "SELF") not in ("SELF", "ALLY"):
            out.append(f"{where}: el hechizo {effect} necesita un objetivo, y el cliente no lo manda")
    out += [f"hechizo {i}: es de objeto y ningún objeto lo usa" for i, s in c.spells.items() if "ITEM" in s.get("attributes", []) and i not in used]
    return out


def check_talents(c):
    out, slots = [], defaultdict(set)
    for t in c.talents:
        slots[t["class_id"]].add((t["row"], t["column"]))
        if t["spell_id"] not in c.spells:
            out.append(f"talento de la clase {t['class_id']} ({t['row']}, {t['column']}): hechizo {t['spell_id']} no existe")
    for p in c.proficiency.get("classes", []):
        for row in range(6):
            for column in range(3):
                if (row, column) not in slots[p["class_id"]]:
                    out.append(f"clase {p['class_id']}: falta el talento de la fila {row}, columna {column}")
    return out


def check_learning(c):
    """Something new to learn every few levels, in every class."""
    out = []
    for p in c.proficiency.get("classes", []):
        levels = {1, MAX_LEVEL}
        for t in c.trainers:
            if t["class_id"] == p["class_id"]:
                levels |= {s["required_level"] for s in t["spells"]}
        levels |= {10 * (t["row"] + 1) for t in c.talents if t["class_id"] == p["class_id"]}
        levels = sorted(levels)
        out += [f"clase {p['class_id']}: nada que aprender entre el nivel {a} y el {b}" for a, b in zip(levels, levels[1:]) if b - a > LEARN_STEP]
    return out


def check_item_texts(c):
    out = [f"objeto {i}: sin nombre" for i in c.items if not c.item_texts.get(str(i), {}).get("name")]
    names = defaultdict(list)
    for i in c.items:
        names[c.item_texts.get(str(i), {}).get("name")].append(i)
    out += [f"objetos {', '.join(map(str, v))}: se llaman igual ({n})" for n, v in names.items() if n and len(v) > 1 and max(v) >= 2000]
    return out


def check_icons(c):
    if c.icons is None:
        return []
    out = [f"objeto {i}: no hay icono {t.get('icon_key')}" for i, t in c.items.items() if t.get("icon_key") not in c.icons]
    return out + [f"hechizo {i}: no hay icono {s['icon_key']}" for i, s in c.spells.items() if s.get("icon_key") and s["icon_key"] not in c.icons]


def check_quests(c):
    out, ids = [], {q["id"] for q in c.quests}
    zone_items = {e.get("item") for t in c.loot_rows for e in t["entries"]} | {e["item_id"] for n in c.node_types for e in n["loot"]}
    zone_items |= {i["item_entry"] for v in c.vendors for i in v["items"]} | {r["result_item"] for r in c.recipes}
    for q in c.quests:
        where = f"misión {q['id']}"
        for key in ("starter_npc", "ender_npc"):
            if "QUEST_GIVER" not in c.creatures.get(q[key], {}).get("npc_flags", []):
                out.append(f"{where}: {key} {q[key]} no existe o no da misiones")
            elif c.spawned and q[key] not in c.spawned:
                out.append(f"{where}: {key} {q[key]} no está en el mundo")
        for key in ("prev_quest_id", "next_quest_id"):
            if q.get(key) and q[key] not in ids:
                out.append(f"{where}: {key} {q[key]} no existe")
        for i in reward_items(q) + start_items(q):
            if i not in c.items:
                out.append(f"{where}: objeto {i} no existe")
        for o in q.get("objectives", []):
            if o["type"] in ("kill", "talk") and o["target"] not in c.creatures:
                out.append(f"{where}: criatura {o['target']} no existe")
            elif o["type"] in ("kill", "talk") and c.spawned and o["target"] not in c.spawned and not 3100 <= o["target"] < 3900:
                out.append(f"{where}: la criatura {o['target']} no está en el mundo")
            if o["type"] == "talk" and o["target"] in c.creatures and "QUEST_GIVER" not in c.creatures[o["target"]].get("npc_flags", []):
                out.append(f"{where}: con {o['target']} no se puede hablar de misiones (le falta QUEST_GIVER)")
            if o["type"] == "explore" and c.marks and o.get("place") and o["place"] not in c.marks:
                out.append(f"{where}: el lugar {o['place']} no existe")
            if o["type"] == "collect" and o["target"] not in c.items:
                out.append(f"{where}: objeto {o['target']} no existe")
            elif o["type"] == "collect" and o["target"] not in zone_items | set(start_items(q)):
                out.append(f"{where}: el objeto {o['target']} no se consigue en ningún sitio")
        text = c.quest_texts.get(str(q["id"]), {})
        if not all(text.get(k) for k in ("title", "details", "objectives")):
            out.append(f"{where}: faltan textos")
        elif len(text.get("objective_texts", [])) != len(q.get("objectives", [])):
            out.append(f"{where}: tiene que haber un objective_texts por objetivo")
    return out


def check_economy(c):
    """Nothing sells for more than it costs, nor is it made at a profit from bought goods."""
    out, cost = [], {}
    for v in c.vendors:
        for i in v["items"]:
            item = c.items.get(i["item_entry"])
            if not item:
                continue
            price = (i["buy_price"] if i.get("buy_price") is not None else item.get("buy_price", 0)) / max(1, i.get("batch", 1))
            cost[i["item_entry"]] = min(price, cost.get(i["item_entry"], price))
    for i, item in c.items.items():
        if 0 < item.get("buy_price", 0) < item.get("sell_price", 0):
            out.append(f"objeto {i}: se vende por más de lo que se compra")
    for i, price in cost.items():
        if c.items[i].get("sell_price", 0) > price:
            out.append(f"objeto {i}: un vendedor lo da por menos de lo que otro lo paga")
    for _ in range(len(c.recipes) + 1):  # the cheapest way to make each thing only with coins
        changed = False
        for r in c.recipes:
            if all(g["item_id"] in cost for g in r["reagents"]):
                price = sum(cost[g["item_id"]] * g["count"] for g in r["reagents"]) / r.get("result_count", 1)
                if price < cost.get(r["result_item"], 1e18):
                    cost[r["result_item"]], changed = price, True
        if not changed:
            break
    for r in c.recipes:
        i = r["result_item"]
        if i in cost and i in c.items and c.items[i].get("sell_price", 0) > cost[i]:
            out.append(f"receta {r['recipe_id']}: comprar los materiales y vender el resultado da dinero infinito")
    return out


def check_creature_levels(c):
    """S3: enemies of every level, on both sides."""
    out = []
    for side, name in SIDES.items():
        zones, levels = zones_of_side(side), set()
        for s in c.zone_spawns.get("spawns", []):
            t = c.creatures.get(s["entry"])
            if t and s["zone"] in zones and t.get("rank", 0) == 0:
                levels |= set(range(t["level_min"], t["level_max"] + 1))
        out += [f"{name}: no hay criaturas normales de nivel {n}" for n in range(1, MAX_LEVEL + 1) if n not in levels]
    for zone_id, zone in ZONES.items():
        ranks = Counter(c.creatures[s["entry"]].get("rank", 0) for s in c.zone_spawns.get("spawns", []) if s["zone"] == zone_id and s["entry"] in c.creatures)
        if not 6 <= sum(ranks.values()) <= 9 or not ranks[1] or not ranks[2] + ranks[4]:
            out.append(f"zona {zone_id} ({zone['name']}): necesita de 6 a 9 criaturas, con una élite y una rara")
    return out


def obtainable(c):
    """Items that some creature, vendor, recipe, node, battle or quest gives."""
    out = {i["item_entry"] for v in c.vendors for i in v["items"]} | {r["result_item"] for r in c.recipes}
    out |= {e["item_id"] for n in c.node_types for e in n["loot"]} | {i for q in c.quests for i in reward_items(q)}
    seen, todo = set(), [t["loot_id"] for t in c.loot_rows if t["source"] != "REFERENCE"]
    while todo:
        table = todo.pop()
        if table in seen or table not in c.loot:
            continue
        seen.add(table)
        for e in c.loot[table]["entries"]:
            if "item" in e:
                out.add(e["item"])
            else:
                todo.append(e["reference"])
    return out


def check_equipment(c):
    """S3: a piece for every slot, every GEAR_STEP levels, that can really be got."""
    out, reach = [], obtainable(c)
    out += [f"objeto {i}: no se consigue en ningún sitio" for i, t in c.items.items() if i >= 2000 and t["item_class"] in (2, 3) and i not in reach]
    slots = {1: "cabeza", 3: "hombros", 5: "pecho", 6: "cintura", 7: "piernas", 8: "pies", 9: "muñecas", 10: "manos"}
    upgrade = c.proficiency.get("armor_upgrade_level", 40)
    for p in c.proficiency.get("classes", []):
        best_armor = max(a for a in p["armor"] if a != 5)
        later = max(p.get("armor_at_upgrade") or [best_armor])
        levels = defaultdict(set)
        for i, t in c.items.items():
            if i not in reach:
                continue
            level = t.get("required_level", 1)
            if t["item_class"] == 2 and t["item_subclass"] in p["weapons"]:
                levels["arma"].add(level)
            elif t["item_class"] == 3 and t.get("inventory_type") in slots:
                if t["item_subclass"] == (later if level >= upgrade else best_armor):
                    levels[slots[t["inventory_type"]]].add(level)
            elif t["item_class"] == 3 and t.get("inventory_type") in (4, 16):
                levels["capa"].add(level)
        for slot in ["arma", *slots.values()]:
            have = sorted(levels[slot] | {1})
            for a, b in zip(have, have[1:] + [MAX_LEVEL + 1]):
                if b - a > GEAR_STEP and b > 5:
                    out.append(f"clase {p['class_id']}, {slot}: nada nuevo entre el nivel {a} y el {min(b, MAX_LEVEL)}")
    return out


def bracket_income(c, side, low, high):
    """Cornados that the kills of a bracket of levels give (coins and what is sold to a vendor)."""
    zones, rows = zones_of_side(side), []
    for s in c.zone_spawns.get("spawns", []):
        t = c.creatures.get(s["entry"])
        if t and s["zone"] in zones and t.get("rank", 0) == 0 and t["level_max"] >= low and t["level_min"] <= high:
            coins = (t.get("money_min", 0) + t.get("money_max", 0)) / 2
            rows.append(coins + expected_loot(c, t.get("loot_id", 0), lambda i: c.items.get(i, {}).get("sell_price", 0)))
    if not rows:
        return 0
    kills = sum(c.xp_to_next.get(n, 0) * 0.6 / kill_xp(n) for n in range(low, high + 1))
    return kills * sum(rows) / len(rows)


def check_affordable(c):
    """Training must not eat what a level bracket gives."""
    out = []
    for t in c.trainers:
        for low in range(1, MAX_LEVEL, 10):
            high = min(low + 9, MAX_LEVEL - 1)
            price = sum(s["cost_copper"] for s in t.get("spells", []) if low <= s["required_level"] <= high)
            for side, name in SIDES.items():
                income = bracket_income(c, side, low, high)
                if t.get("class_id") and price > TRAINING_SHARE * income:
                    out.append(f"clase {t['class_id']}, niveles {low}-{high} ({name}): entrenar cuesta {price} y se ganan {income:.0f}")
    return out


def quest_xp(c, side, low, high):
    """Experience of the quests of one side in a bracket, with the kills they ask for."""
    total = 0
    for q in c.quests:
        if not low <= q["quest_level"] <= high or q.get("repeat") not in (None, "none", 0, False):
            continue
        if q.get("faction_side", "none").upper() not in (side, "NONE", "BOTH", "ANY"):
            continue
        races = q.get("allowed_races")
        share = 1 / 4 if races and len(races) == 1 else 1  # one quest line per race: each player does one
        xp = q.get("reward_xp", 0)
        for o in q.get("objectives", []):
            if o["type"] == "kill" and o["target"] in c.creatures:
                xp += o["count"] * kill_xp(q["quest_level"], c.creatures[o["target"]].get("rank", 0))
            elif o["type"] == "collect":
                xp += o["count"] * KILLS_PER_COLLECTED * kill_xp(q["quest_level"])
        total += xp * share
    return total


def quest_gaps(c):
    out = []
    for side, name in SIDES.items():
        for low in range(1, MAX_LEVEL, 10):
            high = min(low + 9, MAX_LEVEL - 1)
            need = QUEST_XP_SHARE * sum(c.xp_to_next.get(n, 0) for n in range(low, high + 1))
            have = quest_xp(c, side, low, high)
            if have < need:
                numbers = f"{have:,.0f} de los {need:,.0f}".replace(",", ".")
                out.append(f"{name}, niveles {low}-{high}: las misiones y sus muertes dan {numbers} de experiencia que hacen falta")
    given = {zone for zone in ZONES if any(q["id"] // 100 in (200 + zone, 400 + zone) for q in c.quests)}
    out += [f"zona {i} ({z['name']}): sin misiones" for i, z in ZONES.items() if i not in given]
    # A zone has to last: enough quests for whoever is of its side.
    for zones, first, least in ((ZONES, 200, 40), (START_ZONES, 100, 25)):
        for i, z in zones.items():
            for side in SIDES:
                if z["side"] not in (side, "DISPUTED"):
                    continue
                many = sum(q["id"] // 100 in (first + i, 400 + i) and q.get("faction_side", "none").upper() in (side, "NONE", "BOTH", "ANY") for q in c.quests)
                wanted = 20 if z["side"] == "DISPUTED" else least
                if many < wanted:
                    out.append(f"zona {i} ({z['name']}), {side}: {many} misiones de {wanted}")
    return out


CHECKS = (check_duplicates, check_id_ranges, check_creatures, check_summoned, check_spawns, check_loot, check_vendors, check_professions, check_spells, check_item_effects, check_talents,
          check_learning, check_item_texts, check_icons, check_quests, check_economy, check_creature_levels, check_equipment, check_affordable)


def find_errors(c):
    return [problem for check in CHECKS for problem in check(c)]


def main(argv=None):
    parser = argparse.ArgumentParser(description="Comprueba el contenido de server/data")
    parser.add_argument("--data", default=ROOT / "server/data")
    parser.add_argument("--icons", default=ROOT / "client/assets", help="carpeta client/assets con icons/ y manifest.json")
    parser.add_argument("--strict-quests", action="store_true")
    args = parser.parse_args(argv)
    sys.stdout.reconfigure(encoding="utf-8")
    content = Content(args.data, args.icons)
    errors, gaps = find_errors(content), quest_gaps(content)
    for e in errors:
        print("ERROR " + e)
    for g in gaps:
        print("HUECO " + g)
    if content.icons is None:
        print("aviso: no hay iconos en " + str(args.icons) + "; no se han comprobado")
    print(f"{len(content.creatures)} criaturas, {len(content.items)} objetos, {len(content.spells)} hechizos, {len(content.loot)} tablas de botín, "
          f"{len(content.quests)} misiones: {len(errors)} errores y {len(gaps)} huecos de misiones")
    return 1 if errors or (args.strict_quests and gaps) else 0


if __name__ == "__main__":
    sys.exit(main())
