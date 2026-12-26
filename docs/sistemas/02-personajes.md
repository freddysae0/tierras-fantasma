# Personajes

> **Estado:** implementado (v0.1). · **Versión del juego:** v0.1 · **Depende de:** cuentas y acceso ([`01-cuentas-y-acceso.md`](01-cuentas-y-acceso.md)), esqueleto del servidor (sesiones y opcodes), mundo por semilla y zonas (`17-mundo-zonas-y-viaje.md`), movimiento libre (ver [`cliente.md`](../arquitectura/cliente.md)), cliente ([`cliente.md`](../arquitectura/cliente.md): selección, creación y carga), contenido de razas y clases ([`razas.md`](../lore/razas.md)).

## Qué es
Todo lo que pasa entre entrar al reino y estar jugando, y de vuelta: la **lista de personajes** de la cuenta (hasta 10 por reino), la **creación** (raza, y con ella facción; clase; aspecto con capas LPC; nombre), el **borrado** y su recuperación, el **renombrado**, la **entrada al mundo** en la zona inicial de la raza o donde se quedó, el **cierre de sesión** con temporizador como en WoW, la **reconexión** tras un corte y el **guardado periódico**.

## Cómo lo hace WoW (y sus emuladores)

**El flujo.** Tras `SMSG_AUTH_RESPONSE`, el cliente pide la lista con `CMSG_CHAR_ENUM` y recibe `SMSG_CHAR_ENUM`. Desde ahí puede crear (`CMSG_CHAR_CREATE` → `SMSG_CHAR_CREATE`), borrar (`CMSG_CHAR_DELETE` → `SMSG_CHAR_DELETE`), renombrar si se lo exigen (`CMSG_CHAR_RENAME`) o entrar al mundo (`CMSG_PLAYER_LOGIN`). Para salir: `CMSG_LOGOUT_REQUEST` → `SMSG_LOGOUT_RESPONSE`, `CMSG_LOGOUT_CANCEL` → `SMSG_LOGOUT_CANCEL_ACK` y, al acabar, `SMSG_LOGOUT_COMPLETE`.

**Lista de personajes (TrinityCore).** Antes de construirla, el servidor limpia los baneos caducados. Lee todos los personajes de la cuenta, marca los baneados como "no se puede entrar" (aparecen, pero no juegan) y corta la lista en el máximo por reino.

**Creación (TrinityCore, `HandleCharCreateOpcode`).** Comprueba, por orden: facción, raza o clase desactivadas (`CHAR_CREATE_DISABLED`); raza o clase desconocidas (`CHAR_CREATE_FAILED`); nombre vacío (`CHAR_NAME_NO_NAME`); reglas del nombre (cada fallo con su código); nombre reservado (`CHAR_NAME_RESERVED`); nombre en uso (`CHAR_CREATE_NAME_IN_USE`); límite de la cuenta en todos los reinos (`CHAR_CREATE_ACCOUNT_LIMIT`) y en el reino (`CHAR_CREATE_SERVER_LIMIT`); y, en reinos PvP, que todos los personajes de la cuenta sean de la misma facción (`CHAR_CREATE_PVP_TEAMS_VIOLATION`). Justo antes de guardar vuelve a comprobar el nombre. Si todo va bien, `CHAR_CREATE_SUCCESS`; si falla al guardar, `CHAR_CREATE_ERROR`.

**Configuración (AzerothCore, `worldserver.conf`).**
- `CharactersPerRealm` = 10 (de 1 a 10) y `CharactersPerAccount` = 50 (en todos los reinos).
- `MinPlayerName` = 2 y nombres de hasta 12 caracteres (`name VARCHAR(12)`). `StrictPlayerNames` limita el alfabeto (0 sin límite, 1 latino básico…). `StrictNames.Reserved` usa la lista de nombres reservados.
- `CharDelete.Method`: 0 borra del todo; 1 "desvincula" el personaje de la cuenta y libera el nombre. `CharDelete.MinLevel` (nivel mínimo para desvincular) y `CharDelete.KeepDays` = 30 (días antes de borrarlo de verdad).
- `PlayerSaveInterval` = 900 000 ms (guardado cada 15 minutos).
- `SkipCinematics`: si se enseña la introducción en el primer login.
- `StartPlayerLevel` = 1.
- `SocketTimeOutTime` = 15 minutos inactivo en la selección de personaje; `SocketTimeOutTimeActive` = 1 minuto sin respuesta dentro del mundo.
- `DisconnectToleranceInterval` = 60 s para saltarse la cola tras una desconexión.

**Tablas.**
- `characters` (base `characters`): `guid`, `account`, `name` (12), `race`, `class`, `gender`, `level`, `xp`, `money`, aspecto (`skin`, `face`, `hairStyle`, `hairColor`, `facialStyle`), posición (`position_x/y/z`, `map`, `zone`, `orientation`), `online`, `totaltime`, `leveltime`, `logout_time`, `is_logout_resting`, `rest_bonus`, `at_login`, `order` (orden en la lista), `creation_date`, `deleteInfos_Account`, `deleteInfos_Name` y `deleteDate` (para el borrado con desvinculación).
- `at_login` es una máscara de acciones para el próximo login: 1 forzar cambio de nombre, 2 reiniciar hechizos, 4 reiniciar talentos, 8 personalizar, 32 primer login (se pone al crear y se quita al entrar), 64 cambio de facción, 128 cambio de raza.
- `playercreateinfo` (base `world`): posición inicial por raza y clase (`map`, `zone`, `position_x/y/z`, `orientation`).
- `reserved_name` (base `characters`): nombres que nadie puede usar.

**Borrado (TrinityCore).** Se rechaza en silencio si el personaje está en el mundo, no existe o es de otra cuenta. Se rechaza con código si es líder de hermandad o capitán de equipo de arena. Si pasa, se registra, se puede volcar una copia y se borra. **En Blizzard** el personaje borrado se puede recuperar desde la selección de personaje: por debajo de nivel 10, nunca; de 10 a 29, durante 90 días; de 30 a 49, 120 días; desde 50, sin límite; como mucho una recuperación cada 7 días. El cliente pide escribir una palabra para confirmar.

**Renombrar (TrinityCore).** Solo si el personaje tiene la marca de "cambio de nombre" en `at_login` (la pone un GM o el servicio de pago). El nombre nuevo pasa las mismas reglas. Sin la marca, `CHAR_CREATE_ERROR`.

**Entrar al mundo (TrinityCore, `HandlePlayerLoginOpcode`).** Si ya hay un login en curso o la sesión ya tiene personaje, expulsa la sesión. Si el personaje no es de la cuenta, expulsa. Carga todo el personaje con un conjunto de consultas preparadas **asíncronas**; si falla, expulsa. Después envía la verificación del mundo, los datos de cuenta y el mensaje del día, mete al jugador en el mapa y aplica las marcas de `at_login` (en el primer login, hechizos iniciales e introducción).

**Salir (TrinityCore, `HandleLogoutRequestOpcode`).** Rechaza la salida si el jugador está en combate (salvo que esté descansando), cayendo o en duelo, y lo dice con un código. Es **instantánea** si descansa en una posada o capital y no está en combate, si va en vuelo, o si la cuenta tiene el permiso de salida instantánea. Si no, sienta al personaje, lo inmoviliza y empieza a contar: **20 segundos** fuera de las zonas de descanso. `CMSG_LOGOUT_CANCEL` lo levanta y lo libera.

## Decisiones para Tierras Fantasma

**Copiamos:** el flujo y los opcodes (con nombres propios donde no encajan); 10 personajes por reino; las comprobaciones de creación en ese orden y la doble comprobación del nombre; la tabla de posición inicial por raza; la máscara `at_login`; el renombrado solo con marca; el borrado recuperable; la carga asíncrona del personaje; la salida con 20 segundos, inmóvil, e instantánea en zona de descanso; el guardado periódico y al salir.

**Adaptamos:**
- **Raza → facción, siempre en el servidor.** El cliente nunca envía la facción. Humanos, enanos, elfos y gnomos son del **Sello**; orcos, trolls, goblins y no muertos, del **Velo**.
- **Clase solo entre las permitidas** por la tabla de [`razas.md`](../lore/razas.md), copiada como datos en `world.race_class_allowed`. Un test comprueba que los datos coinciden con esa tabla y que cada facción tiene las 10 clases.
- **Las 10 clases desde la v0.1** (decidido el 2026-12-08). Cada clase sigue teniendo `enabled` en datos para poder apagar una si hace falta; las desactivadas dan `CHAR_CREATE_DISABLED`.
- **Aspecto con capas LPC.** En vez de `skin/face/hairStyle…` de WoW, guardamos un índice por capa (cuerpo, tono de piel, cabeza, peinado, color de pelo, barba). Las opciones válidas de cada raza están en datos (`world.race_appearance_option`) y apuntan a las piezas LPC permitidas (CC0, CC-BY, OGA-BY) o a las que genera Claude.
- **Nombres en español.** 2 a 12 letras, como WoW y como dice `multijugador.md`. Se admiten letras con tilde, diéresis, `ñ` y `ç`; sin números, espacios ni símbolos. Para la unicidad se compara una **clave sin tildes y en minúsculas**: si existe "Peña", nadie puede crear "Pena" ni "PEÑA". Así se evita suplantar a otro con una tilde.
- **Las dos facciones en la misma cuenta, permitido.** No hay PvP en tiempo real: las batallas son un job cada 6 horas. Ver preguntas abiertas.
- **Borrado recuperable a lo Blizzard, simplificado:** 30 días para recuperar (configurable), el nombre queda reservado para esa cuenta mientras tanto (así no hace falta renombrar al recuperar), una recuperación cada 7 días, y los personajes de nivel 1 a 4 se borran del todo al momento.
- **Posición libre:** mapa (continente), coordenadas `x`, `y` continuas en unidades de mundo (la casilla de 32 × 32 es la unidad del terreno) y dirección de mirada (4 direcciones, como las animaciones LPC). No hay `z`. El movimiento es libre en 8 direcciones (decidido el 2026-12-08).
- **Zonas de descanso** (capitales y posadas) definidas en datos. En ellas la salida es instantánea.
- **Desconexión sin salir:** el personaje se queda **20 segundos** en el mundo fuera de las zonas de descanso, igual que el temporizador de salida. Así cortar la conexión no sirve para escapar de un peligro. Si el jugador vuelve en ese tiempo, recupera el mismo personaje sin recargar.
- **Guardado cada 5 minutos** (WoW usa 15) repartido en el tiempo para que no se guarden todos a la vez, además de al salir y en los momentos importantes. Lo que no puede quedar a medias (comercio, botín, fabricación) va en transacciones de su propio sistema.
- **Las batallas no dependen de estar conectado.** La elección de atacar o defender una Brecha se guarda y cuenta aunque el jugador salga.

**Dejamos fuera (por ahora):**
- Cambio de raza, de facción y de aspecto de pago (no hay dinero real). La máscara `at_login` reserva los bits por si se ofrecen gratis algún día.
- Cola de entrada, reinos de rol con reglas de nombres más estrictas y límite por cuenta en todos los reinos (hay un solo reino; queda como configuración).
- Clase "única" con requisitos (como el Caballero de la Muerte): no existe en Tierras Fantasma.

## Requisitos

**Lista de personajes**
R1. `CMSG_CHAR_ENUM` en estado `authenticated` devuelve `SMSG_CHAR_ENUM` con los personajes de la cuenta en ese reino: guid, nombre, raza, clase, nivel, zona, aspecto, marcas `at_login`, si está baneado y, para los borrados recuperables, la fecha límite.
R2. La lista llega ordenada por el orden que eligió el jugador y, si no hay, por fecha de creación. Incluye el guid del último personaje usado para preseleccionarlo.
R3. Una cuenta puede tener como mucho 10 personajes activos por reino (`CharactersPerRealm`, configurable de 1 a 10). Los borrados recuperables no ocupan hueco.
R4. Si la sesión pasa 15 minutos en la selección sin enviar nada, el servidor la cierra con motivo `IDLE`.

**Creación**
R5. `CMSG_CHAR_CREATE` lleva nombre, raza, clase y aspecto. Nunca lleva facción, nivel, posición, objetos ni nada más: el servidor lo calcula.
R6. El servidor comprueba, en este orden: raza válida y activa; clase válida y activa; combinación raza-clase permitida en `world.race_class_allowed`; aspecto válido para la raza; reglas del nombre (R8-R12); límite de personajes (R3); y por último la unicidad del nombre en la base de datos. Responde el primer fallo que encuentre.
R7. La facción se deduce de la raza (`world.race_template.faction`) y se guarda en el personaje.
R8. El nombre tiene de 2 a 12 letras. Letras permitidas: `a-z`, `ñ`, `ç`, vocales con tilde aguda o grave y `ü`/`ï`, en mayúscula o minúscula. Nada de números, espacios, guiones, apóstrofos ni símbolos.
R9. El nombre se normaliza a Unicode NFC y se guarda con la primera letra en mayúscula y el resto en minúscula ("pEÑA" → "Peña").
R10. No puede haber tres letras iguales seguidas ("Aaaron" no; "Aaron" sí).
R11. La clave de comparación del nombre es el nombre en minúsculas sin tildes ni diéresis, con `ñ` → `n` y `ç` → `c`. Es única en el reino.
R12. La clave no puede coincidir con un nombre reservado (`world.reserved_name`: personajes del lore, capitales, criaturas con nombre, "Gm", "Admin", "Moderador"…) ni contener una palabra del filtro (`world.name_filter_word`), que se compara también sobre la clave. El fallo dice "nombre reservado" o "nombre no permitido", sin repetir la palabra encontrada.
R13. La unicidad la decide un índice único sobre la clave en la base de datos: si dos jugadores crean el mismo nombre a la vez, uno gana y el otro recibe `CHAR_CREATE_NAME_IN_USE`.
R14. El personaje nuevo empieza en nivel 1 (`StartPlayerLevel`, configurable), en la posición inicial de su raza (`world.player_create_info`) y con la marca `at_login` de primer login.
R15. Una cuenta puede crear como mucho 10 personajes por hora (configurable). Al superarlo, `CHAR_CREATE_RATE_LIMITED`.
R16. Crear un personaje actualiza `auth.realm_characters` de la cuenta en ese reino.
R17. `CMSG_CHAR_NAME_CHECK` permite comprobar un nombre antes de crear (mismas reglas que R8-R13, sin reservarlo), como mucho una vez por segundo y 60 veces por hora.

**Borrado y recuperación**
R18. `CMSG_CHAR_DELETE` lleva el guid y la palabra de confirmación `BORRAR`. El servidor comprueba que el personaje es de la cuenta, está activo y no está en el mundo.
R19. Un personaje de nivel 5 o más pasa a estado `deleted` durante 30 días (configurable). Deja de aparecer como jugable, libera su hueco, no puede recibir correo ni comerciar, y su nombre queda reservado para la cuenta.
R20. Un personaje de nivel 1 a 4 se borra del todo al momento, con todo lo suyo.
R21. Pasados los 30 días, un job diario borra del todo los personajes `deleted` y todo lo que dependa de ellos, en una transacción por personaje, y libera el nombre.
R22. `CMSG_CHAR_RESTORE` recupera un personaje `deleted` si es de la cuenta, está dentro del plazo, hay hueco libre (R3) y la cuenta no ha recuperado otro en los últimos 7 días.
R23. Borrar se rechaza si el personaje es líder de una orden (hermandad) o mientras se resuelve una batalla (desde la campana hasta que termina la transacción del resultado). Su elección de Brecha pendiente se anula al borrar.
R24. Borrar y recuperar actualizan `auth.realm_characters`.

**Renombrado**
R25. `CMSG_CHAR_RENAME` solo se acepta si el personaje tiene la marca `at_login` de cambio de nombre. Sin ella, `CHAR_RENAME_NOT_ALLOWED`.
R26. Un moderador o superior pone la marca con su permiso (`character.rename_flag`, ver [`01-cuentas-y-acceso.md`](01-cuentas-y-acceso.md)) cuando un nombre incumple las normas. Si el personaje está conectado, sale a la selección y ya no puede entrar al mundo hasta elegir un nombre nuevo.
R27. El nombre nuevo pasa las mismas reglas que al crear (R8-R13). Al aceptarlo se quita la marca, el nombre antiguo queda reservado 90 días (configurable) para que nadie suplante al personaje, y el cambio queda en `character_name_history`.

**Entrada al mundo**
R28. `CMSG_PLAYER_LOGIN` lleva solo el guid. El servidor comprueba: sesión en `authenticated` sin otro login en curso; personaje de la cuenta y del reino; estado `active`; sin baneo de personaje; sin marca de cambio de nombre pendiente.
R29. Si el guid no es de la cuenta, el servidor cierra la sesión con `PROTOCOL_ERROR` y emite un evento de abuso.
R30. La carga del personaje (fila principal y los datos que registren otros sistemas: inventario, equipo, profesiones, elección de Brecha…) va en el hilo de base de datos, nunca en el tick. Si tarda más de 10 segundos o falla, responde `SMSG_CHARACTER_LOGIN_FAILED` y la sesión sigue en la selección.
R31. El personaje aparece en su posición guardada. Si es su primer login, en la posición inicial de su raza (R14).
R32. Si la posición guardada cae en una casilla que ya no es transitable (cambió el generador o la semilla, o hay algo construido encima), el servidor lo coloca en la posición transitable más cercana dentro de 16 casillas de distancia y, si no hay, en su casa: el inicio de su raza hasta el nivel 10, la plaza de su capital después.
R32b. Si el mundo se rehace entero, la posición guardada no significa nada. Una migración pone la marca `at_login` 256 (mundo nuevo) a todos los personajes, borra lo que dependía del mapa (insignia de hogar, postas, lugares y regiones conocidas) y deja vivo a quien estaba muerto. Al entrar, cada uno aparece en su casa (R32) y la marca se quita. Nivel, objetos, dinero, misiones y amistades no se tocan.
R33. Con el personaje cargado, el servidor envía `SMSG_LOGIN_VERIFY_WORLD` (mapa, posición `x`, `y`, dirección), el estado inicial del personaje y los trozos de mundo de alrededor; lo mete en el mapa y los jugadores cercanos lo ven aparecer (bloque de creación del sistema de visibilidad).
R34. En el primer login se envía `SMSG_FIRST_LOGIN_INTRO` con la introducción al lore de la raza y se quita la marca. Si la cuenta ya tiene otro personaje de esa raza, la introducción se puede saltar (como `SkipCinematics` = 1).
R35. Se guardan `last_login_at` y `online = 1`, y la cuenta recuerda el último personaje usado.

**Cierre de sesión**
R36. `CMSG_LOGOUT_REQUEST` en `in_world` se rechaza con `SMSG_LOGOUT_RESPONSE` y un motivo si el personaje está en combate (`LOGOUT_IN_COMBAT`) o en medio de una acción que no se puede interrumpir, como un comercio abierto (`LOGOUT_BUSY`).
R37. La salida es **instantánea** si el personaje está en una zona de descanso y fuera de combate, o si la cuenta tiene el permiso `logout.instant` (GM y superiores).
R38. Si no, el servidor responde `LOGOUT_OK` con 20 segundos (configurable), sienta e inmoviliza al personaje, y rechaza sus intenciones de movimiento y acción mientras cuenta.
R39. `CMSG_LOGOUT_CANCEL` para la cuenta atrás, levanta al personaje y responde `SMSG_LOGOUT_CANCEL_ACK`. Entrar en combate durante la cuenta atrás también la cancela, y el servidor lo avisa con `SMSG_LOGOUT_CANCEL_ACK` y motivo `COMBAT`.
R40. Al acabar la cuenta atrás (o en la salida instantánea): se guarda el personaje, se marca `is_logout_resting` si estaba en zona de descanso, sale del mapa (bloque de destrucción para los cercanos) y se envía `SMSG_LOGOUT_COMPLETE`. La sesión vuelve a `authenticated` (selección de personaje) sin cerrar la conexión.
R41. "Salir del juego" es lo mismo que R40 seguido del cierre de la conexión por el cliente.

**Desconexión y reconexión**
R42. Si la conexión se corta con el personaje en el mundo, este se queda 20 segundos (configurable) quieto y en el mundo, o 0 segundos si estaba en zona de descanso y fuera de combate. Mientras siga en combate, el plazo no termina, con un máximo de 60 segundos.
R43. Si en ese plazo llega `CMSG_AUTH_RECONNECT` válido de la misma cuenta (ver [`01-cuentas-y-acceso.md`](01-cuentas-y-acceso.md), R28), la sesión nueva recupera el mismo personaje sin recargarlo de la base de datos y recibe de nuevo `SMSG_LOGIN_VERIFY_WORLD` y el estado de alrededor. El programa que vuelve no sabe nada: `PlayerEnteredWorld` lleva `same_body` y cada sistema olvida lo que ya había enviado (trozos del mapa, respuestas de inventario, oferta de mazmorra), sin contar ese tiempo como descanso ni avisar otra vez a amigos y hermandad.
R44. Pasado el plazo, el personaje se guarda y sale del mundo como en R40. Si la reconexión llega después, entra a la selección de personaje con el último personaje preseleccionado.
R45. Si en el mundo no llega nada del cliente (ni un `CMSG_PING`) en 60 segundos, el servidor da la conexión por cortada y aplica R42.
R46. Un personaje inactivo 30 minutos en el mundo (sin intenciones de movimiento ni acciones) sale solo con el mismo flujo que R38-R40 (configurable).

**Guardado**
R47. Cada personaje en el mundo se guarda cada 5 minutos (configurable). El primer guardado de cada uno se desplaza un tiempo aleatorio dentro de ese intervalo para repartir la carga.
R48. También se guarda al salir (R40), al subir de nivel, al cambiar de mapa (continente) y al apagar el servidor, antes de cerrar las conexiones.
R49. El guardado copia el estado en el tick y lo escribe en el hilo de base de datos, en una sola transacción por personaje. El tick nunca espera a la escritura.
R50. Si un guardado falla, se reintenta 3 veces con espera creciente; si sigue fallando, el personaje no puede salir del mundo hasta guardarse (no se descarta su progreso), se emite un evento de error y se activa la alerta.
R51. Cada guardado aumenta `save_revision`. Un guardado con una revisión menor que la guardada se descarta (protege contra escrituras desordenadas tras una reconexión).

## Datos

**Base `characters`** (estado del jugador).

**`characters`**
| Campo | Tipo | Nota |
|---|---|---|
| `guid` | entero, PK | Identificador del personaje en el reino |
| `account_id` | entero | → `auth.account.id` |
| `name` | texto(12) | Como se enseña ("Peña") |
| `name_key` | texto(12), único | Clave de comparación (R11) |
| `race_id` | entero | → `world.race_template` |
| `class_id` | entero | → `world.class_template` |
| `faction` | entero | 1 Sello, 2 Velo. Deducida de la raza |
| `body_type` | entero | Tipo de cuerpo LPC |
| `skin_tone` | entero | Índice de paleta de la raza |
| `head` | entero | Cabeza o cara |
| `hair_style` | entero | |
| `hair_color` | entero | Índice de paleta |
| `beard` | entero | 0 = sin barba |
| `level` | entero | 1 al crear |
| `xp` | entero | |
| `map_id` | entero | Continente |
| `position_x`, `position_y` | real | Posición libre en casillas (con decimales) |
| `facing` | entero | 0 abajo, 1 izquierda, 2 derecha, 3 arriba |
| `zone_id` | entero | Para la lista de personajes |
| `online` | booleano | |
| `at_login` | entero | Máscara: 1 cambio de nombre, 2 reservado, 32 primer login… (mismos valores que WoW donde aplique) |
| `state` | entero | 1 `active`, 2 `deleted` |
| `deleted_at` | fecha, nulo | |
| `purge_at` | fecha, nulo | Fin del plazo de recuperación |
| `list_order` | entero, nulo | Orden en la selección |
| `created_at` | fecha | |
| `last_login_at`, `logout_at` | fecha, nulo | |
| `played_total_s`, `played_level_s` | entero | Tiempo jugado |
| `is_logout_resting` | booleano | Salió en zona de descanso (para un futuro descanso) |
| `save_revision` | entero | R51 |

**`character_name_history`**: `id`, `guid`, `old_name`, `new_name`, `changed_at`, `changed_by` (0 = el jugador), `reason`.

**`character_name_reservation`**: `name_key` (PK), `account_id`, `reason` (`deleted`, `renamed`), `expires_at`. Sirve para R19 y R27.

**`character_ban`**: `id`, `guid`, `created_at`, `expires_at` (nulo = permanente), `issued_by`, `player_reason`, `active`.

**`account_character_meta`**: `account_id` (PK), `last_character_guid`, `last_restore_at`, `creations_window_start`, `creations_in_window`.

Los demás sistemas (inventario, profesiones, Brechas…) cuelgan sus tablas del `guid` y registran su parte de la carga y del guardado; el borrado definitivo (R21) borra en cascada.

**Base `world`** (contenido, solo lectura). Los nombres que ve el jugador van en la tabla de textos, nunca en el código.

| Tabla | Campos | Para qué |
|---|---|---|
| `race_template` | `race_id`, `code` (`human`, `dwarf`, `elf`, `gnome`, `orc`, `troll`, `goblin`, `undead`), `faction`, `name_text_id`, `lore_text_id`, `start_zone_id`, `enabled` | Razas y su facción |
| `class_template` | `class_id`, `code` (`warrior`, `paladin`, `hunter`, `rogue`, `priest`, `shaman`, `mage`, `warlock`, `druid`, `monk`), `name_text_id`, `enabled` | Clases y cuáles están activas en esta versión |
| `race_class_allowed` | `race_id`, `class_id`, `reason_text_id` | La tabla de `razas.md`, con el porqué para el tooltip del cliente |
| `race_appearance_option` | `race_id`, `body_type`, `slot` (`body`, `skin_tone`, `head`, `hair_style`, `hair_color`, `beard`), `option_id`, `asset_ref`, `enabled` | Opciones de aspecto válidas por raza y cuerpo |
| `player_create_info` | `race_id`, `class_id` (0 = cualquiera), `map_id`, `zone_id`, `x`, `y` (reales, en casillas), `facing` | Posición inicial (como `playercreateinfo`) |
| `rest_area` | `id`, `map_id`, `zone_id`, `kind` (`capital`, `inn`), `x1`, `y1`, `x2`, `y2` | Zonas de salida instantánea |
| `reserved_name` | `name_key`, `reason` | Nombres reservados |
| `name_filter_word` | `id`, `pattern_key`, `match` (`exact`, `contains`) | Filtro de nombres (lo mantienen los moderadores) |

Zonas iniciales de partida (de [`razas.md`](../lore/razas.md)): humanos, campos del Desembarco (San Borondón); enanos, galerías de Hondaveta y valle de los Fundidores (Frislanda); elfos, bosques de la Primera Niebla (Hy-Brasil); gnomos, talleres de Alambique (Mayda); orcos, valle de las Cadenas Rotas (Thule); trolls, pinares de Buss; goblins, muelles de la Primera Ciudad (Antilia); no muertos, cementerios de Último Puerto (Isla de los Demonios). Las casillas exactas las pone el sistema de mundo y zonas.

**Base `auth`**: `realm_characters` (ver [`01-cuentas-y-acceso.md`](01-cuentas-y-acceso.md)).

## Mensajes cliente-servidor

Estados del worldserver: `authenticated` (selección de personaje) e `in_world`. Dentro de `in_world`, el personaje puede estar en la subfase `logging_out`, en la que solo se aceptan `CMSG_LOGOUT_CANCEL`, `CMSG_PING` y el chat.

| Opcode | Dirección | Estado de sesión | Contenido | Validación del servidor |
|---|---|---|---|---|
| `CMSG_CHAR_ENUM` | cliente → servidor | `authenticated` | — | Como mucho 1 cada 2 s |
| `SMSG_CHAR_ENUM` | servidor → cliente | — | lista (R1), guid del último usado | — |
| `CMSG_CHAR_NAME_CHECK` | cliente → servidor | `authenticated` | nombre | Límites de R17; reglas R8-R13 |
| `SMSG_CHAR_NAME_CHECK` | servidor → cliente | — | resultado (mismos códigos de nombre que la creación) | — |
| `CMSG_CHAR_CREATE` | cliente → servidor | `authenticated` | nombre, `race_id`, `class_id`, `body_type`, `skin_tone`, `head`, `hair_style`, `hair_color`, `beard` | Orden de R6; límite de R15; campos extra o fuera de rango invalidan el paquete |
| `SMSG_CHAR_CREATE` | servidor → cliente | — | resultado: `CHAR_CREATE_SUCCESS`, `CHAR_CREATE_DISABLED`, `CHAR_CREATE_INVALID_RACE_CLASS`, `CHAR_CREATE_INVALID_APPEARANCE`, `CHAR_NAME_INVALID_LENGTH`, `CHAR_NAME_INVALID_CHARACTERS`, `CHAR_NAME_THREE_CONSECUTIVE`, `CHAR_NAME_RESERVED`, `CHAR_NAME_PROFANE`, `CHAR_CREATE_NAME_IN_USE`, `CHAR_CREATE_SERVER_LIMIT`, `CHAR_CREATE_RATE_LIMITED`, `CHAR_CREATE_ERROR`; guid nuevo | — |
| `CMSG_CHAR_DELETE` | cliente → servidor | `authenticated` | guid, confirmación (`BORRAR`) | Dueño, `active`, no en el mundo, confirmación exacta, no líder de orden, sin batalla resolviéndose (R18, R23) |
| `SMSG_CHAR_DELETE` | servidor → cliente | — | resultado: `CHAR_DELETE_SUCCESS`, `CHAR_DELETE_FAILED`, `CHAR_DELETE_FAILED_GUILD_LEADER`, `CHAR_DELETE_FAILED_BATTLE`; fecha límite de recuperación | — |
| `CMSG_CHAR_RESTORE` | cliente → servidor | `authenticated` | guid | Dueño, `deleted`, en plazo, hueco libre, 7 días desde la última (R22) |
| `SMSG_CHAR_RESTORE` | servidor → cliente | — | resultado: `CHAR_RESTORE_SUCCESS`, `CHAR_RESTORE_EXPIRED`, `CHAR_RESTORE_NO_SLOT`, `CHAR_RESTORE_COOLDOWN` | — |
| `CMSG_CHAR_RENAME` | cliente → servidor | `authenticated` | guid, nombre nuevo | Dueño, marca de cambio de nombre, reglas R8-R13 (R25-R27) |
| `SMSG_CHAR_RENAME` | servidor → cliente | — | resultado (códigos de nombre o `CHAR_RENAME_NOT_ALLOWED`), nombre final | — |
| `CMSG_PLAYER_LOGIN` | cliente → servidor | `authenticated` | guid | R28-R29; la sesión antigua de la cuenta ya terminó de guardar (01, R30) |
| `SMSG_CHARACTER_LOGIN_FAILED` | servidor → cliente | — | motivo: `LOGIN_NO_CHARACTER`, `LOGIN_CHARACTER_BANNED`, `LOGIN_RENAME_REQUIRED`, `LOGIN_TIMEOUT`, `LOGIN_ERROR` | — |
| `SMSG_LOGIN_VERIFY_WORLD` | servidor → cliente | — | `map_id` (u16), `x`, `y` (f32, en casillas), `facing` (u8) | — |
| `SMSG_FIRST_LOGIN_INTRO` | servidor → cliente | — | `race_id`, id del texto de introducción | — |
| `CMSG_LOGOUT_REQUEST` | cliente → servidor | `in_world` | — | R36-R37; ignora repetidos si ya está en `logging_out` |
| `SMSG_LOGOUT_RESPONSE` | servidor → cliente | — | resultado: `LOGOUT_OK`, `LOGOUT_IN_COMBAT`, `LOGOUT_BUSY`; `instant`; segundos de espera | — |
| `CMSG_LOGOUT_CANCEL` | cliente → servidor | `in_world` (`logging_out`) | — | Hay una salida en curso |
| `SMSG_LOGOUT_CANCEL_ACK` | servidor → cliente | — | motivo: `REQUESTED`, `COMBAT` | — |
| `SMSG_LOGOUT_COMPLETE` | servidor → cliente | — | — | — |

## Reglas de autoridad y anti-trampas
- **El cliente nunca manda** facción, nivel, posición inicial, objetos iniciales ni estado de borrado. Al entrar al mundo solo manda el guid; la posición es la guardada.
- **Combinaciones prohibidas:** raza-clase fuera de `race_class_allowed`, clase desactivada u opción de aspecto de otra raza se rechazan aunque el cliente las pinte. Un valor de aspecto fuera de rango invalida el paquete.
- **Personajes ajenos:** cualquier guid que no sea de la cuenta en crear, borrar, recuperar, renombrar o entrar cierra la sesión (`PROTOCOL_ERROR`) y deja un evento de abuso, como hace TrinityCore.
- **Suplantación por nombre:** clave sin tildes (R11), nombres reservados y reserva del nombre antiguo tras un cambio (R27).
- **Carrera por un nombre:** el índice único de la base de datos es el árbitro final (R13).
- **Escapar del peligro saliendo o cortando la conexión:** salida rechazada en combate (R36), 20 segundos inmóvil (R38) y personaje que se queda en el mundo tras un corte, más tiempo si sigue en combate (R42).
- **Duplicar objetos con dos sesiones o con el guardado:** una sola sesión por cuenta y la nueva espera al guardado de la vieja (01, R29-R30); guardados en transacción con revisión (R49, R51); nada se descarta si el guardado falla (R50). Comercio, botín y fabricación tienen sus propias transacciones.
- **Granja de personajes y de nombres:** límite de creaciones por hora (R15), límite de comprobaciones de nombre (R17), un hueco solo se libera al borrar y una recuperación cada 7 días (R22). El nombre de un borrado queda para su cuenta, no se puede "liberar y robar".
- **Inundación en la selección:** límites por opcode de la tabla y tope de paquetes por actualización del esqueleto.

## Observabilidad

Formato del esqueleto. Solo identificadores internos (`account_id`, `guid`); **nunca el nombre del personaje** en métricas, y en logs solo en los eventos de moderación de nivel `audit` (cambios de nombre), porque un nombre de personaje puede ser un dato personal (por ejemplo, el nombre real de alguien).

**Eventos anchos:**
| Evento | Campos clave |
|---|---|
| `character.create` | `result`, `account_id`, `guid`, `race`, `class`, `faction`, `duration_ms` |
| `character.name_rejected` | `reason` (`length`, `characters`, `three_consecutive`, `reserved`, `profane`, `in_use`), `source` (`create`, `check`, `rename`) |
| `character.delete` | `result`, `account_id`, `guid`, `character_level`, `mode` (`soft`, `hard`) |
| `character.restore` | `result`, `account_id`, `guid`, `days_since_delete` |
| `character.purge` | `guid`, `rows_deleted`, `duration_ms` (job diario) |
| `character.rename` | `result`, `guid`, `forced_by` |
| `character.login` | `result`, `account_id`, `guid`, `load_ms`, `first_login`, `position_fixed` |
| `character.logout` | `guid`, `kind` (`instant`, `timed`, `disconnect`, `idle`, `kicked`), `session_s`, `in_rest_area` |
| `character.logout_cancelled` | `guid`, `reason` |
| `character.reconnect` | `result`, `guid`, `gap_ms` |
| `character.save` | `guid`, `trigger` (`periodic`, `logout`, `level_up`, `map_change`, `shutdown`), `duration_ms`, `attempt`, `result` |
| `security.foreign_guid` | `account_id`, `opcode` |

**Métricas:**
- `characters_online{faction}` y `characters_created_total{race,class}` (equilibrio entre facciones y clases, que pide `idea.md`).
- `character_login_load_ms` (histograma), `character_login_total{result}`.
- `character_save_ms` (histograma), `character_save_failures_total`, `character_save_queue_depth`.
- `character_logout_total{kind}`, `character_reconnect_total{result}`.
- `character_name_rejected_total{reason}`, `character_deleted_total{mode}`, `character_restored_total`.

**Alertas sugeridas:** cualquier fallo de guardado repetido (R50), carga del personaje por encima de 2 s en el percentil 95, `security.foreign_guid` mayor que cero.

## Casos de prueba

**Normales**
- Crear un humano guerrero con nombre válido: queda en el Sello, nivel 1, en los campos del Desembarco, con marca de primer login.
- La lista devuelve los personajes en su orden con el último usado preseleccionado.
- Entrar al mundo: llega `SMSG_LOGIN_VERIFY_WORLD`, la introducción la primera vez y no la segunda.
- Salir en una posada: instantáneo. Salir en campo abierto: 20 segundos y vuelta a la selección sin cerrar la conexión.
- Cancelar la salida: el personaje se puede mover otra vez.
- Borrar un personaje de nivel 10 y recuperarlo al día siguiente.
- Renombrar con marca: el nombre antiguo queda reservado y el cambio en el historial.
- Guardado periódico: tras 5 minutos de juego, la posición en la base de datos coincide con la del servidor.

**Límites**
- Nombres de 1 y 13 letras rechazados; de 2 y 12, aceptados.
- "Aaron" aceptado; "Aaaron" rechazado.
- "pEÑA" se guarda como "Peña"; con "Peña" ya creado, "Pena", "PENA" y "Péña" dan `CHAR_CREATE_NAME_IN_USE`.
- Nombres con número, espacio, guion o emoji: `CHAR_NAME_INVALID_CHARACTERS`.
- Décimo personaje aceptado; undécimo, `CHAR_CREATE_SERVER_LIMIT`. Con uno borrado recuperable, se puede crear otro, y entonces recuperar el borrado da `CHAR_RESTORE_NO_SLOT`.
- Personaje de nivel 4 borrado: desaparece del todo y su nombre queda libre.
- Recuperación el día 30: válida; el día 31: `CHAR_RESTORE_EXPIRED`. Segunda recuperación a los 6 días: `CHAR_RESTORE_COOLDOWN`.
- Posición guardada sobre una casilla que ya no es transitable: aparece en la posición transitable más cercana; sin ninguna a 16 casillas de distancia, en el punto seguro de la zona.
- Corte de conexión y reconexión a los 19 s: mismo personaje, sin recarga. A los 21 s: selección de personaje.
- Apagado del servidor: todos los personajes guardados antes de cerrar.

**Abusos**
- Cada combinación raza-clase prohibida de `razas.md` (por ejemplo, enano mago, orco paladín, no muerto cazador): `CHAR_CREATE_INVALID_RACE_CLASS`.
- Test de datos: `race_class_allowed` coincide exactamente con la tabla de `razas.md` y cada facción tiene las 10 clases.
- Paquete de creación con facción o nivel añadidos: paquete inválido.
- Opción de aspecto de otra raza o fuera de rango: `CHAR_CREATE_INVALID_APPEARANCE` o paquete inválido.
- Nombre reservado ("Admin", el nombre de una capital) o con palabra del filtro: rechazado sin repetir la palabra.
- Dos creaciones simultáneas con el mismo nombre: una gana, la otra `CHAR_CREATE_NAME_IN_USE`.
- `CMSG_PLAYER_LOGIN`, `CMSG_CHAR_DELETE` o `CMSG_CHAR_RENAME` con el guid de otra cuenta: sesión cerrada y `security.foreign_guid`.
- `CMSG_PLAYER_LOGIN` dos veces seguidas: el segundo se descarta.
- Salir en combate: `LOGOUT_IN_COMBAT`. Recibir un ataque durante la cuenta atrás: salida cancelada.
- Intención de movimiento durante la cuenta atrás: rechazada.
- Cortar la conexión en combate: el personaje sigue en el mundo mientras dure el combate, hasta 60 s.
- Entrar desde otro sitio durante la cuenta atrás: la sesión antigua guarda y sale antes de que la nueva cargue el personaje.
- Borrar durante la resolución de una batalla: `CHAR_DELETE_FAILED_BATTLE`.
- Guardado que llega con una revisión antigua: descartado.
- Base de datos caída durante un guardado: reintentos, el personaje no sale del mundo sin guardar y salta la alerta.
- 11 creaciones en una hora: la undécima, `CHAR_CREATE_RATE_LIMITED`.

## Implementación (v0.1)

Código en `server/src/game/systems/s02_characters/` y documento ODD en [`odd/tasks/sistema-02-personajes.md`](../../odd/tasks/sistema-02-personajes.md). Decisiones tomadas al implementar:
- **Datos:** razas, clases y `race_class_allowed` se leen de `shared/data/characters.json` (el mismo archivo que el cliente; `World.SharedDataDir`). Posiciones iniciales en `server/data/s02_characters/start_positions.json` (provisionales hasta 17 y 22) y nombres reservados y filtro en `server/data/s02_characters/names.json`. Configuración en `worldserver.d/s02_characters.conf.dist` (`Characters.*`).
- **Tabla:** la `characters` del núcleo se amplía con `02_001_characters.sql` (`name_key` con índice único, aspecto, `faction`, `zone_id`, `at_login`, `state`, `purge_at`, `online`, `save_revision`…) y se añade `account_character_meta` (último personaje y ventana de creaciones). La posición es `position_x`, `position_y` reales.
- **Aspecto:** componente público `Appearance` en `core/contracts/s02_characters.hpp`, que el 21 lee para `SMSG_OBJECT_CREATE`. `Player::gender` = `body_type`. El contrato `ICharacters` dice si un personaje está en la cuenta atrás de salida (`is_logging_out`) para rechazar movimiento (R38).
- **Nombres:** tres letras iguales seguidas se miran en minúsculas con tildes, como el simulador del cliente.
- **Paquete de creación** truncado o con campos de más: la sesión se cierra con `PROTOCOL_ERROR`. Un índice de aspecto fuera de rango responde `CHAR_CREATE_INVALID_APPEARANCE`.
- **Un personaje por cuenta:** si la cuenta ya está en el mundo desde otra conexión, esa se cierra con `DUPLICATE_LOGIN`, su personaje se guarda y la carga nueva empieza al terminar el guardado.
- **Corte de la conexión (R42):** en combate, el personaje se queda 20 s en el mundo (`Characters.CutStaySeconds`) y se le puede matar; fuera de combate sale al momento. Si en ese plazo la cuenta entra con él (`CMSG_PLAYER_LOGIN`), recupera el mismo cuerpo sin recargarlo; con otro personaje recibe `LOGIN_ERROR` hasta que salga. Quedan fuera los 20 s sin combate y la prórroga hasta 60 s.
- **Los guids** del protocolo son `ObjectGuid` completos (tipo en los 8 bits altos).
- **Fuera de la v0.1:** recuperar y renombrar (sin opcode todavía), la reconexión con `CMSG_AUTH_RECONNECT` (R43), salida e inactividad (R4, R46), baneo de personaje, reintentos del guardado (R50), `auth.realm_characters` (R16, R24), salida instantánea por permiso (R37), `LOGOUT_BUSY` y los rechazos de borrado por orden o batalla (faltan contratos de 11, 15 y 18).

## Preguntas abiertas
1. **Las dos facciones en la misma cuenta:** propongo permitirlo (no hay PvP en tiempo real). Pero un jugador con personajes en los dos bandos puede pasar información de un lado a otro antes de la campana. ¿Lo permitimos, o una cuenta = una facción por reino, como en los reinos PvP de WoW?
2. ~~Clases de la v0.1~~: decidido, las 10.
3. **Tipo de cuerpo y género gramatical:** los textos en español cambian según el género ("Bienvenido" o "Bienvenida"). ¿El tipo de cuerpo LPC decide también el género de los textos, o se eligen por separado?
4. **Renombrar por voluntad propia:** sin dinero real, ¿se permite cambiar el nombre gratis cada X días, a cambio de moneda del juego, o solo cuando lo exige un moderador?
5. **Plazos del borrado:** ¿30 días de recuperación, nivel 5 como mínimo para que sea recuperable y una recuperación cada 7 días te parecen bien?
6. **Letras del nombre:** ¿solo alfabeto español (con `ç` para el catalán), o también otras letras latinas (`ã`, `õ` para jugadores de Brasil y Portugal)?
7. **Desconexión en combate:** propongo que el personaje se quede en el mundo hasta 60 segundos si sigue en combate. ¿Te parece justo para quien tiene mala conexión?
8. **Salida por inactividad:** ¿30 minutos sin hacer nada y fuera, o se deja al personaje conectado (para no perder la participación en la campana, que no depende de estar conectado)?

## Fuentes
- [AzerothCore: tabla `characters` (incluye la máscara `at_login` y los campos de borrado)](https://www.azerothcore.org/wiki/characters)
- [AzerothCore: tabla `playercreateinfo`](https://www.azerothcore.org/wiki/playercreateinfo)
- [AzerothCore: tabla `reserved_name`](https://www.azerothcore.org/wiki/reserved_name)
- [AzerothCore: `worldserver.conf.dist` (CharactersPerRealm, MinPlayerName, StrictPlayerNames, CharDelete, PlayerSaveInterval, SkipCinematics, SocketTimeOutTime)](https://github.com/azerothcore/azerothcore-wotlk/blob/master/src/server/apps/worldserver/worldserver.conf.dist)
- [TrinityCore: `CharacterHandler.cpp` (lista, creación, borrado, renombrado y entrada al mundo)](https://github.com/TrinityCore/TrinityCore/blob/3.3.5/src/server/game/Handlers/CharacterHandler.cpp)
- [TrinityCore: `MiscHandler.cpp` (petición y cancelación de la salida)](https://github.com/TrinityCore/TrinityCore/blob/3.3.5/src/server/game/Handlers/MiscHandler.cpp)
- [WoWDev wiki: flujo de login hasta `CMSG_CHAR_ENUM`](https://wowdev.wiki/Login)
- [Warcraft Wiki: Logout (20 segundos, instantáneo en posadas y capitales, no en combate)](https://warcraft.wiki.gg/wiki/Logout)
- [Blizzard: normas de nombres de personaje (2 a 12 caracteres, tildes sí, números y símbolos no)](https://support.blizzard.com/en/article/34530)
- [Blizzard: recuperar un personaje borrado (plazos por nivel, una vez cada 7 días)](https://us.battle.net/support/en/article/15312)
- Documentos del proyecto: [`razas.md`](../lore/razas.md), [`idea.md`](../diseno/idea.md), [`multijugador.md`](../arquitectura/multijugador.md), [`cliente.md`](../arquitectura/cliente.md), [`emuladores-wow.md`](../arquitectura/emuladores-wow.md), [`guia-de-arte.md`](../arte/guia-de-arte.md).
