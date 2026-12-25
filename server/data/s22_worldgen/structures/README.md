# Plantas de lugares y mazmorras

Una planta es un dibujo con letras. La lee `server/src/game/systems/s22_worldgen/blueprint.cpp`. Los lugares del continente (ciudades, pueblos, aldeas, campamentos) están aquí y se estampan sobre el terreno generado. Las mazmorras usan el mismo formato, en `server/data/s25_dungeons/`, y son un mapa entero.

```json
{
  "name": "Aldea de ejemplo",
  "legend": {
    "#": { "terrain": "wall_wood" },
    ".": { "terrain": "dirt" },
    "I": { "terrain": "dirt", "object": "build_human_inn" },
    "t": { "terrain": "dirt", "object": "torch" },
    "a": { "terrain": "dirt", "mark": "innkeeper" }
  },
  "rows": ["  .....  ", "  ..t..  "],
  "origin": [4, 1],
  "objects": [{ "object": "barrel", "x": 3.5, "y": 1.2 }],
  "marks": { "patrol_1": [2.5, 1.5] }
}
```

- **Cada letra es una esquina del suelo**, la de arriba a la izquierda de su casilla. Una casilla se pisa si se pisan sus 4 esquinas. Por eso un muro de una letra tapa las dos casillas que lo tocan, y un pasillo de n letras mide n - 1 casillas: para pasar con holgura, 4 letras o más.
- El **espacio** deja el terreno que había (en una mazmorra, `void`).
- **Objetos** (`shared/data/world_objects.json`): la letra marca el centro de su base. Uno con `footprint` ocupa esas casillas hacia arriba y no se atraviesa; tiene que caber entero en la planta. En `objects` van los que necesitan un sitio exacto.
- **Marcas**: sitios con nombre que usan las apariciones, las misiones y los guiones. Cada nombre, una sola vez por planta.
- **origin**: la esquina que cae sobre el punto del lugar. Si falta, el centro.

- **Estilos**: una planta pequeña puede servir a varios lugares. Los textos `{race}`, `{side}`, `{road}`, `{plaza}`, `{wall}` y `{tree}` se cambian por los del `style` del lugar en `../places.json`: `"build_{race}_inn"` es una posada humana o élfica. Las ciudades y los poblados iniciales no comparten planta. Para ver una con sus nombres ya cambiados: `py tools/world/places.py --show town_20 town_20.json`.

## Quién las escribe

Las plantas de esta carpeta y `../places.json` las genera `tools/world/` (`cities.py`, `starts.py`, `small.py`, `places.py`): el dibujo se cambia allí, no aquí. `py tools/world/places.py --check` dice si están al día. Cómo se añade un lugar: `docs/sistemas/22-generacion-del-mundo.md`, «Lugares».

Una planta con una letra sin leyenda, un código que no existe o un edificio que no cabe no se carga, y el servidor no arranca.
