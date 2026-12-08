# Sistema 07 · Muerte y resurrección
Implementación v0.1 de [`docs/sistemas/07-muerte-y-resurreccion.md`](../../docs/sistemas/07-muerte-y-resurreccion.md) en `server/src/game/systems/s07_death/`: muerte, cadáver, liberar el espíritu, ánima en el cementerio, recuperar el cadáver, plañidera con Debilidad del retorno y durabilidad, resurrección por hechizo con petición, persistencia. Fuera: `/atascado` (17), visibilidad de ánimas y agua transitable (21 consulta `IDeath`), descubrimiento de regiones como ánima (04/17), chat de ánimas (14).
Rama: feature/sistema-07-muerte · Runner de tests: `powershell -ExecutionPolicy Bypass -File tools/server.ps1 test` (solo este sistema: `server/build/bin/tf_tests.exe death`)

## Specs
S1. "muerte del jugador (kill_player, la llama el sistema 05 al llegar la salud a 0)" y "cadáver en el sitio" (R1): estado cadáver en la posición de la muerte, se para el combate (`ICombat::stop_combat`) y se quitan las auras (`ISpells::remove_auras_on_death`); se publica `PlayerDied`; `SMSG_PLAYER_DIED` al muerto y `SMSG_UNIT_DIED` a los cercanos.
    Aceptación: tests `death_kill_*`.
S2. "Durabilidad: un 10 % por muerte y un 25 % extra con la plañidera (decisión C8)" a través de un método de contrato de IInventory o IItems; 0 % si mata un jugador (R2, decisión 8). Se usan los de 09: `IItems::apply_death_durability_loss` y `apply_spirit_healer_durability_loss`.
    Aceptación: tests `death_kill_*`, `death_durability_*` y `death_spirit_healer_*` con un IItems falso.
S3. "liberar el espíritu y aparecer como ánima en el cementerio más cercano" (R4, R5): `CMSG_REPOP_REQUEST` solo como cadáver (1 por segundo), cementerio de 22 (`ITerrain::nearest_poi`) o, si no hay, de su facción o neutral en el mismo mapa en datos (`server/data/s07_death/`), facción de la zona por `IZones` si existe; teleporte con `IVisibility::relocate` (indicación del coordinador para 21); liberación automática a los 6 min; `SMSG_DEATH_RELEASE_LOC` y `SMSG_CORPSE_LOCATION`.
    Aceptación: tests `death_release_*`.
S4. "correr hasta el cadáver y resucitar" (R7, R8): `CMSG_RECLAIM_CORPSE` solo como ánima, a 3 casillas o menos, pasado el retraso JcJ (0/30/60 s en ventana de 10 min); 50 % de salud y maná; en la posición del ánima si es transitable.
    Aceptación: tests `death_reclaim_*`.
S5. "o resucitar en la plañidera con la Debilidad del retorno desde nivel 11 y pérdida de durabilidad" (R9, R10): `CMSG_SPIRIT_HEALER_ACTIVATE` con una plañidera a alcance; Debilidad `min(10, nivel − 10)` min, −75 % atributos primarios y daño, persiste al morir y se pausa desconectado.
    Aceptación: tests `death_spirit_healer_*` y `death_weakness_*`.
S6. "Publica PlayerDied y PlayerResurrected." y "Un jugador muerto no puede atacar ni lanzar hechizos: expón is_ghost y comprueba en tu código; otros sistemas consultarán IDeath."
    Aceptación: tests de eventos y de `is_dead`/`is_ghost`.
S7. "Resurrección por hechizo de otro jugador: un método resurrect que 06 pueda llamar y una petición que se acepta con un opcode." (R12, R13): `IDeath::request_resurrect` → `SMSG_RESURRECT_REQUEST` (60 s, una por muerto, la nueva sustituye) → `CMSG_RESURRECT_RESPONSE`.
    Aceptación: tests `death_resurrect_request_*`.
S8. "Persistencia: el estado de muerte y la posición del cadáver, en un CharacterPart." (R12, R14).
    Aceptación: test `death_persistence_*` (guardar, cargar, cadáver de más de 6 min aparece como ánima).
S9. Aliento del retorno (R16): 5 s protegido de jugadores tras resucitar; se rompe al actuar de forma hostil (`IDeath::is_protected_from_players`, `break_return_breath`).
S10. Observabilidad: logs `player.death`, `player.resurrected`, `death.pvp_reclaim_delay`; métricas `deaths_total`, `deaths_total.<killer_type>`, `resurrections_total.<source>`.

## Tasks
- T1 | S1-S10 | documento ODD, opcodes `07-death.json`, contratos y migración · principal | hecho | commit: ver log
- T2 | S1-S2, S6 | muerte, cadáver, durabilidad, eventos, `is_dead`/`is_ghost` · principal | hecho | commit: ver log
- T3 | S3-S4 | liberar, cementerios en datos, auto-liberación, recuperar el cadáver, retraso JcJ · principal | hecho | commit: ver log
- T4 | S5, S9 | plañidera, Debilidad del retorno, Aliento del retorno · principal | hecho | commit: ver log
- T5 | S7 | petición de resurrección por hechizo · principal | hecho | commit: ver log
- T6 | S8 | CharacterPart y tabla `character_death` · principal | hecho | commit: ver log

## Cambios fuera de mi sistema
Todos los métodos nuevos de contratos llevan **cuerpo por defecto** (no son virtuales puros) para que los falsos que otros sistemas ya tengan en sus tests sigan compilando al mezclar las ramas. El dueño debe sobrescribirlos.
- `contracts/s07_death.hpp` (mío): `DeathState`, `death_state`, `is_dead`, `request_resurrect`, `movement_speed_multiplier`, `primary_stat_multiplier`, `damage_done_multiplier`, `is_protected_from_players`, `break_return_breath`.
- `contracts/s06_spells.hpp`: `remove_auras_on_death(Entity&)` (quita todas salvo `PERSISTS_THROUGH_DEATH`). Lo implementa 06.
- `contracts/s05_combat.hpp`: `stop_combat(Entity&)` (para el ataque, cancela lanzamientos y saca a la unidad de las tablas de amenaza). Lo implementa 05.
- Peticiones a otros sistemas (sin código): 05 y 06 deben rechazar ataques y hechizos de un `IDeath::is_dead` y no dañar a un `is_protected_from_players` si el atacante es jugador (llamando a `break_return_breath` cuando el protegido ataca); 03 debe multiplicar los atributos primarios por `primary_stat_multiplier` y 05 el daño hecho por `damage_done_multiplier`; 21 debe usar `movement_speed_multiplier`, bloquear el movimiento de los cadáveres (`is_dead && !is_ghost`) y ocultar las ánimas a los vivos; 08 debe definir la plantilla de criatura 7001 (plañidera, `NpcFlag::spirit_healer`), que 07 coloca junto a cada cementerio si existe `ICreatures` (`spawn_spirit_healers` en `death_config.json`; si 08 o 22 las colocan, ponerlo a false).

## Peticiones al cliente
- Pantalla de muerte con el botón "Liberar espíritu" al recibir `SMSG_PLAYER_DIED` (cuenta atrás `auto_release_in_ms`), que envía `CMSG_REPOP_REQUEST`.
- Aspecto de ánima (translúcida, en gris) tras `SMSG_DEATH_RELEASE_LOC`; marcador del cadáver en el minimapa con `SMSG_CORPSE_LOCATION` y botón "Recuperar cadáver" (envía `CMSG_RECLAIM_CORPSE`) a 3 casillas o menos, con la cuenta atrás `reclaim_in_ms`.
- Diálogo de la plañidera (clic en el PNJ siendo ánima) con aviso de la Debilidad y la durabilidad: envía `CMSG_SPIRIT_HEALER_ACTIVATE`.
- Ventana "X quiere resucitarte" con `SMSG_RESURRECT_REQUEST` (Aceptar/Rechazar, `CMSG_RESURRECT_RESPONSE`) que caduca a los `expires_in_ms`.
- Volver al aspecto normal con `SMSG_RESURRECTED`; mostrar `SMSG_DEATH_ACTION_FAILED` como mensaje de error; animación de muerte con `SMSG_UNIT_DIED` para otros jugadores.

## Log
L1. Petición original, palabra por palabra: "Implementa IDeath (contracts/s07_death.hpp). El flujo: 1. muerte del jugador (kill_player, la llama el sistema 05 al llegar la salud a 0); 2. cadáver en el sitio; 3. liberar el espíritu y aparecer como ánima en el cementerio más cercano (la plañidera); 4. correr hasta el cadáver y resucitar; 5. o resucitar en la plañidera con la Debilidad del retorno desde nivel 11 y pérdida de durabilidad. Integración: Cementerios en datos, en server/data/s07_death/, con coordenadas provisionales. Para la zona y la facción pregunta a IZones si existe. Durabilidad: un 10 % por muerte y un 25 % extra con la plañidera (decisión C8). Hazlo a través de un método de contrato de IInventory o IItems: añádelo al final si falta y apúntalo. La Debilidad es un aura de ISpells; si no existe, un componente propio con sus modificadores. Teleporte con IZones::teleport, o IVisibility::relocate si no existe. Publica PlayerDied y PlayerResurrected. Un jugador muerto no puede atacar ni lanzar hechizos: expón is_ghost y comprueba en tu código; otros sistemas consultarán IDeath. Resurrección por hechizo de otro jugador: un método resurrect que 06 pueda llamar y una petición que se acepta con un opcode. Persistencia: el estado de muerte y la posición del cadáver, en un CharacterPart. Opcodes en shared/protocol/opcodes/07-death.json (0x0700-0x07FF): SMSG_PLAYER_DIED, CMSG_REPOP_REQUEST, SMSG_CORPSE_LOCATION, CMSG_RECLAIM_CORPSE, CMSG_SPIRIT_HEALER_ACTIVATE, SMSG_RESURRECT_REQUEST y CMSG_RESURRECT_RESPONSE."
L2. Decisiones:
    - Nombres de opcodes: los de la petición (`SMSG_PLAYER_DIED`, `CMSG_SPIRIT_HEALER_ACTIVATE`) en vez de `SMSG_PLAYER_DEATH` y `CMSG_GUARDIAN_RESURRECT` de la spec; se añaden `SMSG_UNIT_DIED`, `SMSG_DEATH_RELEASE_LOC`, `SMSG_RESURRECTED` (de la spec) y `SMSG_DEATH_ACTION_FAILED` (motivo del rechazo, para el cliente y los tests).
    - Los tiempos hacia el cliente van en milisegundos restantes (`auto_release_in_ms`, `reclaim_in_ms`, `expires_in_ms`) y no en instantes absolutos: el reloj del cliente no es el del servidor.
    - Debilidad del retorno: componente propio (fuente de verdad del tiempo restante, pausado al desconectar) con sus multiplicadores expuestos en `IDeath`; si existe `ISpells` y `weakness_spell_id` ≠ 0 en `death_config.json`, además se aplica ese aura para que se vea (06 debe definirla sin modificadores para no contarla dos veces).
    - Tablas: una tabla propia `character_death` (regla de carpetas) en lugar de columnas en `characters` y `character_corpse`.
    - Tipo de asesino por el guid: jugador → `PLAYER`, criatura → `CREATURE`, vacío → `ENVIRONMENT`.
    - Cementerios: `graveyards.json` con su facción; si es neutral y existe `IZones`, manda el dueño de la zona (`zone_at(...)->owner`). Sin cementerio en el mapa, el ánima aparece junto al cadáver.
    - Plañideras: si existe `ICreatures` y `spawn_spirit_healers` es true, 07 las coloca en cada cementerio en el primer tic. Sin `ICreatures`, una criatura vale como plañidera si su `entry` es `spirit_healer_entry` (config).
L3. Corte por límite de uso de la API. El coordinador pidió continuar sobre la nueva punta de feature/esqueleto-del-servidor (02, 03, 09, 10, 18, 21, 22, 24): rebase hecho; se descarta el método añadido a IInventory y se usan los de durabilidad de 09 (el 25 % de la plañidera lo aplica 09 a todo lo que lleva el personaje); los cementerios se piden primero a `ITerrain::nearest_poi` (22); el teleporte va por `IVisibility::relocate`; 18 ya escucha `PlayerDied`. Las carpetas temporales de los tests usan `tests/support/temp_dir.hpp`.
L4. Pruebas: `server/build/bin/tf_tests.exe death` → 19 tests de 07 en verde; suite completa 311 passed, 0 failed; `tools/server.ps1 test` 100 %.
    - La salud del ánima se queda en 0: los demás sistemas deben preguntar a `IDeath` y no a la salud.
