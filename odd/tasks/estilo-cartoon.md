# Estilo cartoon: marionetas, cámara viva, sombras y luces
Cambia el aspecto del juego de pixel art a un cartoon vectorial de contorno grueso, con la cámara inclinada y profundidad. Solo cliente: ni el servidor, ni el protocolo, ni los datos compartidos cambian. Fuera: la interfaz y los iconos, y los edificios y muebles (llegan con `feature/juego-completo`).
Rama: feature/estilo-cartoon (sale de feature/juego-completo) · Tests: `tools/client.ps1 test`

## Specs
S1. "darle un poco estilo cartoon, en plan estilo Among Us". Todo lo del mundo se dibuja con formas vectoriales: silueta de judía, contorno oscuro y grueso, color plano con una sombra dura.
    Aceptación: no queda ninguna hoja de pixel art en personajes, criaturas, terreno, naturaleza ni nodos de recolección. Comprobación: tests y capturas.
S2. "al mover el mouse voy a poder mover la cámara un poco hacia los lados, donde esté el mouse". La cámara se adelanta hacia el ratón, con suavidad y un tope; vuelve al centro si el ratón sale de la ventana o hay una ventana del juego debajo.
    Aceptación: con el ratón en un borde, el personaje no sale de la zona central y el clic sigue cayendo donde se ve. Comprobación: test de los límites y del clic.
S3. "Las animaciones de los jugadores. Quisiera que fuesen más cartoon, menos pixel art. Que los brazos se deformen, queden espadazos". Brazos de goma: se encogen al coger impulso, se estiran al golpear y dejan una estela. El cuerpo se aplasta y se estira. Se puede golpear andando.
    Aceptación: en el espadazo, el brazo mide más de 1,4 veces su largo en reposo. Comprobación: test y tira de fotogramas.
S4. "un poco de parallax al juego, orientando la cámara de tal forma que quede como que en diagonal, no totalmente desde arriba, no totalmente plano". El suelo se ve en escorzo y lo alto se inclina según dónde esté respecto a la cámara, así que copas y bases se mueven a distinta velocidad.
    Aceptación: al mover la cámara, la copa de un árbol se desplaza respecto a su tronco. El movimiento, los clics y los nombres siguen siendo correctos. Comprobación: tests y capturas.
S5. "Añadimos sombras. Oclusión ambiental, luces". Sombra proyectada de todo lo que está en pie, sombra de contacto bajo cada base, suelo más oscuro junto a muros y orillas, y luces de color (fuego, magia, criaturas que brillan).
    Aceptación: se ven en las capturas; las sombras que se cruzan no se oscurecen dos veces. Las luces usan el grupo `night_lights` de `jc/ambiente`.
S6. "El mismo estilo de animaciones también lo pondríamos para los mobs, los otros jugadores, los animales, etc." Todas las criaturas usan el mismo motor: andar, atacar, recibir un golpe y morir.
    Aceptación: toda clave de criatura que existe hoy tiene su marioneta. Comprobación: test que las recorre.
S7. Rendimiento: 60 FPS a 1080p con 100 unidades a la vista (objetivo de `cliente.md`). Comprobación: escena de medida.
S8. Observabilidad: el panel F3 enseña cuántas marionetas se redibujan y lo que cuestan por fotograma.

## Tasks
- T1 | S1, S3, S6 | Motor de marionetas (`client/cartoon/`) y personajes · principal | hecha | commit: eb4c1c08
- T2 | S6 | Criaturas por datos (`client/data/creatures_cartoon.json`) · principal | hecha | commit: eb4c1c08
- T3 | S1, S5 | Terreno por shader, naturaleza y nodos · escritor | hecha | commit: 347e3c52
- T4 | S2, S4 | Cámara con ratón, escorzo y parallax · principal | hecha | commit: 728f6611
- T5 | S5 | Sombras, oclusión y luces · principal | hecha | commit: 728f6611, 192946ca, 347df2c9
- T6 | S7, S8 | Medir, tests y documentos · principal | en curso: faltan los 60 FPS con 100 unidades | commit: f7d8b301, 28c32550, b4288945
- T7 | S6 | Quitar `NPC_HAIR` de `entity_view.gd`: el servidor ya manda el pelo de cada PNJ. `_race_for` se queda, porque los PNJ siguen llegando con raza 0 a propósito (la elige el cliente por facción) · principal | pendiente | commit: —
- T8 | S6 | Marionetas propias para los jefes de mazmorra · dos escritores | hecha: los 32 jefes | commit: 6f234f4c
- T9 | S1 | Edificios, construcciones, muebles y mazmorras en cartoon (L11) · cuatro escritores | hecha | commit: a31606c3, 1f308d35

## Log
L1. Petición original, palabra por palabra: "Al estilo del juego, de jugabilidad, quiero darle un poco estilo cartoon, en plan estilo Among Us, donde al mover el mouse voy a poder mover la cámara un poco hacia los lados, donde esté el mouse. Las animaciones de los jugadores. Quisiera que fuesen más cartoon, menos pixel art. Que los brazos se deformen, queden espadazos. Vamos a darle un poco de parallax al juego, orientando la cámara de tal forma que quede como que en diagonal, no totalmente desde arriba, no totalmente plano. Añadimos sombras. Oclusión ambiental, luces. El mismo estilo de animaciones también lo pondríamos para los mobs, los otros jugadores, los animales, etc."
L2. La persona, después: "Olvídate de la dirección de arte que podría tener el juego anteriormente, estamos redefiniéndola ahora mismo." La guía LPC deja de mandar.
L3. La persona permite abrir ventanas del juego para capturas (sin sonido, sin foco, en el monitor Gawfolk) y pide avisar a la sesión de `juego-completo` de que pare el pixel art nuevo.
L4. Decisión: 2D con escorzo y parallax por shader, no 3D. El movimiento, las colisiones, los clics y el trabajo en curso de otras ramas siguen valiendo.
L5. Decisión: marionetas dibujadas por código en seudo-3D, no hojas de fotogramas. Giran de forma continua, los brazos se deforman de verdad y una criatura nueva son unas líneas de datos.
L6. Decisión: la geometría de las marionetas la calcula el shader. Hecha en la CPU costaba casi 1 ms por marioneta y pose; escribiendo solo la lista de piezas, 0,33 ms una persona y 0,19 ms un lobo (medido sin ventana).
L7. Decisión: las luces de las unidades (hechizos, bastones, fuegos fatuos) son 4 `PointLight2D` repartidas entre las que más brillan. Las de antorchas y ventanas las lleva `WorldObjectDirector`, de la rama `feature/juego-completo`.
L8. Revisión de la persona, con las primeras capturas: "algunos tienen las manos por detrás o tienen cachetes grandísimos, o tienen las manos, o sea, los brazos por delante del pecho, cosa que no está bien". Causa: los hombros salían de dentro del cuerpo y a la altura de la barbilla. Ahora los brazos salen del costado y cuelgan a los lados, y las hombreras son más pequeñas y bajas. Un test lo comprueba en todas las razas y clases. En el golpe el brazo sí cruza por delante.
L9. Aprobado por la persona ("Me gusta así") tras probar una demo jugable aparte con las marionetas, el suelo y los árboles nuevos. Quedan como referencia el tamaño de los personajes, la inclinación (0,8), lo que se asoma la cámara (120 × 90 píxeles) y las luces: suaves de día (0,25) y fuertes de noche (1,3). La demo no usa el cliente real: falta verlo en el juego.
L10. Decisión: las poses se calculan en paralelo y con un tope de 3 ms por fotograma (`PuppetStage`). Con 100 unidades andando, calcularlas todas costaba 24 ms por fotograma y la demo bajaba a 21 FPS. Con el reparto da 101 FPS a 1920 × 1080 (RTX 3050, con el ordenador cargado), unas 23 poses por segundo cada una. En la segunda medida las unidades solo andan, sin la inteligencia improvisada de la demo. Falta medirlo en el juego.
L11. El decorado que quedaba en pixel art (edificios, construcciones, muebles y mazmorras, ids 100-590) se redibuja en cuatro partes en paralelo: `BuildingPuppet`, `LandmarkPuppet`, `PropPuppet` y `DungeonPropPuppet`, cada una con sus fichas en `client/data/*_cartoon.json`. `WorldObjectView.drawer_of` elige quién dibuja cada objeto. El pixel art se queda en el repositorio, pero ya no lo usa ningún objeto del mundo.
L12. Unión con `jc/integracion` (sonido, día y noche, clima e interfaz), sin conflictos. La suite del cliente se pasa en cuatro partes por la cola. Los fallos de tiempo (abrir el mapa, conexión perdida, lista de personajes) salieron con el ordenador cargado y pasan al repetirlos.
L13. Decisión: la lava y el ácido tienen luz propia (`glows` en `terrain_cartoon.json`) y no se apagan de noche. El shader del suelo compensa la luz de la hora, que llega por `CartoonGround.set_light`.
L14. Los 32 jefes de las ocho mazmorras tienen dibujo propio por `entry` y por fase, en `client/cartoon/bosses/`. Se dibujaron en dos partes en paralelo; por eso hay dos bases de ayuda (`boss_parts.gd` y `robed.gd`).
L15. La persona aprueba los jefes ("GENIAL LOS BOSSES") tras probarlos en `boss_sandbox.tscn`.
L16. Fluidez, sin terminar. Juego real a 1080p (`crowd_review.tscn`, otras sesiones en pausa): 146 FPS sin gente, 73 con 50 unidades y 39 con 100; el objetivo es 60. Frena la CPU (tarjeta: 2,4 ms de 24,7). Con 100 unidades, sin que anden se ahorran 7-10 ms; sin la interfaz, unos 7, casi todos en lo que queda para el final del fotograma; sin poses, unos 3-4. Descartado: la búsqueda de Godot bajo el ratón (`gui_disable_input` no cambia nada), las sombras, los nombres y las luces. Siguiente paso: ocultar la interfaz por partes para ver cuál se redibuja cuando las unidades andan, y sacar `_clip` y el nombre de `Control`. Aparte, `Minimap._draw` parece causar picos de unos 14 ms.
L17. Petición: "cuando rotan estamos como un poco bugueado: el brazo aparece, se quita". Causa: al girar, brazos, hombreras, capa, pelo y patas cambiaban de golpe de detrás del cuerpo a delante, y al andar un brazo podía hacerlo en cada paso. Además, media vuelta casi se acababa en tres fotogramas.
L18. Decisión: el cuerpo es la referencia (`is_the_body`) y lo que lo cruza tarda 0,12 s (`SWAP_SECONDS`): sigue entero detrás mientras sale por delante. El giro tiene un tope de 11 rad/s, la media vuelta pasa por la cara y se dibuja en cada fotograma. Regla para piezas nuevas: nada de `if` con el ángulo para enseñar una pieza; que crezca con `shows()` o `smoothstep`.
L19. En los jefes, brazos y piezas grandes ya cruzan el cuerpo poco a poco, pero varios conservan detalles que aparecen con un `if` del ángulo (cofres, bocas, cajas). Pendiente si se nota al jugar.
