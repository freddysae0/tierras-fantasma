# Sistema 10 · Inventario y equipo (v0.1)
Implementa `IInventory` (`server/src/game/core/contracts/s10_inventory.hpp`) en `server/src/game/systems/s10_inventory/`: mochila, bolsas equipables, 17 ranuras de equipo, mover, intercambiar, partir, juntar, destruir y equipar, con persistencia en `character_inventory` y equipo inicial por clase. Spec: [`docs/sistemas/10-inventario-y-equipo.md`](../../docs/sistemas/10-inventario-y-equipo.md). Fuera (v0.2 o posterior): banco, recompra, inspeccionar, bolsas especializadas, cola de escritura de 1 s, bloqueo de objetos y vinculación al equipar.
Rama: la del worktree del agente (desde `feature/esqueleto-del-servidor`) · Runner de tests: `powershell -ExecutionPolicy Bypass -File tools/server.ps1 test`; solo los míos: `server/build/bin/tf_tests.exe inventory`.

## Specs
S1. Huecos: "mochila base y bolsas equipables; huecos de equipo (cabeza, hombros, pecho, manos, cintura, piernas, pies, muñecas, cuello, anillos, abalorios, espalda, mano principal, mano secundaria, a distancia…)". Numeración de la spec (R1): equipo 0-16, bolsas 17-20, mochila 21-36; en el protocolo, `(container, slot)` con container 0 = personaje y 1-4 = bolsas equipadas en 17-20.
    Aceptación: las reglas de ranura se leen de `server/data/s10_inventory/inventory.json`. Comprobación: tests `inventory_*`.
S2. "mover, intercambiar, partir y juntar pilas" (R10-R12) y "destruir" (R15-R16, con `confirm` si la calidad es poco común o mejor). Todo o nada: si una parte no vale, no cambia nada.
    Aceptación: casos 1-4, 9, 11, 14, 15 de la spec. Comprobación: `test_moves.cpp`.
S3. "equipar validando la competencia de clase, el nivel y el tipo de hueco con IItems::can_use / info; armas a dos manos" (R3-R8). Armadura no se cambia en combate (ICombat::in_combat). Dos armas solo con las clases de `dual_wield_classes`.
    Aceptación: casos 5-8 de la spec. Comprobación: `test_equip.cpp`.
S4. "Publica ItemAdded, ItemRemoved, ItemEquipped e ItemUnequipped, y pide a IUnitStats::recalculate tras cambiar el equipo." y "average_item_level, para el resumen de poder que usa el sistema 18".
    Comprobación: `test_equip.cpp`, `test_contract.cpp`.
S5. "Tú guardas las posiciones (owner_guid, bag, slot, item_guid, item_id, count) en character_inventory (server/sql/characters/10_NNN_*.sql), con su CharacterPart."
    Aceptación: guardar y cargar devuelve el mismo inventario; borrar el personaje borra sus filas. Comprobación: `test_persistence.cpp`.
S6. "Equipo inicial por clase en datos: se entrega en el primer login (escucha PlayerEnteredWorld con first_login)."
    Comprobación: `test_persistence.cpp`.
S7. Opcodes en `shared/protocol/opcodes/10-inventory.json` (0x0A00-0x0AFF): "SMSG_INVENTORY_FULL al entrar al mundo (todos los huecos); CMSG_SWAP_ITEM, CMSG_SPLIT_ITEM, CMSG_EQUIP_ITEM, CMSG_DESTROY_ITEM; SMSG_INVENTORY_UPDATE (huecos cambiados); SMSG_INVENTORY_ERROR (enum de motivos)". Añadido: CMSG_AUTOSTORE_ITEM (quitarse una pieza a la mochila). Cada petición lleva `request_id` (repetida = misma respuesta, R23) y el `item_guid` esperado (R24).
    Comprobación: tests de cada opcode (aceptado, rechazado, datos inválidos).
S8. Observabilidad: evento `inventory.move` (character_guid, opcode, result) cuando falla; `inventory.destroy` (item_id, quality, count); métricas `inventory_requests_total.<opcode>.<result>`, `inventory_flood_dropped_total`, `items_destroyed_by_player_total`. Límite de 20 peticiones por segundo por personaje (`Inventory.MaxRequestsPerSecond`).

## Tasks
- T1 | S1, S7 | documento ODD, opcodes, migración y datos · principal | hecho | commit: ver git log ("feat(inventario): opcodes, tabla y datos")
- T2 | S1-S4 | estado en memoria, IInventory y reglas de ranura, con tests · principal | hecho | commit: ver git log ("feat(inventario): estado, contrato IInventory y reglas de equipo")
- T3 | S2, S3, S7, S8 | manejadores de los opcodes, idempotencia y límite de peticiones · principal | hecho | commit: ver git log ("feat(inventario): opcodes de mover, partir, equipar y destruir")
- T4 | S5, S6 | CharacterPart, SMSG_INVENTORY_FULL al entrar y equipo inicial · principal | hecho | commit: ver git log ("feat(inventario): persistencia, inventario al entrar y equipo inicial")
- T5 | — | spec a "implementado (v0.1)" y decisiones · principal | hecho | commit: ver git log ("docs(inventario)")

## Decisiones
- `character_inventory.bag` guarda el `container` del protocolo (0 personaje, 1-4 bolsas equipadas), no el guid de la bolsa: una bolsa con contenido no se puede mover (R13), así que el índice es estable y evita una indirección. Columnas: `owner_guid, bag, slot, item_guid (PK), item_id, count`.
- Guardado: el CharacterPart borra y reescribe las filas del personaje dentro de la transacción del `CharacterStore` (02/24 deciden cuándo). La cola FIFO de 1 s (R21-R22) queda para cuando exista 24.
- `count_item`, `remove_item`, `add_item` y `free_slots` solo miran mochila y bolsas, nunca lo equipado.
- `average_item_level`: suma de `item_level` de las 17 ranuras de equipo dividida entre 17; un arma a dos manos cuenta también por la mano secundaria vacía.
- Equipar: nivel (`info.required_level`) da `INV_CANT_EQUIP_LEVEL`; si `can_use` dice que no, `INV_CANT_EQUIP_PROFICIENCY`. Muerto (IUnitStats::is_alive) da `INV_DEAD`.
- Sin IItems instalado no se puede crear ni validar nada: las operaciones que lo necesitan fallan sin cambiar nada.

## Cambios fuera de mi sistema
- Ninguno en el núcleo ni en contratos de otros. Para coordinar con 09: `IItems::next_item_guid` debe arrancar por encima de `MAX(item_guid)` de `character_inventory` (o de su `item_instance`, si guarda todas las instancias), porque `item_guid` es la clave primaria de mi tabla.
- Los `item_id` del equipo inicial (`server/data/s10_inventory/inventory.json`, 1001-1110) son provisionales: deben coincidir con las plantillas de `server/data/s09_items/`. Si no existen, se registra un aviso y no se entrega ese objeto.

## Peticiones al cliente
- Interfaz de bolsas: mochila de 16 casillas y hasta 4 bolsas (tamaño en `containers` de SMSG_INVENTORY_FULL/UPDATE), arrastrar entre casillas (CMSG_SWAP_ITEM), partir con Mayús + clic y cantidad (CMSG_SPLIT_ITEM), clic derecho para equipar (CMSG_EQUIP_ITEM), arrastrar fuera para destruir con confirmación si la calidad es poco común o mejor (CMSG_DESTROY_ITEM con `confirm` = 1).
- Hoja de personaje: las 17 ranuras de equipo (0-16) y las 4 de bolsa (17-20); arrastrar una pieza fuera de su ranura a la mochila (CMSG_SWAP_ITEM) o clic derecho para guardarla (CMSG_AUTOSTORE_ITEM).
- Cada petición lleva un `request_id` creciente y el `item_guid` que el cliente cree que hay en el origen. Ante SMSG_INVENTORY_ERROR, el cliente vuelve al último estado recibido del servidor y enseña el texto del motivo (de la tabla de textos, no del código).

## Log
L1. Petición original, palabra por palabra: "Implementa IInventory (contracts/s10_inventory.hpp). Huecos y movimientos: mochila base y bolsas equipables; huecos de equipo (cabeza, hombros, pecho, manos, cintura, piernas, pies, muñecas, cuello, anillos, abalorios, espalda, mano principal, mano secundaria, a distancia…); mover, intercambiar, partir y juntar pilas; destruir; equipar validando la competencia de clase, el nivel y el tipo de hueco con IItems::can_use / info; armas a dos manos. Integración: Publica ItemAdded, ItemRemoved, ItemEquipped e ItemUnequipped, y pide a IUnitStats::recalculate tras cambiar el equipo. average_item_level, para el resumen de poder que usa el sistema 18. Alcance de 4 casillas para hablar con PNJ (decisión C7), si lo necesitas. Instancias de objeto: las crea el sistema 09 (IItems::next_item_guid y su estado). Tú guardas las posiciones (owner_guid, bag, slot, item_guid, item_id, count) en character_inventory (server/sql/characters/10_NNN_*.sql), con su CharacterPart. Coordina con el contrato de 09: si falta algo (crear instancia, durabilidad), añádelo al final y apúntalo. Si no existe IItems en tests, usa un falso. Equipo inicial por clase en datos: se entrega en el primer login (escucha PlayerEnteredWorld con first_login). Opcodes en shared/protocol/opcodes/10-inventory.json (0x0A00-0x0AFF; tu rango hexadecimal es 0x0A00, el 10 en hexadecimal): SMSG_INVENTORY_FULL al entrar al mundo (todos los huecos); CMSG_SWAP_ITEM, CMSG_SPLIT_ITEM, CMSG_EQUIP_ITEM, CMSG_DESTROY_ITEM; SMSG_INVENTORY_UPDATE (huecos cambiados); SMSG_INVENTORY_ERROR (enum de motivos). El aspecto del equipo visible lo enviará el sistema 21. Apunta en "Peticiones al cliente" la interfaz de bolsas y personaje."
L2. Alcance v0.1: banco (R17-R18), recompra (R19), inspeccionar (R30), bolsas especializadas (R14), bloqueo (R20), vinculación al equipar (09 R16), único equipado (09 R12) y la cola de escritura (R21-R22) quedan fuera; el aspecto visible (R27) lo envía 21. No hizo falta el alcance de 4 casillas (sin banco).
