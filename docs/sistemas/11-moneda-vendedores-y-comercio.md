# Moneda, vendedores y comercio

> **Estado:** implementado (v0.1). · **Versión del juego:** v0.1 (moneda, vendedores con recompra y reparación, comercio entre jugadores, correo del sistema) · v0.2 (correo entre jugadores) · v0.3 (mercado: la Lonja) · **Depende de:** objetos (`09-objetos.md`), inventario (`10-inventario-y-equipo.md`), botín (`12-botin.md`), profesiones (`13-profesiones-y-fabricacion.md`), personajes, chat (filtro de textos), batallas por Brechas.

## Qué es
Cómo se gana, se guarda y se gasta el dinero en Tierras Fantasma, y cómo pasan los objetos de unas manos a otras. El jugador vende chatarra y compra suministros a los mercaderes de las ciudades, repara su equipo con el armero, cambia objetos y monedas con otro jugador en una ventana con doble confirmación, recibe el botín de las Brechas por correo y, desde v0.3, compra y vende en la Lonja de su facción. Nunca hay dinero real (AGENTS.md, decisión 13).

## Cómo lo hace WoW (y sus emuladores)
- **Moneda:** oro, plata y cobre (100 cobre = 1 plata, 100 plata = 1 oro), guardados como un único entero en cobre (`characters.money`). En el clásico, el máximo era 214.748 de oro por ser un entero de 32 bits.
- **Vendedores:** `world.npc_vendor` lista qué vende cada PNJ (con existencias limitadas y tiempo de reposición). Precios en `item_template.BuyPrice` y `SellPrice`. Al vender, el objeto va a una de las **12 casillas de recompra** y se puede recuperar pagando lo mismo hasta desconectar. Los armeros, herreros y vendedores de suministros de herrería reparan.
- **Comercio:** ventana con **6 casillas que se entregan** y una séptima, **"no se comerciará"**, donde el otro puede aplicar un encantamiento sin quedarse el objeto; más una cantidad de dinero. Mensajes `CMSG_INITIATE_TRADE`, `CMSG_BEGIN_TRADE`, `CMSG_SET_TRADE_ITEM`, `CMSG_CLEAR_TRADE_ITEM`, `CMSG_SET_TRADE_GOLD`, `CMSG_ACCEPT_TRADE`, `CMSG_UNACCEPT_TRADE`, `CMSG_CANCEL_TRADE`; el servidor informa con `SMSG_TRADE_STATUS` y `SMSG_TRADE_STATUS_EXTENDED` (7 casillas; desde 2.4 incluye un `trade_id` que debe coincidir con el de la ventana abierta). **Si uno cambia algo, se anulan las dos aceptaciones.** Los objetos ligados no se pueden ofrecer (salvo en la casilla "no se comerciará"). Al completarse, los emuladores guardan el inventario y el dinero de los dos jugadores en **una misma transacción** de base de datos.
- **Correo:** tablas `mail` (`id`, `messageType`, `sender`, `receiver`, `subject`, `body`, `has_items`, `expire_time`, `deliver_time`, `money`, `cod` contra reembolso, `checked`) y `mail_items` (qué instancias van adjuntas). El correo con objetos entre cuentas distintas tarda una hora; a los 30 días vuelve al remitente. El franqueo cuesta unas monedas de cobre.
- **Casa de subastas:** tabla `auctionhouse` (`id`, `houseid`, `itemguid`, `itemowner`, `buyoutprice`, `time`, `buyguid`, `lastbid`, `startbid`, `deposit`). Duraciones de 12, 24 y 48 horas; **depósito** del 15, 30 o 60 % del precio de venta a PNJ (mínimo 1 plata), que se pierde si no se vende; **comisión del 5 %** sobre la venta; las pujas quedan retenidas y se devuelven por correo si te superan; el objeto comprado y el dinero de la venta llegan por correo (este último, con una hora de retraso desde el parche 2.2).

## Decisiones para Tierras Fantasma

### Distancias
El movimiento es libre: toda distancia de esta spec (al vendedor, al buzón, entre los dos que comercian) es la distancia euclídea entre las posiciones que tiene el servidor, medida en casillas de 32 × 32 como unidad ("6 casillas" = 192 px). Nunca se usa la posición que diga el cliente.

### Moneda: dobla, real y cornado
Tres monedas reales de Castilla en torno a 1350:

| Moneda | Metal | Equivale a | Historia |
|---|---|---|---|
| **Dobla** | Oro | 100 reales | La dobla castellana de oro, acuñada por Alfonso XI |
| **Real** | Plata | 100 cornados | El real de plata, que Pedro I empezó a acuñar hacia 1351 (justo cuando nacen el Sello y el Velo) |
| **Cornado** | Cobre (vellón) | — | La moneda menuda de Castilla desde Sancho IV |

- Se guarda como **un entero de 64 bits en cornados** (`characters.money`). Máximo: 999.999 doblas, 99 reales y 99 cornados (9.999.999.999 cornados).
- La interfaz lo muestra con la moneda dibujada detrás de cada número, nunca con letras: castillo en la dobla, corona en el real y cruz en el cornado, para distinguirlas también sin el color. Son caracteres de una fuente a color (`client/assets/font/Coins.ttf`, `tools/art/gen_font_coins.py`), así que van dentro de cualquier texto; el texto que las lleva se colorea con `UiKit.color_text`, no con `modulate`. Las dos facciones usan la misma moneda (las Siete Ciudades de los goblins la aceptan toda).

### Vendedores
- Como WoW: lista por PNJ con existencias opcionales, compra, venta, **12 casillas de recompra** y reparación en armeros y herreros.
- **Bonus goblin** (decisión C3 de `decisiones-pendientes.md`): la pasiva es pagar **la mitad de la comisión en la Lonja** (v0.3; un +5 % al vender crearía moneda de la nada). La activa **"Buen precio"** (aura del sistema 06, 10 minutos, enfriamiento de 1 hora) da precios un 10 % mejores con los vendedores: comprar cuesta un 10 % menos (descuento redondeado hacia abajo) y vender paga un 10 % más (redondeado hacia abajo). El servidor mira el aura con `ISpells::has_aura` y el id de `Economy.GoodPriceSpellId`. El precio lo calcula siempre el servidor.
- Precio de compra igual al de la plantilla salvo que la lista del vendedor lo cambie.

### Comercio entre jugadores
- Ventana como la de WoW: 6 casillas que se entregan, la séptima "no se comerciará" (v0.3, para servicios de encantamiento y engarce), y moneda.
- **Revisión de la oferta:** cada cambio en cualquier lado sube un número de revisión y anula las dos aceptaciones; aceptar exige enviar la revisión que el jugador está viendo. Así nadie acepta algo distinto de lo que vio.
- **Bloqueo anti-cambiazo:** tras cualquier cambio, el botón de aceptar queda bloqueado 2 segundos en los dos lados (lo comprueba el servidor).
- **Ejecución transaccional:** ver Reglas de autoridad.
- Solo entre personajes de la **misma facción**, a 6 casillas o menos, vivos y fuera de combate.

### Correo
- **v0.1, solo correo del sistema:** botín de las Brechas, objetos que no cupieron al ganar una tirada, devoluciones de la Lonja. Hace falta desde el principio.
- **v0.2, correo entre jugadores:** en los buzones de ciudades y aldeas, a personajes de la misma facción. Hasta 6 objetos adjuntos y moneda. Franqueo: 30 cornados por carta y 30 por objeto adjunto. Con objetos o moneda entre cuentas distintas tarda **1 hora**; entre personajes de la misma cuenta, al momento. Caduca a los 30 días y vuelve al remitente; una carta devuelta que vuelve a caducar se borra con sus objetos (sumidero).
- Sin contra reembolso al principio (ver preguntas abiertas).

### Mercado (v0.3): la Lonja
- La **Lonja** (como la Llotja de Mar de Barcelona, que empezó a levantarse en 1352): una por facción, con mostradores en las capitales, todos con el mismo catálogo.
- Reglas de WoW: 12, 24 o 48 horas; depósito del 15, 30 o 60 % del precio de venta a PNJ (mínimo 1 real), que se pierde si no se vende; **comisión del 5 %**; pujas retenidas; compra inmediata opcional; todo se entrega por correo; el dinero de una venta llega con 1 hora de retraso.
- La Lonja corre en un **servicio propio** (un hilo) con una sola cola de peticiones, porque pujan jugadores de mapas distintos.

### Control de la economía
- Toda moneda que entra o sale del juego queda en `money_ledger` con su motivo; todo objeto, en `item_ledger` (`09-objetos.md`).

| Fuentes de moneda | Sumideros de moneda | Transferencias (no crean ni destruyen) |
|---|---|---|
| Moneda de criaturas (`LOOT_MONEY`) | Compras a PNJ (`VENDOR_BUY`) | Comercio (`TRADE`) |
| Venta a PNJ (`VENDOR_SELL`) | Recompra (`VENDOR_BUYBACK`) | Correo con moneda (`MAIL_MONEY`) |
| Recompensas de batalla (`BATTLE_REWARD`) | Reparaciones (`REPAIR`) | Pujas retenidas y devueltas (`AUCTION_ESCROW`, `AUCTION_REFUND`) |
| Misiones (`QUEST_REWARD`, más adelante) | Formación de profesiones y recetas (`TRAINING`) | Venta en la Lonja (`AUCTION_SALE`) |
| Comandos de GM (`GM`) | Ranuras del banco (`BANK_SLOT`) | |
| | Franqueo (`POSTAGE`) | |
| | Depósito perdido y comisión de la Lonja (`AUCTION_DEPOSIT`, `AUCTION_CUT`) | |

- **Reconciliación horaria:** masa monetaria = Σ `characters.money` + Σ moneda en cartas + Σ pujas retenidas. Debe ser igual a la de la hora anterior + fuentes − sumideros del registro. Si no cuadra, alerta.
- **Palancas en datos** (sin recompilar): moneda que sueltan las criaturas, precios de venta, coste de reparación, comisión, franqueo, coste de formación.

### Precios del 1 al 60
- Vender devuelve siempre la cuarta parte del precio de compra. Ningún objeto se compra o se fabrica por menos de lo que se vende: lo comprueba `tools/content/check.py`.
- Cada zona de nivel tiene dos mercaderes: equipo común del tramo (y reparación) y provisiones (`server/data/s11_economy/vendors/`).
- Entrenar cuesta como mucho el 40 % de lo que se gana cazando en ese tramo de diez niveles.

## Requisitos

**Moneda**
R1. La moneda de cada personaje es un entero en cornados entre 0 y 9.999.999.999, con CHECK en la base de datos.
R2. Toda variación de moneda de un personaje se escribe en una transacción con una fila en `money_ledger` (personaje, delta, saldo resultante, motivo, `correlation_id`).
R3. Ningún cobro deja la moneda por debajo de 0: los cargos se escriben como `money = money - X WHERE guid = ? AND money >= X` y se comprueba que se actualizó una fila.
R4. Ningún ingreso supera el máximo: si lo superaría, la operación se rechaza entera (`MONEY_CAP`) y nada cambia.
R5. El cliente nunca envía precios que el servidor use; si envía el precio que espera y no coincide con el del servidor, se rechaza con `PRICE_CHANGED`.

**Vendedores**
R6. La lista de un vendedor solo se envía si el jugador está a 4 casillas o menos de un PNJ con la marca de vendedor, de su facción o neutral, y vivo.
R7. Comprar exige: el objeto está en la lista del vendedor, hay existencias (si son limitadas), cantidad múltiplo del lote, moneda suficiente, sitio en el inventario, `max_count` respetado y versión del objeto publicada.
R8. Comprar cobra la moneda, crea la instancia (motivo `VENDOR_BUY`) y descuenta las existencias en una sola transacción; solo después se avisa al cliente.
R9. Vender exige: objeto del jugador, no bloqueado, `sell_price` > 0, no de misión, y cantidad ≤ pila.
R10. Vender paga `sell_price × cantidad` (+10 % redondeado hacia abajo con el aura "Buen precio"), mueve el objeto a la casilla de recompra más reciente y, si están las 12 llenas, destruye la más antigua con motivo `VENDOR_SELL`; todo en una transacción.
R11. Recomprar cobra exactamente lo que se pagó por esa venta y devuelve el mismo objeto (mismo guid) al inventario, si hay sitio.
R12. Al desconectar, los objetos en recompra se destruyen con motivo `VENDOR_SELL` en una transacción.
R13. Las existencias limitadas se reponen según `restock_seconds` y son las mismas para todos los jugadores del reino.
R14. Reparar (uno o todo) solo es posible en un vendedor con la marca de reparar, cobra el coste exacto de `09-objetos.md` y falla entero si falta moneda.

**Comercio**
R15. Solo se puede proponer un comercio a un personaje de la misma facción, a 6 casillas o menos, en el mismo mapa, vivo, fuera de combate, que no esté ya comerciando ni tenga al proponente ignorado.
R16. Cada ventana de comercio tiene un `trade_id` único (reservado en `guid_allocator`), y todos los mensajes de la ventana deben llevarlo.
R17. Solo se pueden ofrecer objetos del propio inventario (no del banco ni del equipo puesto), no ligados, no de misión y no bloqueados; al ofrecerlos quedan bloqueados hasta que la ventana se cierre.
R18. La moneda ofrecida no puede superar la que tiene el personaje en ese momento; queda reservada mientras la ventana esté abierta.
R19. Cualquier cambio en la oferta de un lado (poner o quitar objeto, cambiar moneda) sube la revisión, anula las dos aceptaciones y bloquea aceptar durante 2 segundos en los dos lados.
R20. Aceptar exige enviar `trade_id` y la revisión actual; una aceptación con revisión vieja se ignora.
R21. Cuando los dos han aceptado la misma revisión, el servidor vuelve a validar todo (presencia, distancia, objetos en su sitio y con su `version`, moneda, sitio en ambos inventarios, `max_count`, máximo de moneda) y ejecuta el intercambio en **una sola transacción** que incluye las escrituras pendientes de las colas de los dos personajes.
R22. Si cualquier comprobación de la transacción falla (filas afectadas distintas de las esperadas), se deshace entera, la ventana se cancela con motivo, y ningún objeto ni moneda cambia de manos.
R23. Solo después de confirmar la transacción se aplican los cambios en memoria, se desbloquean los objetos y se avisa a los dos clientes.
    *Implementación v0.1:* el contrato de inventario no permite escribir "en hipótesis", así que el orden es: validar todo → mover objetos y moneda en memoria con pasos de deshacer (si uno falla, se deshacen los anteriores y la ventana se cancela con `COMMIT_FAILED`) → escribir los dos personajes (todas sus `CharacterPart`) y `trade_log` en **una sola transacción**. Las instancias de objeto las escribe el sistema 09 en sus propios trabajos, que van antes en la misma cola de la base de datos. Si la transacción falla, se registra `trade.commit_failed` y se pide el guardado normal de los dos.
R24. La ventana se cancela si cualquiera de los dos se aleja más de 6 casillas, muere, entra en combate, se desconecta, abre un vendedor, banco, buzón o la Lonja, envía `CMSG_CANCEL_TRADE` o pasan 5 minutos sin cambios.
R25. Cada comercio completado deja una fila en `trade_log` con el contenido de ambos lados.

**Correo**
R26. El correo del sistema (botín de Brechas, tiradas sin sitio, Lonja) existe desde v0.1 y no cobra franqueo.
R27. Enviar correo (v0.2) exige estar a 3 casillas o menos de un buzón, un destinatario existente de la misma facción, como mucho 6 adjuntos no ligados ni de misión, asunto de 1 a 64 caracteres y cuerpo de hasta 500, filtrados como el chat.
R28. Enviar cobra el franqueo y la moneda adjunta, mueve los adjuntos a la carta (`location` = 2, dueño = destinatario) y crea la carta, todo en una transacción.
R29. Una carta con objetos o moneda entre cuentas distintas se entrega 1 hora después; entre personajes de la misma cuenta, al momento.
R30. Recoger un adjunto lo mueve al inventario en una transacción que borra su fila de `mail_items`; si no hay sitio, se rechaza y el adjunto sigue en la carta.
R31. Recoger la moneda de una carta la pasa al personaje con `UPDATE mail SET money = 0 WHERE id = ? AND money = X` en la misma transacción que el ingreso; si no se actualiza una fila, no se ingresa nada.
R32. A los 30 días, una carta con adjuntos o moneda vuelve al remitente (otros 30 días); una carta devuelta que caduca se borra con sus adjuntos (motivo `MAIL_EXPIRED`).
R33. Un personaje de nivel menor que 5 no puede adjuntar moneda; nadie puede enviar más de 10 cartas por minuto.

**Lonja (v0.3)**
R34. Poner un objeto en la Lonja exige estar junto a un mostrador de la Lonja, un objeto no ligado, una duración de 12, 24 o 48 horas, puja inicial ≥ 1 cornado, compra inmediata 0 o ≥ puja inicial, y pagar el depósito (15, 30 o 60 % de `sell_price × cantidad`, mínimo 1 real).
R35. Al ponerlo, el objeto pasa a `location` = 3 y se crea la subasta en la misma transacción que el cobro del depósito.
R36. Pujar exige superar la puja actual al menos en un 5 % (o igualar la inicial si no hay ninguna) y no ser el vendedor; la puja se retiene y la anterior se devuelve por correo del sistema en la misma transacción.
R37. La compra inmediata cierra la subasta: el objeto va al comprador por correo, el vendedor recibe precio − 5 % + depósito por correo 1 hora después, y la comisión se registra como sumidero.
R38. Al vencer sin pujas, el objeto vuelve al vendedor por correo y el depósito se pierde; con pujas, se vende al mejor postor como en R37.
R39. Cancelar una subasta pierde el depósito y, si tenía puja, cobra además la comisión sobre ella y devuelve la puja al pujador.
R40. Todas las operaciones de la Lonja se procesan en orden en una sola cola; cada una es una transacción con control optimista (`WHERE state = 'active' AND last_bid = ?`) y es idempotente si se repite.
R41. El cierre de subastas vencidas lo hace un trabajo cada minuto, una transacción por subasta, y no procesa dos veces la misma subasta.

**Economía**
R42. Cada hora, un trabajo de reconciliación compara la masa monetaria con la de la hora anterior más fuentes menos sumideros, y emite una alerta si la diferencia no es 0.
R43. El servidor publica métricas de fuentes y sumideros por motivo y la masa monetaria total (ver Observabilidad).

## Datos

### `world`
- **`npc_vendor`**: `vendor_entry` (PNJ), `item_entry`, `slot_order`, `max_count` (0 = infinito), `restock_seconds`, `buy_price_override` (NULL = el de la plantilla), `batch_size`. PK (`vendor_entry`, `item_entry`).
- **`creature_template.npc_flags`** (de la spec de criaturas): `VENDOR`, `REPAIR`, `BANKER`, `MAILBOX`, `AUCTIONEER`, `TRAINER`.
- **`economy_config`**: `key`, `value` (franqueo por carta y por adjunto, comisión de la Lonja, porcentajes de depósito, retraso del correo, días de caducidad, bonus goblin). Leída al arrancar y recargable con un comando de GM.

### `characters`
- **`characters.money`** BIGINT NOT NULL CHECK (money BETWEEN 0 AND 9999999999).
- **`money_ledger`**: `id`, `at`, `character_guid`, `delta` (con signo), `balance_after`, `reason`, `correlation_id`. Solo se añaden filas.
- **`vendor_stock`**: `vendor_entry`, `item_entry`, `current_count`, `next_restock_at` (para que las existencias limitadas sobrevivan a un reinicio).
- **`buyback`**: en `character_inventory`, casillas 72-83, más `buyback_price` en `character_buyback(character_guid, slot, price, sold_at)`.
- **`trade_log`**: `trade_id`, `at`, `a_guid`, `b_guid`, `a_money`, `b_money`, `a_items` y `b_items` (lista de guid, entry y cantidad), `result`.
- **`mail`**: `id` (de `guid_allocator`), `type` (`PLAYER`, `SYSTEM`, `AUCTION`, `BATTLE`), `sender_guid` (0 = sistema), `sender_account_hash` (para la regla de misma cuenta, nunca el id de cuenta en claro en los logs), `receiver_guid`, `subject`, `body`, `money`, `has_items`, `deliver_at`, `expire_at`, `returned` (bool), `read` (bool), `correlation_id` (por ejemplo, batalla y personaje).
- **`mail_items`**: `mail_id`, `item_guid` UNIQUE.
- **`auction`** (v0.3): `id`, `faction`, `item_guid` UNIQUE, `seller_guid`, `start_bid`, `buyout`, `last_bid`, `bidder_guid`, `deposit`, `ends_at`, `state` (`active`, `sold`, `expired`, `cancelled`), `version`.

## Mensajes cliente-servidor
Los mensajes reales están en `shared/protocol/opcodes/11-economy.json` (0x0B00-0x0BFF). Cambios de la v0.1 respecto a la tabla: los objetos se identifican por `item_entry` + `count` (el contrato de inventario trabaja por plantilla), `SMSG_MONEY_UPDATE` lleva el delta en valor absoluto más `delta_negative` (el protocolo no tiene i64), hay un `SMSG_BUYBACK_LIST`, `CMSG_BUY_ITEM` lleva `expected_total` (0 = no comprobar) y la recompra no persiste: misma plantilla y cantidad, no el mismo guid. El buzón es un PNJ con la marca `mailbox` de `npc_flags`.

**Los buzones del mundo:** la criatura 131 (`Buzón`), neutral, así que vale para los dos bandos. Está encima de cada objeto buzón (313) de las capitales, los pueblos y los poblados iniciales, en la marca `mailbox` de su planta. No se mueve, no se puede atacar y no da nada. El cliente no la dibuja (el dibujo es el objeto): enseña su nombre y, con clic derecho a 3 casillas o menos, abre el correo. Más lejos avisa con `MAIL_TOO_FAR`. Las aldeas y los campamentos no tienen buzón. El aviso «Cartas nuevas» sale bajo el minimapa con `SMSG_NEW_MAIL` y se quita al abrir el buzón, que da por leídas todas las cartas.

| Opcode | Dirección | Estado de sesión | Contenido | Validación del servidor |
|---|---|---|---|---|
| `CMSG_LIST_INVENTORY` | cliente → servidor | `in_world` | `vendor_guid` | R6 |
| `SMSG_LIST_INVENTORY` | servidor → cliente | — | `vendor_guid`, lista (entry, precio final para este jugador, existencias, lote) | — |
| `CMSG_BUY_ITEM` | cliente → servidor | `in_world` | `request_id`, `vendor_guid`, `item_entry`, `count`, `expected_price`, `dst_container`, `dst_slot` (opcional) | R5-R8 |
| `CMSG_SELL_ITEM` | cliente → servidor | `in_world` | `request_id`, `vendor_guid`, `container`, `slot`, `item_guid`, `count` | R6, R9-R10 |
| `CMSG_BUYBACK_ITEM` | cliente → servidor | `in_world` | `request_id`, `vendor_guid`, `buyback_slot` | R6, R11 |
| `CMSG_REPAIR_ITEM` | cliente → servidor | `in_world` | `request_id`, `vendor_guid`, `item_guid` (0 = todo) | R14 |
| `SMSG_VENDOR_RESULT` | servidor → cliente | — | `request_id`, resultado, error (`NOT_ENOUGH_MONEY`, `OUT_OF_STOCK`, `INV_FULL`, `PRICE_CHANGED`, `MONEY_CAP`, `CANT_SELL`…) | — |
| `SMSG_MONEY_UPDATE` | servidor → cliente | — | `money`, `delta`, `reason` | Solo tras confirmar, y al entrar en el mundo con `delta` 0 |
| `CMSG_INITIATE_TRADE` | cliente → servidor | `in_world` | `target_guid` | R15; máximo 1 propuesta cada 3 segundos |
| `CMSG_BEGIN_TRADE` | cliente → servidor | `in_world` | `trade_id` | Es el destinatario de esa propuesta y sigue cumpliendo R15 |
| `CMSG_SET_TRADE_ITEM` | cliente → servidor | `in_world` | `trade_id`, `trade_slot` (0-6), `container`, `slot`, `item_guid` | R16-R17; la casilla 6 solo en v0.3 |
| `CMSG_CLEAR_TRADE_ITEM` | cliente → servidor | `in_world` | `trade_id`, `trade_slot` | Ventana abierta; desbloquea el objeto; R19 |
| `CMSG_SET_TRADE_MONEY` | cliente → servidor | `in_world` | `trade_id`, `amount` | R18-R19 |
| `CMSG_ACCEPT_TRADE` | cliente → servidor | `in_world` | `trade_id`, `revision` | R19-R20; dispara R21-R23 si los dos aceptaron |
| `CMSG_UNACCEPT_TRADE` | cliente → servidor | `in_world` | `trade_id` | Ventana abierta |
| `CMSG_CANCEL_TRADE` | cliente → servidor | `in_world` | `trade_id` | Ventana abierta; desbloquea todo |
| `SMSG_TRADE_STATUS` | servidor → cliente | — | `trade_id`, estado (`PROPOSED`, `OPEN`, `ACCEPTED_BY_OTHER`, `COMPLETE`, `CANCELLED`), motivo | — |
| `SMSG_TRADE_UPDATE` | servidor → cliente | — | `trade_id`, `revision`, las dos ofertas (objetos con datos de instancia, moneda), quién aceptó, `accept_unlock_at` | — |
| `CMSG_GET_MAIL_LIST` | cliente → servidor | `in_world` | `mailbox_guid` | Buzón a ≤ 3 casillas (el correo del sistema se lee también desde cualquier buzón) |
| `SMSG_MAIL_LIST` | servidor → cliente | — | Hasta 50 cartas entregadas (id, remitente, asunto, moneda, adjuntos, caducidad) | — |
| `CMSG_SEND_MAIL` | cliente → servidor | `in_world` | `request_id`, `mailbox_guid`, `receiver_name`, `subject`, `body`, `money`, lista de (`container`, `slot`, `item_guid`) | R27-R29, R33 |
| `CMSG_MAIL_TAKE_ITEM` | cliente → servidor | `in_world` | `request_id`, `mailbox_guid`, `mail_id`, `item_guid` | Carta del jugador y entregada; R30 |
| `CMSG_MAIL_TAKE_MONEY` | cliente → servidor | `in_world` | `request_id`, `mailbox_guid`, `mail_id` | R31, R4 |
| `CMSG_MAIL_RETURN_TO_SENDER` | cliente → servidor | `in_world` | `mail_id` | Carta de otro jugador, no devuelta ya |
| `CMSG_MAIL_DELETE` | cliente → servidor | `in_world` | `mail_id` | Sin adjuntos ni moneda |
| `SMSG_MAIL_RESULT` | servidor → cliente | — | `request_id`, acción, error | — |
| `SMSG_NEW_MAIL` | servidor → cliente | — | número de cartas sin leer | Al entregarse una carta |
| `CMSG_AUCTION_HELLO` | cliente → servidor | `in_world` | `auctioneer_guid` | PNJ de la Lonja a ≤ 4 casillas, de su facción |
| `CMSG_AUCTION_LIST_ITEMS` | cliente → servidor | `in_world` | filtros (nombre, clase, subclase, calidad, nivel), página | Máximo 1 búsqueda por segundo; 50 resultados por página |
| `CMSG_AUCTION_SELL_ITEM` | cliente → servidor | `in_world` | `request_id`, `container`, `slot`, `item_guid`, `start_bid`, `buyout`, `duration` | R34-R35 |
| `CMSG_AUCTION_PLACE_BID` | cliente → servidor | `in_world` | `request_id`, `auction_id`, `amount` | R36-R37, R40 |
| `CMSG_AUCTION_REMOVE_ITEM` | cliente → servidor | `in_world` | `request_id`, `auction_id` | Es el vendedor; R39 |
| `CMSG_AUCTION_LIST_OWNER` / `CMSG_AUCTION_LIST_BIDDER` | cliente → servidor | `in_world` | página | Mostrador abierto |
| `SMSG_AUCTION_LIST_RESULT` | servidor → cliente | — | página de subastas | — |
| `SMSG_AUCTION_COMMAND_RESULT` | servidor → cliente | — | `request_id`, acción, error (`BID_TOO_LOW`, `OWN_AUCTION`, `NOT_ENOUGH_MONEY`, `AUCTION_GONE`…) | — |

## Reglas de autoridad y anti-trampas
- **Precios y moneda solo en el servidor.** El cliente nunca dice cuánto cuesta algo ni cuánto tiene.
- **Comercio sin duplicar (el núcleo del vídeo 5):**
  1. Los objetos ofrecidos se **bloquean** en memoria al ponerlos en la ventana: no se pueden mover, vender, enviar ni destruir mientras tanto.
  2. La transacción final mueve cada objeto con control optimista: `UPDATE item_instance SET owner_guid = B, version = version + 1 WHERE guid = ? AND owner_guid = A AND version = ?`, y la moneda con la guarda de R3. Si alguna fila no se actualiza, se deshace todo.
  3. La transacción incluye primero las escrituras pendientes de las colas de los dos personajes, para que no quede ninguna operación anterior a medias "por detrás".
  4. La memoria y los clientes solo cambian tras confirmar en disco. Si el servidor cae durante la transacción, o se hizo entera o no se hizo: nunca un objeto en los dos lados ni en ninguno.
  5. Los dos personajes están en el mismo mapa (R15) y, por tanto, en el mismo hilo: no hay carreras en memoria.
- **Cambiazo en el último momento:** la revisión obligatoria en `CMSG_ACCEPT_TRADE` y el bloqueo de 2 segundos tras cada cambio.
- **Moneda negativa o desbordada:** CHECK en la base de datos, guardas en cada `UPDATE` y R4.
- **Operaciones entre hilos (correo y Lonja):** el hilo del mapa **reserva** en memoria la moneda o el objeto del jugador y envía la petición al servicio; el servicio hace la transacción y responde; el hilo del mapa confirma o libera la reserva. Lo reservado no se puede usar para otra cosa mientras tanto.
- **Recoger dos veces un adjunto o la moneda de una carta:** clave única de `item_guid` en `mail_items` y guarda `money = X` en el `UPDATE`.
- **Lonja:** una sola cola, control optimista sobre `last_bid` y `state`, cierres idempotentes; pujar sobre una subasta ya vendida devuelve `AUCTION_GONE` sin cobrar.
- **Bots y vendedores de moneda:** límite de cartas por minuto, nivel mínimo para adjuntar moneda, retraso de 1 hora entre cuentas, y alertas por patrones (muchas cartas con moneda de muchos remitentes a un solo destinatario).
- **Comprar de un vendedor y venderle más caro:** imposible por datos; la carga de plantillas comprueba que `sell_price` ≤ `buy_price` en todo objeto vendido por un PNJ (también con el bonus goblin).

## Observabilidad
- **Eventos anchos:** `money.changed` (character_guid, delta, balance_after, reason, correlation_id); `vendor.buy` y `vendor.sell` (vendor_entry, item_entry, count, price); `trade.completed` (trade_id, a_guid, b_guid, a_money, b_money, a_items, b_items, revision, duration_ms); `trade.cancelled` (trade_id, motivo); `trade.commit_failed` (trade_id, qué guarda falló); `mail.sent` (mail_id, type, attachments, money, deliver_at); `mail.expired`; `auction.created`, `auction.bid`, `auction.sold`, `auction.expired` (auction_id, item_entry, precio, comisión); `economy.reconciliation` (masa monetaria, fuentes, sumideros, diferencia).
- **Métricas:**
  - `money_created_total{reason}` y `money_destroyed_total{reason}` (fuentes y sumideros).
  - `money_supply` (masa monetaria), `money_supply_by_level_bucket` (mediana y percentil 99 por tramo de nivel).
  - `money_transferred_total{reason}` (comercio, correo, Lonja).
  - `trades_total{result}`, `trade_commit_failed_total{guard}`, `mail_sent_total{type}`, `auctions_active`, `auction_cut_total`.
  - Índice de precios: mediana de venta en la Lonja de una cesta fija (lingote de hierro, ruda, rollo de lino, poción menor) por día.
- **Alertas:** reconciliación con diferencia distinta de 0; un personaje que gana más del percentil 99,9 en una hora; `trade_commit_failed_total` por encima de lo normal (posible intento de duplicar); crecimiento de `money_created_total{reason="GM"}`.
- Sin datos personales: guids de personaje; la cuenta solo como hash cuando haga falta.

## Casos de prueba
1. Comprar con moneda justa: moneda 0, objeto en el inventario, una fila en `money_ledger` y otra en `item_ledger`.
2. Comprar con un cornado menos: `NOT_ENOUGH_MONEY` y nada cambia.
3. Comprar con el inventario lleno: `INV_FULL`, la moneda no se cobra.
4. Comprar con `expected_price` distinto del real: `PRICE_CHANGED`.
5. Vender con el aura "Buen precio" un objeto de 100 cornados: recibe 110 (decisión C3).
6. Vender 13 objetos: el primero desaparece de la recompra con motivo `VENDOR_SELL`; recomprar el último cuesta lo mismo que se cobró y devuelve el mismo guid.
7. Desconectar con objetos en recompra: al volver, la recompra está vacía y hay filas `DESTROY/VENDOR_SELL`.
8. Ingresar moneda por encima del máximo: `MONEY_CAP`, nada cambia.
9. Comercio normal: A da espada + 1 dobla, B da 20 lingotes; tras confirmar, cada uno tiene lo del otro, hay una fila en `trade_log` y la suma de moneda de los dos es la misma.
10. B cambia su oferta después de que A acepte: las dos aceptaciones se anulan y A tiene que aceptar la nueva revisión.
11. Aceptar con una revisión vieja: ignorado.
12. Aceptar menos de 2 segundos después de un cambio: rechazado.
13. A intenta vender al PNJ la espada que tiene en la ventana de comercio: `ITEM_LOCKED`.
14. Ofrecer un objeto ligado o de misión: rechazado.
15. Forzar un fallo a mitad de la transacción del comercio (inyectado en test): ningún objeto ni moneda cambia de manos y la ventana se cancela.
16. Matar el servidor justo tras confirmar la transacción y antes de avisar: al volver, los objetos están en el lado del receptor y en ningún otro.
17. A se aleja 7 casillas con la ventana abierta: se cancela y se desbloquea todo.
18. Comercio con un personaje de la otra facción: rechazado.
19. Correo del sistema con el botín de una Brecha: aparece en el buzón sin franqueo.
20. (v0.2) Enviar una carta con 2 objetos a otra cuenta: cobra 90 cornados, la carta llega 1 hora después; a un personaje de la misma cuenta, al momento.
21. Recoger dos veces la moneda de una carta enviando dos mensajes seguidos: se ingresa una sola vez.
22. Recoger un adjunto con el inventario lleno: rechazado, el adjunto sigue en la carta.
23. Carta caducada: vuelve al remitente; devuelta y caducada otra vez: se borra con motivo `MAIL_EXPIRED`.
24. (v0.3) Dos jugadores de mapas distintos pujan a la vez por la misma subasta: gana el primero en la cola, el segundo recibe `BID_TOO_LOW` si su puja ya no supera la nueva, y la puja superada se devuelve por correo.
25. (v0.3) Compra inmediata: el comprador recibe el objeto por correo; el vendedor recibe precio − 5 % + depósito 1 hora después; la comisión cuenta como sumidero.
26. (v0.3) Reiniciar el trabajo de cierre a mitad: ninguna subasta se paga dos veces.
27. Reconciliación tras un día de pruebas automáticas con miles de operaciones: diferencia 0.

## Preguntas abiertas
- **Nombres de la moneda:** propuesta castellana (dobla, real, cornado). Alternativas paneuropeas: florín, groat y penique, o "corona, sueldo y dinero". ¿Cuál prefiere la comunidad?
- **Bonus goblin en la Lonja y en la compra:** resuelta por la decisión C3 (ver Vendedores). Planteamiento original: idea.md dice "+5 % al vender en el mercado"; razas.md dice que la pasiva es "+5 % al vender" y que la habilidad **activa** "Buen precio" da mejores precios al comprar y vender con vendedores y en el mercado. Son dos cosas distintas y hay que decidir cuál vale. Además, en la Lonja un +5 % pagado por nadie crearía moneda; propuesta: que el goblin pague la mitad de la comisión.
- **Comercio entre facciones:** WoW lo prohíbe. ¿Una Lonja neutral en algún sitio (como las casas de subastas goblin de WoW) o nada?
- **Contra reembolso en el correo:** útil para vender a amigos sin estar conectados a la vez, pero añade casos raros. ¿v0.2, v0.3 o nunca?
- **Ventana de 2 horas para comerciar objetos ligados al recoger** entre quienes estaban en el grupo (WoW la añadió en 3.x): ¿la queremos?
- **Retraso de 1 hora entre cuentas:** frena a los bots, pero molesta a dos amigos que se pasan cosas. ¿Lo mantenemos?
- **Máximo de moneda:** ¿999.999 doblas o algo más bajo para que se note antes un exploit?

## Fuentes
- [AzerothCore wiki: mail](https://www.azerothcore.org/wiki/mail)
- [AzerothCore wiki: auctionhouse](https://www.azerothcore.org/wiki/auctionhouse)
- [AzerothCore wiki: item_template (BuyPrice, SellPrice)](https://www.azerothcore.org/wiki/item_template)
- [AzerothCore wiki: character_inventory (rangos de ranuras)](https://www.azerothcore.org/wiki/character_inventory)
- [Warcraft Wiki: Auction House](https://warcraft.wiki.gg/wiki/Auction_House)
- [Warcraft Wiki: Soulbound](https://warcraft.wiki.gg/wiki/Soulbound)
- [wow_messages: SMSG_TRADE_STATUS_EXTENDED](https://gtker.com/wow_messages/docs/smsg_trade_status_extended.html)
- [Roblox DevForum: Preventing duping methods in trading](https://devforum.roblox.com/t/preventing-duping-methods-in-trading/2688896)
- [PC Gamer: Diablo 4 suspende el comercio por un exploit de duplicación](https://www.pcgamer.com/diablo-4s-trading-system-is-suspended-indefinitely-while-blizzard-tries-to-stop-dupers-exploiting-it-to-clone-ill-gotten-fortunes)
- Estudio propio previo: [`docs/arquitectura/emuladores-wow.md`](../arquitectura/emuladores-wow.md)
