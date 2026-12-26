# Inventario y equipo

> **Estado:** implementado (v0.1). · **Versión del juego:** v0.1 (ranuras de equipo, mochila, bolsas, mover, dividir, apilar, destruir, equipar, aspecto LPC) · v0.2 (banco con bolsas, inspeccionar a otro jugador) · **Depende de:** objetos (`09-objetos.md`), personajes y clases, combate, moneda (`11-moneda-vendedores-y-comercio.md`), arte LPC (`docs/arte/guia-de-arte.md`).

## Qué es
Dónde lleva el personaje sus cosas y qué lleva puesto. El jugador abre la mochila y las bolsas, arrastra objetos entre casillas, divide pilas, tira lo que no quiere, se pone y se quita armas y armaduras, y deja lo que sobra en el banco de una capital. Lo que lleva equipado se ve encima del personaje (capas del generador LPC) y cambia sus estadísticas, su animación de ataque y lo que aporta en las batallas por las Brechas.

## Cómo lo hace WoW (y sus emuladores)
- **Una sola tabla para todo lo que lleva el personaje:** `characters.character_inventory` con `guid` (personaje), `bag` (0 = el propio personaje; si no, el guid de la bolsa que lo contiene), `slot` e `item` (guid de la instancia, clave primaria). El banco también va ahí.
- **Rangos de ranuras cuando `bag` = 0** (AzerothCore, WotLK): 0-18 equipo (cabeza, cuello, hombros, camisa, pecho, cintura, piernas, pies, muñecas, manos, dedo 1, dedo 2, abalorio 1, abalorio 2, espalda, mano principal, mano secundaria, a distancia, tabardo), 19-22 bolsas equipadas, 23-38 mochila (16 casillas), 39-66 banco (28), 67-73 bolsas del banco (7), 74-85 recompra al vendedor (12), 86-117 llavero, 118-135 monedas especiales. En el código son constantes `EQUIPMENT_SLOT_HEAD` … `EQUIPMENT_SLOT_TABARD`, `INVENTORY_SLOT_BAG_START`, `INVENTORY_SLOT_ITEM_START`, `BANK_SLOT_ITEM_START`, `BUYBACK_SLOT_START`…
- **`InventoryType`** de la plantilla dice qué ranura acepta el objeto: una mano, mano principal, mano secundaria, dos manos, escudo, sostenido en mano izquierda, a distancia, arrojadiza, bolsa…
- **Mensajes:** `CMSG_SWAP_ITEM` (bolsa y casilla de origen y destino), `CMSG_SWAP_INV_ITEM` (dentro de la mochila), `CMSG_AUTOEQUIP_ITEM` (equipar en la ranura que toque), `CMSG_AUTOSTORE_BAG_ITEM`, `CMSG_SPLIT_ITEM` (con cantidad), `CMSG_DESTROYITEM`; el servidor responde con `SMSG_INVENTORY_CHANGE_FAILURE` y un código de error cuando no puede.
- **Reglas de equipar:** requisitos de nivel, clase y competencia; un arma a dos manos vacía la mano secundaria (hace falta hueco para guardarla); solo algunas clases llevan dos armas; la armadura no se cambia en combate, las armas sí; una bolsa no se puede quitar si tiene algo dentro.
- **Banco:** solo se usa junto a un banquero. Las bolsas del banco se compran con precios crecientes.
- **Aspecto:** el servidor envía a los jugadores cercanos qué objeto visible lleva cada personaje en cada ranura (campos `PLAYER_VISIBLE_ITEM_*`), y el cliente lo dibuja.
- **Guardado:** los emuladores modifican el inventario en memoria y lo guardan periódicamente y al desconectar; solo algunas operaciones (comercio, correo) fuerzan un guardado inmediato del inventario y el dinero.

## Decisiones para Tierras Fantasma

### Qué copiamos
- Una tabla `character_inventory` con `(personaje, bolsa, casilla)` y el guid del objeto como clave, con rangos de ranuras para equipo, bolsas, mochila, banco y recompra.
- Las 17 ranuras de equipo de WoW que pide el diseño (sin camisa ni tabardo), 4 bolsas equipables, mochila de 16, banco de 28 con 7 bolsas compradas.
- Los mismos mensajes (intercambiar, equipar automáticamente, guardar automáticamente, dividir, destruir) y un código de error en cada rechazo.

### Qué adaptamos
- **Distancias continuas:** el movimiento es libre, así que toda distancia de esta spec (al banquero, al inspeccionar) es la distancia euclídea entre las posiciones del servidor, medida en casillas de 32 × 32 como unidad ("4 casillas" = 128 px).
- **Numeración propia** (no la de WoW), sin huecos para ranuras que no tenemos:

| Ranura | Nº | Constante | Acepta (`inventory_type`) | Visible (capa LPC) | Durabilidad |
|---|---|---|---|---|---|
| Cabeza | 0 | `EQUIPMENT_SLOT_HEAD` | 1 cabeza | Sí: sombrero/yelmo | Sí |
| Cuello | 1 | `EQUIPMENT_SLOT_NECK` | 2 cuello | No | No |
| Hombros | 2 | `EQUIPMENT_SLOT_SHOULDERS` | 3 hombros | Sí: hombreras | Sí |
| Espalda | 3 | `EQUIPMENT_SLOT_BACK` | 4 espalda | Sí: capa | No |
| Pecho | 4 | `EQUIPMENT_SLOT_CHEST` | 5 pecho | Sí: torso | Sí |
| Muñecas | 5 | `EQUIPMENT_SLOT_WRISTS` | 6 muñecas | Sí: brazales | Sí |
| Manos | 6 | `EQUIPMENT_SLOT_HANDS` | 7 manos | Sí: guantes | Sí |
| Cintura | 7 | `EQUIPMENT_SLOT_WAIST` | 8 cintura | Sí: cinturón | Sí |
| Piernas | 8 | `EQUIPMENT_SLOT_LEGS` | 9 piernas | Sí: piernas | Sí |
| Pies | 9 | `EQUIPMENT_SLOT_FEET` | 10 pies | Sí: calzado | Sí |
| Anillo 1 y 2 | 10, 11 | `EQUIPMENT_SLOT_FINGER1/2` | 11 anillo | No | No |
| Abalorio 1 y 2 | 12, 13 | `EQUIPMENT_SLOT_TRINKET1/2` | 12 abalorio | No | No |
| Mano principal | 14 | `EQUIPMENT_SLOT_MAIN_HAND` | 13 una mano, 14 mano principal, 15 dos manos | Sí: arma | Sí |
| Mano secundaria | 15 | `EQUIPMENT_SLOT_OFF_HAND` | 13 una mano (si la clase lleva dos armas), 16 escudo, 17 sostenido en mano izquierda | Sí: escudo o segunda arma | Escudo y arma sí |
| A distancia | 16 | `EQUIPMENT_SLOT_RANGED` | 18 a distancia (arco, arco largo, ballesta, honda), 19 arrojadiza | Sí: arco o ballesta a la espalda | Sí |
| Bolsas | 17-20 | `BAG_SLOT_START`… | 20 bolsa | No | No |
| Mochila | 21-36 | `BACKPACK_SLOT_START`… | cualquiera | — | — |
| Banco | 37-64 | `BANK_SLOT_START`… | cualquiera | — | — |
| Bolsas del banco | 65-71 | `BANK_BAG_SLOT_START`… | 20 bolsa | — | — |
| Recompra | 72-83 | `BUYBACK_SLOT_START`… | solo el sistema | — | — |

- **Dirección de una casilla en el protocolo:** `(container, slot)`. `container` = 0 es el propio personaje (rangos de arriba); 1-4 son las bolsas equipadas en 17-20; 5-11 son las bolsas del banco en 65-71. El servidor traduce `container` al guid de la bolsa. Cada petición incluye además el `item_guid` esperado en el origen.
- **Orden de escritura en la base de datos** (la parte del vídeo de duplicar objetos):
  - Cada personaje tiene una **cola de escritura propia y ordenada** (FIFO). Todo lo que toca su inventario pasa por ella, en el orden en que se aplicó.
  - **Movimientos dentro del mismo personaje** (intercambiar, dividir, juntar, equipar, banco): se aplican en memoria, se responde al cliente y se encolan; la cola se vacía como mucho cada segundo en una transacción. Si el servidor cae, se pierde como mucho un segundo de reordenación, nunca un objeto ni una copia.
  - **Lo que crea, destruye o cambia de dueño** (destruir, botín, comercio, correo, vendedor, fabricación): se escribe primero en una transacción, y solo cuando se confirma se aplica en memoria y se avisa al cliente. Mientras tanto, los objetos implicados están **bloqueados**.
  - Si una escritura de la cola falla, el servidor desconecta al personaje y lo recarga desde la base de datos: la memoria nunca manda sobre el disco.
- **Dos armas:** solo guerrero, cazador, pícaro y monje (dato `can_dual_wield` de la clase).
- **Herramientas** (pico, cuchillo de desollar, caña de pescar…) funcionan desde cualquier casilla de la mochila o las bolsas, no desde el banco. No ocupan ranura de equipo.
- **Aspecto en capas LPC:** cada plantilla equipable visible apunta a un `display_id`; cada visualización dice qué categoría del generador LPC usa, qué hoja y qué variante de paleta (hierro, acero, bronce…), si oculta el pelo o la barba, y qué animación de ataque da el arma.

| Ranura visible | Categoría LPC | Notas |
|---|---|---|
| Cabeza | sombrero / yelmo | `hides_hair`, `hides_beard` (un bacinete con almófar tapa ambos) |
| Hombros | hombreras | |
| Espalda | capa | Capa trasera y delantera según la dirección |
| Pecho | torso (camisa, jubón, malla, placas) | |
| Muñecas | brazales | |
| Manos | guantes | |
| Cintura | cinturón | |
| Piernas | piernas (calzas, grebas) | |
| Pies | calzado | |
| Mano principal | arma | `attack_animation`: tajo (espada, hacha, maza), estocada (lanza, asta, daga), lanzamiento (bastón), disparo (arco, ballesta) |
| Mano secundaria | escudo o arma | |
| A distancia | arco o ballesta | A la espalda; en la mano solo al disparar |

  El orden de pintado por dirección (espalda, izquierda, frente, derecha) lo da la tabla de capas del cliente, no el servidor. Las piezas LPC usadas se apuntan en el archivo de créditos.
- **"Saber qué llevo equipado":** el servidor mantiene por personaje un **resumen de equipo** (qué objeto hay en cada ranura, tipo de armadura y de arma, si está roto, estadísticas totales, nivel de objeto medio). Lo usan el combate (daño, animación), las batallas por las Brechas (ataque y defensa), la hoja de personaje del cliente y la inspección de otros jugadores. Se recalcula al equipar, desequipar, romperse o repararse algo, nunca a partir de lo que diga el cliente.

### Qué dejamos fuera
- Camisa y tabardo (el tabardo puede volver con las órdenes, para el emblema).
- Llavero y monedas especiales en el inventario (las monedas viven en `characters`, ver `11-…`).
- Ordenar las bolsas automáticamente (más adelante; es solo una secuencia de intercambios validados).
- Bolsas dentro del banco compartidas entre personajes de la cuenta.

## Requisitos
R1. Cada personaje tiene 17 ranuras de equipo (0-16), 4 ranuras de bolsa (17-20), una mochila de 16 casillas (21-36), un banco de 28 casillas (37-64), 7 ranuras de bolsa del banco (65-71) y 12 casillas de recompra (72-83).
R2. En `character_inventory` no pueden existir dos filas con el mismo (personaje, bolsa, casilla) ni dos filas con el mismo `item_guid`.
R3. Un objeto solo puede ir a una ranura de equipo cuyo conjunto de `inventory_type` aceptados incluya el de su plantilla (tabla de ranuras).
R4. Equipar exige todos los requisitos de `09-objetos.md` R13 y R12, más: personaje vivo, sin lanzar nada, objeto no bloqueado y, si es armadura, fuera de combate.
R5. Equipar un arma a dos manos con algo en la mano secundaria mueve ese objeto a la primera casilla libre de la mochila o las bolsas; si no hay sitio, se rechaza con `INV_FULL` y no cambia nada.
R6. Equipar algo en la mano secundaria con un arma a dos manos en la principal mueve el arma a dos manos a una casilla libre, con la misma regla de sitio.
R7. Solo las clases con `can_dual_wield` pueden poner un arma de una mano en la mano secundaria.
R8. Equipar con `CMSG_AUTOEQUIP_ITEM` elige la ranura: la primera libre de las válidas (anillo 1 antes que 2, abalorio 1 antes que 2); si todas están ocupadas, intercambia con la primera.
R9. Al cambiar de arma se reinicia el temporizador de ataque y se recalcula el resumen de equipo en el mismo tick.
R10. Mover un objeto a una casilla ocupada por otro intercambia ambos, siempre que cada uno sea válido en su nuevo sitio; si no, se rechaza entero.
R11. Mover un objeto sobre una pila de la misma plantilla con hueco las junta; si no cabe entera, se completa la pila de destino y el resto se queda en el origen.
R12. Dividir una pila exige 1 ≤ cantidad < tamaño de la pila, y un destino vacío o una pila de la misma plantilla con hueco suficiente; la suma total no cambia.
R13. Una bolsa no se puede quitar, mover ni destruir si tiene algo dentro; una bolsa no puede guardarse dentro de sí misma, y una bolsa con contenido no puede guardarse dentro de otra.
R14. Las bolsas especializadas (herbolario, minero, peletero) solo aceptan materiales de su subclase.
R15. Destruir un objeto exige `confirm` = 1 si su calidad es poco común o mejor, se escribe con su fila `DESTROY/DESTROY_BY_PLAYER` en `item_ledger` en una transacción, y solo después se avisa al cliente.
R16. Destruir parte de una pila (cantidad menor que la pila) es válido y deja el resto.
R17. El banco solo se puede abrir a 4 casillas o menos de un PNJ banquero; se cierra solo si el personaje se aleja más de 6 casillas, y con el banco cerrado se rechaza cualquier movimiento hacia o desde las casillas 37-71.
R18. Comprar una ranura de bolsa del banco cobra el precio de la siguiente ranura según `bank_bag_slot_price` y aumenta `characters.bank_bag_slots` en la misma transacción.
R19. Las casillas de recompra solo las escribe el sistema (venta a un PNJ) y se vacían al desconectar, destruyendo esos objetos con motivo `VENDOR_SELL` (ver `11-…`).
R20. Un objeto bloqueado (en una ventana de comercio, en una escritura pendiente, en el correo que se está enviando) no se puede mover, dividir, equipar, usar, vender ni destruir.
R21. Los movimientos dentro del mismo personaje se aplican en memoria, se encolan en orden en la cola de escritura del personaje y se guardan en una transacción como mucho 1 segundo después; al desconectarse se vacía la cola antes de liberar al personaje.
R22. Si falla una escritura de la cola de un personaje, el servidor lo desconecta, descarta su estado en memoria y lo vuelve a cargar de la base de datos en el siguiente inicio de sesión.
R23. Cada petición de inventario lleva `request_id`; una petición repetida recibe la misma respuesta y no se vuelve a aplicar. Al entrar en el mundo la cuenta empieza de cero.
R24. Cada petición indica `item_guid` esperado en el origen; si no coincide con el que hay, se rechaza con `ITEM_NOT_FOUND`.
R25. Todo rechazo envía `SMSG_INVENTORY_CHANGE_FAILURE` con el `request_id` y un código de error, y el inventario del cliente vuelve al estado del servidor.
R26. Al entrar en el mundo, el servidor envía el inventario completo (`SMSG_INVENTORY_SNAPSHOT`); después, solo diferencias (`SMSG_INVENTORY_DELTA`).
R27. El servidor envía a los jugadores que tienen al personaje a la vista el `display_id` de cada ranura visible (12 valores) en el bloque de creación, y solo los que cambian después.
R28. El resumen de equipo de un personaje (objeto por ranura, tipo de armadura por ranura, tipos de arma, rotos, estadísticas totales y nivel de objeto medio) lo calcula el servidor y se envía al cliente en `SMSG_CHARACTER_STATS` cada vez que cambia.
R29. Las batallas por las Brechas y el combate leen el resumen de equipo del servidor, nunca valores enviados por el cliente.
R30. Inspeccionar a otro jugador (v0.2) exige tenerlo a 10 casillas o menos y devuelve su equipo visible y no visible, sin durabilidad ni contenido de bolsas.
R31. Un personaje no puede recibir un objeto si no hay casilla libre válida; el que lo envía (botín, compra, correo, fabricación) lo trata como error sin perder nada (ver cada sistema).
R32. Cada tipo de casilla tiene en la interfaz un nombre en español leído de la tabla de textos, no del código.

## Datos

### `world`
- **`item_display`**: `display_id` PK, `lpc_category` (hat, shoulders, cape, torso, bracers, gloves, belt, legs, feet, weapon, shield, ranged), `sheet_path` (ruta dentro de `art/`), `palette_variant`, `hides_hair`, `hides_beard`, `attack_animation` (slash, thrust, spellcast, shoot, none), `credit_id` (FK a la tabla de créditos de arte).
- **`equipment_slot_rule`**: `slot` (0-16), `inventory_type` (aceptados), `visible`, `has_durability`. Es la tabla de ranuras de arriba, en datos.
- **`bank_bag_slot_price`**: `slot_index` (1-7), `price` (cornados). Propuesta: 10 reales, 1 dobla, 5, 10, 25, 50 y 100 doblas.
- **`class_template.can_dual_wield`** (en la tabla de clases, de la spec de personajes).

### `characters`
- **`character_inventory`**: `character_guid` BIGINT, `bag_guid` BIGINT (0 = el personaje), `slot` SMALLINT, `item_guid` BIGINT PK. UNIQUE (`character_guid`, `bag_guid`, `slot`). FK `item_guid` → `item_instance.guid`. CHECK de rango de `slot` cuando `bag_guid` = 0 (0-83).
- **`characters.bank_bag_slots`** SMALLINT (0-7).
- La recompra se guarda en `character_inventory` (casillas 72-83) para no perderla si el servidor cae, y se vacía al desconectar.

## Implementación v0.1 (decisiones)
Código en `server/src/game/systems/s10_inventory/`; documento ODD en [`odd/tasks/sistema-10-inventory.md`](../../odd/tasks/sistema-10-inventory.md).
- **Opcodes reales** (`shared/protocol/opcodes/10-inventory.json`): `SMSG_INVENTORY_FULL` (en vez de `SMSG_INVENTORY_SNAPSHOT`), `SMSG_INVENTORY_UPDATE` (en vez de `SMSG_INVENTORY_DELTA`), `SMSG_INVENTORY_ERROR` (en vez de `SMSG_INVENTORY_CHANGE_FAILURE`, enum `InventoryError` con prefijo `INV_`), `CMSG_SWAP_ITEM`, `CMSG_SPLIT_ITEM`, `CMSG_EQUIP_ITEM` (el `CMSG_AUTOEQUIP_ITEM` de la tabla, sin `confirm_bind` hasta que 09 exponga la vinculación), `CMSG_AUTOSTORE_ITEM` y `CMSG_DESTROY_ITEM`. Ambos mensajes del servidor llevan el tamaño de cada contenedor.
- **`character_inventory`**: `item_guid` (PK), `owner_guid`, `bag`, `slot`, `item_id`, `count`. `bag` es el `container` del protocolo (0 personaje, 1-4 bolsas equipadas), no el guid de la bolsa: una bolsa con contenido no se mueve (R13), así que el índice es estable. Cantidad y plantilla se guardan aquí; el resto de la instancia (durabilidad, vinculación) es de 09.
- **Guardado**: el `CharacterPart` reescribe las filas del personaje dentro de la transacción de guardado del `CharacterStore`. La cola propia de 1 s (R21-R22) llega con la persistencia (24).
- **Reglas de ranura, dos armas y equipo inicial** en `server/data/s10_inventory/inventory.json`. El equipo inicial se entrega en el primer login (`PlayerEnteredWorld.first_login`) y se equipa lo marcado con `equip`. Cada clase empieza con un arma, pecho y piernas de nivel 1 que puede llevar, y con comida o bebida.
- **Al cargar las bolsas** se descarta lo que el registro del 09 da por gastado (`DESTROY` con motivo `USE`). Es la única lectura de tablas de otro sistema: el servidor pudo caer después de gastarlo y antes de guardar las bolsas. Queda en el log como `inventory.spent_item_dropped`.
- `stored_item_guid` dice qué instancia hay en un hueco de la mochila o de una bolsa, y `take_one` saca una unidad de esa pila concreta (09, al usar un objeto).
- `add_item`, `remove_item`, `count_item` y `free_slots` solo usan mochila y bolsas. `average_item_level` = suma de las 17 ranuras / 17; un arma a dos manos cuenta también por la mano secundaria vacía.
- Pendiente para v0.2 o cuando existan sus dependencias: banco y recompra (R17-R19), bolsas especializadas (R14), bloqueo (R20), único equipado y vinculación (09 R12, R16), registro `item_ledger` al destruir (R15, tabla de 09), reinicio del temporizador de ataque (R9, lo hace 05 escuchando `ItemEquipped`), aspecto visible (R27, sistema 21) e inspección (R30).

## Mensajes cliente-servidor
| Opcode | Dirección | Estado de sesión | Contenido | Validación del servidor |
|---|---|---|---|---|
| `CMSG_SWAP_ITEM` | cliente → servidor | `in_world` | `request_id`, `src_container`, `src_slot`, `src_item_guid`, `dst_container`, `dst_slot`, `dst_item_guid` (0 si vacío) | Casillas existentes y accesibles (banco abierto si toca), guid esperados en ambos lados, ninguno bloqueado, cada objeto válido en su destino (R3-R7, R13-R14), reglas de juntar pilas (R11) |
| `CMSG_SPLIT_ITEM` | cliente → servidor | `in_world` | `request_id`, `src_container`, `src_slot`, `src_item_guid`, `dst_container`, `dst_slot`, `count` | R12; destino vacío o pila compatible; reserva un guid nuevo si el destino está vacío |
| `CMSG_AUTOEQUIP_ITEM` | cliente → servidor | `in_world` | `request_id`, `src_container`, `src_slot`, `src_item_guid`, `confirm_bind` | R4-R8; vinculación al equipar (`09-…` R16) |
| `CMSG_AUTOSTORE_ITEM` | cliente → servidor | `in_world` | `request_id`, `src_container`, `src_slot`, `src_item_guid` | Hay casilla libre válida; si es armadura equipada, fuera de combate |
| `CMSG_DESTROY_ITEM` | cliente → servidor | `in_world` | `request_id`, `container`, `slot`, `item_guid`, `count`, `confirm` | Objeto del jugador, no bloqueado, 1 ≤ count ≤ pila, `confirm` si calidad ≥ 2, bolsa vacía si es bolsa (R13, R15) |
| `CMSG_BANKER_ACTIVATE` | cliente → servidor | `in_world` | `banker_guid` | PNJ banquero, a ≤ 4 casillas, de la facción del jugador o neutral, jugador vivo |
| `CMSG_BUY_BANK_SLOT` | cliente → servidor | `in_world` | `request_id`, `banker_guid` | Banco abierto, quedan ranuras, moneda suficiente (transacción con `money_ledger`, ver `11-…`) |
| `CMSG_INSPECT` | cliente → servidor | `in_world` | `target_guid` | Objetivo visible a ≤ 10 casillas; límite de 1 por segundo |
| `SMSG_INVENTORY_SNAPSHOT` | servidor → cliente | — | Todas las casillas con (`container`, `slot`, `item_guid`) y los datos de instancia | Al entrar en el mundo |
| `SMSG_INVENTORY_DELTA` | servidor → cliente | — | `request_id` (si responde a una petición), lista de casillas cambiadas | — |
| `SMSG_INVENTORY_CHANGE_FAILURE` | servidor → cliente | — | `request_id`, `error` (`ITEM_NOT_FOUND`, `CANT_EQUIP_LEVEL`, `CANT_EQUIP_PROFICIENCY`, `CANT_EQUIP_IN_COMBAT`, `INV_FULL`, `BAG_NOT_EMPTY`, `WRONG_BAG_TYPE`, `ITEM_LOCKED`, `BANK_CLOSED`, `NOT_ENOUGH_MONEY`, `UNIQUE_EQUIPPED`, `CONFIRM_REQUIRED`…) | — |
| `SMSG_BANK_OPENED` / `SMSG_BANK_CLOSED` | servidor → cliente | — | `banker_guid` | — |
| `SMSG_VISIBLE_EQUIPMENT` | servidor → cliente | — | `player_guid`, lista de (`slot`, `display_id`) cambiados | Solo a quien tiene al jugador a la vista |
| `SMSG_CHARACTER_STATS` | servidor → cliente | — | Resumen de equipo y estadísticas totales | — |
| `SMSG_INSPECT_RESULT` | servidor → cliente | — | `target_guid`, `entry` por ranura, encantamientos, gemas | — |

## Reglas de autoridad y anti-trampas
- **El cliente solo propone un movimiento.** El servidor comprueba cada casilla, cada guid y cada regla; si algo falla, rechaza entero (nunca aplica medio intercambio).
- **Doble referencia** (`container`/`slot` + `item_guid`): un mensaje que llega tarde, después de otro que movió el objeto, se rechaza en vez de actuar sobre lo que haya ahora.
- **Carreras entre mensajes:** todos los mensajes de inventario de un personaje se procesan en el hilo de su mapa, en orden. No hay dos manejadores tocando el mismo inventario a la vez.
- **Duplicar dividiendo:** la división crea una instancia nueva con un guid recién reservado y resta del origen en la misma operación; la suma de `count` antes y después es igual (test obligatorio). Dividir y luego desconectar antes del guardado deja la base de datos en el estado anterior completo (ni la división ni media).
- **Duplicar desconectando:** el clásico "muevo, me desconecto, el servidor guarda a medias". Imposible porque cada lote de la cola es una transacción y lo que cambia de dueño no se aplica en memoria hasta confirmar en disco.
- **Duplicar con el banco:** el banco es parte del mismo personaje y de la misma cola; no hay copia "del banco" en otro sitio.
- **Equipar lo que no puedes:** requisitos comprobados al equipar y otra vez al recalcular estadísticas.
- **Cambiar de armadura en combate:** rechazado (`CANT_EQUIP_IN_COMBAT`).
- **Inundación:** máximo de 20 mensajes de inventario por segundo por sesión; lo que pase se descarta y se cuenta en métricas.
- **Abrir el banco a distancia:** se valida la distancia al banquero al abrir y en cada movimiento.

## Observabilidad
- **Eventos anchos:** `inventory.move` (character_guid, opcode, src, dst, item_guid, result) muestreado al 1 % cuando acierta y al 100 % cuando falla; `inventory.destroy` (item_guid, entry, quality, count); `inventory.write_batch` (character_guid, ops, duration_ms, result); `inventory.write_failed` (character_guid, error) siempre; `bank.slot_bought` (character_guid, slot_index, price).
- **Métricas:** `inventory_requests_total{opcode,result}`, `inventory_write_batch_duration_ms` (histograma), `inventory_write_queue_depth` (por mapa), `inventory_write_failed_total`, `inventory_flood_dropped_total`, `bank_slots_bought_total`, `items_destroyed_by_player_total{quality}`.
- **Fuentes y sumideros de economía:** las ranuras de banco son un sumidero de moneda (`money_ledger` con motivo `BANK_SLOT`); destruir es un sumidero de objetos (`item_ledger` con `DESTROY_BY_PLAYER`).
- **Alertas:** cualquier `inventory.write_failed`; cola de escritura de un mapa por encima de 1.000 operaciones durante más de 10 segundos.

## Casos de prueba
1. Intercambiar dos objetos de la mochila: ambos cambian de casilla y, tras vaciar la cola, la base de datos coincide con la memoria.
2. Juntar 15 + 10 minerales con pila máxima 20: queda 20 en destino y 5 en origen.
3. Dividir 5 de una pila de 20 a una casilla vacía: 15 + 5, guid nuevo en el destino, `SPLIT` en el registro, suma igual.
4. Dividir 20 de una pila de 20, o 0: rechazado.
5. Equipar un mandoble con un escudo puesto y la mochila llena: rechazado con `INV_FULL`, nada cambia.
6. Equipar un mandoble con escudo y hueco libre: el escudo va al hueco y el mandoble a la mano principal.
7. Sacerdote intenta poner una daga en la mano secundaria: rechazado (no lleva dos armas); pícaro: aceptado.
8. Cambiar el peto en combate: rechazado; cambiar la espada en combate: aceptado y se reinicia el temporizador de ataque.
9. Quitar una bolsa con objetos: `BAG_NOT_EMPTY`.
10. Meter mineral en una bolsa de herbolario: `WRONG_BAG_TYPE`.
11. Destruir un objeto verde sin `confirm`: `CONFIRM_REQUIRED`; con él, desaparece y hay fila en el registro antes del aviso.
12. Mover al banco sin banquero cerca: `BANK_CLOSED`; alejarse 7 casillas con el banco abierto lo cierra.
13. Comprar la primera ranura del banco con moneda justa: ranuras = 1, moneda = 0, fila en `money_ledger`.
14. Enviar el mismo `CMSG_SWAP_ITEM` dos veces con el mismo `request_id`: solo se aplica una vez.
15. Mensaje viejo con `src_item_guid` que ya no está en esa casilla: `ITEM_NOT_FOUND`.
16. Matar el proceso del servidor tras 20 movimientos sin vaciar la cola: al volver, el inventario es el último lote confirmado; ningún objeto aparece dos veces ni falta.
17. Forzar un fallo de escritura: el personaje es desconectado y al volver tiene el estado de la base de datos.
18. Otro jugador entra en el radio de visión: recibe los 12 `display_id` visibles; cambiar de yelmo le envía solo esa ranura.
19. Romperse el peto: el resumen de equipo deja de sumar su armadura y llega `SMSG_CHARACTER_STATS`.
20. Enviar 50 mensajes de inventario en un segundo: se procesan 20 y se cuentan 30 descartados.
21. Yelmo con `hides_hair`: el cliente oculta la capa de pelo (prueba del cliente).

## Preguntas abiertas
- **Tamaños de bolsa:** propuesta 6, 8, 10, 12 y 14 casillas según material y calidad; las especializadas, 4 más que una normal de su nivel. ¿Algún tope?
- **Precio de las ranuras del banco:** la propuesta de arriba es de WoW a ojo; hay que ajustarla cuando exista la curva de ingresos por nivel.
- **¿Banco compartido entre personajes de la misma cuenta?** WoW no lo tuvo hasta mucho después; facilita pasar cosas entre personajes propios.
- **Tabardo y camisa:** ¿vuelven con las órdenes (emblema) o nunca?
- **¿Mostrar el arma a distancia en la espalda siempre** o solo la principal? Depende de cómo quede con las capas LPC (prueba en la página de revisión del arte).
- **Inspeccionar en v0.1 o v0.2:** a la comunidad le gusta ver el equipo de los demás; es barato si el resumen de equipo ya existe.

## Fuentes
- [AzerothCore wiki: character_inventory](https://www.azerothcore.org/wiki/character_inventory)
- [AzerothCore wiki: item_template (InventoryType)](https://www.azerothcore.org/wiki/item_template)
- [wow_messages: CMSG_SWAP_ITEM](https://gtker.com/wow_messages/docs/cmsg_swap_item.html)
- [Warcraft Wiki: Durability (ranuras sin durabilidad)](https://warcraft.wiki.gg/wiki/Durability)
- [Universal LPC Spritesheet Character Generator](https://liberatedpixelcup.github.io/Universal-LPC-Spritesheet-Character-Generator/)
- Estudio propio previo: [`docs/arquitectura/emuladores-wow.md`](../arquitectura/emuladores-wow.md) (guardado periódico y asíncrono)
