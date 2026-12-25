# Persistencia

> **Estado:** implementado (v0.1). · **Versión del juego:** v0.1 · **Depende de:** esqueleto del servidor

## Qué es
Todo lo que guarda el estado del juego en disco y lo recupera: las bases de datos `auth` y `characters`, el contenido fijo del juego (objetos, criaturas, recetas…), las migraciones del esquema, la carga y el guardado de los personajes, los identificadores únicos (GUID), la purga de personajes borrados y las copias de seguridad. El jugador no lo ve, salvo cuando falla: si el servidor se cae, lo que pierde es lo que había desde el último guardado.

## Cómo lo hace WoW (y sus emuladores)
Resumen de [`referencia-azerothcore-trinitycore.md`](../arquitectura/referencia-azerothcore-trinitycore.md), sección 4:

- **Tres bases de datos:** `auth` (cuentas y reinos), `characters` (los personajes y todo lo suyo) y `world` (el contenido fijo). Cada una tiene un *pool* de conexiones con hilos asíncronos y sentencias preparadas. El resultado de una consulta asíncrona vuelve como *callback* al hilo dueño (el mundo o la sesión).
- **Carga al entrar:** `LoginQueryHolder` lanza unas 30 consultas. Cuando terminan todas, `HandlePlayerLogin` crea el jugador.
- **Guardado:** `Player::SaveToDB` escribe todo en **una transacción**. Cada jugador se guarda cada `PlayerSaveInterval` (90 s en TrinityCore, 15 min en AzerothCore), repartido al azar entre 0,5× y 1,5× para que no se guarden todos a la vez. AzerothCore guarda además justo después de eventos importantes (`PlayerSave.AdditionalSaves`: subir de nivel, botín valioso…). Y siempre al salir.
- **Borrado de personajes:** se borran del todo o se desvinculan de la cuenta. Los desvinculados se purgan pasados `CharDelete.KeepDays` días.
- **GUID:** un generador por tipo. Al arrancar se lee `SELECT MAX(guid)` de cada tabla (`ObjectMgr::SetHighestGuids`).
- **Migraciones:** el *updater* compara los `.sql` de unas carpetas con la tabla `updates` (nombre, hash, estado) y aplica los que faltan.
- **Contenido:** la base `world` se carga una vez al arrancar en almacenes de solo lectura (`ObjectMgr`).

## Decisiones para Tierras Fantasma

**Copiamos** el reparto en bases, el acceso asíncrono con callbacks en el hilo del mundo, la carga por partes, el guardado en una transacción, el escalonado al azar con el valor de TrinityCore (90 s), los guardados adicionales de AzerothCore, la purga tras `CharDelete.KeepDays`, el generador de GUID por tipo sembrado con `MAX(guid)` y las migraciones por archivo y hash.

**Adaptamos:**
- **SQLite** para empezar (un archivo por base, modo WAL) y **PostgreSQL** cuando haga falta, sin cambiar las interfaces. Es lo ligero que pide `AGENTS.md`: sin servidor de base de datos que instalar.
- **No hay base `world`:** el contenido son **archivos JSON en git** (`server/data/sNN_nombre/*.json`), de solo lectura, cargados al arrancar por `ContentStore`. Se revisan en los PR como cualquier código y no hay que sincronizar una base.
- **Un hilo por base** (`DbWorker`) en vez de un pool: el orden de los trabajos es el de llegada, así que los guardados de un mismo personaje nunca se adelantan unos a otros. Si un día no basta, se amplía a un pool que reparta por personaje (el mismo personaje, siempre el mismo hilo) y conserve el modo síncrono para los tests.
- **Carga y guardado por sistema** (`CharacterPart`): cada uno de los 24 sistemas lee y escribe solo sus tablas, y el `CharacterStore` los junta en un trabajo y una transacción.
- **Migraciones con nombre `NN_MMM_descripcion.sql`**, donde `NN` es el número del sistema: 24 sistemas añaden tablas en paralelo sin pisarse.
- **Purga en tabla propia** (`character_purge`): el sistema 02 marca el personaje con `characters.deleted_at`, y la persistencia calcula y guarda su `purge_at` la primera vez que lo ve. Cambiar `CharDelete.KeepDays` no mueve los plazos ya dados.
- **Guardado inmediato tras:** subir de nivel, conseguir un objeto de calidad poco común o mejor, completar una misión, gastar un objeto al usarlo (`ItemUsed`) y el final de una batalla de Brecha (se guarda a todos los conectados: es cada 6 horas).
- **Copias de seguridad en caliente** con la API de copia en línea de SQLite, periódicas y con retención, y la herramienta `tf_dbtool`.

**Dejamos fuera (v0.1):** el estado por objeto (sin cambios, cambiado, nuevo, borrado) para escribir solo lo cambiado: cada sistema decide cómo escribe sus tablas. El pool de varios hilos. PostgreSQL.

## Requisitos

**Bases de datos y acceso**
R1. Hay dos bases SQLite: `auth` (compartida por el authserver y el worldserver, que la abren a la vez gracias al modo WAL y `busy_timeout`) y `characters` (solo el worldserver). Se abren con `foreign_keys = ON`, `journal_mode = WAL` y `synchronous = NORMAL`.
R2. `Database` es una conexión; `Statement`, una sentencia preparada con parámetros `?1, ?2…`; `Transaction`, una transacción RAII (`BEGIN IMMEDIATE`) que se deshace si no se llama a `commit()`.
R3. `DbWorker` ejecuta los trabajos en un hilo propio con su conexión, y el callback de cada trabajo vuelve al hilo del mundo en `process_callbacks()`, una vez por tic. El tic nunca espera al disco.
R4. `DbWorker` tiene un modo síncrono (trabajo y callback al momento, en el hilo que llama) que usan los tests.
R5. `DbWorker` mide la profundidad de la cola (actual y máxima), los trabajos hechos, su duración (total y máxima) y los errores.

**Migraciones**
R6. Al arrancar, cada servidor aplica los `.sql` de `server/sql/<base>/` que falten, por orden de nombre, cada uno en una transacción, y los apunta en `schema_migrations` (nombre, SHA-256, fecha).
R7. Si un archivo ya aplicado cambia de hash, el arranque falla: para cambiar una tabla se añade una migración nueva.

**Personajes**
R8. Cada sistema registra en `world.characters()` un `CharacterPart` con `load`, `snapshot` y, si guarda algo, `erase`. La carga ejecuta todos los `load` en un trabajo; el guardado toma la foto de todos en el hilo del mundo y los escribe en **una transacción**.
R9. Cada jugador en el mundo se guarda cada `Persistence.PlayerSaveIntervalSeconds` (90 por defecto) multiplicado por un factor al azar entre 0,5 y 1,5, sorteado de nuevo en cada guardado.
R10. Con `Persistence.AdditionalSaves = 1` (por defecto), el jugador se guarda en el siguiente tic tras `LevelUp`, `QuestCompleted` o `ItemLooted` de un objeto de calidad poco común o mejor (si el sistema 09 está instalado), y todos los conectados tras `BreachBattleResolved`. Varios eventos en el mismo tic dan un solo guardado.
R11. El jugador se guarda al salir del mundo (`PlayerLeavingWorld`) y todos los conectados al apagar el servidor (`World::shutdown`).
R12. Un jugador nunca tiene dos guardados periódicos en vuelo: mientras uno no ha terminado, el siguiente espera.
R13. Cada guardado actualiza `characters.last_save_at`.

**GUID**
R14. `world.guids()` da GUID persistentes por tipo (objetos, cadáveres…). Cada sistema declara al instalarse qué tablas y columnas guardan GUID de un tipo (`add_source`), y el generador se siembra con el mayor `MAX(columna)` de todas ellas, así que tras reiniciar nunca repite uno guardado.
R15. Los personajes no usan el generador: su GUID es el `AUTOINCREMENT` de `characters.guid`, que nunca se reutiliza.

**Purga de personajes borrados**
R16. Un personaje con `characters.deleted_at` no nulo entra en `character_purge` con `purge_at = deleted_at + CharDelete.KeepDays × 86400` (30 días por defecto).
R17. Al arrancar y cada `Persistence.PurgeIntervalSeconds` (un día por defecto), los personajes con `purge_at` vencido se borran del todo: el `erase` de cada `CharacterPart`, su fila de `characters` y su fila de `character_purge`, en una transacción por personaje.
R18. Si un personaje se recupera (`deleted_at` vuelve a nulo), sale de `character_purge`.

**Copias de seguridad**
R19. Cada `Persistence.BackupIntervalMinutes` (360 por defecto; 0 las desactiva) el worldserver copia `auth` y `characters` en caliente, con la API de copia en línea de SQLite, a `Persistence.BackupDir`, con nombre `<base>-AAAAMMDD-HHMMSS.db`. La copia se escribe en un `.tmp` y se renombra al acabar.
R20. Se conservan las `Persistence.BackupKeep` copias más recientes de cada base (24 por defecto) y se borran las demás.

**Herramienta y contenido**
R21. `tf_dbtool` aplica migraciones (`migrate`), enseña el estado (`status`: aplicadas, pendientes y cambiadas), hace una copia (`backup`), la restaura (`restore`, con el servidor parado) y comprueba la integridad (`check`, `PRAGMA integrity_check`).
    Se compila con el servidor (`server/build/bin/tf_dbtool.exe`) y escribe un objeto JSON por orden; sale con 0 si todo va bien, 1 si falla y 2 si el uso es incorrecto.
R22. El contenido se valida al arrancar con `validate_records`: campos requeridos, tipos e identificadores únicos. Un error de contenido aborta el arranque.

## Datos

**Base `characters`** (`server/sql/characters/`):
- `characters` (núcleo, `00_001_core.sql`; dueño, sistema 02): `guid` (PK `AUTOINCREMENT`), `account_id`, `name`, raza, clase, nivel, posición, `created_at`, `last_save_at`, `deleted_at`.
- `character_purge` (`24_001_persistence.sql`): `guid` (PK), `deleted_at`, `purge_at`.
- Cada sistema, sus tablas `character_<cosa>` con el `guid` del personaje.

**Base `auth`** (`server/sql/auth/`): `account`, `auth_session`, `realmlist`, `realm_ticket` (núcleo) y lo que añada el sistema 01.

**Ambas:** `schema_migrations` (`name` PK, `sha256`, `applied_at`).

**Contenido:** `server/data/sNN_nombre/*.json`, de solo lectura, cargado con `world.content().load(…)` y validado con `validate_records(…)`.

Todas las fechas son segundos Unix en UTC (`INTEGER`).

### El camino a PostgreSQL
Las interfaces (`Database`, `Statement`, `Transaction`, `DbWorker`, `CharacterStore`) no cambian: solo cambia la implementación de `Database`. Para que el SQL sirva en los dos:

- Parámetros numerados `?1, ?2…` (se traducen a `$1, $2…`). Nada de parámetros con nombre.
- Tipos `INTEGER`, `REAL`, `TEXT` y `BLOB` (en Postgres, `BIGINT`, `DOUBLE PRECISION`, `TEXT` y `BYTEA`). Fechas como enteros Unix, nunca `DATETIME` ni funciones de fecha de SQLite (`datetime('now')`, `strftime`).
- `INSERT … ON CONFLICT (…) DO UPDATE` (lo entienden los dos). **Evitar** `INSERT OR REPLACE`, `INSERT OR IGNORE` (usar `ON CONFLICT DO NOTHING`) y `REPLACE INTO`.
- Claves autoincrementales solo en `characters.guid` (`GENERATED ALWAYS AS IDENTITY` en Postgres). El resto de GUID vienen del generador.
- Nada de `rowid`, `PRAGMA`, `COLLATE NOCASE` nuevos (en Postgres, índice sobre `lower(name)`), `GLOB` ni `AUTOINCREMENT` fuera de `characters`.
- Una sola sentencia DDL por concepto y sin `ALTER TABLE … DROP COLUMN` (SQLite lo limita): para cambiar una tabla, tabla nueva y copia.
- Los `PRAGMA`, la copia en línea y `integrity_check` son de SQLite y viven solo en `database.cpp`, `backup` y `tf_dbtool`.

### Dónde está el código
- `server/src/common/db/`: `database`, `db_worker`, `migrations`, `backup`, `open`.
- `server/src/game/core/`: `character_store`, `guid_generator`, `content` y `content_schema`; contrato `contracts/s24_persistence.hpp` (`IPersistence`).
- `server/src/game/systems/s24_persistence/`: `SaveScheduler`, purga y el sistema (guardados, purga, copias y `db.stats`). Configuración en `server/config/worldserver.d/s24_persistence.conf.dist`.
- `server/tools/dbtool/`: `tf_dbtool`.

## Mensajes cliente-servidor
Ninguno: la persistencia no habla con el cliente.

## Reglas de autoridad y anti-trampas
- Nada de lo que manda el cliente llega al SQL como texto: todo va como parámetro de una sentencia preparada.
- Lo que no puede quedar a medias (guardado del personaje, comercio, botín, fabricación) va en una transacción.
- Duplicar objetos aprovechando una caída: el guardado de un personaje es atómico y los GUID nunca se repiten tras reiniciar (R14).
- Las copias se escriben con nombre temporal y se renombran al acabar: una copia a medias nunca parece buena.

## Observabilidad
- Eventos: `db.migration_applied` (base, archivo), `db.job_failed` (base, error), `character.save_failed` y `character.load_failed` (guid), `persistence.purged` (guid), `persistence.backup_done` (base, archivo, ms, bytes), `persistence.backup_failed` (base, error) y `db.stats` cada `Persistence.StatsIntervalSeconds` (base, cola actual y máxima, trabajos, errores, duración media y máxima en µs).
- Contadores: `db.jobs`, `db.job_errors`, `character.saves`, `character.save_errors`, `persistence.periodic_saves`, `persistence.event_saves`, `persistence.purged`, `persistence.backups`, `persistence.backup_errors`.
- Sin datos personales: guid sí; nombres y cuentas no.

## Casos de prueba
- Escalonado: con un factor al azar falso de 0 y de 1, el siguiente guardado cae a 0,5× y 1,5× del intervalo; con el aleatorio real, siempre entre los dos.
- El jugador se guarda solo tras el intervalo, y nunca dos veces a la vez.
- `LevelUp`, `QuestCompleted`, `ItemLooted` poco común (con un `IItems` falso) y `BreachBattleResolved` provocan un guardado en el siguiente tic; un objeto común no; dos eventos en el mismo tic, uno solo.
- Purga: un borrado hace 31 días desaparece con las filas de todos los `CharacterPart`; uno de hace 1 día se queda con su `purge_at`; uno recuperado sale de `character_purge`.
- Copia y restauración: la copia tiene los datos, la restauración los recupera tras cambiarlos, la retención deja solo las más recientes y la periódica crea su archivo.
- GUID: tras reiniciar (cerrar y abrir el archivo), el siguiente GUID es mayor que todos los guardados.
- Métricas del `DbWorker`: trabajos, errores y cola máxima.
- Validación de contenido: campo que falta, tipo incorrecto e identificador repetido dan error; un archivo correcto, ninguno.
- `integrity_check` de una base sana devuelve `ok`; `migration_status` distingue aplicadas, pendientes y cambiadas.

## Preguntas abiertas
- Dónde se guardan las copias en producción (otro disco, otra máquina): depende del alojamiento, que está en "Pendiente de decidir".
