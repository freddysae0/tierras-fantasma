# Sistema 11 · Moneda, vendedores y comercio
Versión v0.1 de `docs/sistemas/11-moneda-vendedores-y-comercio.md`: moneda (`IMoney`), vendedores (lista, compra, venta, recompra, reparación), comercio entre jugadores con doble confirmación y correo del sistema. Fuera: correo entre jugadores (v0.2), la Lonja (v0.3), reconciliación horaria (R42) y la casilla "no se comerciará" (v0.3).
Rama: feature/sistema-11-economia (a partir de feature/esqueleto-del-servidor) · Runner de tests: `powershell -ExecutionPolicy Bypass -File tools/server.ps1 test` (solo este sistema: `server/build/bin/tf_tests.exe s11_`)

## Specs
S1. Moneda: "Implementa IMoney (contracts/s11_money.hpp). Moneda: dobla, real y cornado; 1 dobla = 100 reales = 10.000 cornados. Internamente, cornados en u64 con tope. Publica MoneyChanged."
    Aceptación: `modify_money` rechaza bajar de 0 y pasar de 9.999.999.999 sin cambiar nada (R1, R3, R4); cada cambio publica `MoneyChanged`, envía `SMSG_MONEY_UPDATE` y deja una fila en `money_ledger` al guardar (R2). Comprobación: `tf_tests s11_money`.
S2. Persistencia: "dinero y recompra (si debe persistir), en un CharacterPart." La recompra no persiste (R12: se destruye al desconectar).
    Aceptación: la moneda se guarda y se carga con un `CharacterPart` en `character_money`; la recompra se vacía al salir del mundo. Comprobación: `tf_tests s11_money_persists`, `s11_vendor_buyback_cleared`.
S3. Vendedores: "listas en datos (server/data/s11_economy/) por entry de criatura (npc_flags vendor, sistema 08); comprar, vender y recomprar (los últimos 12 vendidos); reparar (npc_flag repair; el coste sale de la durabilidad de IItems); alcance de 4 casillas con el PNJ".
    Aceptación: casos de prueba 1-4, 6, 8 y 13 de la spec; existencias limitadas compartidas que se reponen (R13); reparar cobra el coste exacto o falla entero (R14). Comprobación: `tf_tests s11_vendor`.
S4. Bonus goblin: "la mitad de comisión en el mercado y la activa 'Buen precio' (decisión C3), si aplica en la v0.1."
    Aceptación: con el aura "Buen precio" (id en configuración), comprar cuesta un 10 % menos y vender paga un 10 % más; la comisión del mercado queda para la v0.3. Comprobación: `tf_tests s11_vendor_good_price`.
S5. Comercio: "ventana de intercambio con doble confirmación y transacción atómica, que se cancela si alguien se mueve lejos o cambia algo. Objetos vía IInventory, con un falso en tests. Prohíbe intercambiar objetos ligados."
    Aceptación: casos 9-15, 17 y 18 de la spec; los dos personajes se guardan en una sola transacción junto a `trade_log`. Comprobación: `tf_tests s11_trade`.
S6. Correo: "Implementa el correo básico (enviar dinero y objetos con retraso según la spec) solo si está en la v0.1 de la spec." En la v0.1 solo hay correo del sistema (R26), sin franqueo ni retraso.
    Aceptación: `IMail::send_system_mail` deja una carta en el buzón; listar, recoger moneda una sola vez (R31), recoger adjuntos (R30, rechazado si no cabe) y borrar. Comprobación: `tf_tests s11_mail`.
S7. Opcodes en `shared/protocol/opcodes/11-economy.json` (0x0B00-0x0BFF).
    Aceptación: `gen.py --check` en verde; cada opcode con test aceptado y rechazado.
S8. Observabilidad: eventos `money.changed`, `vendor.buy`, `vendor.sell`, `trade.completed`, `trade.cancelled`, `trade.commit_failed`, `mail.sent`; métricas `money_created_total.<reason>`, `money_destroyed_total.<reason>`, `money_transferred_total.trade`, `trades_total.<result>`.
    Aceptación: se emiten en los caminos correspondientes (revisión de código; los contadores se ven en `world.tick_summary`).

## Tasks
- T1 | S7 | principal: opcodes y migración `11_001_economy.sql` | hecho | commit: abcbb28
- T2 | S1-S2 | principal: `Money` (IMoney), componente, CharacterPart y tests | hecho | commit: e654f5b
- T3 | S3-S4 | principal: catálogo de vendedores en datos, compra, venta, recompra, reparación y tests | hecho | commit: e654f5b
- T4 | S5 | principal: comercio entre jugadores y tests | hecho | commit: e654f5b
- T5 | S6 | principal: correo del sistema (`IMail`) y tests | hecho | commit: e654f5b
- T6 | S1-S8 | principal: spec actualizada, estado "implementado (v0.1)" | hecho | commit: el de docs de esta rama

## Cambios fuera de mi sistema
- `contracts/s11_money.hpp`: añadido `MoneyReason::vendor_buyback` al final del enum (sin métodos nuevos: la reserva de moneda del comercio es interna).
- Nuevo contrato `contracts/s11_mail.hpp` (`IMail`, correo del sistema: lo usarán 12 y 18).
- Nuevo contrato `contracts/s11_trade.hpp` (`ITrade`: `is_trading`, `locked_count`, `cancel_trade`), para que 10 no deje mover ni destruir objetos bloqueados por el comercio.
- Sin cambios en `s09_items.hpp` ni `s10_inventory.hpp`: la reparación usa `IItems::repair_cost`/`repair` del 09 (que cobra con `IMoney`), y lo ligado se mira con `ItemInfo::bonding` (al recoger, misión) y con `IItems::instances` (instancias ya ligadas).
- Pendiente para el 10: consultar `ITrade::locked_count` antes de mover, destruir o vender objetos bloqueados por una ventana de comercio (R17). Mientras tanto, si un objeto ofrecido sale de las bolsas, la ventana se cancela (`ItemRemoved`).
- Pendiente para el 08: crear las criaturas 9001 (suministros), 9002 (armero, con `repair`) y 9003 (útiles) de `server/data/s11_economy/vendors.json` con la marca `vendor`, o cambiar esas entradas por las suyas.
- Pendiente para el 06: dar id al aura "Buen precio" y ponerlo en `Economy.GoodPriceSpellId`.
- `contracts/s08_creatures.hpp`: añadido `NpcFlag::mailbox = 1 << 12` al final del enum (la spec 11 lo lista en `npc_flags`).

## Peticiones al cliente
- Los mensajes de vendedor, comercio y correo usan `item_entry` + `count` en vez de `container`/`slot`/`item_guid`: el contrato de inventario (10) trabaja por plantilla y cantidad. Si el 10 expone instancias, se puede migrar.
- `SMSG_MONEY_UPDATE` lleva `money`, `delta` (valor absoluto), `delta_negative` (1 = cargo) y `reason` (enum `MoneyReasonCode`): el protocolo no tiene i64. La interfaz muestra "3 d 45 r 12 c" (1 d = 100 r, 1 r = 100 c).
- `SMSG_VENDOR_RESULT` sustituye a SMSG_BUY_RESULT/SELL_RESULT (un solo mensaje con `action`). `SMSG_BUYBACK_LIST` se envía al abrir el vendedor y tras vender o recomprar.
- `CMSG_BUY_ITEM.expected_total` es el precio total que muestra la interfaz (0 = no comprobar). `count` es el número de objetos y debe ser múltiplo de `batch`.
- Comercio: el botón de aceptar se bloquea `accept_unlock_in_ms` tras cada `SMSG_TRADE_UPDATE`, y `CMSG_ACCEPT_TRADE` debe llevar la `revision` que se está mostrando. Para rechazar una propuesta, `CMSG_CANCEL_TRADE` con su `trade_id`.
- Correo: el buzón es un PNJ con la marca `mailbox` (08): la criatura 131, junto a cada buzón dibujado de capitales, pueblos y poblados iniciales; `SMSG_MAIL_LIST` envía las cartas y, aparte, la lista de adjuntos (`attachment_id`).

## Log
L1. Petición original, palabra por palabra: ver el mensaje del coordinador del 2026-12-08 ("Eres un agente que implementa UN sistema del servidor del MMO "Tierras Fantasma"… === TU SISTEMA: 11 · Moneda, vendedores y comercio (docs/sistemas/11-moneda-vendedores-y-comercio.md), carpeta s11_economy === Implementa IMoney (contracts/s11_money.hpp). Moneda: dobla, real y cornado; 1 dobla = 100 reales = 10.000 cornados. Internamente, cornados en u64 con tope. Publica MoneyChanged. **Vendedores:** listas en datos (server/data/s11_economy/) por entry de criatura (npc_flags vendor, sistema 08); comprar, vender y recomprar (los últimos 12 vendidos); reparar (npc_flag repair; el coste sale de la durabilidad de IItems); alcance de 4 casillas con el PNJ; bonus goblin: la mitad de comisión en el mercado y la activa "Buen precio" (decisión C3), si aplica en la v0.1. **Comercio entre jugadores:** ventana de intercambio con doble confirmación y transacción atómica, que se cancela si alguien se mueve lejos o cambia algo. Objetos vía IInventory, con un falso en tests. Prohíbe intercambiar objetos ligados. **Correo y mercado:** según la spec, v0.1 o posterior. Implementa el correo básico (enviar dinero y objetos con retraso según la spec) solo si está en la v0.1 de la spec. **Opcodes** en shared/protocol/opcodes/11-economy.json (0x0B00-0x0BFF; el 11 en hexadecimal es 0x0B): CMSG_LIST_INVENTORY, SMSG_LIST_INVENTORY, CMSG_BUY_ITEM, CMSG_SELL_ITEM, CMSG_BUYBACK_ITEM, CMSG_REPAIR_ITEM, SMSG_BUY_RESULT/SELL_RESULT, SMSG_MONEY_UPDATE y CMSG/SMSG_TRADE_* (iniciar, aceptar, poner objeto o dinero, confirmar, cancelar, estado). **Persistencia:** dinero y recompra (si debe persistir), en un CharacterPart.").
L2. Decisión C3 (`docs/sistemas/decisiones-pendientes.md`): la pasiva goblin pasa a ser "mitad de comisión en el mercado" (v0.3, fuera de alcance) y desaparece el +5 % al vender. La activa "Buen precio" es un aura del sistema 06; aquí solo se mira `ISpells::has_aura` con el id de `Economy.GoodPriceSpellId` (0 = desactivada hasta que el 06 le dé id). Spec actualizada (R10, caso 5).
L3. Comercio atómico: el contrato de inventario no permite escribir "en hipótesis", así que el orden es: validar todo → aplicar en memoria con compensación (si un paso falla, se deshacen los anteriores y la ventana se cancela) → guardar los dos personajes (todas las CharacterPart de ambos) y `trade_log` en **una sola transacción**. Si el servidor cae antes de esa transacción, en disco no cambió nada; si cae después, está entero. Nunca un objeto en los dos lados. Si la transacción falla, se registra `trade.commit_failed` y se reintenta el guardado normal de cada uno. Spec actualizada (R21-R23).
L4. Recompra en memoria: misma plantilla y cantidad (el contrato de inventario no tiene guid de instancia), al precio cobrado. Se destruye al salir del mundo (R12), así que no tiene tabla.
L5. `trade_id` único con un contador en memoria que arranca en `MAX(trade_id)` de `trade_log` (no hay `guid_allocator` en el núcleo todavía).
L6. Reanudado tras un corte por límite de uso: la rama se avanzó (fast-forward) a la punta de feature/esqueleto-del-servidor (con 01, 02, 03, 05, 09, 10, 18, 21, 22 y 24) y se renombró a feature/sistema-11-economia. La reparación usa la de 09 (`IItems::repair`, que cobra con `IMoney`) en vez de añadir métodos al contrato.
L7. Prueba: `tools/server.ps1 test` en verde, 374 tests (29 de `s11_`).
