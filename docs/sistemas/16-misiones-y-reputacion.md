# Misiones y reputación

> **Estado:** implementado (v0.1). · **Versión del juego:** v0.3 (misiones, diario, cadenas, reputación) / v0.3 (encargos diarios de las Brechas) / más adelante (misiones de escolta complejas, semanales) · **Depende de:** personajes, experiencia y niveles (`04-experiencia-y-niveles.md`), inventario y objetos, criaturas y combate, profesiones, mundo y zonas (`17-mundo-zonas-y-viaje.md`), Brechas (`18-brechas-y-jcj.md`), social (`15-social-grupos-y-hermandades.md`)

## Qué es
Las misiones son encargos de personajes no jugadores (PNJ): matar criaturas, recolectar, entregar algo, explorar un lugar o escoltar a alguien. Dan experiencia, moneda, objetos y **reputación** con las facciones del lore. Se encadenan para contar la historia de cada raza y de las Tierras Fantasma, y cada ciclo de 6 horas aparecen **encargos de las Brechas** que preparan la siguiente batalla.

## Cómo lo hace WoW (y sus emuladores)
- **Plantilla en `world`:** `quest_template` guarda cada misión: nivel (`QuestLevel`), nivel mínimo (`MinLevel`), razas permitidas (`AllowableRaces`, máscara de bits), marcas (`Flags`: compartible 8, exploración 4, diaria 4096, semanal 32768, JcJ 8192, «sigue vivo» 1, autocompletar 65536…), objetivos (`RequiredNpcOrGo1-4` con su cantidad, `RequiredItemId1-6` con su cantidad), tiempo límite (`TimeAllowed`), recompensas (`RewardXPDifficulty`, `RewardMoney`, `RewardItem1-4` fijas, `RewardChoiceItemID1-6` a elegir una) y reputación (`RewardFactionID1-5` con su valor). Las cadenas van en `quest_template_addon` (`PrevQuestId`, `NextQuestId`, `ExclusiveGroup`) y `RewardNextQuest` ofrece la siguiente al entregar. Quién da y quién recibe cada misión va en tablas aparte (`creature_queststarter`, `creature_questender`).
- **Estado en `characters`:** `character_queststatus` (personaje, misión, estado, explorado, temporizador, contadores de muertes `mobcount1-4`, de objetos `itemcount1-6`), `character_queststatus_rewarded` (misiones ya entregadas), y tablas para diarias, semanales, mensuales y de temporada que se vacían en cada reinicio.
- **Mensajes:** `CMSG_QUESTGIVER_STATUS_QUERY` (el signo sobre la cabeza del PNJ), `CMSG_QUESTGIVER_HELLO`, `SMSG_QUESTGIVER_QUEST_LIST`, `SMSG_QUESTGIVER_QUEST_DETAILS`, `CMSG_QUESTGIVER_ACCEPT_QUEST`, `SMSG_QUESTUPDATE_ADD_KILL`, `SMSG_QUESTUPDATE_COMPLETE`, `CMSG_QUESTGIVER_COMPLETE_QUEST`, `SMSG_QUESTGIVER_OFFER_REWARD`, `CMSG_QUESTGIVER_CHOOSE_REWARD`, `SMSG_QUESTGIVER_QUEST_COMPLETE`, `CMSG_QUESTLOG_REMOVE_QUEST`, `CMSG_PUSHQUESTTOPARTY`.
- **Diario:** 20 misiones en el WoW clásico, 25 desde TBC.
- **Reputación:** `character_reputation` (personaje, facción, valor, marcas: visible, en guerra, oculta, inactiva…). Niveles de reputación de odiado a exaltado con umbrales fijos; algunas reputaciones se contagian a facciones aliadas.

> Solo para aprender: no se copia código de los emuladores (GPL/AGPL).

## Decisiones para Tierras Fantasma
**Distancias:** el movimiento es libre (decisión del 2026-12-08); todas las distancias de este documento se miden entre las posiciones continuas que simula el servidor, usando la casilla de 32 × 32 px solo como unidad (1 casilla = 32 px). El terreno y los trozos de 64 × 64 siguen siendo de casillas.

1. **Misma estructura:** plantilla de misión en `world`, estado por personaje en `characters`, PNJ que dan y reciben, cadenas con misión previa y siguiente, grupos excluyentes, diario con límite, recompensas fijas y a elegir, reputación por facción con niveles.
2. **Objetivos en una tabla aparte** (no columnas 1-4 y 1-6): más legible y sin límites arbitrarios. Hasta 4 objetivos por misión.
3. **Mundo por semilla → misiones con «anclas».** Las misiones no pueden apuntar a coordenadas fijas porque el mundo se genera. Una misión apunta a un **ancla**: un lugar con nombre lógico que el generador coloca para cada semilla (por ejemplo, `start_zone.humans.farm_east`, `brecha.nearest`, `region.capital`, `poi.mine_abandoned`). Las zonas iniciales y las capitales son plantillas de lugar diseñadas a mano que el generador coloca (ver `17-mundo-zonas-y-viaje.md`), así que sus misiones son fijas. Las misiones de las zonas de nivel se escriben como **plantillas con huecos** (criatura, ancla, objeto) que se rellenan al generar la región.
4. **Tipos:** matar, recolectar (objetos que sueltan criaturas o de profesiones), entregar (llevar un objeto a un PNJ), explorar (llegar a un ancla), escoltar (acompañar a un PNJ por una ruta), hablar con alguien y usar un objeto en un lugar.
5. **Diario de 20 misiones** (el número del WoW clásico).
6. **Encargos de las Brechas** (las diarias): cada ciclo de 6 horas el servidor ofrece encargos ligados al estado de las Brechas. **Su efecto en la batalla está acotado**, para respetar la regla de `idea.md`: quien juega 30 minutos puede competir con quien juega 8 horas.
7. **Reputación con las facciones del lore:** las 8 capitales (una por raza), el Sello y el Velo como facciones grandes, y facciones neutrales por decidir. Niveles con **nombres propios**, no los de WoW.
8. **Textos fuera del código:** títulos, descripciones, diálogos y objetivos en español, en tablas de textos con clave.
9. **Fuera por ahora:** misiones de banda o mazmorra, misiones JcJ de matar jugadores (fomentan el acoso a jugadores de bajo nivel), misiones con decisiones que cambian el mundo, misiones semanales.

### Niveles de reputación (propuesta)
| Nivel | Desde | Hasta | Efecto orientativo |
|---|---|---|---|
| Proscrito | -42 000 | -6 001 | Los guardias atacan |
| Hostil | -6 000 | -3 001 | No hablan contigo |
| Receloso | -3 000 | -1 | Sin misiones ni comercio |
| Neutral | 0 | 2 999 | Lo básico |
| Amigo | 3 000 | 8 999 | Descuento 5 % y misiones nuevas |
| Honrado | 9 000 | 20 999 | Descuento 10 % y recetas |
| Juramentado | 21 000 | 41 999 | Montura o equipo de la facción |
| Leyenda | 42 000 | 42 999 | Título |

Los rangos en números imitan la escala de WoW (estructura); los nombres son nuestros. Todo en datos.

### Facciones de reputación (propuesta)
| Facción | Lado | Notas |
|---|---|---|
| Puerto Borondón, Hondaveta, Tír na Ceo, Alambique | Sello | Capitales de humanos, enanos, elfos y gnomos. Empiezas en Amigo con la tuya y en Neutral con las otras tres |
| Gorthul, Sol Caído, Las Siete, Último Puerto | Velo | Capitales de orcos, trolls, goblins y no muertos. Igual |
| El Sello / El Velo | facción grande | Sube con los encargos de las Brechas y las batallas. La facción contraria empieza y se queda en Hostil (no se puede subir) |
| Neutrales (por decidir) | ninguno | Por ejemplo, unos cartógrafos que estudian las islas fantasma o unos barqueros entre continentes. Ver preguntas abiertas |

### Decisiones de la implementación (v0.1, 2026-12-08)
Adelantamos a la v0.1 el motor básico (el flujo de WoW) aunque la versión del juego lo marque como v0.3. Detalle y tareas en [`odd/tasks/sistema-16-quests.md`](../../odd/tasks/sistema-16-quests.md).
- **Datos:** `server/data/s16_quests/quests.json` (plantillas, objetivos, recompensas, objetos al aceptar y encargos en un solo archivo), `texts.es-ES.json` (textos por id de misión y saludos de los PNJ) y `reputation.json` (niveles, facciones, valores iniciales por relación con el personaje y reputación por matar). Las misiones y sus textos se pueden repartir: el servidor junta `quests.json` con `quests/*.json` y `texts.es-ES.json` con `texts.es-ES/*.json`, y `tools/content/check.py` también. Razas y clases permitidas son listas de ids en vez de máscaras. Los paquetes llevan los textos ya resueltos.
- **Objetivos de la v0.1:** matar (`CreatureKilled`, con etiqueta o grupo a 40 casillas), recoger (inventario; también sirve para «entregar»: los objetos se retiran al entregar), explorar una región (`"target": region_id`, con `RegionDiscovered`) o un lugar (`"place": "town_20"`, con `PlaceEntered`; cuenta aunque ya lo conociera y también si lo acepta estando dentro) y hablar con un PNJ (`CMSG_QUESTGIVER_HELLO` o la opción de misiones del gossip del 08). Escoltar, usar objeto en un lugar, compartir y las anclas (R2-R4, R16, R17, R20) quedan para la v0.3.
- **Zonas en el mapa:** `SMSG_QUEST_AREAS` dice dónde está cada objetivo y quién recibe la misión (`objective` 255). Se manda al aceptar y, para todo el diario, al entrar al mundo. Las zonas salen de las apariciones reales: las criaturas a matar, las que sueltan el objeto a recoger o el lugar a visitar. Si el objeto lo da otra misión (las dos salidas del dilema de cada prólogo), señala a quienes las ofrecen; la criatura que también lo suelta solo sale si ya se entregó una de ellas.
- **Quién da y recibe** cada misión lo deciden `starter_npc`/`ender_npc` de los datos (como `creature_queststarter`/`questender`); el PNJ tiene que estar a 3 casillas, vivo y no ser hostil.
- **Respuestas:** `SMSG_QUEST_RESULT` con un enum `QuestResult` (aceptada con su hueco, `log_full`, `too_far`, `inventory_full`, `brecha_limit`…). `SMSG_QUESTGIVER_QUEST_COMPLETE` se llama `SMSG_QUEST_REWARD`; `SMSG_INITIALIZE_FACTIONS` y `SMSG_SET_FACTION_STANDING` se llaman `SMSG_REPUTATION_LIST` y `SMSG_REPUTATION_UPDATE`. El diario completo llega al entrar con `SMSG_QUEST_LOG`.
- **Encargos de las Brechas:** cada plantilla de encargo lleva su Brecha (`brecha_id`) hasta que la generación por semilla (R28-R29) llegue en la v0.3. El ciclo es la batalla actual del 18 (`IBreaches::current_battle_id`) y, sin el 18, la rejilla de 6 horas con `Quests.BrechaCycleOffsetSeconds`. Máximo 2 por ciclo contando los entregados y los activos. Cada encargo suma `preparación × (1 − actual/tope)` con tope del 10 %; el 18 lo lee con `IQuests::brecha_preparation_pct(ciclo, brecha, lado)` (tabla `brecha_preparation`).
- **Reputación:** el contagio (R38) solo se aplica a las subidas. Un personaje ve las capitales de su lado y las dos facciones grandes; las capitales enemigas existen pero no se envían ni se pueden cambiar.
- **Diarias:** se reinician a las `Quests.DailyResetHourUtc` (4:00 UTC por defecto).

## Requisitos

**Plantillas y anclas**
R1. Cada misión es una fila de `world.quest_template` con id, tipo, nivel, nivel mínimo, razas y clases permitidas (máscaras), facción, PNJ que la da y que la recibe, hasta 4 objetivos, tiempo límite opcional, recompensas, repetición y claves de texto. Cambiar una misión no exige recompilar.
R2. Un objetivo apunta a criaturas, objetos o lugares mediante **plantillas** (`creature_template`, `item_template`) y **anclas**, nunca mediante coordenadas.
R3. Al cargar una región, el servidor resuelve las anclas de sus misiones con la semilla. Una misión cuya ancla no se puede resolver en esa semilla queda desactivada y se emite `quest.anchor_unresolved`; nunca se ofrece a los jugadores.
R4. La resolución de anclas es determinista: misma semilla y misma versión del generador, mismos lugares.
R5. Al arrancar, el servidor valida todas las plantillas: objetivos que apuntan a plantillas inexistentes, cadenas circulares, recompensas inexistentes o cantidades no positivas. Una plantilla inválida se desactiva y se registra.

**Ofrecer y aceptar**
R6. Un PNJ ofrece una misión a un personaje solo si: el personaje cumple nivel mínimo, raza, clase y facción; ha entregado la misión previa (si la hay); no la tiene en el diario; no la ha entregado ya (salvo repetibles); no ha completado otra de su grupo excluyente; y su reputación cumple el mínimo (si lo hay).
R7. El estado del PNJ sobre su cabeza (`available`, `available_low_level`, `incomplete`, `reward_ready`, `none`) lo calcula el servidor para cada personaje y lo envía con `SMSG_QUESTGIVER_STATUS`.
R8. Aceptar exige estar a 3 casillas o menos del PNJ (o tener el objeto que inicia la misión) y que el diario no esté lleno.
R9. El diario tiene como máximo 20 misiones (configurable). Aceptar la 21 devuelve `log_full`.
R10. Al aceptar una misión que pide objetos, los que el personaje ya lleva cuentan desde el principio.
R11. Abandonar una misión la quita del diario, pone a cero sus contadores y destruye los objetos de misión que dio al aceptarla (marcados como tales); no devuelve nada más.

**Progreso por tipo**
R12. **Matar:** cuenta cuando muere una criatura de la plantilla indicada y el personaje tiene derecho a botín (la «etiqueta» de quién la atacó primero) o es de su grupo, está vivo, en el mismo mapa y a 40 casillas o menos: los mismos que se reparten la experiencia (04, R17). Nunca por encima de la cantidad pedida.
R13. **Recolectar:** cuenta los objetos de la plantilla en el inventario; si el personaje los vende o destruye, el contador baja. Los objetos de misión solo caen a quien tiene la misión activa y sin completar ese objetivo.
R14. **Entregar:** se completa al hablar con el PNJ de destino teniendo el objeto; el objeto se retira del inventario en la misma transacción que da la recompensa.
R15. **Explorar:** se completa cuando la posición del personaje, según el servidor, entra en el área del ancla (radio en casillas, por defecto 5).
R16. **Escoltar:** el PNJ sigue una ruta calculada por el servidor entre dos anclas. Se completa si llega vivo al final; falla si muere, si el personaje se aleja más de 30 casillas durante más de 30 s, o si se acaba el tiempo. Una misión fallida se puede abandonar y volver a coger.
R17. **Hablar** y **usar un objeto en un lugar:** el servidor comprueba distancia (3 casillas al PNJ; radio del ancla para el objeto) y que el objeto se tiene.
R18. Cada cambio de progreso se envía al jugador con `SMSG_QUESTUPDATE_PROGRESS` (misión, objetivo, valor actual, objetivo). Cuando todos los objetivos están cumplidos, `SMSG_QUESTUPDATE_COMPLETE`.
R19. **Tiempo límite:** si la misión tiene `time_limit_s`, al acabarse pasa a `failed` y se avisa con `SMSG_QUESTUPDATE_FAILED`. El tiempo corre también desconectado.
R20. **Compartir:** las misiones con la marca `shareable` se pueden ofrecer al grupo; cada miembro recibe la oferta solo si cumple R6 y está a 40 casillas o menos.

**Entregar y recompensas**
R21. Entregar exige estar a 3 casillas del PNJ de destino y tener todos los objetivos cumplidos según el servidor.
R22. Recompensas: experiencia, moneda, objetos fijos (hasta 4), un objeto a elegir entre varios (hasta 6), reputación (hasta 3 facciones) y, opcionalmente, un título o la siguiente misión de la cadena.
R23. La elección de recompensa es un índice que el servidor comprueba contra la plantilla; un índice fuera de rango se rechaza.
R24. Si el inventario no tiene sitio para todas las recompensas, la entrega se rechaza (`inventory_full`) y nada cambia.
R25. Entregar es una sola transacción: quitar objetos de misión, dar experiencia, moneda, objetos y reputación, y marcar la misión como entregada. Si algo falla, no se aplica nada.
R26. La experiencia de misión se calcula con la regla de [`04-experiencia-y-niveles.md`](04-experiencia-y-niveles.md): la de la plantilla, reducida al 80 %, 60 %, 40 %, 20 % y 10 % si el personaje supera el nivel de la misión en 6, 7, 8, 9 y 10 o más niveles. Las misiones no consumen experiencia descansada. Se envía con `SMSG_XP_GAINED` fuente `QUEST`.
R27. Una misión no repetible solo se entrega una vez por personaje, para siempre.

**Encargos de las Brechas (diarias)**
R28. En cada ciclo de batalla (6 horas), al abrirse la ventana de elección, el servidor genera para cada Brecha un conjunto de encargos según su dueño: si es de tu facción, encargos de **defensa** (reforzar, llevar suministros, limpiar criaturas cerca); si es enemiga y está en el frente, encargos de **asedio** (exploración, sabotaje de suministros, cazar criaturas del otro lado).
R29. La generación es determinista con la semilla `H(semilla_del_mundo, ciclo, brecha)` y plantillas de encargo en datos.
R30. Un personaje puede completar como máximo **2 encargos por ciclo** (configurable) en total. Se puede aceptar uno más solo si no ha llegado al máximo.
R31. Los encargos caducan al cerrarse el ciclo: los no entregados desaparecen del diario sin recompensa.
R32. Recompensa de un encargo: experiencia, moneda, reputación con la facción grande y **preparación** para la Brecha.
R33. **Preparación acotada:** cada encargo suma una cantidad fija de preparación a la Brecha en el siguiente ciclo, con un tope por Brecha y ciclo (por ejemplo, +10 % de su defensa o ataque base) y rendimientos decrecientes. El efecto exacto lo define `18-brechas-y-jcj.md`.
R34. Los encargos de una Brecha solo los ofrece un PNJ en un campamento junto a ella o en la capital (por decidir), y solo a personajes de nivel suficiente para la zona.

**Reputación**
R35. Cada personaje tiene un valor de reputación entero por facción. Al crearlo, se rellenan los valores iniciales según raza (tabla en datos).
R36. El nivel de reputación se calcula a partir del valor con los umbrales de `world.reputation_tier`; nunca se guarda aparte.
R37. La reputación tiene un tope inferior (-42 000) y superior (42 999). Por encima del tope no sube.
R38. **Contagio:** subir reputación con una capital da un 25 % (configurable) a las otras capitales de la misma facción. El contagio no se contagia otra vez.
R39. Las facciones grandes contrarias son fijas en Hostil y no se pueden cambiar con misiones.
R40. Cada cambio de reputación se envía con `SMSG_SET_FACTION_STANDING` y, al entrar, todas con `SMSG_INITIALIZE_FACTIONS`.
R41. Los efectos de la reputación (descuentos, recetas, monturas, misiones) se comprueban en el servidor al hacer la acción, no en el cliente.
R42. El jugador puede marcar una facción como «seguida» para verla en la barra; es solo una preferencia de interfaz.

## Datos

### `world` (contenido)
**`quest_template`**
| Campo | Tipo | Notas |
|---|---|---|
| `id` | u32 PK | |
| `kind` | enum | `normal`, `brecha_task`, `chain_start` |
| `quest_level` | i16 | -1 = nivel del personaje |
| `min_level` | u8 | |
| `allowed_races` | u16 | Máscara; 0 = todas las de la facción |
| `allowed_classes` | u16 | Máscara; 0 = todas |
| `faction_side` | enum | `seal`, `veil`, `any` |
| `starter_npc` | u32 | Plantilla de PNJ (o 0 si empieza con objeto) |
| `starter_item` | u32 | Objeto que inicia la misión |
| `ender_npc` | u32 | |
| `prev_quest_id` | u32 | 0 si no hay |
| `next_quest_id` | u32 | Se ofrece al entregar |
| `exclusive_group` | u32 | Misiones excluyentes entre sí |
| `required_rep_faction` | u16 | |
| `required_rep_min` | i32 | |
| `flags` | u32 | `shareable`, `stay_alive` (falla al morir), `auto_complete`, `hidden_rewards` |
| `repeat` | enum | `none`, `daily`, `brecha_cycle` |
| `time_limit_s` | u32 | 0 = sin límite |
| `reward_xp` | u32 | Base, antes de R26 |
| `reward_money` | u32 | |
| `reward_title_id` | u16 | |
| `title_key`, `details_key`, `objectives_key`, `progress_key`, `completion_key` | texto | Claves de texto en español |
| `anchor_set` | texto | Conjunto de anclas que usa (para R3) |
| `enabled` | bool | |

**`quest_objective`**
| Campo | Tipo | Notas |
|---|---|---|
| `quest_id` | u32 PK | |
| `index` | u8 PK | 0-3 |
| `type` | enum | `kill`, `collect`, `deliver`, `explore`, `escort`, `talk`, `use_item_at` |
| `target_template` | u32 | Criatura, objeto o PNJ según el tipo |
| `anchor_key` | texto | Para explorar, escoltar, usar en lugar |
| `anchor_radius` | u8 | Casillas |
| `count` | u16 | |
| `text_key` | texto | «Lobos de la tundra cazados» |

**`quest_reward_item`**: (`quest_id`, `kind` `fixed|choice`, `index`, `item_template`, `count`).
**`quest_reward_reputation`**: (`quest_id`, `faction_id`, `value`).
**`quest_start_item`**: objetos de misión que se dan al aceptar (`quest_id`, `item_template`, `count`).
**`brecha_task_template`**: (`id`, `role` `defense|siege`, `quest_template_id`, `weight`, `min_zone_level`, `preparation_value`).
**`world_anchor_rule`**: (`anchor_key`, `rule` `fixed_in_prefab|nearest_of_type|generated_poi`, `params`) para el generador.
**`reputation_faction`**: (`id`, `name_key`, `side`, `parent_id`, `spillover_pct`, `can_change` bool).
**`reputation_tier`**: (`tier`, `min_value`, `name_key`).
**`reputation_start`**: (`race_id`, `faction_id`, `value`).
La escala de experiencia por nivel está en los datos de [`04-experiencia-y-niveles.md`](04-experiencia-y-niveles.md); este sistema no la duplica.

### `characters` (estado)
**`character_quest`**
| Campo | Tipo | Notas |
|---|---|---|
| `character_guid` | u32 PK | |
| `quest_id` | u32 PK | |
| `status` | enum | `incomplete`, `complete`, `failed` |
| `accepted_at` | timestamp | |
| `expires_at` | timestamp nullable | Tiempo límite o fin de ciclo |
| `cycle_id` | u32 nullable | Solo encargos |
| `slot` | u8 | Posición en el diario |

**`character_quest_objective`**: (`character_guid`, `quest_id`, `index`, `progress` u16).
**`character_quest_rewarded`**: (`character_guid`, `quest_id`, `rewarded_at`).
**`character_quest_daily`**: (`character_guid`, `quest_id`, `completed_at`); se vacía en el reinicio diario.
**`character_brecha_task_count`**: (`character_guid`, `cycle_id`, `completed` u8) para R30.
**`character_reputation`**: (`character_guid`, `faction_id`, `standing` i32, `flags` u8 `visible|watched`).

**`brecha_task_offer`** (estado del ciclo): (`cycle_id`, `brecha_id`, `task_template_id`, `npc_spawn_id`). **`brecha_preparation`**: (`cycle_id`, `brecha_id`, `side`, `points`) que lee la resolución de la batalla.

## Mensajes cliente-servidor
| Opcode | Dirección | Estado de sesión | Contenido | Validación del servidor |
|---|---|---|---|---|
| `CMSG_QUESTGIVER_STATUS_QUERY` | cliente → servidor | `in_world` | `npc_guid` | PNJ visible para el personaje; ritmo |
| `SMSG_QUESTGIVER_STATUS` | servidor → cliente | — | `npc_guid`, `status` | — |
| `CMSG_QUESTGIVER_HELLO` | cliente → servidor | `in_world` | `npc_guid` | Distancia ≤ 3 casillas; vivo; PNJ no hostil |
| `SMSG_QUESTGIVER_QUEST_LIST` | servidor → cliente | — | `npc_guid`, lista (id, título, estado) filtrada por R6 | — |
| `CMSG_QUESTGIVER_QUERY_QUEST` | cliente → servidor | `in_world` | `npc_guid`, `quest_id` | El PNJ da o recibe esa misión; R6 |
| `SMSG_QUESTGIVER_QUEST_DETAILS` | servidor → cliente | — | Textos, objetivos, recompensas | — |
| `CMSG_QUESTGIVER_ACCEPT_QUEST` | cliente → servidor | `in_world` | `npc_guid`, `quest_id` | R6, R8, R9; encargos R30 |
| `CMSG_QUESTLOG_REMOVE_QUEST` | cliente → servidor | `in_world` | `slot` | La misión está en ese hueco; R11 |
| `SMSG_QUESTUPDATE_PROGRESS` | servidor → cliente | — | `quest_id`, `index`, `current`, `required` | — |
| `SMSG_QUESTUPDATE_COMPLETE` | servidor → cliente | — | `quest_id` | — |
| `SMSG_QUESTUPDATE_FAILED` | servidor → cliente | — | `quest_id`, `reason` (`timeout`, `escort_died`, `died`, `cycle_ended`) | — |
| `CMSG_QUESTGIVER_COMPLETE_QUEST` | cliente → servidor | `in_world` | `npc_guid`, `quest_id` | Es el PNJ de destino; distancia; R21 |
| `SMSG_QUESTGIVER_OFFER_REWARD` | servidor → cliente | — | Texto, recompensas fijas y a elegir | — |
| `CMSG_QUESTGIVER_CHOOSE_REWARD` | cliente → servidor | `in_world` | `npc_guid`, `quest_id`, `choice_index` | R21, R23, R24; transacción R25 |
| `SMSG_QUESTGIVER_QUEST_COMPLETE` | servidor → cliente | — | `quest_id`, xp, moneda, objetos, reputación | — |
| `CMSG_QUEST_SHARE` | cliente → servidor | `in_world` | `quest_id` | La tiene; `shareable`; en grupo; ritmo 1 cada 5 s |
| `SMSG_QUEST_SHARE_OFFER` | servidor → cliente | — | `quest_id`, `from_name` | — |
| `SMSG_QUEST_SHARE_RESULT` | servidor → cliente | — | `result` por miembro (`offered`, `not_eligible`, `too_far`, `log_full`, `already_has`) | — |
| `CMSG_QUEST_USE_ITEM_AT` | cliente → servidor | `in_world` | `quest_id`, `item_guid` | Objeto del personaje; posición del servidor dentro del radio del ancla |
| `SMSG_INITIALIZE_FACTIONS` | servidor → cliente | — | Lista de (facción, valor, marcas) visibles | — |
| `SMSG_SET_FACTION_STANDING` | servidor → cliente | — | `faction_id`, `standing`, `delta` | — |
| `CMSG_SET_WATCHED_FACTION` | cliente → servidor | `in_world` | `faction_id` | Facción visible para el personaje |
| `CMSG_BRECHA_TASKS_QUERY` | cliente → servidor | `in_world` | `npc_guid` | PNJ de encargos; distancia |
| `SMSG_BRECHA_TASKS` | servidor → cliente | — | Encargos disponibles, completados en el ciclo, máximo | — |

## Reglas de autoridad y anti-trampas
- **El cliente nunca dice que ha cumplido un objetivo.** Todo el progreso nace de eventos del servidor: muerte de criatura, cambio de inventario, posición validada, diálogo con PNJ a distancia.
- **Distancias con la posición del servidor** para aceptar, entregar, explorar y usar objetos. Un cliente que manda «estoy en el ancla» no consigue nada.
- **Entrega atómica** (R25): no se puede entregar dos veces enviando dos paquetes a la vez; la segunda encuentra la misión ya entregada.
- **Duplicar objetos de misión:** abandonar destruye los objetos dados al aceptar (R11); los objetos de misión no se pueden comerciar ni vender (marca del objeto).
- **Elección de recompensa** validada contra la plantilla (R23).
- **Granjeo de experiencia con misiones repetibles:** solo son repetibles las diarias y los encargos, con tope por ciclo (R30).
- **Encargos y equilibrio de la batalla:** tope de preparación por Brecha y ciclo (R33), para que horas de juego no decidan la batalla.
- **Compartir sin estar cerca:** distancia de 40 casillas (R20).
- **Robo de muertes:** el progreso de matar sigue la etiqueta de botín del sistema de combate.

## Observabilidad
Sin nombres ni textos.

**Eventos anchos:**
- `quest.accepted`: `quest_id`, `char_level`, `quest_level`, `log_count`.
- `quest.completed` (entregada): `quest_id`, `duration_s` (desde aceptar), `char_level`, `xp`, `money`, `choice_index`.
- `quest.abandoned`: `quest_id`, `progress_pct`, `age_s`.
- `quest.failed`: `quest_id`, `reason`.
- `quest.anchor_unresolved`: `quest_id`, `anchor_key`, `region_id`, `seed_version`.
- `quest.template_invalid`: `quest_id`, `problem`.
- `brecha_task.completed`: `brecha_id`, `role`, `cycle_id`, `preparation_added`, `capped` bool.
- `reputation.changed`: `faction_id`, `delta`, `source` (`quest`, `kill`, `battle`, `spillover`, `gm`), `tier_changed` bool.

**Métricas:**
- Embudo por misión: aceptadas, completadas, abandonadas (para encontrar misiones rotas o aburridas).
- `quest_completion_duration_s` (histograma por misión).
- `brecha_tasks_per_cycle`, `brecha_preparation_points{brecha,side}`, porcentaje de encargos con tope alcanzado.
- Distribución de niveles de reputación por facción.
- `money_created_total{source="quest"}` para la economía.

## Casos de prueba
**Normales**
1. Una misión de matar 8 lobos: cada muerte suma; la novena no pasa de 8/8; al llegar a 8, `complete`.
2. Recolectar 5 hierbas teniendo 2 en el inventario: empieza en 2/5. Vender una baja a 1/5.
3. Entregar una carta: el objeto desaparece y llega la recompensa en la misma operación.
4. Explorar: entrar en el radio del ancla completa el objetivo; quedarse a 0,1 casillas fuera del radio, no.
5. Escolta: el PNJ llega vivo → completa; el PNJ muere → `failed`.
6. Cadena: entregar la misión 1 ofrece la 2; la 3 no se ofrece sin haber entregado la 2.
7. Grupo excluyente: entregar A impide coger B.
8. Reputación: +250 con Hondaveta da +62 (25 %, redondeo hacia abajo) a las otras capitales del Sello y no se contagia más.

**Límites**
9. Diario con 20 misiones: aceptar otra da `log_full`.
10. Recompensa a elegir con índice 6 de 6 opciones (0-5): rechazado.
11. Inventario lleno al entregar: `inventory_full` y nada cambia (ni experiencia ni misión).
12. Misión con tiempo límite de 10 minutos: a los 10 minutos, desconectado, pasa a `failed`.
13. Tercer encargo de las Brechas en el mismo ciclo: rechazado; en el ciclo siguiente se puede.
14. Encargos al cerrarse el ciclo: desaparecen del diario.
15. Reputación en 42 999: una recompensa más no la sube.
16. Personaje 10 niveles por encima de la misión: experiencia según la tabla de escala.

**Abusos**
17. Dos `CMSG_QUESTGIVER_CHOOSE_REWARD` seguidos: la recompensa se da una vez.
18. Aceptar o entregar desde 10 casillas del PNJ: rechazado.
19. `CMSG_QUEST_USE_ITEM_AT` con el personaje fuera del radio del ancla: rechazado aunque el cliente diga lo contrario.
20. Abandonar y volver a coger una misión que dio un objeto valioso al aceptarla: el objeto se destruye al abandonar y se vuelve a dar al aceptar; nunca hay dos.
21. Una semilla en la que no existe una mina abandonada: la misión que la necesita queda desactivada y no se ofrece.
22. Muchos jugadores hacen encargos de una misma Brecha: la preparación se queda en el tope del ciclo.

## Preguntas abiertas
1. **¿Los encargos de las Brechas deben influir en la batalla?** Propuesta: sí, con un tope bajo (preparación). Alternativa: solo dan experiencia, moneda y reputación, y la batalla depende solo de quién se apunta.
2. **Máximo de encargos por ciclo:** ¿2 por ciclo (hasta 8 al día si alguien juega a todas horas) o un máximo diario (por ejemplo, 4) para no premiar estar despierto de madrugada?
3. **Facciones neutrales:** ¿quieres alguna? Ideas: cartógrafos que estudian las islas, barqueros entre continentes, una orden que estudia el Velo sin tomar partido.
4. **Nombres de los niveles de reputación:** Proscrito, Hostil, Receloso, Neutral, Amigo, Honrado, Juramentado y Leyenda. ¿Te gustan?
5. **Diario:** ¿20 misiones (WoW clásico) o 25?
6. **¿Misiones de matar jugadores?** Las he dejado fuera para no fomentar el acoso a jugadores de bajo nivel. ¿De acuerdo?
7. **¿Dónde se recogen los encargos?** ¿Junto a cada Brecha (obliga a viajar) o también en la capital (mejor para quien juega poco)?
8. **Contenido escrito por la comunidad:** ¿quieres que la comunidad proponga misiones (vídeo 9 de ODD)? Haría falta un formato de datos revisable y moderación de los textos.

## Fuentes
- [AzerothCore wiki: quest_template (tipos, marcas, objetivos, recompensas, razas permitidas)](https://www.azerothcore.org/wiki/quest_template)
- [AzerothCore wiki: quest_template_addon (misión previa, siguiente, requisitos de reputación)](https://azerothcore.org/wiki/quest_template_addon)
- [AzerothCore wiki: character_queststatus](https://azerothcore.org/wiki/character_queststatus)
- [AzerothCore wiki: character_queststatus_rewarded](https://azerothcore.org/wiki/character_queststatus_rewarded)
- [AzerothCore wiki: character_queststatus_weekly](https://azerothcore.org/wiki/character_queststatus_weekly)
- [AzerothCore wiki: character_reputation (valor y marcas)](https://azerothcore.org/wiki/character_reputation)
- [TrinityCore wiki: quest_template](https://trinitycore.atlassian.net/wiki/display/tc/quest_template)
- [wow_messages (gtker): SMSG_QUESTGIVER_QUEST_COMPLETE](https://gtker.github.io/wow_messages/docs/smsg_questgiver_quest_complete.html)
- [Foros de Blizzard: límite del diario (20 en clásico, 25 en TBC)](https://us.forums.blizzard.com/en/wow/t/why-is-there-even-a-quest-log-limit/1818860)
- [Foros de Blizzard: límite de misiones diarias](https://eu.forums.blizzard.com/en/wow/t/daily-quest-limit/76469)
