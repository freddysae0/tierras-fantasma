# Sistema 15 · Social, grupos y hermandades
Implementa `ISocial` (`server/src/game/core/contracts/s15_social.hpp`) en `server/src/game/systems/s15_social/`: amigos, ignorados, grupos de 5 y hermandades básicas (crear con coste, rangos con permisos, invitar, expulsar, ascender, degradar, mensaje del día, salir). Spec: [`docs/sistemas/15-social-grupos-y-hermandades.md`](../../docs/sistemas/15-social-grupos-y-hermandades.md).
Fuera: bandas, carta de fundación con firmas, banco, notas e información de hermandad, registro de la hermandad, reclamar el liderazgo inactivo, disolver con confirmación, nombres reservados, `SMSG_PARTY_MEMBER_STATS`, Brechas en grupo.
Rama: la del worktree (a partir de `feature/esqueleto-del-servidor`) · Runner de tests: `powershell -ExecutionPolicy Bypass -File tools/server.ps1 test`; solo este sistema: `server/build/bin/tf_tests.exe social`.

## Specs
S1. Opcodes en `shared/protocol/opcodes/15-social.json` (0x0F00-0x0FFF): "CMSG_ADD_FRIEND/DEL_FRIEND, SMSG_FRIEND_LIST, SMSG_FRIEND_STATUS, CMSG_ADD_IGNORE/DEL_IGNORE, CMSG_GROUP_INVITE, SMSG_GROUP_INVITE, CMSG_GROUP_ACCEPT/DECLINE, CMSG_GROUP_UNINVITE, CMSG_GROUP_SET_LEADER, SMSG_GROUP_LIST, CMSG_GUILD_CREATE, CMSG_GUILD_INVITE, SMSG_GUILD_INVITE, CMSG_GUILD_ACCEPT, CMSG_GUILD_ROSTER, SMSG_GUILD_ROSTER, CMSG_GUILD_LEAVE/REMOVE/MOTD/RANKS y SMSG_SOCIAL_RESULT (enum)".
    Aceptación: `gen.py --check` limpio y el test de protocolo en verde. Comprobación: `tf_tests.exe protocol`.
S2. "Lista de amigos: con límite; conexión visible solo si los dos se tienen añadidos (protección de menores); solo de la misma facción." (spec R1, R2, R4, R5, R7, R9, R11; R6 aparecer desconectado).
    Aceptación: el amigo 51 da `list_full`; otra facción e inexistente dan el mismo `not_found`; uno mismo y la propia cuenta dan `self`; con amistad no mutua no hay estado; al conectarse se avisa solo a amigos mutuos. Comprobación: `tf_tests.exe social_friend`.
S3. "Lista de ignorados." (R1, R3, R4, R9, R10).
    Aceptación: se puede ignorar a la otra facción; ignorar quita de amigos; `is_ignoring` lo refleja. Comprobación: `tf_tests.exe social_ignore`.
S4. "Grupos de hasta 5: invitar, aceptar, declinar, expulsar, líder y modo de botín." (R12-R18, R20 solo el modo y el umbral).
    Aceptación: casos de prueba 3, 4, 10, 11, 16 y 20 de la spec. Comprobación: `tf_tests.exe social_group`.
S5. "Hermandades: decide el nombre en la spec (decisión C6) [...] Crear con coste (IMoney), rangos con permisos, invitar, expulsar, mensaje del día y abandonar. Sin cruzar facciones." (R29-R34, R35, R38 mensaje del día, R40 lista).
    Aceptación: casos 8, 12, 13, 14, 17 y 18 de la spec, más crear con coste y nombre único. Comprobación: `tf_tests.exe social_guild`.
S6. "Persistencia: amigos e ignorados por personaje (CharacterPart). Las hermandades van en tablas propias que no son de un solo personaje: cárgalas al arrancar y guarda con world.characters_db().post." Los grupos también (R19).
    Aceptación: guardar y cargar un personaje conserva sus listas; un mundo nuevo sobre la misma base recupera grupos y hermandades. Comprobación: `tf_tests.exe social_persist`.
S7. "Publica GroupChanged." y "Comprueba que los nombres de jugador existen con world.find_player_by_name, o con la base de datos si está desconectado."
    Aceptación: crear, unirse, salir y disolver publican `GroupChanged`; añadir de amigo a un desconectado funciona. Comprobación: tests de S2 y S4.
S8. Observabilidad: eventos `social.contact_changed`, `group.invite`, `group.changed`, `guild.action`, `guild.created` (sin nombres ni textos) y contadores `social_ignores_total`, `group_invites_total.<result>`, `guild_actions_total.<action>.<result>`.
    Aceptación: el contador `guild_actions_total.remove.no_permission` sube con el caso 18. Comprobación: `tf_tests.exe social_guild`.

## Tasks
- T1 | S1 | Opcodes y enums en `15-social.json`, regenerar | principal | hecho | commit: ver Log
- T2 | S2-S3, S7 | Amigos e ignorados, aparecer desconectado, avisos de conexión | principal | hecho | commit: ver Log
- T3 | S4, S7 | Grupos: invitaciones, aceptar, declinar, expulsar, salir, líder, botín | principal | hecho | commit: ver Log
- T4 | S5 | Hermandades: crear, rangos, invitar, aceptar, expulsar, ascender, degradar, líder, MOTD, salir, lista | principal | hecho | commit: ver Log
- T5 | S6 | Persistencia: CharacterPart de contactos; tablas de grupos y hermandades cargadas al arrancar | principal | hecho | commit: ver Log
- T6 | S8 | Logs y métricas; spec actualizada a "implementado (v0.1)" | principal | hecho | commit: ver Log

## Cambios fuera de mi sistema
- `server/src/game/core/contracts/s15_social.hpp`: métodos añadidos al final (`group_leader`, `group_loot_method`, `group_loot_threshold`, `group_master_looter`, `guild_rights`, `appears_offline`), no puros y con valor por defecto para que el `FakeSocial` de 18 (y los que haga 14) sigan compilando. Ninguno cambiado ni borrado. `are_friends` queda documentado como amistad **mutua**.
- `docs/sistemas/15-social-grupos-y-hermandades.md`: decisiones de implementación y estado.

## Peticiones al cliente
- Opcodes nuevos de 0x0F00-0x0FFF (ver `shared/protocol/opcodes/15-social.json`): ventana de amigos e ignorados, invitación de grupo (aceptar o declinar, caduca en 60 s), marcos de grupo con `SMSG_GROUP_LIST`, ventana de hermandad con `SMSG_GUILD_ROSTER`, y mostrar `SMSG_SOCIAL_RESULT` como mensaje de error o aviso (textos en español en el cliente, por código de resultado).
- El nombre en el juego es **hermandad** (decisión C6). `docs/diseno/idea.md` aún dice «órdenes (gremios)»: el coordinador debe unificarlo.

## Log
L1. Petición original, palabra por palabra (parte del sistema): "=== TU SISTEMA: 15 · Social, grupos y hermandades (docs/sistemas/15-social-grupos-y-hermandades.md), carpeta s15_social === Implementa ISocial (contracts/s15_social.hpp). Implementa lo que la spec marque como v0.1; lo marcado v0.2, como los grupos, solo si es razonable, y documéntalo. **Funciones:** - **Lista de amigos:** con límite; conexión visible solo si los dos se tienen añadidos (protección de menores); solo de la misma facción. - **Lista de ignorados.** - **Grupos de hasta 5:** invitar, aceptar, declinar, expulsar, líder y modo de botín. - **Hermandades:** decide el nombre en la spec (decisión C6: "hermandad" u "orden"; elige uno y unifica en tu spec). Crear con coste (IMoney), rangos con permisos, invitar, expulsar, mensaje del día y abandonar. Sin cruzar facciones. **Persistencia:** amigos e ignorados por personaje (CharacterPart). Las hermandades van en tablas propias que no son de un solo personaje: cárgalas al arrancar y guarda con world.characters_db().post. **Integración:** - Publica GroupChanged. - Comprueba que los nombres de jugador existen con world.find_player_by_name, o con la base de datos si está desconectado. **Opcodes** en shared/protocol/opcodes/15-social.json (0x0F00-0x0FFF): CMSG_ADD_FRIEND/DEL_FRIEND, SMSG_FRIEND_LIST, SMSG_FRIEND_STATUS, CMSG_ADD_IGNORE/DEL_IGNORE, CMSG_GROUP_INVITE, SMSG_GROUP_INVITE, CMSG_GROUP_ACCEPT/DECLINE, CMSG_GROUP_UNINVITE, CMSG_GROUP_SET_LEADER, SMSG_GROUP_LIST, CMSG_GUILD_CREATE, CMSG_GUILD_INVITE, SMSG_GUILD_INVITE, CMSG_GUILD_ACCEPT, CMSG_GUILD_ROSTER, SMSG_GUILD_ROSTER, CMSG_GUILD_LEAVE/REMOVE/MOTD/RANKS y SMSG_SOCIAL_RESULT (enum)."
L2. Decisión C6: el nombre es **hermandad** (lo usan la spec, la petición y los opcodes `GUILD`). Se unifica en la spec.
L3. Decisión: la hermandad se crea directamente con `CMSG_GUILD_CREATE` pagando con `IMoney` (petición: "Crear con coste (IMoney)"); la carta con 4 firmas (R27-R28) queda para más adelante. Nivel mínimo y coste configurables (`Social.Guild.CreateLevel = 10`, `Social.Guild.CreateCost = 1000` cobres). Sin `IMoney` instalado y con coste mayor que 0, se rechaza (`not_available`).
L4. Decisión: la facción de un personaje desconectado sale de `characters.faction` (columna que añade 02). Los tests rellenan esa columna, porque el arnés no lo hace.
L5. Decisión: los contactos se escriben en la base en cada cambio (como `character_social` en WoW) y además en cada guardado del personaje (CharacterPart). La amistad mutua con un desconectado se calcula al cargar y se actualiza cuando el otro sale del mundo.
L6. Decisión: el filtro del chat (R8, R9 de la spec, nota y MOTD) no existe en el contrato `IChat`; solo se valida la longitud. Pendiente para cuando 14 exponga un filtro.
L7. Rebase sobre `feature/esqueleto-del-servidor` (con 01-11, 13, 18, 21, 22 y 24); conflictos solo en los archivos generados de opcodes, regenerados con `gen.py`.
L8. Decisión: los grupos van en `social_group` y `social_group_member` (`groups` es palabra reservada de SQL). Spec actualizada.
