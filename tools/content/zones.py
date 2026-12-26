"""Zones, levels and sides, as in the table of odd/tasks/juego-completo.md.

`order` gives the id ranges: creatures 2000 + 20 x order, zone pieces 5000 + 20 x order.
"""

SEAL, VEIL, DISPUTED = "SEAL", "VEIL", "DISPUTED"


def _zone(order, name, side, low, high):
    return {"order": order, "name": name, "side": side, "min": low, "max": high}


ZONES = {
    20: _zone(0, "Marcas del Concilio", SEAL, 9, 18),
    22: _zone(1, "Sierra de la Plata Negra", SEAL, 17, 26),
    24: _zone(2, "Costa de los Calafates", SEAL, 25, 33),
    26: _zone(3, "Bosque de Mag Mell", SEAL, 32, 40),
    28: _zone(4, "Páramos de la Vigilia", SEAL, 38, 46),
    29: _zone(5, "Confín de los Relojes", SEAL, 45, 53),
    40: _zone(6, "Islas del Sudario", SEAL, 51, 58),
    21: _zone(7, "Costas del Juramento", VEIL, 9, 18),
    23: _zone(8, "Marismas de los Remeros", VEIL, 17, 26),
    25: _zone(9, "Estepa de los Tratos", VEIL, 25, 33),
    27: _zone(10, "Bosques de Piedra", VEIL, 32, 40),
    31: _zone(11, "Riberas de Antilia", VEIL, 38, 46),
    33: _zone(12, "Colmillos de Thule", VEIL, 45, 53),
    41: _zone(13, "Arenas del Fin del Mapa", VEIL, 51, 58),
    30: _zone(14, "Tierras Rasgadas", DISPUTED, 40, 50),
    32: _zone(15, "Bosque Partido", DISPUTED, 46, 54),
    34: _zone(16, "Desierto de la Sed", DISPUTED, 50, 58),
    36: _zone(17, "Cima del Velo", DISPUTED, 56, 60),
    42: _zone(27, "Prados de Frislanda", SEAL, 9, 18),
    44: _zone(28, "Cumbres de la Escarcha", SEAL, 18, 27),
    43: _zone(29, "Tundra de los Libres", VEIL, 9, 18),
    45: _zone(30, "Fiordos de Buss", VEIL, 18, 27),
    46: _zone(31, "Costa Franca", DISPUTED, 22, 31),
    47: _zone(32, "Collados del Peregrino", DISPUTED, 29, 38),
    48: _zone(33, "Selva de los Mapas", DISPUTED, 35, 44),
}

# Starting zone of each race: its zone id is the race id.
START_ZONES = {
    1: _zone(18, "Campos del Desembarco", SEAL, 1, 10),
    2: _zone(19, "Valle de los Fundidores", SEAL, 1, 10),
    3: _zone(20, "Bosques de la Primera Niebla", SEAL, 1, 10),
    4: _zone(21, "Talleres de Alambique", SEAL, 1, 10),
    5: _zone(22, "Valle de las Cadenas Rotas", VEIL, 1, 10),
    6: _zone(23, "Pinares de Buss", VEIL, 1, 10),
    7: _zone(24, "Muelles de la Primera Ciudad", VEIL, 1, 10),
    8: _zone(25, "Cementerios de Último Puerto", VEIL, 1, 10),
}

# Capitals: only peaceful animals. They share one range of creatures (2520-2539).
CAPITALS = {
    11: _zone(26, "Puerto Borondón", SEAL, 1, 60),
    12: _zone(26, "Hondaveta", SEAL, 1, 60),
    13: _zone(26, "Tír na Ceo", SEAL, 1, 60),
    14: _zone(26, "Alambique", SEAL, 1, 60),
    15: _zone(26, "Gorthul", VEIL, 1, 60),
    16: _zone(26, "Sol Caído", VEIL, 1, 60),
    17: _zone(26, "Las Siete", VEIL, 1, 60),
    18: _zone(26, "Último Puerto", VEIL, 1, 60),
}


def base_entry(zone):
    return 2000 + 20 * zone["order"]
