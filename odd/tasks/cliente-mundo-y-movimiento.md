# Cliente: mundo por trozos y movimiento libre (C3 y C4)
Fases C3 y C4 de [`docs/arquitectura/cliente.md`](../../docs/arquitectura/cliente.md): trozos de 64 × 64 con caché en disco, terreno por esquinas con las reglas del catálogo de arte, calcomanías, objetos fijos, entidades por visibilidad con interpolación, y nuestro personaje con predicción y reconciliación. Contra un mundo simulado, porque las specs 21 (movimiento y visibilidad) y 22 (mundo por semilla) del servidor aún no existen: el protocolo es una **propuesta del cliente** marcada así en `opcodes.json`.
Rama: feature/esqueleto-del-cliente · Runner de tests: `tools/client.ps1 test`

## Specs
S1. Protocolo propuesto: `SMSG_CHUNK_AVAILABLE`, `CMSG_CHUNK_REQUEST`, `SMSG_CHUNK_DATA` (65 × 65 esquinas con el id de terreno, objetos y semilla de calcomanías), `SMSG_OBJECT_CREATE`, `SMSG_OBJECT_DESTROY`, `SMSG_MOVE_UPDATE`, `CMSG_MOVE_INPUT` (secuencia + dirección 0-8, canal de movimiento) y `SMSG_MOVE_ACK`.
S2. Terreno: `shared/data/terrain.json` (ids, códigos del catálogo, andable, color, parejas de transición con el nombre de su arte). Regla de esquinas TL + 2·TR + 4·BL + 8·BR y celda (x mod 4, y mod 4), con `set_cell` por código; usa los PNG de `client/assets/terrain/` si existen y, si no, texturas provisionales. Una casilla mezclada sin transición dibujada (pareja sin arte, o tres o cuatro terrenos) se compone por capas: el terreno más bajo entero y cada uno más alto encima con borde irregular y reborde oscuro, en el orden de `TerrainTileSet.LAYER_ORDER` (agua abajo, hierba y nieve arriba). Nunca una casilla entera de un solo terreno: daba costas en escalera.
    Aceptación: tests de la regla, de la celda del atlas y de las fuentes del TileSet.
S3. Caché: un trozo se reutiliza solo con la versión que anuncia el servidor; el cliente pide solo los que le faltan.
    Aceptación: test con el mock (segunda entrada: 9 de 9 trozos desde la caché).
S4. Movimiento: regla única `Movement.step` (8 direcciones, diagonal normalizada, eje a eje para deslizar por las paredes, caja de pies ±0.3 × ±0.15) con casos compartidos en `shared/protocol/movement_cases.json` para que el servidor C++ dé lo mismo.
    Aceptación: el test del cliente pasa todos los casos.
S5. Predicción y reconciliación (`LocalPlayer`): entrada cada 50 ms, una parada se envía una sola vez, la confirmación del servidor descarta las entradas procesadas y reaplica las demás; las correcciones se cuentan.
    Aceptación: tests de predicción, reconciliación sin corrección, con corrección, y contra el mock con la misma regla (0 correcciones).
S6. Otras entidades interpoladas 100 ms por detrás; personajes y objetos ordenados por su fila (y-sort).
S7. Rendimiento: el relleno de trozos tiene un presupuesto de 2 ms por fotograma (`WorldView.BUILD_BUDGET_MS`).
S8. Observabilidad: `world.chunk_loaded` (con `cached` y `wait_ms`), `world.ready`, `move.corrected`; el panel F3 enseña posición, trozo, trozos cargados y pendientes, entidades, correcciones y ms de relleno.

## Tasks
- T1 | S1, S2 | principal: protocolo y datos de terreno | hecho | commit: (ver git log)
- T2 | S2, S3, S6, S7 | principal: TerrainData, TerrainTileSet, ChunkView, ChunkCache, WorldController, WorldView, EntityView | hecho | commit: (ver git log)
- T3 | S4, S5 | principal: Movement, LocalPlayer, casos compartidos | hecho | commit: (ver git log)
- T4 | S1-S8 | principal: mundo simulado (generador, tick de 50 ms, criaturas que pasean) y pantalla del mundo | hecho | commit: (ver git log)
- T5 | S1, S4 | sesión del servidor: specs 21 y 22, implementar el lado real y la regla en C++ con los casos compartidos | pendiente | commit: —

## Log
L1. Peticiones de la persona, palabra por palabra: "Necesito que sigas avanzando autónomamente. Moquea siempre que el servidor no esté listo [...]" y "Voy a salir, te dejo trabajando autónomamente [...] cuando vire quiero que tengan todo el mundo hecho o el mayor avance posible."
L2. Registro tardío (no parar era parte de la petición).
L3. Decisiones del principal: posiciones en casillas con decimales; el agua somera y la de pantano se vadean (la sesión de assets lo dejó a mi criterio); los objetos fijos todavía no colisionan (falta exportar las formas `collision:` del arte); los tipos de objeto del mock (1 árbol, 2 roca) son provisionales. Los dispatchers ya no registran "sin manejador", porque varios escuchan la misma conexión.
L4. Pruebas observadas: 86 tests en verde; recorrido sin ventana hasta `world.ready` (9 trozos, 5 entidades); capturas en el segundo monitor de todas las pantallas y del mundo (costa, transiciones, caminos, rocas, árboles, jabalíes, lobo y otro jugador).
