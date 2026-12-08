# Sistema 14 · Chat
Implementación de la v0.1 del chat del worldserver (`docs/sistemas/14-chat.md`) en `server/src/game/systems/s14_chat/`: el contrato `IChat`, los opcodes del rango `0x0E00-0x0EFF`, decir, gritar, emote, susurro, facción, grupo, hermandad, canales de zona y comercio, mensajes de sistema, idioma entre facciones, antiinundación, filtro, silencio, cuentas protegidas, comandos con punto y registro de moderación con retención limitada. Fuera: reportes y silencio automático, emotes predefinidos, `/tirar`, ausente y ocupado, enlaces de objetos, restricción de personajes nuevos y susurros masivos (ver "Pendiente").
Rama: worktree-agent-a2ef574c352283131 (desde feature/esqueleto-del-servidor) · Runner de tests: `powershell -ExecutionPolicy Bypass -File tools/server.ps1 test` (solo chat: `server/build/bin/tf_tests.exe chat`)

## Specs
S1. Canales: "decir y gritar por radio (IVisibility::players_near); emote; susurro (sin cruzar facciones; consulta ISocial::is_ignoring); grupo y hermandad, que dependen de ISocial (si no existe, no disponible); canales de zona y de comercio por facción (IZones si existe); mensajes de sistema."
    Aceptación: decir a 20 casillas llega y a 20,1 no (R4); gritar a 80 (R5); otro mapa no; susurro con `whisper_inform` y el mismo `message_id` (R10); responder (R11); facción (R12); zona (R13); comercio solo en capitales (R14); defensa de solo lectura (R15); grupo y hermandad vía ISocial; sistema a uno y a todos. Comprobación: `tf_tests.exe chat_`.
S2. Idioma: "Idioma entre facciones (decisión B9): la otra facción no entiende decir, gritar ni emotes libres. Ofusca el texto de forma determinista."
    Aceptación: la otra facción recibe el texto convertido, igual en dos envíos y con el mismo número de palabras; el emote libre llega como gestos extraños; el original nunca llega a la otra facción (R7-R8). Comprobación: `tf_tests.exe chat_language`.
S3. Reglas: "Antiinundación por jugador. Longitud máxima. Filtro de caracteres de control."
    Aceptación: el sexto decir en 10 s devuelve `throttled` con los segundos de espera (R24); repetición en 30 s rechazada (R25); 255 caracteres se aceptan y 256 dan `too_long` (R2); caracteres de control, bidireccionales y de ancho cero se quitan, y si queda vacío se descarta (R3); filtro de palabras y detectores de datos personales (R18-R22). Comprobación: `tf_tests.exe chat_`.
S4. Silencio: "Silencio (mute): consulta un servicio de moderación. Añade al contrato de 19 o al tuyo lo necesario y apúntalo."
    Aceptación: con silencio activo cada intento devuelve `muted` con los segundos que faltan; al caducar se acepta sin reconectar (R28-R29). Comprobación: `tf_tests.exe chat_mute`.
S5. Menores: "Protección de menores: respeta una marca de cuenta protegida si existe (B3), con susurros solo entre amigos mutuos vía ISocial::are_friends."
    Aceptación: susurro a una cuenta protegida sin amistad mutua da la misma respuesta que un jugador inexistente, byte a byte (R9, R44). Comprobación: `tf_tests.exe chat_whisper`.
S6. Comandos: "Las líneas que empiezan por "." son comandos: pásalas a ICommands::execute (sistema 19). Si devuelve false, trátalas como chat normal o error."
    Aceptación: `.algo` llega a ICommands con el nivel de acceso y la salida vuelve como mensaje de sistema; si devuelve false se trata como chat. Comprobación: `tf_tests.exe chat_command`.
S7. Privacidad: "Nunca registres el texto de los mensajes en logs ni métricas; ChatMessageSent no lleva texto."
    Aceptación: tras enviar mensajes conocidos, la salida de logs no los contiene (R42). Comprobación: `tf_tests.exe chat_privacy`.
S8. Registro de moderación: "El registro de moderación es una decisión abierta en la spec: implementa lo que la spec diga para la v0.1, como mucho una retención corta en una tabla aparte, y apúntalo."
    Aceptación: cada mensaje aceptado o bloqueado se guarda en `characters.chat_moderation_log` y se purga a los N días (`Chat.ModerationLog.RetentionDays`, 30 por defecto, R40-R41) salvo los retenidos. Comprobación: `tf_tests.exe chat_moderation_log`.
S9. Opcodes: "CMSG_MESSAGECHAT (tipo, destino, texto), SMSG_MESSAGECHAT (tipo, emisor guid, nombre, texto, canal), SMSG_CHAT_ERROR (enum: jugador no encontrado, silenciado, demasiado rápido, ignorado…), CMSG_JOIN_CHANNEL/LEAVE y SMSG_SYSTEM_MESSAGE."
    Aceptación: `shared/protocol/opcodes/14-chat.json` en `0x0E00-0x0EFF`, generados con `gen.py`; tests de aceptado, rechazado por estado y datos inválidos.
S10. Observabilidad: eventos `chat.message_accepted` (`chat_type`, `length_bucket`, `filter_result`, `recipient_count`, `garbled_recipients`, `duration_us`), `chat.message_rejected` (`chat_type`, `reason`), `chat.moderation_log_purged` (`rows_deleted`); contadores `chat.messages.<tipo>`, `chat.rejected.<motivo>`; evento compartido `ChatMessageSent` sin texto.

## Tasks
- T1 | S9 | principal: opcodes de 14-chat.json, gen.py, documento ODD | pendiente | commit: —
- T2 | S2-S3 | principal: texto (limpieza UTF-8, longitud, normalización), idioma y filtro, con tests unitarios | pendiente | commit: —
- T3 | S1, S3, S7 | principal: sistema, IChat, decir/gritar/emote/facción/susurro, límites de ritmo, tests con TestWorld | pendiente | commit: —
- T4 | S1, S4-S6 | principal: grupo, hermandad, canales, silencio, cuentas protegidas y comandos con falsos de ISocial, IZones, ICommands e IChatModeration | pendiente | commit: —
- T5 | S8, S10 | principal: registro de moderación con purga | pendiente | commit: —
- T6 | todas | principal: spec actualizada, estado "implementado (v0.1)", todo en verde | pendiente | commit: —

## Cambios fuera de mi sistema
- (se rellena durante la implementación)

## Peticiones al cliente
- (se rellena durante la implementación)

## Pendiente
- (se rellena al cerrar)

## Log
L1. Petición original, palabra por palabra (extracto del sistema): "=== TU SISTEMA: 14 · Chat (docs/sistemas/14-chat.md), carpeta s14_chat === Implementa IChat (contracts/s14_chat.hpp). **Canales:** decir y gritar por radio (IVisibility::players_near); emote; susurro (sin cruzar facciones; consulta ISocial::is_ignoring); grupo y hermandad, que dependen de ISocial (si no existe, no disponible); canales de zona y de comercio por facción (IZones si existe); mensajes de sistema. **Reglas:** Idioma entre facciones (decisión B9): la otra facción no entiende decir, gritar ni emotes libres. Ofusca el texto de forma determinista. Antiinundación por jugador. Longitud máxima. Filtro de caracteres de control. Silencio (mute): consulta un servicio de moderación. Añade al contrato de 19 o al tuyo lo necesario y apúntalo. Protección de menores: respeta una marca de cuenta protegida si existe (B3), con susurros solo entre amigos mutuos vía ISocial::are_friends. Las líneas que empiezan por "." son comandos: pásalas a ICommands::execute (sistema 19). Si devuelve false, trátalas como chat normal o error. Nunca registres el texto de los mensajes en logs ni métricas; ChatMessageSent no lleva texto. El registro de moderación es una decisión abierta en la spec: implementa lo que la spec diga para la v0.1, como mucho una retención corta en una tabla aparte, y apúntalo. **Opcodes** en shared/protocol/opcodes/14-chat.json (0x0E00-0x0EFF): CMSG_MESSAGECHAT (tipo, destino, texto), SMSG_MESSAGECHAT (tipo, emisor guid, nombre, texto, canal), SMSG_CHAT_ERROR (enum: jugador no encontrado, silenciado, demasiado rápido, ignorado…), CMSG_JOIN_CHANNEL/LEAVE y SMSG_SYSTEM_MESSAGE. Apunta en "Peticiones al cliente" la ventana de chat."
