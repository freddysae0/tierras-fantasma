# Sistema 12 · Botín (v0.1 y reparto en grupo de la v0.2)
Botín de criaturas en solitario (spec `docs/sistemas/12-botin.md`), tablas de botín en datos con tirada sembrada, ventana de botín por opcodes y `ILoot::grant` para misiones (16) y Brechas (18). Fuera: reparto en grupo con sus cuatro modos y tiradas (v0.2), recolección de nodos (sistema 13), desuello y pesca (v0.2), la transacción de recompensas de batalla (la hace 18 llamando a `roll`/`grant`).
Rama: worktree del agente a partir de `feature/esqueleto-del-servidor` · Runner de tests: `powershell -ExecutionPolicy Bypass -File tools/server.ps1 test` (solo botín: `server/build/bin/tf_tests.exe loot`).

## Specs
S1. "Tablas de botín en datos (server/data/s12_loot/): por loot_id de criatura, con referencias, grupos de "uno de", probabilidades, objetos de misión, dinero por nivel y chatarra. Tirada con semilla (`roll`)." (R1-R6 de la spec).
    Aceptación: de cada grupo cae como mucho una entrada y, si suma 100 %, siempre una; las referencias procesan su tabla entera `max_count` veces; misma semilla = mismo botín; `min_game_version` mayor que el reino no cae; objetos de misión solo si el dueño tiene la misión; como mucho 16 entradas con la moneda; al cargar se rechazan grupos > 100 %, referencias circulares o desconocidas y el servidor no arranca. Comprobación: `tf_tests.exe loot_table`.
S2. "Al morir una criatura (CreatureKilled), se genera su botín para quien tiene derecho (tapped_by; los grupos son v0.2 y van por ISocial si existe)." (R1, R8, R27).
    Aceptación: al publicar `CreatureKilled` se genera el botín con la tabla de `ICreatures::info(entry)->loot_id`; el dueño recibe `SMSG_LOOT_AVAILABLE`; si hay `ISocial`, los miembros del grupo del dueño en el momento de la muerte también tienen derecho. Comprobación: `tf_tests.exe loot_corpse`.
S3. "El cadáver se puede saquear dentro del alcance. Abrir la ventana; tomar un objeto o el dinero; saqueo de todo." (R9, R11-R13, R15).
    Aceptación: `CMSG_LOOT` a ≤ 2 casillas, vivo y con derecho → `SMSG_LOOT_RESPONSE` con `LOOT_OK`; a más distancia `LOOT_TOO_FAR`; sin derecho `LOOT_NO_RIGHTS`; `CMSG_AUTOSTORE_LOOT_ITEM`, `CMSG_LOOT_MONEY` y `CMSG_AUTOLOOT_ALL` entregan a `IInventory`/`IMoney`; la entrada pasa a `TAKEN` y se avisa con `SMSG_LOOT_REMOVED`; sin sitio `LOOT_INV_FULL` y sigue disponible; una entrada ya tomada da `LOOT_ALREADY_TAKEN`; la ventana se cierra si se aleja más de 3 casillas. Comprobación: `tf_tests.exe loot_corpse`.
S4. "Cuando se vacía, se avisa para que el cadáver pueda desaparecer: el sistema 08 decide." y "Botín con derecho exclusivo y liberación al expirar." (R10).
    Aceptación: al quedar vacío y sin ventanas abiertas se publica `LootCleared{expired=false}`; a los `Loot.CorpseSeconds` (300) se borra el botín, se cierran las ventanas (`SMSG_LOOT_RELEASE`) y se publica `LootCleared{expired=true}`; el derecho es exclusivo mientras dura, salvo `Loot.FreeForAllSeconds` > 0 (por defecto 0, como WoW clásico). Comprobación: `tf_tests.exe loot_corpse`.
S5. "Objetos a IInventory, dinero a IMoney, con falsos en tests. Publica ItemLooted."
    Aceptación: cada objeto guardado publica `ItemLooted{player, item, count, source}`. Comprobación: `tf_tests.exe loot_corpse`.
S6. "`grant`: entrega directa, que usarán 16 (misiones) y 18 (Brechas). Si la bolsa está llena, guarda lo pendiente: por correo del sistema 11 si existe, o un buzón pendiente propio; apúntalo."
    Aceptación: `grant` guarda lo que cabe; lo que no, va por `IMail::send_system_mail` (correo del sistema de 11) si existe y, si no, a un buzón pendiente propio (`character_loot_pending`, cargado y guardado con un `CharacterPart`) que se reintenta al entrar al mundo y cada `Loot.PendingRetrySeconds`. Comprobación: `tf_tests.exe loot_grant`.
S7. Opcodes en `shared/protocol/opcodes/12-loot.json` (0x0C00-0x0CFF), con una marca "saqueable" que el sistema 21 pueda enviar (`SMSG_LOOT_AVAILABLE` al dueño y `ILoot::is_lootable_by`).
    Aceptación: `python tools/protocol/gen.py --check` en verde (lo comprueba `test_protocol_golden`).
S8. Observabilidad: eventos `loot.generated` (loot_id, table, target, seed, entries, money, owner_guid), `loot.taken` (loot_id, slot, entry, count, character_guid), `loot.money_taken`, `loot.expired`, `loot.grant_pending` (character_guid, items, money); métricas `loot_money_created_total.creature`, `loot_items_created_total.creature`, `loot_take_conflict_total`, `loot.pending_stored`. Sin datos personales.
    Comprobación: revisión del código; en producción se buscan los eventos en el log JSON.

### Reparto en grupo (v0.2; petición en L7)
Rama: `jc/botin`, desde `jc/integracion` · Tests: `tools/server.ps1 test` (solo esto: `tf_tests.exe loot_group`) y `tools/client.ps1 test`.
S9. "Implementa el reparto de botín en grupo de `docs/sistemas/12-botin.md` (sus cuatro modos y las tiradas)": el modo que hay al morir la criatura decide (R17).
    - **Libre** (R18): cualquiera con derecho coge cualquier entrada y nada se sortea, como en WoW.
    - **Por turnos** (R19): el cadáver es del siguiente en rueda; lo que llega al umbral se sortea.
    - **Necesidad o codicia** (R19-R24): igual que por turnos. Es el modo de un grupo nuevo, como en WoW.
    - **Maestro despojador** (R26): lo que llega al umbral solo lo ve y lo da el maestro; lo demás, por turnos.
    Aceptación y comprobación: un test por modo en `test_loot_group.cpp`.
S10. Tiradas (R20-R24): se abren al abrir el cadáver, 60 s, una elección por persona; necesidad solo si puede equipárselo; gana la necesidad más alta y, si no hay, la codicia más alta; los empates se repiten; si todos pasan, vuelve al cadáver. Los números los tira el servidor con la semilla del botín. Comprobación: `loot_group_roll_*`.
S11. "qué pasa si alguien se desconecta, sale del grupo, no contesta o tiene la mochila llena":
    - no contesta: a los 60 s, pasa;
    - se desconecta: la tirada sigue; si vuelve a tiempo la recibe otra vez con lo que queda, si no, pasa; si ya había elegido y gana, le llega por correo;
    - sale del grupo o lo echan: el derecho se fijó al morir la criatura (R27) y lo conserva, así nadie puede echar a otro para quedarse su premio;
    - mochila llena: lo que no cabe le llega por correo;
    - el dueño del turno cierra la ventana o se va: lo que deja es de cualquiera del grupo;
    - el maestro se va del mundo o del grupo: lo que no ha repartido se sortea.
    Comprobación: un test por caso.
S12. Moneda (R16): a partes iguales entre los miembros a 40 casillas o menos, vivos o muertos; el resto, a quien la coge. Comprobación: 101 entre 3 (33, 33 y 35).
S13. "ningún objeto se puede duplicar ni perder": tras cualquier orden de elecciones, desconexiones, bolsas llenas y cadáveres que caducan, lo entregado (bolsas y cartas) más lo que queda en el cadáver es lo que cayó. Comprobación: `loot_group_nothing_is_lost_or_duplicated`, con secuencias al azar de semilla fija.
S14. "que funcione con los jefes de `s25_dungeons`": un jefe muerto en su copia se sortea entre los de dentro, y quien gana y sale de la mazmorra recibe lo suyo. Comprobación: test con el servidor entero.
S15. "opcodes de tirada en `shared/protocol/opcodes/`": 0x0C0D-0x0C13. Aceptación: cada `CMSG_` se prueba aceptado, sin derecho y con datos inválidos.
S16. "ventana de necesidad / codicia / pasar en el cliente": objeto con su icono, nombre, calidad y tiempo que queda, tres botones (necesidad apagado si no puede), varias a la vez; resultados en el chat; el maestro elige a quién dar cada objeto y el líder puede elegir los cuatro modos. Comprobación: `test_loot_rolls.gd`.
S17. Observabilidad: `loot.roll` (roll_id, entry, elecciones y números, winner_guid), `loot.master_give`, `loot.money_split` y `loot.mailed_overflow`; métricas `rolls_total.need|greed|passed`. Sin nombres.
S18. "una prueba con varios clientes reales": varios clientes contra authserver y worldserver de verdad.

## Tasks
- T1 | S1 | Tablas de botín: carga y validación de JSON, tirada sembrada (grupos, referencias, misión, versión, 16 entradas) y datos de ejemplo · principal | hecho | commit: ver log L3
- T2 | S7 | Opcodes del botín y regenerar `opcodes.hpp`/`opcodes.gd` · principal | hecho | commit: ver log L3
- T3 | S2-S5, S8 | Botín de cadáver: generación al morir, ventana, recoger objeto/dinero/todo, alcance, expiración, `LootCleared`, `ItemLooted` · principal | hecho | commit: ver log L3
- T4 | S6, S8 | `grant` con correo de 11 o buzón pendiente persistente · principal | hecho | commit: ver log L3
- T5 | — | Spec a "implementado (v0.1)" con las decisiones · principal | hecho | commit: ver log L3
- T6 | S15 | Opcodes de tirada y de maestro · principal | hecho | commit: ver `git log`
- T7 | S9-S13, S17 | Servidor: modos, turnos, tiradas, maestro y moneda · principal | hecho | commit: ver log L10
- T8 | S16 | Cliente: ventana de tirada, maestro y modos · escritor (en paralelo: solo toca `client/`) | hecho | commit: ver log L10
- T9 | S14 | Jefes de mazmorra · principal | hecho | commit: ver log L10
- T10 | S18 | Prueba con varios clientes reales · principal | hecho | commit: ver log L11
- T11 | S9-S15 | Verificación independiente · verificador (protocolo y objetos: alto riesgo) | hecho | commit: ver log L10

## Cambios fuera de mi sistema
- `game/core/game_events.hpp`: evento nuevo al final, `LootCleared { ObjectGuid corpse; bool expired; }` (publica 12; 08 decide cuándo desaparece el cadáver).
- `contracts/s08_creatures.hpp`: sin cambios al final (08 ya añadió `money_min`/`money_max` y `corpse_looted`). El botín llama a `ICreatures::corpse_looted` al vaciarse el cadáver, además de publicar `LootCleared`.
- `contracts/s11_money.hpp`: sin cambios. Al principio añadí un `send_system_mail` a `IMoney`; al llegar 11 con su contrato `IMail` (`s11_mail.hpp`) lo quité y el botín usa `IMail::send_system_mail` (asunto `mail.loot_overflow`, 12 adjuntos por carta).
- `contracts/s12_loot.hpp`: métodos añadidos al final de `ILoot`: `is_lootable_by(ObjectGuid corpse, const Player&)` (para que 21 marque el cadáver como saqueable al crearlo para un cliente) y `pending_count(const Player&)`.
- Migración nueva `server/sql/characters/12_001_loot.sql` (tabla `character_loot_pending`).
- Los datos (`server/data/s12_loot/`) usan los ids de objeto de `server/data/s09_items/items.json` (chatarra 600-607, materiales 400-417, equipo 100-260, consumibles 300-309). Las tablas 1801-1804 son las que ya usa 18 (`brechas.json`). Los objetos de misión no tienen datos todavía (no existe 16).
- Peticiones a otros sistemas: **08** ya mantiene el cadáver 5 minutos y lo acorta con `corpse_looted`; las tablas 1-12 de `criaturas.json` siguen los `loot_id` de sus 12 plantillas (desuello, `skinning_loot_id`, es v0.2); **21** puede usar `ILoot::is_lootable_by` para enviar `SMSG_LOOT_AVAILABLE` al crear el cadáver para un cliente que llega tarde; **11** ya da `IMail`, que el botín usa para lo que no cabe.
- Clave de configuración `Loot.RealmGameVersion` (por defecto `0.1`) para `min_game_version`, en `server/config/worldserver.d/s12_loot.conf.dist`. Si el núcleo define una versión de reino común, conviene leerla de ahí.

## Peticiones al cliente
- Opcodes 0x0C00-0x0C0C (`shared/protocol/opcodes/12-loot.json`): ventana de botín (`SMSG_LOOT_RESPONSE` con `LootResult` y entradas `loot_slot`, `entry`, `count`, `state`), `SMSG_LOOT_REMOVED`, `SMSG_LOOT_MONEY_CLEARED`, `SMSG_LOOT_RELEASE` (el servidor cierra la ventana), `SMSG_LOOT_ACTION_FAILED` (`request_id`, `loot_slot`, `result`), `SMSG_LOOT_MONEY_NOTIFY`.
- `SMSG_LOOT_AVAILABLE` (`target_guid`, `lootable`): brillo de "saqueable" sobre el cadáver solo para el dueño; `lootable = 0` lo apaga.
- `CMSG_AUTOLOOT_ALL` (`loot_id`): botón "Despojar todo" (o mayúsculas + clic, como el autodespojo de WoW).
- `SMSG_LOOT_PENDING` (`items`, `money`): aviso "tienes objetos esperando sitio en la bolsa".
- Abrir a ≤ 2 casillas del centro del cadáver; la ventana se cierra sola a más de 3.

## Log
L1. Petición original, palabra por palabra: "=== TU SISTEMA: 12 · Botín (docs/sistemas/12-botin.md), carpeta s12_loot === Implementa ILoot (contracts/s12_loot.hpp). **Tablas de botín en datos (server/data/s12_loot/):** por loot_id de criatura, con referencias, grupos de "uno de", probabilidades, objetos de misión, dinero por nivel y chatarra. Tirada con semilla (`roll`). **Flujo:** - Al morir una criatura (CreatureKilled), se genera su botín para quien tiene derecho (tapped_by; los grupos son v0.2 y van por ISocial si existe). - El cadáver se puede saquear dentro del alcance. - Abrir la ventana; tomar un objeto o el dinero; saqueo de todo. - Cuando se vacía, se avisa para que el cadáver pueda desaparecer: el sistema 08 decide. - Botín con derecho exclusivo y liberación al expirar. - Objetos a IInventory, dinero a IMoney, con falsos en tests. - Publica ItemLooted. **`grant`:** entrega directa, que usarán 16 (misiones) y 18 (Brechas). Si la bolsa está llena, guarda lo pendiente: por correo del sistema 11 si existe, o un buzón pendiente propio; apúntalo. **Recolección de nodos:** pertenece al sistema 13. **Opcodes** en shared/protocol/opcodes/12-loot.json (0x0C00-0x0CFF): CMSG_LOOT (guid del cadáver), SMSG_LOOT_RESPONSE (objetos y dinero), CMSG_AUTOSTORE_LOOT_ITEM, CMSG_LOOT_MONEY, CMSG_LOOT_RELEASE, SMSG_LOOT_REMOVED y SMSG_LOOT_RELEASE. Además, una marca "saqueable" que el sistema 21 pueda enviar: un campo o un opcode SMSG_LOOT_AVAILABLE dirigido al dueño." (Más las instrucciones generales del coordinador: alcance v0.1, proceso ODD, commits pequeños, no tocar client/ ni art/.)
L2. Decisiones:
    - Un solo espacio de `loot_id` para todas las tablas (criatura, referencia, batalla…); `source` es informativo. Así `roll(loot_table_id, seed)` sirve igual para 16 y 18.
    - Probabilidad en milésimas de porcentaje (0-100000 = 0-100 %), como dice la spec. En un grupo, las entradas con `chance` 0 se reparten a partes iguales lo que falta hasta 100 %.
    - Generador propio (SplitMix64) en vez de `std::uniform_int_distribution`, cuyo resultado depende de la biblioteca estándar: la misma semilla da el mismo botín en cualquier compilador.
    - `roll()` no conoce al jugador: nunca devuelve objetos de misión. El botín de un cadáver sí los incluye si `IQuests::has_quest` del dueño (sin `IQuests`, no caen).
    - Moneda: `CreatureInfo::money_min/max` si 08 los da; si no, `money_per_level` de la tabla × nivel de la criatura. Sin ninguno, no hay moneda (las bestias de WoW no sueltan monedas).
    - Derecho exclusivo durante toda la vida del botín (R8, WoW clásico). `Loot.FreeForAllSeconds` (0 = desactivado) permite liberarlo para la facción del dueño pasado un tiempo, respondiendo a la pregunta abierta de la spec sin cambiar el comportamiento por defecto.
    - `IInventory::add_item` es síncrono: el estado `TAKING` solo existe durante la llamada; si falla, la entrada vuelve a `AVAILABLE` (R12). La creación de la instancia y `SMSG_ITEM_PUSH_RESULT` son de 09/10.
    - `grant` usa `MoneyReason::loot` porque el contrato no recibe motivo.
L3. Commits: ver `git log --oneline` de la rama. Pruebas: `tf_tests.exe loot` 26 en verde (tablas, cadáver, grant, persistencia y una prueba con 09 y 10 reales); suite completa en verde.
L4. Rebase sobre la punta de `feature/esqueleto-del-servidor` (con 01-05, 07, 09, 10, 18, 21, 22 y 24) tras un corte por límite de uso; conflicto en `CreatureInfo` resuelto conservando `no_xp` de 04 y añadiendo `money_min/max` detrás.
L5. Segundo rebase (llegó 08): `CreatureInfo` ya traía `money_min/max`, así que se queda la versión de 08; `criaturas.json` rehecho con las 12 plantillas de 08; prueba de extremo a extremo con todos los sistemas (bandido de 08 → botín → bolsa de 10).
L6. Tercer rebase (llegó 11): el desbordamiento de `grant` va por `IMail` en cartas de 12 adjuntos; se retira el método provisional de `IMoney`. El buzón pendiente propio queda solo para reinos sin 11 o si el correo rechaza la carta.
L7. Petición del reparto en grupo (de la sesión que coordina el juego), palabra por palabra: "Implementa el reparto de botín en grupo de `docs/sistemas/12-botin.md` (sus cuatro modos y las tiradas). Hoy `server/src/game/systems/s12_loot/loot_service.cpp` solo comprueba quién tiene derecho: cualquiera del grupo puede llevárselo todo, y el modo elegido con `CMSG_GROUP_SET_LOOT` (guardado en `s15_social/groups.cpp`) no cambia el reparto. Incluye servidor, opcodes de tirada en `shared/protocol/opcodes/`, ventana de necesidad / codicia / pasar en el cliente, qué pasa si alguien se desconecta, sale del grupo, no contesta o tiene la mochila llena, y que funcione con los jefes de `s25_dungeons`. Lee `AGENTS.md` y `docs/proceso/odd.md`, y mira si `jc/jefes` ha cambiado `loot_service.cpp` para no pisarlo. Tests primero. Toca botín y protocolo: pasa el subagente `verificador`; ningún objeto se puede duplicar ni perder. Hecho = tests de cada modo y de los casos raros en verde, suites completas en verde y una prueba con varios clientes reales. Actualiza `docs/sistemas/12-botin.md` y su documento en `odd/tasks/`. Pregunta antes de abrir el juego en una ventana. Commits pequeños; sin push ni PR."
L8. Decisiones del reparto en grupo (decisión 1 de `AGENTS.md`: ante la duda, WoW):
    - La spec se contradecía: R18 dejaba coger todo en libre y R20 sorteaba también en libre. Como en WoW, en libre no se sortea nada.
    - R26 decía que solo el maestro abre el cadáver y que lo de debajo del umbral va por turnos. Abren los dos, y cada uno ve lo suyo.
    - El modo por defecto era una pregunta abierta: necesidad o codicia con umbral poco común, como en WoW.
    - Los objetos de misión no se sortean ni van por turnos: los coge quien tiene la misión.
    - Con un solo miembro elegible no hay tirada: todo es suyo.
L9. Parada por límite de uso (2026-12-25). Nada de T7-T9 se ha compilado ni ejecutado: la cola de `tools/turno.ps1` estaba ocupada. Para seguir:
    1. Compilar y pasar `tf_tests.exe loot`, `social` y `dungeon`. Puede fallar `dungeon_kill_stays_with_the_group_if_the_first_to_hit_goes_away`: espera que dos miembros puedan abrir a la vez, y ahora el modo por defecto va por turnos.
    2. Cliente: revisar lo escrito (`world/loot_rolls.gd`, `ui/hud/roll_panel.gd`, `test_loot_rolls.gd` y los cambios en ventanas) contra S16; falta comprobar textos (`mail.loot_won` → `MAIL_LOOT_WON`), tirada simulada y auditoría a 960 × 540.
    3. T10: guion con tres clientes del Sello en grupo sin ventana (base: `client/dev/group_player.gd` y `tools/multijugador.py`), con una copia de los datos en la que una criatura suelte siempre algo poco común.
    4. Suites completas, verificador, y `docs/sistemas/12-botin.md` y `15-social-grupos-y-hermandades.md` (R20) con las decisiones de L8.
L10. Reanudación y verificación (2026-12-26). `verificador`, de solo lectura sobre el código del servidor: S9-S13 y S15 cumplen, S14 cumple con la suite de mazmorras, S17 a medias; ninguna secuencia duplica ni pierde objetos o monedas. Corregido, con un test cada uno salvo el log:
    - F1. Quien ya miraba no veía lo que dejaba el turno hasta abrir otra vez.
    - F2. En libre, cualquiera podía coger un objeto de misión.
    - F3. `loot.roll` no guardaba lo que eligió cada uno, ni `loot.mailed_overflow` de qué botín era.
    - F4. El sistema 08 retiraba el cadáver a los 300 s aunque se estuviera sorteando, y lo que nadie quiso caducaba al momento. Ahora 08 pregunta con `ILoot::holds_corpse` y queda un minuto para cogerlo.
    - F6. Un grupo de dos que se deshacía antes de la muerte pasaba a libre: echar al otro daba derecho a todo.
    Queda fuera de este trabajo:
    - F5. `IMail::send_system_mail` (sistema 11) contesta que sí al encolar la carta. Si la base de datos falla después, la carta se pierde, sea de botín o de cualquier otro sistema.
    - Un objeto de misión solo cae si la tiene quien se quedó con el derecho, y cae uno para todo el grupo (por ejemplo, el de un jefe). En WoW, cada uno que tiene la misión coge el suyo.
L11. Partida con tres clientes reales sin ventana (`tools/jugar.ps1 -Botin -SinVentana`, 2026-12-26): 99 comprobaciones de 99 en los ocho casos. Cayeron 7 objetos buenos y hay 7: 6 en las bolsas y 1 en la carta de quien ganó desconectado. En esa partida el recuento salió como fallo porque no miraba `mail_items`; se corrigió después y se comprobó sobre la misma base de datos. Los fallos de las partidas anteriores eran del guion, no del juego.
