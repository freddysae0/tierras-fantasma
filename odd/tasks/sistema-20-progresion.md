# Sistema 20 · Progresión extra (v0.1)
Logros con criterios en datos, títulos, estadísticas por personaje y clasificaciones por temporada calculadas por lotes (spec [`docs/sistemas/20-progresion-extra.md`](../../docs/sistemas/20-progresion-extra.md)). Quedan fuera (v0.2 y v0.3): eventos de mundo, mazmorras e instancias, recompensas de objeto por correo, clasificaciones públicas fuera del juego y logros de cuenta.
Rama: `worktree-agent-acf7786c178ccd27d` (desde `feature/esqueleto-del-servidor`) · Runner de tests: `powershell -ExecutionPolicy Bypass -File tools/server.ps1 test` (solo este sistema: `server/build/bin/tf_tests.exe s20_`)

## Specs
S1. Logros por datos: "logros por eventos y estadísticas por personaje". Definiciones en `server/data/s20_progression/` (categorías, logros con criterios, títulos y temporadas; textos en español). Los criterios se alimentan solo de eventos del servidor (R2, R3) y cada evento consulta solo los criterios de su tipo y objetivo (R8).
    Aceptación: matar, descubrir, completar misiones, fabricar, recolectar, subir de nivel, reputación, habilidad de profesión, batallas de Brecha y muertes honorables suben sus contadores; al cumplirse, el logro se apunta una sola vez con fecha (R4, R5). Comprobación: `tf_tests s20_achievement`.
S2. Avisos: `SMSG_ACHIEVEMENT_EARNED` al jugador y, si el logro es anunciable, a quienes estén a 20 casillas y a su hermandad (R6). `SMSG_ALL_ACHIEVEMENTS` al entrar en el mundo, `SMSG_CRITERIA_UPDATE` agrupado como mucho una vez por segundo, `CMSG_ACHIEVEMENT_LIST_QUERY` para ver los de otro (≤ 20 casillas, mismo grupo o hermandad; ritmo 1 cada 5 s).
    Comprobación: `tf_tests s20_messages`.
S3. Logros añadidos después (R7): al entrar se evalúan con lo ya guardado (nivel, estadísticas, reputación, misiones completadas, habilidad de profesión).
    Comprobación: `tf_tests s20_backfill`.
S4. Primeros del reino (R9): un logro `is_first` se da a todos los que lo cumplen en el mismo suceso (la misma batalla) y a nadie más después.
    Comprobación: `tf_tests s20_realm_first`.
S5. Títulos (R10-R13): recompensa de logros, de temporadas o de otros sistemas (`IProgression::grant_title`). `CMSG_SET_TITLE` solo acepta uno que se tenga (o 0) con ritmo 1 cada 5 s; el cambio se envía a los cercanos (`SMSG_TITLE_CHANGED`). Un GM puede conceder y retirar títulos con motivo y auditoría (R14).
    Comprobación: `tf_tests s20_title`.
S6. Estadísticas por personaje (criaturas, muertes, misiones, regiones, fabricación, recolección, batallas, victorias, Brechas cambiadas, muertes honorables, puntos de logro) con `CMSG_STATISTICS_QUERY` / `SMSG_STATISTICS`.
    Comprobación: `tf_tests s20_statistics`.
S7. Clasificaciones por temporada (R15-R18, R21): honor de temporada, batallas ganadas, puntos de logro y regiones descubiertas, por facción y general. "se calculan por lotes, sin bloquear el tic (world.characters_db().post)" cada hora (configurable) en una foto; `CMSG_LEADERBOARD_QUERY` lee la foto (página ≤ 10, ritmo 1 cada 3 s). Fuera: cuentas GM, personajes ocultos (que sí ven su propio puesto) y borrados.
    Comprobación: `tf_tests s20_leaderboard`.
S8. Privacidad (R20): `CMSG_SET_PRIVACY` con ocultarse dentro y fuera del juego; fuera del juego oculto por defecto.
    Comprobación: `tf_tests s20_privacy`.
S9. Cierre de temporada (R19): clasificación final guardada y títulos de recompensa entregados una sola vez aunque se repita el cierre.
    Comprobación: `tf_tests s20_season_close`.
S10. Persistencia: `CharacterPart` con tablas propias (`characters/20_001_progression.sql`); guardar y cargar conserva logros, progreso, títulos, estadísticas y privacidad.
    Comprobación: `tf_tests s20_persistence`.
S11. Observabilidad sin nombres: `achievement.earned`, `achievement.backfill`, `leaderboard.computed`, `season.closed`; métricas `achievements_earned_total`, `achievement_counter_updates_per_event`, `leaderboard_compute_ms`.

## Tasks
- T1 | S1-S11 | Documento ODD, opcodes (`20-progression.json`), migración, datos y configuración · principal | hecho | commit: ver git log
- T2 | S1, S3, S4, S6, S10 | Contenido, índice de criterios, motor de logros, estadísticas y persistencia, con tests · principal | hecho | commit: ver git log
- T3 | S2, S5, S8 | Mensajes: lista al entrar, criterios agrupados, consulta, títulos, privacidad, estadísticas, comandos GM · principal | hecho | commit: ver git log
- T4 | S7, S9 | Clasificaciones por lotes y cierre de temporada · principal | hecho | commit: ver git log
- T5 | — | Spec actualizada con las decisiones y Estado "implementado (v0.1)" · principal | hecho | commit: ver git log

## Cambios fuera de mi sistema
- `server/src/game/core/game_events.hpp` (al final): `AchievementEarned` y `TitleChanged`, que publica el 20.
- Nuevo contrato `server/src/game/core/contracts/s20_progression.hpp` (`IProgression`): logros, puntos, títulos y estadísticas, para el 14 (título en el chat), el 21 (título en `SMSG_OBJECT_CREATE`) y el 18 (títulos de rango, `grant_title`).
- Lectura (solo lectura, en lote en el hilo de base de datos) de tablas de otros sistemas: `battle_participant_result` y `battle_result` del 18 (créditos de batalla), y `account`, `account_access` y `account_ban` del 01 (exclusiones de R18). Si cambian su esquema, hay que tocar `progression.cpp` y `leaderboards.cpp`.
- Eventos de otros que uso: `CreatureKilled`, `PlayerDied`, `QuestCompleted`, `RegionDiscovered`, `ItemCrafted`, `ResourceGathered`, `LevelUp`, `ProfessionSkillUp`, `ReputationChanged`, `HonorableKill`, `BreachBattleResolved` y `PlayerEnteredWorld`. No hizo falta ningún evento nuevo de otros sistemas.
- Servicios que uso si existen: `ISocial` (grupo y hermandad), `IVisibility`, `IMail`, `IPersistence::request_save`, `IAccounts::log_gm_action`, `ICommands`, `IProfessions`, `IReputation`, `IQuests`.

## Peticiones al cliente
- Opcodes nuevos en `shared/protocol/opcodes/20-progression.json` (0x1401-0x1412): ventana de logros (lista al entrar, avisos, progreso), selector de título, clasificaciones, privacidad y estadísticas.
- El cliente necesita los nombres y descripciones de logros, categorías y títulos: hoy están en `server/data/s20_progression/*.json`. Propuesta: copiarlos a `shared/data/` cuando el cliente tenga la ventana de logros.
- Mostrar el título elegido junto al nombre (`SMSG_TITLE_CHANGED`; forma masculina o femenina según el sexo; `position` prefix o suffix, con coma delante del sufijo).
- Petición al 21 (servidor): incluir el título elegido (`IProgression::active_title`) en `SMSG_OBJECT_CREATE`; y al 14: el título en el chat si `show_title_in_chat`.

## Pendiente (fuera de la v0.1 o de otros sistemas)
- Cuentas protegidas (menores) que no pueden quitarse `hide_public`: falta saber desde el mundo si una cuenta es protegida (01). Mientras, `hide_public` es 1 por defecto y nadie puede quitárselo.
- Criterio `event_participate` (eventos de mundo, v0.2), criterios por familia de criatura y crédito de muertes al grupo (15).
- Eventos de mundo, mazmorras e instancias (más adelante en la spec).

## Log
L1. Petición original, palabra por palabra: "=== TU SISTEMA: 20 · Progresión extra (docs/sistemas/20-progresion-extra.md), carpeta s20_progression === Lee la spec: logros, títulos, clasificaciones por temporada, estadísticas, colecciones… Implementa lo que esté en la v0.1 y, si es poco, adelanta lo que sea barato y útil para un MMO completo: logros por eventos y estadísticas por personaje. **Integración:** todo se alimenta de eventos (LevelUp, CreatureKilled, QuestCompleted, ItemCrafted, BreachBattleResolved, ReputationChanged…). Si un evento que necesitas no existe, añádelo al final de game_events.hpp y apunta qué sistema debe publicarlo. **Clasificaciones:** las que alimenta el sistema 18 (Brechas) se calculan por lotes, sin bloquear el tic (world.characters_db().post). **Datos:** definiciones en server/data/s20_progression/, con textos en español. **Persistencia:** CharacterPart y tablas propias. **Opcodes** en shared/protocol/opcodes/20-progression.json (0x1400-0x14FF): SMSG_ACHIEVEMENT_EARNED (también a los cercanos o a la hermandad, según la spec), SMSG_ALL_ACHIEVEMENTS al entrar, CMSG_SET_TITLE, CMSG_LEADERBOARD_QUERY / SMSG_LEADERBOARD y lo que necesites."
L2. La spec no marca qué es v0.1; su cabecera dice "logros, títulos y clasificaciones por temporada primero". Eso es la v0.1; eventos de mundo y mazmorras quedan para después.
L3. Decisiones: (a) `CMSG_SET_TITLE` en vez de `CMSG_SET_ACTIVE_TITLE` (nombre de la petición); (b) `SMSG_ALL_ACHIEVEMENTS` sirve también de respuesta a `CMSG_ACHIEVEMENT_LIST_QUERY` (como `SMSG_ALL_ACHIEVEMENT_DATA` / `SMSG_RESPOND_INSPECT_ACHIEVEMENTS` de WotLK), y se trocea si pasa de 255 logros; (c) R18 "cuentas de nivel 1 o más" se lee como nivel de acceso ≥ 1 (GM); (d) la facción se copia en `character_privacy.faction_side` al guardar, para que el lote separe por facción sin los datos de raza del 02; (e) los contadores de temporada (honor, victorias, puntos, regiones) los lleva el 20 en `character_season_stat` a partir de eventos; (f) los créditos de batalla salen de `battle_participant_result` del 18, leída en lote al publicarse `BreachBattleResolved`; los desconectados suman en sus estadísticas en la base de datos y sus criterios se recuperan al entrar (S3); (g) el guardado nunca borra logros ni títulos (solo `INSERT OR IGNORE`); retirar un título es un `DELETE` explícito del comando GM.
L4. El coordinador avisó de un corte por límite de uso y pidió rebase sobre la punta de `feature/esqueleto-del-servidor` (01-15, 18, 21, 22 y 24). Hecho antes de escribir código. Con lo que ya existía cambian dos decisiones: `HonorableKill` ya lo publica el 18 (no hacen falta `HonorChanged` ni `BreachBattleParticipation`) y los anuncios a la hermandad usan `ISocial::guild_id` sobre los conectados (sin tocar el contrato del 15). Las recompensas de objeto van por `IMail` y la auditoría por `IAccounts::log_gm_action`.
