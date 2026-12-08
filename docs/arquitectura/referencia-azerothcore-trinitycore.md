# Cómo lo hacen AzerothCore y TrinityCore (base de las specs 21-24)

Lectura directa del código, sin copiar nada (son GPL). Commits leídos: AzerothCore `17154fb`, TrinityCore 3.3.5 `273b004` y TrinityCore master `633af18`. Prefijos de los enlaces:
- **[AC]** https://github.com/azerothcore/azerothcore-wotlk/blob/17154fb5a9cd0062ded3d86af83fa6f11b343f36/
- **[TC3]** https://github.com/TrinityCore/TrinityCore/blob/273b004df0407904a98c8d6b66446a01d860dbd7/
- **[TCM]** https://github.com/TrinityCore/TrinityCore/blob/633af188abd846473abe08ed4180aa2dde964d3e/

## 1. Movimiento y visibilidad

**El cliente manda su posición y el servidor se la cree.** En TC 3.3.5, `HandleMovementOpcode` primero valida quién mueve. Después limpia banderas contradictorias o no autorizadas: raíz y movimiento a la vez, vuelo sin aura, izquierda y derecha juntas… Ignora paquetes durante un teletransporte o mientras corre un spline del servidor. Ajusta la hora del cliente con el desfase de reloj y reenvía el movimiento a los cercanos. **No comprueba velocidad ni distancia.** AzerothCore deja el antitrampas para un módulo externo, mediante ganchos. ([TC3]src/server/game/Handlers/MovementHandler.cpp, [AC]src/server/game/Handlers/MovementHandler.cpp)

**Criaturas.** `MotionMaster` es una pila de generadores (perseguir, seguir, ir a un punto, volver a casa, huir, rutas). Cada generador lanza un spline: el camino se calcula con Detour sobre la malla de navegación y se envía entero en un solo paquete. El cliente lo interpola y el servidor avanza su copia en cada tic. ([TC3]src/server/game/Movement/)

**Rejillas y celdas.** Un mapa son 64 × 64 rejillas de 533,33 yardas, y cada rejilla 8 × 8 celdas de ~66,7 yardas. Los objetos viven en contenedores por celda y por tipo. Se recorren con visitantes ("notifiers"). La rejilla es la unidad de carga de terreno, colisiones, navegación y apariciones. ([TC3]src/server/game/Grids/)
- TC descarga rejillas vacías con estados ACTIVE → IDLE → REMOVAL y un temporizador (`GridCleanUpDelay` = 5 min). ([TC3]src/server/game/Grids/GridStates.cpp)
- AC carga rejillas alrededor de los jugadores y no las descarga hasta apagar.

**Distancia de visión.** 100 yardas en continentes y 170 en instancias, configurable por tipo de mapa. ([TC3]src/server/game/Entities/Object/ObjectDefines.h)

**Solo se envía lo que cambia.** Cada objeto tiene una máscara de campos modificados. Un setter marca el bit y mete el objeto una vez en la lista de "sucios" del mapa. Al final del tic del mapa se construye un paquete por jugador con los campos marcados que ese jugador puede ver: público, privado, dueño, grupo. Cada jugador guarda el conjunto de objetos que su cliente conoce. Al entrar en rango se envía la creación completa; al salir, va a la lista de fuera de rango. Los paquetes de más de 100 bytes se comprimen con zlib. ([TC3]src/server/game/Entities/Object/Object.cpp, Updates/UpdateData.cpp, Player.cpp `UpdateVisibilityOf`)

**Ritmo.** El mundo se actualiza cada `MapUpdateInterval` (10 ms). Cada mapa (continente o instancia) se reparte a un hilo de un pool. **La unidad de paralelismo es el mapa entero**, nunca una zona dentro de un mapa. La visibilidad se recalcula por lotes cada 1 s (`Visibility.Notify.Period`), no en cada tic. ([TC3]src/server/game/Maps/MapManager.cpp, MapUpdater.cpp, Map.cpp)

## 2. Mundo y datos de mapa

Por cada rejilla se cargan:
- el archivo de mapa: áreas, alturas en 129² + 128², líquidos y agujeros;
- la tesela de colisiones (vmap);
- la de navegación (mmap, Recast/Detour).

([AC]src/server/game/Grids/GridTerrainLoader.cpp)

TC master comparte el terreno entre instancias con recuento de referencias por rejilla. ([TCM]src/server/game/Maps/TerrainMgr.h)

Las instancias son mapas hijos que se crean por jugador o grupo (`MapManager`, `MapInstanced`; en master, un mapa por clave (mapa, instancia)).

## 3. Red

**Sockets.** Boost.Asio con hilos de red. AC limita por sesión la cola de entrada (2000 paquetes, 1 MiB) y la de salida (16 MiB); si se superan, cierra la conexión. ([AC]src/server/apps/worldserver/worldserver.conf.dist)

**Tabla de opcodes.** Cada manejador declara el estado de sesión que exige (`STATUS_AUTHED`, `LOGGEDIN`…) y dónde se procesa:
- en el hilo de red;
- en el del mundo (`THREADUNSAFE`);
- en el del mapa (`THREADSAFE`).

Como mucho se procesan 100 paquetes por sesión y tic. ([TC3]src/server/game/Server/Protocol/Opcodes.h, WorldSession.cpp)

**Antiinundación.** Hay un contador por opcode y segundo con una política: registrar, expulsar o banear. TC tiene los límites en el código; AC los lee de una tabla `antidos_opcode_policies`. ([TC3]WorldSession.cpp `DosProtection`, [AC]src/server/game/Server/WorldSession.cpp)

**Tiempos.** 15 min en la pantalla de login y 60 s inactivo en juego (`SocketTimeOutTime*`).

**Paso del authserver al worldserver (3.3.5).** Con un SRP6 correcto, el authserver escribe la `session_key` en `auth.account`. El worldserver la lee al recibir `CMSG_AUTH_SESSION` y comprueba:
- el resumen;
- el reino;
- el baneo;
- el nivel de acceso.

Solo se cifra la **cabecera** de los paquetes, con ARC4. ([TC3]src/server/authserver/Server/AuthSession.cpp, src/server/game/Server/WorldSocket.cpp)

**TC master: login por HTTPS (el modelo que seguimos).** `LoginRESTService` es un servidor HTTPS (puerto 8081) con rutas JSON: formulario, SRP, login y refresco del ticket.
- El login correcto devuelve un **ticket** aleatorio de 20 bytes con caducidad, guardado en la base de datos.
- Los fallos se cuentan; al llegar a `WrongPass.MaxCount` se banea la IP o la cuenta.
- Al entrar al reino, el servidor genera un secreto de 32 bytes por sesión. El worldserver comprueba el pase con HMAC, deriva una clave y cifra **el paquete entero con AES-GCM**.

([TCM]src/server/bnetserver/REST/LoginRESTService.cpp, src/server/shared/Realm/RealmList.cpp, src/server/game/Server/WorldSocket.cpp)

## 4. Persistencia

**Tres bases de datos:** auth, characters y world. Cada una tiene un pool con hilos asíncronos y conexiones síncronas, y sentencias preparadas en un enum por base. Los resultados asíncronos vuelven como *callbacks* que se ejecutan en el hilo dueño: el mundo o la sesión. ([TC3]src/server/database/Database/DatabaseWorkerPool.h)

**Carga al entrar.** `LoginQueryHolder` lanza ~30 consultas (auras, hechizos, misiones, inventario, correo…). Cuando terminan todas, se ejecuta `HandlePlayerLogin`. ([TC3]src/server/game/Handlers/CharacterHandler.cpp)

**Guardado.**
- `Player::SaveToDB` escribe todo en **una transacción**.
- El intervalo (`PlayerSaveInterval`, 90 s en TC y 15 min en AC) se reparte al azar entre 0,5× y 1,5× para no guardar a todos a la vez.
- AC guarda además justo después de eventos importantes (`PlayerSave.AdditionalSaves`).
- También se guarda al salir.
- Los objetos llevan estado (sin cambios, cambiado, nuevo, borrado) y solo se escribe lo cambiado.

([TC3]src/server/game/Entities/Player/Player.cpp)

**Borrado de personajes.** Se borran o se "desvinculan" de la cuenta, y los desvinculados se purgan pasados `CharDelete.KeepDays`.

**GUID.** Hay un generador por tipo. Al arrancar se lee `SELECT MAX(guid)` de cada tabla. ([TC3]src/server/game/Globals/ObjectMgr.cpp `SetHighestGuids`)

**Migraciones.** Los archivos SQL de unas carpetas se comparan con la tabla `updates` (nombre, hash, estado). Al arrancar se aplican los que faltan. En AC, los cambios nuevos van a `pending_db_*` y la integración continua les pone fecha. ([TC3]src/server/database/Updater/, [AC].github/workflows/import_pending.yml)

**Contenido.** La base world se carga una vez al arrancar en almacenes de solo lectura (`ObjectMgr`). Las apariciones se agrupan por celda y se crean al cargar la rejilla.

## Lo que adoptamos (resumen para las specs)

1. **Movimiento validado en el servidor desde el día 1.** El cliente manda entradas (dirección + secuencia), no posiciones. El servidor simula con la misma regla que el cliente (`shared/protocol/movement_cases.json`) y confirma con `SMSG_MOVE_ACK`. Mejoramos a TC y AC, que se fían de la posición del cliente.
2. **Rejilla de dos niveles.** El trozo de 64 × 64 casillas es la unidad de carga (terreno generado por semilla y apariciones). Una celda más pequeña es la unidad de consulta de visibilidad. Descarga con histéresis cuando no queda nadie cerca.
3. **Solo lo que cambia, una vez por tic.** Creación y destrucción por el canal fiable; posición por el no fiable. Cada jugador guarda el conjunto de entidades que conoce.
4. **Visibilidad por lotes**, no en cada tic.
5. **Un hilo de simulación** para el mundo, uno de red (el mismo, ENet sin bloqueo) e hilos de base de datos. Paralelizar por mapa si algún día hace falta.
6. **Límites por sesión:** paquetes por tic, cola de entrada, opcodes por segundo (en datos) y tiempos de inactividad.
7. **Login HTTPS con pase de un solo uso**, como TC master. Argon2id en vez de SRP. Cifrado del paquete entero en ENet derivado del pase (spec 23).
8. **Base de datos asíncrona** con callbacks en el hilo del mundo, carga por partes y guardado en una transacción, escalonado al azar y también tras eventos importantes.
9. **Migraciones por archivo y hash**, válidas en SQLite y en Postgres.
10. **Contenido en datos de solo lectura.** En nuestro caso, JSON en git (`server/data/`) en lugar de una base world.
