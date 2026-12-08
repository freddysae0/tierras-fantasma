# Sistema 02 · Personajes (servidor, v0.1)
Lista, creación, borrado y entrada/salida del mundo de los personajes en el worldserver, según [`docs/sistemas/02-personajes.md`](../../docs/sistemas/02-personajes.md). Código en `server/src/game/systems/s02_characters/`.
Fuera (v0.2+): recuperar borrados (`CMSG_CHAR_RESTORE`) y renombrar (`CMSG_CHAR_RENAME`), que aún no tienen opcode; reconexión y permanencia de 20 s tras un corte (R42-R45); salida por inactividad (R46); cierre por inactividad en la selección (R4); baneo de personaje; reintentos del guardado (R50); `auth.realm_characters` (R16, R24: la tabla es del sistema 01).
Rama: worktree del sistema 02 (desde `feature/esqueleto-del-servidor`) · Runner de tests: `powershell -ExecutionPolicy Bypass -File tools/server.ps1 test`; solo los míos: `server/build/bin/tf_tests.exe s02`.

## Specs
S1. "Los opcodes ya existen en el núcleo (0x0020-0x0044) [...] Impleméntalos tal cual están en shared/protocol/opcodes.json, con sus enums".
    Aceptación: cada opcode de 0x0020-0x0044 tiene handler o se envía con exactamente los campos del JSON. Comprobación: tests `s02_*` que leen cada respuesta campo a campo.
S2. Datos de razas y clases: "Léelos desde ahí [shared/data/characters.json]: añade en server/CMakeLists.txt una definición TF_SHARED_DATA_DIR y una clave de config World.SharedDataDir". "Las 10 clases están activas en la v0.1."
    Aceptación: el sistema carga `characters.json`; cada facción tiene las 10 clases; raza → facción en el servidor. Comprobación: `s02_data_*`.
S3. Creación (R5-R15, R17): orden de comprobaciones de R6, nombres R8-R12 ("Nombres válidos y únicos sin distinguir mayúsculas"), "Límite de personajes por reino", límite de creaciones por hora, `CMSG_CHAR_NAME_CHECK` con sus límites.
    Aceptación: casos de prueba "Límites" y "Abusos" de la spec que aplican. Comprobación: `s02_names_*`, `s02_create_*`.
S4. Tablas: "La tabla `characters` del núcleo [...] es tuya. Amplíala con 02_NNN_*.sql: aspecto, borrado suave con purge_at, zona de inicio y demás." "Registra el CharacterPart de los datos base (nivel, posición, aspecto…)." Aspecto en "un componente público".
    Aceptación: migración `02_001_characters.sql`; `CharacterPart` "s02_characters" carga y guarda; `Appearance` en `core/contracts/s02_characters.hpp`. Comprobación: `s02_part_*`.
S5. Borrado (R18-R21): confirmación `BORRAR`, nivel ≥ 5 borrado suave 30 días con `purge_at`, nivel 1-4 borrado total, purga diaria.
    Aceptación: casos de la spec. Comprobación: `s02_delete_*`, `s02_purge_*`.
S6. Entrada: "CMSG_PLAYER_LOGIN → 1. world.characters().load(guid); 2. se crea el Player con world.add_player; 3. la sesión pasa a in_world; 4. se envía SMSG_LOGIN_VERIFY_WORLD; 5. se publica PlayerEnteredWorld." "No lo envíes tú [SMSG_OBJECT_CREATE]." "Un solo personaje conectado por cuenta." Guid ajeno → `PROTOCOL_ERROR`. Introducción en el primer login. Posición de inicio por raza "de datos, en server/data/s02_characters/".
    Aceptación: recorrido completo y casos de abuso. Comprobación: `s02_login_*`, `s02_full_flow`.
S7. Salida: "Al desconectar (SessionClosed) o en el logout: PlayerLeavingWorld, guardar y quitar." "Logout de 20 s fuera de zona de descanso e instantáneo en ella (pregunta a IZones si existe)." En combate, `LOGOUT_IN_COMBAT`; cancelar; entrar en combate cancela con `COMBAT`. Guardado periódico cada 5 min repartido.
    Aceptación: casos de la spec. Comprobación: `s02_logout_*`, `s02_disconnect_*`, `s02_periodic_save`.
S8. Observabilidad: eventos `character.create`, `character.name_rejected`, `character.delete`, `character.purge`, `character.login`, `character.logout`, `character.logout_cancelled`, `security.foreign_guid`; métricas `characters_created_total`, `character_login_total.<result>`, `character_logout_total.<kind>`, `character_name_rejected_total.<reason>`, `character_deleted_total.<mode>`. Nunca el nombre del personaje.
    Comprobación: revisión del código; los tests leen algunos contadores de `tf::metrics()`.
S9. "Tests con TestWorld/FakeClient, incluido el recorrido completo: CMSG_AUTH_SESSION con un pase de tw.make_ticket() → char enum → crear → login → logout."
    Comprobación: `s02_full_flow`.

## Tasks
- T1 | S2, S4 | CMake `TF_SHARED_DATA_DIR`, config, datos (`characters.json`, `server/data/s02_characters/`), carga y validación de datos · principal | hecho | commit: abfd0f0
- T2 | S3 | Reglas de nombres (UTF-8, NFC, clave, reservados, filtro) · principal | hecho | commit: abfd0f0
- T3 | S4 | Migración, `Appearance`, contrato `ICharacters`, `CharacterPart` · principal | hecho | commit: 7c29e92
- T4 | S1, S3, S5 | Lista, comprobación de nombre, creación, borrado y purga · principal | hecho | commit: e52a894
- T5 | S1, S6, S7, S9 | Entrada, salida, desconexión, guardado periódico y recorrido completo · principal | hecho | commit: e52a894
- T6 | S8 | Spec actualizada y estado "implementado (v0.1)" · principal | hecho | commit: el de docs que cierra el sistema

## Cambios fuera de mi sistema
- `server/CMakeLists.txt`: definición `TF_SHARED_DATA_DIR` (apunta a `shared/data`) en `tf_common`.
- `server/config/worldserver.conf.dist`: clave `World.SharedDataDir` (comentada; por defecto `TF_SHARED_DATA_DIR`).
- Contrato nuevo `server/src/game/core/contracts/s02_characters.hpp`: componente público `Appearance` (6 campos LPC, para el `SMSG_OBJECT_CREATE` del 21) e interfaz `ICharacters` (`is_logging_out`, `cancel_logout`) para que el 21 rechace el movimiento durante la cuenta atrás (R38).
- Sin cambios en `game_events.hpp`: uso `PlayerEnteredWorld`, `PlayerLeavingWorld`, `SessionClosed` y `EnteredCombat` tal cual.

## Avisos para el coordinador
- **Contradicción en la dirección de mirada:** `tf::Facing` (núcleo, `entity.hpp`) dice `south=0, west=1, north=2, east=3`, pero `opcodes.json` (`SMSG_LOGIN_VERIFY_WORLD`), la spec 02 y el cliente (`movement.gd`) usan 0 abajo, 1 izquierda, **2 derecha, 3 arriba**. Yo guardo y envío el número tal cual (0-3) sin traducir; habría que corregir el enum del núcleo (`north=3, east=2`) o el protocolo.
- Las salidas instantáneas por permiso `logout.instant` (R37) necesitan el `access_level` en la `Session`; el núcleo solo lo envía al cliente. Pendiente del 01/19.
- `LOGOUT_BUSY` (comercio abierto) y `CHAR_DELETE_FAILED_GUILD_LEADER`/`_BATTLE` no tienen aún contrato que consultar (11, 15, 18): no se emiten.

## Peticiones al cliente
- Ninguna obligatoria. Los guids que envía el servidor son `ObjectGuid` completos (tipo en los 8 bits altos: `0x01000000000000NN`), no contadores pequeños como en `mock_server.gd`; el cliente debe tratarlos como opacos.

## Log
L1. Petición original, palabra por palabra: "Eres un agente que implementa UN sistema del servidor del MMO "Tierras Fantasma" [...] === TU SISTEMA: 02 · Personajes (docs/sistemas/02-personajes.md), carpeta s02_characters === **Los opcodes ya existen en el núcleo (0x0020-0x0044)**, acordados con el cliente Godot, que ya los usa contra un servidor simulado. Impleméntalos tal cual están en shared/protocol/opcodes.json, con sus enums: CharCreateResult, CharDeleteResult, CharLoginFailure, LogoutResult, LogoutCancelReason y SessionCloseReason. [...] La spec decía tile_x/tile_y: corrígela a x/y f32. [...] Las 10 clases están activas en la v0.1. [...] El aspecto lo necesita el sistema 21 para SMSG_OBJECT_CREATE: guárdalo en un componente público [...] Flujo de entrada: CMSG_PLAYER_LOGIN → 1. world.characters().load(guid); 2. se crea el Player con world.add_player; 3. la sesión pasa a in_world; 4. se envía SMSG_LOGIN_VERIFY_WORLD; 5. se publica PlayerEnteredWorld. [...] Al desconectar (SessionClosed) o en el logout: PlayerLeavingWorld, guardar y quitar. Logout de 20 s fuera de zona de descanso e instantáneo en ella (pregunta a IZones si existe). Un solo personaje conectado por cuenta. Nombres válidos y únicos sin distinguir mayúsculas. Límite de personajes por reino. Posición de inicio por raza: de datos, en server/data/s02_characters/; coordenadas provisionales mientras el sistema 22 de generación del mundo no las dé. Tests con TestWorld/FakeClient, incluido el recorrido completo: CMSG_AUTH_SESSION con un pase de tw.make_ticket() → char enum → crear → login → logout." (Texto completo en la sesión del coordinador; aquí la parte del sistema 02.)
L2. Decisión: `Appearance` va en `core/contracts/s02_characters.hpp` (y no en `Player`) para que el 21 lo incluya sin depender de mi carpeta. `Player::gender` = `body_type`.
L3. Decisión: las reglas de nombres siguen `client/dev/name_rules.gd` (tres iguales seguidas se miran en minúsculas, con tildes) y las listas de reservados y filtro van en `server/data/s02_characters/names.json`.
L4. Decisión: posiciones de inicio provisionales iguales a las del `mock_server.gd` del cliente (mapa 1 para el Sello y 2 para el Velo, casilla 32.5, 32.5; `zone_id` e `intro_text_id` = `race_id`).
L5. Decisión: un paquete de creación truncado o con bytes de más cierra la sesión con `PROTOCOL_ERROR`; un índice de aspecto fuera de rango responde `CHAR_CREATE_INVALID_APPEARANCE`.
L6. Decisión: si la cuenta ya tiene un personaje en el mundo desde otra sesión, se guarda y quita ese personaje, se cierra la sesión vieja con `DUPLICATE_LOGIN` y la carga nueva empieza cuando termina el guardado.
L7. Decisión: los personajes borrados recuperables salen en `SMSG_CHAR_ENUM` con `purge_at > 0` (como el simulador del cliente), aunque la recuperación es de la v0.2.
L8. Prueba: `server/build/bin/tf_tests.exe s02` da 35 tests en verde; la suite completa, 86 en verde, y `ctest` 2/2. El worldserver arranca con el sistema instalado (`world.systems_installed`, count 1).
L9. `SMSG_LOGIN_VERIFY_WORLD` envía `facing` tal cual se guarda (0-3): ver el aviso sobre `tf::Facing`.
