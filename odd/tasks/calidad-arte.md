# Calidad del arte existente

Revisión de client/assets y sus generadores. Se actualizan las claves visuales de los objetos. Sin cambios en la lógica del servidor ni eventos de producción. Medir cobertura y fallos en local.

## Specs

- S1 «defínelos tú mismo y regístralos en el archivo que tenemos ya para parámetros de calidad». Ampliar Q3 con pruebas observables.
- S2 «mires cada uno de los assets que ya existen» y «clasificar si es pequeño de arreglar o grande». Inventariar por ruta, revisar hojas, registrar defectos y alcance.
- S3 «Las animaciones, que la animación no sea fluida» y «crear el asset directamente». Reproducir fallos, corregir fuentes y comprobar exportación y ciclos en cliente.
- S4 «Luego un verificador se va a encargar de mirar si cumple con el estándar de arte». Repetir ante rechazo y registrar pruebas por criterio.
- S5 «continuar desde donde se quedó». Cerrar T10 y lo que el bucle de juego vio en el arte: humano y enano se distinguen poco en la creación de personaje (`client/build/partidas/prueba3/hoja_03.png`, `hoja_04.png`). Aceptación: a escala de juego y con los mismos rasgos se distinguen por silueta, en los dos cuerpos y en las cuatro direcciones, sin romper las capas de ropa. Solo con piezas LPC de licencia CC0, CC-BY u OGA-BY, o dibujo propio.

Fallos de la pasada 1 de T6 (b75ac4f). Pruebas A1-A5 de Q3.

- S6 · A1, A3. No muerto: `body_zombie_female` es idéntico al masculino y asoma por fuera de la ropa; en los dos cuerpos, la cabeza es gris y las manos son color carne. Aceptación: el cuerpo femenino encaja con toda la ropa femenina en las cuatro direcciones, y cabeza, brazos y piernas comparten tono. Mismas licencias que S5.
- S7 · A4. Pose final de muerte: de perfil, los cuadrúpedos acaban de pie (el ciervo) o con las patas abajo; cuervo y murciélago flotan sobre su sombra; de frente y de espaldas, los humanoides de `gen_mobs_rigs.py` quedan erguidos. Aceptación: en la última pose de las filas 12-15, toda criatura, montura y mascota se lee como caída y apoyada en su sombra. Un test lo mide en todas y en las cuatro filas.
- S8 · A1. Faltan en las dos fuentes `·`, `ö`, `…` y `º`. Aceptación: un test comprueba que las fuentes dibujan todos los caracteres de `client/i18n/es.json`, de los datos de texto del servidor en español y de los créditos.
- S9 · A2. `mob.plague_rat`, `mob.crow`, `mob.crab` y `mob.snake` no se reconocen de frente. La caléndula usa el dibujo de la milenrama. Aceptación: sin el nombre, cada una se reconoce a escala de juego sobre suelo claro y oscuro, también nadando; la caléndula tiene dibujo propio, acorde con su icono naranja.
- S10 · A1. Las fuentes no tienen `×`, `—`, `↑` ni `↓`, que el cliente escribe desde el código, ni `ç à è ì ò ù ï`, que `names.json` permite en los nombres. Aceptación: las dos fuentes los dibujan; el test cubre también todo carácter que admite `server/data/s02_characters/names.json` y los textos escritos en el código del cliente.

Fallos de la pasada 2 de T6 (efb8d53).

- S11 · A2. El Cuélebre (`mob.lindworm`), jefe de nivel 28, es de frente un ovillo verde sin cabeza, y de espaldas es flojo. Aceptación: de frente y de espaldas, en marcha, ataque, daño y muerte, se reconoce como una serpiente-dragón con cabeza, y de frente se le ve la cara. Parece un jefe.
- S12 · A2. El fuego fatuo muerto no deja nada: su nombre flota sobre el suelo vacío. Aceptación: `will_o_wisp` y `bog_wisp` terminan en una brasa o mancha que se ve sobre hierba, barro, nieve y pantano, y que no parece uno vivo.
- S13 · A2, A3, A5. Piezas que el cliente aún no carga: la cascada deja franjas transparentes entre columnas y su espuma parece una cinta; `fx.mist` es opaca y parece nieve; las enredaderas de `fx.nature` se pierden sobre la hierba. Aceptación: la cascada es continua con 1, 2 y 3 casillas de ancho; a través de la niebla se ve el suelo; las enredaderas se distinguen sobre hierba.

## Tasks

T1 | S1 | Estándar Q3, principal | verificada | 983fe3d

T2 | S2-S3 | Criaturas y PNJ, principal | verificada | 1e5f59f, 26ed87c

T3 | S2-S3 | Entorno y edificios, escritor | verificada | d37a3aa, 3f17372

T4 | S2-S3 | UI, iconos, fuentes y efectos, escritor | verificada | 65c81a3, f553332

T5 | S2-S3 | Personajes y prueba en cliente, principal | verificada | 8c79371, 5e161c7, 565f3ad

T6 | S4 | Revisión independiente, verificador | pasada 3 aceptada (L12) | pendiente

T7 | S2-S3 | Asociar las 117 claves de icono de objetos reales a los PNG existentes según nombre y tipo. Comprobar cada entrada y documentar aproximaciones | escritor | verificada | ee8f6c8

T8 | S3 | Crear iconos propios para los objetos cuyo tipo no se reconoce en las aproximaciones de T7. Revisar la hoja por ID | escritor | verificada | f13b21a

T9 | S2-S3 | Resolver el primer fotograma de criaturas antes de recibir la plantilla. Verificar los ID reales y el servidor simulado | principal | verificada | 3f17372

T10 | S3-S4 | Mantener visibles las criaturas pequeñas al nadar y comprobar en zona 8 | principal | verificada | 69fe4d3

T11 | S5 | Distinguir humano y enano | escritor | verificada | b75ac4f

T12 | S6-S9 | Corregir lo rechazado en la pasada 1 | escritor | verificada

T13 | S10 | Completar las fuentes | escritor | verificada

T14 | S11-S13 | Corregir lo rechazado en la pasada 2 | escritor | verificada

## Log

L1

> Hola, ¿cómo estás? Espero que estés bien. Vamos a hacer una cosa muy interesante. Tenemos este proyecto. Quisiera que revises los assets, sprites del juego, sobre todo los NPCs, los mobs. Bueno, y otros assets. Y quisiera que le dieras una vuelta y revisaras la calidad del juego. Vamos a definir primero unos parámetros de calidad para estos assets. Si puedes defínelos tú mismo y regístralos en el archivo que tenemos ya para parámetros de calidad. Pero estos serían de art. Entonces vamos a hacer un loop en el cual necesito que tú mires cada uno de los assets que ya existen, hagas apuntes cada cosa que veas que esté fea, que esté roto el asset, que no sea concordante. Las animaciones, que la animación no sea fluida. Entonces hay que revisar cada una de estas cosas. Vas a clasificar si es pequeño de arreglar o grande. Y vamos a resolverlo siguiendo el patrón de diseño de ODD que tenemos en el repo. Entonces, luego de eso pues ya vas a crear el asset directamente. Luego un verificador se va a encargar de mirar si cumple con el estándar de arte. Que te repito, debes definir ahora. Vale, en el caso de que no lo cumpla, pues volvemos a repasar el archivo así hasta que lo cumpla

### L2 · Inventario y primera pasada

Revisión grande por las dependencias entre generadores, datos y cliente. Se revisaron las 2.746 imágenes de juego iniciales de `client/assets`. Se excluyen los recursos internos del complemento de pruebas GUT. Tras dibujar 19 iconos hay 2.765 PNG. Cada ID y sus variantes se localizan en el manifiesto y en las hojas generadas según la [guía](../../docs/arte/guia-de-arte.md#repetir-la-revisión-de-arte).

| Familia | PNG iniciales | Prueba y hallazgo |
|---|---:|---|
| Criaturas, monturas y mascotas | 44 | 56 celdas activas por hoja. Marcha de frente, espalda y perfiles. Revisar también el cuadro 3 de muerte y el paso de 3 a 0 de marcha. |
| Personajes | 93 | 33 piezas propias y 60 capas LPC. Cuatro hojas vacías. Se probaron los dos cuerpos de ocho razas y ocho oficios sobre dos razas. |
| Terreno y edificios | 1.409 | 1.017 PNG de terreno y 392 de edificios. Bases repetidas en 3 × 3, variantes y máscaras. Sin costuras visibles en la muestra. |
| Naturaleza y accesorios | 343 | 161 de naturaleza y 182 de accesorios. Cinco siluetas tocaban el límite de la celda. |
| Interfaz, fuentes e iconos | 674 | 163 de interfaz, dos atlas de fuente y 509 iconos. Flechas coincidentes de botón y barra de desplazamiento intencionales. Revisar los objetos en mochila además de las hojas. |
| Efectos | 183 | La lluvia se desplazaba horizontalmente −4, −4, −4 y +12 píxeles. Se corrigió el cierre. |

### L3 · Defectos y correcciones

| Tamaño ODD | ID o zona | Evidencia y resultado |
|---|---|---|
| Pequeño | `body_zombie` y `torso_jacket_tabard`, ambos cuerpos | El importador buscaba un archivo plano. Lee la variante zombi y el tabardo granate de las carpetas LPC acreditadas. Comprobados los nueve cuadros de cada fila de marcha. |
| Grande | Cuadrúpedos y humanoides de `gen_mobs_rigs.py` | La oscilación valía cero en los cuatro pasos. Ahora alterna apoyo y elevación. En las filas 13 y 15 de muerte el cuerpo quedaba erguido. Se ajustaron caída y sombra. Ojos más legibles en `mob.cultist` y `mob.highwayman`. Se regeneraron 27 PNG modificados. |
| Grande | Cliente de criaturas | Solo se usaba la marcha y se giraban los cadáveres. El cliente reproduce ataque físico, daño y muerte y mantiene la pose final. Las dos celdas vacías de daño no se reproducen. Las monturas y mascotas conservan su prefijo. |
| Pequeño | PNJ y retrato | Vendedor y posadero coincidían, al igual que instructor de profesión y maestro de vuelo. Ahora se distinguen por ropa y pelo. El verificador rechazó la simulación por usar plantilla 0. Se corrigieron ambas fichas y se sustituyó la silueta del jugador por su retrato racial. |
| Pequeño | Drago, helechos 0 y 2, nieve 0 y lirio recogido | Margen de 0 a 1–2 píxeles. Ocho PNG afectados al regenerar variantes. Las rocas de ambos tamaños, juncos y cactus ahora cargan su variante 0. |
| Pequeño | `fx.rain#3` → `#0` | Caída vertical de 16 píxeles por paso, también al cerrar. |
| Pequeño | Inventario | Cinco cuadrados blancos en la partida simulada. La casilla conserva la textura mientras muestra el objeto. Confirmado con captura antes y después. |
| Grande | 117 objetos reales | Las 117 claves anteriores carecían de PNG. Se actualizó solo `icon_key`. Nuevos dibujos para 11, 13, 109, 112, 113, 122, 123, 148, 216, 253, 302, 411, 417, 506, 600, 604, 605, 606 y 18004. Las ballestas 126 y 146 comparten icono. En 1, 125, 240, 243, 250, 254, 308 y 406 el material o color es aproximado. |
| Grande | Primera aparición | Los ID de lobo y jabalí estaban invertidos en la espera de la ficha real. Faltaban los demás. El índice local exporta 15 claves de criaturas. La respuesta del servidor prevalece. |
| Pequeño | Liebre y rata en agua | En zona 8 el recorte de 14 píxeles ocultaba las 32 poses de marcha. Se adapta el recorte a la celda y se mueve con él la onda. Las 32 poses conservan al menos tres filas visibles en la prueba del cliente. |

### L4 · Pasadas del verificador

- A1 y A2. Se corrigieron capas transparentes, ropa repetida, miniaturas blancas y rutas provisionales. El verificador aceptó el índice real, los 117 iconos y las capturas del servidor simulado tras repetirlas.
- A3 y A5. Se comprobaron los márgenes de naturaleza, la repetición de suelo, los iconos en la mochila y la composición de las capas. Las 151 capturas del catálogo previo a los 19 iconos se distribuyen en 39 páginas. Las animadas repiten dos ciclos y cierran en el primer cuadro. Los nuevos iconos se revisaron en la hoja completa de objetos.
- A4. El muestreo inicial a 6 Hz omitía poses LPC. Se repitió a 8 Hz y se observaron ocho estados por ciclo. La galería final añade 96 capturas con suelo desplazado a las 168 de poses. Repetir a paso fijo permite distinguir una captura retrasada de una pose ausente. No demuestra el rendimiento de red.

### L5 · Relevo (2026-12-15)

> ¿Te acuerdas que te dije que Codex iba a ser lo de arte? Bueno, Codex se quedó sin tokens. Entonces vas a intentar ver su trabajo y continuar desde donde se quedó. Todo esto lo hará un subagente, por supuesto.

Codex lo dejó en 69fe4d3, con T6 y T10 abiertas. Sigue un subagente de Claude en la misma rama. T6 la hará otro distinto cuando acabe.

### L6 · Cierre de T10 y T11 (2026-12-15)

- **T10.** Zona 8 con servidor real. Antes (`partidas/zonas1/zona-8`), liebre, rata y cuervo eran solo la onda. Después (`partidas/arte-t10/zona-8`) se ven los tres. El arreglo de 69fe4d3 basta.
- **T11.** Grande. Humano y enano sin barba compartían todas las hojas. `gen_char_dwarf.py` deriva 42 hojas de las LPC acreditadas: 6 píxeles más bajas y unos 4 más anchas de cuerpo, con los pies en el mismo sitio. Cuerpo y ropa se cortan igual. Las barbas bajan con la cabeza. Test de silueta en rojo (72 fallos) y después en verde, en los dos cuerpos, cuatro direcciones y nueve cuadros. Capturas en `partidas/arte-t11` y `art/build/audit/t11*`.
- **Pendiente.** Adaptar al enano capas, tabardos, runas y armas cuando entren en el manifiesto. Píxel suelto en `legs_armour_female` (marcha a la izquierda, cuadro 0). El gnomo usa el cuerpo humano. `lpc_import.py` completo, sin ejecutar: Git rechaza el clon del generador por pertenecer a otro usuario.

### L7 · Pasada 1 de T6: rechazada (2026-12-15)

Diez fallos. S5 cumple. Van a T12 los de dibujo (S6-S9). Los del cliente (pies cortados, combate y muerte de personajes sin animar, retrato del objetivo, iconos deformados, patinaje) están en `calidad-del-juego.md`, S22-S26, en la rama `feature/bucle-de-calidad`. La interfaz del mundo ya se arreglaba allí (S7-S9). Corrige a L3: la muerte de perfil de los cuadrúpedos no estaba resuelta.

Sin mirar todavía: edificios de elfos, gnomos, trolls, goblins y no muertos, murallas, torres, acantilados, puentes, cascadas y efectos en movimiento.

### L8 · T12 (2026-12-15)

- **S6.** `gen_char_undead.py` genera los dos cuerpos de no muerto con los colores de piel de LPC. `test_undead`: 448 fallos, después OK.
- **S7.** Muertes rehechas en las marionetas. `test_mob_death`: 127 fallos, después OK. Excepciones: los dos fuegos fatuos se apagan y el kraken se hunde; no dejan cuerpo.
- **S8.** `·`, `ö`, `…` y `º` en las dos fuentes. Godot se cierra a veces al importarlas (1 de 10, también con las anteriores).
- **S9.** Frente y espalda de rata, cuervo, víbora y cangrejo en `gen_mobs_drawn.py`; caléndula propia. `test_small_fronts`: 113 fallos y 1 error, después OK. La más floja es la víbora de perfil nadando.
- 46 tests de arte OK. `lpc_import.py` ejecutado entero sin red: el enano no cambia. Sin comprobar en partida real.

### L9 · T13 (2026-12-15)

18 glifos más en las dos fuentes (135): `× — ↑ ↓`, `ç à è ì ò ù ï` y sus mayúsculas, porque el servidor pone en mayúscula la primera letra del nombre (R9). Corrige a S10: las letras admitidas no están en `names.json`, sino en `names.cpp` (R8). El test las lee de ahí y recorre también los textos del código del cliente. `test_font`: 2 fallos, después OK. Los 117 glifos anteriores no cambian. Arte: 47 tests OK. Sin comprobar en partida real.

### L10 · Pasada 2 de T6: rechazada (2026-12-15)

Cumplen S1-S3, S5, S6, S8, S9 y S10; S7, salvo el fuego fatuo. Edificios de las cinco razas que faltaban, murallas, torres, acantilados y puentes: bien. Licencias: cumplen. Fallos nuevos: S11, S12 y S13 aquí; S36, S37 y S38 en `calidad-del-juego.md`. El cliente no carga todavía `build.*`, `fx.*`, `prop.*` ni `breach.*`. Sin mirar: `prop.*`, Brechas y transiciones de terreno una a una.

### L11 · T14 (2026-12-15)

- **S11.** El Cuélebre tiene marioneta propia (`gen_mobs_lindworm.py`), con cuello alzado, cara, cuernos y anillos a lo ancho. `test_lindworm`: 56 fallos, después OK.
- **S12.** Los fuegos fatuos dejan una brasa y dejan de ser excepción; solo queda el kraken. `test_wisp_ember`: 40 fallos, después OK.
- **S13.** Cascada continua, niebla translúcida y enredaderas con borde. `test_water_mist_vines`: 20 fallos, después OK. La guía y el control automático admiten una segunda semitransparencia, solo la de la niebla: el cliente no debe bajarle más la opacidad. Sobre nieve casi no se distingue.
- Arte: 58 tests OK. Sin comprobar en partida real.

### L12 · Pasada 3 de T6: aceptada (2026-12-15)

S1-S13 cumplen. Q3 no cumple todavía por cómo enseña el cliente el arte: S45-S49 de `calidad-del-juego.md`. Quedan para cuando se carguen o se usen: raya oscura en las uniones de `prop.dock` y `prop.fence_stone`; `prop.shipwreck` flota sobre su sombra; `mob.fox`, `mob.basilisk` y `mob.wyvern` son flojos de frente.
