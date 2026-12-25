# Mazmorras

Cada archivo `.json` de esta carpeta es una mazmorra: su planta dibujada, sus enemigos, sus jefes y sus puertas. El servidor los lee todos al arrancar; no hay que apuntarlos en ningún otro sitio. Las reglas del juego están en [`docs/sistemas/25-mazmorras.md`](../../../docs/sistemas/25-mazmorras.md).

- `<clave>.json`: las mazmorras del juego.
- `test/prueba.json`: una mazmorra pequeña para los tests. **No se carga en el juego**; úsala de ejemplo.
- `rules/group_size.json`: cuánta salud y daño tienen los enemigos según cuántos jugadores haya. `mechanics` es el ajuste del daño en porcentaje (`damage_pct`): en solitario, un golpe del 35 % quita el 21 %.
- `rules/texts.json`: los avisos del chat.

## Ejemplo

Dos salas. En la primera hay un grupo de dos bandidos; en la segunda, el jefe. La puerta `H` está abierta y se cierra mientras se pelea con él.

```json
{
  "id": 1,
  "name": "La bodega del mercader",
  "description": "Los bandidos esconden aquí lo que roban en el camino.",
  "min_level": 10,
  "max_level": 14,
  "zone_id": 101,
  "entrances": {"seal": "dungeon_1_seal", "veil": "dungeon_1_veil"},
  "legend": {
    "#": {"terrain": "wall_ship"},
    ".": {"terrain": "deck"},
    "H": {"terrain": "deck", "door": "hall"},
    "s": {"terrain": "deck", "mark": "start"},
    "a": {"terrain": "deck", "mark": "bandit_1"},
    "b": {"terrain": "deck", "mark": "bandit_2"},
    "J": {"terrain": "deck", "mark": "boss"},
    "t": {"terrain": "deck", "object": "torch"}
  },
  "doors": {"hall": {"closed": "wall_ship", "starts_closed": false}},
  "packs": [
    {"creatures": [{"entry": 4, "mark": "bandit_1"}, {"entry": 4, "mark": "bandit_2", "level": 11}]}
  ],
  "bosses": [
    {"entry": 10, "mark": "boss", "level": 13, "seals": ["hall"]}
  ],
  "rows": [
    "########################",
    "#.....t.....#....t.....#",
    "#.........a.H..........#",
    "#..s........H.....J....#",
    "#...........H..........#",
    "#.........b.H..........#",
    "#...........#..........#",
    "########################"
  ]
}
```

## La planta

Es el mismo formato que las plantas de las ciudades (lo lee el sistema 22).

- **Una letra es una esquina** del terreno, no una casilla. Una casilla se puede pisar si sus cuatro esquinas se pueden pisar. Por eso un pasillo de 5 letras tiene 4 casillas de ancho: haz los pasillos de 4 letras o más.
- **Un espacio es vacío** (`void`): no se pisa ni se ve nada. Lo que quede fuera del dibujo también.
- Todas las filas miden lo mismo.
- `terrain` es un código de `shared/data/terrain.json` y `object`, uno de `shared/data/world_objects.json`.
- Un objeto o una marca se pone con su letra, o en las listas `objects` y `marks` si no cabe en una letra: `"marks": {"boss": [18.5, 3.5]}`.
- Cada marca sale una sola vez en el dibujo. Dos bandidos son dos marcas.
- Más de 64 letras de ancho o de alto no es un problema: el mapa ocupa los trozos que haga falta. Cada trozo de 64 × 64 admite 255 objetos.

## Campos

| Campo | Qué es |
|---|---|
| `id` | De 1 a 64, único. Decide los mapas de sus copias (la 3 usa del 3000 al 3999): **no lo cambies ni lo reutilices** cuando la mazmorra ya se haya jugado. El 64 es el de la mazmorra de prueba. |
| `name`, `description` | Lo que lee el jugador en la entrada. En español, una o dos frases. |
| `min_level`, `max_level` | Por debajo del mínimo no se puede entrar. El máximo solo se enseña. |
| `zone_id` | Id de zona propio, que no esté en `s17_zones`. Convenio: 100 + `id`. La zona se llama como la mazmorra y en ella no hay JcJ. |
| `entrances` | Clave del lugar del continente donde está la entrada de cada facción (`seal`, `veil`). Las dos entradas llevan a la misma mazmorra. |
| `doors` | Las puertas, por nombre (abajo). |
| `packs` | Grupos de enemigos. Los de un mismo grupo pelean juntos: si atacas a uno, vienen todos. |
| `bosses` | Los jefes, en el orden en que se enseñan. Al menos uno. |

Una criatura (en `packs` o como jefe) lleva `entry` (de `s08_creatures/creature_templates.json`), `mark` (dónde está) y, si quieres, `level`. Sin `level` usa el de su plantilla. Su rango (normal, élite, jefe), su botín y sus habilidades son los de la plantilla.

### Puertas

En la leyenda, la letra de una puerta lleva `door` con su nombre y, en `terrain`, el suelo que tiene **abierta**. En `doors` se dice con qué terreno se tapa al cerrarse (`closed`) y si empieza cerrada (`starts_closed`, por defecto `true`).

Una puerta se abre o se cierra por dos motivos, y los dos se escriben en el jefe:

| Campo del jefe | Qué hace |
|---|---|
| `opens` | Puertas que se abren para siempre cuando muere. |
| `seals` | Las puertas de su sala. **Obligatorio.** Se cierran unos segundos después de empezar el combate y se abren cuando termina, gane quien gane. Una puerta de `seals` que estaba cerrada por `starts_closed` sigue cerrada después. |
| `checkpoint` | Marca donde reaparecen los muertos una vez vencido. Sin ella, no cambia. |

Las puertas de `seals` tienen que cerrar **todas** las entradas a la sala del jefe: así quien muere no vuelve a mitad del combate.

### Marca obligatoria

`start`: donde se aparece al entrar y donde se vuelve al morir hasta que un jefe con `checkpoint` caiga.

## Qué se comprueba

El servidor no abre una mazmorra que no se pueda terminar. Lo dice en el log (`dungeon.invalid`, con el motivo) y el resto del juego sigue. Un archivo al que le falta un campo, o que nombra una puerta que no existe, no deja arrancar.

- Todas las marcas usadas existen y se pueden pisar.
- Desde `start` se llega a todos los enemigos, abriendo las puertas según caen los jefes.
- Con las puertas de `seals` cerradas no se llega al jefe ni desde `start` ni desde el `checkpoint` de otro jefe.
- Las criaturas existen.

Para comprobar tu archivo sin arrancar el juego:

```
powershell -ExecutionPolicy Bypass -File tools/server.ps1 build
server/build/bin/tf_tests.exe dungeon_data
```

`dungeon_data_of_the_game_can_be_played` recorre todos los archivos de esta carpeta y dice qué falla.

## Dificultad

Pon cada criatura con el nivel que le toca y no pienses en cuántos van a entrar: `rules/group_size.json` ajusta la salud y el daño al empezar cada combate, de 1 a 5 jugadores. Una persona sola tiene que poder terminarla, así que evita grupos de más de tres enemigos normales, o de más de una élite.
