"""Turns the stories of each zone (tools/content/relatos/zona_<id>.json) into data of the engine.

    python tools/content/relatos.py             writes the zona_<id>.json files of server/data
    python tools/content/relatos.py --check     fails if they are out of date
    python tools/content/relatos.py --only 20   only looks for mistakes in those zones, and writes nothing
    python tools/content/relatos.py --info 20   what there is in a zone: places, free marks, creatures, people and quests

A story file only says what the player sees; ids, experience, coins, loot tables
and the stats of the creatures are worked out here. The format is in
tools/content/relatos/README.md. The order inside a file gives the ids: add new
things at the end of their list once the game is released.
"""
import copy
import json
import math
import sys
from collections import defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from zones import START_ZONES, ZONES, base_entry  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
DATA = ROOT / "server/data"
STORIES = Path(__file__).resolve().parent / "relatos"
QUEST, PERSON, NAMED, ITEM = 40000, 10000, 60, 10000  # + 100 x zone; the named enemies from the 60th on
KINDS = {"kill": "kill", "collect": "collect", "explore": "explore", "talk": "talk"}
# Median experience and coins of a quest at some levels; in between, a straight line.
XP = [(1, 200), (2, 600), (3, 950), (5, 1300), (8, 1700), (10, 2000), (12, 2600), (15, 3600), (20, 6200), (25, 8800), (30, 12000), (35, 14200), (40, 16200),
      (50, 20000), (60, 21000)]
COINS = [(1, 50), (5, 200), (10, 380), (20, 720), (30, 1250), (40, 1950), (50, 2400), (60, 2900)]
WORTH = {"talk": .6, "explore": .8, "collect": 1.0, "kill": 1.0}
STANDING = {"seal": 9, "veil": 10}
RACE_SIDE = lambda race: "seal" if race <= 4 else "veil"
SPRITES = {"guard", "villager", "banker", "innkeeper", "trainer", "profession_trainer", "vendor", "flight_master"}


class Bad(Exception):
    pass


def load(path):
    return json.loads(Path(path).read_text(encoding="utf-8"))


def along(table, level):
    for (a, va), (b, vb) in zip(table, table[1:]):
        if a <= level <= b:
            return va + (vb - va) * (level - a) / (b - a)
    return table[-1][1]


class World:
    """What was there before the stories."""

    def __init__(self):
        own = lambda f: not f.stem.startswith("zona_")
        rows = lambda folder, key: [r for f in sorted((DATA / folder).glob("*.json")) if own(f) for r in load(f).get(key, [])]
        self.creatures = {t["entry"]: t for t in rows("s08_creatures/creature_templates", "templates")}
        loose = load(DATA / "s08_creatures/creature_templates.json")     # the first ones
        self.creatures |= {t["entry"]: t for rows in loose.values() if isinstance(rows, list) for t in rows}
        self.fixed = rows("s08_creatures/creature_spawns", "fixed")
        self.spawns = [s for s in load(DATA / "s08_creatures/zone_spawns.json")["spawns"]]
        self.loot = {t["loot_id"]: t for t in rows("s12_loot", "tables")}
        self.items = {i["entry"]: i for i in rows("s09_items/items", "items")}
        self.quests = {q["id"]: q for q in rows("s16_quests/quests", "quests")}
        self.item_names, self.texts = {}, {}
        for f in sorted((DATA / "s09_items/item_texts.es-ES").glob("*.json")):
            if own(f):
                self.item_names.update(load(f).get("items", {}))
        for f in sorted((DATA / "s16_quests/texts.es-ES").glob("*.json")):
            if own(f):
                self.texts.update(load(f).get("quests", {}))
        regions = load(Path(__file__).resolve().parent / "regions.json")
        self.level = {r["id"]: r["level"] for r in regions["regions"]}
        self.zone_of_place = {p["key"]: p["zone"] for p in regions["places"]}
        self.region = {p["key"]: p["region"] for p in regions["places"]}
        placed = load(DATA / "s22_worldgen/places.json")["places"]
        self.places = {p["key"]: p for p in placed}
        plans = {}
        self.marks = {}
        for p in placed:
            plan = plans.setdefault(p["plan"], load(DATA / f"s22_worldgen/structures/{p['plan']}.json"))
            self.marks[p["key"]] = plan["marks"]
        self.taken = {(r["anchor"].get("place"), r["anchor"].get("mark")) for r in self.fixed if not r.get("dx") and not r.get("dy")}
        for r in load(DATA / "s08_creatures/creature_spawns.json")["fixed"]:  # inns, post houses...: in every place of a kind
            for key, p in self.places.items():
                if r["anchor"].get("poi", "").lower() == p["kind"]:
                    self.taken.add((key, r["anchor"].get("mark")))
        self.icons = {p.stem for p in (ROOT / "client/assets/icons").glob("icon.*.png")}


def zone_side(zone):
    return {"SEAL": "seal", "VEIL": "veil"}.get((ZONES.get(zone) or START_ZONES[zone])["side"], "any")


class Story:
    def __init__(self, world, data, others):
        self.w, self.d, self.zone, self.others = world, data, data["zone"], others
        self.creatures = {c["key"]: base_entry(ZONES[self.zone]) + i for i, c in enumerate(data.get("creatures", []))}
        self.people = {n["key"]: PERSON + 100 * self.zone + i for i, n in enumerate(data.get("npcs", []))}
        self.named = {n["key"]: PERSON + 100 * self.zone + NAMED + i for i, n in enumerate(data.get("enemies", []))}
        self.items = {n["key"]: ITEM + 100 * self.zone + i for i, n in enumerate(data.get("items", []))}
        self.quests = {n["key"]: QUEST + 100 * self.zone + 1 + i for i, n in enumerate(data["quests"])}
        if len(self.people) > NAMED or len(self.named) > 100 - NAMED or len(self.quests) > 99 or len(self.creatures) > 9:
            raise Bad("demasiados personajes, enemigos, criaturas o misiones")
        for kind in ("creatures", "npcs", "enemies", "items", "quests"):
            keys = [n["key"] for n in data.get(kind, [])]
            for k in {k for k in keys if keys.count(k) > 1}:
                raise Bad(f"{kind}: clave repetida {k}")

    def creature(self, name):
        """The id of a creature, a person or a named enemy: a key of this file or a number of the game."""
        for own in (self.creatures, self.named, self.people):
            if name in own:
                return own[name]
        if isinstance(name, int) and name in self.w.creatures:
            return name
        raise Bad(f"no existe la criatura o el personaje {name}")

    def anchor(self, at, who):
        place, mark = at
        if place not in self.w.marks:
            raise Bad(f"{who}: no existe el lugar {place}")
        if mark not in self.w.marks[place]:
            raise Bad(f"{who}: {place} no tiene la marca {mark}; tiene {', '.join(sorted(self.w.marks[place]))}")
        if (place, mark) in self.w.taken:
            raise Bad(f"{who}: en {place}/{mark} ya hay alguien")
        self.w.taken.add((place, mark))
        return {"place": place, "mark": mark}

    def keep_the_peace(self, template, enemy):
        """You can talk to who gives the quest without its enemy jumping on you (it sees 6 tiles, walks 3 and you stand at 3)."""
        marks = self.w.marks[enemy["at"][0]]
        gap = min((math.dist(marks[enemy["at"][1]], marks[n["at"][1]]) for n in self.d.get("npcs", []) if n["at"][0] == enemy["at"][0]), default=99)
        if gap < 8.5:
            template["ai_type"] = "DEFENSIVE"
        elif gap < 12:
            template["aggro_radius_override"] = 2.5

    def like(self, row, entry):
        """A creature with the body of another one: same stats and abilities, its own name, levels and loot."""
        model = self.w.creatures.get(row["like"])
        if not model or model.get("faction") != "HOSTILE":
            raise Bad(f"{row['key']}: like {row['like']} no es un enemigo del juego")
        out = copy.deepcopy(model)
        low, high = row["levels"] if "levels" in row else (row["level"], row["level"])
        scale = ((low + high) / (model["level_min"] + model["level_max"])) ** 1.4
        out.update(entry=entry, name=row["name"], level_min=low, level_max=high)
        for key in ("subname", "script"):
            out.pop(key, None)
        if row.get("subname"):
            out["subname"] = row["subname"]
        for key in ("money_min", "money_max"):
            if key in out:
                out[key] = max(1, round(out[key] * scale))
        for key in ("sprite_key", "rank", "health_mod", "damage_mod", "type", "family"):
            if key in row:
                out[key] = row[key]
        if "assist_group" in out:
            out["assist_group"] = entry
        table = self.w.loot.get(model.get("loot_id", 0))
        if table:
            out["loot_id"] = entry
            keep = [copy.deepcopy(e) for e in table["entries"] if not e.get("quest")]
            for e in keep:  # the rare pieces are those of this zone
                if 10300 <= e.get("reference", 0) < 10400 and self.zone in ZONES:
                    e["reference"] = 10300 + ZONES[self.zone]["order"]
            self.tables[entry] = {"loot_id": entry, "source": "CREATURE", "comment": row["name"], "entries": keep}
        return out

    def build(self):
        d, w, zone = self.d, self.w, self.zone
        info = ZONES.get(zone) or START_ZONES[zone]
        self.tables, additions = {}, defaultdict(list)
        templates, fixed, spawns, items, names, quests, texts, greetings = [], [], [], [], {}, [], {}, {}
        for c in d.get("creatures", []):
            if not (info["min"] <= c["levels"][0] <= c["levels"][1] <= info["max"]):
                raise Bad(f"{c['key']}: niveles fuera de la zona")
            t = self.like(c, self.creatures[c["key"]])
            templates.append(t)
            spawns.append({"entry": t["entry"], "zone": zone, "count": 12, "radius": 20, "respawn_s": {1: 480, 4: 3600}.get(t.get("rank", 0), 180)})
        for n in d.get("npcs", []):
            race, body = n["race"], n.get("body", 0)
            side = n.get("side") or RACE_SIDE(race)
            role = n.get("look", "villager")
            if role not in SPRITES:
                raise Bad(f"{n['key']}: look {role}; valen {', '.join(sorted(SPRITES))}")
            entry = self.people[n["key"]]
            shade = lambda k, many: (entry * 7 + k * 13 + entry // 100) % many
            tail = {"seal": "seal", "veil": "veil"}.get(side, "neutral")
            sprite = f"npc/{role}_{tail}"
            if sprite in ("npc/villager_veil", "npc/villager_neutral"):
                sprite = f"npc/vendor_{tail}"
            row = {"entry": entry, "name": n["name"], "subname": n["subname"], "level_min": min(60, info["max"] + 2), "level_max": min(60, info["max"] + 2),
                   "faction": {"seal": "SEAL", "veil": "VEIL"}.get(side, "NEUTRAL_PASSIVE"), "type": "HUMANOID", "ai_type": "DEFENSIVE", "npc_flags": ["QUEST_GIVER"],
                   "flags_extra": ["CIVILIAN", "NO_XP", "NO_LOOT"], "sprite_key": sprite, "race_id": race,
                   "appearance": {"body_type": body, "skin_tone": shade(1, 3), "head": shade(2, 2), "hair_style": 1 + shade(3, 5), "hair_color": shade(4, 5),
                                  "beard": 0 if body else shade(5, 3)}}
            if not row["subname"]:
                row.pop("subname")
            templates.append(row)
            fixed.append({"entry": entry, "anchor": self.anchor(n["at"], n["key"])})
            greetings[str(entry)] = n["greeting"]
        for n in d.get("enemies", []):
            t = self.like(n, self.named[n["key"]])
            t.setdefault("wander_radius", 3)
            t.pop("skinnable", None), t.pop("skinning_loot_id", None)
            self.keep_the_peace(t, n)
            templates.append(t)
            fixed.append({"entry": t["entry"], "anchor": self.anchor(n["at"], n["key"])})
        for i in d.get("items", []):
            if w.icons and i["icon"] not in w.icons:
                raise Bad(f"{i['key']}: no hay icono {i['icon']}")
            items.append({"entry": self.items[i["key"]], "item_class": 7, "item_subclass": 0, "quality": 1, "item_level": 1, "bonding": 4, "stack_size": 20,
                          "buy_price": 0, "sell_price": 0, "icon_key": i["icon"]})
            names[str(self.items[i["key"]])] = {"name": i["name"], "description": i["text"]}
        choices = sorted((q["quest_level"], q["id"], q["reward_choice"]) for q in w.quests.values() if len(q.get("reward_choice", [])) >= 3)
        after = defaultdict(list)
        for q in d["quests"]:
            side = q.get("side") or zone_side(zone)
            where, number = f"misión {q['key']}", self.quests[q["key"]]
            level = q["level"]
            if not info["min"] <= level <= info["max"]:
                raise Bad(f"{where}: nivel {level} fuera de la zona ({info['min']}-{info['max']})")
            giver, ender = self.creature(q["from"]), self.creature(q.get("to", q["from"]))
            for who in (giver, ender):
                self.check_side(who, side, where)
            row = {"id": number, "quest_level": level, "min_level": max(1, level - 3), "faction_side": side, "starter_npc": giver, "ender_npc": ender}
            if "after" in q:
                before = q["after"]
                row["prev_quest_id"] = self.quests.get(before, before)
                if row["prev_quest_id"] not in w.quests and before not in self.quests:
                    raise Bad(f"{where}: after {before} no existe")
                after[row["prev_quest_id"]].append(row)
            row["objectives"], labels, worth = [], [], 0.0
            given = [self.item(g, where) for g in q.get("give", [])]
            for o in q["do"]:
                kind, target, count, label = o[:4]
                more = o[4] if len(o) > 4 else {}
                worth = max(worth, WORTH[KINDS[kind]])
                labels.append(label)
                if kind == "explore":
                    if target not in w.marks:
                        raise Bad(f"{where}: no existe el lugar {target}")
                    row["objectives"].append({"type": kind, "place": target, "count": 1})
                elif kind == "collect":
                    item = self.item(target, where)
                    row["objectives"].append({"type": kind, "target": item, "count": count})
                    if not more.get("from") and item not in given:
                        raise Bad(f"{where}: nadie suelta {target} (from) ni se da al empezar (give)")
                    for source in more.get("from", []):
                        entry = self.creature(source)
                        t = next((t for t in templates if t["entry"] == entry), None) or w.creatures[entry]
                        if not t.get("loot_id"):
                            raise Bad(f"{where}: {source} no lleva botín")
                        additions[t["loot_id"]].append({"item": item, "chance": int(1000 * more.get("chance", 100)), "quest": number})
                else:
                    entry = self.creature(target)
                    if kind == "talk":
                        self.check_side(entry, side, where)
                    row["objectives"].append({"type": kind, "target": entry, "count": count})
            if given:
                row["start_items"] = [{"item": g, "count": next((o["count"] for o in row["objectives"] if o.get("target") == g), 1)} for g in given]
            size = worth * (1 + .12 * (len(q["do"]) - 1)) * (1.4 if q.get("choice") else 1)
            row["reward_xp"], row["reward_money"] = int(along(XP, level) * size) // 10 * 10, int(along(COINS, level) * size) // 5 * 5
            if q.get("choice"):
                near = [c for c in choices if self.usable(c, side)]
                row["reward_choice"] = min(near, key=lambda c: (abs(c[0] - level), c[0] > level, (c[1] + number) % 7))[2]
            standing = [(STANDING[side], 100)] if side in STANDING else [(9, 50), (10, 50)]
            race = self.race_of(giver)
            if side in STANDING and race and RACE_SIDE(race) == side:
                standing.append((race, 100))
            row["reward_reputation"] = [{"faction_id": f, "value": v} for f, v in standing]
            quests.append(row)
            for key in ("title", "details", "objectives", "completion"):
                if not q.get(key):
                    raise Bad(f"{where}: falta {key}")
            texts[str(number)] = {**{k: q[k] for k in ("title", "details", "objectives", "completion")}, "objective_texts": labels}
        for number, following in after.items():  # one after another: the same person offers the next one at once
            row = next((q for q in quests if q["id"] == number), None)
            if row and len(following) == 1 and following[0]["starter_npc"] == row["ender_npc"]:
                row["next_quest_id"] = following[0]["id"]
        sellers = []
        if d.get("vendors"):
            near = min((z for z in ZONES if z < 42 and ZONES[z]["side"] == info["side"] or z == 30 and info["side"] == "DISPUTED"),
                       key=lambda z: abs(ZONES[z]["min"] - info["min"]))
            stock = min((z for z in ZONES if z < 42), key=lambda z: abs(ZONES[z]["min"] - info["min"]))
            places = [f"town_{zone}"] if f"town_{zone}" in w.places else [f"camp_{zone}_seal", f"camp_{zone}_veil"]
            for i, ((name, subname), mark) in enumerate(zip(d["vendors"], ("vendor", "supplies"))):
                model = copy.deepcopy(w.creatures[base_entry(ZONES[near]) + 17 + i])
                entry = base_entry(info) + 17 + i
                # Weapons and armour: its own list (items.py). Provisions: those of a zone of its level.
                model.update(entry=entry, name=name, subname=subname, vendor_entry=entry if i == 0 else base_entry(ZONES[stock]) + 18)
                model["level_min"] = model["level_max"] = info["max"]
                templates.append(model)
                sellers += [{"entry": entry, "place": place, "mark": mark} for place in places]
        note = f"Generado por tools/content/relatos.py a partir de tools/content/relatos/zona_{zone}.json: no lo edites a mano."
        for t in self.tables.values():
            t["entries"] += additions.pop(t["loot_id"], [])
        out = {
            "s08_creatures/creature_templates": {"templates": templates}, "s08_creatures/creature_spawns": {"fixed": fixed},
            "s09_items/items": {"items": items}, "s09_items/item_texts.es-ES": {"items": names},
            "s12_loot": {"tables": list(self.tables.values()), "additions": [{"loot_id": k, "entries": v} for k, v in additions.items()]},
            "s16_quests/quests": {"quests": quests}, "s16_quests/texts.es-ES": {"greetings": greetings, "quests": texts},
        }
        self.spawns, self.sellers = spawns, sellers
        return {folder: {"notes": note, **rows} for folder, rows in out.items() if any(rows.values())}

    def usable(self, choice, side):
        return self.w.quests[choice[1]]["faction_side"] in (side, "any") or side == "any"

    def item(self, name, where):
        if name in self.items:
            return self.items[name]
        if isinstance(name, int) and name in self.w.items:
            return name
        raise Bad(f"{where}: no existe el objeto {name}")

    def race_of(self, entry):
        own = next((n for n in self.d.get("npcs", []) if self.people[n["key"]] == entry), None)
        return own["race"] if own else self.w.creatures[entry].get("race_id", 0)

    def check_side(self, entry, side, where):
        own = next((n for n in self.d.get("npcs", []) if self.people[n["key"]] == entry), None)
        if own:
            its = own.get("side") or RACE_SIDE(own["race"])
            its = "any" if its == "none" else its
        else:
            t = self.w.creatures.get(entry, {})
            if "QUEST_GIVER" not in t.get("npc_flags", []):
                raise Bad(f"{where}: {entry} no da misiones")
            its = {"SEAL": "seal", "VEIL": "veil"}.get(t["faction"], "any")
        if side == "any" and its != "any" or side != "any" and its not in (side, "any"):
            raise Bad(f"{where}: es de '{side}' y el personaje {entry} es de '{its}'")


def info(world, zone):
    z = ZONES.get(zone) or START_ZONES[zone]
    print(f"# Zona {zone}: {z['name']}, niveles {z['min']}-{z['max']}, lado {z['side']}\n\n## Lugares (nivel de la tierra) y marcas libres para personajes")
    use = ("quest_", "spawn_", "center")
    for key, p in sorted(world.places.items(), key=lambda kv: (world.level.get(world.region.get(kv[0]), 0), kv[0])):
        if world.zone_of_place.get(key) == zone:
            free = [m for m in sorted(world.marks[key]) if m.startswith(use) and (key, m) not in world.taken]
            print(f"- {key} · {p['name']} · nivel {world.level.get(world.region[key])} · {p['kind']} · ({p['x']}, {p['y']}){' · ' + p['faction'] if p['faction'] != 'none' else ''} · libres: {', '.join(free) or '-'}")
    print("\n## Criaturas de la zona")
    for s in world.spawns:
        if s["zone"] == zone:
            t = world.creatures[s["entry"]]
            print(f"- {t['entry']} · {t['name']} ({t.get('subname', '')}) · {t['level_min']}-{t['level_max']} · {['normal', 'élite', '', 'jefe', 'rara'][t.get('rank', 0)]} · {t['sprite_key']}")
    print("\n## Personajes")
    for r in world.fixed:
        if world.zone_of_place.get(r["anchor"].get("place")) == zone:
            t = world.creatures[r["entry"]]
            if "VENDOR" not in t.get("npc_flags", []):
                print(f"- {t['entry']} · {t['name']} ({t.get('subname', '')}) · {t['faction']} · {r['anchor']['place']}/{r['anchor'].get('mark')}{' · da misiones' if 'QUEST_GIVER' in t.get('npc_flags', []) else ''}")
    print("\n## Misiones que ya hay")
    base = 20000 + 100 * zone if zone in ZONES else 10000 + 100 * zone
    for i, q in sorted(world.quests.items()):
        if base <= i < base + 100:
            print(f"- {i} · nivel {q['quest_level']} · {q['faction_side']} · {world.texts[str(i)]['title']} · {world.texts[str(i)]['objectives']}")


def main(args):
    sys.stdout.reconfigure(encoding="utf-8")
    world = World()
    if args[:1] == ["--info"]:
        for zone in args[1:]:
            info(world, int(zone))
        return 0
    only = {f"zona_{z}" for z in args[1:]} if args[:1] == ["--only"] else None
    files, bad, spawns, sellers, lines = {}, 0, [], [], []
    for path in sorted(STORIES.glob("zona_*.json")):
        if only and path.stem not in only:
            continue
        try:
            data = load(path)
            story = Story(world, data, {})
            for folder, rows in story.build().items():
                files[DATA / folder / f"zona_{data['zone']}.json"] = as_text(rows)
            spawns += story.spawns
            sellers += story.sellers
            lines.append(f"{path.stem}: {len(data['quests'])} misiones")
        except (Bad, KeyError, ValueError) as e:
            bad += 1
            print(f"ERROR {path.name}: {type(e).__name__ if not isinstance(e, Bad) else ''} {e}")
    if bad:
        return 1
    if only:
        print("\n".join(lines) + "\nbien; no se ha escrito nada")
        return 0
    if spawns:
        files[DATA / "s08_creatures/zone_spawns/relatos.json"] = as_text({"notes": "Generado por tools/content/relatos.py.", "spawns": spawns, "npcs": sellers})
    if "--check" in args:
        stale = [p.name for p, text in files.items() if not p.exists() or p.read_text(encoding="utf-8") != text]
        print("relatos sin regenerar (python tools/content/relatos.py): " + ", ".join(stale) if stale else "relatos al día")
        return 1 if stale else 0
    for path, text in files.items():
        path.parent.mkdir(exist_ok=True)
        path.write_text(text, encoding="utf-8", newline="\n")
    print("\n".join(lines))
    return 0


def as_text(rows):
    one = lambda v: json.dumps(v, ensure_ascii=False)
    parts = []
    for key, value in rows.items():
        if isinstance(value, list) and value:
            parts.append(f"  {one(key)}: [\n" + ",\n".join("    " + one(v) for v in value) + "\n  ]")
        elif isinstance(value, dict) and value:
            parts.append(f"  {one(key)}: {{\n" + ",\n".join(f"    {one(k)}: {one(v)}" for k, v in value.items()) + "\n  }")
        else:
            parts.append(f"  {one(key)}: {one(value)}")
    return "{\n" + ",\n".join(parts) + "\n}\n"


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
