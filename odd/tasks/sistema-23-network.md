# Sistema 23 · Protocolo de red
Spec nueva `docs/sistemas/23-protocolo-de-red.md` y su v0.1 de robustez: límites por sesión, tiempos, `SMSG_SESSION_CLOSED`, métricas, canal por paquete, TLS de desarrollo del authserver y cifrado de ENet (apagado por defecto). Fuera: reconexión, DTLS, exportar métricas en Prometheus.
Rama: worktree-agent-ab99c0d1484cec75c (desde feature/esqueleto-del-servidor) · Runner de tests: `powershell -ExecutionPolicy Bypass -File tools/server.ps1 test` (filtro: `server/build/bin/tf_tests.exe net_`)

## Specs
S1. "Escribe docs/sistemas/23-protocolo-de-red.md siguiendo docs/sistemas/_plantilla.md" documentando login HTTPS + JSON, pase de un solo uso, ENet, catálogo y rangos, versionado y estados de sesión.
    Aceptación: la spec existe con R1-R31. Comprobación: lectura.
S2. "Límites por sesión: cola de entrada en paquetes y bytes; paquetes por tic (ya existe); opcodes por segundo con políticas en datos (server/data/s23_network/opcode_limits.json: registrar, descartar o expulsar)". Spec R18-R21.
    Aceptación: tests de cola llena y de las tres políticas. Comprobación: `tf_tests.exe net_`.
S3. "Tiempos de inactividad: en login y en juego." Spec R22. Comprobación: tests `net_idle_*`.
S4. "SMSG_SESSION_CLOSED con SessionCloseReason (ya está en opcodes.json) antes de cerrar por IDLE o PROTOCOL_ERROR." Spec R23. Comprobación: tests de límites y de paquete ilegible con ENet real.
S5. "Métricas de red (bytes y paquetes por opcode, sesiones, cierres por motivo)." Spec R25-R26. Comprobación: test con ENet real.
S6. "Elección de canal por paquete: … hazlo en una función pequeña y apúntalo." Spec R12. Comprobación: test `net_channel_for`.
S7. "TLS del authserver en local: un script tools/dev-cert.ps1 … tf_devcert" y "Un test que arranque el authserver con TLS real y lo consulte con MockClient (verify_tls=false)." Spec R5. Comprobación: test `net_authserver_over_real_tls`.
S8. "Cifrado de ENet: … AES-256-CBC + HMAC-SHA256, cifrar y luego autenticar, con número de secuencia contra repeticiones. Impleméntalo en el servidor detrás de una opción de config apagada por defecto (World.EncryptPackets = 0), con tests." Spec R27-R31. Comprobación: tests `net_cipher_*` y `net_encrypted_*`.
S9. Observabilidad: eventos `net.session_closed`, `net.limit.*`, `net.encryption.*` y métricas `net.*` (spec, Observabilidad).

## Tasks
- T1 | S1 | Spec 23 y este documento · principal | hecho | commit: docs(sistemas): spec 23 de protocolo de red
- T2 | S4, S6 | `Session::close(reason)`, sesión cerrada no procesa, `PacketFilter` en `Session::update`. Canal: se reutiliza `Packet::channel` del 21 · principal | hecho | commit: feat(red): sistema 23
- T3 | S2-S4 | Sistema `s23_network`: cola, opcodes/s en datos, tiempos (sin autenticar lo hace 01) · principal | hecho | commit: feat(red): sistema 23
- T4 | S4-S5 | Métricas en el transporte; paquete ilegible → `PROTOCOL_ERROR` · principal | hecho | commit: feat(red): sistema 23
- T5 | S7 | `tf_devcert`, `tools/dev-cert.ps1`, test TLS real · principal | hecho | commit: feat(red): cifrado AES-256-CBC + HMAC-SHA256 de ENet y certificado TLS (test en feat(red): sistema 23)
- T6 | S8 | `PacketCipher`, vectores compartidos, `CMSG_ENCRYPTION_START`, test con ENet real · principal | hecho | commit: los dos anteriores
- T7 | S1 | Estado de la spec, cierre del documento · principal | hecho | commit: docs(red): spec 23 implementada

## Cambios fuera de mi sistema
- `common/session.*` (núcleo, solo añadido): `Session::close(SessionCloseReason)` (manda `SMSG_SESSION_CLOSED`, cuenta `net.session_closed.<MOTIVO>`), `session_close_reason_name`, `pending_bytes()`, interfaz `PacketFilter` y parámetro opcional `filter` en `Session::update`, `cipher()`/`set_cipher()`. **Cambio de comportamiento:** una sesión con `close_requested` ya no procesa más paquetes (R19). 01 y 02 tienen su propio `close_session`; pueden pasar a `Session::close` cuando quieran.
- `game/world.cpp` (núcleo): pasa `INetworkGuard` a `Session::update`; un paquete ilegible o que no descifra cierra con `PROTOCOL_ERROR` (antes cortaba sin aviso); el cifrado de la sesión se usa al enviar y recibir. Se reutiliza `Packet::channel` del 21 (no hay función de canal propia).
- `common/net/enet_transport.*` (mío): cifrado por conexión, métricas por opcode, `EnetClient::send_raw` y `set_cipher`; el paquete recibido apunta su canal en `Packet::channel`.
- Contrato nuevo `game/core/contracts/s23_network.hpp` (`INetworkGuard`).
- `tests/support/mock_client.*`: `start_encryption()` y `send_raw()`.
- `server/CMakeLists.txt`: `dev_cert.cpp`, `packet_cipher.cpp` y el ejecutable `tf_devcert`.
- `.gitignore`: `*.pem`.
- `shared/protocol/crypto_vectors.json` (nuevo) y `shared/protocol/opcodes/23-network.json`; `client/net/opcodes.gd` regenerado.

## Peticiones al cliente
1. **Quitar DTLS de `transport_enet.gd`** (`dtls_client_setup`): la ENet del servidor no habla el DTLS de Godot, así que hoy la conexión cifrada no puede funcionar. Conectar sin DTLS y, cuando esté listo, usar el cifrado propio (punto 3).
2. **Mandar `CMSG_PING` cada 30 s** en la pantalla de personajes y en el juego: el servidor cierra con `IDLE` a los 120 s sin recibir nada en el juego y a los 900 s en la pantalla de personajes. Al recibir `SMSG_SESSION_CLOSED`, enseñar el motivo (IDLE, PROTOCOL_ERROR…) y volver al login.
3. **Cifrado de ENet** (para encender `World.EncryptPackets = 1`), spec 23 R27-R31:
   - `H = ticket_hex.sha256_buffer()` (el pase tal como lo da `/v1/realm-ticket`).
   - Claves: HKDF-SHA256 hecho a mano con `HMACContext` (extraer: `PRK = HMAC(salt "tierras-fantasma/enet/v1", H)`; expandir 4 bloques con info `"session-keys"`), 128 bytes → `c2s_enc`, `c2s_mac`, `s2c_enc`, `s2c_mac`.
   - Primer paquete, en claro: `CMSG_ENCRYPTION_START` con `ticket_id = H[0..8]` y `proof = HMAC-SHA256(c2s_mac, "key-proof" + ticket_id)`.
   - Esperar `SMSG_ENCRYPTION_READY` ya cifrado. Si llega en claro un `SMSG_SESSION_CLOSED`, el pase no vale.
   - Cada paquete cifrado: `seq u32 LE` (por canal y dirección, empieza en 1) + `iv` (16 bytes de `Crypto.generate_random_bytes`) + `AESContext` en `MODE_CBC_ENCRYPT` sobre el paquete con **relleno PKCS#7 hecho a mano** (Godot no rellena) + `HMAC-SHA256(c2s_mac, canal u8 + seq + iv + cifrado)`. Al recibir: comprobar el HMAC antes de descifrar; canal 0, `seq` exactamente el siguiente; canal 1, mayor que el último.
   - Después mandar `CMSG_AUTH_SESSION` cifrado, como siempre.
   - Comprobar la implementación con `shared/protocol/crypto_vectors.json` (mismos bytes que el servidor).
4. Para el login HTTPS en local con `tools/dev-cert.ps1`: aceptar el certificado autofirmado solo en desarrollo (`TLSOptions.client_unsafe()` o cargar `dev-cert.pem` como raíz de confianza).

## Log
L1. Petición original, palabra por palabra (resumen de cabecera del coordinador omitido; lo propio del sistema): "=== TU SISTEMA: 23 · Protocolo de red, carpeta s23_network (+ server/src/common/net/). LA SPEC NO EXISTE AÚN: escríbela tú primero === Escribe docs/sistemas/23-protocolo-de-red.md siguiendo docs/sistemas/_plantilla.md, basándote en docs/arquitectura/referencia-azerothcore-trinitycore.md (sección 3) y en lo que YA está implementado. La spec debe documentar: Login por HTTPS + JSON: server/src/auth/ y los endpoints /v1/register, /v1/logon, /v1/realms y /v1/realm-ticket, con su formato. Los enums viajan por nombre. El pase de un solo uso: 32 bytes, hex en JSON y raw en CMSG_AUTH_SESSION; sha256 en auth.realm_ticket; consumido con UPDATE … RETURNING en el worldserver. ENet: 2 canales (0 fiable ordenado, 1 no fiable secuenciado), un paquete de protocolo por paquete ENet, cabecera opcode u16 + longitud u16, payload máximo 16 KiB, little-endian, tipos de opcodes.json (incluidos bytes y array). Catálogo y rangos: 0x00xx núcleo; 0xNN00 por sistema en shared/protocol/opcodes/NN-*.json; generación con tools/protocol/gen.py; golden.txt. Versionado: client_version y kProtocolVersion. Estados de sesión. Implementa la v0.1 de robustez (como AC/TC): Límites por sesión: cola de entrada en paquetes y bytes; paquetes por tic (ya existe); opcodes por segundo con políticas en datos (server/data/s23_network/opcode_limits.json: registrar, descartar o expulsar), como antidos_opcode_policies de AC. Tiempos de inactividad: en login y en juego. SMSG_SESSION_CLOSED con SessionCloseReason (ya está en opcodes.json) antes de cerrar por IDLE o PROTOCOL_ERROR. Métricas de red (bytes y paquetes por opcode, sesiones, cierres por motivo). Elección de canal por paquete: si el sistema 21 lo añade a la vez, puede haber conflicto; hazlo en una función pequeña y apúntalo. TLS del authserver en local: un script tools/dev-cert.ps1 o un comando que genere un certificado autofirmado de desarrollo con Mbed TLS (puedes compilar sus programas de ejemplo o usar la API desde una herramienta tf_devcert) y documentarlo. Un test que arranque el authserver con TLS real y lo consulte con MockClient (verify_tls=false). Cifrado de ENet: diseña en la spec el cifrado del paquete entero con una clave derivada del pase (HKDF-SHA256). Elige un algoritmo que Godot 4 pueda hacer con su API Crypto/AESContext/HMACContext: AES-256-CBC + HMAC-SHA256, cifrar y luego autenticar, con número de secuencia contra repeticiones. Impleméntalo en el servidor detrás de una opción de config apagada por defecto (World.EncryptPackets = 0), con tests. Apunta en "Peticiones al cliente" lo que el cliente debe hacer para activarlo."
L2. Decisión: el pase nunca viaja en claro con cifrado. Se deriva la clave de H = SHA-256(pase hex) (= `ticket_hash`, que el servidor ya tiene) y se manda solo `ticket_id` = 8 primeros bytes de H. Arrancar el cifrado no consume el pase; `CMSG_AUTH_SESSION` cifrado lo consume con el manejador del núcleo, sin duplicar lógica de 01.
L3. Decisión: tiempos 10 s sin autenticar (01 R25), 900 s en la pantalla de personajes (TC `SocketTimeOutTime`) y 120 s en el juego (más que los 60 s de AC porque el cliente aún no manda pings periódicos).
L4. Contradicción detectada: varios documentos dicen "ENet con DTLS"; la ENet del servidor no habla DTLS. Anotada en la spec (preguntas abiertas), no se tocan esos documentos.
L5. Tras el rebase (01-16, 18, 21, 22, 24): el 21 ya añadió `Packet::channel`, así que no hay `channel_for` propio; el 01 ya cierra a los 10 s sin `CMSG_AUTH_SESSION`, así que el 23 solo cierra por inactividad en `authenticated` y `in_world`. El límite por opcode es la red de seguridad general por encima de los límites de cada sistema.
L6. Prueba: `tools/server.ps1 test` en verde, 662 tests (22 del sistema 23, filtro `net_`).
