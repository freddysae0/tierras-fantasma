# Sistema 21 · Movimiento y visibilidad
Simulación de entradas en el servidor con la misma regla que el cliente, rejilla de celdas, conjunto de entidades conocidas por jugador y envío de creación, destrucción y posiciones. Alcance: la v0.1 de [`docs/sistemas/21-movimiento-y-visibilidad.md`](../../docs/sistemas/21-movimiento-y-visibilidad.md). Fuera: colisiones con objetos, sigilo, splines de criaturas, varios hilos.
Rama: worktree-agent-afbfeecbfef726e54 (desde feature/esqueleto-del-servidor) · Runner de tests: `powershell -ExecutionPolicy Bypass -File tools/server.ps1 test` y `server/build/bin/tf_tests.exe movement` / `visibility`

## Specs
S1. Spec: "LA SPEC NO EXISTE AÚN: escríbela tú primero […] Añádela al catálogo docs/sistemas/README.md".
    Aceptación: `docs/sistemas/21-movimiento-y-visibilidad.md` con el formato de `_plantilla.md` y enlazada en el catálogo. Comprobación: lectura.
S2. Regla de movimiento: "La regla de movimiento debe ser idéntica a la del cliente […] velocidad fija y diagonal normalizada; primero el eje x y después el y […]; una caja de pies de ±0.3 × ±0.15". "Haz que un test los lea igual que el test golden lee golden.txt (TF_SHARED_DIR) y que pasen todos." (spec R1-R4)
    Aceptación: los 7 casos de `movement_cases.json` pasan con tolerancia 0,0001. Comprobación: `tf_tests.exe movement_cases`.
S3. Entradas: "CMSG_MOVE_INPUT 0x0070 […] El servidor aplica una entrada por tic de 50 ms, en orden." "SMSG_MOVE_ACK 0x0071: sequence, x, y y speed tras simular hasta esa entrada." Anti-trampas: "nunca aceptas posiciones del cliente, solo entradas; secuencias que solo pueden avanzar; tope de entradas por tic; velocidad desde el servidor." (R5-R11)
    Aceptación: tests de entrada aceptada, una por tic, secuencia repetida, dirección inválida, tope por tic, sin repetición. Comprobación: `tf_tests.exe movement_`.
S4. Canal: "SMSG_MOVE_UPDATE […] por el canal no fiable (net::Channel::unreliable): el núcleo hoy envía todo por el fiable. Añade a Session/World una forma mínima de elegir el canal por paquete y apúntalo."
    Aceptación: `Packet::channel`; `World::flush_network` lo pasa a ENet; los tests ven el canal de `SMSG_MOVE_UPDATE`. Comprobación: `tf_tests.exe visibility_move_update`.
S5. Visibilidad: "Sustituye el IVisibility simple del núcleo […] Rejilla de celdas para las consultas. Conjunto de entidades conocidas por jugador. Envía OBJECT_CREATE al entrar en el radio (también el del propio jugador, el primero, justo tras SMSG_LOGIN_VERIFY_WORLD: escucha PlayerEnteredWorld) y OBJECT_DESTROY al salir o al desaparecer. MOVE_UPDATE de los que se mueven a los que los ven, una vez por tic. Recalcula la visibilidad por lotes. relocate para movimientos del servidor […]: publica EntityMoved." (R12-R22)
    Aceptación: tests de entrada al mundo, radio con margen, otro mapa, MOVE_UPDATE, salida, relocate, consultas de la rejilla. Comprobación: `tf_tests.exe visibility_`.
S6. Aspecto y apariciones: "Si no tienes de dónde leerlos, añade a entity.hpp un componente Appearance mínimo y apúntalo. […] define CreatureSpawned/EntitySpawned y EntityDespawned al final de game_events.hpp si no existen y apúntalo." (R23)
    Aceptación: `OBJECT_CREATE` de jugador con aspecto, de criatura con plantilla de 08 (falso). Comprobación: `tf_tests.exe visibility_create`.
S7. Observabilidad: contadores `movement.*` y `visibility.*` de la spec, sin datos personales. Comprobación: tests que leen `tf::metrics()`.

## Tasks
- T1 | S1 | Spec 21 y catálogo · principal | hecho | commit: f6f24d5
- T2 | S2 | Regla de movimiento en C++ y test con `movement_cases.json` · principal | hecho (7/7 casos) | commit: e0bd15e
- T3 | S4 | Canal por paquete en `Packet` y `World::flush_network` · principal | hecho | commit: 9f1565c
- T4 | S3, S7 | Cola de entradas, `CMSG_MOVE_INPUT`, `SMSG_MOVE_ACK` y anti-trampas · principal | hecho | commit: 9c018c2
- T5 | S5-S7 | Rejilla, visibilidad, `relocate`, eventos de aparición y `IMovement` · principal | hecho (código en 9c018c2; tests y configuración) | commit: 7db9ef3
- T6 | S1 | Cerrar: estado de la spec, documento ODD, informe · principal | hecho | commit: a0b8247 y el siguiente

## Cambios fuera de mi sistema
- `docs/sistemas/README.md`: enlace a la spec 21.
- `common/packet.hpp`: campo `Packet::channel` (0 fiable por defecto, 1 no fiable) y constantes `kReliableChannel` / `kUnreliableChannel`. No viaja por la red.
- `game/world.cpp` (`flush_network`): pasa `packet.channel` a `EnetServer::send`.
- `game/core/entity.hpp` (al final): componente `Appearance` (los 6 campos de aspecto; lo rellena 02) y `facing_to_wire` / `facing_from_wire`.
- `game/core/game_events.hpp` (al final): `EntitySpawned` y `EntityDespawned` (los publican 08 y 13).
- `game/core/contracts/s21_visibility.hpp` (al final): `add_entity`, `remove_entity` y `can_see`, **virtuales con implementación por defecto** (los falsos de otros sistemas siguen compilando); componente `ObjectDisplay` para entidades que no son jugadores ni criaturas (nodos del 13).
- `game/core/contracts/s21_movement.hpp` (nuevo): `IMovement` (`speed`, `set_speed`, `is_moving`).
- Para los demás sistemas (aviso al coordinador):
  - **02:** publicar `PlayerEnteredWorld` justo después de enviar `SMSG_LOGIN_VERIFY_WORLD` (así el propio `SMSG_OBJECT_CREATE` va detrás); rellenar `Appearance` al cargar; usar `facing_to_wire` en `SMSG_LOGIN_VERIFY_WORLD`; publicar `PlayerLeavingWorld` antes de quitar al jugador.
  - **08:** publicar `EntitySpawned` tras `add_creature` y `EntityDespawned` antes de `remove_creature`; mover criaturas con `IVisibility::relocate`.
  - **13:** nodos con `IVisibility::add_entity` / `remove_entity` y el componente `ObjectDisplay`.
  - **17:** teletransportes con `relocate` (vacía la cola de entradas y envía un `SMSG_MOVE_ACK` fiable).
  - Si alguien olvida los eventos, el lote de visibilidad sigue al día: mete en la rejilla a los jugadores y criaturas de `World` que no conocía y destruye los que ya no están.
- **Contradicción en el núcleo (no la he resuelto):** `enum Facing` de `entity.hpp` vale sur 0, oeste 1, norte 2, este 3; el protocolo (`SMSG_LOGIN_VERIFY_WORLD`, cliente) usa 0 abajo, 1 izquierda, 2 derecha, 3 arriba. Se traduce con las dos funciones; nadie debe hacer `static_cast` del enum al paquete.

## Peticiones al cliente
- **Ignorar un `SMSG_MOVE_ACK` con secuencia menor que la del último aplicado.** Las confirmaciones normales van por el canal no fiable, pero la de un teletransporte va por el fiable; al ser canales distintos, una vieja podría llegar después y devolver al personaje al sitio anterior. Con igual secuencia, aplicarla (la del teletransporte repite la última recibida).
- Aceptar `SMSG_MOVE_ACK` por los dos canales.
- `SMSG_MOVE_UPDATE` con `moving` = 0 llega también si un jugador pasa 5 tics sin entradas (por si se perdió su parada).

## Log
L1. Petición original, palabra por palabra:
"Eres un agente que implementa UN sistema del servidor del MMO "Tierras Fantasma" (C++20, CMake, MSVC en Windows). Trabajas en tu propio git worktree (una rama propia creada a partir de feature/esqueleto-del-servidor). Otros 23 agentes implementan los demás sistemas en paralelo en otras ramas, y luego se mezclan todas. Trabaja de forma autónoma de principio a fin: no hagas preguntas, decide tú siguiendo AGENTS.md (ante la duda, haz lo que hace World of Warcraft en estructura y flujos; nunca copies nombres, lore ni arte de WoW, ni código de emuladores GPL).
[…lecturas obligatorias, alcance v0.1, proceso ODD, compilar y probar, dependencias de otros sistemas y formato del informe final, tal como las recibió la sesión…]
=== TU SISTEMA: 21 · Movimiento y visibilidad, carpeta s21_movement. LA SPEC NO EXISTE AÚN: escríbela tú primero ===
Escribe docs/sistemas/21-movimiento-y-visibilidad.md siguiendo docs/sistemas/_plantilla.md, a partir de docs/arquitectura/referencia-azerothcore-trinitycore.md (secciones 1 y "Lo que adoptamos") y de la propuesta del cliente. Añádela al catálogo docs/sistemas/README.md si no está, y después impleméntala.
**El protocolo ya está acordado con el cliente Godot**, que lo usa contra un servidor simulado. Lo tienes en shared/protocol/opcodes.json, con docs que empiezan por "Propuesta del cliente". Impleméntalo tal cual:
- **SMSG_OBJECT_CREATE 0x0060:** guid, type ObjectType, template_id, name, level, faction, race_id, class_id, los 6 campos de aspecto, x, y, facing y speed en casillas/s.
- **SMSG_OBJECT_DESTROY 0x0061.**
- **SMSG_MOVE_UPDATE 0x0062:** guid, x, y, facing, moving y server_tick, por el canal no fiable (net::Channel::unreliable): el núcleo hoy envía todo por el fiable. Añade a Session/World una forma mínima de elegir el canal por paquete y apúntalo.
- **CMSG_MOVE_INPUT 0x0070:** sequence u32 y direction u8 (0 quieto; 1-8 = N, NE, E, SE, S, SO, O, NO). Unas 20 por segundo por el canal 1. El cliente manda una parada una sola vez. El servidor aplica una entrada por tic de 50 ms, en orden.
- **SMSG_MOVE_ACK 0x0071:** sequence, x, y y speed tras simular hasta esa entrada.
**La regla de movimiento debe ser idéntica a la del cliente** (client/world/movement.gd, Movement.step; léelo, no lo modifiques):
- velocidad fija y diagonal normalizada;
- primero el eje x y después el y (para deslizar por las paredes);
- una caja de pies de ±0.3 × ±0.15 casillas que tiene que caer entera en casillas andables.
Los casos están en shared/protocol/movement_cases.json (mapa ASCII, entradas y posición esperada, con tolerancia de 0.0001). Haz que un test los lea igual que el test golden lee golden.txt (TF_SHARED_DIR) y que pasen todos.
Para saber si una casilla se puede andar, usa ITerrain::is_walkable(map, x, y). Su semántica: la casilla que contiene (x, y) es andable si sus 4 esquinas son de terreno andable. Lo implementa el sistema 22; en tus tests, un falso a partir del mapa ASCII.
**Validación anti-trampas:**
- nunca aceptas posiciones del cliente, solo entradas;
- secuencias que solo pueden avanzar;
- tope de entradas por tic;
- velocidad desde el servidor.
**Visibilidad:**
- Sustituye el IVisibility simple del núcleo con world.services().provide<IVisibility>(…): la última provisión gana.
- Rejilla de celdas para las consultas.
- Conjunto de entidades conocidas por jugador.
- Envía OBJECT_CREATE al entrar en el radio (también el del propio jugador, el primero, justo tras SMSG_LOGIN_VERIFY_WORLD: escucha PlayerEnteredWorld) y OBJECT_DESTROY al salir o al desaparecer.
- MOVE_UPDATE de los que se mueven a los que los ven, una vez por tic.
- Recalcula la visibilidad por lotes.
- relocate para movimientos del servidor (teleports del 17, criaturas del 08): publica EntityMoved.
- Los datos de aspecto son del sistema 02. Si no tienes de dónde leerlos, añade a entity.hpp un componente Appearance mínimo y apúntalo.
- Las criaturas (08) y los nodos (13) avisarán con un evento de aparición: define CreatureSpawned/EntitySpawned y EntityDespawned al final de game_events.hpp si no existen y apúntalo."
L2. T1: spec escrita con las decisiones (radio 40 + margen 2, celdas de 16, lotes de 250 ms, ACK por el canal no fiable salvo tras teletransporte, velocidad 4/2). Contradicción encontrada: `enum Facing` de `entity.hpp` (sur 0, oeste 1, norte 2, este 3) frente al protocolo (0 abajo, 1 izquierda, 2 derecha, 3 arriba). No se cambia el enum; se añaden `facing_to_wire`/`facing_from_wire`. Aviso para el coordinador.
L3. Decisiones de implementación: una entrada por tic y sin repetir la última dirección si la cola está vacía (la parada no se reenvía); entradas descartadas sin tocar la secuencia cuando superan el tope por tic; en la cola llena se tira la más vieja para acotar el retraso. `moving` = dirección distinta de 0 (como el servidor simulado del cliente). `relocate` de un jugador vacía su cola y confirma con la secuencia más alta recibida por el canal fiable. La visibilidad crea a 40 casillas y destruye pasadas 42; lote cada 250 ms.
L4. Pruebas: `tools/server.ps1 test` en verde (ctest 2/2; `tf_tests.exe` 80 pasados, 0 fallados, de ellos 29 del sistema 21). `worldserver.exe --run-seconds 2` arranca con el sistema instalado.
