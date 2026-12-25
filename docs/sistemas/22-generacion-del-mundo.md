# Generación del mundo por semilla

> **Estado:** implementado (v0.1). · **Versión del juego:** v0.1 (un continente, trozos, regiones, puntos de interés) / v0.2 (cambios de los jugadores sobre el terreno, más continentes) / v0.3 (nombres por cadenas de Markov, recursos por bioma) · **Depende de:** esqueleto del servidor, protocolo (`shared/protocol/opcodes.json`), terrenos compartidos (`shared/data/terrain.json`)

## Qué es
El mundo no se dibuja a mano: sale de una **semilla**. El servidor genera el terreno de cada continente por **trozos de 64 × 64 casillas** cuando alguien se acerca y se los envía al cliente, que los guarda en caché. Del mismo generador salen los **biomas**, las **costas**, los **ríos**, las **regiones** (provincias de Voronoi, la unidad que usa `17-mundo-zonas-y-viaje.md`), los **objetos fijos** (árboles, rocas) y los **puntos de interés** que otros sistemas piden: zonas iniciales por raza, capitales, cementerios y Brechas. El jugador ve un continente enorme, siempre igual para la misma semilla, que se va cargando a su alrededor.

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
8. **Facciones en los extremos** (`idea.md`): el Sello empieza al oeste y el Velo al este. El nivel de una región crece con la distancia a la casa de su facción; las regiones de la franja central son **en disputa** (sin facción) y tienen una **Brecha**. Los nombres, tipos de región y el resto de reglas de zona son de `17-mundo-zonas-y-viaje.md`.
9. **Puntos de interés generados** al arrancar (son pocos y baratos de calcular): por raza, una **zona inicial** y una **capital** en las regiones de tierra más cercanas a la casa de su facción; un **cementerio** por región de tierra; una **Brecha** por región en disputa. Se marcan en el terreno (empedrado en las capitales, suelo de Brecha, tierra en los cementerios) sin cambiar nunca si una casilla se puede andar, y alrededor no se ponen objetos.
10. **Objetos fijos** con catálogo propio en datos compartidos (`shared/data/world_objects.json`): el cliente necesita los mismos ids. Como mucho un objeto por bloque de 4 × 4 casillas, lo que da 256 por trozo y cabe en el `array` del protocolo (contador u8, máximo 255).
11. **Versión del trozo** = un hash de (semilla, versión del generador). Cambia si cambia cualquiera de las dos, y el cliente vuelve a pedir el trozo. El cliente la compara **por igualdad**, nunca por orden. En la v0.2 se le suma el número de cambios de los jugadores en el trozo.
12. **Un continente en la v0.1** (`map_id` 0, San Borondón), de `Worldgen.MapChunks` × `Worldgen.MapChunks` trozos (64 × 64 = 4096 × 4096 casillas por defecto). Fuera del mapa no hay trozos y nada se puede andar.
13. **Fuera de la v0.1:** cambios de los jugadores en el terreno (v0.2), varios continentes (v0.2), plantillas de lugar diseñadas a mano (las coloca 17 sobre los puntos reservados), nombres de Markov y recursos por bioma (v0.3), objetos que bloquean el paso (v0.2, el catálogo ya trae `blocks`).

## Requisitos
**Generación**
R1. Misma semilla, mismo tamaño y misma versión del generador producen exactamente los mismos bytes para cada trozo (`corners`, `objects`, `decal_seed`, `version`).
R2. Semillas distintas producen mundos distintos.
R3. Las esquinas del borde compartido por dos trozos vecinos son iguales en los dos.
R4. Todos los ids de `corners` existen en `shared/data/terrain.json`; los objetos usan ids de `shared/data/world_objects.json`.
R5. Los bordes del mapa son agua profunda (el continente es una isla).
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

Configuración (`server/config/worldserver.d/s22_worldgen.conf.dist`):

| Clave | Por defecto | Qué es |
|---|---|---|
| `Worldgen.Seed` | 1347 | Semilla del mundo (u64) |
| `Worldgen.MapChunks` | 64 | Lado del continente en trozos |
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

Los métodos nuevos tienen cuerpo por defecto (vacío) para que los falsos de `ITerrain` de otros tests sigan compilando.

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
- Puntos de interés: 8 zonas iniciales y 8 capitales andables en el lado de su facción, un cementerio por región de tierra, Brechas solo en regiones en disputa.
- Flujo con `FakeClient`: entrada al mundo → 9 trozos; petición en el radio → datos con 4225 esquinas; fuera del radio o de otro mapa → nada; moverse dentro del trozo → nada; cambiar de trozo → nueva lista; petición repetida → nada; paquete mal formado → nada.
- Caché: el trozo se descarga tras el retardo si no queda nadie cerca y no antes.
- Rendimiento: media de generación por trozo medida en un test (unos 7,5 ms en la compilación Debug de los tests; varias veces menos en Release).

## Preguntas abiertas
- Tamaño definitivo del continente de la v0.1 (por defecto 4096 × 4096 casillas) y semilla del reino de la comunidad.
- Nombres de los continentes en orden de aparición (San Borondón primero, según `idea.md`).
