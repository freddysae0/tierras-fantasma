# Hermandades, fama y privacidad en el cliente
El jugador puede usar lo que el servidor ya sabe hacer: hermandades (15), títulos, clasificaciones y estadísticas (20), privacidad, canales de chat y facción vigilada. No entra: notas de miembro, banco de hermandad, carta con firmas ni canal de oficiales (el servidor no los tiene).
Rama: claude/inspiring-zhukovsky-b62db0 (sale de jc/integracion) · Runner de tests: `tools/turno.ps1 tools/client.ps1 test` y `tools/turno.ps1 tools/server.ps1 test`

## Specs
S1. «Hermandades: crear, invitar, aceptar o rechazar, lista de miembros, rangos, ascender, degradar, expulsar, mensaje del día, ceder el mando y salir».
    Aceptación: cada acción se hace desde la ventana de hermandad y solo se ofrece a quien el servidor se la permite; expulsar, ceder el mando y salir preguntan antes. Comprobación: `test_guild.gd` y S7.
S2. «elegir título (`CMSG_SET_TITLE`), clasificaciones (`CMSG_LEADERBOARD_QUERY`) y estadísticas (`CMSG_STATISTICS_QUERY`)».
    Aceptación: una ventana con pestañas; el título elegido se lee sobre el personaje, también para quien llega después. Comprobación: `test_fame.gd`, `s20_messages_*` y S7.
S3. «Privacidad, aparecer desconectado, permiso para salir en la crónica».
    Aceptación: las casillas enseñan siempre lo que tiene guardado el servidor, también al volver a entrar. Comprobación: `test_fame.gd`, tests de 15 y 18, y S7.
S4. «canales de chat».
    Aceptación: se entra y se sale de cada canal y se escribe en Comercio, Buscar grupo, el grupo y la hermandad con su comando. Comprobación: `test_guild.gd`, `test_fame.gd` y S7.
S5. «facción vigilada».
    Aceptación: se ve la reputación con cada facción conocida y una se puede vigilar; su barra se ve en el HUD y sigue ahí al volver a entrar. Comprobación: `test_fame.gd` y S7.
S6. «Usa el estilo de ventanas cartoon de `feature/interfaz-viva`» y «Textos en español, fuera del código».
    Aceptación: `GameWindow` y `UiKit`, textos en `es.json`, y ninguna ventana con texto cortado. Comprobación: `UiAudit` en los tests y capturas.
S7. «cada acción funciona contra el servidor real con dos clientes (no solo con `--mock`), tests del cliente y del servidor en verde, y capturas de cada ventana sin texto cortado».
    Comprobación: dos clientes con sus servidores aislados (`tools/jugar.ps1 -Social`), las dos baterías y las capturas.
S8. Observabilidad: el servidor ya registra cada orden de hermandad, título y privacidad; lo que se añade son mensajes de estado, sin eventos nuevos. Ningún dato personal en los logs.

## Tasks
- T1 | S2-S3 | Servidor: decir al entrar si aparecemos desconectados y si salimos en la crónica, y el título de quien aparece · principal | pendiente | commit: —
- T2 | S1, S6 | Hermandad: estado, ventana, invitación y textos · principal | pendiente | commit: —
- T3 | S2, S6 | Títulos, clasificaciones y estadísticas · principal | pendiente | commit: —
- T4 | S3-S6 | Privacidad, canales, comandos de chat y facción vigilada · principal | pendiente | commit: —
- T5 | S7 | Prueba con dos clientes contra el servidor real · principal | pendiente | commit: —
- T6 | S1-S7 | Verificación independiente del protocolo · verificador | pendiente | commit: —
- T7 | S7 | Capturas, baterías y documentación · principal | pendiente | commit: —

## Log
L1. Petición original (la encarga la sesión «Completitud del RPGMMO»), palabra por palabra: "Haz que el cliente de Godot use lo que el servidor ya sabe hacer y el jugador no puede tocar. Los opcodes están en `client/net/opcodes.gd` y `shared/protocol/opcodes/`, pero ninguna pantalla los envía: Hermandades (…): crear, invitar, aceptar o rechazar, lista de miembros, rangos, ascender, degradar, expulsar, mensaje del día, ceder el mando y salir. Sistema 20 (`s20_progression`): elegir título (`CMSG_SET_TITLE`), clasificaciones (`CMSG_LEADERBOARD_QUERY`) y estadísticas (`CMSG_STATISTICS_QUERY`). Privacidad, aparecer desconectado, permiso para salir en la crónica, canales de chat y facción vigilada. (…) Hecho = cada acción funciona contra el servidor real con dos clientes (no solo con `--mock`), tests del cliente y del servidor en verde, y capturas de cada ventana sin texto cortado. Pregunta antes de abrir el juego en una ventana. Commits pequeños; sin push ni PR."
L2. Comprobado con git: ninguna otra rama envía estos opcodes.
L3. Hueco del servidor: guarda «aparecer desconectado» y el permiso de la crónica, pero nunca le dice al cliente cómo están, así que las casillas mentirían al volver a entrar. Se añaden `SMSG_APPEAR_OFFLINE` (0x0F08) y `SMSG_CHRONICLE_OPT_IN` (0x120C). No cambian ningún mensaje que ya exista.
L4. Hueco del servidor: el título solo se anunciaba al cambiarlo; quien llegaba después no lo veía (R12 de 20). Se manda también cuando alguien aparece.
L5. Los textos mezclaban «orden», «gremio» y «hermandad». Se usa «hermandad» (decisión C6).
