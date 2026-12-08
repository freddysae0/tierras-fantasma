# Sistema 04 · Experiencia y niveles
Versión v0.1 de [`docs/sistemas/04-experiencia-y-niveles.md`](../../docs/sistemas/04-experiencia-y-niveles.md): `IExperience` con `grant_xp` como único punto de entrada, curva y reglas por datos, fuentes de criaturas, exploración, recolección, fabricación y Brechas, descanso, bono humano, subidas de varios niveles y tope en 60. Queda fuera: reparto en grupo (v0.2), misiones (v0.3), comando de GM (19).
Rama: worktree-agent-a0867879b473c835c (rebasada sobre feature/esqueleto-del-servidor con 02, 03, 09, 10, 18, 21, 22 y 24) · Runner de tests: `powershell -ExecutionPolicy Bypass -File tools/server.ps1 test` (solo este sistema: `server/build/bin/tf_tests.exe xp_`)

## Specs
S1. "Implementa IExperience (contracts/s04_experience.hpp) con `grant_xp` como único punto de entrada". Curva, nivel gris, ZD y constantes en `server/data/s04_experience/*.json`; el nivel máximo en `Experience.MaxPlayerLevel` (60). Si falta una fila de la curva, el sistema no se instala (R1).
    Aceptación: casos de prueba 1-6 y 18 de la spec. Comprobación: `tf_tests.exe xp_formulas`, `xp_missing_curve_row`.
S2. "nivel gris y ZD"; "multiplicadores por rango de criatura"; "bonus humano del +5 % (race_id 1)".
    Aceptación: casos 1-6 y 8. Comprobación: `tf_tests.exe xp_creature`.
S3. "descanso: la reserva se calcula al conectar y en las zonas de descanso; pregunta a IZones::is_rest_area si existe".
    Aceptación: casos 7, 8, 13 y 14. Comprobación: `tf_tests.exe xp_rest`.
S4. "subidas de varios niveles de golpe"; "tope a nivel 60". Actualiza `Player::level`, publica `XpGained` y `LevelUp`.
    Aceptación: casos 9 y 10; R14 (03 recalcula y llena salud y recurso al recibir `LevelUp`; `SMSG_LEVELUP_INFO` lleva las diferencias). Comprobación: `tf_tests.exe xp_level`.
S5. "Escucha CreatureKilled: XP para tapped_by o para su grupo; ISocial para el reparto de grupo es v0.2, así que si no existe, solo el jugador. Para el nivel y rango de la criatura, usa ICreatures::info."
    Aceptación: el que tiene el derecho de botín gana la experiencia; otro jugador no (caso 16); `no_xp` no da nada (R6). Comprobación: `tf_tests.exe xp_kill`.
S6. "Escucha RegionDiscovered (exploración), ResourceGathered e ItemCrafted (recolección y fabricación, con el factor de color de la spec si dispones del dato; si no, apúntalo)." "La experiencia por Brecha la pide el sistema 18 llamando a grant_xp con XpSource::breach_battle."
    Aceptación: una región da experiencia una sola vez (caso 11); color gris da 0 (caso 12); Brecha caso 15 (18 calcula la base y llama a `grant_xp`). Comprobación: `tf_tests.exe xp_sources`.
S7. "Persistencia: CharacterPart para xp y descanso."
    Aceptación: xp, reserva, estado y regiones descubiertas sobreviven a guardar y cargar. Comprobación: `tf_tests.exe xp_persist`.
S8. "Opcodes en shared/protocol/opcodes/04-experience.json (rango 0x0400-0x04FF): SMSG_XP_GAIN (cantidad, fuente, parte de descanso), SMSG_LEVEL_UP (nuevo nivel y ganancias) y el estado de XP al entrar al mundo."
    Aceptación: el cliente recibe `SMSG_XP_GAINED`, `SMSG_LEVELUP_INFO`, `SMSG_LEVELUP_VISUAL` (cercanos) y `SMSG_XP_STATE` (al entrar y al cambiar de zona de descanso). Comprobación: `tf_tests.exe xp_packets`.
S9. Observabilidad: log `xp.granted` (character_id, level, source, source_ref, base, racial, rest, total) y `level.up` (character_id, class, race, new_level); métricas `xp_granted_total.<source>`, `rest_xp_consumed_total`, `gray_kills_total`, `level_up_total`.

## Tasks
- T1 | S1-S2 | Reglas por datos (curva, gris, ZD, constantes) y fórmulas de criatura · principal | hecho | commit: ver L7
- T2 | S1-S4 | `grant_xp`: bono racial, descanso, subidas de varios niveles, tope, eventos · principal | hecho | commit: ver L7
- T3 | S3 | Reserva de descanso al conectar y al cambiar de zona de descanso (IZones) · principal | hecho | commit: ver L7
- T4 | S5-S6 | Fuentes: CreatureKilled, RegionDiscovered, ResourceGathered, ItemCrafted, `breach_xp` · principal | hecho | commit: ver L7
- T5 | S7 | CharacterPart y migración `characters/04_001_experience.sql` · principal | hecho | commit: ver L7
- T6 | S8-S9 | Opcodes, paquetes y observabilidad · principal | hecho | commit: ver L7

## Cambios fuera de mi sistema
- `game_events.hpp`: al final de `ResourceGathered` e `ItemCrafted`, dos campos con valor por defecto: `content_level` (nivel del recurso o de la receta) y `difficulty_color` (0 gris, 1 verde, 2 amarillo, 3 naranja, 255 desconocido). **El sistema 13 tiene que rellenarlos**; mientras valgan 255, la recolección y la fabricación no dan experiencia (no se puede saber si serían grises).
- `contracts/s08_creatures.hpp`: campo `no_xp` al final de `CreatureInfo` (R6, `flags_extra & NO_XP`). El 08 lo rellena desde sus datos.
- `contracts/s04_experience.hpp` (mi contrato): añadidos al final `xp`, `rest_xp` y `set_level` (para el comando de GM del 19, R21), no puros (con un valor por defecto) para que los falsos de otros sistemas sigan compilando.
- Nada en el núcleo. `characters.level` lo sigue guardando 02; 24 guarda al recibir `LevelUp`.

## Peticiones al cliente
- **Barra de experiencia** en la interfaz: `xp / xp_to_next` con la reserva de descanso (`rest_xp`) pintada en otro color a continuación de la experiencia actual, y un indicador de "descansando" cuando `rest_state = 1`. Se inicializa con `SMSG_XP_STATE` (llega al entrar en el mundo, al cambiar de zona de descanso y tras cada subida de nivel) y avanza con `SMSG_XP_GAINED`.
- Texto flotante o línea en el chat de combate con `SMSG_XP_GAINED` ("+52 PX", y "(+50 descansado)" si `rest_bonus > 0`).
- Aviso de subida de nivel con `SMSG_LEVELUP_INFO` (nivel, ganancias de salud, recurso y atributos, si hay talento) y efecto visual sobre el personaje con `SMSG_LEVELUP_VISUAL` (lo reciben también los cercanos).

## Log
L1. Petición original, palabra por palabra: "=== TU SISTEMA: 04 · Experiencia y niveles (docs/sistemas/04-experiencia-y-niveles.md), carpeta s04_experience === La spec ya tiene el nivel máximo 60 y la curva de WoW clásico (tabla 1-59). Implementa IExperience (contracts/s04_experience.hpp) con: `grant_xp` como único punto de entrada; nivel gris y ZD; multiplicadores por rango de criatura; bonus humano del +5 % (race_id 1); descanso: la reserva se calcula al conectar y en las zonas de descanso; pregunta a IZones::is_rest_area si existe; subidas de varios niveles de golpe; tope a nivel 60. Integración: Publica XpGained y LevelUp. Actualiza Player::level. Escucha CreatureKilled: XP para tapped_by o para su grupo; ISocial para el reparto de grupo es v0.2, así que si no existe, solo el jugador. Para el nivel y rango de la criatura, usa ICreatures::info. Escucha RegionDiscovered (exploración), ResourceGathered e ItemCrafted (recolección y fabricación, con el factor de color de la spec si dispones del dato; si no, apúntalo). La experiencia por Brecha la pide el sistema 18 llamando a grant_xp con XpSource::breach_battle. Persistencia: CharacterPart para xp y descanso. Opcodes en shared/protocol/opcodes/04-experience.json (rango 0x0400-0x04FF): SMSG_XP_GAIN (cantidad, fuente, parte de descanso), SMSG_LEVEL_UP (nuevo nivel y ganancias) y el estado de XP al entrar al mundo. Apunta en \"Peticiones al cliente\" la barra de experiencia."
L2. Decisión: los nombres de los opcodes siguen la spec (fuente de verdad): `SMSG_XP_GAINED`, `SMSG_LEVELUP_INFO`, `SMSG_XP_STATE` y `SMSG_LEVELUP_VISUAL`. El enum del protocolo se llama `XpGainSource` para no chocar con `tf::XpSource`.
L3. Decisión: el reparto de grupo es v0.2. Aunque exista `ISocial`, en la v0.1 la experiencia va solo al jugador con el derecho de botín. Si `tapped_by` llega vacío, se usa `killer` cuando es un jugador.
L4. Decisión: el reloj del descanso es `unix_now()` del arranque del sistema más el reloj del mundo (`world.now_ms()`), para que los tests puedan mover el tiempo con `advance()` y el offline se calcule con la marca guardada.
L5. Decisión: el bono racial vive en los datos de este sistema (`race_xp_bonus_pct`) mientras el 02 no exponga `race_template.xp_bonus_pct`.
L6. Pendiente: `SMSG_REGION_DISCOVERED` (necesita el nombre de la región, del 17/22) y descubrir una Brecha (×6; `RegionDiscovered` no dice si la región es una Brecha). Se queda fuera de la v0.1 de este sistema.
L7. Commits: T1 (reglas y fórmulas) y T6 (opcodes) en los commits `feat(s04)` de la rama; contratos y eventos en `feat(core)`. Verificación: `tf_tests.exe xp_` 20 en verde; suite completa 312 en verde (`tools/server.ps1 test`).
L8. Tras el corte por límite de uso, la rama se rebasó sobre la punta de feature/esqueleto-del-servidor (02, 03, 09, 10, 18, 21, 22 y 24 ya mezclados). Con eso: se quitó `breach_xp` del contrato (18 ya calcula la base), no se escribe `characters.level` (lo guarda 02) y no se llama a `IUnitStats` para llenar salud (lo hace 03 con `LevelUp`). Los tests se escribieron junto con el código en la misma tanda; todos pasaron a la primera, salvo un aviso de compilación (C4458) corregido.
