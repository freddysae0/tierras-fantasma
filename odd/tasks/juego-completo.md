# Juego completo: ciudades, historia hasta el 60, mazmorras e inmersión
Lleva Tierras Fantasma de "los sistemas funcionan" a "hay un juego dentro": ciudades por raza, pueblos y campamentos, historia por misiones del 1 al 60, ocho mazmorras con jefes propios, sonido, luz y clima. Fuera: bandas, mercado, profesiones de la v0.3 y todo lo de "Pendiente de decidir" de `AGENTS.md`.
Rama: feature/juego-completo · Tests: `tools/server.ps1 test`, `tools/client.ps1 test`, `py -m unittest discover -s tools/art/tests`, `py tools/content/check.py`

## Specs
S1. "ciudades claves por razas". Cada una de las 8 capitales es una ciudad con murallas o límites propios, edificios de su estilo (`build.<raza>`), plaza, y PNJ de servicio en su sitio (posada, banco, instructores de clase y de oficio, vendedores, postas, guardias).
    Aceptación: las 8 existen en el mundo real, se entra y se sale andando, y todo PNJ se alcanza a pie desde la plaza. Comprobación: test que recorre cada ciudad por casillas transitables.
S2. "pueblos, acentamientos". Cada zona de nivel tiene un pueblo (posada, postas, vendedor, misiones) y una aldea; cada zona en disputa, un campamento por facción.
    Aceptación y comprobación: como S1, para todas las zonas de la tabla.
S3. "subir a nivel maximo". Un personaje de cualquier raza llega del 1 al 60 sin quedarse sin criaturas, misiones, hechizos ni equipo de su nivel.
    Aceptación: en cada nivel del 1 al 59 hay criaturas que dan experiencia y misiones disponibles para las dos facciones; las misiones no repetibles más las muertes que piden dan al menos el 70 % de la experiencia de cada tramo de 10 niveles. Comprobación: `tools/content/check.py` y una simulación en el servidor real que sube un personaje de 1 a 60.
S4. "avanzar en la historia". Una cadena principal por facción, con prólogo propio para cada raza, que pasa por todas las zonas y acaba en la mazmorra final.
    Aceptación: siguiendo solo la cadena principal (con el nivel necesario) se puede entregar cada misión hasta la última. Comprobación: test que la completa entera en el servidor para las 8 razas.
S5. "completar mazmorras increibles y originales". Ocho mazmorras instanciadas, cada una con una idea propia y 3 jefes con mecánicas que se leen en pantalla. De 1 a 5 jugadores: la dificultad se ajusta al tamaño del grupo.
    Aceptación: entrar, limpiar, matar a cada jefe, coger el botín y salir. Comprobación: test de principio a fin de cada una; límites R25-R27 del sistema 20.
S6. "inmersivo". Música por zona, sonidos, día y noche, clima, luces, cartel al entrar en un sitio, efectos de golpes y hechizos.
    Aceptación: se ve y se oye jugando. Todo el audio se genera en el repo (sin licencias ajenas) y se puede apagar en Opciones.
S7. "divertido". El juego dice qué hacer (seguimiento de misiones, marcas en el mapa), premia (subida de nivel, botín raro y épico) y da decisiones (talentos).
S8. "que funcione fluidamente sin bugs". Q1-Q6 de `docs/proceso/criterio-de-calidad.md` en la versión final, y el tick del servidor por debajo de 50 ms con el mundo poblado.
S9. Observabilidad: eventos `dungeon.*`, `boss.*` y `quest.*`, y métricas de tick, criaturas despiertas y copias abiertas. Sin datos personales.

## Contratos (los respeta todo el mundo)

### Zonas (semilla 1347; ids de región de `tf_worldmap`)
La zona manda sobre el nivel: el de cada región se reparte dentro del rango de su zona, de la más cercana al hogar de la facción a la más lejana. Con otra semilla se usa el reparto antiguo por distancia.

| id | Zona | Bando | Nivel | Regiones |
|---|---|---|---|---|
| 1-8 | Iniciales (una por raza, ya existen) | — | 1-10 | la del punto de inicio |
| 11-18 | Capitales (ya existen) | — | 5-10 | la de la capital |
| 20 | Marcas del Concilio | Sello | 9-18 | 148, 117, 133, 101, 100 |
| 22 | Sierra de la Plata Negra | Sello | 17-26 | 149, 134, 118, 84, 85 |
| 24 | Costa de los Calafates | Sello | 25-33 | 164, 165, 150, 166, 102 |
| 26 | Bosque de Mag Mell | Sello | 32-40 | 180, 181, 182, 86, 87, 70 |
| 28 | Páramos de la Vigilia | Sello | 38-46 | 119, 103, 104, 151, 135, 136, 167 |
| 29 | Confín de los Relojes | Sello | 45-53 | 183, 197, 198, 199 |
| 40 | Islas del Sudario | Sello | 51-58 | 54, 71, 55, 39 |
| 21 | Costas del Juramento | Velo | 9-18 | 139, 156, 173, 107, 123 |
| 23 | Marismas de los Remeros | Velo | 17-26 | 93, 92, 77, 172, 155 |
| 25 | Estepa de los Tratos | Velo | 25-33 | 189, 188, 171, 138 |
| 27 | Bosques de Piedra | Velo | 32-40 | 106, 122, 91, 76, 105, 90 |
| 31 | Riberas de Antilia | Velo | 38-46 | 154, 170, 187, 186 |
| 33 | Colmillos de Thule | Velo | 45-53 | 75, 74, 60, 59, 58, 73 |
| 41 | Arenas del Fin del Mapa | Velo | 51-58 | 203, 202, 217, 218 |
| 30 | Tierras Rasgadas | disputa | 40-50 | 120, 121, 137, 153, 152 |
| 32 | Bosque Partido | disputa | 46-54 | 88, 89 |
| 34 | Desierto de la Sed | disputa | 50-58 | 168, 185, 184, 201, 200 |
| 36 | Cima del Velo | disputa | 56-60 | 72, 57 |

### Lugares (puntos de interés con nombre)
`PointOfInterest` lleva `key`, que no cambia nunca y es lo que usan apariciones, misiones y mazmorras:
- `start_<raza>`, `city_<raza>` con raza = human, dwarf, elf, gnome, orc, troll, goblin, undead.
- `town_<zona>` y `hamlet_<zona>` en cada zona de nivel (id de zona: `town_20`).
- `camp_<zona>_seal` y `camp_<zona>_veil` en cada zona en disputa.
- `dungeon_<n>_seal` y `dungeon_<n>_veil`: entradas de la mazmorra n.
- `poi_<zona>_<nombre>`: sitios de la historia (ruinas, cuevas, naufragios), de 3 a 5 por zona, con su decorado.
Los POI nuevos van **detrás** de los que ya hay (los `poi_id` guardados no cambian).

### Plantas de los lugares
Datos en `server/data/s22_worldgen/structures/*.json`: rejilla de caracteres con leyenda (suelo, muro, edificio, mueble, marca). Una letra de marca es un ancla local con nombre (`inn_door`, `trainer_1`, `boss`…), que usan las apariciones: `{"place": "city_human", "mark": "bank"}`.
- Lector y formato: `s22_worldgen/blueprint.hpp` y el README de `structures/` (ya hechos). **La colisión va en el suelo.** Bajo muros y edificios se pinta un terreno no transitable (`wall_*`, `foundation`). Cliente y servidor ya deciden el paso por las esquinas, así que el protocolo no cambia.
- Un edificio es un solo objeto del mundo con su dibujo entero. Se coloca por el centro de la base.

### Ids de objetos del mundo (`shared/data/world_objects.json`)
1-99 naturaleza (los que hay) · 100-299 edificios · 300-499 muebles y calle · 500-699 mazmorra. Campos nuevos: `art` (id del manifiesto), `footprint` [ancho, alto] en casillas, `light` {radius, color}, `frames`, `sound`.

Un `footprint` de A × B casillas se pinta como las (A-1) × (B-1) esquinas interiores: bloquea justo esas casillas. Los terrenos 26-45 de `terrain.json` son nuevos: `foundation` (bajo edificios; se dibuja como el suelo de al lado), `wall_*` y `void` no se pisan; `deck`, `flesh`, `parchment`, `ink`, `acid`, `bone`, `brass`, `marble` y `carpet` sí.

### Rangos de ids del contenido nuevo
| Qué | Rango |
|---|---|
| Criaturas del mundo | 2000-2999 (zona Z: 2000 + 20·orden) |
| PNJ de lugares e historia | 5000-6999 |
| Criaturas y jefes de mazmorra n | 3000 + 100·n |
| Misiones de zona e historia | 20000 + 100·zona; prólogo de la raza r: 10000 + 100·r; mazmorra n: 30000 + 100·n |
| Objetos | 2000-5999; de misión 6000-6999; de mazmorra n 7000 + 100·n |
| Botín | igual que la criatura |
| Hechizos de clase nuevos | <clase>·1000 + 100-899 |
| Hechizos de criatura | 60000-60999; de mazmorra n 61000 + 100·n |

### Archivos de la historia (T8 y T14)
Cada escritor tiene su grupo y solo escribe archivos suyos. El motor y `check.py` juntan `<tabla>.json` con `<tabla>/*.json`.

| Grupo | Qué escribe | PNJ | Objetos de misión |
|---|---|---|---|
| `prologos` | Misiones 10100-10899 | 5000-5199 | 6000-6119 |
| `sello` | Zonas 20, 22, 24, 26, 28, 29, 40 | 5200-5499 | 6120-6359 |
| `velo` | Zonas 21, 23, 25, 27, 31, 33, 41 | 5500-5799 | 6360-6599 |
| `disputa` | Zonas 30, 32, 34, 36, misiones de mazmorra (30100-30899) y final | 5800-6099 | 6600-6899 |
| `capitales` | Habitantes de las 8 capitales y misiones 11100-11899 (100 por capital) | 6100-6999 | 6900-6999 |

- `s16_quests/quests/<grupo>.json` y `s16_quests/texts.es-ES/<grupo>.json`.
- `s08_creatures/creature_templates/<grupo>.json` (PNJ y enemigos con nombre) y `s08_creatures/creature_spawns/<grupo>.json` (`fixed`, y `rules` con `rule_id` = primer PNJ del grupo en adelante).
- `s09_items/items/<grupo>.json` y `s09_items/item_texts.es-ES/<grupo>.json`.
- `s12_loot/<grupo>.json`: `tables` para lo suyo y `additions` para que una criatura de otro suelte un objeto de misión (`{"loot_id": 2001, "entries": [{"item": 6120, "chance": 40000, "quest": 22001}]}`).
- `tools/content/sites/<grupo>.json`: quién vive en cada sitio (`{"poi_20_valla_quemada": [2001]}`); se aplica con `python tools/content/spawns.py`.
- Los inicios (`start_<raza>`) tienen marcas `plaza`, `inn`, `vendor_1`, `vendor_2`, `class_1`, `flight`, `guard_1`, `guard_2` y `quest_1` a `quest_5`.

### Mazmorras
| n | Nombre | Nivel | Idea propia |
|---|---|---|---|
| 1 | La Nao sin Tripulación | 10-14 | Un barco de la peste encallado que sigue navegando: la cubierta se inclina y arrastra a todos hacia una banda |
| 2 | La Veta que Respira | 18-22 | Mina que inspira y espira grisú: hay que estar en los nichos de aire cuando exhala |
| 3 | El Scriptorium Sumergido | 26-30 | Los cartógrafos que borraban islas: el jefe borra trozos del suelo con tinta y hay que quedarse en lo dibujado |
| 4 | El Vientre de Jasconius | 34-38 | Dentro de la ballena de san Borondón: el latido empuja y la marea ácida sube y baja |
| 5 | La Danza Macabra | 42-46 | La Muerte dirige el baile: pasos seguros marcados en el suelo, al compás |
| 6 | El Reloj de Mayda | 48-52 | Un reloj gigante: las agujas barren la sala y las campanadas cambian las reglas |
| 7 | La Séptima Ciudad | 54-58 | Siete obispos que nunca se fueron: cada uno quita un pecado y da otro |
| 8 | El Corazón del Velo | 60 | Final de la historia: la misma sala vista desde los dos mundos, que se turnan |

Mapa de cada copia: `map_id` de 1000 a 65000 (cabe en el u16 de los trozos). Planta en `server/data/s25_dungeons/<clave>.json`, con el mismo formato que los lugares. Plantas hechas a mano: cambia R24 del 20 (planta semanal por semilla).

### Habilidades de criatura y guiones de jefe
En la plantilla: `spells: [{spell_id, cooldown_ms, initial_ms, target: "victim|random|self|lowest_ally", below_health_pct?, phase?}]` y `script` (clave de `server/data/s08_creatures/scripts/<clave>.json`). El guion son datos: fases por salud y tiempo, y acciones `cast`, `summon`, `say`, `zone` (área avisada en el suelo), `push`, `shield_until_dead`, `set_phase`, `enrage`, `hazard_map` (patrón de casillas).
Área avisada: `SMSG_GROUND_ZONE`. Se ve desde que empieza el aviso; el daño lo decide el servidor al cumplirse.

### Mensajes de red nuevos y quién los manda
Definidos en `shared/protocol/opcodes/` (el campo `doc` de cada uno es el contrato). Nadie más añade opcodes sin avisar al principal.

| Mensaje | Servidor | Cliente |
|---|---|---|
| `SMSG_GROUND_ZONE`, `SMSG_GROUND_ZONE_REMOVED`, `SMSG_ENCOUNTER` | T2 | T5 |
| `SMSG_MAP_PLACES`, `SMSG_QUEST_AREAS` | T1 | T5 |
| `*_DUNGEON_*` | T3 | T5 |

### Reparto de `ITerrain`
T1: `place`, `mark` en el continente y estampado de plantas. T3: `load_static_map`, `add_static_map`, `remove_static_map`, `static_map`, `mark` en los demás mapas, y el paso, los trozos y la zona de esos mapas. Los dos usan el mismo lector.

## Tasks
- T1 | S1, S2 | Servidor, mundo: plantas de lugares, POI con clave, zonas de la tabla, apariciones por zona y por marca, exploración por clave · escritor A | hecho, falta la suite entera | commit: 72552f5, a14069a
- T2 | S5, S9 | Servidor, criaturas: hechizos de criatura, guiones de jefe, áreas avisadas, rodear obstáculos, patrullas · escritor B | hecho | commit: 8fb7c0f
- T3 | S5, S9 | Servidor, mazmorras (sistema 25): copias, entrada y salida, muerte dentro, ajuste al grupo, límites · escritor C | hecho y fusionado | commit: ccb3a39
- T4 | S1, S2, S6 | Cliente y arte: edificios enteros a partir de `build.*`, muebles, murallas, suelos no transitables, luces · escritor D | hecho (falta verlo en ventana) | commit: 3cb09b5
- T5 | S6, S7 | Cliente, interfaz: seguimiento y marcas de misión, mapa con nombres, cartel de zona, subida de nivel, efectos, áreas avisadas, marco de jefe, talentos, grupo, pantalla de carga · escritor E | hecho y fusionado | commit: c5bc3d3
- T6 | S6 | Cliente, ambiente: audio generado, música por zona, día y noche, clima · escritor F | hecho y fusionado | commit: 852d7cb
- T7 | S3 | Contenido: criaturas, botín, equipo, hechizos y talentos hasta el 60; `tools/content/check.py` · escritor G | hecho | commit: 9688191, c591e40
- T8 | S3, S4 | Contenido: historia y misiones de las 8 razas y todas las zonas · escritores H | hecho en datos, sin fusionar ni jugar | commit: 481ba50, 5b94334 (jc/historia)
- T9 | S5 | Contenido: plantas, jefes y botín de las ocho mazmorras · escritores I | hecho en datos, sin pelear en el servidor | commit: d00054b, 4fbe759
- T10 | S3-S5, S8 | Simulación de 1 a 60, historia y mazmorras en el servidor real; rendimiento con el mundo lleno · principal | hecho (falta medir con el mundo entero y muchos jugadores: rama de los bots de carga) | commit: 5bbe9baa, e6e2177c, 24ee3563 y su fusión en `jc/integracion`
- T11 | S8 | Bucle de calidad con ventana (necesita permiso) y verificador independiente · principal, verificador | verificador hecho (L17); la partida con ventana, pendiente de permiso | commit: 24ee3563
- T14 | S1, S4 | Contenido: habitantes de las 8 capitales (instructores, oficios, vendedores, vecinos con ronda) y sus misiones · escritor J | hecho en datos, sin fusionar | commit: 481ba50 (jc/historia)
- T12 | S3, S7, S8 | Huecos del motor que encontró T7: usar objetos (`CMSG_USE_ITEM`), críticos de hechizo, invocar, sigilo frente a criaturas, misiones en varios archivos · escritor G | hecho y fusionado | commit: a82e4b8
- T13 | S5, S8 | Jefes inmunes a los controles (R16 del 08), y el coste del tick en los sistemas 03 y 21 con miles de criaturas · escritor B | escrito y fusionado, sin compilar ni medir | commit: ed0cee3, 1fa83b6

## Log
L1. Petición original, palabra por palabra: "tener un juego que se sienta inmersivo y divertido. Que puedas avanzar en la historia, subir a nivel maximo, completar mazmorras increibles y originales, tener ciudades claves por razas, pueblos, acentamientos, y que funcione fluidamente sin bugs".
L2. Punto de partida (2026-12-24, 1e3d6d8, `feature/bucle-de-calidad`, 100 commits por delante de `codex/calidad-arte`): servidor 100 % en verde. Hay 10 misiones (nivel 2-6), criaturas con experiencia hasta el 30, hechizos hasta el 20, equipo hasta el 15, capitales sin edificios, un solo mapa y ningún sonido. Un personaje se queda parado en el nivel 38.
L3. Decisiones tomadas sin preguntar, por ser reversibles y seguir a WoW (decisión 1 de `AGENTS.md`): adelantar a esta versión misiones hasta el 60, instancias, talentos de las 6 filas y objetos raros y épicos.
L4. Para no molestar mientras se usa el ordenador: compilar con prioridad baja y 2 trabajos, y ninguna ventana del juego sin permiso.
L5. T1-T7 en curso a la vez, cada una en su copia (`jc/<nombre>`); se fusionan en `feature/juego-completo` según acaban, primero T1-T3. La trama de T8 y T9 está en `docs/lore/historia.md`.
L6. T7: habilidades nuevas en vez de rangos, como decide el 06. Estimación de 121 h del 1 al 60 si las misiones dan el 70 %. Raro y épico valen desde esta versión.
L7. 25-12-2026: la sesión "Estilo cartoon y cámara dinámica" avisa de que Freddy cambia el arte de pixel art a cartoon vectorial (rama `feature/estilo-cartoon`). Aquí se deja de pintar; siguen valiendo ids, `footprint`, colisión y plantas. La decisión 7 de `AGENTS.md` la cambia esa rama, no esta.
L8. Suite del servidor con las ciudades fusionadas (T1): 876 bien, 1 mal. El que falla prohibía criaturas dentro de cualquier lugar; ahora los `poi_*` de la historia tienen sus enemigos dentro a propósito. De paso: los anillos de `start_*` empiezan a 16 casillas y los poblados iniciales llegan a unas 25, así que el motor deja fuera del poblado a las criaturas salvajes.
L9. Mazmorras en solitario: `group_size.json` reducía también los golpes en porcentaje (35 % se quedaba en 7 %) y esquivar daba igual. Se decide una lista aparte, `mechanics`, de 0,6 a 1,0.
L10. Freddy pide ir más rápido (25-12-2026). El freno era el disco USB donde vive el repositorio y una sola cola para todo. Cambios: compilar en el SSD con `TF_BUILD_DIR`, colas separadas para servidor y cliente en `tools/turno.ps1`, tests del servidor en 6 procesos y cabeceras precompiladas. Límite que queda: 16 GB de memoria, así que solo una compilación de C++ a la vez.
L11. Todo el contenido junto (mundo, historia, capitales y mazmorras) pasa `check.py` con 0 errores y 0 huecos.
L12. Interfaz, sonido, objetos y motor de mazmorras fusionados en `jc/integracion` (25-12-2026). Primera suite con todo junto: 951 de 960 en el servidor y 502 de 506 en el cliente (los 2 fallos del cliente son límites de tiempo con la máquina cargada). El servidor real arranca con todo el contenido y 13.632 criaturas. Fallos reales que salieron al juntar: dos reglas de inmunidad distintas (ahora una), un hechizo de criatura con el objetivo mal puesto (`check.py` ya lo mira) y buzones que no se podían usar.
L13. 26-12-2026. Integrado: estilo cartoon con los 32 jefes dibujados, interfaz de pergamino, retratos, buzones, y dos tandas de arreglos del servidor (desconectarse no sirve para escapar; recargas largas guardadas; invocados sin premio). Suite del servidor entera en verde con todo eso; cliente 631 de 636, y las cuatro que fallaron por tiempo pasan por separado.
L14. T10b: los 24 jefes caen en grupo de cinco y en solitario, esquivando. Para llegar ahí: los hechizos en porcentaje cobraban del maná máximo y no del base (06), y los jefes tenían demasiada vida para uno solo (`group_size.json`). Queda fuera de lo escrito la duración en solitario: el guerrero baja de minuto y medio en algunos y mago y sacerdote pasan de tres.
L15. T10a: cuatro causas de atasco. (1) El veneno de una criatura ya dormida dejaba al jugador en combate para siempre; ahora quien recibe odio despierta. (2) Los golpes que matan añadían odio al cadáver. (3) Criaturas de una provincia fuerte en la puerta de sitios y cementerios de la débil. (4) La misión 1611 pedía a nivel 2 criaturas de nivel 8. Además, el mapa señalaba a un élite de nivel 9 en la misión 4 de cada prólogo en vez de a los dos vecinos del dilema.
L16. T10a, resultado: los tres personajes que se atascaban llegan al 60 con la historia completa. Gnomo sacerdote 54 h, no-muerta maga 69 h, elfo pícaro 83,5 h. El pícaro tardaba 157 h por fallos del jugador simulado, no de la clase: peleaba con la debilidad de la plañidera, iba a comprar a campamentos del otro bando y gastaba la energía en el golpe barato. El gnomo se midió antes de esos cambios. El Contramaestre mataba poco a quien no se movía (el sacerdote ganaba siempre): su agua quita ahora un 40 % y un 32 %; quieto, 0 victorias en 20 intentos; esquivando, 8 de 8.
L17. Verificador independiente sobre desconexión, recargas, combate, misiones y hermandades. Encontró cuatro fallos, arreglados con test: quien volvía a su cuerpo no podía abrir su botín, ni veía el marco del jefe, ni su dinero; y juntar o dividir montones justo antes de una caída dejaba objetos inservibles (ahora mandan las bolsas guardadas). Límite conocido: una recarga larga de hechizo puede perderse si el servidor cae antes del siguiente guardado.
L18. Integradas las ventanas de hermandad, fama y privacidad. Prueba con dos clientes contra el servidor fusionado: 77 de 77. Rendimiento en Release: 6.084 criaturas y 50 jugadores, 1,1-1,4 ms de media por tick y 4,4 ms el peor (límite, 50 ms).
