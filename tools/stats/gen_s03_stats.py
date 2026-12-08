"""Genera las tablas de atributos del sistema 03 (docs/sistemas/03-atributos-y-recursos.md).

Escribe en server/data/s03_stats/:
  class_level_stats.json   salud y maná base y los cinco atributos por clase y nivel (1-60)
  stat_conversion.json     agilidad por 1 % de crítico, intelecto por 1 % de crítico de hechizos
                           y agilidad por 1 % de esquiva, por clase y nivel
  combat_ratings.json      puntos de puntuación por 1 %, por tipo y nivel
  creature_level_stats.json salud, maná, armadura y poder de ataque base de las criaturas por nivel

Los valores de nivel 1 y el crecimiento medio por nivel son los de la tabla de la spec;
de 31 a 60 se extrapola con el mismo crecimiento. Después se pueden retocar a mano
(volver a ejecutar el script los sobrescribe).

    python tools/stats/gen_s03_stats.py
"""
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "server" / "data" / "s03_stats"
MAX_LEVEL = 60

# class_id: (salud n1, +salud/nivel, maná n1, +maná/nivel, (Fue, Agi, Agu, Int, Esp) n1, crecimiento)
CLASSES = {
    1: (60, 16, 0, 0, (23, 20, 22, 17, 18), (1.2, 0.7, 1.1, 0.2, 0.3)),    # Guerrero
    2: (55, 14, 60, 16, (22, 17, 21, 20, 20), (1.0, 0.4, 0.9, 0.6, 0.6)),  # Paladín
    3: (50, 13, 0, 0, (17, 25, 20, 18, 19), (0.4, 1.3, 0.8, 0.4, 0.5)),    # Cazador
    4: (48, 12, 0, 0, (18, 25, 19, 17, 18), (0.6, 1.3, 0.7, 0.2, 0.3)),    # Pícaro
    5: (42, 10, 110, 20, (15, 17, 17, 24, 25), (0.2, 0.3, 0.4, 1.1, 1.2)), # Sacerdote
    6: (52, 13, 70, 17, (20, 17, 21, 21, 22), (0.8, 0.4, 0.9, 0.8, 0.9)),  # Chamán
    7: (40, 10, 120, 21, (15, 17, 17, 25, 23), (0.2, 0.3, 0.4, 1.3, 1.0)), # Mago
    8: (45, 11, 100, 19, (16, 17, 18, 23, 24), (0.3, 0.3, 0.7, 1.0, 1.0)), # Brujo
    9: (48, 12, 80, 18, (18, 18, 19, 22, 23), (0.5, 0.5, 0.7, 0.9, 1.0)),  # Druida
    10: (50, 13, 0, 0, (19, 23, 20, 18, 21), (0.6, 1.1, 0.8, 0.3, 0.7)),   # Monje
}

# Conversión a nivel 60 (a nivel 1 vale la quinta parte; en medio, lineal):
# (agilidad por 1 % de crítico, intelecto por 1 % de crítico de hechizos o 0, agilidad por 1 % de esquiva)
CONVERSION_AT_60 = {
    1: (20.0, 0.0, 20.0), 2: (20.0, 54.0, 20.0), 3: (33.0, 0.0, 26.5), 4: (29.0, 0.0, 14.5),
    5: (20.0, 59.5, 20.0), 6: (20.0, 59.0, 20.0), 7: (20.0, 59.5, 20.0), 8: (20.0, 60.0, 20.0),
    9: (20.0, 60.0, 20.0), 10: (25.0, 0.0, 15.0),
}

# Puntos por 1 % a nivel 60; escala lineal con el nivel, con el nivel 10 como suelo
# (así 46 puntos de crítico a nivel 30 dan un 2 %, caso de prueba 18).
RATINGS_AT_60 = {
    "CRIT_MELEE": 46.0, "CRIT_RANGED": 46.0, "CRIT_SPELL": 46.0, "HASTE": 32.0,
    "HIT_MELEE": 32.0, "HIT_SPELL": 26.0, "DODGE": 40.0, "PARRY": 40.0, "BLOCK": 16.0,
}


def round_half_up(value):
    return int(value + 0.5)


def class_rows():
    rows = []
    for class_id, (hp1, hp_growth, mana1, mana_growth, stats1, growth) in CLASSES.items():
        for level in range(1, MAX_LEVEL + 1):
            n = level - 1
            row = {
                "class_id": class_id,
                "level": level,
                "base_health": hp1 + hp_growth * n,
                "base_mana": mana1 + mana_growth * n if mana1 else 0,
            }
            for name, start, per_level in zip(("strength", "agility", "stamina", "intellect", "spirit"), stats1, growth):
                row[name] = round_half_up(start + per_level * n)
            rows.append(row)
    return rows


def conversion_rows():
    rows = []
    for class_id, at60 in CONVERSION_AT_60.items():
        for level in range(1, MAX_LEVEL + 1):
            t = (level - 1) / (MAX_LEVEL - 1)
            values = [round(v / 5 + (v - v / 5) * t, 2) for v in at60]
            rows.append({"class_id": class_id, "level": level, "agi_per_crit": values[0],
                         "int_per_spell_crit": values[1], "agi_per_dodge": values[2]})
    return rows


def rating_table():
    return {name: [round(at60 * max(level, 10) / MAX_LEVEL, 2) for level in range(1, MAX_LEVEL + 1)]
            for name, at60 in RATINGS_AT_60.items()}


def creature_rows():
    rows = []
    for level in range(1, MAX_LEVEL + 1):
        n = level - 1
        rows.append({"level": level, "base_health": round_half_up(42 + 50 * n + 0.25 * n * n),
                     "base_mana": 60 + 25 * n, "base_armor": 20 * level, "attack_power": 2 * level + 10})
    return rows


def write_rows(path, header, key, rows):
    """Una fila por línea: así un ajuste a mano es un diff de una línea."""
    lines = ["{"]
    for k, v in header.items():
        lines.append(f"  {json.dumps(k)}: {json.dumps(v, ensure_ascii=False)},")
    lines.append(f'  "{key}": [')
    lines.append(",\n".join("    " + json.dumps(r) for r in rows))
    lines.append("  ]")
    lines.append("}")
    path.write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    note = "GENERADO por tools/stats/gen_s03_stats.py (se puede retocar a mano)."
    write_rows(OUT / "class_level_stats.json", {"notes": note + " player_class_level_stats: base por clase y nivel."},
               "rows", class_rows())
    write_rows(OUT / "stat_conversion.json", {"notes": note + " Atributo por 1 % (0 = la clase no lo usa)."},
               "rows", conversion_rows())
    ratings = rating_table()
    lines = ["{", f'  "notes": {json.dumps(note + " combat_rating_per_level: puntos por 1 %, niveles 1..60 en orden.", ensure_ascii=False)},',
             '  "points_per_percent": {']
    lines.append(",\n".join(f"    {json.dumps(k)}: {json.dumps(v)}" for k, v in ratings.items()))
    lines += ["  }", "}"]
    (OUT / "combat_ratings.json").write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")
    write_rows(OUT / "creature_level_stats.json", {"notes": note + " Base de las criaturas por nivel (08 la multiplica por plantilla y rango)."},
               "rows", creature_rows())


if __name__ == "__main__":
    main()
