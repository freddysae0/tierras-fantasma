# Cliente: interfaz de la v0.1 (C5)
Fase C5 de [`docs/arquitectura/cliente.md`](../../docs/arquitectura/cliente.md): design system con tokens, marcos de jugador y objetivo, minimapa, errores, barra de experiencia, chat, ventana de las Brechas, hoja de personaje, opciones con teclas configurables y menú. Contra el servidor simulado, con los mensajes de las specs 03 (atributos), 04 (experiencia), 14 (chat) y 18 (Brechas). Fuera de alcance: inventario y bolsas (necesitan objetos, 09-10), habilidades en la barra de acción (06), mapa grande (17).
Rama: feature/esqueleto-del-cliente · Runner de tests: `tools/client.ps1 test`

## Specs
S1. Protocolo de 03, 04, 14 y 18 en `opcodes.json` con los campos de sus tablas (salud, recurso, atributos, experiencia, subida de nivel, chat, restricciones, reportes, avisos del servidor, ciclo de batalla, elección, aviso de campana, resultado y crónica).
S2. Design system: `ui/theme/tokens.json` (colores, tamaños) → `UiTheme.build()`, aplicado a todas las pantallas; los marcos leen colores y tamaños por nombre.
S3. HUD con la disposición de `cliente.md`; `Tab` y clic eligen objetivo; `Esc` cierra ventanas, quita el objetivo o abre el menú; mientras se escribe no se mueve el personaje.
S4. Chat: comandos /s /y /e /w /r /1 /f, tipo pegajoso, pestañas General / Facción / Sistema, colores por tipo, susurrar y reportar desde el nombre, errores del servidor en rojo.
S5. Brechas: cuenta atrás desde la hora de la campana que manda el servidor, Brechas del frente con dueño y estimación propia, Atacar / Defender solo donde el servidor lo permite, anular, avisos, resultado y crónica.
S6. Opciones: pantalla completa, volúmenes (buses Master, Music, SFX) y teclas configurables guardadas en `settings.cfg`.

## Tasks
- T1 | S1 | principal: opcodes y enums | hecho | commit: (ver git log)
- T2 | S2-S6 | principal: tokens, UnitState, ChatController, BattleController, marcos y ventanas, mock | hecho | commit: (ver git log)
- T3 | — | inventario y bolsas cuando existan las specs 09-10 en el servidor | pendiente | commit: —

## Log
L1. Continuación de las peticiones de trabajo autónomo (ver `cliente-mundo-y-movimiento.md`, L1).
L2. Decisiones del principal: ids de canal por el orden de `chat_channel_template` en 14 (1 general, 2 comercio, 3 defensa, 4 buscar grupo, 5 facción); `CHAT_WHISPER_INFORM` y `CHAT_SYSTEM` añadidos a `ChatType` para el eco del susurro y los avisos; `can_attack` / `can_defend` en cada Brecha para que el cliente no repita R6-R7; recurso de clase por la tabla de 03.
L3. Pruebas observadas: 95 tests en verde; captura del mundo con marcos, minimapa, cuenta atrás de la campana, chat con respuesta de otro jugador, ventana de las Brechas y barra de experiencia.
