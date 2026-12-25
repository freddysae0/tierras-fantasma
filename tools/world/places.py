"""Where every place of the continent goes: writes the plans
(server/data/s22_worldgen/structures/) and places.json.

    tf_worldmap --natural 1 --step 1 --ppm land.ppm > land.json
    py tools/world/places.py land.json land.ppm      # needs numpy, scipy and Pillow
    py tools/world/places.py --check                 # are the plans up to date?
    py tools/world/places.py --plans                 # write the plans again; every place stays where it is
    py tools/world/places.py --show town_20 out.json # the plan of one place with its style filled in, to paint it

The names and the kind of each place are here; the site is chosen on dry land,
connected on foot to the rest, away from graveyards, breaches and other places.
"""
import json
import math
import sys

import cities
import small
import starts
from plan import ROOT, TERRAIN

DATA = ROOT / "server" / "data"
OUT = DATA / "s22_worldgen"
STRUCTURES = OUT / "structures"
RACES = ["human", "dwarf", "elf", "gnome", "orc", "troll", "goblin", "undead"]
CITY = (["plaza", "inn", "bank", "mailbox", "flight", "graveyard", "forge", "anvil", "alembic", "gate_1", "gate_2"]
        + [f"{k}_{i}" for k, n in (("vendor", 4), ("guard", 6), ("class", 10), ("prof", 6), ("quest", 6)) for i in range(1, n + 1)])

# zone: (town, plan, hamlet, plan, style)
SETTLEMENTS = {
    20: ("Villamencía", "town_cross", "Las Lindes", "hamlet_well", "human"),
    22: ("Platanegra", "town_ring", "Cuesta del Mercurio", "hamlet_yard", "dwarf"),
    24: ("Calafate", "town_street", "Quilla Seca", "hamlet_well", "human"),
    26: ("Fuente de Mag Mell", "town_ring", "Claro de la Víspera", "hamlet_yard", "elf"),
    28: ("Vigilia", "town_cross", "El Relevo", "hamlet_yard", "human"),
    29: ("Horanona", "town_street", "La Media", "hamlet_well", "gnome"),
    40: ("Puerto Sudario", "town_street", "Redes Blancas", "hamlet_well", "human"),
    21: ("Cuatro Juramentos", "town_ring", "Pozo del Pleito", "hamlet_well", "orc"),
    23: ("Remo Hincado", "town_street", "Cieno Alto", "hamlet_yard", "undead"),
    25: ("La Gran Feria", "town_cross", "Trueque", "hamlet_yard", "goblin"),
    27: ("Raíz de Piedra", "town_ring", "Los Quietos", "hamlet_yard", "troll"),
    31: ("La Sexta", "town_cross", "Diezmo", "hamlet_well", "goblin"),
    33: ("Colmillo Tibio", "town_ring", "La Última Brasa", "hamlet_yard", "orc"),
    41: ("Bordefirme", "town_street", "Lo que Cae", "hamlet_well", "undead"),
}
CAMPS = {30: ("Puesto del Concilio", "Hogueras del Juramento"), 32: ("Atalaya del Bosque Partido", "Corro de las Dos Estaciones"),
         34: ("Pozo del Sello", "Aljibe de los Libres"), 36: ("Último Baluarte", "Antesala del Velo")}
DUNGEONS = {1: ("La Nao sin Tripulación", 20, 21), 2: ("La Veta que Respira", 22, 23), 3: ("El Scriptorium Sumergido", 24, 25),
            4: ("El Vientre de Jasconius", 26, 27), 5: ("La Danza Macabra", 28, 31), 6: ("El Reloj de Mayda", 29, 33),
            7: ("La Séptima Ciudad", 40, 41), 8: ("El Corazón del Velo", 36, 36)}
STARTS = ["Campos del Desembarco", "Valle de los Fundidores", "Bosques de la Primera Niebla", "Talleres de Alambique",
          "Valle de las Cadenas Rotas", "Pinares de Buss", "Muelles de la Primera Ciudad", "Cementerios de Último Puerto"]
CITIES = ["Puerto Borondón", "Hondaveta", "Tír na Ceo", "Alambique", "Gorthul", "Sol Caído", "Las Siete", "Último Puerto"]
# zone: (style, [(name of the key, name, plan)])
SITES = {
    1: ("green", [("primera_cruz", "La Primera Cruz", "chapel"), ("barco_cuarentena", "Barco en Cuarentena", "shipwreck"), ("granja_quemada", "Granja Quemada", "farm")]),
    2: ("north", [("galeria_caliente", "Galería Caliente", "mine"), ("horno_frio", "El Horno Frío", "tower"), ("tumba_capataz", "Tumba del Capataz", "graves")]),
    3: ("green", [("claro_sin_nombre", "Claro sin Nombre", "circle"), ("fuente_velada", "Fuente Velada", "spring"), ("arco_roto", "Arco Roto", "chapel")]),
    4: ("green", [("fuente_hirviente", "Fuente Hirviente", "spring"), ("carro_estallado", "El Carro Estallado", "campsite"), ("torre_lentes", "Torre de las Lentes", "tower")]),
    5: ("dead", [("remo_partido", "Remo Partido", "shipwreck"), ("campo_grilletes", "Campo de los Grilletes", "battlefield"), ("fogata_libres", "Fogata de los Libres", "campsite")]),
    6: ("north", [("abuelo_piedra", "El Abuelo de Piedra", "circle"), ("lenador", "Cabaña del Leñador", "farm"), ("claro_cuervos", "Claro de los Cuervos", "graves")]),
    7: ("coast", [("alijo", "El Alijo", "campsite"), ("muelle_hundido", "Muelle Hundido", "dock"), ("almacen_vacio", "Almacén Vacío", "farm")]),
    8: ("swamp", [("fosa", "La Fosa Común", "graves"), ("capilla", "Capilla de Fray Osorio", "chapel"), ("barco_peste", "El Barco de la Peste", "shipwreck")]),
    20: ("green", [("valla_quemada", "La Valla Quemada", "farm"), ("campo_banderas", "Campo de las Banderas", "battlefield"), ("guarida_bandidos", "Guarida de los Sinbandera", "campsite"), ("mirador_nao", "Mirador de la Nao", "tower")]),
    22: ("north", [("mina_mercurio", "Mina del Mercurio", "mine"), ("casa_udo", "Las Cuentas de Udo", "tower"), ("sello_plata", "El Sello de Plata", "circle"), ("mineros", "Cementerio de los Mineros", "graves")]),
    24: ("coast", [("astillero_mudo", "El Astillero Mudo", "dock"), ("barco_arbol", "El Barco que Quiso ser Bosque", "shipwreck"), ("buzos", "Campamento de los Buzos", "campsite"), ("faro_ciego", "El Faro Ciego", "tower")]),
    26: ("green", [("baile", "El Baile que no Acaba", "circle"), ("fuente_olvido", "Fuente de la Juventud Ajena", "spring"), ("mesa_puesta", "La Mesa Puesta", "campsite"), ("hermano_eithne", "Las Piedras del Hermano", "graves")]),
    28: ("dead", [("muro", "El Muro sin Otro Lado", "tower"), ("garita_vacia", "La Garita Vacía", "campsite"), ("primer_blanco", "Donde Falta el Suelo", "rift"), ("vigias", "Tumbas de los Vigías", "graves")]),
    29: ("north", [("campanario", "El Campanario Adelantado", "chapel"), ("taller_retorta", "Taller de Retorta", "farm"), ("reloj_sol", "El Reloj de las Doce Sombras", "circle"), ("mina_engranajes", "Mina de los Engranajes", "mine")]),
    40: ("coast", [("redes_nombres", "La Playa de los Nombres", "dock"), ("compania", "Tumbas de la Compañía", "graves"), ("barca_volcada", "La Barca Volcada", "shipwreck"), ("borde_mapa", "El Borde del Pergamino", "rift")]),
    21: ("dead", [("pozo_juramento", "El Pozo del Juramento", "spring"), ("piedras_cuatro", "Las Cuatro Piedras", "circle"), ("naufragio_gemelo", "El Naufragio Gemelo", "shipwreck"), ("campo_cadenas", "Campo de las Cadenas", "battlefield")]),
    23: ("swamp", [("galera_amos", "La Galera de los Amos", "shipwreck"), ("banco_remeros", "El Banco de los Remeros", "dock"), ("brecha_sangrante", "La Herida de la Marisma", "rift"), ("ermita_hundida", "La Ermita Hundida", "chapel")]),
    25: ("south", [("subasta", "La Subasta", "campsite"), ("recuerdos", "Los que Vendieron Demasiado", "graves"), ("carro_mapas", "Imprenta de Cornado", "farm"), ("torre_peaje", "La Torre del Peaje", "tower")]),
    27: ("north", [("durmientes", "Los Durmientes", "circle"), ("fuente_toba", "La Fuente de Toba", "spring"), ("lenadores", "Campamento de los Leñadores", "campsite"), ("cantera", "La Cantera Viva", "mine")]),
    31: ("green", [("arca_tributo", "El Arca del Tributo", "chapel"), ("embarcadero", "Embarcadero de los Recaudadores", "dock"), ("ropa_vacia", "Los Trajes Vacíos", "graves"), ("huerto_borrado", "El Huerto a Medio Borrar", "farm")]),
    33: ("dead", [("volcan_apagado", "La Boca Apagada", "mine"), ("trono_antiguo", "El Trono de los Antiguos Amos", "tower"), ("pacto", "La Piedra del Pacto", "circle"), ("mercado_brazos", "El Mercado de Brazos", "battlefield")]),
    41: ("south", [("corte", "El Corte", "rift"), ("caravana", "La Caravana Detenida", "campsite"), ("retrato", "El Retrato que se Mueve", "chapel"), ("pecios_arena", "Pecios en la Arena", "shipwreck")]),
    30: ("dead", [("pueblo_nadie", "Tierra de Nadie", "farm"), ("trinchera", "La Trinchera de los Dos Lados", "battlefield"), ("grieta_madre", "La Grieta Madre", "rift"), ("ermita_paz", "La Ermita sin Bandera", "chapel")]),
    32: ("green", [("dos_estaciones", "El Árbol de las Dos Estaciones", "circle"), ("desertores", "Campamento de los Desertores", "campsite"), ("costura", "La Costura", "rift")]),
    34: ("south", [("agua_olvido", "El Agua que Olvida", "spring"), ("bebedores", "Los Bebedores", "campsite"), ("puerta_septima", "Las Siete Losas", "circle"), ("caravana_muerta", "La Caravana Muerta", "graves")]),
    36: ("north", [("mesa_firmas", "La Mesa de las Ocho Firmas", "circle"), ("duelo", "El Llano del Duelo", "battlefield"), ("mirador_blanco", "Mirador del Blanco", "tower")]),
}


def plans():
    """name of the file -> (plan, note)"""
    out = {}
    for race, make in cities.CITIES.items():
        plan = make()
        plan.mark_mailbox()
        plan.check(CITY)
        out[f"city_{race}"] = (plan, " ".join(make.__doc__.split()))
    for race, make in starts.STARTS.items():
        plan = make()
        plan.mark_mailbox()
        plan.check(starts.MARKS)
        out[f"start_{race}"] = (plan, " ".join(make.__doc__.split()))
    for name, (make, marks) in small.PLANS.items():
        plan = make()
        plan.mark_mailbox()
        plan.check(marks)
        out[name] = (plan, " ".join((make.__doc__ or "").split()))
    return out


def rows(everything, zones):
    """The places in the order of their ids: never insert in the middle of a released world."""
    side = {z["zone_id"]: z["owner"] for z in zones}
    for i, race in enumerate(RACES):
        faction = "seal" if i < 4 else "veil"
        yield dict(key=f"start_{race}", name=STARTS[i], kind="start_location", race_id=i + 1, faction=faction,
                   plan=f"start_{race}", style=race, zone=1 + i)
    for i, race in enumerate(RACES):
        faction = "seal" if i < 4 else "veil"
        yield dict(key=f"city_{race}", name=CITIES[i], kind="capital", race_id=i + 1, faction=faction, plan=f"city_{race}", zone=11 + i)
    for zone, (town, plan, hamlet, hamlet_plan, style) in SETTLEMENTS.items():
        yield dict(key=f"town_{zone}", name=town, kind="town", faction=side[zone], plan=plan, style=style, zone=zone, at=.0)
        yield dict(key=f"hamlet_{zone}", name=hamlet, kind="hamlet", faction=side[zone], plan=hamlet_plan, style=style, zone=zone, at=.6)
    for zone, names in CAMPS.items():
        for faction, name in zip(("seal", "veil"), names):
            style = "human" if faction == "seal" else "orc"
            yield dict(key=f"camp_{zone}_{faction}", name=name, kind="camp", faction=faction, plan="camp", style=style, zone=zone)
    for n, (name, seal, veil) in DUNGEONS.items():
        for faction, zone in (("seal", seal), ("veil", veil)):
            yield dict(key=f"dungeon_{n}_{faction}", name=name, kind="dungeon", faction=faction, plan="entrance",
                       style=f"dungeon_{n}", zone=zone, at=.9, coast=n in (1, 4))
    for zone, (style, sites) in SITES.items():
        for i, (key, name, plan) in enumerate(sites):
            yield dict(key=f"poi_{zone}_{key}", name=name, kind="landmark", faction="none", plan=f"site_{plan}", style=style,
                       zone=zone, at=(i + .5) / len(sites))


def choose_sites(land_json, land_ppm, everything, places, zones):
    import numpy as np
    from PIL import Image
    from scipy import ndimage

    Image.MAX_IMAGE_PIXELS = None
    world = json.loads(open(land_json, encoding="utf8").read())
    pixels = np.asarray(Image.open(land_ppm)).astype(np.uint32)
    code = (pixels[..., 0] << 16) | (pixels[..., 1] << 8) | pixels[..., 2]
    size = code.shape[0]
    assert size == world["map_tiles"], "the map needs --step 1"
    colour = {int(t["color"], 16): t for t in reversed(list(TERRAIN.values()))}
    walk, dry, deep = (np.zeros(code.shape, bool) for _ in range(3))
    for value in np.unique(code):
        t = colour[int(value)]
        walk[code == value] = t.get("walkable", True)
        dry[code == value] = t.get("walkable", True) and not t["code"].startswith("water")
        deep[code == value] = t["code"] == "water_deep"
    labels, _ = ndimage.label(walk)
    main = labels == np.bincount(labels.ravel())[1:].argmax() + 1
    good = dry & main
    count = lambda bad: np.pad(bad.cumsum(0, dtype=np.int32).cumsum(1, dtype=np.int32), ((1, 0), (1, 0)))
    not_dry, not_walkable = count(~good), count(~main)
    near_sea = ndimage.uniform_filter(deep.astype(np.float32), 61, mode="nearest") > 1e-4  # deep water at 30 tiles or less
    region_of = voronoi(world, size)
    home = {"seal": (.18 * size, .5 * size), "veil": (.82 * size, .5 * size)}
    regions = {r["id"]: r for r in world["regions"]}
    race_region = {(p["kind"], p["race"]): p["region"] for p in world["pois"] if p["race"]}
    avoid = [(p["x"], p["y"]) for p in world["pois"] if p["kind"] != 2]
    kinds = {z["zone_id"]: z for z in zones}
    taken = []
    starters = [region for (kind, _), region in race_region.items() if kind == 1]
    homes = sorted(race_region.values())
    # Land of the start locations: the smaller the province, the more it hurts to lose it.
    first_steps = [((region_of == r) & good) for r in starters]
    first_steps = [(min(1, 10000 / land.sum()), count(land)) for land in first_steps]

    def members(zone):
        z = kinds[zone]
        ids = z.get("regions") or [race_region[(1 if z["kind"] == "starter" else 2, z["race_id"])]]
        near = lambda i: min(math.dist((regions[i]["x"], regions[i]["y"]), h) for h in home.values())
        return sorted(ids, key=near)

    # Where a race begins is decided by the generator: the square goes there.
    begins = []
    for place in (p for p in places if p["kind"] == "start_location"):
        poi = next(p for p in world["pois"] if p["kind"] == 1 and p["race"] == place["race_id"])
        plan = everything[place["plan"]][0]
        place["x"], place["y"] = int(poi["x"]), int(poi["y"])
        begins.append((place["x"] - plan.origin[0] + plan.width / 2, place["y"] - plan.origin[1] + plan.height / 2, plan.width, plan.height))

    # Big plans first: a city has few sites, a camp fire has thousands.
    for place in sorted((p for p in places if p["kind"] != "start_location"), key=lambda p: -everything[p["plan"]][0].width * everything[p["plan"]][0].height):
        plan, ids = everything[place["plan"]][0], members(place["zone"])
        margin = 5
        w, h = plan.width + 2 * margin, plan.height + 2 * margin
        step = 4
        # Some provinces of a home are a strip of beach. Its places may stand in the
        # next home: they still belong to their own province ("region" in the file).
        at_home = kinds[place["zone"]]["kind"] in ("starter", "capital")
        rows_in, cols_in = (np.where(np.isin(region_of, ids).any(axis))[0] for axis in (1, 0))
        if at_home:
            rows_in, cols_in = np.clip(rows_in, 200, None), np.clip(cols_in, 200, None)
            rows_in, cols_in = [rows_in[0] - 160, rows_in[-1] + 160], [cols_in[0] - 160, cols_in[-1] + 160]
        ys, xs = np.mgrid[max(8, rows_in[0] - h):min(size - h - 8, rows_in[-1]):step, max(8, cols_in[0] - w):min(size - w - 8, cols_in[-1]):step]
        inside = lambda total: total[ys + h, xs + w] - total[ys, xs + w] - total[ys + h, xs] + total[ys, xs]
        wet = inside(not_dry)
        cx, cy = xs + w // 2, ys + h // 2
        mine = np.isin(region_of[cy, cx], ids)
        ok = mine | (np.isin(region_of[cy, cx], homes) if at_home else False)
        for x, y in avoid:
            gap = 12
            ok &= (np.abs(cx - x) > w / 2 + gap) | (np.abs(cy - y) > h / 2 + gap)
        if place["kind"] == "capital":       # its own graveyard moves inside
            grave = [(p["x"], p["y"]) for p in world["pois"] if p["kind"] > 2 and p["region"] != ids[0]]
            # The plan covers the water under it, so the driest site is enough.
            ok = np.ones(cx.shape, bool)
            for x, y in [(p["x"], p["y"]) for p in world["pois"] if p["kind"] == 1]:
                ok &= (np.abs(cx - x) > w / 2 + 30) | (np.abs(cy - y) > h / 2 + 30)
            sea = inside(not_dry) + 4 * inside(not_walkable)
            for x, y in grave:
                ok &= (np.abs(cx - x) > w / 2 + 12) | (np.abs(cy - y) > h / 2 + 12)
        for x, y, tw, th in begins:
            ok &= (np.abs(cx - x) > (w + tw) / 2) | (np.abs(cy - y) > (h + th) / 2)
        for x, y, tw, th in taken:
            gap = 100 if place["kind"] == "capital" else 24
            ok &= (np.abs(cx - x) > (w + tw) / 2 + gap) | (np.abs(cy - y) > (h + th) / 2 + gap)
        if place.get("coast"):
            ok &= near_sea[cy, cx]
        if place["kind"] != "capital":
            ok &= inside(not_walkable) == 0
            if (ok & (wet == 0)).any():
                ok &= wet == 0
            else:
                print(place["key"], "stands in shallow water")
        if not ok.any():
            raise SystemExit(f"no site for {place['key']} in regions {ids}")
        wanted = regions[ids[min(len(ids) - 1, int(place.get("at", 0) * len(ids)))]]
        tx, ty = wanted["x"], wanted["y"]
        cost = np.hypot(cx - tx, cy - ty)
        if place["kind"] == "capital":
            cost = sea + sum(weight * inside(land) for weight, land in first_steps) + 8 * cost
        if place["kind"] == "camp":          # each side comes from its own home
            hx, hy = home[place["faction"]]
            cost = np.hypot(cx - hx, cy - hy)
            low = np.quantile(cost[ok], .12)
            cost = np.abs(cost - low)
        if place["kind"] == "landmark":      # spread them, not all by the centre
            angle = 2.4 * sum(place["key"].encode())
            cost = np.hypot(cx - tx - 95 * math.cos(angle), cy - ty - 95 * math.sin(angle)) + 100 * ~mine
        best = np.where(ok, cost, np.inf).argmin()
        if place["kind"] == "capital":
            print(place["key"], "corners of water under the plan:", int(sea.flat[best]))
        px, py = int(xs.flat[best]) + margin, int(ys.flat[best]) + margin
        place["x"], place["y"] = px + plan.origin[0], py + plan.origin[1]
        if region_of[place["y"], place["x"]] not in ids:
            # Its centre may still be in the zone, a few tiles from the border.
            place["region"] = int(region_of[cy, cx].flat[best]) if mine.flat[best] else ids[0]
            print(place["key"], "stands outside its province")
        taken.append((px + plan.width / 2, py + plan.height / 2, plan.width, plan.height))


def voronoi(world, size):
    """The province of every corner, from the seeds of the generator (generator.cpp, region_seed)."""
    import numpy as np

    mask = 0xFFFFFFFF

    def mix(seed, salt):
        z = (seed + 0x9E3779B97F4A7C15 * (salt + 1)) & (2 ** 64 - 1)
        z = ((z ^ (z >> 30)) * 0xBF58476D1CE4E5B9) & (2 ** 64 - 1)
        z = ((z ^ (z >> 27)) * 0x94D049BB133111EB) & (2 ** 64 - 1)
        return ((z ^ (z >> 31)) >> 32) & mask

    def unit(seed, x, y):
        h = seed ^ (x * 0x27D4EB2D & mask) ^ (y * 0x165667B1 & mask)
        h ^= h >> 16
        h = h * 0x7FEB352D & mask
        h ^= h >> 15
        h = h * 0x846CA68B & mask
        h ^= h >> 16
        return (h >> 8) / 16777216

    seed, cell = mix(world["seed"], 8), 256
    n = size // cell
    axis = np.arange(size) + .5
    best = np.full((size, size), np.inf)
    out = np.zeros((size, size), np.int32)
    for j in range(n):
        for i in range(n):
            sx, sy = (i + .15 + .7 * unit(seed, i, j)) * cell, (j + .15 + .7 * unit(seed + 1 & mask, i, j)) * cell
            box = slice(max(0, (j - 1) * cell), (j + 2) * cell), slice(max(0, (i - 1) * cell), (i + 2) * cell)
            d = (axis[box[1]][None, :] - sx) ** 2 + (axis[box[0]][:, None] - sy) ** 2
            closer = d < best[box]
            best[box][closer] = d[closer]
            out[box][closer] = j * n + i + 1
    return out


def write(files, world):
    for path, text in files.items():
        path.write_text(text, "utf8", newline="\n")
    keep = ("key", "name", "kind", "race_id", "faction", "plan", "style", "x", "y", "region")
    row = lambda value: json.dumps(value, ensure_ascii=False)
    notes = ("Lugares del continente (docs/sistemas/22, Lugares). Generado por tools/world/places.py: los nombres y los sitios se "
             "cambian allí. x, y: casilla donde cae el origin de la planta. Las coordenadas valen solo para esta semilla y este "
             "tamaño; en otro mundo solo se colocan las capitales. styles: valores de los {nombres} de las plantas compartidas.")
    text = [
        "{", f'  "notes": {row(notes)},', f'  "seed": {world["seed"]},', '  "map_chunks": 64,',
        '  "styles": {', ",\n".join(f"    {row(k)}: {row(v)}" for k, v in small.STYLES.items()), "  },", '  "places": [',
        ",\n".join("    " + row({k: p[k] for k in keep if k in p}) for p in world["places"]), "  ]", "}"]
    (OUT / "places.json").write_text("\n".join(text) + "\n", "utf8", newline="\n")
    print(f"{len(files)} plans, {len(world['places'])} places")


def main():
    everything = plans()
    files = {STRUCTURES / f"{name}.json": plan.to_json(note) for name, (plan, note) in everything.items()}
    if sys.argv[1:] == ["--check"]:
        old = [p.name for p, text in files.items() if not p.exists() or p.read_text("utf8") != text]
        if old:
            raise SystemExit("out of date, run tools/world/places.py: " + ", ".join(old))
        return
    if sys.argv[1:2] == ["--show"]:
        world = json.loads((OUT / "places.json").read_text("utf8"))
        place = next((p for p in world["places"] if p["key"] == sys.argv[2]), None)
        if not place or "plan" not in place:
            raise SystemExit(f"no place with a plan is called {sys.argv[2]}")
        plan = everything[place["plan"]][0]
        plan.name, plan.style = place["name"], small.STYLES.get(place.get("style"), {})
        with open(sys.argv[3], "w", encoding="utf8", newline="\n") as out:
            out.write(plan.styled(plan.to_json()))
        return
    if sys.argv[1:] == ["--plans"]:
        write(files, json.loads((OUT / "places.json").read_text("utf8")))
        return
    zones = json.loads((DATA / "s17_zones" / "zones.json").read_text("utf8"))["zones"]
    places = list(rows(everything, zones))
    choose_sites(sys.argv[1], sys.argv[2], everything, places, zones)
    write(files, {"seed": json.loads(open(sys.argv[1], encoding="utf8").read())["seed"], "places": places})


if __name__ == "__main__":
    main()
