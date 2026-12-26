# Cuentas y acceso

> **Estado:** implementado (v0.1). · **Versión del juego:** v0.1 · **Depende de:** esqueleto del servidor (sesiones, tabla de opcodes, logs; ver [`odd/tasks/esqueleto-del-servidor.md`](../../odd/tasks/esqueleto-del-servidor.md)), transporte de red ([23 · Protocolo de red](23-protocolo-de-red.md): login por HTTPS y juego por ENet), base de datos `auth`, GM y moderación (`19-gm-y-moderacion.md`), cliente ([`cliente.md`](../arquitectura/cliente.md): pantallas de login, registro y reinos).

## Qué es
Todo lo que pasa antes de elegir personaje: crear una cuenta, entrar con usuario y contraseña, recibir la lista de reinos y saltar al reino con un pase de un solo uso. Incluye también la parte que el jugador casi no ve: límite de intentos, baneos y suspensiones, niveles de acceso (jugador, moderador, GM, administrador), un solo personaje conectado por cuenta, recuperación de la cuenta y los derechos del RGPD (edad mínima y borrado de datos).

El jugador ve tres pantallas: **registro**, **login** y **lista de reinos** (al principio, solo "Brumaria").

## Cómo lo hace WoW (y sus emuladores)

**Dos programas.** El *authserver* (en MaNGOS, *realmd*) recibe la primera conexión, comprueba la cuenta y devuelve la lista de reinos. El *worldserver* (en MaNGOS, *mangosd*) es el reino y vuelve a comprobar la sesión.

**Contraseña con SRP6.** El cliente clásico de WoW (hasta Wrath) nunca envía la contraseña: hace un intercambio SRP6 con el authserver (desafío, prueba del cliente, prueba del servidor). Del secreto común sale una **clave de sesión**. En AzerothCore la tabla `account` guarda `salt` y `verifier` (nunca la contraseña) y la `session_key` de la sesión actual, que se escribe al entrar y se borra al salir.

**Paso al reino.** El cliente se conecta al worldserver, recibe `SMSG_AUTH_CHALLENGE` y responde con `CMSG_AUTH_SESSION`. En TrinityCore el worldserver busca la cuenta en la base `auth`, lee su clave de sesión y comprueba un resumen criptográfico que mezcla el nombre de la cuenta, los dos desafíos y la clave. Después aplica, por orden: bloqueo por IP o país, silencio pendiente, baneo (`AUTH_BANNED`) y nivel mínimo del reino (`AUTH_UNAVAILABLE`). Solo entonces crea la sesión y carga los permisos. Después llega `CMSG_CHAR_ENUM` (lista de personajes).

**Códigos de resultado del login.** TrinityCore tiene, entre otros, `WOW_SUCCESS`, `WOW_FAIL_BANNED`, `WOW_FAIL_UNKNOWN_ACCOUNT`, `WOW_FAIL_INCORRECT_PASSWORD`, `WOW_FAIL_ALREADY_ONLINE`, `WOW_FAIL_SUSPENDED`, `WOW_FAIL_VERSION_INVALID` y `WOW_FAIL_DB_BUSY`. Distingue "cuenta desconocida" de "contraseña incorrecta".

**Tablas de la base `auth` (AzerothCore):**
- `account`: `id`, `username` (32), `salt`, `verifier`, `session_key`, `totp_secret` (autenticador), `email`, `reg_mail`, `joindate`, `last_ip`, `last_attempt_ip`, `failed_logins`, `locked` (solo desde la última IP), `lock_country`, `last_login`, `online`, `expansion`, `Flags`, `mutetime`, `mutereason`, `muteby`, `locale`, `os`, `recruiter`, `totaltime`.
- `account_banned`: `id`, `bandate`, `unbandate`, `bannedby`, `banreason`, `active`. No hay campo de "permanente": un `unbandate` anterior a la fecha actual equivale a baneo permanente.
- `account_access`: `id`, `gmlevel`, `RealmID` (-1 = todos los reinos), `comment`. El nivel decide qué comandos de GM puede usar.
- `realmlist`: `id`, `name`, `address`, `localAddress`, `port`, `icon` (normal, PvP, rol), `flag` (offline, recomendado, lleno, nuevos jugadores…), `timezone` (categoría o región), `allowedSecurityLevel` (nivel mínimo para entrar), `population`, `gamebuild` (versión de cliente aceptada).
- TrinityCore añade **RBAC**: `rbac_permissions`, `rbac_linked_permissions` (roles que agrupan permisos), `rbac_default_permissions` (permisos por defecto de cada nivel: jugador, moderador, GM, administrador) y `rbac_account_permissions` (excepciones por cuenta; con `granted = 0` se **deniega** y la denegación gana).

**Reglas configurables (AzerothCore, `authserver.conf`):**
- `WrongPass.MaxCount`: fallos de contraseña antes de banear (0 = desactivado, valor por defecto).
- `WrongPass.BanTime`: duración de ese baneo (600 s por defecto; 0 = permanente).
- `WrongPass.BanType`: banear la IP (por defecto) o la cuenta.
- `BanExpiryCheckInterval`: cada cuánto se limpian los baneos caducados (60 s).
- `RealmsStateUpdateDelay`: cada cuánto se refresca la lista de reinos (20 s).
- `AllowLoggingIPAddressesInDatabase`: si se guardan IPs en la base de datos.

**Lo que hacen fuera del servidor.** Los emuladores no tienen pantalla de registro: las cuentas se crean por consola (`account create`) o por una web aparte. En WoW, el registro y la recuperación de la cuenta van por la web de Battle.net, no por el cliente.

## Decisiones para Tierras Fantasma

**Copiamos:** authserver y worldserver separados; la base `auth` con cuentas, baneos, accesos por reino y lista de reinos; un pase que el authserver da y el worldserver comprueba contra la base `auth`; niveles de acceso con permisos por datos y excepciones por cuenta que pueden denegar; el orden de comprobaciones al entrar al reino; la idea de `realmcharacters` (cuántos personajes tiene la cuenta en cada reino, para la lista de reinos).

**Adaptamos:**
- **Contraseña por TLS + Argon2id en vez de SRP6.** Lo decidió ya [`multijugador.md`](../arquitectura/multijugador.md). Es más simple y legible (es material del curso) y TLS protege el viaje. El hash se guarda en formato PHC (`$argon2id$v=19$m=…,t=…,p=…$sal$hash`), que lleva sus propios parámetros: se pueden subir más adelante y rehacer el hash en el siguiente login correcto.
- **Pase al reino firmado y de un solo uso.** El authserver genera un pase aleatorio de 32 bytes, lo firma con BLAKE2b con clave (BLAKE2b ya viene dentro de la implementación de referencia de Argon2: **cero dependencias nuevas**) y guarda solo su resumen en `auth`. El worldserver comprueba la firma y, en la base de datos, que no esté caducado ni usado. Cumple el "token firmado y de corta duración" de `multijugador.md` y además se puede revocar, como la `session_key` de WoW.
- **Registro desde el cliente** (pantalla propia), porque la comunidad entra desde el juego y no hay web todavía. La recuperación de la cuenta necesita correo electrónico (ver preguntas abiertas).
- **Límite de intentos con bloqueo temporal, no con baneo.** El `WrongPass` de los emuladores banea; nosotros bloqueamos unos minutos por cuenta y por IP, para que un atacante no pueda banear cuentas ajenas a propósito.
- **Un solo mensaje para "usuario o contraseña incorrectos".** WoW distingue cuenta desconocida y contraseña incorrecta; eso permite averiguar qué cuentas existen. Nosotros no lo distinguimos.
- **Baneo permanente explícito** (`expires_at` vacío) en lugar del truco de la fecha pasada. Es más legible.
- **Suspensión** (temporal) y **baneo** (permanente) como dos tipos del mismo registro, y **silencio** (sin chat) en tabla aparte, como el `mutetime` de WoW.
- **Niveles de acceso:** 0 jugador, 1 moderador, 2 GM, 3 administrador. La consola del servidor no es un nivel de cuenta: es quien tiene acceso a la máquina.
- **IPs con resumen con clave.** Para limitar intentos basta la memoria; para banear IPs se guarda un resumen con clave de la IP, nunca la IP en claro (RGPD, minimización). No hay bloqueo por país.
- **RGPD:** edad mínima declarada al registrarse, aceptación versionada de la política de privacidad, borrado de la cuenta a petición y exportación de los datos.

**Dejamos fuera (por ahora):**
- Autenticador (TOTP). Es útil, pero no es v0.1. Queda anotado para más adelante.
- Varias versiones de cliente a la vez (el `expansion` de WoW): solo se acepta la versión actual del cliente.
- Cola de entrada al reino. Se diseñará con el pico de la campana (vídeo 8).
- Reclutamiento de amigos, cuentas de prueba, control parental y todo lo relacionado con pagos: **sin dinero real**.

## Requisitos

**Registro**
R1. El authserver crea una cuenta con `CMSG_AUTH_REGISTER` si el nombre de usuario, la contraseña, el correo y las aceptaciones son válidos; responde con `SMSG_AUTH_REGISTER_RESULT`.
R2. El nombre de usuario tiene de 3 a 16 caracteres `a-z`, `0-9` y `_`, se guarda en minúsculas y es único sin distinguir mayúsculas. Es distinto del nombre de los personajes y nunca se enseña a otros jugadores.
R3. La contraseña tiene de 10 a 128 caracteres, no puede ser igual al nombre de usuario y no puede estar en la lista de contraseñas comunes (datos, no código). No se imponen reglas de "una mayúscula y un símbolo".
R4. El registro exige marcar la declaración de edad mínima y aceptar la versión vigente de la política de privacidad y de las normas. Se guardan la fecha y la versión aceptada. No se guarda la fecha de nacimiento.
R5. El correo se guarda normalizado (minúsculas, sin espacios) y es único. Si ya existe, la respuesta al cliente es la misma que si el registro fuera bien ("revisa tu correo"), para no revelar qué correos están registrados.
R6. Cada IP puede crear como mucho 3 cuentas al día (configurable). Al superarlo, `REGISTER_RATE_LIMITED`.

**Contraseñas**
R7. Las contraseñas se guardan solo como hash Argon2id en formato PHC, con sal aleatoria de 16 bytes y parámetros mínimos m = 19 MiB, t = 2, p = 1 (recomendación de OWASP), configurables.
R8. Si un login correcto encuentra un hash con parámetros más bajos que los configurados, se rehace el hash con los nuevos en ese momento.
R9. El cálculo de Argon2 va en un grupo de hilos aparte con un máximo de hashes simultáneos (configurable). Si la cola está llena, se responde `LOGON_SERVER_BUSY` sin calcular nada.
R10. El cambio de contraseña (`CMSG_ACCOUNT_CHANGE_PASSWORD`) exige la contraseña actual y cierra todas las demás sesiones y pases de la cuenta.

**Login**
R11. `CMSG_AUTH_LOGON` lleva usuario, contraseña, versión del cliente e idioma. El authserver responde con `SMSG_AUTH_LOGON_RESULT`.
R12. Si la versión del cliente no es la aceptada, responde `LOGON_VERSION_INVALID` antes de mirar la cuenta.
R13. Usuario inexistente y contraseña incorrecta dan el mismo resultado, `LOGON_INVALID_CREDENTIALS`. Si el usuario no existe, se calcula igualmente un Argon2 contra un hash ficticio para que el tiempo de respuesta no lo delate.
R14. Una cuenta baneada recibe `LOGON_BANNED`; una suspendida, `LOGON_SUSPENDED` con la fecha de fin. Ambas incluyen el motivo pensado para el jugador, nunca la nota interna.
R15. El login correcto cancela una petición de borrado de cuenta pendiente (R40) y lo avisa en la respuesta.
R16. El login correcto devuelve un **token de sesión del authserver** (opaco, 32 bytes aleatorios, se guarda solo su resumen). Con él (cabecera `Authorization: Bearer`) se piden lista de reinos, pase, cambio de contraseña y borrado de cuenta: es el estado `logged_in`. Caduca a los 5 minutos sin actividad.

**Límite de intentos**
R17. Se cuentan los fallos de login por cuenta y por IP en una ventana deslizante de 15 minutos (configurable).
R18. Con 5 fallos en la ventana, la cuenta queda bloqueada 15 minutos para cualquier IP; con 20 fallos, la IP queda bloqueada 15 minutos para cualquier cuenta. La respuesta es `LOGON_RATE_LIMITED` con los segundos que faltan, y no se calcula Argon2.
R19. El bloqueo temporal nunca se convierte en baneo automático. Un login correcto pone a cero el contador de la cuenta, no el de la IP.

**Lista de reinos y pase al reino**
R20. `CMSG_REALM_LIST` devuelve los reinos de `realmlist` con nombre, estado (en línea, fuera de línea, lleno, recomendado), población aproximada y cuántos personajes tiene la cuenta en cada uno. Los reinos con `allowed_access_level` mayor que el de la cuenta no aparecen.
R21. `CMSG_REALM_TICKET_REQUEST` (con el id del reino) devuelve un pase de 32 bytes aleatorios, la dirección y el puerto del reino. El pase va firmado (BLAKE2b con clave), ligado a la cuenta y al reino, caduca a los 60 segundos y sirve una sola vez.
R22. En la base `auth` se guarda solo el resumen del pase, nunca el pase. La clave de firma vive en la configuración local de los servidores, nunca en el repositorio.
R23. El estado de los reinos se refresca cada 20 segundos (configurable), como `RealmsStateUpdateDelay`.

**Entrada al reino**
R24. Lo primero que envía el cliente al worldserver es `CMSG_AUTH_SESSION` con el pase y la versión. Cualquier otro opcode en estado `unauthenticated` se descarta y, al tercero, se cierra la conexión.
R25. Si no llega `CMSG_AUTH_SESSION` en 10 segundos, el worldserver cierra la conexión.
R26. El worldserver comprueba, en este orden: firma, reino, caducidad, que no esté usado, versión, baneo y suspensión, y nivel mínimo del reino. Marca el pase como usado en la misma operación que lo comprueba, para que dos conexiones con el mismo pase no puedan entrar las dos.
R27. Si todo va bien responde `SMSG_AUTH_RESPONSE` con `AUTH_OK`, el nivel de acceso y un **pase de reconexión**; la sesión pasa a `authenticated` (eligiendo personaje). Si no, responde el motivo y cierra.
R28. El pase de reconexión es de un solo uso, vale 120 segundos desde que se corta la conexión y se renueva en cada reconexión correcta (`CMSG_AUTH_RECONNECT`). Lo usa el sistema de personajes para volver al mismo personaje (ver [`02-personajes.md`](02-personajes.md)).

**Un solo personaje conectado por cuenta**
R29. Una cuenta solo puede tener una sesión en un reino. Si entra una sesión nueva válida, la antigua recibe `SMSG_SESSION_CLOSED` con motivo `DUPLICATE_LOGIN`, su personaje se guarda y sale del mundo, y después entra la nueva. Gana siempre la sesión más reciente, como en WoW.
R30. La sesión nueva no puede cargar un personaje hasta que la antigua haya terminado de guardarlo.

**Baneos, suspensiones y silencios**
R31. Un moderador o superior puede suspender una cuenta de 1 hora a 90 días; un GM o superior puede banearla para siempre. Cada acción guarda quién, cuándo, el motivo para el jugador y una nota interna.
R32. Al banear o suspender una cuenta conectada, su sesión se cierra en menos de 1 segundo con motivo `BANNED` o `SUSPENDED`, y se invalidan sus pases.
R33. Las suspensiones caducadas se desactivan solas (comprobación cada 60 segundos, configurable). Levantar un baneo antes de tiempo guarda quién y cuándo.
R34. Un GM o superior puede banear una IP (por su resumen con clave) durante un tiempo o para siempre. Una IP baneada no puede registrar cuentas ni hacer login.
R35. Un moderador o superior puede silenciar una cuenta (sin chat) de 1 minuto a 30 días. El silencio no impide jugar.

**Niveles de acceso y permisos**
R36. Cada cuenta tiene un nivel por reino (o para todos): 0 jugador, 1 moderador, 2 GM, 3 administrador. Por defecto, 0.
R37. Cada comando o acción privilegiada tiene un permiso con nombre (`account.mute`, `account.suspend`, `account.ban`, `ip.ban`, `character.rename_flag`, `character.teleport`, `access.grant`…). Los permisos de cada nivel están en datos. Una excepción por cuenta puede conceder o denegar un permiso; la denegación gana.
R38. Nadie puede conceder un nivel igual o mayor que el suyo. Solo un administrador cambia niveles, y nunca el suyo.
R39. Toda acción privilegiada queda en la tabla de auditoría `gm_action_log` (quién, qué, a quién, cuándo, resultado), también las denegadas.

**RGPD, recuperación y borrado**
R40. `CMSG_ACCOUNT_DELETE_REQUEST` (con la contraseña) programa el borrado a 14 días. Durante ese plazo la cuenta puede entrar y el login lo cancela (R15). Al vencer, se borran la cuenta, el correo, los pases, los personajes de todos los reinos y sus datos; en la auditoría queda solo el id numérico.
R41. Los baneos de una cuenta borrada se conservan solo como el resumen con clave del correo, para impedir que vuelva a registrarse con él mientras dure el baneo.
R42. La persona puede pedir una exportación de sus datos (cuenta y personajes) en JSON. En v0.1 la genera un administrador a mano; la petición queda registrada.
R43. La recuperación (`CMSG_ACCOUNT_RECOVERY_REQUEST`) envía al correo un código de un solo uso de 8 caracteres que vale 30 minutos. La respuesta al cliente es siempre la misma exista o no la cuenta. Como mucho 3 peticiones por cuenta y hora, y 5 intentos de código antes de anularlo.
R44. `CMSG_ACCOUNT_RECOVERY_CONFIRM` con un código válido pone la contraseña nueva (mismas reglas que R3) y cierra todas las sesiones y pases de la cuenta.

**Seguridad de la conexión**
R45. Toda conexión va cifrada: el authserver solo escucha HTTPS (TLS 1.2 o superior) y el worldserver solo acepta la sesión con el pase del authserver (ver `23-protocolo-de-red.md` para el cifrado de ENet). Sin cifrado, el servidor no acepta la conexión.
R46. Ningún log, métrica, traza ni mensaje de error contiene contraseñas, hashes, pases, códigos de recuperación, correos, nombres de usuario ni IPs.

## Datos

Todo en la base **`auth`**. Los tipos son orientativos (SQLite al principio, PostgreSQL después). Las fechas, en UTC.

**`account`**
| Campo | Tipo | Nota |
|---|---|---|
| `id` | entero, PK | Identificador interno. Es lo único que sale en logs y auditoría |
| `username` | texto(16), único | En minúsculas |
| `password_hash` | texto | Cadena PHC de Argon2id (incluye sal y parámetros) |
| `email` | texto(254), único | Normalizado. Solo para recuperación y avisos |
| `email_hash` | binario(32) | Resumen con clave del correo (para R41) |
| `email_verified_at` | fecha, nulo | Pendiente de decidir si se exige verificar |
| `locale` | texto(5) | `es-ES` por defecto |
| `created_at` | fecha | |
| `last_login_at` | fecha, nulo | |
| `password_changed_at` | fecha | |
| `age_confirmed_at` | fecha | Declaración de edad mínima (R4) |
| `privacy_version` | texto | Versión de la política aceptada |
| `rules_version` | texto | Versión de las normas aceptadas |
| `delete_requested_at` | fecha, nulo | Borrado programado (R40) |
| `flags` | entero | Máscara de bits (reservado: verificación, acceso anticipado…) |

**`account_access`** (como `account_access` de los emuladores)
| Campo | Tipo | Nota |
|---|---|---|
| `account_id` | entero, PK | → `account.id` |
| `realm_id` | entero, PK | -1 = todos los reinos |
| `access_level` | entero | 0 jugador, 1 moderador, 2 GM, 3 administrador |
| `granted_by` | entero | Cuenta que lo concedió |
| `granted_at` | fecha | |
| `comment` | texto | Para humanos; el servidor no lo usa |

**`access_permission`**: `id`, `name` (único, en inglés, p. ej. `account.ban`), `description`.

**`access_level_permission`**: `access_level`, `permission_id`. Permisos por defecto de cada nivel (como `rbac_default_permissions`). Los niveles altos incluyen los de los bajos al cargar los datos.

**`account_permission_override`**: `account_id`, `realm_id`, `permission_id`, `granted` (1 concede, 0 deniega), `set_by`, `set_at`.

**`account_ban`** (baneos y suspensiones)
| Campo | Tipo | Nota |
|---|---|---|
| `id` | entero, PK | |
| `account_id` | entero | → `account.id` (nulo si la cuenta se borró) |
| `email_hash` | binario(32) | Copia para R41 |
| `kind` | entero | 1 suspensión, 2 baneo |
| `created_at` | fecha | |
| `expires_at` | fecha, nulo | Nulo = permanente |
| `issued_by` | entero | Cuenta del moderador o GM; 0 = consola |
| `player_reason` | texto | Lo que ve el jugador |
| `internal_note` | texto | Solo para el equipo |
| `active` | booleano | |
| `lifted_by`, `lifted_at` | entero, fecha, nulos | Si se levanta antes |

**`ip_ban`**: `ip_hash` (PK), `created_at`, `expires_at` (nulo = permanente), `issued_by`, `internal_note`.

**`account_mute`**: `id`, `account_id`, `created_at`, `expires_at`, `issued_by`, `player_reason`, `active`.

**`account_ticket`** (pases al reino y de reconexión)
| Campo | Tipo | Nota |
|---|---|---|
| `token_hash` | binario(32), PK | Resumen del pase, nunca el pase |
| `account_id` | entero | |
| `realm_id` | entero | |
| `kind` | entero | 1 entrada al reino, 2 reconexión |
| `created_at` | fecha | |
| `expires_at` | fecha | 60 s (entrada) o 120 s desde el corte (reconexión) |
| `used_at` | fecha, nulo | Un solo uso |

**`account_recovery`**: `account_id`, `code_hash`, `created_at`, `expires_at`, `used_at`, `attempts`.

**`realmlist`** (como `realmlist` de los emuladores)
| Campo | Tipo | Nota |
|---|---|---|
| `id` | entero, PK | Coincide con `RealmID` del `worldserver.conf` |
| `name` | texto(32) | "Brumaria" |
| `address`, `port` | texto, entero | Dirección pública del worldserver |
| `flags` | entero | Fuera de línea, recomendado, lleno, nuevos jugadores |
| `region` | entero | España, Latinoamérica… (como `timezone`) |
| `allowed_access_level` | entero | Nivel mínimo para verlo y entrar (para pruebas cerradas) |
| `client_build` | entero | Versión de cliente aceptada |
| `population` | real | Calculada por el worldserver |
| `max_players` | entero | Para calcular "lleno" |

**`realm_characters`** (como `realmcharacters`): `realm_id`, `account_id`, `num_chars`. La actualiza el worldserver al crear, borrar o recuperar personajes.

**`gm_action_log`** (auditoría, no es observabilidad): `id`, `actor_account_id`, `realm_id`, `permission`, `target_account_id`, `target_character_guid`, `allowed`, `created_at`, `detail` (sin datos personales). Se conserva 2 años (pendiente de confirmar).

Los contadores de intentos de login (R17-R18) viven **en memoria** del authserver: si se reinicia, se pierden, y no pasa nada grave.

## Mensajes cliente-servidor

**Transporte (decidido el 2026-12-08): el authserver es un servicio HTTPS con JSON.** Cada pareja `CMSG_…`/`SMSG_…` de esta tabla es un endpoint `POST` cuyo cuerpo lleva los mismos campos y cuya respuesta lleva el mismo resultado (`LOGON_OK`, `REGISTER_USERNAME_TAKEN`…): `/v1/register`, `/v1/logon`, `/v1/realms` (GET), `/v1/realm-ticket`, `/v1/account/password`, `/v1/account/delete`, `/v1/account/recovery/request`, `/v1/account/recovery/confirm`. El catálogo exacto, los códigos HTTP y el formato de error están en [23 · Protocolo de red](23-protocolo-de-red.md). Los opcodes de la tabla se conservan como nombres de los mensajes; los del worldserver sí son opcodes ENet.

Estados del authserver: `connected` (sin token) y `logged_in` (con token de sesión válido). Estados del worldserver (del esqueleto): `unauthenticated`, `authenticated`, `in_world`. Todos los textos tienen longitud máxima; un campo más largo invalida el paquete entero.

| Opcode | Dirección | Estado de sesión | Contenido | Validación del servidor |
|---|---|---|---|---|
| `CMSG_AUTH_REGISTER` | cliente → authserver | `connected` | usuario, contraseña, correo, versión de cliente, `age_confirmed`, versión de política y de normas | IP no baneada ni sobre el límite (R6); formato de usuario (R2), contraseña (R3) y correo; declaraciones marcadas y versiones vigentes (R4); usuario libre |
| `SMSG_AUTH_REGISTER_RESULT` | authserver → cliente | — | resultado: `REGISTER_OK`, `REGISTER_USERNAME_TAKEN`, `REGISTER_INVALID_USERNAME`, `REGISTER_WEAK_PASSWORD`, `REGISTER_INVALID_EMAIL`, `REGISTER_TERMS_REQUIRED`, `REGISTER_RATE_LIMITED`, `REGISTER_VERSION_INVALID` | — (correo repetido devuelve `REGISTER_OK`, R5) |
| `CMSG_AUTH_LOGON` | cliente → authserver | `connected` | usuario, contraseña, versión, idioma | versión (R12); IP y cuenta sin bloqueo (R18); IP no baneada; cola de Argon2 con hueco (R9); hash correcto (R13); baneo o suspensión (R14) |
| `SMSG_AUTH_LOGON_RESULT` | authserver → cliente | — | resultado: `LOGON_OK`, `LOGON_INVALID_CREDENTIALS`, `LOGON_BANNED`, `LOGON_SUSPENDED`, `LOGON_RATE_LIMITED`, `LOGON_VERSION_INVALID`, `LOGON_SERVER_BUSY`; fin de suspensión o segundos de espera; motivo para el jugador; aviso de borrado cancelado | — |
| `CMSG_REALM_LIST` | cliente → authserver | `logged_in` | — | Como mucho 1 cada 2 s |
| `SMSG_REALM_LIST` | authserver → cliente | — | por reino: id, nombre, estado, región, población, nº de personajes de la cuenta | Filtra por `allowed_access_level` (R20) |
| `CMSG_REALM_TICKET_REQUEST` | cliente → authserver | `logged_in` | id del reino | Reino existe, en línea y visible para la cuenta; como mucho 3 pases por minuto |
| `SMSG_REALM_TICKET` | authserver → cliente | — | resultado, pase (32 bytes + firma), dirección, puerto | — |
| `CMSG_ACCOUNT_CHANGE_PASSWORD` | cliente → authserver | `logged_in` | contraseña actual, contraseña nueva | Actual correcta (cuenta como fallo de login si no, R17); nueva válida (R3) |
| `CMSG_ACCOUNT_DELETE_REQUEST` | cliente → authserver | `logged_in` | contraseña | Contraseña correcta; no hay ya un borrado pendiente |
| `CMSG_ACCOUNT_RECOVERY_REQUEST` | cliente → authserver | `connected` | correo | Límites de R43; respuesta idéntica exista o no |
| `CMSG_ACCOUNT_RECOVERY_CONFIRM` | cliente → authserver | `connected` | correo, código, contraseña nueva | Código vigente, no usado, intentos < 5; contraseña válida |
| `SMSG_ACCOUNT_RESULT` | authserver → cliente | — | operación, resultado | — |
| `CMSG_AUTH_SESSION` | cliente → worldserver | `unauthenticated` | pase, versión de cliente | Orden de R26; un solo `CMSG_AUTH_SESSION` por conexión (un segundo cierra la conexión) |
| `CMSG_AUTH_RECONNECT` | cliente → worldserver | `unauthenticated` | pase de reconexión, versión | Pase de tipo reconexión, vigente, no usado, misma cuenta y reino; después, igual que R26 |
| `SMSG_AUTH_RESPONSE` | worldserver → cliente | — | resultado: `AUTH_OK`, `AUTH_INVALID_TICKET`, `AUTH_BANNED`, `AUTH_SUSPENDED`, `AUTH_UNAVAILABLE` (nivel del reino), `AUTH_VERSION_INVALID`, `AUTH_SERVER_FULL`; nivel de acceso; pase de reconexión nuevo | — |
| `SMSG_SESSION_CLOSED` | worldserver → cliente | — | motivo: `DUPLICATE_LOGIN`, `BANNED`, `SUSPENDED`, `KICKED`, `SERVER_SHUTDOWN`, `IDLE`, `PROTOCOL_ERROR` | — |
| `CMSG_PING` | cliente → worldserver | `authenticated`, `in_world` | número de secuencia, latencia medida | Como mucho 1 por segundo |
| `SMSG_PONG` | worldserver → cliente | — | número de secuencia | — |

Los comandos de GM (silenciar, suspender, banear, conceder nivel) no tienen opcode propio en este documento: llegan por el chat o la consola y los define la spec de GM y moderación (`19-gm-y-moderacion.md`). Lo que sí fija este documento es que **cada uno comprueba su permiso en el servidor** (R37) y queda en la auditoría (R39).

## Reglas de autoridad y anti-trampas
- **El cliente nunca manda su nivel de acceso, su id de cuenta ni su estado de baneo.** El servidor los lee de `auth` al validar el pase.
- **Fuerza bruta y relleno de credenciales:** límites por cuenta y por IP antes de calcular Argon2 (R17-R18). El bloqueo es temporal para que nadie pueda dejar sin juego a otro a base de fallar su contraseña.
- **Averiguar qué cuentas existen:** mismo mensaje y mismo tiempo para usuario inexistente y contraseña incorrecta (R13); mismo mensaje en el registro con correo repetido (R5) y en la recuperación (R43).
- **Denegación de servicio con Argon2:** Argon2 es caro a propósito. Cola con tope, límites antes de calcular y `LOGON_SERVER_BUSY` en vez de esperar (R9).
- **Robo o repetición del pase:** 60 segundos de vida, un solo uso marcado en la misma operación que lo comprueba (R26), ligado a cuenta y reino, firmado y guardado solo como resumen (R21-R22).
- **Inundación antes de autenticar:** solo se acepta `CMSG_AUTH_SESSION` o `CMSG_AUTH_RECONNECT`; tope de 10 segundos (R25); paquetes de más de 1 KiB en `unauthenticated` cierran la conexión.
- **Spam de cuentas:** 3 registros por IP y día (R6); baneo de IP por resumen (R34).
- **Evasión de baneo** con el mismo correo: resumen del correo en el baneo (R41).
- **Abuso de poder de un GM:** permisos por acción, nadie se sube de nivel (R38), auditoría también de lo denegado (R39).
- **Sesiones dobles para duplicar objetos:** una sola sesión por cuenta y la nueva no carga personaje hasta que la vieja ha guardado (R29-R30).

## Observabilidad

Los logs usan el formato del esqueleto (JSON, un objeto por línea, con `ts`, `level`, `service`, `event`). **Regla:** el único identificador de una persona que puede salir es `account_id`, un número interno que no dice nada fuera del sistema. Nunca usuario, correo, IP, contraseña, hash, pase ni código.

**Eventos anchos (uno por operación, con todo su contexto):**
| Evento | Servicio | Campos clave |
|---|---|---|
| `auth.register` | authserver | `result`, `duration_ms`, `account_id` (si se crea) |
| `auth.logon` | authserver | `result`, `account_id` (si existe), `argon2_ms`, `queue_ms`, `rehashed`, `client_build` |
| `auth.rate_limited` | authserver | `scope` (`account` o `ip`), `account_id` (si aplica), `remaining_s` |
| `auth.realm_ticket` | authserver | `result`, `account_id`, `realm_id` |
| `auth.password_changed` | authserver | `account_id`, `via` (`change` o `recovery`), `sessions_closed` |
| `auth.recovery_requested` | authserver | `result` (sin decir si la cuenta existe en el log de nivel info) |
| `auth.account_delete` | authserver | `account_id`, `stage` (`requested`, `cancelled`, `executed`), `characters_deleted` |
| `auth.route_failed` | authserver | `path`, `error`. Una ruta ha fallado por dentro; quien llama recibe un 500 sin detalles |
| `auth.maintenance_failed` | authserver | `error`. Se reintenta en la siguiente pasada |
| `world.auth_session` | worldserver | `result`, `account_id`, `realm_id`, `reconnect`, `duration_ms` |
| `world.session_closed` | worldserver | `account_id`, `reason`, `session_s` |
| `world.duplicate_login` | worldserver | `account_id`, `old_session_save_ms` |
| `gm.action` | worldserver / authserver | `actor_account_id`, `permission`, `target_account_id`, `allowed` |

**Métricas:**
- `auth_logon_total{result}`, `auth_register_total{result}`, `world_auth_session_total{result}`.
- `auth_argon2_duration_ms` (histograma) y `auth_argon2_queue_depth`.
- `auth_rate_limited_total{scope}`, `auth_ip_bans_active`, `account_bans_active{kind}`.
- `world_sessions_active{state}`, `world_duplicate_login_total`, `world_session_closed_total{reason}`.
- `gm_actions_total{permission,allowed}`.

**Alertas sugeridas:** subida brusca de `LOGON_INVALID_CREDENTIALS` (relleno de credenciales), cola de Argon2 llena más de 1 minuto, `AUTH_INVALID_TICKET` alto (alguien prueba pases).

## Casos de prueba

**Normales**
- Registro válido crea la cuenta con hash PHC Argon2id y las versiones aceptadas guardadas.
- Login correcto devuelve `LOGON_OK`; la lista de reinos muestra "Brumaria" con el número de personajes de la cuenta.
- Pase pedido, `CMSG_AUTH_SESSION` con él: `AUTH_OK` y la sesión en `authenticated`.
- Cambio de contraseña cierra las otras sesiones.
- Recuperación con código válido cambia la contraseña y cierra sesiones.
- Petición de borrado y login antes de 14 días: borrado cancelado y aviso en la respuesta.
- Borrado vencido: desaparecen cuenta, correo, pases y personajes; la auditoría solo guarda el id.

**Límites**
- Usuario de 2 y de 17 caracteres rechazados; de 3 y de 16, aceptados. Mayúsculas convertidas.
- Contraseña de 9 rechazada, de 10 aceptada, de 129 rechazada; contraseña de la lista común rechazada.
- Quinto fallo de la cuenta en 15 minutos: bloqueo; el sexto intento con la contraseña buena sigue bloqueado; a los 15 minutos, entra.
- Vigésimo fallo desde una IP con cuentas distintas: bloqueo de la IP.
- Pase usado a los 59 s: válido; a los 61 s: `AUTH_INVALID_TICKET`.
- Suspensión que caduca: la cuenta entra en la siguiente comprobación sin intervención.
- Hash con parámetros antiguos: el login lo rehace con los nuevos.
- Cuarta cuenta desde la misma IP en un día: `REGISTER_RATE_LIMITED`.

**Abusos**
- Usuario inexistente y contraseña incorrecta: misma respuesta y tiempos comparables (diferencia media por debajo de un umbral).
- Mismo pase en dos conexiones a la vez: solo una entra.
- Pase de otro reino o con la firma alterada: rechazado.
- Opcode de lista de personajes antes de `CMSG_AUTH_SESSION`: descartado; al tercero, conexión cerrada.
- Conexión que no envía nada en 10 s: cerrada.
- Segundo `CMSG_AUTH_SESSION` en la misma conexión: conexión cerrada.
- Segunda sesión de la misma cuenta: la primera recibe `DUPLICATE_LOGIN`, su personaje se guarda antes de que la nueva pueda cargar uno.
- Moderador que intenta banear para siempre: denegado y registrado en `gm_action_log`.
- GM que intenta darse nivel de administrador: denegado.
- Excepción que deniega `account.mute` a un GM: el GM no puede silenciar aunque su nivel lo permita.
- Registro con un correo ya usado: misma respuesta que un registro correcto; no se crea cuenta.
- Correo de una cuenta baneada y borrada: no puede registrarse mientras dure el baneo.
- Cola de Argon2 llena: `LOGON_SERVER_BUSY` sin calcular.
- Revisión automática de los logs de los tests: ninguna línea contiene la contraseña, el correo, el usuario ni el pase usados en el test.

## Implementación v0.1 (2026-12-08)

Detalle y tareas en [`odd/tasks/sistema-01-cuentas.md`](../../odd/tasks/sistema-01-cuentas.md). Código en `server/src/auth/` (authserver) y `server/src/game/systems/s01_accounts/` (worldserver); tablas en `server/sql/auth/01_001_accounts.sql`.

Decisiones tomadas al implementar:
- **Rutas HTTPS:** las de la tabla de mensajes y además `GET /v1/terms` (edad mínima y versiones vigentes de política y normas, para la pantalla de registro), `POST /v1/account/export` (petición de exportación, R42) y `GET /v1/admin/export?account_id=N` (la genera un administrador con el permiso `account.export`).
- **Resultados por nombre:** enums `RegisterResult` (con `REGISTER_SERVER_BUSY` si la cola de Argon2 está llena) y `AccountResult` (`ACCOUNT_OK`, `ACCOUNT_INVALID_PASSWORD`, `ACCOUNT_WEAK_PASSWORD`, `ACCOUNT_DELETE_PENDING`, `ACCOUNT_INVALID_CODE`, `ACCOUNT_RATE_LIMITED`, `ACCOUNT_SERVER_BUSY`) en `shared/protocol/opcodes/01-accounts.json`.
- **Login:** `LOGON_BANNED`/`LOGON_SUSPENDED` llevan `reason` y la suspensión `ends_at`; `LOGON_RATE_LIMITED` lleva `retry_after`; `LOGON_OK` lleva `deletion_cancelled`. Una IP baneada recibe `LOGON_BANNED` sin motivo y, al registrarse, `REGISTER_RATE_LIMITED`.
- **Correo opcional** en v0.1 (pregunta 2): sin correo no hay recuperación. Sin proveedor de correo, el código de recuperación solo sale en el log de nivel `debug` (evento `auth.recovery_code`), nunca en `info`.
- **Sanciones:** nadie sanciona una cuenta de su nivel o superior; la consola puede todo. El baneo es siempre permanente; lo temporal es una suspensión. El baneo de IP usa el resumen de la última IP de la cuenta (`account.last_ip_hash`).
- **Clave de los resúmenes** (IPs, correos, códigos): `Auth.HashKey`, solo en la configuración local.
- **Borrado:** el authserver borra la cuenta y la apunta en `account_deletion`; los personajes de cada reino los borra el sistema 02.

Queda para más adelante: pase firmado con BLAKE2b (R21; hoy el pase es aleatorio y solo se guarda su resumen), pase de reconexión (R28), descarte y cierre al tercer opcode antes de autenticar (R24), límite de la lista de reinos (1 cada 2 s), la espera de R30 (la coordina el sistema 02 al guardar) y cerrar las sesiones del mundo al cambiar la contraseña (el authserver solo cierra sus tokens y pases).

## Preguntas abiertas
1. ~~Edad mínima~~: decidido el 2026-12-08, **como Blizzard**: la edad de consentimiento digital del país del jugador, sin cuentas gestionadas por padres. Como el servicio está en España, se aplica **14 años** a todos (art. 7 de la LOPDGDD), configurable (`Auth.MinimumAge`) por si la ley sube a 16. Se declara con una casilla al registrarse.
2. **Correo:** la recuperación necesita enviar correos (un proveedor SMTP, que depende del alojamiento). ¿Correo obligatorio desde v0.1? ¿Hay que verificarlo antes de jugar? Si no hay correo en v0.1, la recuperación la haría un administrador a mano.
3. **¿Registro en el cliente o en una web?** WoW lo hace en la web. Si el acceso es solo para miembros del canal (pendiente de decidir), quizá convenga un registro con código de invitación o ligado a la membresía.
4. **Acceso abierto o solo miembros** (pendiente en `AGENTS.md`): el diseño lo soporta con `allowed_access_level` del reino o con una marca en `account.flags`, pero hay que decidir cuál.
5. ~~Transporte del authserver~~: decidido el 2026-12-08, **HTTPS** para el login y ENet para el juego.
6. **Plazos:** ¿14 días de gracia para borrar la cuenta? ¿2 años de auditoría de GM? ¿Borramos cuentas inactivas tras X años?
7. **Guardar IPs:** propongo no guardar nunca IPs en claro (solo resumen con clave para baneos). Eso impide banear rangos de IPs. ¿Te vale?
8. **¿Autenticador (TOTP) para GMs y administradores** ya en v0.1? Lo recomiendo para las cuentas con poder, aunque los jugadores lo tengan más adelante.
9. **Moderadores de la comunidad:** ¿quién concede los niveles 1 y 2, y qué puede hacer exactamente un moderador frente a un GM? La tabla de permisos por nivel queda por rellenar contigo.

## Fuentes
- [AzerothCore: tabla `account`](https://www.azerothcore.org/wiki/account)
- [AzerothCore: tabla `account_banned`](https://www.azerothcore.org/wiki/account_banned)
- [AzerothCore: tabla `account_access`](https://www.azerothcore.org/wiki/account_access)
- [AzerothCore: tabla `realmlist`](https://www.azerothcore.org/wiki/realmlist)
- [AzerothCore: `authserver.conf.dist` (WrongPass, BanExpiryCheckInterval, RealmsStateUpdateDelay)](https://github.com/azerothcore/azerothcore-wotlk/blob/master/src/server/apps/authserver/authserver.conf.dist)
- [TrinityCore: códigos de resultado del login (`AuthCodes.h`)](https://github.com/TrinityCore/TrinityCore/blob/3.3.5/src/server/authserver/Authentication/AuthCodes.h)
- [TrinityCore: validación de `CMSG_AUTH_SESSION` (`WorldSocket.cpp`)](https://github.com/TrinityCore/TrinityCore/blob/3.3.5/src/server/game/Server/WorldSocket.cpp)
- [TrinityCore: RBAC (control de acceso por roles)](https://trinitycore.info/how-to/RBAC)
- [TrinityCore: tabla `rbac_permissions`](https://trinitycore.info/database/335/auth/rbac_permissions)
- [WoWDev wiki: flujo de login (SRP6, `SMSG_AUTH_CHALLENGE`, `CMSG_AUTH_SESSION`, `CMSG_CHAR_ENUM`)](https://wowdev.wiki/Login)
- [Glosario de la wiki de desarrollo de WotLK (authserver, worldserver, realmd, mangosd)](https://wotlkdev.github.io/wiki/glossary)
- [OWASP: Password Storage Cheat Sheet (parámetros de Argon2id)](https://cheatsheetseries.owasp.org/cheatsheets/Password_Storage_Cheat_Sheet.html)
- [AEPD: infografía sobre el consentimiento de los menores](https://www.aepd.es/infografias/infografia-consentimiento-menores.pdf)
- [Ministerio de Justicia: proyecto de ley de protección de menores en entornos digitales](https://www.mjusticia.gob.es/es/institucional/gabinete-comunicacion/noticias-ministerio/Proteccion-menores-entorno-digital)
- Documentos del proyecto: [`multijugador.md`](../arquitectura/multijugador.md), [`emuladores-wow.md`](../arquitectura/emuladores-wow.md).
