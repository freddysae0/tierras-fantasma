"""Turns zone_spawns.json (which creatures live in each zone) into spawn rules of the engine.

    python tools/content/spawns.py            writes server/data/s08_creatures/creature_spawns/zones.json
    python tools/content/spawns.py --check    fails if that file is out of date
    python tools/content/spawns.py --regions world.json   refreshes tools/content/regions.json from tf_worldmap

- Starting zones: rings around the start, the weakest creatures closest to it. Some starts are
  close (humans and elves, 93 tiles): each keeps to the ground where its start is the closest.
- Region of the capital of a race: the strongest creatures of its starting zone.
- Every other region: only the creatures whose levels fit the level of the region, and out of the
  rings: the next province to a start can be 15 levels above it.
- Named sites (poi_*): a lair of one kind of creature. sites/*.json chooses which; if it says
  nothing, the ones that fit the level of the region. The elite and the rare of the zone live there.
  Around an NPC there is a clearing.
"""
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DATA = ROOT / "server/data"
HERE = Path(__file__).resolve().parent
OUT = DATA / "s08_creatures/creature_spawns/zones.json"

NORMAL, ELITE, RARE = 0, 1, 4
FIRST_RULE = 1000  # below: rules written by hand in creature_spawns.json
DENSITY = 24  # creatures per 10,000 tiles, one by one: packs are only for the lairs
RINGS = [(16, 60, 50), (48, 95, 66), (80, 135, 78), (115, 175, 84)]  # min, max distance, creatures
# On a small headland between the sea and other starts, the rings are closer and the first ones fuller.
RINGS_OF_ZONE = {
    1: [(14, 75, 110), (48, 95, 80), (80, 135, 78), (115, 175, 84)],
    3: [(16, 60, 60), (40, 85, 70), (60, 110, 80), (80, 140, 110)],
}
ALONE_TRIES = 60  # an elite or a rare is never lost in the sea
CLEARING = 14  # tiles around whoever gives quests in a site: farther than any creature of its level sees
RACE_OF_CAPITAL_ZONE = 10  # zone 11 is the capital of race 1, whose starting zone is 1
MARKS = {"town": {"vendor": "vendor_2", "supplies": ("quest_4", 2, 0)}, "camp": {"vendor": ("vendor_1", 2, 0), "supplies": ("vendor_1", 4, 0)}}


def load(path):
    return json.loads(path.read_text(encoding="utf-8"))


def fits(creature, level):
    return creature["level_min"] <= level + 3 and creature["level_max"] >= level


def distance_to(creature, level):
    return abs((creature["level_min"] + creature["level_max"]) / 2 - (level + 1.5))


class Rules:
    def __init__(self, creatures, respawn):
        self.creatures, self.respawn, self.rows = creatures, respawn, []

    def add(self, anchor, entries, **more):
        row = {"rule_id": FIRST_RULE + len(self.rows), "entries": [{"entry": e} for e in entries], "anchor": anchor, **more}
        row["respawn_secs"] = max(self.respawn[e] for e in entries)
        self.rows.append(row)


def build(zone_spawns, creatures, regions, places, chosen, hosts=()):
    """regions: [{id, zone, level, x, y}]; chosen: {site key: [entries]}; hosts: site keys with an NPC inside."""
    respawn = {s["entry"]: s["respawn_s"] for s in zone_spawns["spawns"]}
    rules = Rules(creatures, respawn)
    by_zone = {}
    for s in zone_spawns["spawns"]:
        by_zone.setdefault(s["zone"], []).append(s["entry"])
    starts = {p["zone"]: p["key"] for p in places if p["key"].startswith("start_")}

    def of_rank(zone, *ranks):
        found = [e for e in by_zone.get(zone, []) if creatures[e].get("rank", 0) in ranks]
        return sorted(found, key=lambda e: (creatures[e]["level_min"], e))

    for zone, start in sorted(starts.items()):
        for entry, (near, far, many) in zip(of_rank(zone, NORMAL), RINGS_OF_ZONE.get(zone, RINGS)):
            rules.add({"place": start}, [entry], min_distance=near, radius=far, count_min=many, count_max=many, own_ground=True)
        far_ring = RINGS_OF_ZONE.get(zone, RINGS)[-1]
        rules.add({"place": start}, of_rank(zone, ELITE), min_distance=far_ring[0], radius=far_ring[1], count_min=2, count_max=2, own_ground=True, attempts=ALONE_TRIES)
        rules.add({"place": start}, of_rank(zone, RARE), min_distance=far_ring[0], radius=far_ring[1], own_ground=True, attempts=ALONE_TRIES)

    for region in sorted(regions, key=lambda r: r["id"]):
        zone, level = region["zone"], region["level"]
        if zone in starts:
            continue
        near, far, _ = RINGS[-1]
        clearance = far
        if zone - RACE_OF_CAPITAL_ZONE in starts:
            clearance = near  # the same creatures as in the last ring
            entries = of_rank(zone - RACE_OF_CAPITAL_ZONE, NORMAL)[-2:]
        else:
            normal = of_rank(zone, NORMAL)
            entries = [e for e in normal if fits(creatures[e], level)]
            if len(entries) < 2:
                entries = sorted(sorted(normal, key=lambda e: distance_to(creatures[e], level))[:2])
        if entries:
            rules.add({"zone": zone, "regions": [region["id"]]}, entries, density=DENSITY, start_clearance=clearance)

    # Animals of the capitals: loose in its streets.
    cities = {p["zone"]: p["key"] for p in places if p["key"].startswith("city_")}
    for s in zone_spawns["spawns"]:
        if s["zone"] in cities:
            rules.add({"place": cities[s["zone"]]}, [s["entry"]], radius=s["radius"], count_min=s["count"], count_max=s["count"])

    region_at = {r["id"]: r for r in regions}
    sites = {}
    for p in places:
        if p["key"].startswith("poi_") and p["zone"] not in starts and p["zone"] in by_zone and p["zone"] not in cities:
            sites.setdefault(p["zone"], []).append(p)
    for zone, rows in sorted(sites.items()):
        rows.sort(key=lambda p: (-region_at[p["region"]]["level"], p["key"]))
        special = of_rank(zone, ELITE) + of_rank(zone, RARE)
        taken = {e for p in rows for e in chosen.get(p["key"], [])}
        special = [e for e in special if e not in taken]
        for p in sorted(rows, key=lambda p: p["key"] in chosen):
            level = region_at[p["region"]]["level"]
            normal = of_rank(zone, NORMAL)
            entries = chosen.get(p["key"]) or [min(normal, key=lambda e: (distance_to(creatures[e], level), e))]
            anchor = {"place": p["key"]}
            common = [e for e in entries if creatures[e].get("rank", 0) == NORMAL]
            clear = p["key"] in hosts
            if common and clear:
                rules.add(anchor, common, min_distance=CLEARING, radius=30, count_min=8, count_max=10)
            elif common:
                rules.add(anchor, common, min_distance=3, radius=20, count_min=7, count_max=9, pack_max=2)
            unique = [e for e in entries if creatures[e].get("rank", 0) != NORMAL]
            if special and p["key"] not in chosen:
                unique.append(special.pop(0))
            for e in unique:
                many = 3 if creatures[e]["rank"] == ELITE else 1
                rules.add(anchor, [e], min_distance=CLEARING + 4 if clear else 0, radius=30 if clear else 14, count_min=many, count_max=many)
        for e in special:  # every site was chosen by hand: they share the highest one
            rules.add({"place": rows[0]["key"]}, [e], min_distance=CLEARING + 4, radius=30)

    fixed = []
    for n in zone_spawns["npcs"]:
        mark = MARKS[n["place"].split("_")[0]][n["mark"]]
        name, dx, dy = (mark, 0, 0) if isinstance(mark, str) else mark
        fixed.append({"entry": n["entry"], "anchor": {"place": n["place"], "mark": name}, "dx": dx, "dy": dy})
    return {"notes": "Generated by tools/content/spawns.py: do not edit by hand.", "fixed": fixed, "rules": rules.rows}


def missing(result, zone_spawns):
    """Creatures that no rule brings to the world."""
    present = {e["entry"] for r in result["rules"] for e in r["entries"]}
    return sorted({s["entry"] for s in zone_spawns["spawns"]} - present)


def read_regions(world):
    regions = [{k: r[k] for k in ("id", "zone", "level")} for r in world["regions"]]
    zone = {r["id"]: r["zone"] for r in regions}
    places = [{"key": p["key"], "region": p["region"], "zone": zone.get(p["region"], 0)} for p in world["pois"] if p["key"]]
    return {"regions": regions, "places": places}


def as_text(result):
    lines = lambda rows: ",\n".join("    " + json.dumps(r, ensure_ascii=False) for r in rows)
    return '{\n  "notes": %s,\n  "fixed": [\n%s\n  ],\n  "rules": [\n%s\n  ]\n}\n' % (json.dumps(result["notes"]), lines(result["fixed"]), lines(result["rules"]))


def main(args):
    regions_file = HERE / "regions.json"
    if args[:1] == ["--regions"]:
        regions_file.write_text(json.dumps(read_regions(load(Path(args[1]))), indent=0) + "\n", encoding="utf-8", newline="\n")
    world = load(regions_file)
    zone_spawns = load(DATA / "s08_creatures/zone_spawns.json")
    creatures = {t["entry"]: t for f in sorted((DATA / "s08_creatures/creature_templates").glob("*.json")) for t in load(f)["templates"]}
    chosen = {}
    for f in sorted((HERE / "sites").glob("*.json")):
        chosen.update(load(f))
    all_creatures = {t["entry"]: t for t in load(DATA / "s08_creatures/creature_templates.json")["templates"]} | creatures
    hosts = {s["anchor"]["place"] for f in sorted(OUT.parent.glob("*.json")) if f != OUT for s in load(f)["fixed"]
             if "place" in s["anchor"] and all_creatures[s["entry"]].get("npc_flags")}
    result = build(zone_spawns, all_creatures, world["regions"], world["places"], chosen, hosts)
    lost = missing(result, zone_spawns)
    if lost:
        print("sin sitio en el mundo:", lost)
        return 1
    text = as_text(result)
    if "--check" in args:
        same = OUT.exists() and OUT.read_text(encoding="utf-8") == text
        print("apariciones al día" if same else "apariciones sin regenerar: python tools/content/spawns.py")
        return 0 if same else 1
    OUT.parent.mkdir(exist_ok=True)
    OUT.write_text(text, encoding="utf-8", newline="\n")
    print(f"{len(result['rules'])} reglas y {len(result['fixed'])} PNJ")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
