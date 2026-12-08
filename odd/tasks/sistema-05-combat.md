# Sistema 05 · Combate (v0.1)
Combate en tiempo real del mundo abierto según [`docs/sistemas/05-combate.md`](../../docs/sistemas/05-combate.md): selección, ataque automático, tabla de ataque, armadura, estado de combate, amenaza, derecho de botín y JcJ por zonas. Fuera: habilidades, GCD, cola, lanzamientos e interrupciones (06), resistencias, línea de visión, bandera JcJ voluntaria (`CMSG_TOGGLE_PVP`), dos armas y duelos.
Rama: `feature/sistema-05-combate` · Carpeta: `server/src/game/systems/s05_combat/` · Runner: `powershell -ExecutionPolicy Bypass -File tools/server.ps1 test` (solo combate: `server/build/bin/tf_tests.exe combat`).

## Specs
S1. "selección de objetivo": `CMSG_SET_SELECTION` guarda el objetivo si existe, está en el mismo mapa y el jugador lo ve (`IVisibility::can_see`); 0 la borra; como mucho 4 por segundo (R24, R25).
    Aceptación: selección válida guardada, invisible o inexistente rechazada, la 5.ª del segundo descartada. Comprobación: `combat_selection_*`.
S2. "ataque automático con velocidad de arma": `CMSG_ATTACK_START` (objetivo, a distancia) empieza a golpear cada `velocidad_arma / (1 + celeridad)`; si el objetivo no está a alcance el golpe espera sin acumularse y el cliente recibe `SMSG_ATTACK_SWING_ERROR(NOT_IN_RANGE)` como mucho una vez por segundo; repetir el opcode no golpea más (R4). `CMSG_ATTACK_STOP` lo para. `SMSG_ATTACK_START/STOP` van a los cercanos.
    Aceptación: número de golpes en N segundos = N / velocidad; sin golpes fuera de alcance. Comprobación: `combat_auto_attack_*`.
S3. "alcance cuerpo a cuerpo y a distancia medido de borde a borde (IVisibility::distance)": cuerpo a cuerpo 0,8 casillas, a distancia `LONG` 10; +0,5 / +1 de margen si el objetivo se mueve (`IMovement::is_moving`).
    Aceptación: caso de prueba 1 de la spec (1,50 entre centros a alcance, 1,51 fuera). Comprobación: `combat_melee_range_edge_to_edge`.
S4. "tabla de ataque: fallo, esquiva, parada, bloqueo, golpe crítico y golpe normal": una sola tirada en ese orden (decisión 13); parada y bloqueo solo de frente y nunca a distancia.
    Aceptación: casos 5, 6 y 7 de la spec con semilla fija. Comprobación: `combat_math_attack_table_*`.
S5. "mitigación por armadura con la fórmula de la spec": `A / (A + 400 + 85 × nivel_atacante)`, tope 75 %; orden bruto → crítico → bloqueo → armadura, redondeo hacia abajo al final, mínimo 1 (R8, R9).
    Aceptación: casos 9 y 11 de la spec. Comprobación: `combat_math_armor_*`, `combat_math_damage_order`.
S6. "estado de combate con salida a los 5 s": entra al hacer o recibir daño o una acción hostil, o al entrar en una tabla de amenaza; sale cuando no está en ninguna tabla de amenaza y lleva 5 s sin acciones hostiles. Publica `EnteredCombat`/`LeftCombat` y manda `SMSG_COMBAT_STATE` al jugador.
    Comprobación: `combat_state_*`.
S7. "amenaza": 1 por punto de daño; 0,5 por punto de curación repartida entre las criaturas en combate con el curado; cambio de objetivo al superar un 10 % (a `MELEE`) o un 30 % (más lejos) (R16).
    Comprobación: `combat_threat_*`.
S8. "etiquetado (tap) de criaturas": el primer jugador que ataca a la criatura se queda el derecho; va en `CreatureKilled::tapped_by`; se borra al evadir (`ICombat::clear_threat`) (R18).
    Comprobación: `combat_tap_*`.
S9. "JcJ según zona (IZones::pvp_allowed) y protección de novato hasta nivel 10": jugador contra jugador solo si son de facciones distintas, ambos de nivel ≥ 10 y `IZones::pvp_allowed`; sin IZones, nunca. Sin fuego amigo.
    Comprobación: `combat_pvp_*`.
S10. Integración: salud y armadura vía `IUnitStats`; muerte de jugador → `IDeath::kill_player`; muerte de criatura → `CreatureKilled` (08 decide despawn o cadáver); publica `DamageDealt`, `EnteredCombat`, `LeftCombat`; daño de arma de `IInventory::equipped_item` + `IItems::info`; `SMSG_DAMAGE_LOG` a los cercanos con `IVisibility`; generador aleatorio con semilla inyectable (`Combat.RandomSeed`).
    Comprobación: `combat_kill_*`, `combat_weapon_damage_*`, `combat_damage_log_*`.
S11. Observabilidad: métricas `combat.swings`, `combat.kills.creature`, `combat.kills.player`, `combat.rate_limited`, `combat.selection_rejected`, `combat.attack_rejected`; log `combat.pvp_kill` (killer, victim, level_diff) y `combat.rate_limited`.

## Tasks
- T1 | S4-S5 | Matemática pura: tabla de ataque, armadura, orden del daño, daño de arma (tests primero) · principal | hecho | commit: 0e26e2d
- T2 | S1-S3, S10 | Opcodes 0x0500, datos, configuración, sistema, selección, ataque automático, alcance, daño de arma y registro de daño · principal | hecho | commit: a2b834a, 163fe9b
- T3 | S6-S9 | Estado de combate, amenaza, tap, muerte y JcJ · principal | hecho | commit: 163fe9b
- T4 | S1-S11 | Spec a "implementado (v0.1)", decisiones y cierre · principal | hecho | commit: (este)

## Cambios fuera de mi sistema
- `contracts/s05_combat.hpp` (mío): añadidos al final, con implementación por defecto para no romper falsos ajenos: `start_attack`, `stop_attack`, `victim_of`, `selection`, `tapped_by`, `threat`, `clear_threat` (evadir: borra amenaza y tap) y `remove_threat`.
- `contracts/s03_stats.hpp`: añadido `struct UnitCombatChances` (antes de `IUnitStats`) y `IUnitStats::combat_chances()` (virtual con valor por defecto: crítico 5 %, esquiva 5 %, parada 5 %, sin bloqueo, sin PA). El 03 debe sobrescribirlo con su tabla de derivados.
- `contracts/s08_creatures.hpp`: añadido `struct CreatureAttack` (antes de `ICreatures`) y `ICreatures::attack_info()` al final (virtual con valor por defecto: 1-2 de daño cada 2 s). El radio de combate es `Entity::radius`: el 08 debe ponerle el `combat_radius` de la plantilla.
- `contracts/s09_items.hpp`: añadidos al final de `ItemInfo` `damage_min`, `damage_max`, `weapon_speed_ms` y `block_value` (nombres de la tabla de la spec 09).

- Núcleo: nada. Eventos: ninguno nuevo; se publican `DamageDealt`, `HealingDone`, `EnteredCombat`, `LeftCombat` y `CreatureKilled`, y se escuchan `PlayerLeavingWorld`, `EntityDespawned` y `PlayerDied`.
- Para el 06: `deal_damage` ya manda `SMSG_DAMAGE_LOG` (con `spell_id`); no hace falta otro registro de daño para lo que pase por ahí.
- Para el 08: la IA usa `start_attack`/`stop_attack`, `top_threat` y `clear_threat` al evadir; `CreatureKilled` lo publica el 05 y el 08 decide cadáver o despawn.
- Para el 03: la ranura del escudo y su `ItemInfo::block_value` alimentan `UnitCombatChances::block_value`.

## Peticiones al cliente
- Opcodes nuevos en `shared/protocol/opcodes/05-combat.json`: mandar `CMSG_SET_SELECTION` al seleccionar, `CMSG_ATTACK_START` (con `ranged` = 1 para el disparo automático) y `CMSG_ATTACK_STOP`; mostrar `SMSG_ATTACK_START/STOP` (animación de ataque), `SMSG_DAMAGE_LOG` (números flotantes; `hit_result` MISS/DODGE/PARRY/BLOCK/CRIT/NORMAL), `SMSG_ATTACK_SWING_ERROR` (texto "fuera de alcance"…) y `SMSG_COMBAT_STATE` (indicador de combate).

## Log
L1. Petición original, palabra por palabra: "Implementa ICombat (contracts/s05_combat.hpp) con: selección de objetivo; ataque automático con velocidad de arma; alcance cuerpo a cuerpo y a distancia medido de borde a borde (IVisibility::distance); tabla de ataque: fallo, esquiva, parada, bloqueo, golpe crítico y golpe normal; mitigación por armadura con la fórmula de la spec; estado de combate con salida a los 5 s; amenaza; etiquetado (tap) de criaturas; JcJ según zona (IZones::pvp_allowed) y protección de novato hasta nivel 10. Integración: Salud y armadura vía IUnitStats. Si la salud llega a 0: en jugadores, IDeath::kill_player; en criaturas, publica CreatureKilled (con tapped_by) y despawn o estado de cadáver, que lo decide el sistema 08 (ICreatures). Publica DamageDealt, EnteredCombat y LeftCombat. El daño de arma sale del objeto equipado: IInventory::equipped_item + IItems::info. Si al contrato ItemInfo le falta daño o velocidad de arma, añádelo al final y apúntalo. Opcodes en shared/protocol/opcodes/05-combat.json (0x0500-0x05FF): CMSG_SET_SELECTION, CMSG_ATTACK_START, CMSG_ATTACK_STOP, SMSG_ATTACK_START/STOP y SMSG_DAMAGE_LOG (atacante, víctima, cantidad, escuela, tipo de resultado, crítico), enviados a los cercanos con IVisibility. Usa números aleatorios con semilla inyectable para tests deterministas."
L2. Decisión: la salida de combate es a los 5 s (petición) en vez de los 6 s de la spec; la constante vive en datos (`out_of_combat_ms`). Spec actualizada.
L3. Decisión: `deal_damage` manda siempre `SMSG_DAMAGE_LOG` (con `spell_id`), así el 06 no necesita su propio registro de daño para lo que pasa por `deal_damage`. La escuela viaja como el `DamageSchool` de `game_events.hpp` (u8).
L4. Decisión: el disparo automático se pide con `CMSG_ATTACK_START.ranged = 1` y exige arma a distancia equipada (ranura 16); usa la velocidad de esa arma y el alcance `LONG`.
L5. Decisión: los jugadores atacan a criaturas sin facción o de otra facción; las criaturas de su facción no son atacables. Jugador contra jugador: facciones distintas, ambos de nivel ≥ 10 y `IZones::pvp_allowed`.
L6. El worktree original se perdió tras un corte por límite de uso antes del primer commit; se rehízo en `.claude/worktrees/sistema-05-combate` desde la punta de `feature/esqueleto-del-servidor` (54406f2, con 02, 10, 21 y 22 ya unidos).
L7. Pruebas: `tools/server.ps1 test` en verde (188 tests, 23 de combate) y `protocol_generated_up_to_date`.
