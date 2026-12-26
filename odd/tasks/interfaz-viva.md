# Interfaz viva (HUD y ventanas)
El HUD y las ventanas del juego con el estilo cartoon del mundo y la dirección «los márgenes están vivos». No entra redibujar los iconos de las otras nueve clases.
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
S6. «Sigue con las ventanas»: Brechas, mochila y crear personaje como en sus maquetas, y el resto con el mismo marco.
S7. «Sigue con esas tres»: entrada, lista de reinos y selección de personaje con el mismo estilo, sin cambiar lo que hacen.
    Aceptación: todas de pergamino, legibles, dentro de la pantalla y sin cambiar lo que se puede hacer. Comprobación: `test_sack_and_sheet.gd`, `test_breach_book.gd`, `test_character_create_screen.gd`, `test_big_button.gd`, `test_interface.gd` y capturas.
S8. «Kawaii, pero para adultos»: en los menús cada raza tiene su retrato, con personalidad, y todo lo que se elige del aspecto se ve en él. La entrada y los reinos cambian la ballena por San Borondón.
    Aceptación: los retratos cambian con cada opción de cada raza. Comprobación: `test_portraits.gd` y capturas.

## Tasks
- T1 | S1, S4 | Tokens, fuentes, `Ink` y dibujos SVG · principal | hecho | commit: 6a0553b, 5df3737
- T2 | S1-S3 | Marcos, barra, camino, campana, minimapa, conejo y accesos · principal | hecho | commit: 5df3737
- T3 | S2-S4 | Tests nuevos y los que cambian de contrato · principal | hecho | commit: 5df3737
- T4 | S1 | Documentación y créditos · principal | hecho | commit: 6a0553b, 5df3737
- T5 | S6 | Marco de pergamino, sello y letra en tinta · principal | hecho | commit: 64eb3f5
- T6 | S6 | Libro de las Brechas · principal | hecho | commit: f04b09a
- T7 | S6 | Saco y ficha de personaje · principal | hecho | commit: 98f0adc
- T8 | S6 | Crear personaje y botón grande · subagente en su worktree | hecho | commit: 42ccf0f, 50d2956
- T9 | S7 | Entrada, reinos, selección de personaje y diálogos de pergamino · principal | hecho | tests: `test_menu_screens.gd` | commit: a19ef3a
- T10 | S8 | Retratos de las ocho razas y puerto de San Borondón · principal | hecho | tests: `test_portraits.gd`, `test_menu_screens.gd` | commit: d716223
- T11 | S8 | Retratos en el marco de vida y maná, la ficha y el libro de Brechas · principal | hecho | tests: `test_characters_on_screen.gd`, `test_portraits.gd`

## Log
L1. Petición original, palabra por palabra: "Monta el HUD".
L2. Viene del concepto (maqueta 1, «Los márgenes están vivos») de esta otra petición: "Quisiera que tú te dediques a plantear el diseño de concepto de la UI. Ya que como hasta ahora es súper aburrido y podría tener detalles, guiños, y igualmente con el diseño de cartoon que está SE llevando ahora."
L3. Decisión de la persona: se acepta la licencia OFL en las fuentes. Cambia la norma 8 de `AGENTS.md`.
L4. La rama sale de `feature/estilo-cartoon` y junta `jc/interfaz` (c5bc3d3), para vestir también sus piezas en vez de duplicarlas.
L5. Contratos que cambian: el texto de la experiencia va dentro del camino (antes, encima de la barra) y el camino queda fuera del panel de la barra de acciones.
L6. Al juntar las dos ramas fallaban tests de avisos, orilla, cuerpo y golpes que no contaban con la cámara inclinada ni con los muñecos: ajustados. Comprobado en una copia de la fusión sin este trabajo que notices, puppets y shore ya fallaban.
L7. Fallo encontrado y corregido (4672318): un muñeco que pedía pose dos veces en el mismo fotograma se dibujaba en dos hilos a la vez y cerraba el juego.
L8. Los mensajes apilados pasan de tres a dos: los carteles son más altos y con tres empujaban los números de daño a más de 100 píxeles de su dueño.
L9. Batería completa (486 tests, antes del último arreglo del muñeco): 484 pasan, 1 pendiente que ya lo estaba y `test_city_loading` (mide tiempos) falló con dos baterías a la vez; solo, pasa. Tras el arreglo se repitieron los 77 de muñecos, HUD y personajes: pasan.
L10. Queda por hacer: ventanas y menús con la misma dirección, y redibujar los iconos de las otras nueve clases.
L11. ece502b dejó invisibles a las criaturas (heredan de los personajes, y no llevan ropa). Los tests no lo vieron; salió en las capturas de `hud_review`, que ahora enseña también grupo, misión, jefe y ventanas. Corregido, con un test que recorre todas las criaturas.
L12. Petición: "en cualquier parte donde hablas de oro, plata o cobre, me gustaría poner las monedas. O sea, las monedas en sí, en lugar de una O, P o C". Hecho con una fuente a color propia (`Coins.ttf`).
L13. Petición: que en las misiones el dinero y los objetos "sea una sección fija abajo del contenido de la misión, como en el World of Warcraft", "incluso no tenga ni que leer la misión". Hecho en `QuestRewards`. Cambia la entrega: antes cada objeto era un botón que completaba; ahora se marca y se pulsa «Completar».
L14. Comprobado: batería completa (496 tests, 1 pendiente de antes) con 10 fallos: 4 tests que esperaban las letras o una función renombrada, ya ajustados, y los 6 de `test_transport_enet`, que usa un puerto fijo y pasan al repetirlos. Juego con `hud_review`: 0 errores.
L15. Petición: "Sigue con las ventanas".
L16. Contrato que cambia: el equipo pasa de la ventana de la mochila (`I`) a la de personaje (`C`), como en WoW y en la maqueta. Se abren una al lado de la otra.
L17. Diferencias con las maquetas: no está «Lleva algo a la batalla» (el protocolo tiene suministros, pero el cliente aún no deja elegirlos), ni «Mejor que el que llevas» en la etiqueta del objeto (no hay comparación). Las casillas de equipo dicen su nombre al pasar el ratón.
L18. Fallo encontrado y corregido (98f0adc): una ventana con texto que salta de línea podía cambiar de tamaño sin fin y cerrar el juego: la barra de desplazamiento le quitaba ancho, el texto crecía y la barra se iba. Ahora la barra la decide la ventana, con un test.
L19. Batería completa (576 tests, 1 pendiente de antes): 572 pasan. De los 3 fallos, `test_no_step_of_loading_a_chunk_takes_more_than_8_ms` (8,46 ms) y `test_preparing_the_terrain_leaves_nothing_in_memory` pasan al repetirlos solos, y `test_walking_is_heard` ya fallaba en 66273a9, sin este trabajo.
L20. Petición: "Sigue con esas tres" (entrada, reinos y selección de personaje). Hecho en a19ef3a.
L21. Crítica de la persona: "esto es un diseño para niños"; "El diseño se debe sentir para adulto. O sea, se debe sentir bien kawaii, pero para adultos". Se le enseñó una muestra con dos pasos: 1, retratos e isla; 2, el mundo. Respuesta: "Empieza por el paso 1". El paso 2 (muñecos, criaturas y edificios) no está aprobado.
L22. «Cara» no cambiaba nada en el muñeco. En el retrato son tres: tal cual, con arrugas y con pintura.
L23. Batería completa (596 tests, 1 pendiente de antes): 595 pasan. Partida automática de la entrada al mundo, con ventana y sin ella: sin problemas. Una primera partida con ventana perdió tres clics; no se repitió, y la causa no está confirmada (quizá el ratón de verdad).
L24. `test_the_map_opens_at_once_and_fills_in` falla a veces por el ruido del equipo: nueve medidas por turnos dan una mediana de 40 ms en 9aa95b1 y 37 ms en a19ef3a, con picos por encima de 50 en las dos.
L25. Muestra del mundo (paso 2) enseñada. Decisión de la persona: "Por ahora vamos a dejarlos así, tal cual están. No vamos a usar este nuevo estilo"; el retrato va "en cualquier lugar donde enseñemos la cara del player en grande, incluido el widget de la vida y el maná. Pero el jugador en sí, el muñeco que estaremos moviendo, será este simplificado".
L26. Batería completa (598 tests, 1 pendiente de antes): 597 pasan.
