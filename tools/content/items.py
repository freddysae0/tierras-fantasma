"""Genera el equipo del 1 al 60, sus nombres, sus tablas de botín y las listas de los mercaderes.

Escribe (y sobrescribe):
  server/data/s09_items/items/equipo.json               objetos 2000-4699 (por tramo) y 5000-5999 (raros de zona)
  server/data/s09_items/item_texts.es-ES/equipo.json    sus nombres y descripciones
  server/data/s12_loot/equipo.json                      tablas de referencia 10100-10399
  server/data/s11_economy/vendors/equipo.json           qué vende cada mercader de zona

El presupuesto de cada objeto está explicado en docs/sistemas/09-objetos.md. Los
nombres, las piezas raras y los tramos se cambian aquí; no en los JSON.

    python tools/content/items.py            escribe los archivos
    python tools/content/items.py --check    falla si no están al día
"""
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from rares import RARES, START_UNCOMMON  # noqa: E402
from zones import START_ZONES, ZONES, base_entry  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
DATA = ROOT / "server" / "data"

# --- tiers -----------------------------------------------------------------
# required level, epithet of the common pieces, of the physical ones, of the caster ones
TIERS = [
    (4, "de jornalero", "de montero mozo", "de monaguillo"),
    (8, "de arriero", "de almogávar", "de amanuense"),
    (12, "de cuadrilla", "de salteador", "de beguina"),
    (16, "de ballenero", "de corsario", "de trovador"),
    (20, "de minero", "de rescatador", "de ensayador"),
    (24, "de feriante", "de condotiero", "de cambista"),
    (28, "de calafate", "de cómitre", "de astrólogo"),
    (32, "de carbonero", "de batidor", "de vidente"),
    (36, "de cantero", "de la ronda", "de rabdomante"),
    (40, "de mesnadero", "de adalid", "de hermetista"),
    (44, "de vigía", "de alférez", "de iluminador"),
    (48, "de campanero", "de mariscal", "de agrimensor"),
    (52, "de veterano", "de condestable", "de canciller"),
    (56, "de farero", "de los que volvieron", "de la octava hora"),
    (60, "del fin del mapa", "de la última ronda", "de la tinta viva"),
]
TANK_EPITHETS = {40: "de muralla", 44: "de barbacana", 48: "de torre vieja", 52: "de alcazaba", 56: "de rompeolas", 60: "de la puerta cerrada"}
FIRST_ID, IDS_PER_TIER, FIRST_RARE_ID = 2000, 180, 5000
PLATE_LEVEL = 40

# --- slots: inventory_type, share of the budget, price factor, durability -------
ARMOR_SLOTS = {
    "head": (1, 0.80, 0.82, 36), "shoulders": (3, 0.70, 0.76, 32), "chest": (5, 1.00, 1.00, 56),
    "wrists": (6, 0.40, 0.44, 21), "hands": (7, 0.60, 0.58, 21), "waist": (8, 0.60, 0.58, 21),
    "legs": (9, 0.95, 0.88, 46), "feet": (10, 0.60, 0.70, 31),
}
ARMOR_SHARE = {"head": 0.80, "shoulders": 0.72, "chest": 1.00, "wrists": 0.44, "hands": 0.62, "waist": 0.55, "legs": 0.88, "feet": 0.70}
# material: item_subclass, armor of a chest = a + b x item level
MATERIALS = {"cloth": (1, 5, 1.0), "leather": (2, 10, 2.0), "mail": (3, 20, 4.0), "plate": (4, 40, 6.9)}

# kind: subclass, inventory_type, speed ms, two hands, icon, three names (by age of the tier)
WEAPONS = {
    "sword": (0, 13, 2400, False, "sword", ("Espada", "Espada ancha", "Espada de arriaz")),
    "greatsword": (1, 15, 3200, True, "greatsword", ("Montante", "Mandoble", "Espadón")),
    "axe": (2, 13, 2500, False, "axe", ("Hacha", "Destral", "Segur")),
    "battleaxe": (3, 15, 3400, True, "greataxe", ("Hacha danesa", "Hacha de dos filos", "Hacha de verdugo")),
    "mace": (4, 13, 2600, False, "mace", ("Maza", "Porra herrada", "Maza de aletas")),
    "hammer": (5, 15, 3500, True, "warhammer", ("Mallo", "Martillo de guerra", "Martillo de picos")),
    "dagger": (6, 13, 1700, False, "dagger", ("Daga", "Puñal", "Misericordia")),
    "polearm": (7, 15, 3200, True, "spear", ("Lanza", "Bisarma", "Partesana")),
    "staff": (8, 15, 3000, True, "staff", ("Bastón", "Cayado", "Báculo")),
    "bow": (9, 18, 2600, False, "bow", ("Arco", "Arco curvo", "Arco de asta")),
    "longbow": (10, 18, 3000, False, "bow", ("Arco largo", "Arco de duelas", "Arco mayor")),
    "crossbow": (11, 18, 3200, False, "crossbow", ("Ballesta", "Ballesta de estribo", "Ballesta de torno")),
    "sling": (12, 18, 2100, False, "field@braided_sling", ("Honda", "Honda trenzada", "Honda de seda")),
    "thrown": (13, 19, 2400, False, "field@javelins", ("Azagayas", "Dardos", "Jabalinas")),
}
RANGED = ("bow", "longbow", "crossbow", "sling", "thrown")

NAMES = {
    ("cloth", "head"): ("Caperuza", "Cofia", "Birrete"), ("cloth", "shoulders"): ("Esclavina", "Muceta", "Manteleta"),
    ("cloth", "chest"): ("Saya", "Túnica", "Hopalanda"), ("cloth", "wrists"): ("Puños de paño", "Manguitos", "Bocamangas"),
    ("cloth", "hands"): ("Mitones", "Guantes de paño", "Guantes de seda"), ("cloth", "waist"): ("Ceñidor", "Fajín", "Cíngulo"),
    ("cloth", "legs"): ("Calzas de paño", "Calzones", "Calzas de seda"), ("cloth", "feet"): ("Alpargatas", "Escarpines", "Chapines"),
    ("leather", "head"): ("Capucha de cuero", "Montera", "Capirote"), ("leather", "shoulders"): ("Hombreras de cuero", "Hombreras cocidas", "Hombreras de ante"),
    ("leather", "chest"): ("Jubón", "Coleto", "Cuera"), ("leather", "wrists"): ("Muñequeras", "Brazales de cuero", "Avambrazos de cuero"),
    ("leather", "hands"): ("Guantes de cuero", "Guantes de tiro", "Guantes de ante"), ("leather", "waist"): ("Correa", "Cinto", "Talabarte"),
    ("leather", "legs"): ("Perneras", "Zahones", "Calzones de ante"), ("leather", "feet"): ("Abarcas", "Borceguíes", "Botas altas"),
    ("mail", "head"): ("Almófar", "Capacete", "Cervellera"), ("mail", "shoulders"): ("Hombreras de malla", "Espaldarcetes", "Gocetes"),
    ("mail", "chest"): ("Cota", "Loriga", "Jacerina"), ("mail", "wrists"): ("Puños de malla", "Muñequeras de anillas", "Brazales de anillas"),
    ("mail", "hands"): ("Manoplas de malla", "Guantes de anillas", "Guantes de escamas"), ("mail", "waist"): ("Cinto de malla", "Cinto de escamas", "Faldón de malla"),
    ("mail", "legs"): ("Calzas de malla", "Brafoneras", "Quijotes de malla"), ("mail", "feet"): ("Escarpes de malla", "Zapatos de anillas", "Botas de escamas"),
    ("plate", "head"): ("Yelmo", "Yelmo", "Celada"), ("plate", "shoulders"): ("Guardabrazos",) * 3, ("plate", "chest"): ("Peto", "Peto", "Coraza"),
    ("plate", "wrists"): ("Avambrazos",) * 3, ("plate", "hands"): ("Guanteletes",) * 3, ("plate", "waist"): ("Faldar", "Faldar", "Escarcela"),
    ("plate", "legs"): ("Quijotes",) * 3, ("plate", "feet"): ("Grebas", "Grebas", "Escarpes"),
}
ARMOR_ICON = {
    "cloth": dict(head="hood", shoulders="mantle", chest="robe", hands="gloves", waist="sash", legs="hose", feet="shoes"),
    "leather": dict(head="hood", shoulders="spaulders", chest="jerkin", hands="gloves", waist="belt", legs="leggings", feet="boots"),
    "mail": dict(head="coif", shoulders="mantle", chest="hauberk", hands="mittens", waist="belt", legs="chausses", feet="sabatons"),
    "plate": dict(head="helm", shoulders="pauldrons", chest="breastplate", hands="gauntlets", waist="belt", legs="cuisses", feet="sabatons"),
}
GRADES = ("apprentice", "officer", "master")
METALS = ["iron", "iron", "bronze", "bronze", "bronze", "silver", "silver", "silver", "steel", "steel", "steel", "steel", "steel", "veil", "veil"]
JEWEL = ("copper", "silver", "gold")

# --- the budget (docs/sistemas/09-objetos.md) --------------------------------
QUALITY_BUDGET = {1: 0.0, 2: 1.0, 3: 1.25, 4: 1.5}
QUALITY_DAMAGE = {1: 1.0, 2: 1.1, 3: 1.22, 4: 1.35}
QUALITY_PRICE = {1: 1.0, 2: 1.67, 3: 3.0, 4: 6.0}
STAT_COST = {"attack": 2.0, "defense": 1.5, "energy": 1.0, "health": 1.0, "crit": 1.0, "energy_regen": 2.0}
PROFILES = {
    "phys": {"attack": 0.46, "health": 0.38, "crit": 0.16},
    "caster": {"energy": 0.32, "attack": 0.30, "health": 0.32, "energy_regen": 0.06},
    "tank": {"defense": 0.30, "health": 0.50, "attack": 0.20},
}


def stats_for(item_level, quality, share, profile):
    points = item_level * share * QUALITY_BUDGET[quality]
    out = []
    for stat, part in PROFILES[profile].items():
        value = int(points * part / STAT_COST[stat] + 0.5)
        if value > 0:
            out.append({"type": stat, "value": value})
    return out


def price(item_level, quality, factor):
    """Buying price, multiple of 4: selling always gives a quarter back."""
    return max(4, int(14 * item_level ** 1.53 * QUALITY_PRICE[quality] * factor / 4 + 0.5) * 4)


def age(tier):
    return min(2, tier // 5)


def tier_of(level):
    return max(i for i, t in enumerate(TIERS) if t[0] <= max(level, TIERS[0][0]))


def finish(item, buy):
    item["buy_price"], item["sell_price"] = buy, buy // 4
    return item


def base_item(entry, quality, item_level, required_level, item_class, subclass, inventory_type):
    return {"entry": entry, "item_class": item_class, "item_subclass": subclass, "quality": quality, "item_level": item_level,
            "inventory_type": inventory_type, "required_level": required_level, "bonding": 2 if quality >= 2 else 0, "stack_size": 1}


def armor_piece(entry, material, slot, quality, item_level, required_level, tier, profile):
    inventory_type, share, price_factor, durability = ARMOR_SLOTS[slot]
    subclass, flat, per_level = MATERIALS[material]
    item = base_item(entry, quality, item_level, required_level, 3, subclass, inventory_type)
    item["armor"] = int((flat + per_level * item_level) * ARMOR_SHARE[slot] * {1: 1.0, 2: 1.1, 3: 1.2, 4: 1.3}[quality] + 0.5)
    if quality >= 2:
        item["stats"] = stats_for(item_level, quality, share, profile)
    item["max_durability"] = durability + item_level // 3
    if slot == "wrists":
        item["icon_key"] = "icon.field@bracer" if quality == 1 else "icon.field@boiled_bracer"
    else:
        item["icon_key"] = f"icon.armor_{material}@{ARMOR_ICON[material][slot]}_{GRADES[age(tier)]}"
    return finish(item, price(item_level, quality, price_factor * {"cloth": 0.9, "leather": 1.0, "mail": 1.15, "plate": 1.3}[material]))


def weapon(entry, kind, quality, item_level, required_level, tier, profile):
    subclass, inventory_type, speed, two_hands, icon, _ = WEAPONS[kind]
    item = base_item(entry, quality, item_level, required_level, 2, subclass, inventory_type)
    dps = (0.55 * item_level + 1.4) * QUALITY_DAMAGE[quality] * (1.3 if two_hands else 1.0)
    average = dps * speed / 1000
    item["damage_min"], item["damage_max"] = max(1, int(average * 0.75 + 0.5)), max(2, int(average * 1.25 + 0.5))
    item["weapon_speed_ms"] = speed
    if quality >= 2:
        item["stats"] = stats_for(item_level, quality, 1.35 if two_hands else 0.45 if kind in RANGED else 0.75, profile)
    item["max_durability"] = (61 if two_hands else 46) + item_level // 3
    metal = METALS[tier]
    wood = age(tier)
    item["icon_key"] = "icon." + {
        "bow": "field@shortbow" if tier < 5 else "bow@yew" if tier < 13 else "bow@veil",
        "longbow": f"bow@{('ash', 'yew', 'veil')[wood]}",
        "crossbow": f"crossbow@{('oak', 'walnut', 'veil')[wood]}",
        "staff": f"staff@{('oak', 'yew', 'veil')[wood]}",
        "sling": icon, "thrown": icon,
    }.get(kind, f"{icon}@{metal}")
    return finish(item, price(item_level, quality, 1.3 if two_hands else 1.0))


def shield(entry, quality, item_level, required_level, tier, profile):
    item = base_item(entry, quality, item_level, required_level, 3, 5, 16)
    item["armor"] = int((40 + 5.5 * item_level) * (1 + 0.1 * (quality - 1)) + 0.5)
    item["block"] = int(2 + 0.5 * item_level)
    if quality >= 2:
        item["stats"] = stats_for(item_level, quality, 0.6, profile)
    item["max_durability"] = 51 + item_level // 3
    item["icon_key"] = f"icon.shield@{('round', 'kite', 'pavise')[age(tier)]}_{GRADES[age(tier)]}"
    return finish(item, price(item_level, quality, 1.0))


def trinketry(entry, kind, quality, item_level, required_level, tier, profile):
    """Neck, ring, trinket, cloak and held off-hand."""
    inventory_type, subclass, share, factor = {
        "neck": (2, 0, 0.55, 0.8), "ring": (11, 0, 0.42, 0.8), "trinket": (12, 0, 0.45, 0.9),
        "cloak": (4, 1, 0.50, 0.5), "offhand": (17, 0, 0.60, 0.8)}[kind]
    item = base_item(entry, quality, item_level, required_level, 3, subclass, inventory_type)
    if kind == "cloak":
        item["armor"] = int((5 + item_level) * 0.5 * (1 + 0.1 * (quality - 1)) + 0.5)
    if quality >= 2:
        item["stats"] = stats_for(item_level, quality, share, profile)
    elif kind == "offhand":
        item["stats"] = [{"type": "energy", "value": max(2, int(item_level * 0.3 + 0.5))}]
    metal = JEWEL[age(tier)]
    item["icon_key"] = "icon." + {
        "neck": f"jewel@amulet_{metal}", "ring": f"jewel@ring_{metal}", "trinket": f"relic@{('bronze', 'silver', 'gold')[age(tier)]}",
        "cloak": f"armor_{'leather' if profile == 'phys' else 'cloth'}@cloak_{GRADES[age(tier)]}",
        "offhand": f"tome@{('leather', 'crimson', 'veil')[age(tier)]}"}[kind]
    return finish(item, price(item_level, quality, factor))


JEWEL_NAMES = {
    ("neck", "phys"): ("Colmillo al cuello", "Gorjal", "Torque"), ("neck", "caster"): ("Escapulario", "Medallón", "Gargantilla"),
    ("ring", "phys"): ("Anillo de hierro", "Sortija", "Sello"), ("ring", "caster"): ("Anillo de cuerno", "Alianza", "Anillo de lente"),
    ("trinket", "phys"): ("Amuleto", "Taba", "Espuela"), ("trinket", "caster"): ("Reliquia", "Astrolabio", "Lente"),
}
CLOAKS = ("Capa", "Manto", "Capote")
OFFHAND = ("Cartilla", "Breviario", "Códice")
SHIELDS = ("Rodela", "Escudo de lágrima", "Pavés")


def tier_items(tier):
    level, common, phys, caster = TIERS[tier]
    a = age(tier)
    entry = FIRST_ID + tier * IDS_PER_TIER
    out = {"common": [], "uncommon": []}
    names = {}

    def add(quality, item, noun, epithet):
        out["common" if quality == 1 else "uncommon"].append(item)
        names[item["entry"]] = {"name": f"{noun} {epithet}", "description": ""}

    # Fixed offsets: common 0-59, uncommon 60-179. A new piece never moves the others.
    common_id, uncommon_id = entry, entry + 60
    materials = ["cloth", "leather", "mail"] + (["plate"] if level >= PLATE_LEVEL else [])
    for m, material in enumerate(materials):
        for s, slot in enumerate(ARMOR_SLOTS):
            add(1, armor_piece(common_id + m * 8 + s, material, slot, 1, level + 2, level, tier, None), NAMES[material, slot][a], common)
    for w, kind in enumerate(WEAPONS):
        add(1, weapon(common_id + 32 + w, kind, 1, level + 2, level, tier, None), WEAPONS[kind][5][a], common)
    add(1, shield(common_id + 46, 1, level + 2, level, tier, None), SHIELDS[a], common)
    add(1, trinketry(common_id + 47, "offhand", 1, level + 2, level, tier, "caster"), OFFHAND[a], common)
    add(1, trinketry(common_id + 48, "cloak", 1, level + 2, level, tier, "caster"), CLOAKS[a], common)

    sets = [("cloth", "caster", caster), ("leather", "phys", phys), ("leather", "caster", caster), ("mail", "phys", phys)]
    if level >= PLATE_LEVEL:
        sets += [("mail", "caster", caster), ("plate", "phys", phys), ("plate", "tank", TANK_EPITHETS[level])]
    for m, (material, profile, epithet) in enumerate(sets):
        for s, slot in enumerate(ARMOR_SLOTS):
            add(2, armor_piece(uncommon_id + m * 8 + s, material, slot, 2, level + 4, level, tier, profile), NAMES[material, slot][a], epithet)
    caster_weapons = ("mace", "dagger", "staff", "sling")
    rows = [(k, "phys", phys) for k in WEAPONS if k != "sling"] + [(k, "caster", caster) for k in caster_weapons]
    for w, (kind, profile, epithet) in enumerate(rows):
        add(2, weapon(uncommon_id + 60 + w, kind, 2, level + 4, level, tier, profile), WEAPONS[kind][5][a], epithet)
    add(2, shield(uncommon_id + 80, 2, level + 4, level, tier, "tank"), SHIELDS[a], phys)
    add(2, shield(uncommon_id + 81, 2, level + 4, level, tier, "caster"), SHIELDS[a], caster)
    add(2, trinketry(uncommon_id + 82, "offhand", 2, level + 4, level, tier, "caster"), OFFHAND[a], caster)
    n = uncommon_id + 83
    for kind in ("cloak", "neck", "ring", "trinket"):
        for profile, epithet in (("phys", phys), ("caster", caster)):
            noun = CLOAKS[a] if kind == "cloak" else JEWEL_NAMES[kind, profile][a]
            add(2, trinketry(n, kind, 2, level + 4, level, tier, profile), noun, epithet)
            n += 1
    return out, names


def named_item(entry, kind, profile, quality, item_level, required_level):
    tier = tier_of(required_level)
    if kind in WEAPONS:
        item = weapon(entry, kind, quality, item_level, required_level, tier, profile)
    elif kind == "shield":
        item = shield(entry, quality, item_level, required_level, tier, profile)
    elif kind in ("neck", "ring", "trinket", "cloak", "offhand"):
        item = trinketry(entry, kind, quality, item_level, required_level, tier, profile)
    else:
        material, slot = kind.split("_")
        item = armor_piece(entry, material, slot, quality, item_level, required_level, tier, profile)
    if kind in ("ring", "trinket"):
        item["unique_equipped"] = True
    return item


def equal_parts(loot_id, comment, entries):
    return {"loot_id": loot_id, "source": "REFERENCE", "comment": comment,
            "entries": [{"item": e, "chance": 0, "group": 1} for e in entries]}


def build():
    items, texts, tables = [], {}, []
    commons = []
    for tier, (level, *_rest) in enumerate(TIERS):
        rows, names = tier_items(tier)
        items += rows["common"] + rows["uncommon"]
        texts.update(names)
        commons.append([i["entry"] for i in rows["common"]])
        tables.append(equal_parts(10100 + tier, f"Equipo común de nivel {level}: uno de estos", commons[-1]))
        tables.append(equal_parts(10200 + tier, f"Equipo poco común de nivel {level}: uno de estos", [i["entry"] for i in rows["uncommon"]]))
    for zone_id, zone in ZONES.items():
        if zone_id not in RARES:
            continue
        entries = []
        for n, (kind, profile, name, description) in enumerate(RARES[zone_id]):
            entry = FIRST_RARE_ID + zone["order"] * 20 + n
            # The pieces are spread over the levels of the zone, the last one at its top.
            level = zone["min"] + (zone["max"] - zone["min"]) * (n + 1) // len(RARES[zone_id])
            items.append(named_item(entry, kind, profile, 3, level + 5, level))
            texts[entry] = {"name": name, "description": description}
            entries.append(entry)
        tables.append(equal_parts(10300 + zone["order"], f"Piezas raras de {zone['name']}: una de estas", entries))
    for zone_id, zone in START_ZONES.items():
        entry = FIRST_RARE_ID + zone["order"] * 20
        kind, profile, name, description = START_UNCOMMON[zone_id]
        items.append(named_item(entry, kind, profile, 2, 12, 8))
        texts[entry] = {"name": name, "description": description}

    vendors = []
    for zone in ZONES.values():
        stock = [e for t, (level, *_r) in enumerate(TIERS) if zone["min"] - 3 <= level <= zone["max"] for e in commons[t]]
        vendors.append({"creature_entry": base_entry(zone) + 17,
                        "items": [{"item_entry": e, "max_count": 0, "restock_seconds": 0, "buy_price": None, "batch": 1} for e in stock]})
    return items, texts, tables, vendors


def rows_file(notes, key, rows):
    """One row per line: easy to read in a diff."""
    body = ",\n".join("  " + json.dumps(r, ensure_ascii=False) for r in rows)
    return f'{{\n "notes": {json.dumps(notes, ensure_ascii=False)},\n "{key}": [\n{body}\n ]\n}}\n'


def outputs():
    items, texts, tables, vendors = build()
    made = "GENERADO por tools/content/items.py. No lo edites a mano: cambia el script y vuelve a ejecutarlo."
    text_rows = ",\n".join(f'  "{k}": {json.dumps(v, ensure_ascii=False)}' for k, v in sorted(texts.items()))
    return {
        DATA / "s09_items/items/equipo.json": rows_file(made, "items", sorted(items, key=lambda i: i["entry"])),
        DATA / "s09_items/item_texts.es-ES/equipo.json": f'{{\n "notes": {json.dumps(made, ensure_ascii=False)},\n "items": {{\n{text_rows}\n }}\n}}\n',
        DATA / "s12_loot/equipo.json": rows_file(made, "tables", tables),
        DATA / "s11_economy/vendors/equipo.json": rows_file(made, "vendors", vendors),
    }


def main():
    stale = []
    for path, text in outputs().items():
        if path.exists() and path.read_text(encoding="utf-8") == text:
            continue
        stale.append(path.relative_to(ROOT).as_posix())
        if "--check" not in sys.argv:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text, encoding="utf-8", newline="\n")
    if "--check" in sys.argv and stale:
        print("Equipo desactualizado (ejecuta python tools/content/items.py): " + ", ".join(stale))
        return 1
    print(f"equipo: {len(build()[0])} objetos, {len(stale)} archivos cambiados")
    return 0


if __name__ == "__main__":
    sys.exit(main())
