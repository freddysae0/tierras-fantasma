# Sistema 08 · Criaturas y PNJ
Implementa `ICreatures` (contrato `server/src/game/core/contracts/s08_creatures.hpp`) en `server/src/game/systems/s08_creatures/`: plantillas en datos, puntos de aparición (fijos y sembrados), reaparición, IA básica (merodeo, agresión, persecución, correa, evasión, huida, ayuda, guardias), cadáveres y conversación con PNJ (gossip). Queda fuera lo marcado v0.2/v0.3 y lo que la spec deja para más adelante: A\* (v0.1 usa línea recta con `ITerrain::is_walkable`), `creature_spell`, textos de jefe, `SMSG_MONSTER_MOVE` (el 21 difunde el movimiento con `relocate`) y reglas de aparición por bioma y por trozo.
Rama: `feature/sistema-08-criaturas` · Runner de tests: `powershell -ExecutionPolicy Bypass -File tools/server.ps1 test` (solo los del sistema: `server/build/bin/tf_tests.exe creatures`).

## Specs
S1. "creature_template en datos (server/data/s08_creatures/): fauna y monstruos de la v0.1 con lore de 1347 + mitología, y PNJ de servicio (vendedor, entrenador, posadero, guardia, plañidera…) con npc_flags."
    Aceptación: `creature_templates.json` con la tabla de la decisión 26 y los PNJ; el servidor no arranca si una plantilla es inválida (R1). Comprobación: `creatures_data_*`.
S2. "Puntos de aparición: en datos y, cuando exista, por generación (pide a ITerrain la región; de momento genera puntos con semilla alrededor de coordenadas de datos)." Deterministas (R2), en casilla transitable y a 10 casillas o más de un cementerio (R3).
    Comprobación: `creatures_spawn_points_*`.
S3. "Reaparición con temporizador." R6-R8: por `spawn_id`, por rango o por dato; las raras, élites raras y jefes se guardan en `characters.creature_respawn`; si hay un jugador a menos de 2 casillas, se retrasa 10 s hasta 3 veces.
    Comprobación: `creatures_respawn_*`.
S4. "Nivel aleatorio entre min y max." (cruzado con el nivel de la región si se conoce, R4).
S5. "Al aparecer: world.add_creature y position; inicializa los stats si IUnitStats existe" y "Se envía a los clientes porque el sistema 21 escucha la aparición" (eventos `EntitySpawned`/`EntityDespawned`).
    Comprobación: `creatures_spawn_*`.
S6. "IA: estados idle, merodeo, aggro por radio (según niveles), persecución con ICombat (amenaza), correa (leash), evade y regreso a casa con regeneración; huida a poca vida para algunos tipos; llamada de ayuda; guardias." "El movimiento de las criaturas cambia su posición con IVisibility::relocate a la velocidad de los datos. Sin navegación compleja: línea recta comprobando ITerrain::is_walkable".
    Comprobación: `creatures_ai_*`.
S7. "Muerte y cadáveres: escucha CreatureKilled, deja el cadáver un tiempo (para el botín, sistema 12) y luego hace despawn y programa la reaparición." (R22: 5 min, 1 min si se despoja).
    Comprobación: `creatures_corpse_*`.
S8. "Opcodes en shared/protocol/opcodes/08-creatures.json (0x0800-0x08FF): CMSG_GOSSIP_HELLO (hablar con un PNJ), SMSG_GOSSIP_MENU (opciones según npc_flags) y lo que necesites para la interacción." R18: vivo, de su facción o neutral, a 4 casillas o menos; se cierra a más de 6.
    Comprobación: `creatures_gossip_*`, `creatures_query_*`.
S9. Observabilidad: logs `creature.evade` (entry, reason), `creature.rare_spawned`, `creature.boss_killed`, `content.creature_invalid`; métricas `creatures.spawned`, `creatures.respawned`, `creatures.killed`, `creatures.evade.<reason>`, `creatures.awake_ticks`, `gossip.rejected.<motivo>`.

## Tasks
- T1 | S1, S4 | Datos (plantillas, rangos, daño por nivel, menús) y su carga validada · principal | hecho | commit: adf7ed6, 85abdbc
- T2 | S8 | Opcodes 0x0800-0x08FF y regeneración del protocolo · principal | hecho | commit: 63909d3
- T3 | S2-S5, S7 | Servicio `ICreatures`: aparición, puntos fijos y sembrados, reaparición persistente, cadáveres · principal | hecho | commit: d394370, 85abdbc
- T4 | S6 | IA: máquina de estados, agresión, persecución, correa, evasión, huida, ayuda, guardias · principal | hecho | commit: 85abdbc
- T5 | S8 | Gossip (hola, menú, opción, cierre por distancia) y consulta de plantillas · principal | hecho | commit: 85abdbc
- T6 | S9 | Spec actualizada, estado "implementado (v0.1)" · principal | hecho | commit: este documento

## Cambios fuera de mi sistema
- `contracts/s08_creatures.hpp` (mi contrato): campos nuevos al final de `CreatureInfo` (subname, faction, flags_extra, type, family, money_min/max, combat_radius, gossip_menu_id, skinnable…), enum `CreatureFlagExtra`, `CreatureAttack` + `attack_info()` (copiados tal cual de la rama del 05 para que la mezcla no choque) y métodos nuevos con cuerpo por defecto: `is_evading`, `can_interact`, `corpse_looted`, `is_corpse`.
- `contracts/s03_stats.hpp`: copiado de la versión del 03 (con `init_creature` y `CreatureStatMods`), idéntico a la principal.
- `contracts/s05_combat.hpp`: copiados los métodos con cuerpo por defecto que añade el 05 (`start_attack`, `stop_attack`, `victim_of`, `clear_threat`, `remove_threat`…), idénticos a su rama.
- `game_events.hpp`: al final, `GossipOptionSelected { player, npc, action }` (11, 06, 10, 17, 07 y 16 lo escuchan para abrir su ventana) y `CreatureEvaded { creature }`.
- `server/sql/characters/08_001_creatures.sql`: tabla `creature_respawn`.

## Peticiones al cliente
- Opcodes nuevos del 08: `CMSG_GOSSIP_HELLO`, `SMSG_GOSSIP_MENU`, `CMSG_GOSSIP_SELECT_OPTION`, `SMSG_GOSSIP_CLOSE`, `SMSG_GOSSIP_FAILED`, `CMSG_CREATURE_QUERY`, `SMSG_CREATURE_QUERY_RESPONSE`, `SMSG_AI_REACTION` (enums `GossipAction`, `GossipFailure`, `AiReaction`).
- Al hacer clic derecho sobre un `OBJECT_NPC`, enviar `CMSG_GOSSIP_HELLO`; enseñar el menú con las opciones recibidas; al elegir, `CMSG_GOSSIP_SELECT_OPTION`; cerrar la ventana con `SMSG_GOSSIP_CLOSE`.
- `CMSG_CREATURE_QUERY` la primera vez que ve un `template_id` de criatura (nombre, subnombre, rango para el marco de élite/rara/jefe, `sprite_key`), cacheable.
- `SMSG_AI_REACTION` para el "!" de agresión, la huida y la evasión.

## Pendiente (para el 21 y versiones siguientes)
- El 21 manda la velocidad de las criaturas en `SMSG_OBJECT_CREATE` con su componente privado `MoveSpeed`; el 08 mueve a la velocidad de la plantilla pero no puede fijar ese componente. Haría falta `IVisibility::set_speed` en el contrato.
- A\*, `creature_spell`, textos de criatura, reglas por bioma y trozo, `settlement_npc_rule` y `breach_spawn_modifier` (v0.1 tardía, cuando el 17 y el 22 den aldeas y biomas por trozo).

## Log
L1. Petición original, palabra por palabra: "Implementa ICreatures (contracts/s08_creatures.hpp). **Datos y aparición:** creature_template en datos (server/data/s08_creatures/): fauna y monstruos de la v0.1 con lore de 1347 + mitología, y PNJ de servicio (vendedor, entrenador, posadero, guardia, plañidera…) con npc_flags. Puntos de aparición: en datos y, cuando exista, por generación (pide a ITerrain la región; de momento genera puntos con semilla alrededor de coordenadas de datos). Reaparición con temporizador. Nivel aleatorio entre min y max. Al aparecer: world.add_creature y position; inicializa los stats si IUnitStats existe (añade al contrato de 03 un método de inicialización de criatura si falta). Se envía a los clientes porque el sistema 21 escucha la aparición. Añade al final de game_events.hpp un evento CreatureSpawned/CreatureDespawned si no hay otro mecanismo, y apúntalo. **IA:** estados idle, merodeo, aggro por radio (según niveles), persecución con ICombat (amenaza), correa (leash), evade y regreso a casa con regeneración; huida a poca vida para algunos tipos; llamada de ayuda; guardias. El movimiento de las criaturas cambia su posición con IVisibility::relocate a la velocidad de los datos. Sin navegación compleja: línea recta comprobando ITerrain::is_walkable, como en la spec. **Muerte y cadáveres:** escucha CreatureKilled, deja el cadáver un tiempo (para el botín, sistema 12) y luego hace despawn y programa la reaparición. **Opcodes** en shared/protocol/opcodes/08-creatures.json (0x0800-0x08FF): CMSG_GOSSIP_HELLO (hablar con un PNJ), SMSG_GOSSIP_MENU (opciones según npc_flags) y lo que necesites para la interacción. El SMSG_OBJECT_CREATE de criaturas lo envía el sistema 21 (tipo OBJECT_CREATURE/OBJECT_NPC, template_id = entry)."
L2. Corrección del coordinador: "El 21 añadió a game_events.hpp EntitySpawned y EntityDespawned: publícalos al aparecer y desaparecer una criatura, y mueve las criaturas con IVisibility::relocate. No crees eventos CreatureSpawned propios. […] El 03 añadió a IUnitStats un init_creature(nivel, rango, mods) […] El 22 ofrece en ITerrain find_walkable_near, region y points_of_interest para colocar puntos de aparición en tierra." Decisión: el worktree original desapareció sin cambios; se rehízo en `feature/sistema-08-criaturas` desde la principal actual.
L3. Pruebas: `server/build/bin/tf_tests.exe creatures` → 30 tests del sistema en verde; la batería completa (`tools/server.ps1 test`) → 261 tests unitarios y el de protocolo generado en verde.
L4. Decisiones: ver "Implementación v0.1" en `docs/sistemas/08-criaturas-y-pnj.md` (apariciones ancladas a puntos de interés del 22, línea recta sin A\*, ataque cuerpo a cuerpo del 05 vía `start_attack` + `attack_info`, gossip por evento `GossipOptionSelected`).
