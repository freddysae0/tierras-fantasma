# Sistema 18 · Brechas y JcJ (v0.1)
El ciclo de batalla de las Brechas cada 6 horas (elegir, bloquear, foto, resolver en lote, recompensas, crónica) y el honor del JcJ en el mundo, según [`docs/sistemas/18-brechas-y-jcj.md`](../../docs/sistemas/18-brechas-y-jcj.md). Fuera: rangos por temporada (v0.2), crónica con IA (v0.3), propuestas de grupo (R13), reputación (R29, falta el contrato de 16) y preparación de encargos (16).
Rama: `worktree-agent-a582464bd684f1b0a` (desde `feature/esqueleto-del-servidor`) · Runner: `powershell -ExecutionPolicy Bypass -File tools/server.ps1 test` y `server/build/bin/tf_tests.exe s18_`

## Specs
S1. Calendario: "campanas a las **00:00, 06:00, 12:00 y 18:00 de Europe/Madrid** (decidido; configurable en worldserver.d/s18_breaches.conf.dist), con el horario de verano bien resuelto".
    Aceptación: la campana de las 06:00 de Madrid cae a las 04:00 UTC el último domingo de marzo y a las 05:00 UTC el último domingo de octubre; reloj inyectable. Comprobación: `tf_tests s18_schedule`.
S2. "estados open → locked (5 min antes) → resolving → published"; avisos a 30, 15 y 5 minutos (R4); una elección en el mismo tick que el bloqueo se rechaza con `locked`.
    Comprobación: `tf_tests s18_cycle`.
S3. "Brechas en datos (server/data/s18_breaches/), con dueño inicial y región"; frente (R6), región descubierta (R7), nivel mínimo (R5), modo del druida (R8), ritmo (R5).
    Comprobación: `tf_tests s18_choose`.
S4. "elegir atacar o defender con suministros, que se bloquean (vía IInventory)"; uno por grupo, de su facción y lado; al anular vuelven; se consumen en la batalla; en una Brecha sin atacantes vuelven.
    Comprobación: `tf_tests s18_supplies`.
S5. "foto en la base de datos al bloquear" (R14) y "resolución en lote con semilla y versión de fórmula en un hilo aparte o un DbWorker, sin bloquear el tic, con rendimientos decrecientes, topes y azar del ±10 %" (R15-R20, aritmética entera, idempotente, repetible).
    Comprobación: `tf_tests s18_formula` y `tf_tests s18_resolve`.
S6. "cambio de dueño y ciclo de gracia" (R20-R22, debilitación de brujo de 3 ciclos).
    Comprobación: `tf_tests s18_formula`, `tf_tests s18_resolve`.
S7. "recompensas: experiencia con IExperience::grant_xp (fuente breach_battle, k = 0,08 o 0,05), honor y botín con ILoot::grant, con participación mínima de 10 min en 24 h".
    Comprobación: `tf_tests s18_rewards`.
S8. "crónica con plantillas de frases en español"; sin nombres salvo quien activa aparecer (R32); consultable (R33).
    Comprobación: `tf_tests s18_chronicle`.
S9. "publica BreachBattleResolved".
    Comprobación: `tf_tests s18_resolve`.
S10. "muertes honorables con rendimientos decrecientes (100/75/50/25/0) y detección de intercambio de muertes"; "escucha la muerte de jugadores (PlayerDied con killer jugador)"; gris, gracia tras resucitar, tope diario, muerte deshonrosa.
    Comprobación: `tf_tests s18_honor`.
S11. Opcodes en `shared/protocol/opcodes/18-breaches.json` (0x1200-0x12FF): SMSG_BATTLE_STATE, CMSG_BATTLE_CHOOSE, CMSG_BATTLE_CANCEL_CHOICE, SMSG_BATTLE_CHOICE_RESULT, SMSG_BATTLE_RESULT, CMSG_BATTLE_CHRONICLE, SMSG_BATTLE_CHRONICLE y SMSG_HONOR_UPDATE.
    Comprobación: `python tools/protocol/gen.py --check` (test `protocol_generated_up_to_date`).
S12. Observabilidad: eventos `battle.locked`, `battle.resolved`, `battle.brecha_result`, `battle.replay_checked`, `battle.choice`, `pvp.honorable_kill`, `pvp.kill_trade_suspected`; métricas `battle_flips_total.<lado>`, `battle_replay_mismatch_total`, `honor_awarded_total.<fuente>`, `dishonorable_kills_total`. Sin nombres ni ids de personaje.

## Tasks
- T1 | S1 | Calendario con reglas UE y reloj inyectable · principal | hecho | commit: fbdd768
- T2 | S5-S6 | Generador con semilla y fórmula v1 pura, entera y versionada (datos) · principal | hecho | commit: fbdd768, c42f92d
- T3 | S3, S11 | Opcodes, datos de Brechas, estado y elección · principal | hecho | commit: 7203573
- T4 | S4 | Suministros bloqueados vía IInventory · principal | hecho | commit: 7203573
- T5 | S2, S5-S9 | Ciclo, foto, resolución en el DbWorker, recompensas, crónica, evento · principal | hecho | commit: 7203573, 4d95c6c
- T6 | S10 | Honor (IHonor) y muertes en el mundo · principal | hecho | commit: 7203573, 4d95c6c
- T7 | S12 | Observabilidad, spec actualizada y cierre · principal | hecho | commit: docs(s18), el último de la rama

## Cambios fuera de mi sistema
- `game/core/game_events.hpp` (al final): `HonorableKill` y `PvpKillTradeSuspected` (18 publica; 19 puede convertir el segundo en alerta de moderación, R44).
- `game/core/contracts/s17_zones.hpp` (al final): `IZones::region_discovered(player, region_id)`, **virtual con implementación por defecto `true`** para no romper la compilación del 17; el 17 debe sobrescribirlo (R7).
- `game/core/contracts/s18_breaches.hpp`: IHonor ampliado (honor de temporada, muertes honorables) e `IBreaches` (dueño de cada Brecha, para 17 y 20).

## Peticiones al cliente
- Pantalla de Brechas: pedir `CMSG_BATTLE_STATE_QUERY` (como mucho 1 cada 5 s) y pintar `SMSG_BATTLE_STATE` (cuenta atrás con `bell_at_utc`, nunca con el reloj local; Brechas del frente con `can_attack`/`can_defend` y estimación propia).
- Elegir con `CMSG_BATTLE_CHOOSE` (`brecha_id`, `side`, `druid_mode` solo para druidas, `supplies` = lista de `item_id`, uno por grupo) y anular con `CMSG_BATTLE_CANCEL_CHOICE`; mostrar `SMSG_BATTLE_CHOICE_RESULT` con textos para cada resultado.
- Mostrar `SMSG_BATTLE_BELL_WARNING`, `SMSG_BATTLE_RESULT` (resumen + parte personal), la crónica (`CMSG_BATTLE_CHRONICLE` con `battle_id` 0 = la última) y `SMSG_HONOR_UPDATE` (incluye el crédito de una muerte honorable).
- Opción «aparecer en la crónica» con `CMSG_SET_CHRONICLE_OPT_IN`.

## Log
L1. Petición original (resumen del coordinador para el sistema 18, literal): "Es el corazón del juego. Implementa IHonor (contracts/s18_breaches.hpp) y todo el ciclo de batalla v0.1. Calendario: campanas a las 00:00, 06:00, 12:00 y 18:00 de Europe/Madrid (decidido; configurable en worldserver.d/s18_breaches.conf.dist), con el horario de verano bien resuelto. Usa std::chrono::zoned_time/tzdb si MSVC lo soporta; si no, implementa las reglas UE (último domingo de marzo y de octubre a la 01:00 UTC) y documéntalo. Ciclo de cada Brecha: estados open → locked (5 min antes) → resolving → published; Brechas en datos (server/data/s18_breaches/), con dueño inicial y región; elegir atacar o defender con suministros, que se bloquean (vía IInventory); foto en la base de datos al bloquear; resolución en lote con semilla y versión de fórmula en un hilo aparte o un DbWorker, sin bloquear el tic, con rendimientos decrecientes, topes y azar del ±10 %; cambio de dueño y ciclo de gracia; recompensas: experiencia con IExperience::grant_xp (fuente breach_battle, k = 0,08 o 0,05), honor y botín con ILoot::grant, con participación mínima de 10 min en 24 h; crónica con plantillas de frases en español; publica BreachBattleResolved. Honor y JcJ en el mundo: muertes honorables con rendimientos decrecientes (100/75/50/25/0) y detección de intercambio de muertes; escucha la muerte de jugadores (PlayerDied con killer jugador). Tests deterministas: reloj inyectable. Incluye el día del cambio de horario. Opcodes en shared/protocol/opcodes/18-breaches.json (0x1200-0x12FF): SMSG_BATTLE_STATE, CMSG_BATTLE_CHOOSE (Brecha, lado, modo, suministros), CMSG_BATTLE_CANCEL_CHOICE, SMSG_BATTLE_CHOICE_RESULT, SMSG_BATTLE_RESULT, CMSG_BATTLE_CHRONICLE y SMSG_BATTLE_CHRONICLE, y SMSG_HONOR_UPDATE."
L2. Zona horaria: **reglas UE escritas a mano** (desplazamiento base +60 min, verano +60 más entre el último domingo de marzo y el de octubre a la 01:00 UTC) con el calendario de C++20 (`year_month_weekday_last`), sin tzdb. Motivo: la tzdb de MSVC depende de la ICU de Windows y su versión, y un servidor tiene que dar la misma hora en cualquier máquina. Configurable: `Breaches.UtcOffsetMinutes` y `Breaches.EuSummerTime`.
L3. Suministros por `item_id` (no `item_guid`): `IInventory` trabaja por plantilla. «Bloquear» = sacarlos de la bolsa con `remove_item` al elegir (no se pueden vender ni comerciar porque no están) y devolverlos con `add_item` al anular o si la Brecha no tiene atacantes. Si el jugador está desconectado, se devuelven al entrar.
L4. La foto y la resolución corren como trabajos del DbWorker de `characters` (hilo propio en producción, síncrono en tests). El cambio a `locked` ocurre en el hilo del mundo antes de encolar la foto, así que una elección posterior en el mismo tick ya ve `locked`. Las recompensas se calculan en el trabajo y se entregan en el hilo del mundo (marca `delivered`): a los desconectados, al volver a verlos en el mundo.
L5. Decisiones de la fórmula v1 (en `formula_v1.json`): la debilitación de brujo no se acumula (vale la mayor) y dura 3 ciclos; se borra si la Brecha cambia de dueño. Una Brecha sin atacantes no consume suministros y solo da la experiencia de perder (0,05) a los defensores.
L6. Pendiente: R11 (baneados en el bloqueo: falta contrato de 19), R13 (propuestas de grupo), R29 (reputación), R32 filtro de nombres (no hay contrato; los nombres ya pasan la validación de 02), R23 banco de 5 000 participantes (hay un test de 200 Brechas/5 000 participantes que solo comprueba que termina, sin cronometrar).
L7. Comprobado: `tools/server.ps1 test` en verde (95 tests de la unidad + protocolo al día; 36 del sistema 18). El worldserver arranca con el sistema y abre el ciclo con la campana de las 12:00 de Madrid (11:00 UTC).
L8. Para otros sistemas: 19 puede registrar un comando `.breach replay <id>` sobre `IBreaches::replay_battle` y escuchar `PvpKillTradeSuspected`; 17 debe sobrescribir `IZones::region_discovered`; los `item_id` de suministros (18001-18006) y las tablas de botín (1801-1804) son provisionales hasta que 13, 09 y 12 tengan sus datos.
