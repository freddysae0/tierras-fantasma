# Sistema 06 · Habilidades, talentos y auras (v0.1)
Implementa `ISpells` en `server/src/game/systems/s06_spells/`: hechizos en datos, lanzamiento (tiempo de lanzamiento, GCD, enfriamientos, coste, alcance), efectos v0.1, auras con sus reglas, rendimientos decrecientes en JcJ, libro por clase con entrenador, raciales, talentos (filas de nivel 10 y 20 con datos) y persistencia. Fuera: mascotas, formas del druida, canalizaciones, trampas, tótems, sigilo visible en la red (lo filtra 21/05), barra de acciones y todo lo marcado v0.2/v0.3 en la spec.
Rama: feature/sistema-06-habilidades · Runner de tests: `powershell -ExecutionPolicy Bypass -File tools/server.ps1 test` (solo este sistema: `server/build/bin/tf_tests.exe spells`)

## Specs
S1. Datos: "Todo es un hechizo, en datos (server/data/s06_spells/): spell_template con hasta 3 efectos". Los hechizos se cargan de JSON y se validan al arrancar (R1, R2: referencias y ciclos de `TRIGGER_SPELL`); un hechizo inválido impide arrancar.
    Aceptación: el sistema se instala con los datos reales; un ciclo A→B→A falla la validación. Comprobación: tests `spells_data_*`.
S2. Lanzamiento: "tiempo de lanzamiento e interrupción por movimiento (escucha EntityMoved); GCD y enfriamientos; coste de recurso (IUnitStats); alcance (IVisibility::distance)". Validación de conocer el hechizo (R4, `NOT_KNOWN`), control, silencio, GCD, enfriamiento, recurso, objetivo y alcance; el coste y el enfriamiento se aplican al terminar.
    Aceptación: tests `spells_cast_*`.
S3. Efectos v0.1: "daño directo y daño en el tiempo, vía ICombat::deal_damage; curación; auras de atributo (aura_stat_modifier); aturdir, inmovilizar, silenciar y miedo, con rendimientos decrecientes en JcJ; escudos". Escalado R3 (`base + por_nivel × (min(nivel, max) − nivel_hechizo)`).
    Aceptación: tests `spells_effect_*`, `spells_dr_*` (casos 2, 8, 13, 14, 15 de la spec).
S4. Auras: "refresco y acumulación, disipación (Magia, Maldición, Veneno y Peste)", más convivencia de periódicos, grupos exclusivos, límite de 32, muerte (R11) y cancelación (R12).
    Aceptación: tests `spells_aura_*` (casos 9, 10, 11, 12, 16, 18, 19).
S5. Libro y entrenador: "libro de habilidades por clase: las de los niveles 1-20 en la v0.1, unas 6-10 por clase para las 10 clases, con nombres propios del juego; se aprenden en el entrenador, con coste en IMoney; habilidades raciales (docs/lore/razas.md)". Personaje nuevo conoce las de nivel 1 y su racial (R6); el entrenador valida clase, nivel, ya conocido y moneda (R5).
    Aceptación: tests `spells_book_*`, `spells_trainer_*` (casos 1, 3, 4, 5).
S6. Talentos: "talentos de 6 filas en los niveles 10, 20, 30, 40, 50 y 60 (decidido), con 3 opciones; datos al menos para las filas de nivel 10 y 20". R7 y R8 (zona de descanso, fuera de combate, 30 s entre cambios, quitar auras del anterior).
    Aceptación: tests `spells_talent_*` (casos 6 y 7).
S7. Persistencia: "character_spell, character_aura con el tiempo restante y talentos".
    Aceptación: test `spells_persist_*` (caso 17).
S8. Opcodes en `shared/protocol/opcodes/06-spells.json` (0x0600-0x06FF): "CMSG_CAST_SPELL, SMSG_SPELL_START, SMSG_SPELL_GO, SMSG_SPELL_FAILED (con motivo enum), CMSG_CANCEL_CAST, SMSG_AURA_UPDATE, SMSG_SPELLBOOK, CMSG_LEARN_TALENT, SMSG_TALENTS y SMSG_COOLDOWN. Publica SpellCast, AuraApplied y AuraRemoved." Además los del entrenador y `CMSG_CANCEL_AURA`.
    Aceptación: `gen.py --check` en verde y tests de cada opcode.
S9. Observabilidad: logs `spell.learned`, `talent.changed`, `aura.limit_reached`, `content.spell_invalid`, `spell.not_known_attempt`; métricas `spell_cast_total`, `dr_immune_total`, `dispel_total`.
    Aceptación: el test de `NOT_KNOWN` comprueba la métrica.

## Tasks
- T1 | S1 | principal: carga y validación de los datos de hechizos (tests primero) | hecho | commit: 617e437
- T2 | S8 | principal: opcodes 06-spells.json y generación | hecho | commit: cc92a2f
- T3 | S2, S3 | principal: lanzamiento, enfriamientos, efectos de daño y curación | hecho | commit: 617e437
- T4 | S3, S4 | principal: auras (reglas, periódicos, controles, rendimientos decrecientes, escudos, disipación) | hecho | commit: 617e437
- T5 | S5, S6 | principal: libro, entrenador, raciales y talentos | hecho | commit: 617e437
- T6 | S7 | principal: persistencia (character_spell, character_talent, character_aura) | hecho | commit: 617e437
- T7 | S1, S5, S6 | principal: contenido de las 10 clases (niveles 1-20), raciales y talentos de las filas 10 y 20 | hecho | commit: c1044f2
- T8 | S1-S9 | principal: spec actualizada, estado "implementado (v0.1)" | hecho | commit: (este)

## Cambios fuera de mi sistema
- `game/core/contracts/s06_spells.hpp` (mío, ampliado al final con implementación por defecto): `ControlFlag` y `control_flags()`, `AuraModifier` y `aura_modifier()`, `absorb_damage()`, `send_auras_to()`, `is_casting()`, `interrupt_cast()`.
- `game/core/contracts/s08_creatures.hpp`: campo `trainer_id` al final de `CreatureInfo` (el `trainer_id` de `creature_template` de WoW). **Petición a 08:** rellenarlo desde sus datos para los entrenadores de clase (ids 1-10 = clase).
- **Petición a 05:** `ICombat::deal_damage` debe llamar a `ISpells::absorb_damage(victim, amount, school)` después de armadura y resistencias (escudos e inmunidad de Escudo de fe); y no auto-atacar con `control_flags` aturdido/miedo/dormido/incapacitado/pacificado. Aplicar `aura_modifier(damage_done_pct / damage_taken_pct)` al daño cuerpo a cuerpo.
- **Petición a 21:** ignorar el movimiento del cliente con `control_flags` aturdido, inmovilizado, miedo, dormido o incapacitado (R16, R17); multiplicar la velocidad por `1 + aura_modifier(speed_pct)/100` (o llamar a `IMovement::set_speed`); no enviar unidades con `control_stealthed`/`control_invisible` (R18); llamar a `send_auras_to` al hacer visible una unidad.
- **Petición a 03:** `aura_stat_modifier` ya suma los MOD_STAT por código (0-4 = `Stat`); los códigos `stat_mod` de 03 (armadura, PA, PH…) funcionan con `"stat_mod": N` en el efecto `MOD_STAT` de los datos. Tras la mezcla, 06 debería usar `IUnitStats::secondary_power` en lugar de su contador propio de Ventaja/Temple; y 03 debería aplicar `aura_modifier(power_regen_pct)`.
- **Petición a 11:** el aura `20007` (Buen precio, goblins) marca un 10 % mejor de precios: `has_aura(player, 20007)`.
- Migración nueva `server/sql/characters/06_001_spells.sql` y `server/config/worldserver.d/s06_spells.conf.dist`.

## Peticiones al cliente
- Opcodes nuevos 0x0600-0x060E (ya en `client/net/opcodes.gd`): barra de lanzamiento con `SMSG_SPELL_START`/`SMSG_SPELL_FAILED`, iconos de aura por hueco con `SMSG_AURA_UPDATE` (spell_id 0 = vaciar; flags 1 perjuicio, 2 cancelable, 4 oculta), libro con `SMSG_SPELLBOOK`, ventana de talentos con `SMSG_TALENTS`/`CMSG_LEARN_TALENT`, enfriamientos con `SMSG_COOLDOWN`, ventana del entrenador con `CMSG_TRAINER_LIST`/`SMSG_TRAINER_LIST`/`CMSG_TRAINER_BUY_SPELL`/`SMSG_TRAINER_BUY_RESULT`, y clic derecho en un bufo propio con `CMSG_CANCEL_AURA`.
- Nombres y descripciones de los hechizos: `server/data/s06_spells/texts_es.json` (copiarlo a `shared/data/` para el cliente lo decide el coordinador). Los iconos aún no existen.

## Log
L1. Petición original, palabra por palabra (encargo del coordinador): "=== TU SISTEMA: 06 · Habilidades, talentos y auras (docs/sistemas/06-habilidades-talentos-y-auras.md), carpeta s06_spells === Implementa ISpells (contracts/s06_spells.hpp). "Todo es un hechizo, en datos" (server/data/s06_spells/): spell_template con hasta 3 efectos. **Funcionamiento de los hechizos:** tiempo de lanzamiento e interrupción por movimiento (escucha EntityMoved); GCD y enfriamientos; coste de recurso (IUnitStats); alcance (IVisibility::distance). **Efectos v0.1:** daño directo y daño en el tiempo, vía ICombat::deal_damage; curación; auras de atributo (aura_stat_modifier); aturdir, inmovilizar, silenciar y miedo, con rendimientos decrecientes en JcJ; escudos. **Reglas de auras:** refresco y acumulación, disipación (Magia, Maldición, Veneno y Peste). **Libro y talentos:** libro de habilidades por clase: las de los niveles 1-20 en la v0.1, unas 6-10 por clase para las 10 clases, con nombres propios del juego; se aprenden en el entrenador, con coste en IMoney; habilidades raciales (docs/lore/razas.md); talentos de 6 filas en los niveles 10, 20, 30, 40, 50 y 60 (decidido), con 3 opciones; datos al menos para las filas de nivel 10 y 20. **Persistencia:** character_spell, character_aura con el tiempo restante y talentos. **Opcodes** en shared/protocol/opcodes/06-spells.json (0x0600-0x06FF): CMSG_CAST_SPELL, SMSG_SPELL_START, SMSG_SPELL_GO, SMSG_SPELL_FAILED (con motivo enum), CMSG_CANCEL_CAST, SMSG_AURA_UPDATE, SMSG_SPELLBOOK, CMSG_LEARN_TALENT, SMSG_TALENTS y SMSG_COOLDOWN. Publica SpellCast, AuraApplied y AuraRemoved."
L2. Contradicción en la spec: la sección "Talentos (sistema)" decía filas en 5…30; la decisión 5, R7 y el encargo dicen 10…60. Se aplica 10…60 y se corrige la sección.
L3. Decisiones de la implementación v0.1 apuntadas en la spec, sección "Implementación v0.1 (decisiones)": datos en JSON, identificadores, efecto `DISPEL_MECHANIC`, aura `DUMMY`, atributo `PHYSICAL`, coeficientes sobre Fuerza/Intelecto, Ventaja/Temple en 06 hasta la mezcla con 03, escudos vía `absorb_damage`, opcodes que sustituyen a los de la spec y lo que queda fuera.
L4. Corrección por el camino: los ids de las raciales (9001-9008) chocaban con los del druida (clase 9); pasan a 20001-20008. Lo detectó la validación de datos al arrancar (test `spells_data_real_content...`).
L5. Nota del coordinador (sistema 03): `aura_stat_modifier` se consulta con los códigos `stat_mod` de su contrato (0-4 son los `Stat`). Compatible: `MOD_STAT` suma por el código que lleve en `misc`.
L6. Verificación: `tools/server.ps1 test` en verde (86 tests unitarios, 35 de este sistema, y `protocol_generated_up_to_date`).
