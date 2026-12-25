# Chat

> **Estado:** implementado (v0.1) · ver «Implementación v0.1» al final · **Versión del juego:** v0.1 (decir, gritar, susurrar, facción, emotes, filtro, silenciar, ignorar, reportes) / v0.2 (grupo, canales de zona, comercio, buscar grupo) / más adelante (hermandad, banda) · **Depende de:** cuentas y acceso (`01-cuentas-y-acceso.md`: silencios, niveles de acceso, auditoría `gm_action_log`), personajes, movimiento libre (posiciones continuas validadas por el servidor; ver `docs/arquitectura/multijugador.md` y `docs/arquitectura/cliente.md`), social (`15-social-grupos-y-hermandades.md`), GM y moderación (`19-gm-y-moderacion.md`), mundo y zonas (`17-mundo-zonas-y-viaje.md`)

## Qué es
El chat deja hablar a los jugadores entre sí: en voz alta a quien está cerca, a gritos a quien está más lejos, en privado a una persona, o en canales (facción, zona, comercio, grupo, hermandad). Incluye emotes, un filtro de palabras, límites contra el spam, silenciar, ignorar y reportar. Como el juego lo juega una comunidad de YouTube que puede incluir menores, la moderación está en el diseño desde el primer día y el texto del chat nunca va a métricas ni a logs normales.

## Cómo lo hace WoW (y sus emuladores)
- **Un solo mensaje para casi todo.** El cliente envía `CMSG_MESSAGECHAT` con un tipo (`ChatType`), un idioma (`Language`), un destinatario si es un susurro, un canal si es un canal con nombre, y el texto. Es el mismo mensaje en 1.12, 2.4.3 y 3.3.5. El servidor responde con `SMSG_MESSAGECHAT` a cada receptor.
- **Tipos:** decir (`SAY`), gritar (`YELL`), emote libre (`EMOTE`), susurro (`WHISPER`), grupo (`PARTY`), banda (`RAID`), hermandad (`GUILD`), oficiales (`OFFICER`), canal (`CHANNEL`) y mensajes del sistema. Los emotes predefinidos (/bailar, /saludar) van por otro mensaje (`CMSG_TEXT_EMOTE`).
- **Alcance:** decir llega a 60 yardas y gritar a 400 yardas. Grupo, banda y hermandad llegan a sus miembros estén donde estén.
- **Canales con nombre:** General (de la zona), Comercio (solo en las capitales y conectado entre ellas), Defensa local (avisos de ataques en la zona) y Buscar grupo. Se escribe con `/1`, `/2`… El cliente se une y sale con `CMSG_JOIN_CHANNEL` y `CMSG_LEAVE_CHANNEL`.
- **Idiomas:** cada facción tiene su idioma (Común en la Alianza, Orco en la Horda). La otra facción ve el texto de decir y gritar convertido en palabras sin sentido, y los emotes libres como gestos extraños. Así no se puede insultar a la otra facción hablando.
- **Moderación:** los GM pueden silenciar una cuenta durante N minutos (tabla `account_muted`: cuenta, fecha, minutos, quién y motivo). Cada personaje puede ignorar hasta 50 personajes (tabla `character_social` con la marca de ignorado). TrinityCore tiene un script de registro de chat (`chat_log`) que engancha cada tipo (decir, gritar, emote, susurro, grupo, banda) para guardarlo.
- **Lo que hacen peor:** el texto viaja tal cual y el cliente puede meter enlaces o códigos de color; los emuladores tienen que validarlos a posteriori. El filtro de palabras de WoW es del cliente (el jugador lo desactiva). Nosotros filtramos en el servidor.

> Solo para aprender: no se copia código de los emuladores (GPL/AGPL).

## Decisiones para Tierras Fantasma
1. **Copiamos la estructura de WoW:** un mensaje de chat genérico con tipo, alcance por proximidad para decir y gritar, canales por zona y por facción, emotes predefinidos con su propio mensaje, silenciar e ignorar.
2. **Distancia medida en casillas, no en yardas.** El movimiento es **libre** (decisión del 2026-12-08): los personajes tienen posiciones continuas, no saltan de casilla en casilla. La casilla de 32 × 32 px se usa solo como **unidad de distancia** (1 casilla = 32 px). Decir llega a **20 casillas** (más o menos una pantalla) y gritar a **80 casillas**, medidas como distancia euclídea entre las posiciones que el servidor tiene validadas, comparando distancias al cuadrado para no calcular raíces, y configurables. Solo dentro del mismo mapa (continente o instancia).
3. **Idioma entre facciones (decidido, confirmable):** como en WoW, la otra facción **no entiende** decir, gritar ni el emote libre. El servidor convierte el texto antes de enviarlo: cada palabra se sustituye por una palabra de la «lengua» de la facción del que habla (lista en datos), elegida con un hash de la palabra normalizada, así la misma palabra siempre suena igual. Los emotes predefinidos sí se entienden (son gestos). El susurro a la otra facción no existe. Motivo: menos acoso entre facciones y más identidad de bando. Ver preguntas abiertas.
4. **Canales del juego (en el juego se llaman así):**
   - **Facción** (`/f`): toda tu facción en el reino. Es el «chat de facción» de la v0.1 de `idea.md`.
   - **General de zona** (`/1`): todos los de tu facción en la misma zona.
   - **Comercio** (`/2`): todos los de tu facción que estén en una capital de tu facción, conectado entre capitales.
   - **Defensa** (`/3`): solo lo escribe el servidor (avisos de la Brecha de la zona, campana de batalla). Los jugadores no escriben.
   - **Buscar grupo** (`/4`): toda tu facción, solo para buscar grupo.
   - Grupo, banda y hermandad como en WoW. **No hay canales personalizados** creados por jugadores (son difíciles de moderar).
5. **Filtro en el servidor, siempre.** Lo grave se bloquea para todos y no se puede desactivar. Las palabrotas leves se enmascaran; un adulto podrá ver el texto leve sin máscara si lo activa (ver preguntas abiertas). Datos personales (correos, teléfonos, direcciones web, usuarios de redes) bloqueados en todos los canales.
6. **Nada de enlaces libres.** Para enseñar un objeto, el cliente envía un marcador estructurado (`{item:<id_instancia>}`) y el servidor comprueba que el objeto existe y es del que habla, y lo sustituye por el enlace que reciben los demás.
7. **Cada mensaje entregado tiene un `message_id` del servidor.** Para reportar, el cliente envía ese id, no el texto. El servidor copia el texto de su propio registro. Así nadie puede reportar un mensaje inventado.
8. **Registro para moderación separado de la telemetría.** El texto se guarda solo en una tabla de moderación con retención limitada, acceso solo de GM con un motivo (reporte o ticket) y cada lectura queda auditada. Nunca en métricas, trazas ni logs normales.
9. **Protección de cuentas nuevas y protegidas.** Personajes nuevos no escriben en canales globales hasta un mínimo. Las cuentas marcadas como protegidas (menores) solo reciben susurros de amigos, grupo y hermandad.
10. **Fuera:** chat de voz, canales personalizados, chat entre reinos, mensajes a jugadores desconectados (eso sería el correo, otro sistema).

### Comandos con barra
El cliente traduce el comando a un opcode; el servidor vuelve a validarlo todo. Los nombres largos en español y los atajos clásicos.

| Comando | Atajos | Qué hace | Versión |
|---|---|---|---|
| `/decir <texto>` | `/s`, `/d` | Decir (20 casillas) | v0.1 |
| `/gritar <texto>` | `/y`, `/g` (ver nota) | Gritar (80 casillas) | v0.1 |
| `/susurrar <nombre> <texto>` | `/w`, `/su` | Susurro privado | v0.1 |
| `/responder <texto>` | `/r` | Responde al último susurro recibido | v0.1 |
| `/faccion <texto>` | `/f` | Canal de facción | v0.1 |
| `/me <texto>` | `/e`, `/emote` | Emote libre («Aldara mira el horizonte») | v0.1 |
| `/<emote>` | `/saludar`, `/bailar`… | Emote predefinido (lista en datos) | v0.1 |
| `/tirar [min-max]` | `/roll` | Tirada de dado hecha por el servidor | v0.1 |
| `/ignorar <nombre>` | `/ig` | Ignorar | v0.1 |
| `/noignorar <nombre>` | — | Dejar de ignorar | v0.1 |
| `/reportar` | — | Abre el reporte del último mensaje seleccionado | v0.1 |
| `/ausente [texto]` | `/afk` | Marca de ausente con respuesta automática a susurros | v0.1 |
| `/ocupado [texto]` | `/dnd` | No molestar: susurros silenciados con aviso | v0.1 |
| `/grupo <texto>` | `/p` | Grupo | v0.2 |
| `/1`, `/2`, `/3`, `/4` | — | General de zona, comercio, defensa (solo lectura), buscar grupo | v0.2 |
| `/banda <texto>` | `/ra` | Banda | más adelante |
| `/hermandad <texto>` | `/h` | Hermandad | más adelante |
| `/oficial <texto>` | `/o` | Oficiales de la hermandad | más adelante |

Nota: en WoW `/g` es hermandad. Aquí `/g` es gritar porque es la inicial en español, y hermandad es `/h`. `/y` se mantiene para quien venga de WoW. Ver preguntas abiertas.

## Requisitos
R1. El servidor acepta `CMSG_MESSAGECHAT` solo en el estado `in_world`; en cualquier otro estado lo descarta y emite `net.packet_dropped`.
R2. El texto tiene como máximo 255 caracteres Unicode después de normalizar (NFC). Más largo se rechaza entero con `SMSG_CHAT_RESTRICTED` motivo `too_long`; nunca se recorta en silencio.
R3. El servidor elimina caracteres de control, caracteres de dirección bidireccional y caracteres invisibles (ancho cero) antes de filtrar. Un texto que queda vacío se descarta sin entregar.
R4. **Decir** llega a todos los personajes del mismo mapa cuya posición (según el servidor) está a 20 casillas o menos de la del emisor (distancia euclídea sobre posiciones libres, configurable `Chat.SayRadius`) y a nadie más. Un personaje a 20,1 casillas no lo recibe.
R5. **Gritar** llega a 80 casillas (`Chat.YellRadius`) con las mismas reglas que decir.
R6. El **emote libre** (`/me`) tiene el alcance de decir. Lo que dice, grita o gesticula un ánima solo lo reciben otras ánimas (07, R6).
R7. Para decir, gritar y emote libre, los receptores de la otra facción reciben el texto convertido a la lengua de la facción del emisor (R8); el emote libre les llega como «hace gestos extraños».
R8. La conversión de idioma es determinista: la misma palabra normalizada produce siempre la misma palabra de la lengua, con el mismo número de palabras que el original. El texto original nunca se envía a un receptor de la otra facción.
R9. **Susurro:** solo a un personaje conectado de la misma facción en el mismo reino. Si el destinatario no existe, está desconectado, es de la otra facción, te ignora, tiene `/ocupado` o es una cuenta protegida que no te tiene como amigo, grupo ni hermandad, el emisor recibe siempre la misma respuesta `SMSG_CHAT_PLAYER_NOT_AVAILABLE`, para no revelar cuál de los motivos es.
R10. El emisor de un susurro entregado recibe una copia de confirmación (`SMSG_MESSAGECHAT` con tipo `whisper_inform`) con el mismo `message_id`.
R11. `/responder` usa el último personaje del que se recibió un susurro, guardado en el servidor por sesión; si no hay ninguno, error `no_reply_target`.
R12. **Facción:** llega a todos los personajes conectados de la facción del emisor en el reino.
R13. **General de zona:** llega a los personajes de la facción del emisor que están en la misma zona. Al cambiar de zona, el servidor saca al personaje del canal anterior y lo mete en el nuevo, y lo notifica con `SMSG_CHANNEL_NOTIFY`.
R14. **Comercio:** solo puede escribir y recibir quien está dentro de una capital de su facción. Fuera de las capitales, escribir devuelve `not_in_trade_area`.
R15. **Defensa:** ningún jugador puede escribir; un intento se rechaza con `read_only_channel`. Lo usan el sistema de Brechas y los avisos de la campana.
R16. **Grupo, banda, hermandad y oficiales:** llegan solo a los miembros actuales; para hermandad y oficiales, solo a los rangos con permiso de escuchar, y solo puede escribir quien tiene permiso de hablar (ver `15-social-grupos-y-hermandades.md`).
R17. Los mensajes de cualquier canal nunca llegan a un receptor que tiene al emisor en su lista de ignorados (R30), salvo los mensajes de GM y del sistema.
R18. **Filtro:** todo texto de chat pasa por el filtro del servidor antes de entregarse. El filtro trabaja sobre una forma normalizada: minúsculas, sin tildes, sustitución de caracteres parecidos (`0→o`, `1→i`, `3→e`, `4→a`, `@→a`, `$→s`), letras repetidas reducidas y separadores entre letras eliminados.
R19. Cada entrada de la lista del filtro tiene categoría (`insulto`, `odio`, `sexual`, `amenaza`, `datos_personales`, `enlace`, `spam`) y acción (`enmascarar` o `bloquear`). Las listas viven en datos (`world.chat_filter_rule`) y se recargan sin reiniciar con un comando de administrador.
R20. Un mensaje con una regla `bloquear` no se entrega a nadie. El emisor recibe `SMSG_CHAT_RESTRICTED` motivo `filtered` sin decir qué palabra lo bloqueó.
R21. Un mensaje con reglas `enmascarar` se entrega con esas palabras sustituidas por asteriscos del mismo largo.
R22. Correos, teléfonos (secuencias de 7 o más dígitos aunque lleven espacios o guiones), direcciones web, dominios y usuarios de redes sociales (`@nombre`) se bloquean en todos los tipos de chat.
R23. Los enlaces a objetos solo se aceptan como marcador estructurado; el servidor comprueba que el objeto existe en el inventario o equipo del emisor y lo sustituye por un enlace con el id de plantilla y la calidad. Un marcador inválido rechaza el mensaje con `invalid_link`.
R24. **Límite de ritmo por emisor (cubo de fichas, configurable):** decir, gritar y emote, 5 mensajes en 10 s; facción, zona, comercio y buscar grupo, 1 mensaje cada 10 s; susurros, 10 en 10 s; grupo y hermandad, 10 en 10 s. Pasarse devuelve `SMSG_CHAT_RESTRICTED` motivo `throttled` con los segundos de espera.
R25. **Repetición:** un mensaje idéntico (tras normalizar) al enviado por el mismo personaje en los últimos 30 s en el mismo tipo de chat se rechaza con `duplicate`.
R26. **Susurros masivos:** un personaje no puede iniciar susurros a más de 10 destinatarios distintos que no sean amigos, grupo ni hermandad en 10 minutos; el siguiente se rechaza con `throttled`.
R27. **Cuentas nuevas:** un personaje que no ha llegado al nivel 5 **y** lleva menos de 60 minutos jugados en total en la cuenta no puede escribir en facción, comercio, zona ni buscar grupo (`new_character`). Sí puede decir, gritar, susurrar a amigos y usar grupo.
R28. **Silencio (mute):** una cuenta silenciada no puede enviar ningún tipo de chat ni emote libre hasta que caduque; sí puede usar emotes predefinidos, abrir tickets y leer. Cada intento devuelve `muted` con los minutos que faltan. El silencio se aplica a todos los personajes de la cuenta.
R29. Un silencio caduca solo, sin intervención, en la fecha calculada en el servidor; al caducar no hace falta reconectar.
R30. **Ignorar:** hasta 50 personajes por personaje (tabla en `15-social-grupos-y-hermandades.md`). Ignorar oculta al receptor todo el chat del ignorado (decir, gritar, emote, susurro y canales), sus emotes predefinidos dirigidos a él, y bloquea sus invitaciones a grupo y hermandad. El ignorado no recibe ninguna señal de que está ignorado.
R31. Se puede ignorar a cualquier personaje que te haya hablado, también de la otra facción.
R32. **Emotes predefinidos:** se envían con `CMSG_TEXT_EMOTE` (id de emote y objetivo opcional). El servidor comprueba que el id existe en `world.emote_text`, que el objetivo está a menos de 20 casillas si lo hay, y entrega a los que están a 20 casillas el texto en español con los nombres, también a la otra facción.
R33. Los emotes predefinidos cuentan para el límite de ritmo de decir.
R34. **Tirada:** `/tirar` la resuelve el servidor con su generador; rango por defecto 1-100, máximo 1-10 000; el resultado se envía a los que están a 20 casillas y al grupo si lo hay. El cliente nunca envía el resultado.
R35. **Ausente y ocupado:** con `/ausente`, quien te susurra recibe una respuesta automática con tu texto (filtrado, 64 caracteres); con `/ocupado`, el susurro no se entrega y el emisor recibe `SMSG_CHAT_PLAYER_NOT_AVAILABLE`. Ambas marcas se quitan al moverse o hablar.
R36. **`message_id`:** cada mensaje aceptado recibe un id de 64 bits único y creciente en el reino. El mismo id va en todas las copias que se entregan.
R37. **Reportes:** `CMSG_CHAT_REPORT` lleva el `message_id` y una categoría (`acoso`, `insulto`, `spam`, `datos_personales`, `contenido_sexual`, `peligro_para_menor`, `otro`). El servidor solo lo acepta si el reportante recibió ese mensaje (consta en el registro de entrega, R40) y no lo había reportado ya.
R38. Un personaje puede enviar como máximo 10 reportes por hora; los siguientes se rechazan con `throttled`.
R39. **Silencio automático:** si un emisor recibe reportes de 3 cuentas distintas en 15 minutos (configurable), el servidor lo silencia 30 minutos de forma automática a la espera de revisión, crea un ticket de moderación y lo anota en la auditoría como acción del sistema. Los reportes de cuentas con menos de 60 minutos jugados no cuentan para este umbral. Un reporte `peligro_para_menor` crea siempre un ticket con prioridad máxima.
R40. **Registro para moderación:** cada mensaje aceptado se guarda en `characters.chat_moderation_log` con su id, tipo, emisor, ámbito (zona, canal o destinatario), texto original, texto entregado y número de receptores; para decir, gritar y susurro se guardan también los ids de los receptores (máximo 200). Los mensajes bloqueados por el filtro también se guardan, marcados.
R41. El registro de moderación se borra solo a los 30 días (configurable), salvo los mensajes ligados a un reporte o ticket abierto, que se conservan hasta 30 días después de cerrarlo.
R42. El texto del chat no aparece **nunca** en logs normales, métricas, trazas ni mensajes de error. Un test busca en la salida de logs de una sesión de prueba el texto de los mensajes enviados y debe no encontrarlo.
R43. Leer el registro de moderación solo es posible con un comando de GM que exige un id de reporte o ticket, y cada lectura crea una entrada en la auditoría de GM `gm_action_log` (ver `19-gm-y-moderacion.md`).
R44. **Cuentas protegidas:** si la cuenta tiene la marca `protected` (menor de edad, decidida al registrarse), solo recibe susurros de amigos mutuos, grupo y hermandad; no puede desactivar la máscara de palabrotas leves.
R45. Los mensajes de GM llevan una marca visible (`[GM]`) que solo puede poner el servidor según el nivel de la cuenta y el modo GM activo.
R46. Los anuncios del sistema y de GM (`SMSG_SERVER_MESSAGE`) llegan a todos los conectados y no se pueden ignorar.
R47. Cada mensaje entregado a un cliente lleva el nombre del emisor tal como figura en el servidor; el cliente no puede elegir el nombre del emisor.
R48. El tráfico de chat se procesa sin bloquear el tick: el filtrado y la escritura del registro ocurren fuera del bucle principal o con presupuesto acotado (filtro < 0,2 ms por mensaje de 255 caracteres de media en el banco de pruebas).

## Datos

### `world` (contenido)
**`chat_filter_rule`**
| Campo | Tipo | Notas |
|---|---|---|
| `id` | u32 PK | |
| `pattern` | texto | Forma normalizada, palabra o expresión simple (sin expresiones regulares arbitrarias, para que no se puedan colgar) |
| `match_mode` | enum | `word` (palabra completa), `substring`, `pattern_kind` (detector especial: `email`, `phone`, `url`, `handle`) |
| `category` | enum | `insulto`, `odio`, `sexual`, `amenaza`, `datos_personales`, `enlace`, `spam` |
| `action` | enum | `mask`, `block` |
| `severity` | u8 | 1 leve … 3 grave (lo grave no se puede desactivar) |
| `enabled` | bool | |

**`chat_filter_allow`**: excepciones (`id`, `pattern`) para evitar falsos positivos (topónimos generados, palabras que contienen otras).

**`emote_text`**
| Campo | Tipo | Notas |
|---|---|---|
| `id` | u16 PK | |
| `command` | texto | `saludar`, `bailar`… (sin barra) |
| `aliases` | texto | Lista separada por comas |
| `anim_id` | u16 | Animación del personaje (0 si no hay) |
| `text_no_target_key` | texto | Clave del texto: «{emisor} saluda.» |
| `text_target_key` | texto | «{emisor} saluda a {objetivo}.» |
| `text_self_key` | texto | «{emisor} se saluda a sí mismo.» |

**`faction_language_word`**: (`faction_id`, `syllable_count`, `word`) palabras de la lengua de cada facción para la conversión (R8). Se escriben a mano y se revisan para que no formen palabras ofensivas en español.

**`chat_channel_template`**: (`id`, `code` `general|trade|defense|lfg|faction`, `name_key`, `scope` `zone|capitals|faction`, `players_can_write` bool, `min_level`, `rate_bucket`).

### `characters` (estado)
**`chat_moderation_log`**
| Campo | Tipo | Notas |
|---|---|---|
| `message_id` | u64 PK | El mismo que recibe el cliente |
| `sent_at` | timestamp | |
| `chat_type` | enum | `say`, `yell`, `emote`, `whisper`, `party`, `raid`, `guild`, `officer`, `channel` |
| `channel_id` | u32 nullable | Canal y zona si aplica |
| `zone_id` | u32 nullable | |
| `sender_character_guid` | u32 | |
| `sender_account_id` | u32 | Para silenciar la cuenta |
| `target_character_guid` | u32 nullable | Destinatario del susurro |
| `text_original` | texto | Tras quitar caracteres de control |
| `text_delivered` | texto nullable | Con máscara; vacío si se bloqueó |
| `filter_result` | enum | `clean`, `masked`, `blocked` |
| `recipient_count` | u16 | |
| `hold_until` | timestamp nullable | Se rellena si hay un reporte o ticket abierto (R41) |

**`chat_moderation_recipient`**: (`message_id`, `character_guid`) para decir, gritar y susurro (R40), máximo 200 filas por mensaje.

**`chat_report`**
| Campo | Tipo | Notas |
|---|---|---|
| `id` | u64 PK | |
| `message_id` | u64 FK | |
| `reporter_character_guid` | u32 | |
| `reporter_account_id` | u32 | Para contar cuentas distintas (R39) |
| `reported_character_guid` | u32 | Copiado del registro, no del cliente |
| `category` | enum | R37 |
| `created_at` | timestamp | |
| `status` | enum | `open`, `reviewed_valid`, `reviewed_invalid` |
| `ticket_id` | u32 nullable | Ticket de moderación creado o ligado |

### `auth`
**`account_mute`** ya está definida en [`01-cuentas-y-acceso.md`](01-cuentas-y-acceso.md) (`id`, `account_id`, `created_at`, `expires_at`, `issued_by`, `player_reason`, `active`). Este sistema la usa tal cual y **propone** añadir dos campos (a confirmar en ese documento):
| Campo | Tipo | Notas |
|---|---|---|
| `reason_code` | enum | `harassment`, `spam`, `language`, `auto_reports`, `other`, para contar reincidencias sin leer texto |
| `automatic` | bool | 1 si lo puso el sistema (R39); entonces `issued_by` = 0 |

**Cuenta protegida (propuesta):** un bit `PROTECTED` en `account.flags` (definido en `01-cuentas-y-acceso.md`), que se marca al registrarse según la edad declarada. No existe todavía en ese documento: ver preguntas abiertas.

## Mensajes cliente-servidor
| Opcode | Dirección | Estado de sesión | Contenido | Validación del servidor |
|---|---|---|---|---|
| `CMSG_MESSAGECHAT` | cliente → servidor | `in_world` | `chat_type` u8, `target_name` (solo susurro), `channel_id` u32 (solo canal), `text` | Estado; tipo conocido; R2-R3 longitud y limpieza; silencio (R28); cuentas nuevas (R27); ritmo y repetición (R24-R26); pertenencia (grupo, hermandad, canal, zona de comercio); destinatario (R9); filtro (R18-R23); el emisor está vivo o es fantasma (los fantasmas solo hablan a fantasmas y grupo, como en WoW) |
| `SMSG_MESSAGECHAT` | servidor → cliente | — | `message_id` u64, `chat_type`, `channel_id`, `sender_guid`, `sender_name`, `sender_flags` (GM, ausente, ocupado), `language_garbled` bool, `text` | — |
| `CMSG_TEXT_EMOTE` | cliente → servidor | `in_world` | `emote_id` u16, `target_guid` (0 si no hay) | Id existe; objetivo visible y a ≤ 20 casillas; ritmo (R33); no se puede dirigir a un personaje que te ignora (se entrega sin objetivo) |
| `SMSG_TEXT_EMOTE` | servidor → cliente | — | `sender_guid`, `emote_id`, `target_guid`, `target_name` | — |
| `CMSG_RANDOM_ROLL` | cliente → servidor | `in_world` | `min` u32, `max` u32 | `min < max ≤ 10000`; ritmo de decir |
| `SMSG_RANDOM_ROLL` | servidor → cliente | — | `roller_guid`, `min`, `max`, `result` | — |
| `CMSG_JOIN_CHANNEL` | cliente → servidor | `in_world` | `channel_template_id` u32 | Canal existe y es de su facción; nivel mínimo; solo los canales fijos (no hay canales creados por jugadores) |
| `CMSG_LEAVE_CHANNEL` | cliente → servidor | `in_world` | `channel_template_id` u32 | El personaje está en el canal. Facción y defensa se pueden abandonar; el servidor recuerda la elección |
| `SMSG_CHANNEL_NOTIFY` | servidor → cliente | — | `notify_type` (`joined`, `left`, `zone_changed`, `not_member`, `read_only`), `channel_id`, `zone_id` | — |
| `SMSG_CHAT_PLAYER_NOT_AVAILABLE` | servidor → cliente | — | `target_name` (tal como lo escribió) | — |
| `SMSG_CHAT_RESTRICTED` | servidor → cliente | — | `reason` (`muted`, `throttled`, `duplicate`, `filtered`, `too_long`, `new_character`, `not_in_trade_area`, `read_only_channel`, `invalid_link`, `no_reply_target`), `seconds_left` u32 | — |
| `CMSG_SET_AWAY_STATUS` | cliente → servidor | `in_world` | `status` (`none`, `away`, `busy`), `auto_reply` (≤ 64) | Filtro sobre el texto; ritmo 1 cada 5 s |
| `CMSG_CHAT_REPORT` | cliente → servidor | `in_world` | `message_id` u64, `category` u8, `comment` (≤ 200, opcional) | El reportante fue receptor (R37); no reportado antes; límite (R38); el comentario pasa por limpieza pero no se bloquea (lo lee un GM) |
| `SMSG_CHAT_REPORT_RESULT` | servidor → cliente | — | `result` (`received`, `invalid_message`, `already_reported`, `throttled`) | — |
| `SMSG_SERVER_MESSAGE` | servidor → cliente | — | `kind` (`announce`, `shutdown`, `bell_warning`), `text_key` o `text` | — |

Ignorar y dejar de ignorar están en `15-social-grupos-y-hermandades.md` (`CMSG_ADD_IGNORE`, `CMSG_DEL_IGNORE`).

## Reglas de autoridad y anti-trampas
- **El cliente no decide el alcance.** Nunca envía la lista de receptores ni su posición (con el movimiento libre, el cliente solo envía entradas): el servidor calcula quién está a 20 u 80 casillas con las posiciones que él ha simulado y las celdas de visibilidad.
- **El cliente no decide la facción ni el idioma.** La conversión se hace en el servidor; el cliente de la otra facción nunca recibe el original, así que un cliente modificado no puede «traducir».
- **El cliente no decide el nombre del emisor, la marca de GM ni el `message_id`.**
- **Enlaces de objetos validados** (R23): no se puede fingir que se tiene un objeto épico en el chat de comercio.
- **Reportes sin texto del cliente** (R37): un reporte apunta a un mensaje que el servidor guardó y entregó a ese reportante.
- **Abuso de reportes:** límite por hora (R38), solo cuentan cuentas distintas y con tiempo jugado (R39), y un GM que marca muchos reportes de una cuenta como inválidos puede retirarle el peso de sus reportes (ver `19-gm-y-moderacion.md`).
- **Spam:** cubos de ritmo por tipo (R24), repetición (R25), susurros masivos (R26), cuentas nuevas sin canales globales (R27), filtro de enlaces y datos personales (R22).
- **Evitar el filtro:** normalización (R18), separadores, caracteres invisibles (R3), letras repetidas. El filtro se prueba con una batería de variantes.
- **Expresiones del filtro seguras:** nada de expresiones regulares arbitrarias en datos (pueden colgar el servidor); detectores especiales escritos y probados en código.
- **Inundación de paquetes:** el límite de N paquetes por sesión y tick del esqueleto del servidor se aplica antes que las reglas de chat.
- **Privacidad del ignorado y del destinatario** (R9, R30): ninguna respuesta permite deducir si alguien te ignora, está conectado o es de la otra facción.

## Observabilidad
Regla: **sin texto, sin nombres, sin IP**. Los ids internos de personaje solo aparecen en la auditoría y el registro de moderación, no en métricas.

**Eventos anchos** (log estructurado):
- `chat.message_accepted`: `chat_type`, `channel_code`, `length_bucket` (0-20, 21-80, 81-255), `filter_result`, `recipient_count`, `garbled_recipients`, `duration_us`.
- `chat.message_rejected`: `chat_type`, `reason` (los de `SMSG_CHAT_RESTRICTED`).
- `chat.report_created`: `category`, `auto_mute_triggered` bool.
- `chat.auto_mute`: `reports_count`, `window_s`.
- `chat.filter_reloaded`: `rules_count`, `duration_ms`.
- `chat.moderation_log_purged`: `rows_deleted`, `rows_held`.

**Métricas:**
- Contadores `chat_messages_total{chat_type, filter_result}`, `chat_rejected_total{reason}`, `chat_reports_total{category}`, `chat_auto_mutes_total`.
- Histograma `chat_filter_duration_us`, `chat_fanout_recipients{chat_type}`.
- Indicador `chat_moderation_log_rows`.

**Alertas propuestas:** subida brusca de `filtered` o `throttled` (oleada de spam), cualquier reporte `peligro_para_menor` sin asignar en 15 minutos.

## Casos de prueba
**Normales**
1. Decir a 20 casillas exactas llega; a 20,1 no llega; en otro mapa no llega aunque las coordenadas coincidan.
2. Gritar a 80 casillas exactas llega; a 80,1 no.
3. Un personaje del Velo a 5 casillas recibe el decir de uno del Sello convertido; dos envíos de la misma frase dan la misma conversión; el número de palabras coincide.
4. Emote predefinido con objetivo llega a ambas facciones con el texto en español.
5. Susurro entre dos personajes de la misma facción: el destinatario lo recibe y el emisor recibe `whisper_inform` con el mismo `message_id`.
6. `/responder` contesta al último que te susurró.
7. Al cruzar de zona, el personaje sale del general de la zona anterior y entra en el nuevo.
8. Comercio desde dentro de una capital llega a otra capital de la misma facción; desde fuera se rechaza.
9. `/tirar 1-6` devuelve un número entre 1 y 6 generado por el servidor y lo ven los cercanos.

**Límites**
10. Texto de 255 caracteres se acepta; 256 se rechaza con `too_long`.
11. Texto solo con caracteres de ancho cero se descarta.
12. Sexto decir en 10 s se rechaza con `throttled` y `seconds_left` correcto.
13. Mismo mensaje repetido a los 29 s se rechaza; a los 31 s se acepta.
14. Personaje nivel 4 con 59 minutos jugados en la cuenta no escribe en facción; con 61 minutos sí.
15. Silencio de 10 minutos: a los 9 minutos se rechaza; a los 10 se acepta sin reconectar.
16. Ignorar a 50 funciona; el 51 se rechaza.

**Abusos**
17. Susurro a: inexistente, desconectado, otra facción, alguien que te ignora, alguien en `/ocupado` y cuenta protegida sin amistad. Las seis respuestas son byte a byte iguales.
18. Variantes de un insulto grave (`m4l0`, `m.a.l.o`, `maaaalo`, con ancho cero) se bloquean.
19. Un teléfono con espacios, un correo con «arroba» escrita y un dominio se bloquean.
20. Marcador de objeto con un id de objeto que no es del emisor se rechaza con `invalid_link`.
21. Reporte de un `message_id` que el reportante no recibió se rechaza; reporte duplicado se rechaza; el undécimo reporte en una hora se rechaza.
22. Tres cuentas distintas reportan al mismo emisor en 15 minutos: silencio automático de 30 minutos, ticket creado y entrada de auditoría. Tres personajes de la misma cuenta no lo disparan. Cuentas con menos de 60 minutos jugados no cuentan.
23. Un cliente envía `CMSG_MESSAGECHAT` en el estado `authenticated`: se descarta y se emite `net.packet_dropped`.
24. Un cliente envía 500 mensajes en un tick: se procesan como máximo N y el resto se descarta.
25. Tras una sesión de prueba con mensajes conocidos, ninguna línea de log ni métrica contiene esos textos (R42).
26. Lectura del registro de moderación sin id de reporte o ticket: rechazada; con id: permitida y auditada.
27. Purga: un mensaje de hace 31 días se borra; uno de hace 31 días ligado a un ticket abierto se conserva.

## Implementación v0.1
Código en `server/src/game/systems/s14_chat/`, documento ODD en `odd/tasks/sistema-14-chat.md`. Decisiones tomadas al implementar:
- **Opcodes** (`shared/protocol/opcodes/14-chat.json`, `0x0E00-0x0E07`): `CMSG_MESSAGECHAT`, `SMSG_MESSAGECHAT`, `SMSG_CHAT_PLAYER_NOT_AVAILABLE`, `CMSG_JOIN_CHANNEL`, `CMSG_LEAVE_CHANNEL`, `SMSG_CHANNEL_NOTIFY`, `SMSG_CHAT_RESTRICTED` y `SMSG_SERVER_MESSAGE`, con los nombres de esta spec y de la propuesta del cliente. Los motivos de `SMSG_CHAT_RESTRICTED` añaden `not_in_group`, `not_in_guild`, `unavailable` (falta el sistema que lo sirve) e `invalid_type`. No hay motivo «ignorado»: revelarlo rompería R9 y R30.
- **Facción** es un tipo de chat (`CHAT_MSG_FACTION`), no un canal. Los canales fijos (general, comercio, defensa, buscar grupo) están en `server/data/s14_chat/channels.json` y el `channel_id` es su `id`. Todos los personajes empiezan unidos; salir de un canal dura lo que dura la sesión (persistirlo queda para después).
- **Responder** (R11): un susurro con `target_name` vacío va al último que te susurró.
- **Comercio** (R14): usa el campo nuevo `ZoneInfo::capital` del contrato de 17; capital de tu facción = `capital && owner == tu facción`.
- **Silencio y cuenta protegida:** se consultan en `IAccounts` (01): `is_muted`, y los métodos nuevos `muted_until` (segundos que faltan) e `is_protected` (marca B3). Mientras 01 no los sobrescriba, `muted_until` vale 0 y ninguna cuenta está protegida.
- **Comandos:** una línea que empieza por `.` va a `ICommands::execute` (19) con el nivel de acceso de `IAccounts`; su salida vuelve en `SMSG_SERVER_MESSAGE` de tipo comando. Si no es un comando (o 19 no está), es chat normal.
- **Límite de ritmo** (R24): ventana deslizante de «N mensajes en W segundos» en vez de cubo de fichas; da exactamente el «sexto en 10 s» del caso 12. La repetición (R25) guarda solo un hash del texto normalizado.
- **Filtro:** reglas en `filter_rules.json` (`word`, `substring` y `detector`: `email`, `phone`, `url`, `handle`), excepciones en `filter_allow.json` y dominios reconocidos en `url_tlds.json`. Los detectores solo bloquean. Sin normalización NFC (no hay ICU): se cuentan puntos de código tras limpiar.
- **Idioma** (R8): palabras de cada facción en `language_words.json`; sílabas ≈ letras / 3 + 1; hash FNV-1a de la palabra normalizada con la facción como semilla. El emote libre llega a la otra facción como el texto de `texts.json` (`emote_garbled`).
- **`message_id`** (R36): crece en el reino y no se repite tras reiniciar: parte de `max(MAX(message_id) del registro, segundos_unix << 20)`.
- **Registro de moderación** (R40-R41): tabla `characters.chat_moderation_log` (`server/sql/characters/14_001_chat.sql`) con los mensajes aceptados y los bloqueados; purga cada hora de las filas con más de 30 días (`Chat.ModerationLog.RetentionDays`) salvo las retenidas con `hold_until`. Se puede desactivar con `Chat.ModerationLog.Enabled = 0`. Sin tabla de receptores todavía.
- **Criaturas que hablan** (`IChat::creature_say`, 08): `SMSG_MESSAGECHAT` de tipo decir o gritar, con los mismos radios y sin idioma de facción, para que lo entiendan los dos bandos. No pasan por el filtro ni por el registro de moderación: son textos del juego.
- **Pendiente para después de la v0.1 del chat:** reportes y silencio automático (R37-R39, `CMSG_CHAT_REPORT`), tabla de receptores, lectura auditada del registro (R43, con 19), emotes predefinidos (R32-R33), `/tirar` (R34), ausente y ocupado (R35), enlaces de objetos (R23), personajes nuevos (R27), susurros masivos (R26), marca `[GM]` (R45), fantasmas, y recargar el filtro sin reiniciar.

## Preguntas abiertas
1. **Idioma entre facciones:** ¿confirmas que la otra facción no entienda decir ni gritar, como en WoW? ¿O prefieres que se entiendan para que haya más roleo entre bandos?
2. **Radios:** ¿20 casillas para decir y 80 para gritar te parecen bien? Depende de cuántas casillas se vean en pantalla.
3. **Atajos:** ¿`/g` para gritar (español) y `/h` para hermandad, o mantener `/g` para hermandad como en WoW, por costumbre de los jugadores?
4. **Retención del registro de moderación:** propuesta 30 días. ¿Más, menos? Hay que reflejarlo en la política de privacidad.
5. **¿Base de datos aparte para moderación?** Propuesta: tablas en `characters`. Una base `moderation` separada daría permisos y copias de seguridad propias, pero añade una cuarta base al diseño de `multijugador.md`.
6. **Cuentas protegidas:** `01-cuentas-y-acceso.md` solo guarda una declaración de edad mínima, no si la persona es menor de 18. ¿Añadimos una segunda casilla («soy menor de 18») que active la marca `PROTECTED` sin guardar la fecha de nacimiento? ¿O todas las cuentas tienen las protecciones de menores por defecto?
7. **Filtro desactivable:** ¿un adulto puede ver las palabrotas leves sin máscara, o el filtro leve es obligatorio para todos?
8. **Umbral de silencio automático:** ¿3 cuentas en 15 minutos y 30 minutos de silencio? En directo, durante un vídeo, puede haber oleadas de reportes de broma.
9. **Canales:** ¿falta alguno (un canal de «novatos» moderado, como en otros juegos)? ¿Comercio unido entre todas las capitales o por continente?
10. **Nombres de canales en el juego:** ¿«General», «Comercio», «Defensa», «Buscar grupo» y «Facción», o algo con sabor medieval («Plaza», «Mercado», «Atalaya», «Mesnada»…)?

## Fuentes
- [CMSG_MESSAGECHAT (wow_messages, gtker): campos y tipos condicionales](https://gtker.com/wow_messages/docs/cmsg_messagechat.html)
- [Warcraft Wiki: Say (alcance de decir y gritar, idiomas entre facciones)](https://warcraft.wiki.gg/wiki/Say)
- [Warcraft Wiki: Newbie guide/Chat and interface (canales General, Comercio, Defensa local)](https://warcraft.wiki.gg/wiki/Newbie_guide/Chat_and_interface)
- [Communication (WoW), Allakhazam (canales por zona y comercio en capitales)](https://everquest.allakhazam.com/wiki/Communication_%28WoW%29)
- [Blizzard Support: canales globales y comandos /join](https://support.blizzard.com/en/article/9738)
- [TrinityCore: chat_log.cpp (registro por tipo de chat)](https://trinitycore.net/d3/da8/chat__log_8cpp_source)
- [TrinityCore: channelhandler.cpp (CMSG_JOIN_CHANNEL / CMSG_LEAVE_CHANNEL)](https://trinitycore.net/dc/d36/channelhandler_8cpp_source)
- [AzerothCore wiki: account_muted](https://www.azerothcore.org/wiki/account_muted)
- [AzerothCore wiki: character_social (ignorados, máximo 50)](https://www.azerothcore.org/wiki/character_social)
- [AzerothCore wiki: comandos de GM (mute)](https://www.azerothcore.org/wiki/gm-commands)
