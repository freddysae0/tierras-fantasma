# GM y moderación

> **Estado:** implementado (v0.1). · **Versión del juego:** v0.1 (comandos de GM y consola, tickets, auditoría, reportes de chat, avisos y sanciones) / v0.2 (panel de moderación con colas, revisión por pares) / más adelante (detección automática de bots) · **Depende de:** cuentas y acceso (`01-cuentas-y-acceso.md`: niveles, permisos, baneos, suspensiones, silencios, `gm_action_log`), personajes (`02-personajes.md`: renombrado forzado), chat (`14-chat.md`: reportes y registro de moderación), social (`15-social-grupos-y-hermandades.md`), mundo (`17-mundo-zonas-y-viaje.md`), Brechas (`18-brechas-y-jcj.md`)

## Qué es
Las herramientas del equipo para cuidar el reino: **comandos de GM** dentro del juego y en la consola del servidor (teletransportar, expulsar, silenciar, suspender y banear, invocar, dar objetos, ver información de un jugador), **tickets de ayuda** que abren los jugadores, una **auditoría** de cada acción privilegiada que nadie puede borrar, y herramientas contra el abuso (reportes, avisos, sanciones escalonadas). Como el juego lo juega una comunidad de YouTube que puede incluir menores, la moderación existe desde el primer día y el propio poder de los GM también está vigilado.

## Cómo lo hace WoW (y sus emuladores)
- **Niveles de seguridad:** jugador (0), moderador (1), GM (2), administrador (3) y consola (4). Cada comando tiene un nivel mínimo; TrinityCore lo hace con permisos por roles (RBAC). Tabla `account_access` (cuenta, nivel, reino).
- **Comandos con punto** (AzerothCore): `.appear` (ir a un personaje, nivel 1), `.summon` (traerlo, 2), `.tele` (ir a un lugar con nombre), `.kick` (expulsar, 2), `.mute` (silenciar N minutos, 2), `.ban account|character|ip` (2), `.baninfo`, `.banlist`, `.unban`, `.additem` (dar objetos, 2), `.lookup` (buscar ids, 1), `.pinfo` (información de la cuenta de un jugador, 2), `.gm on/off` (modo GM, 1), `.gm visible` (2), `.announce` (anuncio global, 2), `.ticket …`.
- **Tickets:** el jugador abre un ticket desde la ayuda del cliente (`CMSG_GMTICKET_CREATE`). La tabla `gm_ticket` guarda el texto, el estado de asignación (sin asignar, asignado, escalado), cuántas veces lo han mirado, la respuesta del GM al jugador, un comentario interno solo para GM, si se resolvió y si el jugador pide más ayuda (`needMoreHelp`). Un ticket abierto por personaje.
- **Silencios y baneos:** `account_muted` (cuenta, fecha, minutos, quién, motivo), `account_banned`, `character_banned`, `ip_banned`.
- **Lo que hacen peor:** los registros de comandos de GM son opcionales y van a un archivo de texto que el propio administrador puede borrar; `.pinfo` enseña la IP y el correo de la cuenta.

> Solo para aprender: no se copia código de los emuladores (GPL/AGPL).

## Decisiones para Tierras Fantasma
**Distancias:** el movimiento es libre (decisión del 2026-12-08); las distancias se miden entre las posiciones continuas que simula el servidor, con la casilla de 32 × 32 px como unidad.

1. **Niveles y permisos de `01-cuentas-y-acceso.md`:** 0 jugador, 1 moderador, 2 GM, 3 administrador; cada comando exige un **permiso con nombre** (por ejemplo `character.teleport`), y los permisos de cada nivel están en datos. La consola del servidor no es un nivel: es quien tiene la máquina.
2. **Comandos con punto, en español,** porque los moderadores son de la comunidad: `.ir`, `.traer`, `.expulsar`, `.silenciar`… Los nombres de los permisos, en inglés (son código). Cada comando vive en datos con su permiso y su ayuda.
3. **Motivo obligatorio** en toda sanción y en dar objetos o moneda. Sin motivo, el comando no se ejecuta.
4. **Auditoría inmutable:** toda acción privilegiada, también las denegadas y las lecturas de información sensible (registro de chat, información de cuenta), va a `gm_action_log` (`01-cuentas-y-acceso.md`). Nadie la borra desde el juego ni desde la consola de comandos; solo se purga por antigüedad.
5. **Mínimo de datos personales:** `.info` no enseña nunca correo, IP ni contraseña. La IP solo existe como resumen con clave (`01-cuentas-y-acceso.md`).
6. **Leer el chat exige un motivo:** el registro de moderación solo se consulta con un id de reporte o de ticket (`14-chat.md`).
7. **Los GM no juegan con ventaja:** una cuenta con nivel 1 o más no puede entrar en batallas, comerciar, enviar correo a jugadores ni formar grupo con jugadores mientras esté en modo GM. Los GM que quieren jugar usan otra cuenta sin nivel (regla de WoW).
8. **Sanciones escalonadas** (en datos): aviso → silencio 1 hora → silencio 24 horas → suspensión 3 días → suspensión 14 días → baneo permanente. Un GM puede saltarse escalones con motivo (casos graves).
9. **Revisión por pares** para lo irreversible o lo que crea valor: un baneo permanente y dar objetos o moneda por encima de un umbral necesitan la confirmación de una segunda cuenta de nivel GM o superior (v0.2; en v0.1, solo administradores).
10. **Protocolo de seguridad infantil:** los reportes y tickets de la categoría `peligro_para_menor` tienen prioridad máxima, avisan a los administradores y conservan las pruebas. Qué hacer fuera del juego (avisar a autoridades) es una decisión de la persona (ver preguntas abiertas).
11. **Fuera:** detección automática de bots por patrones de movimiento (más adelante), panel web de moderación (v0.2), apelaciones automáticas.

### Comandos (v0.1)
| Comando | Permiso | Nivel por defecto | Qué hace |
|---|---|---|---|
| `.gm on` / `.gm off` | `gm.mode` | 1 | Modo GM: invulnerable, marca `[GM]` en el chat, no puede ser atacado ni atacar jugadores |
| `.inmortal on` / `.inmortal off` | `gm.mode` | 1 | Para probar el juego: las criaturas pelean contigo y no te quitan vida |
| `.velocidad <1-10>` | `gm.mode` | 1 | Andar tantas veces más rápido, hasta salir del mundo |
| `.gm visible si|no` | `gm.visibility` | 2 | Hacerse invisible para los jugadores (para observar acoso o trampas) |
| `.ir <personaje>` | `character.teleport` | 1 | Ir junto a un personaje conectado |
| `.traer <personaje>` | `character.summon` | 2 | Traer a un personaje junto a ti (con aviso al jugador) |
| `.tele <lugar>` / `.tele <continente> <x> <y>` | `character.teleport` | 1 | Ir a un lugar por su clave (`town_20`) o a coordenadas. El panel de pruebas del cliente (`F4`, solo para cuentas con nivel de acceso) tiene un botón por lugar y para los comandos de arriba |
| `.volver` | `character.teleport` | 1 | Volver a donde estabas antes del último `.ir`/`.tele` |
| `.expulsar <personaje> <motivo>` | `character.kick` | 1 | Desconectar al personaje |
| `.congelar <personaje> <motivo>` / `.descongelar` | `character.freeze` | 1 | Inmovilizar a un jugador mientras se habla con él |
| `.silenciar <personaje> <minutos> <motivo>` / `.desilenciar` | `account.mute` | 1 | Silencio de cuenta, 1 minuto a 30 días (`01-cuentas-y-acceso.md` R35) |
| `.avisar <personaje> <motivo>` | `account.warn` | 1 | Aviso formal: mensaje al jugador y escalón de sanción |
| `.suspender <personaje> <duración> <motivo>` | `account.suspend` | 1 | Suspensión de 1 hora a 90 días |
| `.banear cuenta <personaje> <motivo>` | `account.ban` | 2 | Baneo permanente de la cuenta (revisión por pares en v0.2) |
| `.banear ip <personaje> <duración> <motivo>` | `ip.ban` | 2 | Baneo del resumen de la última IP de la cuenta, sin verla |
| `.desbanear <cuenta>` | `account.unban` | 2 | Levantar baneo o suspensión antes de tiempo |
| `.sanciones <personaje>` | `account.sanctions_view` | 1 | Historial de avisos, silencios, suspensiones y baneos |
| `.info <personaje>` | `character.info` | 1 | Ver información del jugador (sin datos personales; ver R13) |
| `.renombrar <personaje> <motivo>` | `character.rename_flag` | 1 | Obliga a cambiar el nombre en el próximo inicio (`02-personajes.md`) |
| `.renombrar_hermandad <hermandad> <motivo>` | `guild.rename_flag` | 1 | Fuerza el cambio de nombre de una hermandad |
| `.chatlog <reporte|ticket> <id>` | `moderation.chatlog_read` | 1 | Ver los mensajes ligados a un reporte o ticket (`14-chat.md` R43) |
| `.ticket lista|ver|asignar|responder|cerrar|escalar|comentar` | `ticket.*` | 1 | Gestión de tickets |
| `.anunciar <texto>` | `server.announce` | 2 | Anuncio a todo el reino |
| `.dar objeto <personaje> <id> <cantidad> <motivo>` | `character.give_item` | 3 | Dar objetos (por correo del sistema) |
| `.dar moneda <personaje> <cantidad> <motivo>` | `character.give_money` | 3 | Dar moneda (por correo del sistema) |
| `.revivir <personaje>` | `character.revive` | 2 | Resucitar sin penalización |
| `.buscar objeto|criatura|lugar <texto>` | `lookup` | 1 | Buscar ids en el contenido |
| `.brecha info <id>` | `battle.view` | 2 | Estado de una Brecha y de la batalla actual |
| `.batalla repetir <battle_id>` | `battle.replay` | 3 | Repetir una batalla sin escribir (`18-brechas-y-jcj.md` R25) |
| `.filtro recargar` | `chat.filter_reload` | 3 | Recargar las listas del filtro (`14-chat.md` R19) |
| `.reporte peso <cuenta> <0-100>` | `moderation.report_weight` | 2 | Bajar el peso de los reportes de una cuenta que abusa de ellos |

### Decisiones de la implementación v0.1 (2026-12-08)
Documento de trabajo: [`odd/tasks/sistema-19-moderation.md`](../../odd/tasks/sistema-19-moderation.md).
- **Niveles, permisos, silencios, suspensiones, baneos y `gm_action_log` son del 01** (`IAccounts`). El 19 decide qué permiso pide cada comando, comprueba el motivo (R6) y el nivel del objetivo (R5), y escribe una fila de auditoría por comando ejecutado o denegado. Los permisos nuevos del 19 se añaden a `auth.access_permission` con su migración (`19_001_moderation.sql`, ids 1900+), y `character.teleport` pasa a nivel 1 como dice la tabla de comandos.
- **`gm_command` en datos:** `server/data/s19_moderation/commands.json` (permiso, nivel de reserva, alias, motivo obligatorio, ayuda). Un sistema registra su comando con `ICommands::register_command`; los alias y permisos del JSON también se le aplican. Reglas de tickets, reportes y escalera de sanciones en `moderation.json`; todos los textos en `texts.json`.
- **`.ayuda`** (alias `help`) lista solo lo que puede usar quien la pide.
- **La consola** tiene nivel 4 (`kConsoleAccessLevel`) y su `actor` en la auditoría es 0. Lee stdin en un hilo (`game/core/console_input`); `Console.Enabled = 0` la apaga.
- **Opcodes** con el prefijo `GMTICKET` (`CMSG_GMTICKET_CREATE`…), más `CMSG_REPORT_PLAYER`/`SMSG_REPORT_RESULT` (reportes fuera del chat, por guid), `SMSG_GM_MESSAGE` (anuncios, avisos, alertas para el equipo) y `SMSG_GM_COMMAND_RESULT`. La respuesta inmediata de un comando la devuelve `execute` y el 14 la enseña como mensaje del servidor; las que necesitan la base de datos (`.info`, `.sanciones`, sanciones a desconectados…) llegan después como `SMSG_GM_COMMAND_RESULT`.
- **Tickets en memoria** mientras viven (como el TicketMgr de los emuladores) y escritos en el hilo de la base de datos. La hora de tickets y sanciones es la hora unix al arrancar más el reloj del juego.
- **Reportes de jugador:** 10 por hora y uno por objetivo y hora. Los de `peligro_para_menor` abren siempre un ticket del sistema con prioridad 255; los de nombre ofensivo, un ticket `auto_report` (R32). Un ticket del sistema abierto sobre el mismo personaje se actualiza en vez de duplicarse (R25).
- **Seguridad infantil:** `log::warn("moderation.child_safety_alert")` (sin texto), `SMSG_GM_MESSAGE` a los administradores conectados, `hold_evidence_until` = cierre + 90 días, y `log::error("moderation.child_safety_unassigned")` con un segundo aviso si a los 15 minutos sigue sin asignar.
- **`PvpKillTradeSuspected`** (18) abre un ticket `trampas` del sistema (una vez al día por pareja) y avisa al equipo conectado.
- **`.dar objeto|moneda`** van por el correo del sistema (`IMail`, `correlation_id` = id de acción que consta en la auditoría); sin correo, directos al inventario o la bolsa si el personaje está conectado. **`.dar nivel`** usa `IExperience::set_level`. **`.batalla repetir`** usa `IBreaches::replay_battle`.
- **Pendiente:** `.desilenciar` necesita `IAccounts::lift_mute` (añadido al contrato, lo implementa el 01); `.renombrar`, `.renombrar_hermandad`, `.chatlog`, `.buscar`, `.brecha info`, `.filtro recargar`, `.reporte peso`, revisión por pares (v0.2).

## Requisitos

**Comandos**
R1. Un mensaje de chat que empieza por `.` y lo envía una cuenta con nivel 1 o más se interpreta como comando y no se entrega como chat. Si lo envía una cuenta de nivel 0, se trata como chat normal (y nunca se revela que existen comandos).
R2. Cada comando está en `world.gm_command` con su nombre, alias, permiso, sintaxis y clave de ayuda. Añadir un alias no exige recompilar.
R3. Antes de ejecutar, el servidor comprueba el permiso con las reglas de `01-cuentas-y-acceso.md` (nivel del reino, permisos del nivel y excepciones de la cuenta; la denegación gana).
R4. Un comando sin permiso responde «comando desconocido» (igual que uno que no existe) y se registra en `gm_action_log` como denegado.
R5. Nadie puede usar un comando sobre una cuenta de nivel igual o superior al suyo (no se puede silenciar, expulsar, banear ni teletransportar a otro GM de su nivel o superior), salvo `.ir`.
R6. Los comandos de sanción y los de dar objetos o moneda exigen un motivo de al menos 10 caracteres; sin él se rechazan.
R7. Los objetos y la moneda que da un GM llegan por correo del sistema (`11-moneda-vendedores-y-comercio.md`), en una transacción, y quedan marcados con el id de la acción de auditoría.
R8. Dar objetos o moneda por encima de un umbral (en datos, por ejemplo calidad épica o 100 de oro) exige en v0.2 la confirmación de otra cuenta de nivel 2 o más; hasta entonces, solo nivel 3.
R9. `.traer` avisa al jugador y le pide confirmación si no está en un ticket con ese GM; un jugador puede rechazar ser traído salvo que esté congelado.
R10. `.expulsar`, `.suspender` y `.banear` cierran la sesión del jugador en menos de 1 segundo (`01-cuentas-y-acceso.md` R32) con un mensaje que enseña el motivo para el jugador, nunca la nota interna.
R11. La consola del servidor acepta los mismos comandos (sin el punto) con nivel de consola; en la auditoría consta `actor = console`.
R12. Los comandos se ejecutan en el hilo que corresponde (el del mapa del personaje o el principal); un comando que afecta a un personaje desconectado actúa sobre la base de datos y la sanción se aplica al conectarse.

**Información de un jugador**
R13. `.info` muestra: nombre, nivel, raza, clase, facción, región y continente actuales, conectado o no, tiempo jugado, fecha de creación, id interno de cuenta, número de personajes de la cuenta en el reino, hermandad, grupo, historial de sanciones resumido, tickets y reportes recibidos en los últimos 30 días. **Nunca** muestra correo, nombre de usuario de la cuenta, IP ni datos de pago (no hay).
R14. Cada `.info`, `.sanciones` y `.chatlog` queda en la auditoría con el objetivo consultado.

**Modo GM**
R15. En modo GM, el personaje es invulnerable, no puede atacar ni ser atacado por jugadores, no recibe experiencia, honor, botín ni progreso de misiones, y sus mensajes llevan la marca `[GM]`.
R16. Una cuenta de nivel 1 o más no puede elegir Brecha, comerciar, usar el mercado, enviar correo a jugadores ni entrar en grupo o hermandad con jugadores mientras tenga el modo GM activo; con el modo apagado sigue sin poder elegir Brecha ni comerciar (R7 de las decisiones).
R17. La invisibilidad de GM (`.gm visible no`) hace que el servidor no envíe el personaje a los clientes de jugadores; sí a otros GM.

**Tickets**
R18. Un personaje puede abrir un ticket con categoría (`atascado`, `error`, `acoso`, `trampas`, `cuenta`, `peligro_para_menor`, `otro`) y un texto de 10 a 1 000 caracteres. El servidor guarda también la región y la posición del personaje en ese momento.
R19. Un personaje tiene como máximo un ticket abierto a la vez; puede editar su texto o cerrarlo. Como mucho 3 tickets por cuenta y día.
R20. El texto del ticket no pasa por el bloqueo del filtro (lo lee un GM y puede contener la palabra ofensiva que se denuncia), pero se limpia de caracteres de control y nunca se muestra a otros jugadores.
R21. Estados del ticket: `open`, `assigned`, `answered`, `escalated`, `closed`. Un ticket se asigna a un GM; solo él (o un nivel superior) responde y cierra. Cada cambio de estado queda en la auditoría.
R22. La respuesta del GM llega al jugador (conectado o al conectarse) con `SMSG_GM_TICKET_RESPONSE`; el jugador puede marcar «necesito más ayuda» y el ticket vuelve a `open`.
R23. El comentario interno de un ticket solo lo ven los GM.
R24. Los tickets `peligro_para_menor` y `acoso` entran con prioridad alta; los de `peligro_para_menor` avisan a todos los administradores conectados (y por el canal de avisos que se decida fuera del juego) y sus mensajes de chat relacionados no se purgan mientras el ticket esté abierto y 90 días después de cerrarse.
R25. Un reporte de chat que dispara el silencio automático (`14-chat.md` R39) crea o actualiza un ticket de moderación (`category = auto_report`) sin intervención del jugador.
R26. Cola de tickets ordenada por prioridad y antigüedad; métrica de tiempo hasta la primera respuesta.

**Sanciones y abuso**
R27. Cada sanción (aviso, silencio, suspensión, baneo) se guarda con quién, cuándo, motivo para el jugador, nota interna, escalón y, si existe, el ticket o reporte que la motivó.
R28. El servidor propone el siguiente escalón según el historial de la cuenta en los últimos 180 días (configurable); el GM puede aceptar o elegir otro con motivo.
R29. Los avisos caducan a los 180 días para el cálculo de escalones, pero siguen en el historial.
R30. Un jugador sancionado ve el motivo para el jugador y la fecha de fin, y puede abrir un ticket de categoría `cuenta` para pedir revisión (apelación manual).
R31. **Peso de reportes:** cada cuenta tiene un peso de reporte (por defecto 100). Si un GM marca como inválidos 5 reportes de una cuenta en 30 días, su peso baja a 25 automáticamente; un GM puede ajustarlo (`.reporte peso`). Las cuentas con peso 0 no cuentan para el silencio automático.
R32. **Nombres ofensivos:** un reporte de nombre (de personaje o hermandad) entra como ticket; el GM fuerza el renombrado con `.renombrar`.

**Auditoría**
R33. `gm_action_log` (definida en `01-cuentas-y-acceso.md`) recibe una fila por cada comando ejecutado o denegado, cada lectura de información sensible, cada cambio de ticket y cada acción automática de moderación (silencio automático, bajada de peso).
R34. La auditoría es de solo añadir: el usuario de base de datos del worldserver solo tiene permiso de insertar y leer en esa tabla; no hay comando para borrarla ni editarla.
R35. La auditoría se conserva el plazo que se decida en `01-cuentas-y-acceso.md` (propuesta: 2 años) y se purga solo por antigüedad, con un proceso aparte que deja constancia de cuántas filas borró.
R36. Un administrador puede consultar la auditoría por actor, objetivo, comando y fecha; la propia consulta queda registrada.
R37. La auditoría guarda ids internos (cuenta, personaje) y argumentos del comando; los textos libres (motivos, notas) se guardan, pero nunca se copian a logs normales ni métricas.

## Datos

### `world`
**`gm_command`**
| Campo | Tipo | Notas |
|---|---|---|
| `name` | texto PK | `ir`, `traer`… (también subcomandos: `ticket asignar`) |
| `aliases` | texto | Separados por comas |
| `permission` | texto | Nombre del permiso (`01-cuentas-y-acceso.md`) |
| `syntax_key` | texto | Clave del texto de ayuda |
| `requires_reason` | bool | R6 |
| `target_kind` | enum | `none`, `character`, `account`, `guild`, `ticket`, `battle` |
| `peer_review_threshold` | texto nullable | R8 |

**`sanction_ladder`**: (`step`, `kind` `warn|mute|suspend|ban`, `duration_minutes`, `name_key`).
**`ticket_category`**: (`code`, `name_key`, `priority`, `retention_days_after_close`).

### `auth`
Ya definidas en `01-cuentas-y-acceso.md`: `account_access`, `access_permission`, `access_level_permission`, `account_permission_override`, `account_ban`, `ip_ban`, `account_mute`, `gm_action_log`. Este documento **propone** añadir:

**`account_warning`**: (`id`, `account_id`, `created_at`, `issued_by`, `player_reason`, `internal_note`, `ticket_id` nullable, `expires_for_ladder_at`).
**`account_report_weight`**: (`account_id` PK, `weight` u8, `updated_by`, `updated_at`).

Campos que se proponen para `gm_action_log` si no los tiene ya: `id`, `created_at`, `realm_id`, `actor_account_id` (0 = consola, -1 = sistema), `actor_character_guid`, `actor_level`, `command`, `target_kind`, `target_id`, `args` (sin textos personales), `reason`, `result` (`ok`, `denied`, `error`), `related_ticket_id`, `related_report_id`, `peer_confirmed_by`.

### `characters`
**`gm_ticket`**
| Campo | Tipo | Notas |
|---|---|---|
| `id` | u32 PK | |
| `character_guid` | u32 | |
| `account_id` | u32 | |
| `category` | enum | R18 + `auto_report` |
| `priority` | u8 | De la categoría |
| `text` | texto(1000) | |
| `continent_id`, `pos_x`, `pos_y`, `region_id` | | Al abrirlo |
| `status` | enum | R21 |
| `assigned_to_account_id` | u32 nullable | |
| `gm_response` | texto nullable | Lo ve el jugador |
| `internal_comment` | texto nullable | Solo GM |
| `need_more_help` | bool | |
| `view_count` | u16 | |
| `created_at`, `updated_at`, `closed_at` | timestamp | |
| `hold_evidence_until` | timestamp nullable | R24 |

**`gm_ticket_link`**: (`ticket_id`, `report_id`) para unir reportes de chat (`14-chat.md`) a un ticket.
**`character_gm_state`**: (`character_guid` PK, `gm_mode` bool, `gm_visible` bool, `frozen` bool, `return_continent`, `return_x`, `return_y`).

## Mensajes cliente-servidor
Los comandos de GM viajan como `CMSG_MESSAGECHAT` que empiezan por `.` (`14-chat.md`); la respuesta, como `SMSG_GM_COMMAND_RESULT`.

| Opcode | Dirección | Estado de sesión | Contenido | Validación del servidor |
|---|---|---|---|---|
| `SMSG_GM_COMMAND_RESULT` | servidor → cliente | — | `command`, `result`, `text` (solo para el GM) | — |
| `CMSG_GM_TICKET_CREATE` | cliente → servidor | `in_world` | `category`, `text` | R18-R19; limpieza de caracteres de control; ritmo |
| `CMSG_GM_TICKET_UPDATE_TEXT` | cliente → servidor | `in_world` | `text` | Tiene un ticket abierto; longitud |
| `CMSG_GM_TICKET_DELETE` | cliente → servidor | `in_world` | — | Tiene un ticket abierto |
| `CMSG_GM_TICKET_GET` | cliente → servidor | `in_world` | — | Ritmo 1 cada 10 s |
| `SMSG_GM_TICKET_STATUS` | servidor → cliente | — | `status`, `position_in_queue` aproximada, `created_at` | — |
| `SMSG_GM_TICKET_RESPONSE` | servidor → cliente | — | `ticket_id`, `response` | — |
| `CMSG_GM_TICKET_NEED_MORE_HELP` | cliente → servidor | `in_world` | `ticket_id` | Ticket suyo en `answered` |
| `CMSG_GM_SUMMON_RESPONSE` | cliente → servidor | `in_world` | `accept` bool | Hay una invocación pendiente (R9) |
| `SMSG_GM_SUMMON_REQUEST` | servidor → cliente | — | `gm_name`, `expires_in_s` | — |
| `SMSG_SANCTION_NOTICE` | servidor → cliente | — | `kind`, `player_reason`, `ends_at` | — |
| `SMSG_FROZEN_STATE` | servidor → cliente | — | `frozen` bool | — |

## Reglas de autoridad y anti-trampas
- **El nivel de acceso nunca viene del cliente.** Se carga del `auth` al entrar al reino y se vuelve a comprobar en cada comando.
- **Comandos ocultos para jugadores** (R1, R4): un jugador no puede descubrir qué comandos existen.
- **Abuso de poder de los GM:** permisos mínimos por nivel, no actuar sobre iguales o superiores (R5), motivo obligatorio (R6), revisión por pares (R8), auditoría inmutable (R34), cuentas GM sin batallas ni comercio (R16), objetos dados marcados (R7).
- **Cuentas GM robadas:** se recomienda autenticador para niveles 1 o más (pregunta de `01-cuentas-y-acceso.md`); la auditoría permite deshacer lo hecho.
- **Abuso de reportes y tickets:** límites (R19, `14-chat.md` R38), peso de reportes (R31).
- **Pruebas que desaparecen:** los mensajes ligados a tickets graves se conservan (R24).
- **Privacidad:** `.info` sin datos personales (R13); lecturas auditadas (R14); el chat solo con motivo (`14-chat.md` R43).
- **Invocar a un jugador a una zona peligrosa:** `.traer` pide confirmación salvo en ticket o congelado (R9).

## Observabilidad
Sin nombres, sin textos de tickets ni motivos, sin IP.

**Eventos anchos:**
- `gm.command`: `command`, `actor_level`, `result`, `target_kind`, `peer_review` bool (los ids van solo a la auditoría).
- `ticket.created`: `category`, `priority`.
- `ticket.status_changed`: `from`, `to`, `age_minutes`.
- `sanction.applied`: `kind`, `step`, `automatic` bool, `duration_minutes`.
- `moderation.report_weight_changed`: `new_weight_bucket`, `automatic`.
- `audit.purged`: `rows_deleted`, `older_than_days`.

**Métricas:**
- `tickets_open{category}`, histograma `ticket_first_response_minutes{category}`, `ticket_resolution_minutes`.
- `sanctions_total{kind,automatic}`, `gm_commands_total{command,result}`, `gm_commands_denied_total` (una subida puede ser una cuenta GM comprometida).
- `items_granted_by_gm_total{quality}`, `money_granted_by_gm_total` (para la economía: moneda creada por GM).

**Alertas:** ticket `peligro_para_menor` sin asignar en 15 minutos; más de 20 comandos denegados de una misma cuenta en una hora; moneda dada por GM por encima del umbral diario.

## Casos de prueba
**Normales**
1. Un moderador escribe `.ir Aldara`: aparece junto a ella y queda una fila en la auditoría.
2. `.silenciar` con 60 minutos y motivo: la cuenta no puede chatear; a los 60 minutos vuelve a poder sin reconectar.
3. `.suspender` 3 días: la sesión se cierra en menos de 1 s y el login muestra el motivo para el jugador y la fecha de fin.
4. Un jugador abre un ticket `atascado`; un GM lo asigna, responde y cierra; el jugador recibe la respuesta.
5. `.info` enseña nivel, región, sanciones y tickets, y no contiene correo ni IP.
6. `.dar objeto` como administrador: el objeto llega por correo del sistema marcado con el id de auditoría.
7. La consola ejecuta `banear cuenta`: auditoría con `actor = console`.

**Límites**
8. Segundo ticket abierto del mismo personaje: rechazado. Cuarto ticket del día de la misma cuenta: rechazado.
9. Motivo de 9 caracteres: rechazado.
10. Aviso de hace 181 días: no cuenta para el escalón, sí aparece en el historial.
11. `.traer` a un jugador sin ticket: le llega la petición; si la rechaza, no se mueve.

**Abusos**
12. Una cuenta de nivel 0 escribe `.banear cuenta X`: se entrega como chat normal (y pasa el filtro); no se ejecuta nada.
13. Un moderador intenta `.banear cuenta`: «comando desconocido» y fila `denied` en la auditoría.
14. Un GM intenta silenciar a otro GM: rechazado.
15. Un GM en modo GM intenta elegir Brecha, comerciar o invitar a un jugador al grupo: rechazado.
16. Un GM intenta borrar filas de `gm_action_log` con el usuario de base de datos del worldserver: la base lo rechaza.
17. Una cuenta con 5 reportes marcados como inválidos en 30 días: su peso baja a 25 y deja de disparar silencios automáticos por sí sola.
18. Ticket `peligro_para_menor`: prioridad máxima, aviso a administradores y mensajes relacionados sin purgar a los 30 días.
19. Buscar en los logs normales de una sesión de prueba el texto de un ticket y de un motivo: no aparecen.

## Preguntas abiertas
1. **Equipo de moderación:** ¿quién será moderador y GM (miembros de confianza del canal, solo tú)? ¿Qué hace un moderador frente a un GM? La tabla de comandos propone un reparto; confírmalo junto con la pregunta 9 de `01-cuentas-y-acceso.md`.
2. **Protocolo de seguridad infantil:** si llega un ticket o reporte `peligro_para_menor`, ¿qué se hace fuera del juego? (avisar a las familias no es posible sin datos; en España existe la vía de denuncia a la Policía o la Guardia Civil y líneas de ayuda). Conviene tenerlo escrito antes de abrir el juego.
3. **Escalera de sanciones:** aviso → 1 h → 24 h → 3 días → 14 días → permanente. ¿Te parece bien?
4. **Revisión por pares:** ¿obligatoria para baneos permanentes desde la v0.1 o solo cuando haya más de un GM?
5. **Retención de la auditoría:** ¿2 años? ¿Y de los tickets cerrados (propuesta: 90 días; 1 año si son graves)?
6. **Moderación en directo:** cuando grabes o emitas, ¿quieres un modo que oculte los nombres de los jugadores en tu pantalla (para no exponer a menores en el vídeo)?
7. **Apelaciones:** ¿por ticket dentro del juego (propuesta) o por un canal externo (correo, Discord)?
8. **Nombres de los comandos:** ¿en español (`.ir`, `.traer`) o los clásicos de los emuladores (`.appear`, `.summon`) para quien venga de servidores privados? Se pueden tener los dos como alias.

## Fuentes
- [AzerothCore wiki: comandos de GM (niveles y descripción)](https://www.azerothcore.org/wiki/gm-commands)
- [AzerothCore wiki: gm_ticket](https://www.azerothcore.org/wiki/gm_ticket)
- [TrinityCore wiki: gm_ticket (asignación, respuesta, comentario interno, needMoreHelp)](https://trinitycore.atlassian.net/wiki/spaces/tc/pages/2130192/gm_ticket)
- [TrinityCore info: gm_ticket (3.3.5)](https://trinitycore.info/database/335/characters/gm_ticket)
- [AzerothCore doxygen: TicketMgr](https://www.azerothcore.org/doxygen/de/d95/classTicketMgr.html)
- [AzerothCore wiki: account_muted](https://www.azerothcore.org/wiki/account_muted)
- [TrinityCore: RBAC (control de acceso por roles)](https://trinitycore.info/how-to/RBAC)
- [Firelands Project: GM Tickets](https://firelandsproject.github.io/wiki/docs/gm-tickets/)
