# Social: amigos, grupos y hermandades

> **Estado:** implementado (v0.1). · **Versión del juego:** v0.1 (ignorados) / v0.2 (amigos, grupos de 5) / más adelante (bandas, hermandades; banco de hermandad aún después) · **Depende de:** cuentas y acceso (`01-cuentas-y-acceso.md`), personajes, chat (`14-chat.md`), Brechas (`18-brechas-y-jcj.md`), botín e inventario, GM y moderación (`19-gm-y-moderacion.md`)

## Qué es
Las herramientas para jugar con otros: una lista de **amigos** (ver quién está conectado), una lista de **ignorados**, **grupos** de hasta 5 personajes para explorar y combatir juntos, **bandas** para grupos grandes, y **hermandades**: asociaciones permanentes con nombre, rangos, permisos, mensaje del día y, más adelante, un banco común. Todo dentro de la misma facción.

## Cómo lo hace WoW (y sus emuladores)
- **Amigos e ignorados:** la tabla `character_social` (`guid`, `friend`, `flags`, `note`) guarda las dos listas en una: `flags` 1 = amigo, 2 = ignorado, 3 = las dos; nota de 48 caracteres. Máximo 50 amigos y 50 ignorados por personaje. No se puede añadir de amigo a alguien de la otra facción (resultado `FRIEND_ENEMY`). Un amigo ve cuándo te conectas aunque tú no le tengas a él.
- **Grupos:** `CMSG_GROUP_INVITE` (por nombre) → el invitado recibe `SMSG_GROUP_INVITE` → `CMSG_GROUP_ACCEPT` o `CMSG_GROUP_DECLINE`. Los errores van en `SMSG_PARTY_COMMAND_RESULT` (comando, resultado, nombre). El grupo tiene líder, 5 plazas, modo de botín (libre, por turnos, maestro despojador, grupo, necesidad antes que codicia) y umbral de calidad. Un grupo se convierte en **banda** de hasta 40, con 8 subgrupos de 5 y ayudantes. Los grupos se guardan en la base de datos (`groups`, `group_member`) y sobreviven a la desconexión.
- **Hermandades:** se crean con una **carta de fundación** que firman varios personajes (`CMSG_PETITION_BUY`, `CMSG_PETITION_SIGN`, `CMSG_TURN_IN_PETITION`). Tablas: `guild` (id, nombre de 24, líder, emblema, `info` de 500, `motd` de 128, fecha, dinero del banco), `guild_rank` (`guildid`, `rid`, `rname` de 20, `rights` como máscara de bits, dinero por día del banco) y `guild_member` (personaje, rango, nota pública `pnote`, nota de oficial `offnote`). Los derechos (`GR_RIGHT_*`) son bits: escuchar y hablar en el chat de hermandad, escuchar y hablar en oficiales, invitar, expulsar, ascender, degradar, cambiar el mensaje del día, editar notas públicas, ver y editar notas de oficial, editar la información, y del banco (retirar oro, reparar). Mensajes `CMSG_GUILD_INVITE`, `CMSG_GUILD_ACCEPT`, `CMSG_GUILD_PROMOTE`, `CMSG_GUILD_DEMOTE`, `CMSG_GUILD_REMOVE`, `CMSG_GUILD_LEAVE`, `CMSG_GUILD_DISBAND`, `CMSG_GUILD_LEADER`, `CMSG_GUILD_MOTD`, `CMSG_GUILD_ROSTER`; el servidor contesta con `SMSG_GUILD_COMMAND_RESULT` y avisa con `SMSG_GUILD_EVENT`.
- **Banco de hermandad:** pestañas, objetos, dinero, límites por rango y un registro de movimientos (`guild_bank_*`, `guild_member_withdraw`).

> Solo para aprender: no se copia código de los emuladores (GPL/AGPL).

## Decisiones para Tierras Fantasma
**Distancias:** el movimiento es libre (decisión del 2026-12-08); todas las distancias de este documento se miden entre las posiciones continuas que simula el servidor, usando la casilla de 32 × 32 px solo como unidad (1 casilla = 32 px). El terreno y los trozos de 64 × 64 siguen siendo de casillas.

1. **Misma estructura que WoW**: una tabla social con amigos e ignorados, grupos guardados en la base de datos con líder y modo de botín, hermandades con rangos y permisos como máscara de bits, invitaciones que caducan, y códigos de resultado.
2. **Todo dentro de la facción.** No hay amigos, grupos ni hermandades entre el Sello y el Velo. Ignorar sí funciona con cualquiera.
3. **Privacidad (cambio respecto a WoW):** el estado de conexión de un amigo **solo se ve si la amistad es mutua**. En WoW cualquiera que te añada ve cuándo te conectas; con menores en la comunidad, eso facilita el acoso. Además, cada jugador puede **aparecer desconectado**.
4. **Grupo de 5 en v0.2.** Encaja con las Brechas: el grupo puede **elegir junto** la misma Brecha (el líder propone, cada miembro confirma; ver `18-brechas-y-jcj.md`).
5. **Bandas más adelante**, de hasta **20** (4 subgrupos de 5), no de 40: la comunidad es pequeña y no hay contenido de banda hasta las instancias. Ver preguntas abiertas.
6. **Nombre en el juego: hermandad** (decisión C6, tomada al implementar). En `idea.md` aparecen como «órdenes (gremios)»; hay que unificar ese documento. Las órdenes militares del siglo XIV pueden ser nombres de hermandades concretas («Orden del Alba»).
7. **Fundación con carta y pocas firmas** (4, no 9 como en WoW clásico): la comunidad es pequeña.
8. **Banco de hermandad, después de las hermandades** y del mercado: depende de transacciones de inventario y es justo el problema del vídeo de duplicar objetos.
9. **Nombres y textos con el filtro del chat** (nombre de hermandad, rangos, mensaje del día, información, notas).
10. **Fuera:** emblemas y tabardos (hasta que haya arte), calendario de eventos, búsqueda de hermandad, hermandades entre reinos, niveles de hermandad.

### Permisos de rango (máscara de bits, nuestros propios valores)
| Bit | Permiso | Qué deja hacer |
|---|---|---|
| 0 | `chat_listen` | Leer el chat de hermandad |
| 1 | `chat_speak` | Escribir en el chat de hermandad |
| 2 | `officer_listen` | Leer el chat de oficiales |
| 3 | `officer_speak` | Escribir en el chat de oficiales |
| 4 | `invite` | Invitar |
| 5 | `remove` | Expulsar (solo rangos inferiores) |
| 6 | `promote` | Ascender (hasta un rango por debajo del suyo) |
| 7 | `demote` | Degradar (solo rangos inferiores) |
| 8 | `set_motd` | Cambiar el mensaje del día |
| 9 | `edit_public_note` | Editar notas públicas de otros |
| 10 | `view_officer_note` | Ver notas de oficial |
| 11 | `edit_officer_note` | Editar notas de oficial |
| 12 | `edit_info` | Editar la información de la hermandad |
| 13 | `manage_ranks` | Crear, renombrar y cambiar permisos de rangos inferiores |
| 16-23 | reservados para el banco | `bank_view_tab_N`, `bank_deposit`, `bank_withdraw_items`, `bank_withdraw_money`… |

Rangos por defecto al fundar: **Maestre** (todos), **Oficial** (0-12), **Veterano** (0-1, 4, 9), **Miembro** (0-1), **Aspirante** (0). Los nombres se pueden cambiar.

## Implementación v0.1 (decisiones del 2026-12-08)
Código en `server/src/game/systems/s15_social/`, opcodes en `shared/protocol/opcodes/15-social.json` (0x0F00-0x0FFF), tablas en `server/sql/characters/15_001_social.sql`, rangos por defecto en `server/data/s15_social/guild_ranks.json` y ajustes en `server/config/worldserver.d/s15_social.conf.dist`. Documento ODD: `odd/tasks/sistema-15-social.md`.
- **Hecho:** amigos e ignorados (R1-R11 salvo el filtro de la nota), aparecer desconectado (R6), grupos de 5 (R12-R19 y el modo y umbral de botín de R20), hermandades (R29-R35, R38 solo el mensaje del día, R40) y los eventos y métricas de observabilidad. La experiencia compartida (R21) la hace 04.
- **Fundar sin carta:** en la v0.1 la hermandad se crea con `CMSG_GUILD_CREATE` pagando `Social.Guild.CreateCost` (1000 cobres) con nivel `Social.Guild.CreateLevel` (10). La carta con 4 firmas (R27-R28) llega después. Sin el sistema de moneda instalado no se puede fundar.
- **Mensajes:** los errores de amigos, grupo y hermandad van todos en `SMSG_SOCIAL_RESULT` (orden, resultado, nombre) en vez de `SMSG_PARTY_COMMAND_RESULT` y `SMSG_GUILD_COMMAND_RESULT`; la lista de contactos se llama `SMSG_FRIEND_LIST` (amigos e ignorados). `CMSG_GUILD_RANKS` edita, añade o borra rangos; `CMSG_GUILD_MOTD` cambia el mensaje del día.
- **La facción de un desconectado** sale de `characters.faction` (sistema 02).
- **Contactos:** se escriben en cada cambio y en cada guardado del personaje. La amistad mutua con un desconectado se calcula al cargar.
- **Liderazgo del grupo (R17):** pasa al miembro más antiguo que esté conectado; si no hay nadie conectado, espera.
- **Fuera de la v0.1:** filtro del chat en notas y mensaje del día (el contrato de 14 aún no lo ofrece), `CMSG_SET_CONTACT_NOTE`, `CMSG_CONTACT_LIST`, `SMSG_PARTY_MEMBER_STATS` (R22), Brechas en grupo (R23), bandas, carta de fundación, información, notas y registro de la hermandad, Maestre inactivo, disolver con confirmación, nombres reservados y cambio de nombre por GM.

## Requisitos

**Amigos e ignorados**
R1. Cada personaje tiene como máximo 50 amigos y 50 ignorados (configurable). Superar el límite devuelve `list_full`.
R2. Solo se puede añadir de amigo a un personaje existente de la misma facción y del mismo reino. Si no existe o es de la otra facción, la respuesta es la misma: `not_found` (no se revela la facción de un nombre).
R3. Se puede ignorar a cualquier personaje existente del reino, también de la otra facción.
R4. No se puede añadir uno mismo ni a un personaje de la propia cuenta a ninguna lista (`self`).
R5. Una amistad es **mutua** cuando cada uno tiene al otro como amigo. Solo con amistad mutua se envían el estado conectado/desconectado, la zona y el nivel. Con amistad no mutua, la lista muestra solo el nombre y «desconocido».
R6. Con la opción **aparecer desconectado** activada, el personaje sale como desconectado para todos sus amigos y no recibe susurros de quien no sea grupo o hermandad.
R7. Al conectarse o desconectarse un personaje, el servidor avisa con `SMSG_FRIEND_STATUS` solo a sus amigos mutuos conectados (respetando R6).
R8. La nota de amigo tiene como máximo 48 caracteres, pasa por el filtro del chat y solo la ve su autor.
R9. Ignorar a un amigo lo quita de amigos. Añadir de amigo a un ignorado lo quita de ignorados.
R10. Los efectos de ignorar sobre el chat están en `14-chat.md` (R30). Además, el ignorado no puede invitar a grupo ni a hermandad a quien le ignora, ni comerciar con él: el intento se responde como si el destinatario no estuviera disponible.
R11. Las listas se guardan en el servidor y se envían completas al entrar en el mundo (`SMSG_CONTACT_LIST`).

**Grupos**
R12. Un grupo tiene de 2 a 5 miembros, un líder y un modo de botín. Se crea cuando el primer invitado acepta.
R13. Solo el líder (o un ayudante, en bandas) puede invitar. El invitado debe existir, estar conectado, ser de la misma facción, no estar en otro grupo, no tener una invitación pendiente y no ignorar al que invita. Cualquier fallo de existencia, conexión, facción o ignorado devuelve el mismo resultado `not_available`; los demás tienen su código (`already_in_group`, `group_full`, `not_leader`, `invite_pending`).
R14. Una invitación caduca a los 60 segundos sin respuesta. Un personaje solo puede tener una invitación de grupo pendiente a la vez.
R15. Un personaje puede enviar como máximo 10 invitaciones de grupo por minuto (`throttled`).
R16. El líder puede expulsar a un miembro, pasar el liderazgo a otro miembro y cambiar el modo de botín. Cualquier miembro puede salir.
R17. Si el líder sale o se desconecta más de 5 minutos, el liderazgo pasa al miembro que lleva más tiempo en el grupo.
R18. Si queda un solo miembro, el grupo se disuelve.
R19. El grupo se guarda en `characters`: sobrevive a la desconexión de sus miembros y a un reinicio del servidor.
R20. **Modos de botín:** `free` (libre), `round_robin` (por turnos), `master` (reparte el maestro que elige el líder) y `need_greed` (necesidad o codicia, el de un grupo nuevo), con umbral de calidad (poco común, raro o épico). Cómo se reparte está en `12-botin.md` (R17-R27b). El reparto lo decide el servidor; las tiradas de necesidad o codicia las hace el servidor.
R21. **Experiencia compartida:** al matar una criatura, la experiencia se reparte entre los miembros vivos a 40 casillas o menos (configurable) del que la mata, en el mismo mapa, según la regla del sistema de experiencia.
R22. Los miembros reciben del servidor, para cada compañero, vida, energía, nivel, zona y posición en el minimapa (si está en el mismo mapa) con `SMSG_PARTY_MEMBER_STATS`, como mucho una vez por segundo por miembro.
R23. **Grupo y Brechas:** el líder puede proponer una Brecha y un lado; cada miembro confirma o no con su propia elección (ver `18-brechas-y-jcj.md`). La elección es individual: el líder nunca elige por otro.

**Bandas (más adelante)**
R24. El líder de un grupo puede convertirlo en banda. Una banda tiene hasta 20 miembros en 4 subgrupos de 5 (configurable).
R25. El líder de la banda puede nombrar ayudantes, que pueden invitar y mover miembros entre subgrupos.
R26. Una banda no puede volver a ser grupo mientras tenga más de 5 miembros.

**Hermandades (más adelante)**
R27. **Fundar:** un personaje de nivel 10 o más compra una carta de fundación a un pregonero de su capital por un precio en moneda del juego, la nombra y consigue 4 firmas de personajes de su facción sin hermandad, de cuentas distintas a la suya y distintas entre sí. Con las firmas, entrega la carta y se crea la hermandad con él como Maestre y los firmantes como miembros.
R28. Un personaje solo puede firmar una carta a la vez y solo de una cuenta distinta a la del fundador.
R29. El nombre de la hermandad tiene de 3 a 24 caracteres (letras, espacios simples y apóstrofo), es único en el reino sin distinguir mayúsculas ni tildes, y pasa el filtro de nombres.
R30. Una hermandad tiene como máximo 250 miembros (configurable) y entre 2 y 10 rangos. El rango 0 es siempre el Maestre y solo hay uno.
R31. **Permisos:** toda acción de hermandad comprueba los bits del rango del que actúa (tabla de permisos). Además: expulsar y degradar solo a rangos inferiores; ascender como mucho hasta un rango por debajo del propio; editar rangos solo inferiores al propio.
R32. **Invitar:** el invitado debe ser de la misma facción, estar conectado, no tener hermandad ni invitación pendiente, y no ignorar al que invita. La invitación caduca a los 60 segundos.
R33. Al entrar, el nuevo miembro tiene el rango más bajo.
R34. **Salir y expulsar:** cualquiera puede salir salvo el Maestre, que debe pasar el liderazgo antes (o disolver si es el único miembro). Tras salir o ser expulsado, un personaje no puede entrar en otra hermandad durante 24 horas (configurable) para frenar el salto entre hermandades.
R35. **Pasar el liderazgo:** el Maestre puede nombrar Maestre a otro miembro; él pasa al rango 1.
R36. **Maestre inactivo:** si el Maestre lleva 90 días sin conectarse, cualquier miembro del rango 1 conectado en los últimos 14 días puede reclamar el liderazgo; gana el de mayor antigüedad en la hermandad. Queda en el registro de la hermandad.
R37. **Disolver:** solo el Maestre, con confirmación por nombre de la hermandad. Los miembros salen; el nombre queda reservado 30 días.
R38. **Mensaje del día** (128 caracteres) e **información** (500 caracteres): editables con su permiso, pasan el filtro del chat (bloqueo y máscara) y solo los ven los miembros.
R39. **Notas:** pública (31 caracteres, la ven todos los miembros; la edita su dueño o quien tenga `edit_public_note`) y de oficial (31 caracteres, solo con `view_officer_note`; la edita quien tenga `edit_officer_note`). Ambas pasan el filtro.
R40. **Lista de miembros** (`SMSG_GUILD_ROSTER`): nombre, rango, nivel, clase, zona (solo si está conectado), última conexión redondeada a días, notas según permisos. Como mucho una petición cada 5 segundos por personaje.
R41. **Registro de la hermandad:** las últimas 100 acciones (invitar, entrar, salir, expulsar, ascender, degradar, cambio de Maestre, cambio de rangos) con fecha, visibles para todos los miembros.
R42. Un GM puede forzar el cambio de nombre de una hermandad (nombre ofensivo): el nombre se marca, el Maestre debe elegir otro al conectarse y mientras tanto se muestra un nombre neutro («Hermandad sin nombre»).
R43. El chat de hermandad y oficiales usa los permisos de R31 (ver `14-chat.md`).

**Banco de hermandad (después)**
R44. Se especificará en su propio documento cuando exista el mercado. Requisitos mínimos ya decididos: pestañas con permisos por rango, límite diario de retirada por rango y miembro, registro de cada movimiento, y cada depósito o retirada en una sola transacción de base de datos con el inventario del personaje.

## Datos

### `characters`
**`character_social`**
| Campo | Tipo | Notas |
|---|---|---|
| `character_guid` | u32 PK | Dueño de la lista |
| `other_character_guid` | u32 PK | Amigo o ignorado |
| `flags` | u8 | Bit 0 amigo, bit 1 ignorado |
| `note` | texto(48) | Solo amigos |
| `created_at` | timestamp | |

**`character_social_settings`**: `character_guid` PK, `appear_offline` bool.

**`social_group`** (en la spec se llamaba `groups`, que es palabra reservada de SQL)
| Campo | Tipo | Notas |
|---|---|---|
| `group_id` | u32 PK | |
| `leader_character_guid` | u32 | |
| `group_type` | enum | `party`, `raid` |
| `loot_method` | enum | `free`, `round_robin`, `master`, `need_greed` |
| `loot_threshold` | u8 | Calidad mínima para tirar |
| `master_looter_character_guid` | u32 nullable | |
| `round_robin_next` | u32 nullable | Siguiente en el turno |
| `created_at` | timestamp | |

**`social_group_member`** (`join_order` en vez de `joined_at` para R17; `subgroup` e `is_assistant` llegarán con las bandas)
| Campo | Tipo | Notas |
|---|---|---|
| `group_id` | u32 PK | |
| `character_guid` | u32 PK, único | Un personaje está como mucho en un grupo |
| `subgroup` | u8 | 0 en grupos; 0-3 en bandas |
| `is_assistant` | bool | Solo bandas |
| `joined_at` | timestamp | Para R17 |

Las invitaciones pendientes viven solo en memoria (caducan en 60 s).

**`guild`**
| Campo | Tipo | Notas |
|---|---|---|
| `guild_id` | u32 PK | |
| `name` | texto(24) | Único normalizado |
| `name_normalized` | texto(24) único | Sin tildes ni mayúsculas |
| `faction_id` | u8 | Sello o Velo |
| `leader_character_guid` | u32 | |
| `motd` | texto(128) | |
| `info` | texto(500) | |
| `created_at` | timestamp | |
| `rename_required` | bool | R42 |
| `bank_money` | u64 | Reservado para el banco (0) |

**`guild_rank`**
| Campo | Tipo | Notas |
|---|---|---|
| `guild_id` | u32 PK | |
| `rank_id` | u8 PK | 0 = Maestre |
| `name` | texto(20) | Filtrado |
| `rights` | u32 | Máscara de la tabla de permisos |
| `bank_money_per_day` | u32 | Reservado |

**`guild_member`**
| Campo | Tipo | Notas |
|---|---|---|
| `guild_id` | u32 | |
| `character_guid` | u32 PK | Un personaje, una hermandad |
| `rank_id` | u8 | |
| `public_note` | texto(31) | |
| `officer_note` | texto(31) | |
| `joined_at` | timestamp | |

**`guild_event_log`**: `guild_id`, `log_id`, `event_type` (`invite`, `join`, `leave`, `remove`, `promote`, `demote`, `leader_change`, `rank_change`, `motd_change`), `actor_character_guid`, `target_character_guid`, `new_rank`, `created_at`. Se conservan las 100 últimas por hermandad.

**`guild_petition`**: `petition_id`, `owner_character_guid`, `name`, `created_at`. **`guild_petition_sign`**: `petition_id`, `signer_character_guid`, `signer_account_id`, `signed_at`.

**`guild_cooldown`**: `character_guid` PK, `can_join_at` (R34).

**`guild_name_reserved`**: `name_normalized` PK, `reserved_until` (R37).

### `world`
**`guild_default_rank`**: (`rank_id`, `name_key`, `rights`) para los rangos al fundar.

## Mensajes cliente-servidor
| Opcode | Dirección | Estado de sesión | Contenido | Validación del servidor |
|---|---|---|---|---|
| `CMSG_CONTACT_LIST` | cliente → servidor | `in_world` | — | Ritmo: 1 cada 5 s |
| `SMSG_CONTACT_LIST` | servidor → cliente | — | Amigos (nombre, mutuo, estado, zona, nivel, clase, nota) e ignorados (nombre) | — |
| `CMSG_ADD_FRIEND` | cliente → servidor | `in_world` | `name`, `note` | R1, R2, R4; nota filtrada (R8); ritmo 10 por minuto |
| `CMSG_DEL_FRIEND` | cliente → servidor | `in_world` | `char_guid` | Está en la lista |
| `CMSG_SET_CONTACT_NOTE` | cliente → servidor | `in_world` | `char_guid`, `note` | Es amigo; R8 |
| `CMSG_ADD_IGNORE` | cliente → servidor | `in_world` | `name` | R1, R3, R4 |
| `CMSG_DEL_IGNORE` | cliente → servidor | `in_world` | `char_guid` | Está en la lista |
| `CMSG_SET_APPEAR_OFFLINE` | cliente → servidor | `in_world` | `enabled` bool | Ritmo 1 cada 10 s |
| `SMSG_APPEAR_OFFLINE` | servidor → cliente | — | `enabled` bool | Cómo está la opción (R6): al entrar en el mundo y después de cada cambio |
| `SMSG_FRIEND_STATUS` | servidor → cliente | — | `result` (`added`, `removed`, `online`, `offline`, `list_full`, `not_found`, `already`, `self`), `char_guid`, datos si es mutuo | — |
| `CMSG_GROUP_INVITE` | cliente → servidor | `in_world` | `name` | R13-R15 |
| `SMSG_GROUP_INVITE` | servidor → cliente | — | `inviter_name`, `expires_in_s` | — |
| `CMSG_GROUP_ACCEPT` | cliente → servidor | `in_world` | — | Hay invitación pendiente no caducada; el grupo sigue existiendo y tiene sitio |
| `CMSG_GROUP_DECLINE` | cliente → servidor | `in_world` | — | Hay invitación pendiente |
| `CMSG_GROUP_UNINVITE` | cliente → servidor | `in_world` | `char_guid` | Es líder (o ayudante en banda, y el objetivo no es líder ni ayudante); el objetivo es miembro |
| `CMSG_GROUP_SET_LEADER` | cliente → servidor | `in_world` | `char_guid` | Es líder; el objetivo es miembro conectado |
| `CMSG_GROUP_LEAVE` | cliente → servidor | `in_world` | — | Está en un grupo |
| `CMSG_GROUP_SET_LOOT` | cliente → servidor | `in_world` | `method`, `threshold`, `master_guid` | Es líder; valores válidos; el maestro es miembro |
| `CMSG_GROUP_CONVERT_RAID` | cliente → servidor | `in_world` | — | Es líder; bandas activadas |
| `CMSG_GROUP_SET_SUBGROUP` | cliente → servidor | `in_world` | `char_guid`, `subgroup` | Banda; líder o ayudante; subgrupo con sitio |
| `CMSG_GROUP_SET_ASSISTANT` | cliente → servidor | `in_world` | `char_guid`, `enabled` | Banda; líder |
| `SMSG_GROUP_LIST` | servidor → cliente | — | Tipo, líder, miembros, subgrupos, modo de botín | — |
| `SMSG_PARTY_MEMBER_STATS` | servidor → cliente | — | Por miembro: vida, energía, nivel, zona, posición si mismo mapa | — |
| `SMSG_PARTY_COMMAND_RESULT` | servidor → cliente | — | `command` (`invite`, `uninvite`, `leave`, `leader`, `loot`…), `result` (`ok`, `not_available`, `already_in_group`, `group_full`, `not_leader`, `invite_pending`, `throttled`), `name` | — |
| `CMSG_PETITION_BUY` | cliente → servidor | `in_world` | `npc_guid`, `guild_name` | Junto al pregonero (≤ 3 casillas); nivel ≥ 10; sin hermandad; moneda suficiente (transacción); R29; nombre libre y no reservado |
| `CMSG_PETITION_OFFER` | cliente → servidor | `in_world` | `petition_id`, `target_guid` | Dueño de la carta; objetivo a ≤ 5 casillas |
| `CMSG_PETITION_SIGN` | cliente → servidor | `in_world` | `petition_id` | R27, R28; misma facción; sin hermandad; cuenta distinta |
| `CMSG_PETITION_TURN_IN` | cliente → servidor | `in_world` | `petition_id`, `npc_guid` | Dueño; 4 firmas válidas en ese momento; nombre aún libre; crea todo en una transacción |
| `SMSG_PETITION_RESULT` | servidor → cliente | — | `result`, `signatures` | — |
| `CMSG_GUILD_INVITE` | cliente → servidor | `in_world` | `name` | Permiso `invite`; R32; hermandad no llena (R30); ritmo 10 por minuto |
| `SMSG_GUILD_INVITE` | servidor → cliente | — | `inviter_name`, `guild_name` | — |
| `CMSG_GUILD_ACCEPT` / `CMSG_GUILD_DECLINE` | cliente → servidor | `in_world` | — | Invitación pendiente no caducada; R34 |
| `CMSG_GUILD_ROSTER` | cliente → servidor | `in_world` | — | Es miembro; R40 |
| `SMSG_GUILD_ROSTER` | servidor → cliente | — | Rangos, miembros, MOTD, info; notas de oficial solo con permiso | — |
| `CMSG_GUILD_PROMOTE` / `CMSG_GUILD_DEMOTE` | cliente → servidor | `in_world` | `char_guid` | Permiso; R31 |
| `CMSG_GUILD_REMOVE` | cliente → servidor | `in_world` | `char_guid` | Permiso `remove`; objetivo de rango inferior |
| `CMSG_GUILD_LEAVE` | cliente → servidor | `in_world` | — | No es Maestre (R34) |
| `CMSG_GUILD_SET_LEADER` | cliente → servidor | `in_world` | `char_guid` | Es Maestre; objetivo miembro |
| `CMSG_GUILD_CLAIM_LEADER` | cliente → servidor | `in_world` | — | R36 |
| `CMSG_GUILD_DISBAND` | cliente → servidor | `in_world` | `confirm_name` | Es Maestre; el nombre coincide |
| `CMSG_GUILD_SET_MOTD` / `CMSG_GUILD_SET_INFO` | cliente → servidor | `in_world` | `text` | Permiso; longitud; filtro (R38); ritmo 1 cada 10 s |
| `CMSG_GUILD_SET_NOTE` | cliente → servidor | `in_world` | `char_guid`, `kind` (`public`, `officer`), `text` | Permiso según R39; filtro |
| `CMSG_GUILD_RANK_EDIT` | cliente → servidor | `in_world` | `rank_id`, `name`, `rights` | Permiso `manage_ranks`; rango inferior al propio; no puede dar bits que él no tiene; nombre filtrado |
| `CMSG_GUILD_RANK_ADD` / `CMSG_GUILD_RANK_DEL` | cliente → servidor | `in_world` | `name` / `rank_id` | `manage_ranks`; R30; borrar solo el último rango y sin miembros |
| `CMSG_GUILD_EVENT_LOG` | cliente → servidor | `in_world` | — | Es miembro; ritmo 1 cada 10 s |
| `SMSG_GUILD_EVENT` | servidor → cliente | — | `event` (`joined`, `left`, `removed`, `promoted`, `demoted`, `leader`, `motd`, `disbanded`, `online`, `offline`), nombres, rango | — |
| `SMSG_GUILD_COMMAND_RESULT` | servidor → cliente | — | `command`, `result` (`ok`, `no_permission`, `not_available`, `already_in_guild`, `guild_full`, `rank_too_high`, `name_invalid`, `name_taken`, `cooldown`, `throttled`), `name` | — |

## Reglas de autoridad y anti-trampas
- **Facción, rango y permisos siempre del servidor.** El cliente nunca envía su rango ni sus permisos; se leen de la memoria del servidor en cada acción.
- **Escalada de permisos:** nadie puede dar a un rango bits que no tiene, ni editar su rango o uno superior, ni ascender a alguien a su propio rango (R31).
- **Firmas falsas:** las firmas deben ser de cuentas distintas del fundador y entre sí (R27-R28). Un mismo jugador con varias cuentas puede saltárselo; se detecta en moderación (firmas de cuentas creadas el mismo día) y se acepta el riesgo por ser solo un nombre.
- **Fuga de información:** respuestas iguales para «no existe», «desconectado», «otra facción» e «ignorado» (R2, R13, R32). La zona y el nivel solo con amistad mutua (R5).
- **Acoso con invitaciones:** límite de invitaciones (R15), una invitación pendiente a la vez (R14), ignorar bloquea invitaciones (R10).
- **Saltos entre hermandades** (para espiar canales de oficiales o vaciar un banco): espera de 24 horas (R34); el banco tendrá límites diarios por rango.
- **Botín:** las tiradas y el reparto los hace el servidor (R20); el maestro despojador solo puede dar objetos a miembros con derecho a ese botín.
- **Experiencia compartida a distancia:** el servidor mide la distancia con sus posiciones (R21); estar en grupo con alguien lejos no da experiencia.
- **Nombres ofensivos:** filtro al crear y cambio forzado por GM (R42).
- **Concurrencia:** aceptar una invitación cuando el grupo se ha llenado o disuelto en el mismo tick se resuelve en el hilo del servidor que gestiona grupos, con una sola fuente de verdad; nunca dos grupos para un personaje (`group_member.character_guid` único).

## Observabilidad
Sin nombres de personajes ni de hermandades, sin textos (notas, MOTD), sin IP.

**Eventos anchos:**
- `social.contact_changed`: `action` (`add_friend`, `del_friend`, `add_ignore`, `del_ignore`), `result`, `mutual` bool.
- `group.invite`: `result`, `group_size_before`.
- `group.changed`: `action` (`created`, `joined`, `left`, `kicked`, `leader_changed`, `disbanded`, `converted_raid`), `group_size`, `group_type`.
- `guild.action`: `action`, `result`, `guild_size_bucket` (1-10, 11-50, 51-250).
- `guild.created` / `guild.disbanded`: `members`, `age_days`.

**Métricas:**
- Indicadores: `groups_active{type}`, `guilds_total`, `players_in_group_ratio`, `players_in_guild_ratio`.
- Histogramas: `group_lifetime_minutes`, `guild_size`.
- Contadores: `social_ignores_total` (una subida brusca puede indicar un acosador), `group_invites_total{result}`, `guild_actions_total{action,result}`.

## Casos de prueba
**Normales**
1. A y B se añaden mutuamente: A ve conectarse a B con zona y nivel. Si solo A añade a B, A ve a B como «desconocido».
2. B activa aparecer desconectado: A deja de verle conectado.
3. A invita a B al grupo, B acepta: se crea el grupo con A de líder. Invita a C, D y E: grupo de 5. La sexta invitación da `group_full`.
4. El líder sale: el liderazgo pasa al miembro más antiguo. Quedan dos y uno sale: el grupo se disuelve.
5. El servidor se reinicia: el grupo sigue existiendo con los mismos miembros y líder.
6. Muerte de una criatura con un miembro a 30 casillas y otro a 50: solo el de 30 recibe parte de la experiencia.
7. Fundación: carta comprada, 4 firmas válidas, entrega: hermandad creada con 5 miembros, rangos por defecto y el fundador como Maestre.
8. Un Oficial asciende a un Aspirante a Veterano. Un Oficial expulsa a un Miembro.

**Límites**
9. Amigo número 50 se acepta; el 51 da `list_full`.
10. Invitación de grupo a los 59 s se acepta; a los 61 s ha caducado.
11. Undécima invitación de grupo en un minuto: `throttled`.
12. Hermandad con 250 miembros: la siguiente invitación da `guild_full`.
13. Personaje que salió hace 23 h no puede aceptar otra hermandad; a las 24 h sí.
14. MOTD de 128 caracteres se acepta; 129 no.

**Abusos**
15. Añadir de amigo a un personaje de la otra facción y a uno inexistente: misma respuesta `not_found`.
16. Invitar a grupo a alguien que te ignora, a uno desconectado y a uno de la otra facción: misma respuesta `not_available`.
17. Un Oficial intenta ascender a alguien a Oficial (su propio rango): `rank_too_high`. Intenta darse `manage_ranks` editando su rango: rechazado.
18. Un cliente modificado envía `CMSG_GUILD_REMOVE` sin permiso: `no_permission` y evento `guild.action` con `result=no_permission`.
19. Firma de una carta desde un personaje de la misma cuenta que el fundador: rechazada. Dos firmas de la misma cuenta: la segunda rechazada.
20. Dos jugadores aceptan a la vez la última plaza de un grupo de 4: solo uno entra; el otro recibe `group_full`.
21. El Maestre intenta salir sin pasar el liderazgo: rechazado. Lleva 90 días sin conectarse: un Oficial activo lo reclama y queda en el registro.

## Preguntas abiertas
1. ~~**Nombre en el juego**~~: decidido, **hermandad** (C6). Falta unificar `idea.md`.
2. **Estado de conexión solo con amistad mutua:** es un cambio respecto a WoW pensado para proteger a menores. ¿Lo confirmas?
3. **Tamaño de banda:** propongo 20 (4 × 5). ¿O 40 como en WoW clásico, o 10?
4. **Fundar una hermandad:** ¿4 firmas, nivel 10 y qué precio? ¿Hace falta ser de nivel mínimo para firmar?
5. **Tamaño máximo de hermandad:** ¿250? Con una comunidad pequeña quizá haya una o dos hermandades enormes por facción; ¿preferimos limitar más para que haya varias?
6. **Grupo y Brechas:** ¿el grupo debe dar alguna ventaja en la batalla (por ejemplo, un pequeño bonus por ir juntos) o solo comodidad?
7. **Banco de hermandad:** ¿se quiere de verdad? Es fuente clásica de dramas y robos entre miembros; si se hace, ¿con límites diarios por defecto bajos?
8. **¿Hermandades con requisitos de edad?** Por ejemplo, que las cuentas protegidas solo puedan entrar en hermandades marcadas como «para todos». Es más protección pero más complejidad.

## Fuentes
- [AzerothCore wiki: character_social (amigos, ignorados, máximo 50, nota de 48)](https://www.azerothcore.org/wiki/character_social)
- [AzerothCore wiki: guild](https://www.azerothcore.org/wiki/guild)
- [AzerothCore wiki: guild_rank (derechos GR_RIGHT_*)](https://azerothcore.org/wiki/guild_rank)
- [AzerothCore wiki: guild_member](https://azerothcore.org/wiki/guild_member)
- [AzerothCore wiki: guild_member_withdraw (límites del banco)](https://azerothcore.org/wiki/guild_member_withdraw)
- [AzerothCore wiki: group_member](https://azerothcore.org/wiki/group_member)
- [wow_messages (gtker): SMSG_GROUP_INVITE](https://gtker.github.io/wow_messages/docs/smsg_group_invite.html)
- [TrinityCore: PartyCommandResult (comando, resultado, nombre)](https://trinitycore.net/dd/d23/classworldpackets_1_1party_1_1partycommandresult)
- [AzerothCore doxygen: Guild::Member](https://www.azerothcore.org/doxygen/d2/d93/classGuild_1_1Member.html)
- [Blizzard Support: no se puede invitar a otros jugadores al grupo](https://us.support.blizzard.com/en/article/346915)
