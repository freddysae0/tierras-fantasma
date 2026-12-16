# 23 · Protocolo de red

> **Estado:** implementado (v0.1). · **Versión del juego:** v0.1 · **Depende de:** esqueleto del servidor (sesiones, tabla de opcodes, `World`), 01 (cuentas: authserver y pase), 24 (base de datos `auth`).

## Qué es
Cómo hablan el cliente Godot y los servidores. El login va por **HTTPS + JSON** al authserver; el juego, por **ENet** al worldserver, con un protocolo propio de opcodes. Este documento fija el formato de los bytes, el catálogo de opcodes y su versionado, los estados de la sesión, los límites que protegen al servidor de un cliente abusivo y el cifrado de los paquetes de ENet. El jugador no lo ve: solo nota que entra, que el juego responde y que, si se queda quieto mucho rato o hace trampas con la red, le echan con un motivo.

## Cómo lo hace WoW (y sus emuladores)
Resumen de [`referencia-azerothcore-trinitycore.md`](../arquitectura/referencia-azerothcore-trinitycore.md), sección 3.

- **Sockets y colas.** AzerothCore (AC) limita por sesión la cola de entrada (2000 paquetes y 1 MiB) y la de salida; si se pasa, cierra la conexión.
- **Tabla de opcodes con estado mínimo.** Cada manejador declara en qué estado de sesión se acepta (`STATUS_AUTHED`, `STATUS_LOGGEDIN`…). Lo que llega en el estado equivocado se descarta. Como mucho 100 paquetes por sesión y tic.
- **Antiinundación por opcode.** Un contador por opcode y segundo con una política: registrar, expulsar o banear. TrinityCore (TC) tiene los límites en el código; AC los lee de la tabla `antidos_opcode_policies`.
- **Tiempos de inactividad.** `SocketTimeOutTime` (15 min en la pantalla de personajes) y `SocketTimeOutTimeActive` (60 s sin paquetes en el juego). El cliente de WoW manda un ping cada 30 s.
- **Login.** En 3.3.5 el authserver hace SRP6 y deja la `session_key` en `auth.account`; el worldserver la lee y cifra **solo la cabecera** con ARC4. En TC master el login es un servicio **HTTPS** con JSON que devuelve un **ticket** aleatorio; el worldserver lo comprueba con HMAC, deriva una clave y cifra **el paquete entero** con AES-GCM.

## Decisiones para Tierras Fantasma
- **Login HTTPS + JSON, juego ENet**, como TC master (decisión 15 de `AGENTS.md`). Argon2id en lugar de SRP. Los enums del authserver viajan **por nombre** en el JSON (`"LOGON_OK"`), así el cliente no depende de su número.
- **Pase de un solo uso** entre los dos servidores, consumido con un solo `UPDATE … RETURNING`.
- **ENet sin DTLS.** La ENet estándar en C del servidor no habla el DTLS propio de Godot (`ENetConnection.dtls_client_setup`). Por eso el cifrado de los paquetes es **nuestro**, en la capa de aplicación, con primitivas que Godot 4 trae de serie (`AESContext`, `HMACContext`, `HashingContext`): **AES-256-CBC + HMAC-SHA256** (cifrar y luego autenticar) con número de secuencia contra repeticiones. Godot no tiene AES-GCM en GDScript, por eso no copiamos el AES-GCM de TC master. Esto contradice la mención a "ENet con DTLS" de `multijugador.md`, `cliente.md`, `01-cuentas-y-acceso.md` y `docs/sistemas/README.md`; está anotado en preguntas abiertas.
- **El cifrado de ENet está apagado por defecto en la v0.1** (`World.EncryptPackets = 0`) hasta que el cliente lo implemente. Con `1` es obligatorio.
- **Límites en datos**, como AC: los límites de opcodes por segundo están en `server/data/s23_network/opcode_limits.json`, no en el código.
- **Un hilo para todo el mundo** (red incluida): ENet se sondea sin bloquear una vez por tic desde el hilo del mundo. No hay hilos de red.

## Requisitos

**Login por HTTPS + JSON (authserver)**
R1. El authserver es un servicio HTTPS (TLS 1.2 o superior) con cuerpos JSON en UTF-8 (`Content-Type: application/json`). Solo para desarrollo en `127.0.0.1` puede servir HTTP sin cifrar (`Auth.AllowPlainHttp = 1`); con otra dirección se niega a arrancar.
R2. Cada petición lleva como mucho 16 KiB de cuerpo. Un cuerpo que no es un objeto JSON responde `400` con `{"error": "BAD_REQUEST", "detail": "..."}`.
R3. Los resultados de negocio responden `200` con `{"result": "<NOMBRE>"}` (nombres de `LogonResult`, `TicketResult`… de `opcodes.json`). `401` con `{"error": "UNAUTHORIZED"}` si falta o caducó el token.
R4. Endpoints de la v0.1 (01 añade los suyos con el mismo formato):

| Método y ruta | Cuerpo | Respuesta |
|---|---|---|
| `POST /v1/register` | `username`, `password`, `client_version` | `result`: `REGISTER_OK`, `REGISTER_USERNAME_TAKEN`, `REGISTER_INVALID_USERNAME`, `REGISTER_WEAK_PASSWORD`, `REGISTER_VERSION_INVALID` |
| `POST /v1/logon` | `username`, `password`, `client_version` | `result` (`LogonResult`); con `LOGON_OK`, `session_token` (64 hex) y `expires_in` (s) |
| `GET /v1/realms` | — (cabecera `Authorization: Bearer <session_token>`) | `realms`: lista de `{id, name, status, region, population, characters}`; `status` y `population` por nombre (`RealmStatus`, `RealmPopulation`) |
| `POST /v1/realm-ticket` | `realm_id` (con la cabecera `Authorization`) | `result` (`TicketResult`); con `TICKET_OK`, `ticket` (64 hex), `address`, `port` y `expires_in` |
| `GET /v1/health` | — | `{"status": "ok"}` |

R5. El certificado de desarrollo se genera con `tools/dev-cert.ps1` (herramienta `tf_devcert`, con Mbed TLS): autofirmado, `CN=localhost`, para `localhost` y `127.0.0.1`. Nunca se sube a git.

**El pase de un solo uso**
R6. El pase son 32 bytes aleatorios. En el JSON viaja en hexadecimal (64 caracteres); en `CMSG_AUTH_SESSION`, como `bytes` crudos (u16 de longitud + 32 bytes).
R7. En `auth.realm_ticket` se guarda solo `ticket_hash` = SHA-256 (en hex) del texto hexadecimal del pase, con la cuenta, el reino y la caducidad (60 s).
R8. El worldserver consume el pase en **una sola sentencia**: `UPDATE realm_ticket SET used_at = ahora WHERE ticket_hash = ? AND realm_id = ? AND used_at IS NULL AND expires_at >= ahora RETURNING account_id`. Dos conexiones con el mismo pase no pueden entrar las dos.

**ENet y formato de los paquetes**
R9. El worldserver escucha ENet en UDP con **2 canales**: el 0 fiable y ordenado (casi todo) y el 1 no fiable y secuenciado (ENet descarta el paquete viejo que llega tarde). Un paquete de protocolo por paquete ENet.
R10. Cabecera de 4 bytes: `opcode` u16 + `longitud` u16 del contenido; después, el contenido. El contenido máximo es **16 KiB** (16384 bytes). Un paquete cuya longitud no cuadra con lo recibido, o mayor de 16 KiB, es un error de protocolo.
R11. Todo en **little-endian**. Tipos de `opcodes.json`: `u8`, `u16`, `u32`, `u64`, `i32`, `f32` (IEEE 754), `string` (u16 de longitud + UTF-8), `bytes` (u16 de longitud + bytes) y `array` (u8 con el número de elementos y, por elemento, los campos de `of`; un `array` no puede ir dentro de otro).
R12. Cada paquete lleva su canal en `Packet::channel` (0 por defecto). Quien lo crea elige: el movimiento del sistema 21 (`SMSG_MOVE_UPDATE`, `SMSG_MOVE_ACK`) usa el canal 1. `World::flush_network` lo pasa a ENet y, en recepción, el transporte apunta por qué canal llegó.

**Catálogo, rangos y generación**
R13. Fuente única: `shared/protocol/opcodes.json` (núcleo, `0x0001-0x00FF`) y `shared/protocol/opcodes/NN-nombre.json` (sistema `NN`, rango `0xNN00-0xNNFF`). Cada opcode declara nombre (`CMSG_`/`SMSG_`), valor, servicio, dirección, estado mínimo y campos.
R14. `python tools/protocol/gen.py` genera `server/src/common/opcodes.hpp` y `client/net/opcodes.gd`; `--check` (test de CMake) falla si están desactualizados. Nadie edita los generados.
R15. `shared/protocol/golden.txt` tiene bytes de referencia que el servidor (C++) y el cliente (GDScript) deben producir y leer igual. `shared/protocol/crypto_vectors.json` hace lo mismo con el cifrado (R27-R31).

**Versionado**
R16. `kProtocolVersion` (el `version` de `opcodes.json`) sube cuando cambia el formato de un paquete existente. Añadir opcodes no la sube. Versión 2: `disposition` en `SMSG_CREATURE_QUERY_RESPONSE` (08). Versión 3: `is_ghost` en `SMSG_OBJECT_CREATE` (21).
R17. `client_version` viaja en `/v1/register`, `/v1/logon` y `CMSG_AUTH_SESSION`. Si no es la del servidor (`Auth.ClientVersion`, `World.ClientVersion`), la respuesta es `*_VERSION_INVALID` / `AUTH_VERSION_INVALID` y no se hace nada más.

**Estados de la sesión del worldserver**
R18. `unauthenticated` (conectado) → `authenticated` (pase válido, eligiendo personaje) → `in_world` (jugando). Un opcode se acepta si el estado de la sesión es igual o posterior a su estado mínimo; si no, se descarta y se registra. Como mucho 100 paquetes por sesión y tic (`Session.MaxPacketsPerUpdate`).
R19. Una sesión que va a cerrarse (`close_requested`) no procesa más paquetes.

**Límites por sesión (robustez)**
R20. **Cola de entrada:** si una sesión acumula más de `Network.MaxQueuedPackets` (2000) paquetes o `Network.MaxQueuedBytes` (1 MiB) sin procesar, se cierra con `PROTOCOL_ERROR`.
R21. **Opcodes por segundo:** cada opcode tiene un máximo por segundo y por sesión y una política al pasarse, en `server/data/s23_network/opcode_limits.json`: `log` (registrar y procesar), `drop` (descartar el paquete) o `kick` (cerrar con `PROTOCOL_ERROR`). Los opcodes que no aparecen usan el límite `default`. Un nombre de opcode desconocido o una política inválida impiden arrancar.
R22. **Tiempos de inactividad:**
- `unauthenticated`: lo cierra el sistema 01 a los 10 s sin `CMSG_AUTH_SESSION` (01 R25, `Accounts.AuthTimeoutSeconds`), también con `IDLE`. El 23 no lo duplica.
- `authenticated` (pantalla de personajes): `Network.CharacterSelectIdleSeconds` (900 s) sin recibir nada → `IDLE`.
- `in_world`: `Network.InWorldIdleSeconds` (120 s) sin recibir nada → `IDLE`. El cliente manda `CMSG_PING` cada 30 s para no caer.
R23. Antes de cerrar por `IDLE` o `PROTOCOL_ERROR` el servidor manda `SMSG_SESSION_CLOSED` con el motivo (`SessionCloseReason`) y cierra después de entregarlo (`Session::close`). Un paquete ENet que no se puede leer ni descifrar (R10, R30) también cierra con `PROTOCOL_ERROR`.
R24. Los límites nunca cuentan ni guardan el contenido de los paquetes.

**Métricas**
R25. El transporte cuenta, por opcode, paquetes y bytes recibidos y enviados (`net.rx.packets.<OPCODE>`, `net.rx.bytes.<OPCODE>`, `net.tx.packets.<OPCODE>`, `net.tx.bytes.<OPCODE>`), conexiones abiertas y cerradas (`net.connections.opened`, `net.connections.closed`) y paquetes ilegibles (`net.malformed_frames`).
R26. Cada cierre del servidor cuenta su motivo (`net.session_closed.<MOTIVO>`); cada límite, su disparo (`net.limit.queue_overflow`, `net.limit.rate.<política>`, `net.limit.idle.<estado>`).

**Cifrado de ENet** (implementado en el servidor, apagado por defecto)
R27. **Clave.** `H` = SHA-256 del texto hexadecimal del pase (los mismos 32 bytes que `ticket_hash`). `HKDF-SHA256(salt = "tierras-fantasma/enet/v1", ikm = H, info = "session-keys", 128 bytes)` da, en orden: `c2s_enc`, `c2s_mac`, `s2c_enc`, `s2c_mac` (32 bytes cada una).
R28. **Arranque.** El primer paquete del cliente es `CMSG_ENCRYPTION_START` (en claro) con `ticket_id` = los 8 primeros bytes de `H` y `proof` = HMAC-SHA256(`c2s_mac`, `"key-proof"` ‖ `ticket_id`). El pase nunca viaja por ENet en claro.
R29. El servidor busca los pases vigentes y sin usar del reino cuyo `ticket_hash` empieza por `ticket_id`, deriva sus claves y comprueba `proof` en tiempo constante. Si cuadra, instala el cifrado y responde `SMSG_ENCRYPTION_READY` **ya cifrado** (prueba al cliente que el servidor conoce el pase). Si no, `SMSG_SESSION_CLOSED` (`PROTOCOL_ERROR`) en claro y cierra. Arrancar no consume el pase: lo consume `CMSG_AUTH_SESSION`, que el cliente manda después, cifrado, como siempre.
R30. **Paquete cifrado.** `seq` u32 ‖ `iv` (16 bytes aleatorios) ‖ `AES-256-CBC(clave_enc, iv, relleno PKCS#7(paquete en claro con su cabecera))` ‖ `tag` = HMAC-SHA256(`clave_mac`, `canal` u8 ‖ `seq` ‖ `iv` ‖ `cifrado`), 32 bytes. Se comprueba el `tag` (tiempo constante) **antes** de descifrar. Cualquier fallo cierra la conexión.
R31. **Repeticiones.** Cada dirección y canal tiene su contador, que empieza en 1. En el canal fiable `seq` debe ser exactamente el siguiente; en el no fiable, mayor que el último aceptado. Con `World.EncryptPackets = 1`, una sesión sin cifrado solo puede mandar `CMSG_ENCRYPTION_START` y `CMSG_PING`; cualquier otro opcode la cierra con `PROTOCOL_ERROR`.

## Datos
- **`auth.realm_ticket`** (núcleo, `server/sql/auth/00_001_core.sql`): `ticket_hash` (PK, hex de SHA-256), `account_id`, `realm_id`, `created_at`, `expires_at`, `used_at`. El sistema 23 no añade tablas.
- **`server/data/s23_network/opcode_limits.json`** (contenido, solo lectura):
  ```json
  { "default": { "per_second": 100, "policy": "kick" },
    "opcodes": { "CMSG_PING": { "per_second": 4, "policy": "drop" } } }
  ```
- **Configuración** (`server/config/worldserver.d/s23_network.conf.dist`): `Network.MaxQueuedPackets`, `Network.MaxQueuedBytes`, `Network.CharacterSelectIdleSeconds`, `Network.InWorldIdleSeconds` (0 = nunca), `World.EncryptPackets`.
- **Vectores compartidos** (`shared/protocol/crypto_vectors.json`): pase de ejemplo, `H`, las cuatro claves, `ticket_id`, `proof` y tres paquetes sellados con IV fijo. Generados con Python (`hashlib`, `hmac`, `cryptography`), independientes del servidor.

**Cómo está hecho** (para quien lo lea en el curso):
- `server/src/common/net/`: `enet_transport` (ENet, cabecera, cifrado por conexión y métricas), `packet_cipher` (R27-R31) y `dev_cert` (certificado de desarrollo, R5). Herramienta `server/tools/devcert/` y script `tools/dev-cert.ps1`.
- `server/src/common/session.*`: `Session::close(motivo)`, cuenta de bytes en cola, `PacketFilter` (lo que ve cada paquete antes de su manejador) y el cifrado de la sesión.
- `server/src/game/systems/s23_network/`: `NetworkGuard` (contrato `INetworkGuard`): límites por opcode, colas, tiempos y arranque del cifrado.
- Los límites de cada sistema (chat, inventario, combate…) siguen siendo suyos; el de opcodes por segundo es la red de seguridad general por encima.

## Mensajes cliente-servidor
El catálogo completo es `opcodes.json`. Los del núcleo y los de este sistema:

| Opcode | Dirección | Estado de sesión | Contenido | Validación del servidor |
|---|---|---|---|---|
| `CMSG_PING` (0x0001) | cliente → servidor | `unauthenticated` | `sequence` u32 | Límite de opcodes/s (`drop`) |
| `SMSG_PONG` (0x0002) | servidor → cliente | — | `sequence` u32 | — |
| `CMSG_AUTH_SESSION` (0x0010) | cliente → servidor | `unauthenticated` | `ticket` bytes(32), `client_version` u32 | Versión (R17); pase (R8); con cifrado obligatorio, solo con la sesión cifrada (R31) |
| `SMSG_AUTH_RESPONSE` (0x0011) | servidor → cliente | — | `result` `AuthResult`, `access_level` u8, `reconnect_ticket` bytes | — |
| `SMSG_SESSION_CLOSED` (0x0012) | servidor → cliente | — | `reason` `SessionCloseReason` | — |
| `CMSG_ENCRYPTION_START` (0x2301) | cliente → servidor | `unauthenticated` | `ticket_id` bytes(8), `proof` bytes(32) | Solo con `World.EncryptPackets = 1`; una vez por conexión; prueba correcta (R29) |
| `SMSG_ENCRYPTION_READY` (0x2302) | servidor → cliente | — | — (es el primer paquete cifrado) | — |

## Reglas de autoridad y anti-trampas
- **Inundación:** cola de entrada con tope (R20), máximo por tic (R18) y por opcode y segundo (R21).
- **Conexiones zombis:** tiempos por estado (R22). Una conexión que no se autentica no ocupa sitio más de 10 s.
- **Paquetes malformados:** longitudes comprobadas antes de leer (`ByteBuffer` nunca lee fuera); el paquete ilegible cierra la conexión con motivo (R23).
- **Robo del pase en la red:** con cifrado, el pase no viaja por ENet en claro (R28). Sin cifrado (v0.1 por defecto), el pase viaja en claro y caduca en 60 s y un uso: por eso el cifrado debe encenderse en cuanto el cliente lo tenga.
- **Repetición y manipulación de paquetes cifrados:** `tag` con HMAC antes de descifrar y `seq` estricto por canal (R30-R31).
- **Servidor falso:** `SMSG_ENCRYPTION_READY` cifrado prueba que el servidor conoce `H`.

## Observabilidad
- Eventos (`tf::log`, sin datos personales ni contenido): `net.session_closed` (session, reason, state), `net.limit.queue_overflow` (session, packets, bytes), `net.limit.rate` (session, opcode, policy, count), `net.limit.idle` (session, state, idle_ms), `net.encryption.started` (session), `net.encryption.rejected` (session, reason).
- Métricas: las de R25 y R26. Se resumen cada `World.SummaryIntervalSeconds` en el evento `metrics.counter`.

## Casos de prueba
- Ida y vuelta de cabecera y contenido; paquete con longitud que no cuadra o de más de 16 KiB rechazado (ya existen).
- Bytes de referencia de `golden.txt` y `crypto_vectors.json`.
- Una sesión con la cola llena (paquetes y bytes) recibe `SMSG_SESSION_CLOSED(PROTOCOL_ERROR)` y se cierra.
- Opcode por encima de su límite: `log` lo procesa, `drop` lo descarta, `kick` cierra; el contador se reinicia al segundo siguiente.
- `opcode_limits.json` con un opcode desconocido o una política inválida impide arrancar.
- Inactivo en `authenticated` y en `in_world` → `IDLE`; un ping lo mantiene vivo; una sesión sin autenticar no la cierra el 23 (la cierra el 01).
- Un paquete ENet ilegible cierra con `PROTOCOL_ERROR` (con ENet real).
- Métricas por opcode con ENet real.
- Authserver con TLS real y certificado autofirmado, consultado con `MockClient` (`verify_tls = false`).
- Cifrado: derivación de claves, sellar y abrir, `tag` manipulado, repetición, orden en el canal fiable y en el no fiable; flujo completo `CMSG_ENCRYPTION_START` → `SMSG_ENCRYPTION_READY` → `CMSG_AUTH_SESSION` cifrado con ENet real; con cifrado obligatorio, una sesión sin cifrar que manda `CMSG_AUTH_SESSION` se cierra.

## Preguntas abiertas
- **DTLS o cifrado propio.** `multijugador.md`, `cliente.md`, `01-cuentas-y-acceso.md` y `docs/sistemas/README.md` hablan de "ENet con DTLS", pero la ENet estándar del servidor no habla el DTLS de Godot. Esta spec propone el cifrado propio de R27-R31. Falta que la persona lo confirme y que se actualicen esos documentos.
- **Formato del pase.** 01 R21 pide firmar el pase con BLAKE2b. Si cambia lo que se guarda en `ticket_hash`, la clave de R27 debe seguir saliendo de SHA-256 del pase (o guardarse aparte).
- Valores finales de los límites y tiempos (están en datos y configuración).
