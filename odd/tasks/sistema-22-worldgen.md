# Sistema 22 · Generación del mundo por semilla
Spec: `docs/sistemas/22-generacion-del-mundo.md` (escrita en este trabajo). Alcance: v0.1 (un continente, trozos, regiones, puntos de interés, envío al cliente). Fuera: cambios de los jugadores sobre el terreno (v0.2), varios continentes, nombres de Markov.
Rama: la del worktree del agente (a partir de `feature/esqueleto-del-servidor`) · Runner de tests: `powershell -ExecutionPolicy Bypass -File tools/server.ps1 test`; solo este sistema: `server/build/bin/tf_tests.exe worldgen`

## Specs
S1. Spec: "Escribe docs/sistemas/22-generacion-del-mundo.md siguiendo docs/sistemas/_plantilla.md" y "Añádela al catálogo docs/sistemas/README.md".
    Aceptación: spec con todas las secciones de la plantilla y línea del catálogo enlazada.
S2. Generación: "determinista por semilla: ruido (implementa un value o simplex noise propio, sin librerías); biomas y relieve, costas, ríos si es barato".
    Aceptación: misma semilla = mismos bytes; otra semilla = otros; sin costuras entre trozos; bordes de agua profunda. Comprobación: `worldgen_generator_*`.
S3. Terreno: "Los ids de terreno salen de shared/data/terrain.json" y "Una casilla se puede andar si sus 4 esquinas son de terreno andable. Implementa ITerrain (contracts/s22_terrain.hpp) con esa semántica para is_walkable(map, x, y), y provéelo (sustituye al FlatTerrain del núcleo)".
    Comprobación: `worldgen_terrain_*`.
S4. Regiones: "provincias o regiones Voronoi (TerrainInfo::region_id, que el sistema 17 usará para las zonas), y nivel de región".
    Comprobación: `worldgen_layout_*`.
S5. Objetos: "objetos fijos (árboles, rocas) con kind de terrain.json o de un catálogo propio en datos".
    Aceptación: kinds de `shared/data/world_objects.json`, ≤ 255 por trozo (contador u8 del protocolo), sobre casillas andables.
S6. Puntos de interés: "zonas iniciales por raza, cementerios, Brechas, capitales: ofrece métodos al final de tu contrato, por ejemplo poi(kind) o spawn_points(region), y documéntalos".
    Comprobación: `worldgen_layout_*`.
S7. Protocolo "tal cual": SMSG_CHUNK_AVAILABLE 0x0050 (3 × 3, se reenvía al cambiar de trozo: "escucha EntityMoved y PlayerEnteredWorld"), CMSG_CHUNK_REQUEST 0x0051 ("Respondes solo los que estén en el radio del jugador (validación)"), SMSG_CHUNK_DATA 0x0052 (corners 65 × 65, objects).
    Comprobación: `worldgen_stream_*` con FakeClient.
S8. Rendimiento y estado: "Caché de trozos generados con descarga cuando no hay nadie cerca (histéresis)", "Generar un trozo debe costar pocos milisegundos; mídelo en un test", versión de trozo, "Semilla del mundo en config (worldserver.d/s22_worldgen.conf.dist)".
S9. Observabilidad: `worldgen.layout_ready` / `worldgen.layout_failed` y métricas `worldgen.*` (lista en la spec).

## Tasks
- T1 | S1 | Spec 22 y catálogo · principal | hecho | commit: 0dcf9a4
- T2 | S2-S3, S5 | Ruido, carga de datos (terrain.json, world_objects.json, worldgen.json) y generador de trozos, con tests de determinismo, costuras y rendimiento · principal | hecho | commit: c367b2a (datos y contrato), 0966754 (código y tests)
- T3 | S4, S6 | Regiones Voronoi, niveles, puntos de interés y su contrato · principal | hecho | commit: c367b2a (datos y contrato), 0966754 (código y tests)
- T4 | S3, S8 | `WorldTerrain` (ITerrain) con caché e histéresis, config · principal | hecho | commit: c367b2a (datos y contrato), 0966754 (código y tests)
- T5 | S7, S9 | Envío de trozos (opcodes, eventos, validación) con FakeClient · principal | hecho | commit: c367b2a (datos y contrato), 0966754 (código y tests)

## Cambios fuera de mi sistema
- `server/src/game/core/contracts/s22_terrain.hpp` (mi contrato): añadidos al final `PoiKind`, `PointOfInterest`, `RegionInfo` y métodos **virtuales con implementación por defecto** (para no romper los falsos de `ITerrain` que escriban otros sistemas): `points_of_interest`, `start_location`, `nearest_poi`, `region`, `regions`, `find_walkable_near`.
- `server/CMakeLists.txt`: definición `TF_SHARED_DATA_DIR` (ruta a `shared/data`) en `tf_game`, pública. Si otro sistema añade la misma, quedarse con una.
- `shared/data/world_objects.json`: catálogo nuevo de objetos fijos (lo lee también el cliente).

## Notas para otros sistemas
- 02 (personajes): colocar a los personajes nuevos en `ITerrain::start_location(race_id)`; con el terreno generado, la posición (0, 0) es mar abierto y no se puede andar.
- 21 (movimiento): `is_walkable` no llena la caché (si el trozo no está generado, mira 4 esquinas en el generador).
- 17 (zonas): `region_id` 1..256 con el tamaño por defecto; nombres y tipos de región son suyos.

## Peticiones al cliente
- Leer `shared/data/world_objects.json` para dibujar los `objects` de `SMSG_CHUNK_DATA` (kind = `id`).
- Las posiciones de `objects` son **globales en casillas** (como las entidades), no relativas al trozo.
- `version` del trozo es un hash (semilla + versión del generador): compararla por igualdad, nunca por orden. Como la semilla no viaja al cliente, la caché puede indexarse solo por `cx_cy` + versión.
- Un trozo ya recibido no se reenvía mientras siga en el radio del jugador: pedir solo los que falten.

## Log
L1. Petición original, palabra por palabra (resumen de la parte de este sistema, el texto completo está en la conversación del coordinador): "=== TU SISTEMA: 22 · Generación del mundo por semilla, carpeta s22_worldgen. LA SPEC NO EXISTE AÚN: escríbela tú primero === Escribe docs/sistemas/22-generacion-del-mundo.md siguiendo docs/sistemas/_plantilla.md. [...] El protocolo ya está acordado con el cliente Godot [...] Impleméntalo tal cual [...] Tests: determinismo (misma semilla, mismos bytes), walkable, validación del radio y el flujo con FakeClient."
L2. Decisión: value noise propio (más simple de explicar que simplex) con domain warping; ríos de agua somera vadeable para no partir el continente.
L3. Decisión: como mucho un objeto por bloque de 4 × 4 casillas (256 por trozo, recortado a 255) porque el `array` del protocolo lleva contador u8.
L4. Decisión: las marcas de los puntos de interés solo sustituyen esquinas andables y no de agua, así `is_walkable` da lo mismo con el trozo generado o sin él (consulta barata sin llenar la caché).
L5. Rendimiento medido (Debug): unos 7,5 ms por trozo; la colocación del mundo al arrancar bajó de ~1,2 s a ~0,3 s con un mapa de tierra grueso (una muestra cada 16 casillas) en vez de buscar tierra casilla a casilla en las provincias de mar.
L6. Pruebas: `server/build/bin/tf_tests.exe worldgen` → 20 passed; suite completa (`tools/server.ps1 test`) → 71 passed y protocolo al día.
