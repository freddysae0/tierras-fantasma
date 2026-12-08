# Sistema 03 · Atributos y recursos
Implementa la v0.1 de [`docs/sistemas/03-atributos-y-recursos.md`](../../docs/sistemas/03-atributos-y-recursos.md) en `server/src/game/systems/s03_stats/`: atributos primarios y derivados, salud, maná, ira, energía, foco, Ventaja y Temple, regeneración, sentarse, persistencia de la salud y el recurso, y el contrato `IUnitStats` para el resto de sistemas. Fuera: formas del druida (v0.2), comida y bebida (v0.2, la ponen auras y objetos), bonos raciales de batalla.
Rama: worktree-agent-a34331a499cc353a6 (desde feature/esqueleto-del-servidor) · Runner de tests: `powershell -ExecutionPolicy Bypass -File tools/server.ps1 test` y `server/build/bin/tf_tests.exe s03`

## Specs
S1. "Implementa IUnitStats (game/core/contracts/s03_stats.hpp) y provéelo." El sistema provee `IUnitStats` en `install()`, y tanto jugadores como criaturas tienen atributos.
    Aceptación: `world.services().get<IUnitStats>()` no es nulo con `s03_stats` instalado; salud, recurso, atributos y armadura responden para un jugador y para una criatura. Comprobación: tests `s03_service_*`.
S2. "tablas por clase y nivel del 1 al 60 [...]; bonus raciales; tipo de recurso por clase". Contenido en `server/data/s03_stats/` generado por `tools/stats/gen_s03_stats.py` a partir de los valores de nivel 1 y crecimiento de la spec (R2, R20). Si falta una fila de clase y nivel, el worldserver no arranca y emite `content.stats_missing`.
    Aceptación: casos de prueba 1 y 4 de la spec. Comprobación: tests `s03_data_*`.
S3. "salud y recurso a partir de atributos; conversión de puntuaciones a porcentaje; armadura." Fórmulas R3, R4, R5, R7, R19 y la tabla de valores derivados.
    Aceptación: casos 1, 2, 3, 14 y 18. Comprobación: tests `s03_formula_*`.
S4. "regeneración por tic dentro y fuera de combate; ira que se gana con el daño y decae fuera de combate." R9-R14, regeneración perezosa en tics de 2 s (salud, maná, ira, Ventaja, Temple) y continua (energía, foco); sentarse (×1,33) con `CMSG_STAND_STATE_CHANGE`.
    Aceptación: casos 5-11 y 17. Comprobación: tests `s03_regen_*` y `s03_rage_*`.
S5. "Recalcula los totales con el equipo (pide a IInventory e IItems si existen) y con las auras (ISpells::aura_stat_modifier). Escucha LevelUp: recalcula y llena salud y recurso." Al cambiar el equipo en combate la salud conserva el porcentaje y no sube.
    Aceptación: caso 13 y tests con falsos de IInventory, IItems e ISpells. Comprobación: tests `s03_recalc_*`.
S6. "Las criaturas reciben un componente al aparecer: ofrece un método [...] para inicializarlas a partir de nivel y rango; el sistema 08 lo usará." `IUnitStats::init_creature(creature, level, rank, mods)` con tablas propias por nivel y rango.
    Aceptación: una criatura élite tiene ×3 de salud que una normal del mismo nivel. Comprobación: test `s03_creature_*`.
S7. "SMSG_UNIT_STATS para el propio jugador (atributos, salud, recurso) y SMSG_UNIT_HEALTH para cercanos". Opcodes en `shared/protocol/opcodes/03-stats.json` (0x0300-0x03FF); la regeneración se envía como mucho una vez cada 2 s y los gastos y daños en el mismo tic (R16, R18).
    Aceptación: tests con `FakeClient` que leen los paquetes. Comprobación: tests `s03_packets_*`.
S8. "Persistencia: CharacterPart con la salud y el recurso actuales." Tabla `character_stats`; al volver se aplica la regeneración pendiente como fuera de combate (R17).
    Aceptación: caso 15. Comprobación: test `s03_persistence_*`.
S9. Observabilidad: log `content.stats_missing` (error, al arrancar: `class`, `level`, `table`), `power.anomaly` (`guid`, `power_type`, `value`, `max`, `source`), `stats.recalculated` muestreado (1 de cada 100) con `guid`, `trigger`, `duration_us`; métricas `stats_recalc_total.<trigger>`, `power_spent_total.<power>`, `ooc_regen_ticks_total`, `stand_state.rejected`.
    Aceptación: test que comprueba los contadores. Comprobación: test `s03_metrics_*`.

## Tasks
- T1 | S2 | principal: script generador y datos de `server/data/s03_stats/`; carga y validación (tests primero) | hecho | commit: 8385ca4
- T2 | S1, S3, S7 | principal: contratos ampliados (IUnitStats, IItems) y opcodes 0x0300-0x0304 | hecho | commit: 6314e79
- T3 | S1, S3-S6, S8, S9 | principal: fórmulas, servicio IUnitStats, regeneración, ira, sentarse, recálculo, criaturas, paquetes, CharacterPart y métricas (30 tests) | hecho | commit: 3dd69dd
- T4 | todas | principal: spec a "implementado (v0.1)" con las decisiones; este documento | hecho | commit: (este)

## Cambios fuera de mi sistema
- `game/core/contracts/s03_stats.hpp` (contrato propio): añadidos al final `SecondaryPower`, `CombatRating`, `stat_mod::*` (códigos de `ISpells::aura_stat_modifier` más allá de 0-4), `UnitStatBonuses`, `DerivedStats`, `CreatureStatMods` y los métodos `secondary_power_type`, `secondary_power`, `modify_secondary_power`, `derived`, `rating_to_percent`, `init_creature`, `is_sitting` y `stand_up`, **todos con implementación por defecto** para no romper los falsos de `IUnitStats` que escriban otros sistemas.
- `game/core/contracts/s09_items.hpp` (de 09): `#include` de `s03_stats.hpp` y método nuevo al final `virtual UnitStatBonuses stat_bonuses(std::uint32_t item_id) const` (por defecto, vacío). 09 debe implementarlo con los atributos, armadura, puntuaciones, velocidad de arma y `shield` de cada plantilla; y devolver vacío (o 03 debe saberlo) para objetos rotos (R19 de 09): pendiente, porque 03 solo ve el id de plantilla.
- Para 06: `aura_stat_modifier(unit, code)` usa los códigos de `stat_mod` (0-4 atributos, 5 salud máxima, 6 recurso máximo, 7 armadura, 8-9 poder de ataque, 10 poder con hechizos, 11 maná cada 5 s, 12-17 resistencias, 20-28 puntuaciones). 06 debe publicar `AuraApplied`/`AuraRemoved` (03 recalcula al oírlos).
- Para 05: 03 da la ira escuchando `DamageDealt` (no la deis en 05) y usa `ICombat::in_combat` para la regeneración. `derived()` da crítico, esquiva, parada, bloqueo, precisión, celeridad y poder de ataque.
- Para 08: llamar a `IUnitStats::init_creature(c, nivel, rango, {health_mod, mana_mod, armor_mod, regen_health})` al aparecer. Si no se llama, la criatura se inicializa sola como normal de su nivel la primera vez que alguien la consulta.
- Para 02: publicar `PlayerEnteredWorld` después de aplicar los `CharacterPart` (03 inicializa ahí con la salud guardada y envía `SMSG_UNIT_STATS`).
- Para 10: publicar `ItemEquipped`/`ItemUnequipped` o llamar a `recalculate()`. Ranuras de equipo 0-16.
- `tools/stats/gen_s03_stats.py` (nuevo) y `server/sql/characters/03_001_stats.sql` (nuevo).

## Peticiones al cliente
- `SMSG_UNIT_HEALTH` (guid, salud y máximo, tipo de recurso, recurso y máximo, puntos secundarios): barras de salud y recurso del propio jugador, del objetivo y de las placas de nombre. Color de la barra por `power_type`: 1 maná (azul), 2 ira (rojo), 3 energía (amarillo), 4 foco (naranja), 0 sin barra. Puntos de Ventaja (pícaro, 0-5) o Temple (monje, 0-4) junto al marco del jugador.
- `SMSG_UNIT_STATS`: hoja de personaje (atributos base y total, salud y recurso máximos, armadura, poder de ataque cuerpo a cuerpo y a distancia, poder con hechizos, crítico, esquiva, parada, bloqueo y su valor, celeridad, precisión, maná cada 5 s y seis resistencias). Pedirla con `CMSG_REQUEST_STATS` al abrir la hoja (como mucho 1 por segundo).
- Sentarse: tecla (como la X de WoW) que envía `CMSG_STAND_STATE_CHANGE` (0 de pie, 1 sentado); dibujar la postura según `SMSG_STAND_STATE_UPDATE` de cada unidad. Si se rechaza, el servidor devuelve la postura real. Al moverse, el servidor levanta al personaje.

## Log
L1. Petición original (del coordinador): "Implementa IUnitStats (game/core/contracts/s03_stats.hpp) y provéelo. Datos (server/data/s03_stats/): tablas por clase y nivel del 1 al 60 [...] Persistencia: CharacterPart con la salud y el recurso actuales."
L2. Tests escritos antes que el servicio (los cuatro archivos de `s03_stats/tests/`); el primer rojo fue de compilación (no existía `unit_stats.hpp`), no se vio un rojo por aserción. Tras implementar: 30 tests s03 en verde, estables en 15 ejecuciones seguidas.
L3. Suite completa (`tools/server.ps1 test`): 81 tests unitarios + protocolo al día, en verde. En una ejecución suelta de `tf_tests.exe` falló un test que no es de s03 (no se repitió en tres ejecuciones más; probablemente el e2e de red con la máquina cargada).
L4. Decisiones (detalladas en la spec, sección "Implementación v0.1"): datos JSON, enum de recurso del contrato, `SMSG_UNIT_HEALTH` a todos los cercanos con el recurso, tabla propia `character_stats`, ira siempre como mano principal, valores inventados de conversión y puntuaciones.
L5. Pendiente (v0.2 o fuera de alcance): formas del druida y `CMSG_SHAPESHIFT`, comida y bebida, mano secundaria en la ira, objetos rotos sin estadísticas (necesita a 09/10), estado de combate 6 s tras desconectar (de 05), muestreo de `stats.recalculated` por contador (1 de cada 100) y no al azar.
