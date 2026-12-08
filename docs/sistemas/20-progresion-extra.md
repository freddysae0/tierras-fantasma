# Progresión extra: logros, títulos, temporadas, instancias y eventos

> **Estado:** implementado (v0.1). · **Versión del juego:** v0.1 (logros, títulos, estadísticas y clasificaciones por temporada); más adelante ( eventos de mundo después; mazmorras e instancias al final) · **Depende de:** personajes (`02-personajes.md`), experiencia (`04-experiencia-y-niveles.md`), combate (`05-combate.md`), criaturas (`08-criaturas-y-pnj.md`), botín (`12-botin.md`), profesiones (`13-profesiones-y-fabricacion.md`), chat (`14-chat.md`), social (`15-social-grupos-y-hermandades.md`), misiones y reputación (`16-misiones-y-reputacion.md`), mundo (`17-mundo-zonas-y-viaje.md`), Brechas y JcJ (`18-brechas-y-jcj.md`), GM y moderación (`19-gm-y-moderacion.md`)

## Qué es
Lo que da metas a largo plazo además de subir de nivel: **logros** (hazañas que se apuntan y dan puntos), **títulos** que se muestran junto al nombre, **clasificaciones por temporada** (por facción y general, como dice `idea.md`), **mazmorras e instancias** (copias privadas de un lugar para un grupo, para más adelante) y **eventos de mundo** (fiestas del calendario y sucesos ligados a las Brechas). Nada de esto da poder de combate importante: da reconocimiento, aspecto y motivos para volver.

## Cómo lo hace WoW (y sus emuladores)
- **Logros (WotLK):** cada logro tiene criterios (`Achievement.dbc`, `Achievement_Criteria.dbc`): matar X criaturas, completar Y misiones, explorar zonas, llegar a un nivel, ganar campos de batalla… El servidor cuenta el progreso de cada criterio (`character_achievement_progress`: personaje, criterio, contador, fecha) y apunta los logros conseguidos (`character_achievement`: personaje, logro, fecha). Hay logros de «primero del reino» que solo consigue una persona.
- **Títulos:** se ganan con logros, rangos de JcJ o eventos. El personaje guarda los títulos conocidos en una máscara de bits (`knownTitles`) y el elegido en `chosenTitle`. Los rangos de JcJ clásicos daban título propio por facción.
- **Clasificaciones:** WoW clásico no tenía clasificaciones públicas salvo el puesto semanal de honor; desde TBC, las arenas tienen temporadas con recompensas al final.
- **Instancias:** mazmorras y bandas son mapas que se copian por grupo. Cada copia tiene su id; el personaje queda **ligado** a una copia de banda hasta el reinicio semanal (`character_instance`, `instance`, `instance_reset`). Límite de entradas por hora para frenar el granjeo.
- **Eventos de mundo:** la tabla `game_event` define cada evento con inicio, duración y cada cuánto se repite; otras tablas ligan criaturas, objetos y misiones a eventos (`game_event_creature`, `game_event_gameobject`, `game_event_seasonal_questrelation`). Las misiones de temporada se vacían al acabar (`character_queststatus_seasonal`).

> Solo para aprender: no se copia código de los emuladores (GPL/AGPL).

## Decisiones para Tierras Fantasma
**Distancias:** el movimiento es libre (decisión del 2026-12-08); las distancias se miden entre las posiciones continuas que simula el servidor, con la casilla de 32 × 32 px como unidad.

1. **Logros como en WotLK:** logros con criterios en datos, contadores en el servidor y fecha de consecución. Categorías: exploración, misiones, profesiones, Brechas, JcJ, reputación, eventos, hazañas.
2. **Logros por personaje** (como en WotLK). Algunos de **cuenta** solo para cosas de aspecto (por decidir).
3. **Primeros del reino** con cuidado: solo para cosas que no premian jugar sin parar (por ejemplo, «primera Brecha cerrada por el Sello en la temporada» se da a todos los participantes de esa batalla, no a uno).
4. **Títulos en una tabla** (no una máscara de bits): más legible y sin límite de 192 títulos. Prefijo o sufijo: «Escudero Aldara», «Aldara, la Cartógrafa». Los títulos tienen forma masculina y femenina.
5. **Temporadas** de 8 semanas (propuesta) con clasificaciones calculadas por el servidor cada hora: por facción y general. Al final, recompensas **solo de aspecto** (títulos, estandartes, tintes) y el honor de temporada a cero (`18-brechas-y-jcj.md`).
6. **Privacidad en las clasificaciones:** con menores en la comunidad, cada jugador puede **ocultarse** de las clasificaciones públicas (fuera del juego). Dentro del juego aparecen los nombres de personaje (ya visibles al jugar) salvo que se oculte también.
7. **Mazmorras generadas por semilla (más adelante):** cada mazmorra es un mapa instanciado cuya planta sale de `H(semilla_del_mundo, mazmorra, semana)`. La misma semana, el mismo trazado para todos (se puede compartir y comparar), y cambia cada semana.
8. **Eventos de mundo por datos,** con fiestas reales del calendario medieval y del folclore que encaja con el lore del Velo: **Samhain / Noche de Difuntos** (31 de octubre, cuando el Velo es más fino según la tradición celta), **Noche de San Juan** (hogueras del solsticio), **Carnaval** y **ferias de mercaderes**. Más **eventos de Brecha**: si una facción controla una Brecha muchos ciclos seguidos, ocurre algo en su región (una **Marea del Velo** de criaturas o una **Procesión del Sello**).
9. **Fuera:** bandas grandes, buscador de grupo automático entre reinos, logros que se compran, recompensas de temporada con poder.

## Decisiones de la implementación (v0.1)
Tomadas al implementar (`odd/tasks/sistema-20-progresion.md`, carpeta `server/src/game/systems/s20_progression/`):
- **Datos** en `server/data/s20_progression/`: `achievements.json` (categorías, logros y sus criterios), `titles.json` y `seasons.json` (temporadas y sus recompensas). Textos en español directamente en los datos.
- **Criterios:** los de R2 más `deaths`. `target_id` 0 = cualquiera. `reputation_tier` compara con el valor de reputación (9000 = Honorable). `event_participate` se acepta en datos pero nada lo alimenta hasta la v0.2.
- **Estadísticas por personaje** (`character_stat`, `CMSG_STATISTICS_QUERY` / `SMSG_STATISTICS`): criaturas muertas, muertes, misiones, regiones, fabricación, recolección, batallas, victorias, Brechas arrebatadas, muertes honorables, puntos de logro y honor ganado. Sirven también para R7.
- **Batallas:** al publicarse `BreachBattleResolved`, el 20 lee en lote `battle_participant_result` del 18 (solo `eligible = 1`). Los participantes desconectados suman en sus estadísticas y sus criterios se recuperan al entrar (R7).
- **Clasificaciones:** el 20 lleva sus propios contadores de temporada (`character_season_stat`) a partir de eventos: honor (`HonorableKill` y honor de batalla), victorias, puntos de logro y regiones. El lote quita las cuentas con nivel de acceso ≥ 1 y las baneadas o suspendidas (tablas del 01) y guarda la foto en `leaderboard_snapshot`; páginas de 25 filas. Un personaje oculto conserva el puesto que tendría, sin desplazar a nadie, y solo él lo ve.
- **Cierre de temporada:** clasificación final en `season_final`, recompensas por puesto de la clasificación general con `season_reward_delivery` como llave de idempotencia; los objetos van por el correo del sistema del 11.
- **Opcodes** (`shared/protocol/opcodes/20-progression.json`): `CMSG_SET_TITLE` sustituye a `CMSG_SET_ACTIVE_TITLE`; `SMSG_ALL_ACHIEVEMENTS` es la lista al entrar y la respuesta a `CMSG_ACHIEVEMENT_LIST_QUERY` (sustituye a `SMSG_ACHIEVEMENT_LIST`); además `SMSG_SET_TITLE_RESULT`, `SMSG_TITLE_CHANGED`, `SMSG_KNOWN_TITLES`, `SMSG_TITLE_LOST` y `SMSG_PRIVACY`.
- **Privacidad:** `hide_public` empieza a 1 para todos y nadie puede quitárselo hasta que el mundo sepa qué cuentas son protegidas (01).
- **GM:** `.title grant|revoke <personaje> <id> [motivo]` (permiso `title.manage`, nivel 2); retirar exige motivo y queda en la auditoría del 01.

## Requisitos

**Logros**
R1. Cada logro está en `world.achievement` con categoría, puntos, facción (`seal`, `veil`, `any`), si es oculto hasta conseguirlo, título o recompensa de aspecto opcional, y sus criterios en `world.achievement_criteria`.
R2. Tipos de criterio iniciales: `kill_creature` (plantilla o familia), `complete_quest` (una o un número), `discover_region` (una o un número), `reach_level`, `profession_skill`, `craft_item`, `gather_count`, `battle_participate`, `battle_win`, `brecha_flip`, `honorable_kills`, `reputation_tier`, `event_participate`, `achievement_points`. Cada tipo se alimenta de eventos internos del servidor que ya existen en otros sistemas.
R3. El progreso de cada criterio lo cuenta el servidor y se guarda en `character_achievement_progress`. El cliente nunca envía progreso.
R4. Al cumplirse todos los criterios (o los que pida el logro), se apunta el logro con fecha en la misma transacción que la recompensa (título, objeto de aspecto por correo del sistema).
R5. Un logro solo se consigue una vez por personaje.
R6. Al conseguir un logro, el servidor avisa al jugador (`SMSG_ACHIEVEMENT_EARNED`) y, si el logro está marcado como anunciable, a su hermandad y a quienes estén a 20 casillas.
R7. Los logros añadidos más tarde se evalúan con los datos ya guardados cuando sea posible (por ejemplo, regiones descubiertas o nivel), al entrar el personaje en el mundo; los que dependen de contadores no guardados empiezan en cero.
R8. La actualización de contadores no puede costar más de un presupuesto fijo por evento: cada evento consulta solo los criterios de su tipo (índice por tipo y objetivo), nunca todos los logros.
R9. Un logro de «primero» de reino o de temporada se concede dentro de la transacción del suceso que lo causa (por ejemplo, la batalla), a todos los que cumplen en ese suceso.

**Títulos**
R10. Los títulos están en `world.title` con texto masculino y femenino, posición (prefijo o sufijo) y origen (`achievement`, `pvp_rank`, `event`, `reputation`, `gm`).
R11. El personaje guarda sus títulos en `character_title` y el elegido en `character_active_title`. Solo puede elegir uno que tenga.
R12. El título elegido se envía a quien ve al personaje y se muestra en el chat junto al nombre si el jugador lo activa.
R13. Los títulos de rango de JcJ se conservan aunque termine la temporada (`18-brechas-y-jcj.md` R36).
R14. Un GM puede retirar un título concedido por error, con motivo y auditoría (`19-gm-y-moderacion.md`).

**Temporadas y clasificaciones**
R15. Una temporada tiene id, fecha de inicio y fin (en datos) y las clasificaciones que se calculan.
R16. Clasificaciones iniciales: honor de temporada, batallas ganadas, puntos de logro conseguidos en la temporada y regiones descubiertas en la temporada. Cada una por facción y general.
R17. El servidor calcula las clasificaciones cada hora (configurable) fuera del tick, en una tabla de foto; las consultas del cliente leen la foto, nunca calculan en directo.
R18. Quedan fuera de las clasificaciones: cuentas de nivel 1 o más, cuentas baneadas o suspendidas en el momento del cálculo y personajes que han elegido ocultarse.
R19. Al terminar la temporada, el servidor guarda la clasificación final, entrega las recompensas de aspecto por correo del sistema en una transacción idempotente (clave única por temporada y personaje) y abre la siguiente.
R20. La opción «ocultarme de las clasificaciones» tiene dos niveles: fuera del juego (por defecto, oculto para cuentas protegidas) y dentro del juego.
R21. Las clasificaciones se publican con el nombre del personaje, su facción, raza, clase y valor; nunca con datos de la cuenta.

**Mazmorras e instancias (más adelante)**
R22. Una mazmorra es una plantilla (`world.dungeon_template`) con tamaño de grupo (5), nivel, entrada (ancla en el mundo, `17-mundo-zonas-y-viaje.md`) y reglas de generación.
R23. Al entrar un grupo por la entrada, el servidor crea una copia (instancia) con su propio mapa y su hilo de actualización, o reutiliza la copia ya creada por ese grupo.
R24. La planta de la mazmorra se genera con `H(semilla_del_mundo, dungeon_id, semana)`; misma semana, misma planta.
R25. Un personaje puede entrar como mucho en 5 copias nuevas por hora (como el límite de WoW) para frenar el granjeo.
R26. Las copias vacías se destruyen a los 30 minutos (configurable); el progreso de una copia (jefes muertos) dura hasta que se destruye.
R27. Número máximo de copias simultáneas por servidor configurable; si se alcanza, el grupo espera en cola en la entrada.
R28. El botín de jefe sigue `12-botin.md`; las bandas y las ligaduras semanales a copias se especificarán cuando haya contenido de banda.

**Eventos de mundo**
R29. Un evento está en `world.world_event` con inicio, duración, repetición (anual, mensual, cada N ciclos de batalla o por condición) y lo que activa: criaturas, PNJ, misiones de temporada, objetos de vendedor, decoración del mapa y un bonus pequeño.
R30. El servidor activa y desactiva los eventos solo, según la hora del servidor; un administrador puede forzar inicio o fin con un comando auditado.
R31. Las misiones de un evento son repetibles solo durante el evento; al acabar, se quitan del diario sin recompensa.
R32. **Eventos de Brecha:** si una facción controla la misma Brecha durante 8 ciclos seguidos (configurable), en el ciclo siguiente se activa un evento en su región (Marea del Velo o Procesión del Sello) con criaturas y misiones propias. Se decide en la transacción de la batalla y se anuncia en la crónica.
R33. Los eventos se ven en un calendario del juego con su próxima fecha (`SMSG_WORLD_EVENT_LIST`).
R34. Ningún evento da equipo con poder superior al que se consigue fuera de eventos.

## Datos

### `world` (contenido)
**`achievement`**: (`id`, `category_id`, `name_key`, `description_key`, `points` u8, `faction_side`, `hidden` bool, `announce` bool, `is_first` bool, `reward_title_id`, `reward_item_template`, `criteria_required` u8 (0 = todos)).
**`achievement_category`**: (`id`, `parent_id`, `name_key`, `order`).
**`achievement_criteria`**: (`id`, `achievement_id`, `type`, `target_id`, `count` u32, `description_key`).
**`title`**: (`id`, `text_male_key`, `text_female_key`, `position` `prefix|suffix`, `source`).
**`season`**: (`season_id`, `starts_at`, `ends_at`, `name_key`).
**`season_reward`**: (`season_id`, `board`, `rank_from`, `rank_to`, `reward_title_id`, `reward_item_template`).
**`dungeon_template`**: (`id`, `name_key`, `group_size`, `min_level`, `max_level`, `entrance_anchor`, `generator_params`, `boss_set_ref`).
**`world_event`**: (`id`, `name_key`, `kind` `calendar|brecha|manual`, `start_rule` (fecha, regla anual o condición), `duration_minutes`, `repeat_rule`, `bonus_ref`, `announce_key`).
**`world_event_spawn`**: (`event_id`, `spawn_rule`, `template_id`, `count`).
**`world_event_quest`**: (`event_id`, `quest_id`).

### `characters` (estado)
**`character_achievement`**: (`character_guid`, `achievement_id`, `earned_at`, `season_id`).
**`character_achievement_progress`**: (`character_guid`, `criteria_id`, `counter` u32, `updated_at`).
**`realm_first`**: (`achievement_id` PK, `earned_at`, `battle_id` nullable) para no repetir «primeros».
**`character_title`**: (`character_guid`, `title_id`, `earned_at`, `source_ref`).
**`character_active_title`**: (`character_guid` PK, `title_id` nullable, `show_in_chat` bool).
**`character_privacy`**: (`character_guid` PK, `hide_from_public_boards` bool, `hide_from_ingame_boards` bool).
**`leaderboard_snapshot`**: (`season_id`, `board`, `faction_side` nullable, `rank`, `character_guid`, `value`, `computed_at`).
**`season_final`**: (`season_id`, `board`, `faction_side`, `rank`, `character_guid`, `value`).
**`season_reward_delivery`**: (`season_id`, `character_guid`, `reward_index`) con clave única (R19).
**`instance`** (más adelante): (`instance_id`, `dungeon_id`, `week`, `seed`, `created_at`, `owner_group_id`, `bosses_killed_mask`, `expires_at`).
**`character_instance_entry`**: (`character_guid`, `instance_id`, `entered_at`) para R25.
**`world_event_state`**: (`event_id`, `active` bool, `started_at`, `ends_at`, `trigger_ref`).
**`brecha_hold_streak`**: (`brecha_id` PK, `owner_side`, `cycles_held`) para R32.

## Mensajes cliente-servidor
| Opcode | Dirección | Estado de sesión | Contenido | Validación del servidor |
|---|---|---|---|---|
| `CMSG_ACHIEVEMENT_LIST_QUERY` | cliente → servidor | `in_world` | `character_guid` (propio u otro que ve) | Si es otro: visible a ≤ 20 casillas o del mismo grupo/hermandad; ritmo 1 cada 5 s |
| `SMSG_ACHIEVEMENT_LIST` | servidor → cliente | — | Logros conseguidos con fecha; si es el propio, progreso de criterios | — |
| `SMSG_ACHIEVEMENT_EARNED` | servidor → cliente | — | `character_guid`, `name`, `achievement_id` | — |
| `SMSG_CRITERIA_UPDATE` | servidor → cliente | — | `criteria_id`, `counter` (solo al dueño, agrupado como mucho 1 vez por segundo) | — |
| `CMSG_SET_ACTIVE_TITLE` | cliente → servidor | `in_world` | `title_id` o 0, `show_in_chat` | Lo tiene (R11); ritmo 1 cada 5 s |
| `SMSG_TITLE_EARNED` | servidor → cliente | — | `title_id` | — |
| `CMSG_LEADERBOARD_QUERY` | cliente → servidor | `in_world` | `board`, `faction_side`, `page` | Tablero existe; página ≤ 10; ritmo 1 cada 3 s |
| `SMSG_LEADERBOARD` | servidor → cliente | — | Filas de la foto (puesto, nombre, facción, raza, clase, valor), `computed_at`, puesto propio | — |
| `CMSG_SET_PRIVACY` | cliente → servidor | `in_world` | `hide_public`, `hide_ingame` | Cuentas protegidas no pueden quitar `hide_public` (R20) |
| `CMSG_WORLD_EVENT_LIST_QUERY` | cliente → servidor | `in_world` | — | Ritmo |
| `SMSG_WORLD_EVENT_LIST` | servidor → cliente | — | Eventos activos y próximos con fecha UTC | — |
| `SMSG_WORLD_EVENT_STARTED` / `SMSG_WORLD_EVENT_ENDED` | servidor → cliente | — | `event_id`, región si aplica | — |
| `CMSG_INSTANCE_ENTER` (más adelante) | cliente → servidor | `in_world` | `entrance_id` | En la entrada (distancia del servidor); en grupo; nivel; R25; R27 |
| `SMSG_INSTANCE_RESULT` | servidor → cliente | — | `result` (`ok`, `queued`, `too_many_instances`, `level`, `not_in_group`) | — |

## Reglas de autoridad y anti-trampas
- **El progreso nace de eventos del servidor** (R3): matar, descubrir, ganar una batalla. El cliente no puede «reclamar» un logro.
- **Clasificaciones sin cálculo en directo** (R17): no se pueden usar para tumbar el servidor con consultas.
- **Inflar clasificaciones:** el honor ya tiene rendimientos decrecientes y detección de intercambio de muertes (`18-brechas-y-jcj.md`); las batallas ganadas cuentan por participación validada; los GM y sancionados quedan fuera (R18).
- **Logros con cuentas múltiples** (por ejemplo, matarse entre dos cuentas propias para un logro de JcJ): los criterios de JcJ usan solo muertes honorables (que ya excluyen esos casos).
- **Granjeo de instancias:** límite de copias por hora (R25) y semilla semanal (R24).
- **Eventos sin poder** (R34) y recompensas de temporada solo de aspecto (decisión 5): el que juega 30 minutos no queda atrás.
- **Privacidad:** ocultarse de las clasificaciones (R20) y cuentas protegidas ocultas fuera del juego por defecto.

## Observabilidad
Sin nombres de personajes.

**Eventos anchos:**
- `achievement.earned`: `achievement_id`, `char_level`, `days_since_creation`.
- `achievement.backfill`: `achievements_granted`, `duration_ms`.
- `leaderboard.computed`: `season_id`, `board`, `rows`, `excluded`, `duration_ms`.
- `season.closed`: `season_id`, `rewards_delivered`, `duration_ms`.
- `world_event.state`: `event_id`, `active`, `trigger` (`calendar`, `brecha`, `manual`).
- `instance.created` / `instance.destroyed`: `dungeon_id`, `group_size`, `lifetime_s`, `bosses_killed`.

**Métricas:**
- `achievements_earned_total{category}`, porcentaje de personajes con cada logro (para encontrar logros imposibles o triviales).
- `achievement_counter_updates_per_event` (presupuesto R8).
- `leaderboard_compute_ms`, `players_hidden_from_boards_ratio`.
- `instances_active`, `instance_queue_length`.
- Participación en eventos (`event_participants{event_id}`).

## Casos de prueba
**Normales**
1. Un logro «Descubre 10 regiones»: el contador sube con cada región y al llegar a 10 se apunta con fecha y título.
2. Un logro nuevo de nivel añadido después: al entrar, un personaje de nivel 20 lo recibe sin hacer nada.
3. Elegir un título que se tiene: aparece a los cercanos. Elegir uno que no se tiene: rechazado.
4. Clasificación de honor: tras el cálculo de la hora, la foto refleja el honor de temporada.
5. Fin de temporada: clasificación final guardada, recompensas por correo, honor de temporada a cero.
6. Noche de Difuntos: el 31 de octubre a la hora configurada se activan sus PNJ y misiones; al acabar, desaparecen y sus misiones salen del diario.
7. Una facción controla una Brecha 8 ciclos seguidos: en el ciclo 9 empieza el evento de su región y la crónica lo anuncia.

**Límites**
8. Logro de una vez: cumplir sus criterios otra vez no lo vuelve a dar.
9. Personaje oculto de las clasificaciones: no aparece en la foto; su puesto propio se le muestra solo a él.
10. Sexta copia nueva de mazmorra en una hora: `too_many_instances`.
11. Misma mazmorra la misma semana: misma planta; la semana siguiente, otra.

**Abusos**
12. Un cliente envía un `SMSG_` de logro falso al servidor o un opcode de progreso inexistente: descartado.
13. Cerrar la temporada dos veces (caída a mitad): cada personaje recibe sus recompensas una sola vez.
14. Una cuenta GM con mucho honor: no aparece en las clasificaciones.
15. Cuenta protegida intenta aparecer en las clasificaciones públicas: rechazado.
16. Un evento de Brecha no se activa si la racha se rompe en el ciclo 7.

## Preguntas abiertas
1. **Orden de llegada:** ¿qué va primero «más adelante»: logros y títulos, temporadas, eventos o mazmorras? Propuesta: logros y títulos → temporadas → eventos → mazmorras.
2. **Duración de la temporada:** ¿8 semanas? Podría ir ligada a los bloques del curso de YouTube.
3. **Logros de cuenta:** ¿algunos logros (de aspecto) compartidos entre los personajes de la cuenta, o todo por personaje como en WotLK?
4. **Clasificaciones públicas fuera del juego:** ¿quieres una web o un vídeo con las clasificaciones? Si sí, ¿con nombres de personaje y con qué consentimiento?
5. **Eventos del calendario:** ¿Noche de Difuntos (Samhain), San Juan, Carnaval y ferias? ¿Alguno más ligado a España y Latinoamérica (por ejemplo, Día de Muertos el 1 y 2 de noviembre, que encaja con los no muertos)?
6. **Mazmorras por semilla semanal:** ¿te gusta que cambien cada semana, o prefieres mazmorras fijas diseñadas a mano como las de WoW?
7. **«Primeros del reino»:** ¿los quieres? Premian a quien juega más horas, salvo que se den por batalla a todos los participantes, como se propone.

## Fuentes
- [AzerothCore wiki: character_achievement_progress](https://www.azerothcore.org/wiki/character_achievement_progress)
- [AzerothCore wiki: character_achievement](https://www.azerothcore.org/wiki/character_achievement)
- [AzerothCore wiki: characters (knownTitles, chosenTitle)](https://www.azerothcore.org/wiki/characters)
- [AzerothCore wiki: game_event](https://www.azerothcore.org/wiki/game_event)
- [AzerothCore wiki: character_queststatus_seasonal](https://www.azerothcore.org/wiki/character_queststatus_seasonal)
- [AzerothCore wiki: character_instance](https://www.azerothcore.org/wiki/character_instance)
- [Warcraft Wiki: Honor system (Classic) (títulos de rango por facción)](https://warcraft.wiki.gg/wiki/Honor_system_(Classic))
