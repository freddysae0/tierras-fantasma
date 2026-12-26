# Generación del mundo por semilla

> **Estado:** implementado (v0.1). · **Versión del juego:** v0.1 (seis continentes, trozos, regiones, puntos de interés) / v0.2 (cambios de los jugadores sobre el terreno) / v0.3 (nombres por cadenas de Markov, recursos por bioma) · **Depende de:** esqueleto del servidor, protocolo (`shared/protocol/opcodes.json`), terrenos compartidos (`shared/data/terrain.json`)

## Qué es
El mundo se **reparte** a mano y se **genera** por semilla: un atlas dice qué hay en cada provincia (qué zona, qué continente o mar) y el ruido pone la costa, los bosques y los ríos. El servidor genera el terreno de cada continente por **trozos de 64 × 64 casillas** cuando alguien se acerca y se los envía al cliente, que los guarda en caché. Del mismo generador salen los **biomas**, las **costas**, los **ríos**, las **regiones** (provincias de Voronoi, la unidad que usa `17-mundo-zonas-y-viaje.md`), los **objetos fijos** (árboles, rocas) y los **puntos de interés** que otros sistemas piden: zonas iniciales por raza, capitales, cementerios y Brechas. El jugador ve un continente enorme, siempre igual para la misma semilla, que se va cargando a su alrededor.

## Cómo lo hace WoW (y sus emuladores)
- **El mundo está hecho a mano** y viaja con el cliente (archivos ADT/WDT). El servidor no envía terreno: tiene su propia copia extraída del cliente.
- **La rejilla es la unidad de carga.** En TrinityCore y AzerothCore un mapa son 64 × 64 rejillas de 533,33 yardas. Por cada rejilla se carga el archivo de mapa (áreas, alturas en 129² + 128², líquidos y agujeros), la tesela de colisiones (vmap) y la de navegación (mmap). TrinityCore descarga las rejillas vacías tras un temporizador (`GridCleanUpDelay`, 5 min); AzerothCore no las descarga hasta apagar. Ver `docs/arquitectura/referencia-azerothcore-trinitycore.md`, sección 2.
- **Áreas y zonas** salen de `AreaTable.dbc`: cada casilla del archivo de mapa dice a qué área pertenece. El servidor consulta "¿en qué área estoy?" leyendo la casilla bajo la posición, sin recorrer la lista de áreas.
- **Puntos fijos** (zonas iniciales por raza en `playercreateinfo`, cementerios en `graveyard_zone`) son tablas de la base `world`.

## Decisiones para Tierras Fantasma
1. **El servidor genera y envía** (AGENTS.md, decisión 9). Una sola implementación del generador (C++). El cliente nunca genera terreno: así el movimiento se valida contra el terreno real y hay niebla de guerra de verdad.
2. **Trozo = rejilla de WoW.** El trozo de 64 × 64 casillas es la unidad de carga, de caché y de envío, como la rejilla de los emuladores. Descarga con **histéresis**: se genera al entrar en el radio 1 de un jugador (3 × 3 trozos), se mantiene mientras haya alguien a radio 2 y se borra de memoria tras `Worldgen.UnloadDelaySeconds` sin nadie (como `GridCleanUpDelay`).
3. **Terreno por esquinas.** Cada trozo lleva 65 × 65 ids de terreno, uno por **esquina** de casilla. Las esquinas del borde las comparten los trozos vecinos (salen de la misma función de la posición global), así no hay costuras. El cliente dibuja las transiciones con la máscara de 4 esquinas de `terrain.json` (*marching squares*).
4. **Una casilla se puede andar si sus 4 esquinas son de terreno andable** (`walkable` en `terrain.json`). El agua somera y la de pantano se vadean; el agua profunda y la lava no.
5. **Ruido propio, sin librerías**: *value noise* 2D con un hash entero y suma fractal (fBm). El simplex de `idea.md` queda como mejora: el *value noise* es más simple de explicar en el curso y da el mismo tipo de resultado con *domain warping*.
6. **Capas** (`idea.md`): continente (ruido con *domain warping* menos una caída elíptica hacia el borde, para que el mapa acabe en océano), relieve, temperatura (más frío al norte y en altura) y humedad. Los **biomas** salen de una tabla en datos con rangos de esas capas; el primero que encaja gana. Los **ríos** son baratos: una franja donde otro ruido pasa por 0,5, en tierra baja, de agua somera (vadeable, para no partir el continente en islas).
7. **Regiones de Voronoi** sobre una rejilla con semillas desplazadas (*jittered grid*): la región de una casilla es la semilla más cercana entre las 9 celdas de alrededor, así la consulta cuesta lo mismo en cualquier mundo. `region_id = fila × columnas + columna + 1`, estable para (semilla, tamaño, versión del generador).
8. **El atlas manda** (`server/data/s22_worldgen/atlas.json`, lo escribe `tools/world/atlas.py`): una rejilla de 64 × 64 letras, una por provincia de 256 casillas. Cada letra es una zona del 17, con su continente, su clima y su entrada. Los niveles de la zona se reparten desde la entrada hacia el fondo. Entre dos zonas que se tocan pero cuyas franjas no se encuentran (más de 2 niveles entre el final de una y el principio de la otra) corre un **río profundo**: se pasa por la zona de en medio, nunca de golpe. Las zonas en disputa tienen dos **Brechas** cada una. En un mundo de otro tamaño que el del atlas no hay dibujo: el Sello empieza al oeste, el Velo al este, el nivel crece con la distancia y la franja central queda en disputa.
9. **Puntos de interés generados** al arrancar (son pocos y baratos de calcular): por raza, una **zona inicial** y una **capital** en las regiones de tierra más cercanas a la casa de su facción; un **cementerio** por región de tierra; una **Brecha** por región en disputa. Se marcan en el terreno (empedrado en las capitales, suelo de Brecha, tierra en los cementerios) sin cambiar nunca si una casilla se puede andar, y alrededor no se ponen objetos.
10. **Objetos fijos** con catálogo propio en datos compartidos (`shared/data/world_objects.json`): el cliente necesita los mismos ids. Como mucho un objeto por bloque de 4 × 4 casillas, lo que da 256 por trozo y cabe en el `array` del protocolo (contador u8, máximo 255).
11. **Versión del trozo** = un hash de (semilla, versión del generador, lugares y sus plantas). Cambia si cambia cualquiera, y el cliente vuelve a pedir el trozo: si no, vería una calle donde ahora hay un muro. El cliente la compara **por igualdad**, nunca por orden. En la v0.2 se le suma el número de cambios de los jugadores en el trozo.
12. **Seis continentes en un solo mapa** (`map_id` 0), con mar entre ellos: 256 × 256 trozos, 16384 × 16384 casillas (16 veces el primer mundo). Un mapa por continente obligaba a partir todo lo que ya sabía vivir en el 0 sin ganar nada. Fuera del mapa no hay trozos y nada se puede andar.
13. **Fuera de la v0.1:** cambios de los jugadores en el terreno (v0.2), nombres de Markov y recursos por bioma (v0.3), árboles y rocas que bloquean el paso (v0.2, el catálogo ya trae `blocks`).
14. **Los lugares se diseñan a mano** y se estampan sobre lo generado (ver «Lugares»). Como en WoW, una ciudad es una ciudad y no ruido.

## Requisitos
**Generación**
R1. Misma semilla, mismo tamaño y misma versión del generador producen exactamente los mismos bytes para cada trozo (`corners`, `objects`, `decal_seed`, `version`).
R2. Semillas distintas producen mundos distintos.
R3. Las esquinas del borde compartido por dos trozos vecinos son iguales en los dos.
R4. Todos los ids de `corners` existen en `shared/data/terrain.json`; los objetos usan ids de `shared/data/world_objects.json`.
R5. Los bordes del mapa son agua profunda (los continentes son islas).
R6. Generar un trozo cuesta pocos milisegundos (medido en un test y en la métrica `worldgen.chunk_generate_us`).

**Terreno (contrato `ITerrain`)**
R7. `is_walkable(map, x, y)`: la casilla `(floor(x), floor(y))` se puede andar si sus 4 esquinas son de terreno andable. Fuera del mapa o en otro mapa, no.
R8. `at(map, x, y)` devuelve el bioma y el terreno de la casilla (su esquina superior izquierda), si se puede andar, si es agua y su `region_id` (0 fuera del mapa).
R9. `seed(map)` devuelve la semilla del mundo.

**Regiones y puntos de interés**
R10. Cada región tiene `region_id` estable, centro, nivel (1-60), facción (`seal`, `veil` o `none` = en disputa) y si tiene tierra.
R11. Hay una zona inicial y una capital por raza de `shared/data/characters.json`, en tierra andable y en el lado de su facción. Si una semilla no permite colocarlas, el servidor no arranca (`worldgen.layout_failed`).
R12. Hay un cementerio por región de tierra, en casilla andable, de la facción de la región (o neutral).
R13. Hay una Brecha por región en disputa con tierra.
R14. Los puntos de interés se consultan por tipo, por raza (zona inicial) y por cercanía con filtro de facción (`nearest_poi`).

**Trozos y envío**
R15. Al entrar al mundo y cada vez que un jugador cambia de trozo (o de mapa), el servidor le envía `SMSG_CHUNK_AVAILABLE` con los trozos de su radio (3 × 3 con `Worldgen.ChunkRadius` = 1) que existen en el mapa, con su versión.
R16. `CMSG_CHUNK_REQUEST`: el servidor responde con `SMSG_CHUNK_DATA` solo los trozos del mapa del jugador que estén en su radio. Los demás se ignoran (métrica `worldgen.chunk_request_rejected`).
R17. Un trozo ya enviado a un jugador no se reenvía mientras siga en su radio (evita que un cliente pida lo mismo en bucle). Al salir del radio se olvida y se puede volver a pedir.
R18. Un paquete mal formado se descarta sin respuesta.
R19. Caché de trozos generados: se descarga un trozo cuando no hay ningún jugador a menos de radio + 1 trozos durante `Worldgen.UnloadDelaySeconds`.
R20. Un mapa fijo (la copia de una mazmorra, [`25-mazmorras.md`](25-mazmorras.md)) se envía con los mismos mensajes que el continente. La versión de cada trozo sale de su contenido; si cambia mientras hay alguien en él (una puerta), se vuelve a avisar con `SMSG_CHUNK_AVAILABLE`.

## Datos
No hay tablas en la v0.1: todo sale de la semilla. En la v0.2, los cambios de los jugadores irán en `characters` (`world_chunk_change`: `map_id`, `cx`, `cy`, `x`, `y`, `kind`, `value`, `changed_at`).

| Archivo | Contenido |
|---|---|
| `shared/data/terrain.json` | Terrenos (id, code, walkable). Acordado con la sesión de assets. |
| `shared/data/world_objects.json` | Objetos fijos (id, code, blocks, color). Nuevo: lo necesita también el cliente. |
| `shared/data/characters.json` | Razas y su facción (de 02), para las zonas iniciales. |
| `server/data/s22_worldgen/worldgen.json` | Versión del generador, escalas del ruido, umbrales, biomas con su suelo y sus objetos, ríos, regiones, casas de las facciones y marcas de los puntos de interés. |
| `server/data/s22_worldgen/atlas.json` | Qué zona es cada provincia, y el clima y la entrada de cada zona. Lo escribe `tools/world/atlas.py` (`--check` lo revisa). |
| `server/data/s22_worldgen/roads.json` | Los caminos entre lugares, con sus puentes. Lo escribe `tools/world/places.py`. |
| `server/data/s22_worldgen/places.json` | Los lugares del mundo: clave, nombre, tipo, facción, planta y casilla. Lo escribe `tools/world/places.py`. |
| `server/data/s22_worldgen/structures/*.json` | Las plantas (formato en su `README.md`). |
| `server/data/s17_zones/zones.json` | El nombre, el dueño y el rango de nivel de cada zona (de 17). |

Configuración (`server/config/worldserver.d/s22_worldgen.conf.dist`):

| Clave | Por defecto | Qué es |
|---|---|---|
| `Worldgen.Seed` | 1347 | Semilla del mundo (u64) |
| `Worldgen.MapChunks` | 256 | Lado del mundo en trozos (el del atlas; con otro no hay lugares ni zonas dibujadas) |
| `Worldgen.ChunkRadius` | 1 | Radio de trozos alrededor del jugador (1 = 3 × 3) |
| `Worldgen.UnloadDelaySeconds` | 60 | Histéresis de la caché |
| `Worldgen.SharedDataDir` | `TF_SHARED_DATA_DIR` (compilación) | Carpeta con `terrain.json`, `world_objects.json` y `characters.json` |

## Mensajes cliente-servidor
| Opcode | Dirección | Estado de sesión | Contenido | Validación del servidor |
|---|---|---|---|---|
| `SMSG_CHUNK_AVAILABLE` 0x0050 | servidor → cliente | `in_world` | `map_id` u16, `chunks` [`cx` i32, `cy` i32, `version` u32] | — |
| `CMSG_CHUNK_REQUEST` 0x0051 | cliente → servidor | `in_world` | `map_id` u16, `chunks` [`cx` i32, `cy` i32] | Mismo mapa que el jugador, trozo dentro del mapa y a radio ≤ `ChunkRadius` del trozo del jugador, no enviado ya |
| `SMSG_CHUNK_DATA` 0x0052 | servidor → cliente | `in_world` | `map_id` u16, `cx`, `cy` i32, `version` u32, `decal_seed` u32, `corners` bytes (65 × 65, fila a fila), `objects` [`kind` u16, `x` f32, `y` f32] | — |

Las posiciones de `objects` son **globales en casillas** (las mismas coordenadas que las entidades), no relativas al trozo. Trozo de una posición: `cx = floor(x / 64)`.

## Contrato para otros sistemas (`ITerrain`, `contracts/s22_terrain.hpp`)
Además de `at`, `is_walkable` y `seed`:

| Método | Para qué | Quién lo usará |
|---|---|---|
| `points_of_interest(map, kind)` | Todos los puntos de un tipo (`start_location`, `capital`, `graveyard`, `breach`), en orden de `poi_id` | 17, 18 |
| `start_location(race_id)` | Dónde aparece un personaje nuevo de esa raza (como `playercreateinfo`) | 02 |
| `nearest_poi(map, kind, x, y, faction)` | El punto más cercano de ese tipo de la facción dada o neutral (el cementerio de un cadáver) | 07, 17 |
| `region(map, id)` / `regions(map)` | Provincias: centro, nivel, facción (`none` = en disputa), si tiene tierra | 17, 04 |
| `is_dry_land(map, x, y)` | Casilla andable sin ninguna esquina de agua | 08 |
| `find_walkable_near(map, x, y, radio)` | Centro de la casilla de tierra andable más cercana (apariciones, `/atascado`) | 08, 17 |

| `place(key)` | El lugar con esa clave (`city_human`, `town_20`…) | 08, 16, 17 |
| `mark(key, name)` | La posición de una marca de su planta (`bank`, `guard_1`…) | 08, 13, 17 |
| `place_at(map, x, y, margin)` | El lugar en cuya planta cae la posición, si cae en alguna | 08, 13, 16, 17 |

`RegionInfo.zone_id` dice a qué zona del 17 pertenece cada región (0 si no hay reparto) y `continent_id`, a qué continente.

Los métodos nuevos tienen cuerpo por defecto (vacío) para que los falsos de `ITerrain` de otros tests sigan compilando.

## Lugares
Ciudades, pueblos, aldeas, campamentos, entradas de mazmorra y sitios de la historia. Cada uno tiene **clave**, nombre y una **planta** dibujada con letras. La tabla de claves está en `odd/tasks/juego-completo.md`.

| Clave | Qué es | Marcas que siempre tiene |
|---|---|---|
| `start_<raza>` | Poblado inicial, una planta propia por raza con el tema de su prólogo (`docs/lore/historia.md`) | `plaza` (donde aparece quien juega, sin objetos a menos de 3 casillas), `inn`, `flight`, `class_1`, `vendor_1..2`, `guard_1..2`, `quest_1..5`, `gate_1..2`, `graveyard` |
| `city_<raza>` | Capital, una planta propia por raza | `plaza`, `inn`, `bank`, `flight`, `graveyard`, `forge`, `anvil`, `alembic`, `vendor_1..4`, `guard_1..6`, `class_1..10`, `prof_1..6`, `quest_1..6`, `gate_1..` |
| `town_<zona>` | Pueblo con posada y posta | `plaza`, `inn`, `flight`, `vendor_1..2`, `guard_1..2`, `quest_1..4` |
| `port_<nombre>` | Puerto neutral con sus barcos (17) | `plaza`, `inn`, `flight`, `captain_1`, `pier_1` |
| `hamlet_<zona>`, `outpost_<zona>` | Aldea y puesto avanzado | `plaza`, `vendor_1`, `guard_1..2`, `quest_1..3` |
| `camp_<zona>_seal`, `camp_<zona>_veil` | Campamento de una facción en una zona en disputa | Las de la aldea |
| `dungeon_<n>_seal`, `dungeon_<n>_veil` | Entrada de una mazmorra | `entrance` |
| `poi_<zona>_<nombre>` | Sitio de la historia, de 3 a 7 por zona | `center`, `quest_1`, `spawn_1..4` |

- **El suelo manda.** La planta se aplica en `WorldGenerator::sample_corner`, la función de la que salen los trozos y también `is_walkable` cuando el trozo no está en caché. Así un muro es un muro en los dos casos.
- **Coste.** Un índice por trozo guarda qué plantas lo tocan: una esquina mira como mucho esas, no las más de 300.
- **Objetos.** Los de la planta entran en el trozo donde cae su base, los primeros; la naturaleza no crece dentro de una planta. Siguen siendo 255 como mucho; los generadores de `tools/world/` no pasan de 200 por trozo.
- **`poi_id`.** Los lugares nuevos van detrás de los puntos generados, porque los `poi_id` se guardan con los personajes. Por eso, en `places.json`, lo nuevo se añade **al final**.
- **Otra semilla.** Las coordenadas valen para la semilla 1347 y 256 × 256 trozos. En otro mundo solo se colocan las 8 capitales, cada una en el mejor sitio de su región; los puntos de inicio se quedan sin poblado, y las regiones conservan su nivel por distancia.
- **Inicios y cementerios.** El generador decide dónde empieza cada raza y la `plaza` de su poblado cae ahí: ese punto no se elige ni se mueve. El cementerio de la región de una capital o de un inicio es la marca `graveyard` de su planta.
- **Región propia.** Algunas provincias son casi todo mar. Su capital se levanta en la tierra más cercana y lleva `region` en los datos para seguir siendo de su provincia.
- **Lo que no cuadra no arranca.** Dos plantas que se pisan, una marca que falta o un código de terreno que no existe son un error al arrancar, con el nombre del lugar.

**Cambiar o añadir un lugar**
1. Las ciudades se dibujan en `tools/world/cities.py`, los poblados iniciales en `tools/world/starts.py` y el resto en `tools/world/small.py`. Los nombres y las zonas están en `tools/world/places.py`.
2. `tf_worldmap --natural 1 --terrain land.bin > land.json` vuelca la tierra sin lugares. `py tools/world/places.py land.json land.bin` elige los sitios, traza los caminos y escribe los datos; después, `py tools/world/lanes.py land.json land.bin` busca el paso de los barcos. Si cambia la tierra pero no los lugares, `places.py --roads land.json land.bin` vuelve a trazar solo los caminos. Recolocar lugares cambia los que ya existen y sus `poi_id`: con jugadores dentro hace falta una migración como `90_001_new_world.sql`.
   Para la carta del mundo del cliente: `tf_worldmap --terrain painted.bin > painted.json` y `py tools/world/chart.py painted.json painted.bin`.
3. Si solo cambia el dibujo, `py tools/world/places.py --plans` reescribe las plantas sin mover nada. `py tools/world/places.py --show town_20 town_20.json` vuelca la planta de un lugar con su estilo ya puesto, para pintarla con `tools/art/paint_blueprint.py`.
4. `tf_worldmap --check 1` recorre cada continente a pie desde sus puertos e inicios y falla si no llega a alguna marca.

## Reglas de autoridad y anti-trampas
- El cliente nunca manda terreno ni dice qué se puede andar: el movimiento (21) consulta `ITerrain`.
- Solo se envían trozos del radio del jugador: no se puede descargar el mapa entero ni ver lo que no se ha explorado (niebla de guerra, 17).
- Un trozo enviado no se reenvía mientras siga en el radio: pedirlo en bucle no amplifica el tráfico.
- Generar es determinista y barato, y la caché tiene histéresis: moverse por un borde de trozo no genera trozos una y otra vez.

## Observabilidad
- `worldgen.layout_ready` (info, al arrancar): `seed`, `generator_version`, `map_chunks`, `regions`, `land_regions`, `pois`, `duration_ms`.
- `worldgen.layout_failed` (error): `reason`.
- Métricas: `worldgen.chunks_generated`, `worldgen.chunk_generate_us` (suma; dividir entre la anterior), `worldgen.chunks_sent`, `worldgen.chunk_request_rejected`, `worldgen.chunk_request_duplicate`, `worldgen.chunks_unloaded`, `worldgen.malformed_request`.
- Sin datos personales: ni nombres ni cuentas.

## Casos de prueba
- Determinismo: dos generadores con la misma semilla dan los mismos bytes; con otra semilla, distintos.
- Costuras: el borde derecho de un trozo es igual al izquierdo del vecino.
- Ids válidos, bordes del mapa de agua profunda, objetos ≤ 255 por trozo y sobre casillas andables.
- `is_walkable` con esquinas de agua profunda (no) y de tierra (sí); igual con el trozo en caché que sin él; fuera del mapa (no).
- Regiones: misma región para la misma casilla, `region_id` distinto de 0 en el mapa.
- Puntos de interés: 8 zonas iniciales y 8 capitales andables en el lado de su facción, un cementerio por región de tierra, dos Brechas por zona en disputa.
- Atlas: ninguna tierra sin zona, zonas con sitio, sin saltos de nivel entre provincias vecinas, tierra para cada facción en todos los niveles, continentes unidos por barco y las batallas del 18 donde hay una Brecha.
- Flujo con `FakeClient`: entrada al mundo → 9 trozos; petición en el radio → datos con 4225 esquinas; fuera del radio o de otro mapa → nada; moverse dentro del trozo → nada; cambiar de trozo → nueva lista; petición repetida → nada; paquete mal formado → nada.
- Caché: el trozo se descarga tras el retardo si no queda nadie cerca y no antes.
- Rendimiento: media de generación por trozo medida en un test (unos 7,5 ms en la compilación Debug de los tests; varias veces menos en Release).
- Lugares: existen todos los de la tabla con sus marcas; de la plaza se llega a pie a cada marca y al campo; los `poi_id` empiezan siempre por inicios y capitales; un muro lo es con y sin el trozo en caché; la versión cambia si cambia una planta; dos lugares que se pisan no cargan.

## Preguntas abiertas
- Semilla del reino de la comunidad.
