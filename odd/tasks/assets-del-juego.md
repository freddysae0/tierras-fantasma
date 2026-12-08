# Assets del juego
Definir en una spec todos los assets que necesita Tierras Fantasma y producirlos (pintarlos y controlar su calidad frente al estilo LPC del juego), por lotes. Fuera de alcance: los personajes del generador LPC (solo se dibujan las piezas que faltan) y la integración en Godot (la hace el cliente; aquí se entregan PNG, tilesets y datos).
Rama: feature/assets-del-juego · Runner de tests: `python -m unittest discover -s tools/art/tests` · Build y control de calidad: `python tools/art/build.py` · Progreso: `python tools/art/catalog.py`

## Specs
S1. Spec de todos los assets: "Primero vamos a definir todos los assets. Necesarios en una spec. Entiendo que van a ser muchos, pero quiero que los definas en la spec."
    Aceptación: `docs/arte/catalogo-de-assets.md` lista cada pieza con id, tamaño, variantes, unidades y versión; cubre terreno, naturaleza, construcciones, Brechas, criaturas, iconos, interfaz, fuente, piezas de personaje y efectos; `tools/art/catalog.py` lo lee y sus totales cuadran con el resumen del documento. Comprobación: `python tools/art/catalog.py`.
S2. Desarrollo: "empieza con el proceso de desarrollo de esos assets, que sería, bueno, pintarlos". Cada pieza se escribe como datos (`art/sprites/**/*.sprite`, paleta fija `art/palettes/lpc.json`), a mano o con un generador con semilla, y un script la convierte en PNG.
    Aceptación: `python tools/art/build.py` renderiza todas las piezas a `art/build/png/` sin errores; los generadores son deterministas (repetir no cambia ningún archivo: `git status` limpio tras regenerar).
S3. Control de calidad automático: "y controlar su calidad con respecto al estilo que tenemos en el juego". Las reglas objetivas de la guía LPC se comprueban en cada pieza: tamaño múltiplo de 16 (tiles de 32 × 32), solo colores de la paleta, rampas con sombras hacia el morado y luces hacia el amarillo, contornos nunca negros (salvo personajes), la única semitransparencia es la sombra `#322125` al 60 %, pocos colores (sombreado por bloques), sin ruido ni tramado, tiles sin costuras al repetirse, centro tranquilo en los tiles base, luz desde arriba en objetos e iconos, contraste con el suelo, margen transparente en iconos.
    Aceptación: `build.py` sale con código 1 si una pieza incumple una regla; tests de cada regla en `tools/art/tests/`.
S4. Control de calidad visual: lo que la máquina no juzga (si "se ve LPC") se revisa en una hoja con las piezas a escala, repetidas como en el mundo y junto a las referencias LPC y un personaje LPC.
    Aceptación: `python tools/art/review.py <grupo>` genera `art/build/review/<grupo>.png`; cada lote queda aprobado o con sus correcciones apuntadas en el Log.
S5. Colisiones (decisión del 2026-12-08, movimiento libre y colisiones en el servidor): todo objeto que bloquea el paso lleva la etiqueta `blocks` y una forma `collision: rect x,y,w,h` o `circle cx,cy,r` en la base.
    Aceptación: el control de calidad rechaza un objeto `blocks` sin forma o con la forma fuera del sprite (test).
S6. Fuente propia (decisión del 2026-12-08: "Que la dibuje Claude"): fuente bitmap estilo LPC con los 113 caracteres de la sección 9 del catálogo, en 2 tamaños, exportada como BMFont (`.fnt` + PNG) para Godot.
    Aceptación: el `.fnt` carga en Godot como `FontFile` y escribe todos los caracteres del español.
S7. Producción por lotes, en el orden del catálogo ("Orden de producción"): cada lote se genera, pasa S3, pasa S4 y se hace commit.
    Aceptación: `catalog.py` muestra el avance; cada lote tiene su línea en Tasks con su commit.

## Tasks
- T1 | S1 | principal: catálogo completo `docs/arte/catalogo-de-assets.md` y `tools/art/catalog.py` | hecho | commit: 7ca214a
- T2 | S2-S3, S5 | principal: formato `.sprite`, paleta, render (`build.py`), control de calidad (`checks.py`) y tests | hecho | commit: 7ca214a
- T3 | S4 | principal: hoja de revisión (`review.py`) | hecho | commit: 7ca214a
- T4 | S7 | principal: lote 1a · terreno base v0.1 (36 tiles: hierba, tierra, arena, roca, adoquín, campo, suelo de Brecha, agua somera y profunda animadas) con `gen_terrain.py` | hecho | commit: f47e642
- T5 | S7 | principal: lote 1b · transiciones v0.1 (9 parejas × 16, esquinas de Godot) con `gen_transitions.py` | hecho | commit: 8e919b9
- T6 | S7 | principal: lote 1c · acantilado de tierra, espuma, huellas y puente de madera | pendiente | commit: —
- T7 | S7, S5 | principal: lote 2 · naturaleza v0.1 (árboles con variantes de estación, arbustos, rocas, vetas, hierbas) | pendiente | commit: —
- T8 | S7, S5 | principal: lote 3 · pueblo humano y objetos de oficio v0.1 | pendiente | commit: —
- T9 | S7, S5 | principal: lote 4 · las Brechas | pendiente | commit: —
- T10 | S7 | principal: lote 5 · iconos v0.1 | pendiente | commit: —
- T11 | S7, S6 | principal: lote 6 · interfaz y fuente v0.1 (incluye el exportador BMFont) | pendiente | commit: —
- T12 | S7 | principal: lote 7 · criaturas y piezas de personaje v0.1 | pendiente | commit: —
- T13 | S7 | principal: lote 8 · efectos v0.1 | pendiente | commit: —
- T14 | S1-S7 | principal: exportar tilesets y hojas para Godot (`client/assets/`), cuando exista el proyecto del cliente | pendiente | commit: —

## Log
L1. Petición original, palabra por palabra: "y le digo, mira, vas a encargarte de desarrollar todos los assets que vamos a necesitar. Primero vamos a definir todos los assets. Necesarios en una spec. Entiendo que van a ser muchos, pero quiero que los definas en la spec. Y luego que crees la spec y eso, empieza con el proceso de desarrollo de esos assets, que sería, bueno, pintarlos y controlar su calidad con respecto al estilo que tenemos en el juego."
L2. Clasificación: grande (cientos de piezas, varias sesiones). Rama propia en un worktree (`../tierras-fantasma-arte`) para no mezclarse con el trabajo del servidor y del cliente en el checkout principal.
L3. El catálogo da ≈ 980 piezas para la v0.1 y ≈ 2.370 en el juego completo (la guía estimaba ~280 y ~1.500: el terreno con transiciones de 16 tiles y las construcciones modulares por raza multiplican). Manda el catálogo; la tabla de la guía queda como estimación inicial.
L4. Mensaje de la sesión "Cliente para tierras fantasmas" (2026-12-08): movimiento libre en 8 direcciones y red ENet; los personajes usan la animación LPC de la dirección más cercana; el servidor calcula colisiones, así que cada objeto que bloquea necesita su forma de colisión → S5.
L5. Mensaje de la misma sesión: Freddy decide que la fuente la dibuje Claude ("Que la dibuje Claude"), sin fuentes de terceros → S6 y sección 9 del catálogo. Formato elegido: BMFont `.fnt` + PNG (Godot 4 lo importa sin plugins).
L6. Paleta: el control de rampas encontró tres rampas "planas" (roca, madera, flor blanca: dos tonos seguidos con el mismo matiz) y se corrigieron. La rampa de hierba sale de la del set base LPC (`#2f8136` como tono base).
L7. Control de costuras: la primera versión (comparar el borde con la media) daba falsos positivos con grietas y surcos que cruzan el borde. Ahora compara la línea del borde con todas las líneas paralelas del interior: falla solo si la costura destaca sobre todas.
L8. Revisión visual del lote 1a frente a LPC: hierba, arena, adoquín y campo, bien. Corregido: las piedrecitas grises de la tierra parecían ruido (ahora terrones del color de la tierra y solo una piedra en una variante); el agua era plana (olas más grandes que suben, rompen y desaparecen en 4 fotogramas); las grietas de la Brecha parecían gusanos (ahora quebradas, hacia abajo, con borde oscuro y un punto de luz). Pendiente de pulir más adelante: la roca es correcta pero sosa (le falta volumen de lajas).
L9. Petición: "Sí, sigue" (seguir con las transiciones, lote 1b).
L10. Lote 1b: 144 tiles de transición (`art/sprites/terrain/t/<pareja>/NN.sprite`, índice = TL + 2·TR + 4·BL + 8·BR, el sistema de esquinas de Godot). Cada píxel mezcla las 4 esquinas con una curva suave más ruido que se repite cada 32 px, así que dos tiles que comparten borde casan sin escalón (test que lo comprueba en las 16 × 16 combinaciones). El interior copia el tile base tranquilo (@0) de cada terreno; en el borde, el terreno de arriba lleva un labio claro y un lado oscuro hacia abajo, y el de abajo, la sombra. Las transiciones con agua tienen 4 fotogramas, como el agua. La hoja de revisión monta un mapa con esquinas al azar, como el generador del mundo. Revisión visual: encajan en todos los mapas; el borde salía liso y se le añadieron briznas de hierba que asoman (como en LPC). Pendiente para cuando haya mundo: que el interior de una transición use también las variantes con detalle, porque ahora repite siempre el @0.
L11. Corrección: dos ids no casaban con el catálogo (`grass_breach` y `water_shallow_deep`) y el progreso contaba cada fotograma de las transiciones de agua como una pieza. Ahora los fotogramas solo cuentan en las filas que cuentan fotogramas ("4 fotogramas"). Progreso tras el lote 1b: 180 de 982 piezas de la v0.1.
