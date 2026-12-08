# Sistema 24 · Persistencia (v0.1)
Spec de la persistencia y su v0.1: guardado periódico escalonado y por eventos, generador de GUID, purga de borrados, copias en caliente, métricas de la base, `tf_dbtool` y validación de contenido. Fuera: pool de varios hilos, PostgreSQL, escritura solo de lo cambiado.
Rama: worktree-agent-aff64c230a46f8edf (desde feature/esqueleto-del-servidor) · Runner de tests: `powershell -ExecutionPolicy Bypass -File tools/server.ps1 test` y `server/build/bin/tf_tests.exe persistence` (o `db_`, `guid`, `content_`)

## Specs
S1. Spec: "Escribe docs/sistemas/24-persistencia.md siguiendo docs/sistemas/_plantilla.md" documentando "Database, Transaction, DbWorker asíncrono con callbacks en el tic y modo síncrono para tests", "Migraciones NN_MMM_*.sql con hash en schema_migrations", "CharacterStore con CharacterPart", "Contenido como JSON de solo lectura en server/data/", "Bases auth y characters en SQLite (WAL); auth compartida entre authserver y worldserver" y "El camino a Postgres: qué SQL evitar, sin cambiar las interfaces".
    Aceptación: el documento existe con todas las secciones de la plantilla. Comprobación: lectura.
S2. "Guardado periódico: escalonado al azar (0,5×-1,5× de Persistence.PlayerSaveIntervalSeconds, por defecto 90 s, como TC), guardado al salir … y guardado inmediato tras eventos importantes …: LevelUp, ItemLooted de calidad poco común o más (si lo sabes), QuestCompleted y BreachBattleResolved."
    Aceptación: spec R9-R13. Comprobación: tests `persistence_scheduler_*`, `persistence_periodic_*`, `persistence_event_*`.
S3. "Generador de GUIDs: semilla desde MAX(guid) al arrancar, por tipo (personajes por AUTOINCREMENT; objetos y otros por un generador)." Ofrecido en `World::guids()`.
    Aceptación: R14-R15. Comprobación: test `guid_generator_*` (tras reiniciar).
S4. "Purga de personajes borrados: deleted_at y purge_at con CharDelete.KeepDays."
    Aceptación: R16-R18. Comprobación: test `persistence_purge_*`.
S5. "Copias de seguridad en caliente: SQLite online backup API, periódicas y con retención, y un comando o herramienta."
    Aceptación: R19-R20. Comprobación: tests `db_backup_*`, `persistence_periodic_backup_*`.
S6. "Métricas de la base de datos: profundidad de la cola, duración de los trabajos, errores."
    Aceptación: R5 y evento `db.stats`. Comprobación: test `db_worker_stats_*`.
S7. "Varios hilos: DbWorker es un solo hilo por base; si lo amplías a un pool, mantén el modo síncrono y el orden por personaje." Decisión: se mantiene un hilo por base (documentado en la spec).
S8. "Herramienta de línea de comandos tf_dbtool: aplicar migraciones, ver el estado, hacer backup y comprobar integridad (PRAGMA integrity_check)."
    Aceptación: R21. Comprobación: tests `db_migration_status_*`, `db_integrity_*` y ejecución manual de `tf_dbtool`.
S9. "Validación de contenido al arrancar: un helper que valide un JSON contra campos requeridos, para que los demás sistemas lo usen."
    Aceptación: R22. Comprobación: test `content_validation_*`.
S10. Observabilidad: eventos y contadores de la sección "Observabilidad" de la spec.

## Tasks
- T1 | S1 | Spec docs/sistemas/24-persistencia.md · principal | hecho | commit: 11ed857
- T2 | S6 | Métricas del DbWorker (cola, duración, errores) · principal | hecho (tests db_worker_stats_*) | commit: 1ddd8c9
- T3 | S5, S8 | Backup/restore, integridad y estado de migraciones en common/db · principal | hecho (tests db_backup_*, db_integrity_*, db_migration_status_*) | commit: 1ddd8c9
- T4 | S3 | GuidGenerator en el núcleo y World::guids() · principal | hecho (tests guid_generator_*) | commit: 071dd59
- T5 | S9 | validate_records para el contenido · principal | hecho (tests content_validation_*) | commit: 36f147b
- T6 | S2 | Sistema s24_persistence: guardado escalonado, por eventos y al salir · principal | hecho (tests persistence_scheduler_*, persistence_periodic_*, persistence_event_*) | commit: d60aba4
- T7 | S4 | Purga de personajes borrados · principal | hecho (tests persistence_purge_*) | commit: d60aba4
- T8 | S5, S6, S10 | Copias periódicas con retención y evento db.stats · principal | hecho (test persistence_periodic_backup_*) | commit: d60aba4
- T9 | S8 | tf_dbtool · principal | hecho (ejecución manual de los 5 comandos) | commit: f626c32

## Cambios fuera de mi sistema
- `server/src/common/db/` (núcleo, asignado a este sistema): `DbWorkerStats` + `DbWorker::stats()/take_stats()`; `Database::backup_to()` e `integrity_check()`; nuevos `backup.hpp/.cpp`; `migration_status()` en `migrations.hpp`. Ninguna firma existente cambia.
- `server/src/game/core/guid_generator.hpp/.cpp` (nuevo) y `World::guids()` (miembro y accesor añadidos en `world.hpp/.cpp`).
- `server/src/game/core/content_schema.hpp/.cpp` (nuevo): `FieldRule`, `validate_records()`, `check_records()`.
- `server/src/game/core/contracts/s24_persistence.hpp` (nuevo): `IPersistence` (`request_save`, `purge_at`, `backup_now`).
- `server/CMakeLists.txt`: `backup.cpp` en `tf_common` y el ejecutable `tf_dbtool` (`server/tools/dbtool/main.cpp`).
- Notas para otros sistemas:
  - 02: no hace falta guardar en el logout ni purgar: 24 guarda en `PlayerLeavingWorld` y purga los personajes con `deleted_at`. `CharDelete.KeepDays` se define en `s24_persistence.conf.dist` (no lo redefináis); el plazo para `SMSG_CHAR_ENUM` sale de `IPersistence::purge_at(deleted_at)`. Actualizar `auth.realm_characters` al purgar (R24 de 02) queda para 02.
  - 09/10 y quien guarde GUID: declarar sus columnas en `install()` con `world.guids().add_source(GuidType::item, "tabla", "columna")` e implementar `IItems::next_item_guid()` con `world.guids().next(GuidType::item)`.
  - Todos: validar su contenido con `check_records(world.content(), json, reglas, "sNN/archivo.json")` y dar `erase` a su `CharacterPart` para que la purga borre sus filas.

## Peticiones al cliente
- Ninguna: la persistencia no tiene opcodes.

## Log
L1. Petición original, palabra por palabra: "=== TU SISTEMA: 24 · Persistencia, carpeta s24_persistence (+ server/src/common/db/). LA SPEC NO EXISTE AÚN: escríbela tú primero === Escribe docs/sistemas/24-persistencia.md siguiendo docs/sistemas/_plantilla.md, basándote en docs/arquitectura/referencia-azerothcore-trinitycore.md (sección 4) y en lo YA implementado. La spec debe documentar: - Database, Transaction, DbWorker asíncrono con callbacks en el tic y modo síncrono para tests. - Migraciones NN_MMM_*.sql con hash en schema_migrations. - CharacterStore con CharacterPart. - Contenido como JSON de solo lectura en server/data/ (equivalente a la base world). - Bases auth y characters en SQLite (WAL); auth compartida entre authserver y worldserver. - El camino a Postgres: qué SQL evitar, sin cambiar las interfaces. **Implementa la v0.1:** - **Guardado periódico:** escalonado al azar (0,5×-1,5× de Persistence.PlayerSaveIntervalSeconds, por defecto 90 s, como TC), guardado al salir (ya lo hace World::shutdown para todos) y guardado inmediato tras eventos importantes (como AdditionalSaves de AC): LevelUp, ItemLooted de calidad poco común o más (si lo sabes), QuestCompleted y BreachBattleResolved. - **Generador de GUIDs:** semilla desde MAX(guid) al arrancar, por tipo (personajes por AUTOINCREMENT; objetos y otros por un generador). Ofrécelo como servicio o en el World y apúntalo. - **Purga de personajes borrados:** deleted_at y purge_at con CharDelete.KeepDays. - **Copias de seguridad en caliente:** SQLite online backup API, periódicas y con retención, y un comando o herramienta. - **Métricas de la base de datos:** profundidad de la cola, duración de los trabajos, errores. - **Varios hilos:** DbWorker es un solo hilo por base; si lo amplías a un pool, mantén el modo síncrono y el orden por personaje. - **Herramienta de línea de comandos** tf_dbtool: aplicar migraciones, ver el estado, hacer backup y comprobar integridad (PRAGMA integrity_check). - **Validación de contenido al arrancar:** un helper que valide un JSON contra campos requeridos, para que los demás sistemas lo usen. **Tests:** guardado escalonado con reloj inyectable, guardado por evento, purga, backup y restauración, y GUIDs tras reiniciar."
L2. Decisiones: un hilo por base (el orden FIFO ya garantiza el orden por personaje); la purga usa tabla propia `character_purge` para no tocar la tabla `characters` de 02; el generador de GUID vive en el World (núcleo) porque los sistemas declaran sus tablas en `install()`, antes de que exista el servicio de 24; tras `BreachBattleResolved` se guarda a todos los conectados porque el evento no lleva participantes.
L3. Pruebas: `tools/server.ps1 test` en verde (82 tests de tf_tests + comprobación del protocolo). `tf_dbtool` probado a mano: migrate, status, check, backup, restore, error de base inexistente (salida 1) y uso (salida 2).
L4. Las carpetas temporales de los tests son únicas por proceso (`tests/s24_temp.hpp`, sufijo aleatorio), por petición del coordinador; no existía `tests/support/temp_dir.hpp` en esta rama.
