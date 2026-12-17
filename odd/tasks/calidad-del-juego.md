# Calidad del juego
Bucle de jugar, mirar, apuntar, arreglar y verificar hasta cumplir `docs/proceso/criterio-de-calidad.md` (Q1-Q6). Proceso en `docs/proceso/bucle-de-calidad.md`. Queda fuera el arte (`client/assets/`), que lleva Codex en `calidad-arte.md`.
Rama: feature/bucle-de-calidad (worktree `.claude/worktrees/bucle-de-calidad`) · Tests: `tools/client.ps1 test` y `tools/server.ps1 test` · Partida: `tools/jugar.ps1`

## Specs
S1. "la idea sería que tú puedas dar la orden de jugar en cualquier momento, puedas jugar una sesión sin mí y detectar todo lo que está mal".
    Aceptación: un comando juega de principio a fin contra los servidores reales y deja capturas e informe. Comprobación: `tools/jugar.ps1` termina con código 0.
S2. "solo vas a parar cuando cumplas con los criterios de aceptación".
    Aceptación: un verificador independiente da *cumple* a Q1-Q6 en la misma versión. Comprobación: tabla de veredictos en el Log.

Fallos de la vuelta 1. Capturas e informes en `client/build/partidas/` (`prueba3`, `zonas1`) del checkout principal. Cada uno lleva un test que falla antes del arreglo.

### Servidor
S3. Q1 · Equipo inicial. Faltan en `items.json` todos los objetos de `starting_items` (1001-1005, 1010, 1050-1054, 1100, 1101): el personaje empieza sin arma ni ropa.
    Aceptación: las 10 clases empiezan con arma y ropa que existen, de nivel 1 y que su clase puede usar, y con comida o bebida. Se cambia `inventory.json`, no `items.json` (lo edita Codex). Un test falla si un objeto inicial no existe o no se puede equipar. Sin `inventory.starting_item_missing` al entrar.
S4. Q1 · Vida de los demás. PNJ y criaturas enseñan `1/1` hasta que su vida cambia (prueba3, 037-054).
    Aceptación: quien empieza a ver una unidad recibe su vida y recurso reales, también al acercarse y al volver a entrar.
S5. Q1 · PNJ en el agua. Gonzalo el de las Postas aparece nadando (prueba3, 038-043).
    Aceptación: ningún PNJ de las 8 zonas iniciales aparece en agua ni en casilla no transitable, y se puede llegar andando hasta él.
S6. Q1 · Pase al reino perdido. El authserver apunta `TICKET_OK` y el cliente no recibe la respuesta en 10 s (zonas1/zona-2, 07:53:33).
    Aceptación: causa demostrada. Si está en el servidor, corregida, y 200 ciclos seguidos de registro, login, reinos y pase responden todos. Si no está ahí, la prueba que lo descarta.
S19. Q1 · Animales de tierra en el agua. Liebre, Rata y Jabalí aparecen o pasean sumergidos y solo se ve el círculo del agua (zonas1/zona-8, última `zone`).
    Aceptación: las criaturas de tierra ni aparecen ni pasean por el agua en las 8 zonas iniciales. Perseguir a un jugador que nada sigue como diga `docs/sistemas/08`.
S28. Q1 · PNJ encima del jugador nuevo. Desde acd55d8, Gonzalo sale justo en el inicio de los humanos, y la Plañidera en el de los no muertos y a 1 casilla en otros (`creatures.cpp`, `reachable_from`).
    Aceptación: en las 8 zonas iniciales, ningún PNJ a menos de 3 casillas del punto de inicio ni a menos de 2 de otro PNJ. Se sigue cumpliendo S5. Con las semillas 1347, 1 y 99.
S29. Q1 · Combate sin final. Si golpeas a un animal que huye y te quedas quieto, sigues en combate para siempre: no puedes salir del juego, ni sentarte, ni recuperar vida (`creature_ai.cpp:347` no limpia la amenaza).
    Aceptación: cuando la criatura deja de huir y nadie la ataca, los dos salen de combate, como al evadir. Si el jugador la persigue y la golpea otra vez, el combate sigue con normalidad.
S30. Q1 · Aviso `auth.hash_key_ephemeral` en cada partida de prueba.
    Aceptación: `tools/jugar.ps1` crea una clave al azar por partida, que no sale en pantalla ni en los logs.
S31. Q1 · Combate sin final tras un golpe fallado. Un ataque que falla, o un hechizo que solo suma amenaza, contra un animal quieto: suma amenaza, no hay `DamageDealt` y la criatura no reacciona (`combat.cpp:343`, `spells.cpp:585`).
    Aceptación: una criatura quieta reacciona al ataque fallado como si la hubieran golpeado (la pasiva huye, las demás pelean) y el combate termina como en S29. Nunca quedan los dos en combate sin que ninguno actúe.
S33. Una criatura que evade no es inmune, aunque R11 de `docs/sistemas/08` lo pide: nadie fuera del 08 consulta `ICreatures::is_evading`, así que se la puede matar mientras vuelve a casa sin que se defienda.
    Aceptación: mientras evade, ni golpes ni hechizos de jugadores le hacen daño, le suman amenaza ni le ponen auras dañinas, y el atacante no entra en combate por intentarlo; quien ataca recibe un rechazo o un resultado que el protocolo ya tenga. Al llegar a casa vuelve a ser atacable. Los daños periódicos que ya llevaba tampoco la matan.
S36. Q3 · PNJ con nombre de mujer y cuerpo de hombre (Marta, Inés, Brígida, Morgana, Ragnhild, Leonor, Sancha y la Plañidera): `grid_visibility.cpp` solo rellena el aspecto de los jugadores.
    Aceptación: cada PNJ humanoide lleva en sus datos su tipo de cuerpo y su aspecto, y el servidor los envía en los campos que el protocolo ya tiene. El cuerpo concuerda con el nombre. Sin cambiar el protocolo.
S42. Q1 · La Plañidera huye y no vuelve. Desde S31, un golpe fallado de un personaje de nivel 1 la espanta de su cementerio y nadie la devuelve: ya no se puede resucitar allí.
    Aceptación: como en WoW, a la Plañidera no se la puede atacar ni con golpes ni con hechizos, de ninguna facción, y se queda siempre en su sitio. Además, toda criatura pasiva que no pasea vuelve a su punto al terminar de huir.
S43. Q1 · La raíz no frena a las criaturas: un jabalí enraizado anda 3,6 casillas en 1 s, porque la IA no consulta `control_flags`. Esa raíz sobre una criatura quieta tampoco la hace reaccionar.
    Aceptación: raíz, aturdimiento, sueño, incapacitación y miedo hacen a las criaturas lo que dice `docs/sistemas/06` (R16), sin provocar evasiones ni combates sin final. Un hechizo hostil sin daño la hace reaccionar.
S44. Los logs `player.death`, `xp.granted` y `stats.recalculated` escriben `level` dos veces, y el nivel del personaje pisa la gravedad.
    Aceptación: ninguna línea de log repite una clave; si un evento usa una reservada, un test lo detecta.

### Cliente
S7. Q2 · Tema de la interfaz. Dentro del mundo, los controles bajo `CanvasLayer` no reciben el tema de la raíz: otra fuente, sin márgenes, y de ahí solapes y ventanas que no caben.
    Aceptación: la misma fuente y el mismo tema que en el login en todo el HUD y sus ventanas.
S8. Q2 · Ventanas. Opciones se sale por arriba y por abajo; Vendedor, por abajo; el menú Esc sale descentrado; se lee el mundo y la conversación a través de las ventanas; la conversación no se cierra al abrir vendedor, instructor o postas.
    Aceptación: a 960 × 540 toda ventana cabe entera (con desplazamiento si hace falta), el menú sale centrado, el texto se lee sin nada debajo y elegir una opción cierra la conversación.
S9. Q2 · Solapes del HUD. Nombre y vida en los marcos, nombre largo que se sale del marco, número de tecla sobre el icono, "Nivel 1 · 0/400" sobre la barra, "En combate", avisos sobre la ventana de muerte, F3 sobre sí mismo y sobre el marco.
    Aceptación: ningún texto pisa a otro ni se sale de su marco, también con "Gonzalo el de las Postas".
S10. Q2 · Textos. Las conversaciones enseñan claves (`gossip.greeting.default`); F3 está en inglés; "nivel 1.0"; créditos con Markdown crudo; el vendedor enseña `…` en vez del nombre.
    Aceptación: todo en español y legible. Cada `text_key` de `gossip_menus.json` tiene su texto en `es.json`, igual al de `gossip_texts.es-ES.json`. Los nombres del vendedor aparecen al llegar su plantilla. Los nombres propios y rutas de los créditos pueden quedar en su idioma.
S11. Q2 · Caracteres sin dibujo. `·` y `ö` salen como un cuadro.
    Aceptación: un test recorre los textos y separadores que enseña el cliente, créditos incluidos, y ninguno queda sin dibujo. No se toca `client/assets/`.
S12. Q5 · Movimiento propio. `world_screen.gd` mueve el personaje solo en cada tick de 50 ms: 82 % de los fotogramas andando está quieto.
    Aceptación: se interpola entre ticks; andando sin obstáculos avanza en cada fotograma a velocidad constante, sin ir hacia atrás. La posición que se envía y se reconcilia no cambia.
S13. Q5 · Parones y ráfagas. Fotogramas de 200 a 450 ms (hasta 3566 ms en zonas1) al cargar trozos y aparecer entidades. Tras un parón se mandan más de 60 entradas por segundo y el servidor descarta (`net.limit.rate`).
    Aceptación: causa medida; ningún paso de carga de trozo o de entidad gasta más de 8 ms en un fotograma una vez dentro del mundo; tras un parón nunca se pasan 30 entradas por segundo, el límite que aplica de verdad el servidor (`Movement.MaxInputsPerSecond`).
S14. Q5 · Los demás. Saltos de otras entidades (51 en prueba3).
    Aceptación: entre dos posiciones recibidas, las demás se mueven sin saltos a ping local.
S15. Q3 · Figura provisional. Bandido, Ciervo, Cuervo, Liebre y Rata salen con la figura provisional hasta que llega su plantilla.
    Aceptación: la provisional no se dibuja mientras se espera la plantilla; solo si la plantilla llega y su arte no existe.
S16. Q1 · Fantasma. Al liberar el espíritu, la cámara y el personaje se quedan en el cadáver y el servidor corrige después 35 casillas; al volver a entrar como fantasma la pantalla cree que estás vivo con 0/100 (prueba3, 046-048, 064).
    Aceptación: `SMSG_DEATH_RELEASE_LOC` coloca al personaje en el cementerio; al entrar como fantasma sale la ventana de fantasma.
S17. Q1 · Experiencia. La barra no cambia al ganar experiencia, solo al volver a entrar (157 → 314).
    Aceptación: se actualiza con cada `SMSG_XP_GAINED`, que ya trae el total.
S18. Q1 · Errores al salir del mundo. `null::has_chunk` al cambiar de pantalla (`world_controller.gd:58`), 85 objetos y 22 recursos sin liberar.
    Aceptación: ningún `ERROR` ni `WARNING` de Godot en una partida que entra, sale y vuelve a entrar.
S20. Q1 · Nivel propio. Al subir a nivel 2, la barra dice "Nivel 2" y el marco sigue diciendo 1 (zonas1/zona-4).
    Aceptación: el marco y las demás ventanas cambian de nivel al subir, sin volver a entrar.
S21. Q1 · Pase al reino, en el cliente. S6 descartó el servidor: si el cliente se para más de 10 s, vence su propio límite y tira una respuesta que ya había llegado.
    Aceptación: si el pase da `status 0`, se pide otra vez, una sola; si vuelve a fallar, sale el mensaje de ahora. Nunca pasa de los 3 pases por minuto del servidor.
Fallos que vio el verificador del arte en el cliente (Q3, pruebas A1-A5; capturas en la pasada 1 de T6 de `calidad-arte.md`).

S22. A1 · Pies cortados. `entity_view.gd` recorta en y=0 y las hojas llegan a y=+4: todos pierden las suelas.
    Aceptación: fuera del agua no se pierde ningún píxel de ningún personaje ni criatura, en ninguna pose.
S23. A4 · Combate y muerte de personajes. Jugadores y PNJ solo usan la fila de andar: pelean quietos y el muerto queda de pie, en gris.
    Aceptación: con las filas que ya traen las hojas LPC, se ven el ataque, el lanzamiento, el daño y la caída; el muerto se queda en el suelo y al resucitar vuelve a estar de pie.
S24. A1 · Retrato del objetivo. Criaturas y PNJ salen con un círculo y un rectángulo provisionales.
    Aceptación: el marco enseña su propio dibujo; el provisional solo si su arte no existe.
S25. A1, A5 · Iconos del libro de habilidades, tres veces más altos que anchos.
    Aceptación: todo icono conserva su proporción en todas las ventanas.
S26. A4 · Patinaje. El ciclo de andar avanza 128 píxeles con unos 25 de zancada; las criaturas van a 6 fotogramas por segundo a cualquier velocidad.
    Aceptación: la cadencia depende de la velocidad real, andando, corriendo y persiguiendo, y los pies no resbalan a simple vista.
S27. Petición del autor: "cuando te mueres y eres un espíritu de esto, realmente en el juego no pareces un espíritu, parece un tipo normal, parece que sigue jugando y está mal, habría que ponerle un filtro a toda la pantalla, así medio blanco y negro, con humo, que dé sensación de que estás en el más allá o algo así. Y jugar con la opacidad del personaje."
    Aceptación: mientras eres ánima, toda la pantalla pasa a medio blanco y negro, con humo que se mueve, y tu personaje se ve semitransparente. Se entra y se sale con una transición corta. Los textos se siguen leyendo: el humo no tapa la interfaz. Empieza al liberar el espíritu, no al morir; sigue al salir y volver a entrar como ánima, y desaparece del todo al resucitar por cualquier vía. Sin parones (Q5).
S32. Q1 y Q3 · Al liberar el espíritu, tu cuerpo desaparece: no sabes a dónde volver. `docs/sistemas/07` dice que el cuerpo se queda en el suelo y que el ánima lo ve.
    Aceptación: mientras eres ánima, tu cadáver se ve tumbado, con tu aspecto, donde dice `SMSG_CORPSE_LOCATION`, también al volver a entrar en el mundo; el minimapa señala dónde está, aunque quede fuera de su alcance. Desaparece al resucitar por cualquiera de las tres vías. No se puede seleccionar ni atacar. Solo lo ve su dueño en la v0.1.
S34. Q2 · Los textos dentro del mundo (nombres sobre las cabezas, carteles, textos flotantes de combate) salen con la fuente por defecto de Godot, no con la del juego: bajo un `Node2D` no llega el tema.
    Aceptación: todos los textos del mundo usan nuestras fuentes bitmap a su tamaño, con contorno legible sobre hierba, arena, agua y piedra.
S35. Q3 · Los muertos se oscurecen a 0,45 (`entity_view.gd`): un jabalí tumbado es una mancha negra. Era para distinguirlos cuando morían de pie.
    Aceptación: un cadáver se reconoce como la criatura que era y no se confunde con una viva; tampoco al lado de otra igual viva, ni de frente.
S37. Q3 · El destello de botín se dibuja detrás del cuerpo, y los cadáveres tumbados lo tapan casi entero: no sabes cuáles puedes saquear.
    Aceptación: el destello se ve sobre cualquier cadáver con botín, en las cuatro direcciones y sobre hierba, barro, nieve y pantano.
S38. Q2 · Los iconos de la barra de acciones miden unos 12 px dentro de una casilla de 28, reducidos sin escala entera: no se reconocen.
    Aceptación: el icono llena la casilla a una escala que no lo deforme, y cada habilidad se reconoce a tamaño de juego. Vale también para las demás casillas con iconos (bolsas, personaje, botín, vendedor).
S39. Q1 · En 1 de 18 entradas el cliente se queda en "Cargando el mundo…": tras la primera tanda de paquetes no envía ni recibe nada más, el servidor lo echa a los 5 s y el cliente no se entera en 36 s (`partida8`).
    Aceptación: causa encontrada con pruebas y corregida; 50 entradas seguidas contra el servidor real, sin ningún cuelgue. Además, si la conexión con el reino se pierde por lo que sea, el cliente lo detecta en 10 s como mucho y lo dice, en vez de quedarse esperando.
S40. Q5 · Parón de hasta 252 ms al abrir el vendedor, y otros menores al abrir las bolsas.
    Aceptación: abrir cualquier ventana no para el juego más de 50 ms, tampoco la primera vez.
S41. Q2 · Si mueres con el menú abierto, el menú tapa "Liberar espíritu".
    Aceptación: la ventana de muerte siempre se puede ver y pulsar.
S45. Q3 · El nombre tapa a los jefes: su altura es fija (`NAME_BOTTOM` en `entity_view.gd`). Al Cuélebre le tapa la cara y al Gigante de piedra el pecho.
    Aceptación: el nombre y el título quedan encima de la cabeza de cada criatura, en las cuatro direcciones, y no suben y bajan al animarse. Los retratos y los textos de combate siguen en su sitio.
S46. Q3 · Muerto en el agua. El recorte de nado borra la cabeza y solo asoman las botas, al morir y como cadáver propio. Incumple S23 y S32 en el agua.
    Aceptación: un personaje o una criatura muertos en el agua flotan y se reconocen, también el cadáver propio.
S47. Q2 · Los números de daño se pisan con los nombres ("Lobo 11 gris"), y el nombre de una criatura cae sobre la cara del jugador.
    Aceptación: en un combate con tres criaturas pegadas, los números se leen siempre y ningún nombre tapa la cara de nadie. El nombre del objetivo se sigue viendo.
S48. Q3 · Al recibir un golpe, el destello rojo vuelve color carne la ropa clara y el personaje parece desnudo.
    Aceptación: el golpe se nota y la ropa se sigue viendo como ropa, con todas las prendas iniciales y tonos de piel.
S49. Q3 · El destello de botín se dibuja sobre la cabeza del jugador que está delante del cadáver.
    Aceptación: se ve sobre el cadáver (S37) y no sobre quien está delante.
S50. Q1 · Con el ordenador muy cargado, la lista de personajes puede no llegar nunca: el servidor descarta la petición si llega a menos de 2 s de la anterior y el cliente no la repite. Pulsar "Entrar" antes de que llegue da un error de script.
    Aceptación: si la lista no llega, el cliente la vuelve a pedir hasta tenerla, sin saltarse el límite del servidor; "Entrar" sin lista no da error.
S51. Q1 · Al perder la conexión se vuelve al login, pero `cliente.md` promete un reintento automático que no existe.
    Aceptación: el documento dice lo que hace el juego. El reintento queda como funcionalidad aparte.
S52. Q1 · Nadie puede aprender habilidades: los instructores de armas (criaturas 104 y 114) apuntan a listas de hechizos que no existen, así que "Quiero aprender" no abre nada.
    Aceptación: cada instructor de armas enseña a quien le habla las habilidades de su propia clase, en las 10 clases. Un `trainer_id` sin lista impide arrancar el servidor. En el juego, la ventana se abre, se aprende, se cobra y la habilidad se puede usar; si no se puede aprender todavía, se ve por qué.
S53. Q1 · El botín no sigue la R18 de 05: quien abre con un hechizo de control no se queda con el derecho al botín, y se lo lleva quien pega después.
    Aceptación: el derecho es del primero que hace daño o una acción hostil que la criatura acepta, como dice la regla.
S54. Q6 · `test_battle_state_and_choice` y `test_low_level_cannot_choose` fallan en los 5 minutos antes de cada batalla, porque el servidor simulado usa la hora real.
    Aceptación: la suite del cliente da lo mismo a cualquier hora, también justo antes, durante y después de una batalla.
S55. Q1 · Datos que apuntan a algo que no existe: Inés (106) y Cormac (116) dicen enseñar un oficio y no enseñan ninguno, y los suministros de Brecha usan cuatro objetos que no existen (18002, 18003, 18005 y 18006).
    Aceptación: Inés enseña Herboristería. Cormac no aparece hasta la v0.2, que es cuando llega la Marroquinería. En una batalla, cada suministro entrega algo que existe. `content_references_between_systems_exist` queda sin excepciones.
S56. Q2 · La primera línea del chat sale cortada por la mitad cuando hay más mensajes de los que caben.
    Aceptación: siempre se ven líneas enteras, al llegar mensajes y al desplazarse, también con la línea de escribir abierta.
S57. Q2 · "Recibes 21 c." sale dos veces al coger el dinero de un cadáver (`hud.gd`, dos señales distintas).
    Aceptación: cada cobro se escribe una sola vez, venga de botín, venta o misión, y ninguno se queda sin escribir.
S58. Q3 · En la orilla, el personaje se queda de pie sobre el agua: la casilla es de tierra, pero el borde dibujado enseña agua bajo sus pies.
    Aceptación: nadie parece estar de pie sobre el agua, en las cuatro orientaciones de la orilla, vivo, ánima y criatura, sin cambiar dónde se puede andar.
S59. Q3, Q6 · Faltan los iconos de tres suministros de Brecha: `icon.field@palisade`, `icon.field@banner_seal` e `icon.field@banner_veil`. Hace fallar `test_every_template_has_a_client_icon`.
    Aceptación: los tres existen a 32 × 32, se distinguen entre sí y de los demás a tamaño real, siguen la guía de arte y están en el catálogo.
S60. Seguridad · Los instructores de armas y de oficios atienden a un jugador muerto o de la otra facción si el cliente manda el paquete sin pasar por el menú.
    Aceptación: la lista, la compra y el aprendizaje piden lo mismo que el menú (R18 de `docs/sistemas/08`); si no se cumple, no se cobra ni se aprende nada.
S61. Q2 · Los avisos de arriba (`client/ui/hud/error_text.gd`) tapan textos de combate y nombres: 21 textos tapados al menos un 25 % en 10 min, 5 casi enteros. Repetir: pelear con el enemigo encima de ti y pulsar una habilidad sin recurso.
    Aceptación: con uno o varios avisos en pantalla, ningún número, texto de combate ni nombre se ve tapado ni a medias, y los avisos siguen leyéndose donde se esperan.
S62. Q5 · Al recuperar el cadáver, el personaje salta de 6 a 13 px en un fotograma (5 de 7 veces).
    Aceptación: se sabe por qué difieren las dos posiciones; al resucitar no hay salto visible y manda la posición del servidor.
S63. Q2 · Al abrir el vendedor por primera vez, 8 de 31 nombres siguen en "…" a los 3,6 s: el cliente limita por ventana móvil, el servidor por ventana fija, y las consultas descartadas esperan 3 s.
    Aceptación: con 31 objetos desconocidos, todos los nombres están en 2 s o menos sin que el servidor descarte consultas, y sin subir el límite del servidor.
S64. Q3 · Las criaturas con cuerpo de persona en agua profunda se hunden 5 px y enseñan las piernas junto a un jugador hundido hasta el pecho, y las ondas del agua se dibujan sobre la hierba en la orilla.
    Aceptación: en agua profunda se hunden como un jugador; ninguna onda se dibuja sobre tierra.
S65. Q2 · "10.0 %" lleva punto decimal. Aceptación: los números con decimales que ve el jugador llevan coma.
S66. Q5, Q6 · La medida engaña: `motion_probe.gd` compara el movimiento de un fotograma con la duración del siguiente (54 de 59 saltos falsos), `_is_provisional` marca nodos que sí tienen arte, y `ui_audit.gd` mide la caja de los textos flotantes y no la letra. `test_no_step_of_showing_entities_takes_more_than_8_ms` da rojo con la máquina cargada.
S67. Q2 · Dos textos de combate seguidos salían pegados en la misma línea («FalloFallo», captura 132 de la partida sobre c2e01f4). Entre dos textos de la misma línea hay siempre un hueco; si no cabe, el más antiguo sube.
S68. Multijugador (petición de la persona, 2026-12-15) · El color del nombre dice cómo es esa unidad para ti: **rojo**, criaturas agresivas y jugadores y PNJ de la facción contraria; **amarillo**, criaturas neutrales (pasivas y defensivas); **verde**, aliados: jugadores y PNJ de tu facción, y PNJ sin facción que te atienden. Plantas, vetas y demás objetos no llevan ninguno de los tres. El mismo color en el nombre, en el marco del objetivo y en los puntos del minimapa y del mapa. El cliente no lo adivina: el servidor le dice si la criatura es agresiva.
S69. Multijugador · Clic derecho sobre un jugador enemigo lo ataca, como a una criatura; sobre un aliado solo lo selecciona. Sobre un PNJ de la facción contraria, también ataca. Si el servidor no lo permite, sale un aviso en español que se entiende.
S70. Multijugador · Dos jugadores de facciones opuestas, los dos de nivel 10 o más y en una zona en disputa, pueden atacarse con golpes y con habilidades, y matarse; el muerto puede volver. No pueden en zona inicial, capital o territorio de una facción, ni si uno es de nivel menor de 10, ni entre aliados (docs/sistemas/05 y 17, decisión B7). El daño periódico ya aplicado sigue hasta acabarse aunque se cruce la frontera (decidido por la persona, 2026-12-16).
S71. Multijugador · Dos jugadores cercanos se ven el uno al otro con su nombre, su raza y su aspecto; se ven andar sin saltos, morir y volver; los vivos no ven a las ánimas, que sí se ven entre ellas y no parecen cadáveres (decidido por la persona, 2026-12-16); y desaparecen al alejarse o desconectarse. Salen como puntos en el minimapa y en el mapa, distinguibles de las criaturas.
S72. Herramienta · `tools/jugar.ps1 -Multijugador` juega una partida con varios clientes reales a la vez contra el mismo servidor (aliados y enemigos), comprueba S68-S71 y deja capturas de cada uno.
    Aceptación: cada falso aviso desaparece y los verdaderos se siguen detectando (un test para cada caso); el test de 8 ms no depende de la carga y falla si el trabajo crece.

### Arte (en `calidad-arte.md`; desde el 2026-12-15 lo sigue un subagente de Claude)
Humano y enano se distinguen poco en la creación de personaje. Las rocas salían como figura provisional gris: Codex ya lo tiene corregido sin commit en `world_object_view.gd`.

## Tasks
- T1 | S1 | Piloto automático, entorno aislado, proceso y orden `/jugar` · principal | hecha | commit: cc5b22a
- T2 | S2 | Vueltas del bucle · principal, escritores y verificador | pendiente | commit: —
- T3 | S3-S6, S19 | Servidor · escritor | verificada en el servidor, falta verla en el juego | commit: —
- T8 | S28, S29 | Servidor, corregir lo rechazado · escritor | verificada en el servidor, falta verla en el juego | commit: —
- T9 | S30 | Clave por partida en `jugar.ps1` · principal | hecha, falta verla en una partida | commit: —
- T10 | S31 | Servidor, golpe fallado · escritor | verificada en el servidor, falta verla en el juego | commit: —
- T12 | S33 | Servidor, inmunidad al evadir · escritor | verificada en el servidor, falta verla en el juego | commit: —
- T15 | S36 | Servidor: aspecto de los PNJ · escritor | verificada en el servidor, falta verla en el juego | commit: —
- T17 | S42-S44 | Servidor, corregir lo rechazado en la pasada 2 · escritor | verificada | commit: e646f58, e4d5ceb, 4750e6d
- T4 | S7-S11 | Cliente: interfaz y textos · escritor | hecha, pendiente de verificar | commit: —
- T5 | S12-S14 | Cliente: movimiento · escritor | hecha, pendiente de verificar | commit: —
- T6 | S15-S18, S20, S21 | Cliente: mundo y errores · escritor | hecha, pendiente de verificar | commit: —
- T7 | S22-S27 | Cliente: personajes, criaturas y espíritu en pantalla · escritor, en el worktree `personajes-en-pantalla` | verificada en parte (L15), falta verla en la partida final | commit: 825d7e5, c29a5f9
- T11 | S32 | Cliente: tu cadáver en el suelo y en el minimapa · escritor, en `personajes-en-pantalla` | cumple en tierra, en el agua no (S46) | commit: —
- T13 | S34, S35 | Cliente: fuente del mundo y color de los muertos · escritor, en `personajes-en-pantalla` | verificada en parte (L15), falta verla en la partida final | commit: —
- T14 | S37, S38 | Cliente: destello de botín e iconos de la barra · escritor, en `personajes-en-pantalla` | verificada en parte (L15), falta verla en la partida final | commit: —
- T16 | S39-S41 | Cliente: entrada colgada, parones al abrir ventanas y menú al morir · escritor | hecha, pendiente de verificar | commit: 9d84fe5, 434f77f
- T18 | S45-S49 | Cliente: nombres, agua, textos y destellos en el mundo · escritor, en el worktree `nombres-en-el-mundo` | hecha, pendiente de verificar | commit: 7296cf0, a5417c8, 8665584
- T19 | S50, S51, S54 | Cliente: lista de personajes · escritor, en `personajes-en-pantalla` | hecha, pendiente de verificar | commit: e557536, 0d3e80c, da4f4ab
- T20 | S52, S53 | Servidor: instructores de armas y derecho al botín · escritor, en `nombres-en-el-mundo` | hecha, pendiente de verificar | commit: d6df6fe, ca3d3d7
- T21 | S55 | Servidor: datos rotos · escritor, en `nombres-en-el-mundo` | hecha, pendiente de verificar | commit: c391358
- T22 | S56-S58 | Cliente: chat, dinero y orilla · escritor, en `personajes-en-pantalla` | hecha, pendiente de verificar | commit: 7ffff41, 3658408
- T23 | S59 | Arte: iconos de los suministros · escritor, en `nombres-en-el-mundo` | hecha, pendiente de verificar | commit: f3592bc
- T24 | S60 | Servidor: instructores sin menú · principal, en `nombres-en-el-mundo` | hecha y verificada | commit: e25a1e2
- T25 | S61-S66 | Cliente: avisos, resurrección, vendedor, agua y medidas · escritor, en `personajes-en-pantalla` | hecha y verificada | commit: 235e27a, a3c169f, 6c1431a, d835ba1
- T26 | S67 | Cliente: hueco entre textos de combate · principal | hecha y verificada | commit: en el mismo cambio
- T27 | S68, S69 | Servidor, protocolo y cliente: color por relación y ataque a jugadores · escritor, en `nombres-en-el-mundo` | hecha, verificada en 5cd72a9 | commit: ea6858d
- T28 | S72 | Herramienta: partida con varios clientes · escritor, en `personajes-en-pantalla` | hecha; la verificación saca T30 | commit: f1878bd
- T29 | S70, S71 | Partida multijugador con T27 y T28 juntos · principal; no salió nada que arreglar | hecha; la verificación saca T30 y T31 | commit: fd7e389
- T30 | S72 | La partida de tres entra siempre, dice quién falta y no da fallos falsos · principal | hecha y verificada | commit: d4ce06a, 3e1d0f2
- T31 | S70, S71 | Los vivos no ven a las ánimas; el daño periódico sigue al cruzar la frontera · principal | hecha y verificada | commit: 3e1d0f2
- T32 | S71, S72 | Lo que sacó la verificación de T30 y T31: chat y logros de un ánima, resurrección sobre el cadáver, puntos del minimapa · principal | hecha y verificada | commit: abbf1a7, 38d767e, 433a69c

## Log
L1. Petición original, palabra por palabra: "Mira, tienes una herramienta dentro de las tools en la carpeta que se llama Shots. Está dentro del archivo del client.ps1. Y básicamente con esto puedes sacar capturas de cada pantalla. Así puedes ver lo que realmente está mal, feo o roto, y lo que realmente está bien. Entonces, la idea sería que tú puedas dar la orden de jugar en cualquier momento, puedas jugar una sesión sin mí y detectar todo lo que está mal. El bucle sería el siguiente: miras las capturas de todo lo que pasó una vez que ya le diste a jugar y estuviste jugando. Luego apuntas cada cosa fea, rota o que esté mal siguiendo el criterio de aceptación. Luego clasificas siguiendo el patrón de diseño ODD, que es el que tenemos en el repo. Básicamente lo que se pueda, o sea, lo pequeño se arregla directo, lo grande se documenta y se arregla mediante SSD. Para arreglar cualquier cosa que veas que esté rota, haces test primero y luego commit pequeño. Luego, el verificador debería volver a mirar. ¿Cumple la vara de medir? Si no, vuelve hacia el punto 1, que sería revisar las capturas. Quiero que te encargues de crear el bucle, el loop. Los criterios de aceptación los tienes arriba, lo acabas de crear tú. Puedes usar mi computadora, todo lo que tú quieras. Y solo vas a parar cuando cumplas con los criterios de aceptación. Ahora, para hacer este trabajo vamos a usar subagentes. Vamos a tener un subagente para el servidor, un subagente para el cliente y uno para el arte. Pero este del arte se va a encargar Codex. Así que tú no te preocupes por ese."
L2. Línea base (2026-12-15, 1c78bd1): cliente, 122 de 126 tests pasan, 2 fallan (alias de Python de la Microsoft Store; movimiento v2) y 2 pendientes. Los dos fallos se arreglan con `py` y al fusionar `feature/esqueleto-del-cliente`.
L3. Vuelta 1 (2026-12-15): `prueba3` (3 min, 65 capturas). Q1 no, Q2 no, Q3 no, Q4 a medias (zona humana 1-4), Q5 no, Q6 sí en servidor (2/2). Se trabaja en un worktree porque Codex edita el checkout principal.
L4. `zonas1` (8 zonas, 45 s cada una): criaturas de nivel 1 a 5 en 7 zonas, dentro de 1-10. Falta Frislanda (enanos): no entró por S6.
L5. T3 cerrada con 725 tests del servidor en verde. S6 no es del servidor: 200 ciclos de registro, login, reinos y pase sin fallos (pase más lento, 35 ms); congelar el cliente 10,2 s reproduce la misma huella. Sin demostrar qué paró al cliente en zonas1/zona-2. Los personajes ya creados no reciben el equipo inicial: solo se da en el primer login.
L6. Verificación de T3 (2026-12-15): S3, S4, S5, S6 y S19 cumplen; Q4 cumple en las 8 zonas, niveles 1-4, también con las semillas 1 y 99; Q6 cumple en el servidor. No se acepta por S28 y S29. Un personaje de nivel 1 gana a una criatura de nivel 1 con las 10 clases, incluso sin equipo: en `prueba3` perdía por acabar entre tres lobos o tres bandidos a la vez. 11 minutos con 11 clientes simulados sin caídas.
L7. Contradicción en `docs/sistemas/21`, sin resolver: R8 y la línea 97 dicen 4 entradas por tic; la tabla y el código, 30 por segundo. Se sigue el código hasta que decida el autor.
L8. T8 (2026-12-15): 729 tests del servidor en verde. Vendedora e instructor pasan a (±3, −2) del inicio. S28 obligó a mover una casilla el río de `creatures_fixed_npcs_stay_on_the_near_side_of_a_river`; la comprobación es la misma.
L9. T10 (2026-12-15): 734 tests del servidor en verde. Una criatura quieta mira su tabla de amenaza en cada tic y reacciona al golpe fallado y a la provocación. Sin medir: el coste de esa consulta en cada tic. (S32 y T11 están en la rama `feature/personajes-en-pantalla`.)
L10. T12 y T15 (2026-12-15): 743 tests del servidor en verde. La consulta de amenaza de S31 cuesta unos 20-26 µs por tic en Release con las 544 criaturas (0,05 % del tic). Los PNJ del Velo (Brígida, Morgana, Ragnhild) siguen con raza 0 y el cliente los dibuja como orcos: darles raza propia es decisión de lore.
L11. T4, T5 y T6 (2026-12-15): suite del cliente, 194 de 196 y 2 pendientes. En partida real, fotogramas quietos al andar de 3015 a entre 0 y 65; parones de más de 50 ms, de 81 a entre 1 y 7. S14 sin demostrar en combate: 81 saltos de otros en la partida con más peleas. `docs/arquitectura/cliente.md` dice que las entradas van por el canal no fiable y el código usa el fiable: contradicción sin resolver.
L12. Juntadas en `feature/bucle-de-calidad` las ramas `codex/calidad-arte` y `feature/personajes-en-pantalla`.
L13. Segunda verificación del servidor (2026-12-15, 603a0b0): cumplen S3, S4, S5, S19, S28, S29, S31, S33 y S36; Q4 y Q6 cumplen en el servidor. No se acepta por S42, que trajo S31. S43 y S44 son anteriores. Partida por red de 11 minutos con 11 clientes, 26 salidas y 31 cortes con vuelta: sin caídas, `warn` ni `error`. No encontró más combates sin final.
L14. Con todo junto (aa2fdce): cliente, 247 de 249 y 2 pendientes; arte, 58 de 58.
L15. Tercera verificación del arte (aa2fdce): los dibujos se aceptan (S1-S13 de `calidad-arte.md`). En pantalla cumplen S22-S25, S27, S34, S35, S37 y S38 en lo visto; S32 y S23 fallan en el agua (S46). Sin juzgar: el patinaje en movimiento (S26) y la transición del espíritu. En partida real de 5 min, sin huecos ni figuras provisionales.
L16. T17 (2026-12-15): 759 tests del servidor en verde. Fuera de este bucle, pendiente de tarea propia: las ralentizaciones no hacen nada, porque nadie consulta `AuraModifier::speed_pct` fuera del 06 (afecta al servidor y a la predicción del cliente). Tampoco se enseñan en el juego la ropa y el arma equipadas, los edificios ni los efectos de hechizos.
L17. T16 (2026-12-15): la entrada se colgaba porque solo el hilo principal atendía la red; si se paraba más de 5 s, el servidor echaba al jugador sin que el cliente lo supiera. 50 de 50 entradas seguidas contra el servidor real. Decisión de S52: hay un solo instructor de armas por aldea, así que enseña la clase de quien le habla, en vez de poner uno por clase como WoW. Cumple R5 de 06.
L18. Tercera verificación del servidor (4750e6d): S42, S43 y S44 cumplen, 759 tests en verde, dos partidas por red de 5 min sin avisos ni desconexiones. Sale S53, menor. Aceptado como regla existente: quien solo enraíza sigue en combate mientras dure la pelea.
L19. T19 (2026-12-15): S50 y S51 hechas; el camino del instructor funciona en el cliente contra el simulado. Fuera de este bucle: la barra tiene 10 huecos y un sacerdote con todo lo disponible llegaría a 11 habilidades; si un PNJ da misiones y además enseña, el clic solo abre las misiones (hoy no hay ninguno).
L20. T20 (2026-12-15): 766 tests del servidor en verde. Un test nuevo con los datos reales busca referencias rotas entre sistemas; encontró las de S55.
L21. T21 (2026-12-15): 768 tests del servidor en verde. Fuera de este bucle, los suministros de Brecha como funcionalidad: el cliente no deja aportarlos, cuatro no se pueden conseguir y faltan sus iconos (`icon.field@palisade`, `@banner_seal` y `@banner_veil`).
L22. Partida de 10 min con todo junto (b505cdb, 2026-12-15): sin errores, avisos ni caídas. No vale como Q1: el piloto murió con el botín abierto y pasó unos 3 min muerto sin moverse. 52 de 4508 fotogramas quietos andando; 7 parones de 50 a 65 ms, todos al aparecer en el cementerio. Salen S56-S58. Los nombres del vendedor tardan 1-2 s la primera vez por el límite de 20 consultas por segundo de 09: se acepta.
L23. Las 8 zonas iniciales con todo junto (b505cdb): 8 de 8 sin problemas, avisos ni parones de más de 50 ms; criaturas vistas de nivel 1 a 10, sin arte que falte. Mejora apuntada: el retrato es el mismo para toda la raza y no se parece al personaje.
L24. Partida de 10 min con todo junto (6e9ac42): 596,8 s en el mundo, 99 capturas miradas, sin errores en los registros; 14 parones de 50-72 ms (los 10 peores, todos al aparecer en el cementerio), 29 saltos de otros sin explicar. Tests: cliente 296 de 298 y 2 pendientes a propósito, servidor 100 %, arte 58 de 58. Dos avisos `fight_never_ended` con una liebre: corre a 4,5 y el piloto la perseguía andando a 4 (corriendo, 6,4); ahora corre. Avisos `overlap` entre textos de combate: falsos, la sonda mide la caja (23 px) y no la letra (16 px, separada 16,5).
L25. Verificación del servidor (2aca054): S52, S53 y S55 cumplen. Sale S60. Fuera de este bucle: el cliente no tiene ventana de oficios, así que no se puede aprender ninguno (los maestros están en las capitales).
L26. Verificación del cliente (2aca054), partida propia de 10 min: Q1, Q3, Q4 y Q6 cumplen; Q2 no cumple (S61) y Q5 no es concluyente (S62). Sin comprobar en el juego: S21, S39, S45 y S50. Salen S61-S66.
L27. Con T25 dentro (c2e01f4): cliente 328 tests (326 pasan, 2 pendientes), servidor 100 %, arte 58/58. Partida de 601 s: 157 capturas miradas, 13 muertes y 7 victorias, 0 problemas, 0 saltos, 0 correcciones, 13 resurrecciones con corrección 0,0 y un parón de 67 ms al volver a la selección. Sale S67.
L28. Verificación del servidor (3b4afe8): S60 cumple; Q6 cumple (770 tests pasan, 0 fallan); Q1 y Q4 cumplen en la parte de servidor. Corregido el texto de CMSG_TRAINER_LIST, que decía 5 casillas.
L29. Petición de la persona (2026-12-15): probar el multijugador (facciones opuestas que se atacan, jugadores que se ven en el mundo y en el mapa) y nombres en rojo, amarillo y verde. Al leer el código: `world_screen.gd` solo ataca a `OBJECT_CREATURE`, así que el clic derecho sobre un jugador enemigo no hace nada; el nombre se pinta por facción y el protocolo no dice si una criatura es agresiva. Un jugador enemigo va en rojo aunque la zona no permita atacarlo.
L30. Verificación del cliente (f3b1d0a), dos partidas propias de 10 min: S61-S67 cumplen; S21, S39, S45 y S50, esta vez dentro del juego, también. Q1-Q6 cumplen en la misma versión; Q5 con reserva: 30 parones de 50-87 ms en una de las dos partidas, los 10 peores siendo ánima, probablemente por la ruta larga que calcula el piloto (no demostrado). Hueco menor: ningún test detecta que `_put_art_on` ignore el presupuesto. No cubre el multijugador (S68-S72), que se pidió después.
L31. Multijugador con todo junto (fd7e389), solo con clics y teclas: tres clientes, 175 comprobaciones se cumplen, 0 no y 6 sin comprobar (punto de jugador frente al de criatura en la zona en disputa, donde no había criaturas; en la zona inicial sí se cumple). Cliente 374 tests (372 pasan, 2 pendientes), servidor 100 %. Con los tres clientes en el mismo ordenador hubo 9-13 saltos pequeños de otros y ticks de hasta 415 ms: el sistema tardó hasta 247 ms en despertar al servidor (2-25 ms con un solo cliente); en una partida de 4 min con un jugador, 0 saltos. Lobos y bandidos, en rojo; liebre y jabalí, en amarillo.
L32. Verificación del multijugador (5cd72a9): S68 y S69 cumplen, y Q1-Q6 también. Salieron tres cosas: el daño periódico mata en territorio de facción, un ánima quieta se ve como cadáver y la partida de tres no siempre entra. La persona decide (2026-12-16): el daño sigue hasta acabarse, como en WoW, y los vivos no ven a las ánimas. Queda apuntado, sin tarea: se puede curar a un enemigo, un sanador de nivel 9 ayuda en una pelea sin que se le pueda atacar, el nivel mínimo de JcJ está en dos sitios (`travel.json` y los datos de combate) y la resurrección de un aliado ya liberado no se puede lanzar sobre su cadáver.
L33. Con T30 y T31: tres clientes, dos partidas seguidas con 175 bien, 0 mal y 6 sin comprobar (no hay criaturas en la zona en disputa). Partida de 10 min: 109 capturas, 3 parones de 53-85 ms, 0 saltos y 0 correcciones; un cuervo pasivo con el que la pelea no acabó.
L34. Verificación de T30 y T31 (5cf038a): S70 y el protocolo 3 cumplen. Fallaba: un vivo recibía el chat cercano de un ánima, el hechizo de resucitar medía al ánima y no al cadáver (07, R11), y la comprobación de los puntos daba un «no» falso y no veía un punto de jugador mal dibujado. Tras T32: cinco partidas de tres seguidas, 172 bien, 0 mal y 9 sin comprobar (6 sin criaturas cerca y 3 con el punto pegado a otro de su color); con el punto roto a propósito, 2 de 2 detectadas.
L35. Fuera de este bucle: al liberar, el cuerpo deja de dibujarse para los demás, así que nadie puede hacer clic en él para resucitarlo; y el hechizo resucita al momento, sin pedir permiso al muerto como dice 07 R12.
L36. Verificación independiente de T32 (3db30c9): se acepta. Sus tres mejoras (test de los logros de un ánima, punto del jugador sin dibujar y borde del minimapa) están en 433a69c, con dos partidas de tres más: 172 bien, 0 mal y 9 sin comprobar. Ya estaba antes y queda apuntado: lo que descubre un ánima cuenta como explorado, en contra de 07, y ningún hechizo comprueba la línea de visión.
