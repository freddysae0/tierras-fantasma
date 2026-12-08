# Sistema 16 · Misiones y reputación
Motor de misiones al estilo WoW (plantillas en datos, PNJ que dan y reciben, objetivos de matar, recoger, explorar y hablar, diario de 20, recompensas, cadenas, diarias, tiempo límite), encargos de las Brechas con tope de preparación, y reputación por facción con niveles, contagio y persistencia. Spec: [`docs/sistemas/16-misiones-y-reputacion.md`](../../docs/sistemas/16-misiones-y-reputacion.md).
Fuera: anclas generadas por semilla (R2-R4, necesitan el generador 22: explorar usa `region_id`), escoltas (R16), usar objeto en lugar (R17), compartir misiones (R20), `SMSG_BRECHA_TASKS` y generación de encargos por semilla (R28-R29), títulos.
Rama: worktree propio desde `feature/esqueleto-del-servidor` · Runner de tests: `powershell -ExecutionPolicy Bypass -File tools/server.ps1 test` y `server/build/bin/tf_tests.exe s16_`

## Specs
S1. Reputación: "niveles de la spec con sus nombres; facciones de reputación en datos; cambios por acciones; publica ReputationChanged". Valores iniciales por raza (R35), nivel calculado con umbrales (R36), topes -42 000 / 42 999 (R37), contagio del 25 % a las otras capitales sin recontagio (R38), facción grande contraria fija en Hostil (R39), `SMSG_REPUTATION_LIST` al entrar y `SMSG_REPUTATION_UPDATE` en cada cambio (R40), facción seguida (R42), reputación por matar criaturas (datos).
    Aceptación: casos 8 y 15 de la spec. Comprobación: `tf_tests.exe s16_reputation`.
S2. Plantillas en datos (`server/data/s16_quests/`): "plantillas en datos, PNJ que las dan y las reciben (npc_flags quest_giver)". Validación al arrancar y al primer tic con los contratos de 08 y 09 (R5); una plantilla inválida se desactiva y se registra `quest.template_invalid`.
    Comprobación: `tf_tests.exe s16_templates`.
S3. Ofrecer y aceptar: R6 (nivel, raza, clase, facción, previa, grupo excluyente, reputación mínima, no repetida), R7 (estado del PNJ), R8 (3 casillas), R9 ("registro de misiones de 20 entradas", `log_full`), R10 (objetos ya llevados cuentan), R11 (abandonar destruye los objetos dados al aceptar).
    Comprobación: `tf_tests.exe s16_accept`.
S4. Progreso: "objetivos de matar (CreatureKilled), recoger (ItemAdded) y explorar (RegionDiscovered)", más hablar. Matar con etiqueta de botín o grupo a 40 casillas (R12), recoger sube y baja con el inventario (R13), nunca por encima de lo pedido, `SMSG_QUESTUPDATE_PROGRESS` y `SMSG_QUESTUPDATE_COMPLETE` (R18), tiempo límite también desconectado (R19).
    Comprobación: `tf_tests.exe s16_progress`.
S5. Entrega: "recompensas con IExperience, IMoney, ILoot::grant e IReputation" (R21-R27): distancia, objetivos cumplidos, índice de elección validado, `inventory_full` sin cambios, transacción única, escala de experiencia por nivel, no repetible, dos entregas seguidas dan una sola recompensa.
    Comprobación: `tf_tests.exe s16_reward`.
S6. "Cadenas y misiones diarias": la siguiente se ofrece al entregar; la diaria se repite tras el reinicio diario.
    Comprobación: `tf_tests.exe s16_chain`.
S7. Encargos de las Brechas: "con tope del 10 % de influencia". Máximo 2 por ciclo de 6 horas (R30), caducan al cerrarse el ciclo (R31), preparación por Brecha y lado con rendimientos decrecientes y tope (R33), que lee 18 por `IQuests::brecha_preparation_pct`.
    Comprobación: `tf_tests.exe s16_brecha`.
S8. Persistencia: "estado de misiones y reputación (CharacterPart)", más la preparación de las Brechas.
    Comprobación: `tf_tests.exe s16_persist`.
S9. Opcodes en `shared/protocol/opcodes/16-quests.json` (0x1000-0x10FF), con `SMSG_QUEST_LOG` y `SMSG_REPUTATION_LIST` al entrar.
S10. Contenido: "unas pocas misiones de ejemplo para la zona inicial de cada facción".
S11. Observabilidad: eventos `quest.accepted`, `quest.completed`, `quest.abandoned`, `quest.failed`, `quest.template_invalid`, `brecha_task.completed`, `reputation.changed` (sin nombres) y contadores `quest.accepted`, `quest.completed`, `quest.abandoned`, `money_created_total.quest`.

## Tasks
- T1 | S9 | Opcodes y regeneración · principal | hecho | commit: 6f0cc62 (contratos: f8877e5)
- T2 | S1 | Reputación: datos, IReputation, contagio, opcodes · principal | hecho | commit: fbc5109, 06bf52d
- T3 | S2-S5, S10 | Plantillas, aceptar, progreso, entrega, contenido · principal | hecho | commit: fbc5109, 06bf52d
- T4 | S6-S7 | Cadenas, diarias, tiempo límite, encargos de las Brechas · principal | hecho | commit: 06bf52d
- T5 | S8 | Persistencia (CharacterPart) y SQL · principal | hecho | commit: fbc5109, 06bf52d
- T6 | S11 | Spec actualizada, estado "implementado (v0.1)" · principal | hecho | commit: el de este documento

## Cambios fuera de mi sistema
- `server/src/game/core/contracts/s16_quests.hpp`: añadidos al final `IReputation::tier_name`, `IQuests::brecha_preparation_pct` (lo lee 18 al hacer la foto de la batalla, R14 de 18) y `IQuests::brecha_cycle`.
- Ningún cambio en el núcleo ni en `game_events.hpp`. Se publican `QuestCompleted` (el 24 guarda al recibirlo) y `ReputationChanged`.
- Configuración nueva: `server/config/worldserver.d/s16_quests.conf.dist`. Tablas nuevas: `server/sql/characters/16_001_quests.sql`.

## Dependencias de contenido de otros sistemas
- 08 (criaturas): las misiones usan PNJ y criaturas que ya existen (101 Guardia del Sello, 103 Tomás el Mesonero, 111 Centinela del Velo, 113 Oisín el del Hogar, 102 y 112 para hablar; lobo 1, bandido 4, aparecido 5, trasgo de la Brecha 8). **Petición al 08:** añadir `QUEST_GIVER` a `npc_flags` de 101, 103, 111 y 113 para que su gossip ofrezca la opción de misiones (quién da cada misión ya lo dicen los datos del 16). Si una entrada deja de existir, la validación del primer tic desactiva la misión (`quest.template_invalid`).
- 09 (objetos): recompensas y objetivos usan objetos existentes (100, 102, 104, 200-202, 300, 601). Aún no hay objetos de misión (`bonding = quest`); el motor ya los da al aceptar y los destruye al abandonar.
- 12 (botín): para la misión de los dientes de lobo, la tabla de botín del lobo (1) debe soltar el objeto 601.
- 17 (zonas): los objetivos de explorar usan `region_id` de `RegionDiscovered`. Las regiones de ejemplo son provisionales hasta tener los ids estables del generador.
- 18 (Brechas): el ciclo es `IBreaches::current_battle_id()`; sin el 18, la rejilla de 6 horas con `Quests.BrechaCycleOffsetSeconds`. **Petición al 18:** sumar `IQuests::brecha_preparation_pct(battle_id, brecha_id, lado)` (0-10 %) a la foto de la batalla (su R14 y decisión 6).

## Peticiones al cliente
- Pantallas de diálogo de misiones con los opcodes 0x1001-0x1011: lista del PNJ, detalles, aceptar, entrega con recompensa a elegir, diario de 20 (abandonar por hueco) y signos sobre los PNJ (`SMSG_QUESTGIVER_STATUS`).
- Panel de reputación con `SMSG_REPUTATION_LIST`/`SMSG_REPUTATION_UPDATE` y los nombres de facciones y niveles de `server/data/s16_quests/reputation.json` (convendría copiarlo a `shared/data/`).
- Los textos de las misiones llegan ya resueltos en español dentro de los paquetes.

## Log
L1. Petición original, palabra por palabra: "=== TU SISTEMA: 16 · Misiones y reputación (docs/sistemas/16-misiones-y-reputacion.md), carpeta s16_quests === Implementa IReputation e IQuests (contracts/s16_quests.hpp). **Reputación:** niveles de la spec con sus nombres; facciones de reputación en datos; cambios por acciones; publica ReputationChanged. **Misiones:** - La spec dice en qué versión van (la experiencia por misión es v0.3 en la spec 04). Implementa la v0.1 que diga la spec: probablemente reputación y los "encargos" de preparación para las Brechas, con tope del 10 % de influencia. - Si las misiones completas no son v0.1, implementa igualmente el motor básico, ya que el flujo de WoW es parte de un MMO completo: plantillas en datos (server/data/s16_quests/), PNJ que las dan y las reciben (npc_flags quest_giver), objetivos de matar (CreatureKilled), recoger (ItemAdded) y explorar (RegionDiscovered), registro de misiones de 20 entradas, recompensas con IExperience, IMoney, ILoot::grant e IReputation, cadenas y misiones diarias. - Contenido: unas pocas misiones de ejemplo para la zona inicial de cada facción. **Persistencia:** estado de misiones y reputación (CharacterPart). **Opcodes** en shared/protocol/opcodes/16-quests.json (0x1000-0x10FF): QUESTGIVER_HELLO, QUESTGIVER_QUEST_LIST, QUEST_DETAILS, ACCEPT_QUEST, QUEST_UPDATE (progreso), COMPLETE_QUEST, QUEST_REWARD, QUESTLOG_REMOVE, SMSG_QUEST_LOG (al entrar), SMSG_REPUTATION_LIST y SMSG_REPUTATION_UPDATE."
L2. Decisión: la spec marca todo como v0.3, pero la petición pide el motor básico igualmente. Se implementa el motor con los tipos matar, recoger (también sirve para entregar: los objetos se retiran al entregar), explorar región y hablar. Escoltar y usar objeto en lugar quedan para v0.3.
L3. Decisión: el reloj de pared del sistema es `unix_now()` al instalar + `world.now_ms()`, para que los tests puedan avanzar días con `advance()`.
L4. Decisión: los encargos llevan su Brecha en la plantilla (`brecha_id`) hasta que 18 genere las ofertas por semilla (R28-R29, v0.3). Preparación: cada encargo suma `preparation × (1 − actual/tope)`, con tope `Quests.BrechaPreparationCapPct` = 10 (%).
L5. Decisión: la entrega es atómica por construcción (un solo hilo): se valida todo (objetos, sitio en el inventario) y después se aplica; la misión se marca como entregada antes de dar nada, así un segundo paquete la encuentra entregada.
L6. Rebase sobre `feature/esqueleto-del-servidor` (con 01-11, 13, 18, 21, 22 y 24): las misiones de ejemplo usan los PNJ y criaturas reales del 08 y los objetos reales del 09.
L7. Prueba observada: `server/build/bin/tf_tests.exe s16_` da 28 passed, 0 failed; `tools/server.ps1 test` da 537 passed, 0 failed, y el protocolo generado está al día.
