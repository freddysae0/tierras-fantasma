# Relatos de zona

Cada `zona_<id>.json` cuenta lo que pasa en una zona: criaturas (solo en zonas nuevas), personajes, enemigos con nombre, objetos y misiones. `python tools/content/relatos.py` lo convierte en datos del servidor y calcula ids, experiencia, monedas, reputación, botín y estadísticas.

- Antes de escribir: `python tools/content/relatos.py --info <zona>` (lugares con su nivel y su posición en casillas, marcas libres, criaturas, personajes y misiones que ya hay) y [`docs/lore/historia.md`](../../../docs/lore/historia.md) ("Cómo se escribe").
- Mientras: `python tools/content/relatos.py --only <zona>` dice qué falla sin escribir nada.
- Después: `python tools/content/relatos.py` escribe los datos. `python tools/content/check.py` lo comprueba todo.

## Formato

```json
{
  "zone": 20,
  "npcs": [
    {"key": "aldonza", "name": "Aldonza Prieta", "subname": "Cuenta ovejas despierta", "race": 1, "body": 1, "look": "villager",
     "at": ["outpost_20", "quest_1"], "greeting": "Saludo de una o dos frases."}
  ],
  "enemies": [
    {"key": "ronco", "name": "El Ronco", "subname": "Ladra más que su perro", "level": 14, "like": 2001, "at": ["poi_20_vado_pago", "spawn_1"]}
  ],
  "items": [
    {"key": "cencerro", "name": "Cencerro mellado", "text": "Suena a oveja que ya no está.", "icon": "icon.field@satchel"}
  ],
  "quests": [
    {"key": "ovejas_1", "title": "Contar ovejas", "level": 12, "from": "aldonza", "to": "aldonza",
     "do": [["collect", "cencerro", 6, "Cencerros mellados", {"from": [2000, 2001], "chance": 45}]],
     "details": "Lo que cuenta el personaje (2 a 5 frases).",
     "objectives": "Quita 6 cencerros a los perros de linde y llévaselos a Aldonza Prieta en Majadas del Medio.",
     "completion": "Lo que dice al terminar."},
    {"key": "ovejas_2", "title": "El que ladra más", "level": 13, "from": "aldonza", "after": "ovejas_1", "choice": true,
     "do": [["explore", "poi_20_vado_pago", 1, "Llega al Vado del Pago"], ["kill", "ronco", 1, "El Ronco"]],
     "details": "…", "objectives": "…", "completion": "…"}
  ]
}
```

- `do`: lista de objetivos `[tipo, qué, cuántos, texto en pantalla, extras]`.
  - `kill`: criatura de la zona (número) o clave de `creatures`/`enemies`. 8 a 12 si es normal, 1 si tiene nombre, 2 o 3 si es élite.
  - `collect`: clave de `items`. Con `{"from": [criaturas], "chance": 1-100}` lo sueltan esas criaturas; si no, se entrega al empezar con `"give": ["clave"]` (llevar algo a alguien).
  - `explore`: clave de un lugar (`poi_…`, `hamlet_…`, `outpost_…`, `port_…`).
  - `talk`: clave de `npcs` o número de un personaje que dé misiones.
- `from` y `to`: quien la da y quien la cobra (clave o número). `to` se puede callar si es el mismo.
- `after`: la misión anterior (clave, o número si es una que ya existía).
- `choice: true`: al terminar se elige equipo. Una de cada cuatro, en los finales de cadena.
- `level`: el de la tierra donde se hace. Entre el de la zona y su máximo.
- `side`: solo en zonas en disputa: `"seal"`, `"veil"` o `"any"` (para todos; la da un personaje con `"side": "none"`).
- `race` 1-8: humano, enano, elfo, gnomo, orco, trol, goblin, no muerto. `body`: 0 hombre, 1 mujer.
- `look`: guard, villager, banker, innkeeper, trainer, profession_trainer, vendor o flight_master.
- `icon`: un archivo de `client/assets/icons` sin `.png`.

### Solo en zonas nuevas (42 a 48)

```json
  "vendors": [["Nombre del armero", "Armas y armaduras"], ["Nombre de la tendera", "Provisiones"]],
  "creatures": [
    {"key": "carnero", "name": "Carnero de nadie", "subname": "Manso hasta que no", "levels": [9, 12], "like": 2000, "sprite_key": "mob.wild_goat"}
  ],
  "rares": [["sword", "phys", "Nombre", "Descripción"]]
```

- `creatures`: de 7 a 9, en este orden de nivel: normales que cubran sin huecos todos los niveles de la zona, una élite (`"rank": 1`) y una rara (`"rank": 4`), las dos cerca del nivel máximo. `like`: criatura de un nivel parecido cuyo cuerpo y habilidades copia (elige una que pegue: un animal para un animal). `sprite_key`: solo de los que ya existen (`grep -o '"mob\.[a-z_@]*"' client/assets/manifest.json | sort -u`). `like` copia también el rango, la familia y el tipo; se cambian con `rank`, `family`, `type`, `health_mod` y `damage_mod`, aquí y en `enemies`. Ojo: los perros de linde (2000) son de nivel 9-12.
- `rares`: 8 piezas raras, como las de `tools/content/rares.py` (mismos tipos y perfiles).
