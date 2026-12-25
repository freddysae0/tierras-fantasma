# Interfaz viva (HUD)
El HUD del juego con el estilo cartoon del mundo y la dirección «los márgenes están vivos». Quedan fuera las ventanas (Brechas, mochila, crear personaje…): solo heredan colores y letras. Tampoco entra redibujar los iconos de las otras nueve clases.
Rama: feature/interfaz-viva · Runner de tests: `tools/client.ps1 test`

## Specs
S1. «súper aburrido y podría tener detalles, guiños, y igualmente con el diseño de cartoon»: el HUD usa la tinta, los colores y las formas del mundo.
    Aceptación: marcos, barras, minimapa, chat, mensajes y accesos vestidos, sin colores ni tamaños escritos a mano. Comprobación: `test_interface.gd` y capturas.
S2. Cada guiño dice algo útil: sudor = poca salud, párpado = en espera, campana = lo que falta, caracol = experiencia, humor = salud del objetivo.
    Aceptación: el estado sale de los datos del servidor. Comprobación: `test_living_hud.gd`.
S3. Nada tapa a nada: ni nombres, ni mensajes, ni la ventana de muerte, ni las piezas de jc/interfaz (misiones, jefe, grupo).
    Comprobación: `test_interface.gd`, `test_notices.gd`, `test_slot_icons.gd`, `test_quest_guide.gd`, `test_bosses.gd`.
S4. Las fuentes son OFL, con su licencia y sus autores en los créditos del juego.
    Comprobación: `test_living_hud.gd`.
S5. Observabilidad: es dibujo del cliente, no añade eventos. Se vigila con los que hay (`client.shot_saved`, `ui.screen_changed`).

## Tasks
- T1 | S1 | Tokens, fuentes, `Ink` y dibujos SVG · principal | hecho | commit: —
- T2 | S1-S3 | Marcos, barra, camino, campana, minimapa, conejo y accesos · principal | hecho | commit: —
- T3 | S2-S4 | Tests nuevos y los que cambian de contrato · principal | en curso | commit: —
- T4 | S1 | Documentación y créditos · principal | hecho | commit: —

## Log
L1. Petición original, palabra por palabra: "Monta el HUD".
L2. Viene del concepto (maqueta 1, «Los márgenes están vivos») de esta otra petición: "Quisiera que tú te dediques a plantear el diseño de concepto de la UI. Ya que como hasta ahora es súper aburrido y podría tener detalles, guiños, y igualmente con el diseño de cartoon que está SE llevando ahora."
L3. Decisión de la persona: se acepta la licencia OFL en las fuentes. Cambia la norma 8 de `AGENTS.md`.
L4. La rama sale de `feature/estilo-cartoon` y junta `jc/interfaz` (c5bc3d3), para vestir también sus piezas en vez de duplicarlas.
L5. Contratos que cambian: el texto de la experiencia va dentro del camino (antes, encima de la barra) y el camino queda fuera del panel de la barra de acciones.
