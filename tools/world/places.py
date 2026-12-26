"""Where every place of the continent goes: writes the plans
(server/data/s22_worldgen/structures/) and places.json.

    tf_worldmap --natural 1 --terrain land.bin > land.json
    py tools/world/places.py land.json land.bin      # needs numpy and scipy; also writes roads.json
    py tools/world/places.py --roads land.json land.bin   # the land has changed, the places stay: only the roads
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
import roads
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
    42: ("Vado del Carnero", "town_ring", "Tres Molinos", "hamlet_well", "dwarf"),
    44: ("Portazgo Alto", "town_street", "El Último Mesón", "hamlet_yard", "dwarf"),
    43: ("Hoguera Larga", "town_ring", "Ventisca Vieja", "hamlet_yard", "orc"),
    45: ("Sal y Hueso", "town_cross", "Boca del Fiordo", "hamlet_well", "troll"),
}
# A second hamlet, halfway through the zone. In the disputed lands it belongs to nobody.
OUTPOSTS = {
    20: ("Majadas del Medio", "hamlet_yard", "human"), 22: ("Escoriales", "hamlet_well", "dwarf"), 24: ("Tablazón", "hamlet_yard", "human"),
    26: ("Umbral de Musgo", "hamlet_well", "elf"), 28: ("Tercera Guardia", "hamlet_well", "human"), 29: ("Y Cuarto", "hamlet_yard", "gnome"),
    40: ("Cabo Mortaja", "hamlet_yard", "human"), 21: ("Rueda Partida", "hamlet_yard", "orc"), 23: ("Palafitos de Sal", "hamlet_well", "undead"),
    25: ("A Medio Pago", "hamlet_well", "goblin"), 27: ("Corteza Fría", "hamlet_well", "troll"), 31: ("La Mitra Vacía", "hamlet_yard", "goblin"),
    33: ("Ceniza Mansa", "hamlet_well", "orc"), 41: ("Penúltima Sombra", "hamlet_yard", "undead"), 42: ("Majada Alta", "hamlet_yard", "elf"),
    44: ("Refugio del Alud", "hamlet_well", "gnome"), 43: ("Trineo Roto", "hamlet_well", "troll"), 45: ("Secadero Grande", "hamlet_yard", "troll"),
    46: ("Barracones de la Sal", "hamlet_yard", "free"), 47: ("Cruce de las Conchas", "hamlet_well", "free"), 48: ("Tinta Verde", "hamlet_yard", "free"),
    30: ("Encrucijada Rota", "hamlet_well", "free"), 32: ("Hojarasca", "hamlet_yard", "free"), 34: ("Siete Palmeras", "hamlet_well", "free"),
}
# name of the key: (name, zone). Whoever arrives by ship is welcome: a port belongs to nobody.
PORTS = {
    "lindes": ("Puerto de las Lindes", 20), "frislanda": ("Embarcadero de Frislanda", 42), "feria": ("Muelles de los Cuatro", 21),
    "thule": ("Varadero de Thule", 43), "franco": ("Puerto Franco", 46), "arena": ("Muelle de la Sed", 34), "sudario": ("Atraque del Sudario", 40),
}
CAMPS = {30: ("Puesto del Concilio", "Hogueras del Juramento"), 32: ("Atalaya del Bosque Partido", "Corro de las Dos Estaciones"),
         34: ("Pozo del Sello", "Aljibe de los Libres"), 36: ("Último Baluarte", "Antesala del Velo"),
         46: ("Cala del Concilio", "Cala del Juramento"), 47: ("Hospital de Peregrinos", "Campamento de los Descalzos"),
         48: ("Estación del Pergamino", "Nido de los Remeros")}
DUNGEONS = {1: ("La Nao sin Tripulación", 20, 21), 2: ("La Veta que Respira", 22, 23), 3: ("El Scriptorium Sumergido", 24, 25),
            4: ("El Vientre de Jasconius", 26, 27), 5: ("La Danza Macabra", 28, 31), 6: ("El Reloj de Mayda", 29, 33),
            7: ("La Séptima Ciudad", 40, 41), 8: ("El Corazón del Velo", 36, 36)}
STARTS = ["Campos del Desembarco", "Valle de los Fundidores", "Bosques de la Primera Niebla", "Talleres de Alambique",
          "Valle de las Cadenas Rotas", "Pinares de Buss", "Muelles de la Primera Ciudad", "Cementerios de Último Puerto"]
CITIES = ["Puerto Borondón", "Hondaveta", "Tír na Ceo", "Alambique", "Gorthul", "Sol Caído", "Las Siete", "Último Puerto"]
# zone: (style, [(name of the key, name, plan)])
SITES = {
    1: ("green", [("primera_cruz", "La Primera Cruz", "chapel"), ("barco_cuarentena", "Barco en Cuarentena", "shipwreck"), ("granja_quemada", "Granja Quemada", "farm"),
        ("era_vacia", "La Era Vacía", "farm"), ("playa_primera", "La Primera Playa", "shipwreck")]),
    2: ("north", [("galeria_caliente", "Galería Caliente", "mine"), ("horno_frio", "El Horno Frío", "tower"), ("tumba_capataz", "Tumba del Capataz", "graves"),
        ("fundicion_sorda", "La Fundición Sorda", "mine"), ("puente_pesas", "El Patio de las Pesas", "campsite")]),
    3: ("green", [("claro_sin_nombre", "Claro sin Nombre", "circle"), ("fuente_velada", "Fuente Velada", "spring"), ("arco_roto", "Arco Roto", "chapel"),
        ("columpio", "El Columpio de Nadie", "campsite"), ("piedra_cantora", "La Piedra Cantora", "tower")]),
    4: ("green", [("fuente_hirviente", "Fuente Hirviente", "spring"), ("carro_estallado", "El Carro Estallado", "campsite"), ("torre_lentes", "Torre de las Lentes", "tower"),
        ("chatarral", "El Chatarral", "battlefield"), ("molino_viento", "El Molino que Gira al Revés", "farm")]),
    5: ("dead", [("remo_partido", "Remo Partido", "shipwreck"), ("campo_grilletes", "Campo de los Grilletes", "battlefield"), ("fogata_libres", "Fogata de los Libres", "campsite"),
        ("cantera_amos", "La Cantera de los Amos", "mine"), ("tambor", "La Piedra Tambor", "circle")]),
    6: ("north", [("abuelo_piedra", "El Abuelo de Piedra", "circle"), ("lenador", "Cabaña del Leñador", "farm"), ("claro_cuervos", "Claro de los Cuervos", "graves"),
        ("nido_tormenta", "El Nido de la Tormenta", "tower"), ("arroyo_salmon", "El Arroyo del Salmón Tuerto", "spring")]),
    7: ("coast", [("alijo", "El Alijo", "campsite"), ("muelle_hundido", "Muelle Hundido", "dock"), ("almacen_vacio", "Almacén Vacío", "farm"),
        ("lonja", "La Lonja sin Techo", "chapel"), ("garita_aduana", "La Garita de la Aduana", "tower")]),
    8: ("swamp", [("fosa", "La Fosa Común", "graves"), ("capilla", "Capilla de Fray Osorio", "chapel"), ("barco_peste", "El Barco de la Peste", "shipwreck"),
        ("charca_faroles", "La Charca de los Faroles", "spring"), ("rueda_carro", "El Carro de los Muertos", "campsite")]),
    20: ("green", [("valla_quemada", "La Valla Quemada", "farm"), ("campo_banderas", "Campo de las Banderas", "battlefield"), ("guarida_bandidos", "Guarida de los Sinbandera", "campsite"), ("mirador_nao", "Mirador de la Nao", "tower"),
        ("molino_dos", "El Molino de Dos Dueños", "farm"), ("ermita_lindes", "La Ermita de las Lindes", "chapel"), ("vado_pago", "El Vado del Pago", "spring")]),
    22: ("north", [("mina_mercurio", "Mina del Mercurio", "mine"), ("casa_udo", "Las Cuentas de Udo", "tower"), ("sello_plata", "El Sello de Plata", "circle"), ("mineros", "Cementerio de los Mineros", "graves"),
        ("capilla_grisu", "La Capilla del Grisú", "chapel"), ("hornos_viejos", "Los Hornos Viejos", "tower"), ("mula", "Donde Cayó la Mula", "campsite")]),
    24: ("coast", [("astillero_mudo", "El Astillero Mudo", "dock"), ("barco_arbol", "El Barco que Quiso ser Bosque", "shipwreck"), ("buzos", "Campamento de los Buzos", "campsite"), ("faro_ciego", "El Faro Ciego", "tower"),
        ("cordeleria", "La Cordelería", "farm"), ("salinas", "Las Salinas", "spring"), ("quilla_varada", "La Quilla Varada", "shipwreck")]),
    26: ("green", [("baile", "El Baile que no Acaba", "circle"), ("fuente_olvido", "Fuente de la Juventud Ajena", "spring"), ("mesa_puesta", "La Mesa Puesta", "campsite"), ("hermano_eithne", "Las Piedras del Hermano", "graves"),
        ("roble_musicos", "El Roble de los Músicos", "circle"), ("puerta_monticulo", "La Puerta del Montículo", "chapel"), ("zapatos", "El Prado de los Zapatos", "battlefield")]),
    28: ("dead", [("muro", "El Muro sin Otro Lado", "tower"), ("garita_vacia", "La Garita Vacía", "campsite"), ("primer_blanco", "Donde Falta el Suelo", "rift"), ("vigias", "Tumbas de los Vigías", "graves"),
        ("campana_muda", "La Campana Muda", "chapel"), ("turba", "Los Turbales", "mine"), ("ultimo_fuego", "El Último Fuego", "campsite")]),
    29: ("north", [("campanario", "El Campanario Adelantado", "chapel"), ("taller_retorta", "Taller de Retorta", "farm"), ("reloj_sol", "El Reloj de las Doce Sombras", "circle"), ("mina_engranajes", "Mina de los Engranajes", "mine"),
        ("puente_minutos", "El Cementerio de los Minutos", "graves"), ("estacion_vapor", "La Estación de Vapor", "campsite"), ("pendulo_roto", "El Péndulo Roto", "tower")]),
    40: ("coast", [("redes_nombres", "La Playa de los Nombres", "dock"), ("compania", "Tumbas de la Compañía", "graves"), ("barca_volcada", "La Barca Volcada", "shipwreck"), ("borde_mapa", "El Borde del Pergamino", "rift"),
        ("faro_sudario", "El Faro de Sudario", "tower"), ("ermita_ahogados", "La Ermita de los Ahogados", "chapel"), ("salazon", "La Salazón", "farm")]),
    21: ("dead", [("pozo_juramento", "El Pozo del Juramento", "spring"), ("piedras_cuatro", "Las Cuatro Piedras", "circle"), ("naufragio_gemelo", "El Naufragio Gemelo", "shipwreck"), ("campo_cadenas", "Campo de las Cadenas", "battlefield"),
        ("fuerte_madera", "El Fuerte a Medias", "tower"), ("mercadillo", "El Mercadillo de los Cuatro", "campsite"), ("huerta_salada", "La Huerta Salada", "farm")]),
    23: ("swamp", [("galera_amos", "La Galera de los Amos", "shipwreck"), ("banco_remeros", "El Banco de los Remeros", "dock"), ("brecha_sangrante", "La Herida de la Marisma", "rift"), ("ermita_hundida", "La Ermita Hundida", "chapel"),
        ("cabrestante", "El Cabrestante", "campsite"), ("tumba_comitre", "La Tumba del Cómitre", "graves"), ("manantial_negro", "El Manantial Negro", "spring")]),
    25: ("south", [("subasta", "La Subasta", "campsite"), ("recuerdos", "Los que Vendieron Demasiado", "graves"), ("carro_mapas", "Imprenta de Cornado", "farm"), ("torre_peaje", "La Torre del Peaje", "tower"),
        ("posta_quemada", "La Posta Quemada", "farm"), ("duna_contratos", "La Duna de los Contratos", "battlefield"), ("oraculo", "El Oráculo de Alquiler", "chapel")]),
    27: ("north", [("durmientes", "Los Durmientes", "circle"), ("fuente_toba", "La Fuente de Toba", "spring"), ("lenadores", "Campamento de los Leñadores", "campsite"), ("cantera", "La Cantera Viva", "mine"),
        ("serreria", "La Serrería Muda", "farm"), ("osario_musgo", "El Osario de Musgo", "graves"), ("mirador_raices", "El Mirador de las Raíces", "tower")]),
    31: ("green", [("arca_tributo", "El Arca del Tributo", "chapel"), ("embarcadero", "Embarcadero de los Recaudadores", "dock"), ("ropa_vacia", "Los Trajes Vacíos", "graves"), ("huerto_borrado", "El Huerto a Medio Borrar", "farm"),
        ("sexta_puerta", "La Sexta Puerta", "tower"), ("molino_diezmo", "El Molino del Diezmo", "mine"), ("pila_seca", "La Pila Seca", "spring")]),
    33: ("dead", [("volcan_apagado", "La Boca Apagada", "mine"), ("trono_antiguo", "El Trono de los Antiguos Amos", "tower"), ("pacto", "La Piedra del Pacto", "circle"), ("mercado_brazos", "El Mercado de Brazos", "battlefield"),
        ("forja_reyes", "La Forja de los Reyes", "mine"), ("puente_ceniza", "El Campamento de Ceniza", "campsite"), ("aguas_termales", "Las Aguas Tibias", "spring")]),
    41: ("south", [("corte", "El Corte", "rift"), ("caravana", "La Caravana Detenida", "campsite"), ("retrato", "El Retrato que se Mueve", "chapel"), ("pecios_arena", "Pecios en la Arena", "shipwreck"),
        ("hoja_doblada", "La Hoja Doblada", "tower"), ("oasis_tinta", "El Oasis de Tinta", "spring"), ("osamenta", "La Osamenta", "graves")]),
    30: ("dead", [("pueblo_nadie", "Tierra de Nadie", "farm"), ("trinchera", "La Trinchera de los Dos Lados", "battlefield"), ("grieta_madre", "La Grieta Madre", "rift"), ("ermita_paz", "La Ermita sin Bandera", "chapel"),
        ("puente_medio", "El Puente de en Medio", "tower"), ("mercado_treguas", "El Mercado de las Treguas", "campsite")]),
    32: ("green", [("dos_estaciones", "El Árbol de las Dos Estaciones", "circle"), ("desertores", "Campamento de los Desertores", "campsite"), ("costura", "La Costura", "rift"),
        ("nieve_otono", "Donde Nieva sobre las Hojas", "graves"), ("cabana_costurera", "La Cabaña de la Costurera", "farm"), ("manantial_doble", "El Manantial Doble", "spring")]),
    34: ("south", [("agua_olvido", "El Agua que Olvida", "spring"), ("bebedores", "Los Bebedores", "campsite"), ("puerta_septima", "Las Siete Losas", "circle"), ("caravana_muerta", "La Caravana Muerta", "graves"),
        ("ciudad_adobe", "La Ciudad de Adobe", "chapel"), ("cantera_sal", "La Cantera de Sal", "mine")]),
    36: ("north", [("mesa_firmas", "La Mesa de las Ocho Firmas", "circle"), ("duelo", "El Llano del Duelo", "battlefield"), ("mirador_blanco", "Mirador del Blanco", "tower")]),
    42: ("green", [("redil_piedra", "El Redil de Piedra", "farm"), ("menhir_torcido", "El Menhir Torcido", "circle"), ("queseria", "La Quesería de Baldo", "campsite"), ("rebano_blanco", "Donde Desapareció el Rebaño", "graves"), ("mina_carbon", "La Carbonera", "mine"), ("torre_pastor", "La Torre del Pastor", "tower"), ("abrevadero", "El Abrevadero", "spring")]),
    44: ("north", [("puerto_nieve", "El Collado Cerrado", "battlefield"), ("campana_nieve", "La Campana de la Nieve", "chapel"), ("cueva_oso", "La Osera", "mine"), ("trineos", "El Cementerio de Trineos", "graves"), ("faro_montana", "El Faro de Montaña", "tower"), ("lago_helado", "El Lago que Cruje", "spring"), ("ventisquero", "El Ventisquero", "campsite")]),
    43: ("north", [("cadena_mayor", "La Cadena Mayor", "battlefield"), ("tienda_consejo", "La Tienda del Consejo", "campsite"), ("mamut", "El Coloso Dormido", "graves"), ("fuente_vapor", "La Fuente que Humea", "spring"), ("piedra_renos", "La Piedra de los Renos", "circle"), ("puesto_trampero", "El Puesto del Trampero", "farm"), ("garita_amos", "La Garita de los Amos", "tower")]),
    45: ("coast", [("ballenero", "El Ballenero Varado", "shipwreck"), ("secadero_redes", "El Muelle de las Redes", "dock"), ("runa_marea", "La Runa de la Marea", "circle"), ("casa_larga", "La Casa Larga", "chapel"), ("cala_focas", "La Cala de las Focas", "campsite"), ("tumba_patron", "La Tumba del Patrón", "graves"), ("cuevas_sal", "Las Cuevas de Sal", "mine")]),
    46: ("coast", [("lazareto", "El Lazareto", "chapel"), ("contrabandistas", "La Cueva de los Contrabandistas", "mine"), ("galeon", "El Galeón Partido", "shipwreck"), ("almadraba", "La Almadraba", "dock"), ("tasacion", "La Casa de Tasación", "farm"), ("horca", "El Llano de la Horca", "battlefield"), ("faro_franco", "El Faro sin Dueño", "tower")]),
    47: ("green", [("ermita_conchas", "La Ermita de las Conchas", "chapel"), ("hospital_viejo", "El Hospital Viejo", "farm"), ("mojon_cien", "El Mojón Cien", "circle"), ("penitentes", "El Campo de los Penitentes", "campsite"), ("fuente_tres_canos", "La Fuente de los Tres Caños", "spring"), ("reliquias", "El Mercado de Reliquias", "graves"), ("castillo_ladron", "El Castillo del Barón Ladrón", "tower")]),
    48: ("green", [("arbol_atlas", "El Árbol Atlas", "circle"), ("imprenta_perdida", "La Imprenta Perdida", "farm"), ("tinteros", "Los Tinteros", "spring"), ("exploradores", "El Campamento de los Exploradores", "campsite"), ("templo_brujula", "El Templo de la Brújula", "chapel"), ("margen_monstruos", "El Margen de los Monstruos", "graves"), ("grieta_tinta", "La Grieta de Tinta", "rift")]),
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
    for zone, (name, plan, style) in OUTPOSTS.items():
        yield dict(key=f"outpost_{zone}", name=name, kind="hamlet", faction=side[zone], plan=plan, style=style, zone=zone,
                   at=.3 if zone in SETTLEMENTS else .5)
    for key, (name, zone) in PORTS.items():
        yield dict(key=f"port_{key}", name=name, kind="port", faction="none", plan="port_north", style="free", zone=zone, at=.0)


class Continent:
    """The ground of a continent, cut out of the world: tables to ask how much of a box is dry."""
    MARGIN = 96

    def __init__(self, world, terrain, number):
        import numpy as np
        from scipy import ndimage

        cell, size = 256, world["map_tiles"]
        own = [r for r in world["regions"] if r["continent"] == number]
        cells = [((r["id"] - 1) % (size // cell), (r["id"] - 1) // (size // cell)) for r in own]
        self.x0, self.y0 = (max(0, (min(c[a] for c in cells) - 1) * cell) for a in (0, 1))
        x1, y1 = (min(size, (max(c[a] for c in cells) + 2) * cell) for a in (0, 1))
        self.regions = {r["id"]: r for r in own}
        ground = np.array(terrain[self.y0:y1, self.x0:x1])
        table = lambda test: np.array([test(TERRAIN_BY_ID.get(i)) for i in range(256)])
        walk = table(lambda t: bool(t and t.get("walkable", True)))[ground]
        dry = table(lambda t: bool(t and t.get("walkable", True) and not t["code"].startswith("water")))[ground]
        self.deep = table(lambda t: bool(t and t["code"] == "water_deep"))[ground]
        labels, _ = ndimage.label(walk)
        main = labels == np.bincount(labels.ravel())[1:].argmax() + 1
        count = lambda bad: np.pad(bad.cumsum(0, dtype=np.int32).cumsum(1, dtype=np.int32), ((1, 0), (1, 0)))
        self.not_dry, self.not_walkable, self.sea = count(~(dry & main)), count(~main), count(self.deep)
        self.water = walk & ~dry
        self.main = main
        self.region_of = voronoi(world, self.x0, self.y0, ground.shape, self.regions)


TERRAIN_BY_ID = {t["id"]: t for t in TERRAIN.values()}


def choose_sites(world, terrain, everything, places):
    """Writes the x, y of every place, and returns the ground of each continent."""
    import numpy as np

    lands = {}
    for number in sorted({r["continent"] for r in world["regions"]}):
        land = lands[number] = Continent(world, terrain, number)
        own = [p for p in places if any(r["zone"] == p["zone"] for r in land.regions.values())]
        pois = [p for p in world["pois"] if p["continent"] == number]
        choose_on(land, own, pois, everything, np)
        print(f"continente {number}: {len(own)} lugares")
    return lands


def choose_on(land, places, pois, everything, np):
    height, width = land.main.shape
    by_level = lambda zone: sorted((r for r in land.regions.values() if r["zone"] == zone), key=lambda r: (r["level"], r["id"]))
    taken = []

    # Where a race begins is decided by the generator: the square goes there.
    for place in (p for p in places if p["kind"] == "start_location"):
        poi = next(p for p in pois if p["kind"] == 1 and p["race"] == place["race_id"])
        plan = everything[place["plan"]][0]
        place["x"], place["y"] = int(poi["x"]), int(poi["y"])
        taken.append((place["x"] - land.x0 - plan.origin[0] + plan.width / 2, place["y"] - land.y0 - plan.origin[1] + plan.height / 2, plan.width, plan.height, 30))
    avoid = [(p["x"] - land.x0, p["y"] - land.y0) for p in pois if p["kind"] in (3, 4)]

    # First what is hard to place: the ports, then the big plans.
    order = lambda p: (p["kind"] != "port", -everything[p["plan"]][0].width * everything[p["plan"]][0].height)
    for place in sorted((p for p in places if p["kind"] != "start_location"), key=order):
        members = by_level(place["zone"])
        ids = [r["id"] for r in members]
        wanted = members[min(len(members) - 1, int(place.get("at", 0) * len(members)))]
        if place["kind"] == "camp":           # one of each side, not far from each other, at the way in
            wanted = members[min(len(members) - 1, 1 if place["faction"] == "seal" else len(members) // 4)]
        tx, ty = wanted["x"] - land.x0, wanted["y"] - land.y0
        best = None
        for plan_name in (("port_north", "port_south") if place["kind"] == "port" else (place["plan"],)):
            plan = everything[plan_name][0]
            margin = 0 if place["kind"] == "port" else 5
            w, h = plan.width + 2 * margin, plan.height + 2 * margin
            near = 900 if place["kind"] == "port" or place.get("coast") else 330
            ys, xs = np.mgrid[max(8, int(ty) - near):min(height - h - 8, int(ty) + near):4, max(8, int(tx) - near):min(width - w - 8, int(tx) + near):4]
            inside = lambda total, a=0, b=h: total[ys + b, xs + w] - total[ys + a, xs + w] - total[ys + b, xs] + total[ys + a, xs]
            cx, cy = xs + w // 2, ys + h // 2
            ok = np.isin(land.region_of[cy, cx], ids)
            for x, y in avoid:
                ok &= (np.abs(cx - x) > w / 2 + 12) | (np.abs(cy - y) > h / 2 + 12)
            for x, y, tw, th, apart in taken:
                ok &= (np.abs(cx - x) > (w + tw) / 2 + apart) | (np.abs(cy - y) > (h + th) / 2 + apart)
            cost = np.hypot(cx - tx, cy - ty)
            if place["kind"] == "port":
                sea, shore = ((0, 12), (22, h)) if plan_name == "port_north" else ((h - 12, h), (0, h - 22))
                ok &= (inside(land.sea, *sea) >= .97 * 12 * w) & (inside(land.not_walkable, *shore) == 0)
                cost = cost + .5 * inside(land.not_dry, *shore)
            elif place["kind"] == "capital":  # the plan covers the water under it, so the driest site is enough
                cost = inside(land.not_dry) + 4 * inside(land.not_walkable) + 2 * cost
            else:
                ok &= inside(land.not_walkable) == 0
                cost = cost + 3 * inside(land.not_dry)
                if place.get("coast"):
                    far = 30
                    a, b, c, d = np.clip(ys - far, 0, height), np.clip(ys + h + far, 0, height), np.clip(xs - far, 0, width), np.clip(xs + w + far, 0, width)
                    ok &= land.sea[b, d] - land.sea[a, d] - land.sea[b, c] + land.sea[a, c] > 40
            if place["kind"] == "landmark":  # spread them, not all by the centre
                angle = 2.4 * sum(place["key"].encode())
                cost = cost + 40 * (1 + np.cos(np.arctan2(cy - ty, cx - tx) - angle))
            if ok.any():
                at = np.where(ok, cost, np.inf).argmin()
                if best is None or cost.flat[at] < best[0]:
                    best = float(cost.flat[at]), int(xs.flat[at]) + margin, int(ys.flat[at]) + margin, plan_name
        if best is None:
            raise SystemExit(f"no site for {place['key']} in zone {place['zone']}")
        _, px, py, place["plan"] = best
        plan = everything[place["plan"]][0]
        place["x"], place["y"] = land.x0 + px + plan.origin[0], land.y0 + py + plan.origin[1]
        if land.region_of[py + plan.origin[1], px + plan.origin[0]] not in ids:
            place["region"] = int(land.region_of[py + plan.height // 2, px + plan.width // 2])
        taken.append((px + plan.width / 2, py + plan.height / 2, plan.width, plan.height, 60 if place["kind"] in ("capital", "port") else 30))


def voronoi(world, x0, y0, shape, land):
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
    n = world["map_tiles"] // cell
    height, width = shape
    xs, ys = x0 + np.arange(width) + .5, y0 + np.arange(height) + .5
    best = np.full(shape, np.inf, np.float32)
    out = np.zeros(shape, np.int32)
    for number in land:                       # the coast belongs to the land behind it
        i, j = (number - 1) % n, (number - 1) // n
        sx, sy = (i + .15 + .7 * unit(seed, i, j)) * cell, (j + .15 + .7 * unit(seed + 1 & mask, i, j)) * cell
        box = (slice(max(0, (j - 1) * cell - y0), max(0, (j + 2) * cell - y0)), slice(max(0, (i - 1) * cell - x0), max(0, (i + 2) * cell - x0)))
        d = ((xs[box[1]][None, :] - sx) ** 2 + (ys[box[0]][:, None] - sy) ** 2).astype(np.float32)
        closer = d < best[box]
        best[box][closer] = d[closer]
        out[box][closer] = number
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
        "{", f'  "notes": {row(notes)},', f'  "seed": {world["seed"]},', '  "map_chunks": 256,',
        '  "styles": {', ",\n".join(f"    {row(k)}: {row(v)}" for k, v in small.STYLES.items()), "  },", '  "places": [',
        ",\n".join("    " + row({k: p[k] for k in keep if k in p}) for p in world["places"]), "  ]", "}"]
    (OUT / "places.json").write_text("\n".join(text) + "\n", "utf8", newline="\n")
    print(f"{len(files)} plans, {len(world['places'])} places")


def pave(lands, places, everything):
    lines = [line for number, land in sorted(lands.items()) for line in roads.build(number, land, places, everything)]
    (OUT / "roads.json").write_text(roads.to_json(lines), "utf8", newline="\n")
    print(f"{len(lines)} caminos")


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
    import numpy as np

    if sys.argv[1:2] == ["--roads"]:
        world, places = json.loads(open(sys.argv[2], encoding="utf8").read()), json.loads((OUT / "places.json").read_text("utf8"))["places"]
        terrain = np.memmap(sys.argv[3], np.uint8, "r", shape=(world["map_tiles"], world["map_tiles"]))
        pave({r["continent"]: Continent(world, terrain, r["continent"]) for r in {r["continent"]: r for r in world["regions"]}.values()}, places, everything)
        return
    zones = json.loads((DATA / "s17_zones" / "zones.json").read_text("utf8"))["zones"]
    places = list(rows(everything, zones))
    world = json.loads(open(sys.argv[1], encoding="utf8").read())
    terrain = np.memmap(sys.argv[2], np.uint8, "r", shape=(world["map_tiles"], world["map_tiles"]))
    lands = choose_sites(world, terrain, everything, places)
    write(files, {"seed": world["seed"], "places": places})
    pave(lands, places, everything)


if __name__ == "__main__":
    main()
