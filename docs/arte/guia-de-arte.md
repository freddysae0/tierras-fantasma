# Arte del juego

## Decisión (2026-12-25): cartoon vectorial

La persona ha redefinido la dirección de arte. **Todo lo del mundo es cartoon vectorial dibujado por código** (`client/cartoon/`), en la línea de Among Us: siluetas de judía, contorno grueso y movimiento de goma. El pixel art LPC deja de usarse en el mundo. La interfaz del juego (HUD) sigue el mismo estilo, con dibujos vectoriales en `client/assets/ui/hud/`; los iconos se van redibujando en `client/assets/ui/skills/` y, mientras no lo estén, se ve el antiguo.

| Regla | Valor |
|---|---|
| **Cámara** | Ortográfica e inclinada: ni cenital ni plana. El suelo se ve al 80 % de su alto y lo que está en pie, entero |
| **Parallax** | Lo alto se inclina alejándose del centro de la cámara, más cuanto más alto |
| **Forma** | Bolas, judías y brazos de goma. Pocas piezas y grandes: se reconoce por la silueta |
| **Contorno** | Un solo tono muy oscuro y algo violeta, de unos 1,7 píxeles del mundo, alrededor de cada grupo de piezas y no de cada pieza |
| **Color** | Plano y saturado, con una sola sombra dura abajo a la derecha. Sin degradados ni textura en los cuerpos |
| **Luz** | Arriba a la izquierda. Las sombras caen abajo a la derecha |
| **Sombras** | Una proyectada (la silueta tumbada en el suelo) y una de contacto, difusa, bajo la base. Las que se cruzan no se suman |
| **Movimiento** | Anticipación, estirón y rebote. Los brazos cambian de largo; el volumen se conserva al aplastarse |
| **Ojos** | Blancos, con pupila grande, brillo y un párpado algo caído: abiertos del todo parecen de susto. Dicen hacia dónde mira, pestañean a menudo y se van a lo que pasa cerca. Al pestañear baja un párpado de piel: el ojo nunca desaparece. Los hombres no llevan pestañas; las mujeres, dos cortas |
| **Pelo y orejas** | El pelo pasa por encima de la oreja y baja por detrás. Nunca por delante, se mire desde donde se mire |
| **En reposo** | Las personas respiran y, cada pocos segundos, hacen un gesto al azar (`client/cartoon/idle_gesture.gd`): nunca el mismo dos veces seguidas ni uno que no pegue con lo que llevan en las manos. Cualquier otra cosa lo corta |
| **Suelo** | Manchas planas de bordes redondeados con un reborde más oscuro. Detalle suelto y escaso |
| **Lo que brilla** | La lava y el ácido tienen luz propia: de noche conservan su color (`glows` en `client/data/terrain_cartoon.json`) |
| **Jefes** | Cada uno tiene su propio dibujo; un test comprueba que no hay dos fichas iguales. Si la pelea cambia de fase, el dibujo puede cambiar con ella (`client/data/bosses_cartoon.json`) |

**Las piezas no se pintan: se describen.** Un personaje sale de su raza, su clase y su aspecto; una criatura, de su ficha en `client/data/creatures_cartoon.json`. Los colores y tamaños van en datos; el código solo sabe dibujar y mover.

Para verlas (todas abren ventana, pide permiso antes): las marionetas en `res://dev/cartoon_review.tscn`, los jefes en `res://dev/boss_review.tscn` los ojos en `res://dev/gaze_film.tscn` y las ciudades enteras en `res://dev/town_review.tscn`. Para cambiarlas viéndolas en vivo, `tools/client.ps1 taller`.

---

## Retratos y escenas de los menús (2026-12-25)

El estilo es kawaii **para adultos**: caras con carácter y proporciones creíbles, no muñecos con ojos redondos.

- **Cada raza se reconoce sin leer su nombre**, y su retrato cuenta algo de `docs/lore/razas.md`: el orco lleva el collar roto de cuando remaba como esclavo; el trol, la parte de la cara que tocó el sol, de piedra; el goblin, la lupa y la cadena de monedas.
- **Ojos con párpado, iris y brillo pequeño**, a la medida de la raza. Nunca dos círculos blancos.
- **Luz de un lado**: base, una sombra y un brillo planos, con la línea de tinta de siempre. Sin desenfoques: Godot no los dibuja en un SVG.
- **Por capas** (`tools/art/gen_portraits.py` → `client/data/portraits.json`): piel, cara, peinado, color de pelo, barba y cuerpo cambian de verdad. Para verlos todos: `python tools/art/gen_portraits.py <carpeta>`.
- El puerto de la entrada sale de `tools/art/gen_harbour.py`.

**Dónde va cada uno** (decisión de la persona, 2026-12-25): el retrato, en cualquier sitio donde se vea en grande la cara de un jugador: crear y elegir personaje, el marco de vida y maná (el nuestro y el de un jugador objetivo), la ficha y las caras del libro de Brechas. En el mundo se mueve el muñeco simplificado de `client/cartoon/`, que se queda como está, igual que las criaturas y los edificios. Los PNJ conservan su muñeco en el marco: su ropa dice su oficio.

# Histórico: pixel art LPC (hasta el 2026-12-25)

Lo que sigue ya no manda sobre el mundo. Se conserva porque la interfaz y los iconos salen de ese proceso, y por las licencias de las hojas LPC mientras estén en el repositorio.

## Decisión (2026-12-08)

- **Personajes:** el **generador LPC** ([Universal LPC Spritesheet Character Generator](https://liberatedpixelcup.github.io/Universal-LPC-Spritesheet-Character-Generator/)), siempre con el filtro de licencias en **CC0 + CC-BY + OGA-BY**. Ya vienen animados (andar, atacar, lanzar, disparar, morir) en 4 direcciones.
- **Todo lo demás** (terreno, naturaleza, construcciones, Brechas, objetos, iconos, criaturas, interfaz): **generado por Claude, pixel a pixel**, siguiendo la guía de estilo LPC para que case con los personajes.
- **Piezas de personaje que falten** (barbas de enano, rasgos de gnomo, detalles de raza): también las genera Claude, en estilo LPC. Al ser nuestras, sin restricciones de licencia.

## Guía de estilo (la oficial de LPC, que seguimos)

Fuente: [Liberated Pixel Cup styleguide](https://lpc.opengameart.org/static/LPC-Style-Guide/build/styleguide.html).

| Regla | Valor |
|---|---|
| **Rejilla** | Tiles de **32 × 32**, con subtiles de 16 × 16 si hace falta |
| **Perspectiva** | Cenital, unos 60°, **ortográfica**: las cosas no se hacen más pequeñas con la distancia |
| **Sombreado** | Estilo "toon": por bloques, con textura media o baja. Detalle, pero sin ruido |
| **Luz** | Desde arriba; si se inclina, un poco desde la izquierda |
| **Rampas de color** | Nunca del mismo tono: las sombras se desplazan hacia el morado más cercano y las luces hacia el amarillo más cercano |
| **Interiores y cuevas** | Colores más fríos y algo menos de contraste |
| **Sombras proyectadas** | Siempre color `#322125` al 60 % de opacidad |
| **Tramado (dithering)** | Casi nunca |
| **Contornos (objetos y tiles)** | Una versión más oscura del color, o un tono oscuro; **nunca negro** |
| **Contornos (personajes)** | Negro o casi negro |
| **Tiles** | Detalle en los bordes, centro de un solo color o un patrón muy sutil, y de vez en cuando un tile con detalle para romper la repetición |
| **Personajes** | Achatados y redondeados, unas dos cabezas y media de alto; la base cabe en 32 × 48 y con ropa en 48 × 64 (hoja en celdas de 64 × 64) |
| **Orden de las filas de animación** | Espalda, izquierda, frente, derecha |
| **Paleta** | No obligatoria; se toma como referencia la del set base LPC |
| **Objetos** | Con colores que se distingan del fondo |

## Cómo se genera lo nuestro

El pixel art no se dibuja con una herramienta: se **escribe**.

1. Cada pieza (un tile de hierba, un árbol, una espada) es un archivo de texto con su cuadrícula de colores, de una paleta fija.
2. Un script la convierte en PNG y monta los tilesets y las hojas de sprites.
3. Una **página de revisión** enseña las piezas a escala, junto a personajes LPC y sobre el terreno, antes de darlas por buenas.
4. En Godot: filtro de textura en "nearest" (sin suavizado), ajuste al píxel y escala de pantalla en múltiplos enteros.

**Qué hay que pintar:** el [catálogo de assets](catalogo-de-assets.md) lista todas las piezas (id, tamaño, variantes y versión). Manda sobre el inventario aproximado de más abajo.

**Cómo está montado (`tools/art/`):**

| Paso | Archivo | Qué hace |
|---|---|---|
| Paleta | `art/palettes/lpc.json` | Rampas de color de oscuro a claro; ninguna pieza usa colores de fuera |
| Pieza | `art/sprites/<grupo>/<id>.sprite` | Cabecera (id, tamaño, tipo, etiquetas, leyenda, variantes de paleta, colisión) y la cuadrícula de caracteres; los fotogramas se separan con `~~~` |
| Generadores | `tools/art/gen_*.py` | Escriben los `.sprite` de lo repetitivo con semilla fija (mismo resultado siempre) |
| Render y control | `python tools/art/build.py` | PNG en `art/build/png/` (no se versiona) y control de calidad de cada pieza; falla si una pieza incumple una regla |
| Lugares | `python tools/art/paint_blueprint.py <planta.json>` | Pinta la planta de una ciudad o una mazmorra con el arte real, sin abrir el juego (ver abajo) |
| Revisión | `python tools/art/review.py <grupo>` | Hoja con las piezas a escala, repetidas como en el mundo, junto a referencias LPC y un personaje LPC |
| Progreso | `python tools/art/catalog.py` | Cuánto del catálogo está pintado y aprobado |

**Control de calidad automático** (las reglas de la tabla de arriba que una máquina puede medir): tamaños múltiplos de 16, solo colores de la paleta, rampas con sombras hacia el morado y luces hacia el amarillo, nada de negro salvo en personajes, las únicas semitransparencias son la sombra `#322125` al 60 % y la niebla (`fx_mist`, con la opacidad de cada tono en `alphas` de `art/palettes/fx.json`), pocos colores por pieza, sin ruido ni tramado, tiles sin costuras, centro tranquilo en los tiles base, luz desde arriba, contraste con el suelo y margen transparente en los iconos. Lo que no se puede medir (si "se ve LPC") se decide en la hoja de revisión.

**Que no se note la repetición:** cada terreno es una textura de 128 × 128 (4 × 4 tiles) y el mundo usa el trozo `(x mod 4, y mod 4)`, con sus transiciones recortadas igual. Los detalles pequeños (flores, piedras, grietas) son calcomanías que el generador del mundo esparce con la semilla, fuera de la rejilla. Las líneas continuas en una textura se leen como tablas o vetas de madera: el campo arado se dibuja con montoncitos de tierra sueltos, no con franjas. Las reglas están en el [catálogo](catalogo-de-assets.md#reglas-de-los-conjuntos-de-terreno).

**Colisiones:** el movimiento es libre y las colisiones las calcula el servidor. Todo objeto que bloquea el paso lleva la etiqueta `blocks` y una forma en la cabecera de su sprite, en píxeles desde la esquina superior izquierda: `collision: rect x,y,w,h` o `collision: circle cx,cy,r`. Cubre solo la base (el tronco, no la copa), para que los personajes puedan pasar por detrás de la copa.

**Lugares y mazmorras.** Antes de dar por buena una planta de `server/data/s22_worldgen/structures/` o `server/data/s25_dungeons/`, píntala y mírala:

```powershell
python tools/art/export.py                                          # si has cambiado algún sprite
python tools/art/paint_blueprint.py <planta.json> --marks           # con las marcas y lo que no se pisa en rojo
python tools/art/paint_blueprint.py <planta.json> --night           # a oscuras, para ver las luces
```

Sale en `art/build/blueprints/`. Avisa de los objetos sin dibujo y de las marcas donde no se puede estar de pie. Usa las mismas reglas que el cliente (`TerrainWalls`, `TerrainArt` y `WorldObjectView`): si cambias unas, cambia las otras. Hay una ciudad y una mazmorra de ejemplo en `tools/art/tests/data/`.

**Objetos fijos en el cliente.** Se dibujan por código, con las fichas de `client/data/*_cartoon.json`. Los datos de cada objeto están en `shared/data/world_objects.json`: `art` (qué ficha usa), `footprint` (las casillas que ocupa), `frames` (su animación) y `light` (su luz, con radio en casillas y color). Con `footprint`, la posición del objeto es el borde de abajo de su base. Los edificios y árboles que tapan al jugador se vuelven semitransparentes. Las luces solo se encienden si hay un `CanvasModulate` que oscurezca el mundo, y como mucho 12 a la vez.

**Para que el volumen sea viable:**
- **Variantes por paleta:** una armadura, una roca o un árbol se dibujan una vez y salen en varios colores intercambiando la paleta (hierro, acero, bronce; árbol de verano, otoño, nevado).
- **Generadores con semilla para lo repetitivo:** variaciones de hierba, piedra, arbustos y rocas.
- **Por versiones:** la v0.1 solo necesita el terreno de un continente, la naturaleza básica, un pueblo, las Brechas y los iconos de las 4 profesiones de partida.

## Repetir la revisión de arte

Aplicar [Q3 y sus cinco pruebas](../proceso/criterio-de-calidad.md#q3--arte). Desde la raíz, con Pillow y NumPy instalados, ejecutar `python -m unittest discover -s tools/art/tests`. El exportador genera `client/assets/creature_art.json` a partir de las plantillas. El cliente usa ese índice hasta que recibe la ficha del servidor. Si cambia un ID o una clave, regenerar el índice con `python -c "import sys; sys.path.insert(0, 'tools/art'); from export import export_creature_art; export_creature_art()"`.

Las dos escenas de desarrollo abren ventana. Pedir permiso antes. Usar la ruta del ejecutable de Godot 4.7 en `$godot`.

```powershell
powershell -ExecutionPolicy Bypass -File tools/client.ps1 check
$out = Join-Path $PWD 'art/build/audit'
New-Item -ItemType Directory -Force $out | Out-Null
& $godot --path client --resolution 1920x1080 res://dev/cartoon_review.tscn -- --mute "--shots=$out"
& $godot --path client --resolution 960x540 res://dev/catalog_review.tscn -- --mute "--shots=$out"
```

- **Marionetas.** Una hoja por tema: `cartoon_races`, `classes`, `blow`, `cast`, `walk`, `fall`, `creatures` y `creature_moves`. Para sacar solo algunas: `$env:TF_PAGES='races,blow'`. En cada personaje, de frente, de lado y de espaldas:
  - Las dos manos se ven de frente y de espaldas. De perfil, el brazo lejano queda detrás del cuerpo.
  - En reposo, ningún brazo cruza el pecho. En el golpe sí.
  - Hombros y hombreras van por debajo de la barbilla: a su altura parecen mofletes.
  - El arma no tapa la cara en reposo.
  - De un fotograma al siguiente, ningún brazo salta de detrás del cuerpo a delante de la cara.
- **Criaturas pequeñas.** En una celda de 32 × 32, la marioneta vista de frente se queda en un borrón. La rata, el cuervo, la víbora y el cangrejo tienen esas vistas dibujadas a mano en `tools/art/gen_mobs_drawn.py`.
- **Sierpes grandes.** Un cuerpo largo visto de punta es un ovillo. El Cuélebre (`mob.lindworm`) tiene su propia marioneta en `tools/art/gen_mobs_lindworm.py`: de frente y de espaldas, los anillos se extienden a lo ancho y la cabeza va en alto. De espaldas mira a un lado para que se vea el hocico.
- **Catálogo.** Las páginas agrupan piezas por familia y número de cuadros. Las secuencias se muestran dos veces a 6 fotogramas por segundo y vuelven al inicio. Comparar ambas vueltas y mirar las transiciones. Es una velocidad de revisión para piezas que pueden tener ritmos distintos en el juego.
- **Partida.** Contrastar las hojas con el [bucle de calidad](../proceso/bucle-de-calidad.md). El paso fijo facilita comparar poses. Para juzgar tirones y correcciones hace falta observar el desplazamiento real. Registrar fallos por ID, corregir la fuente, regenerar y entregar las nuevas capturas al verificador.

## Inventario aproximado (lo que genera Claude)

| Grupo | Para la v0.1 | Completo |
|---|---|---|
| Terreno (hierba, tierra, agua, arena, nieve, transiciones) | ~60 tiles | ~300 |
| Naturaleza (árboles, rocas, arbustos, vetas, plantas recolectables) | ~30 | ~150 |
| Construcciones (casas, murallas, castillos, las Brechas) | ~40 | ~300 |
| Criaturas y enemigos (si el generador LPC no los cubre) | ~6 | ~60 |
| Iconos de objetos, materiales y habilidades | ~80 | ~600 |
| Interfaz (marcos, botones, barras, retratos) | ~30 | ~100 |
| Fuente bitmap con todos los caracteres del español (no se usan fuentes de terceros, ni siquiera OFL) | 1 fuente, ~110 caracteres | 2 tamaños |
| Piezas de personaje que falten en LPC | ~5 | ~30 |

## Personajes LPC: piezas comprobadas por raza
(Con el filtro de licencias; comprobado en los archivos de definición del repositorio.)

- Humanos: cuerpo y cabeza base (OGA-BY).
- Orcos: cabeza de orco (OGA-BY).
- Trolls: cabeza de troll (CC-BY).
- Goblins: cabeza de goblin (OGA-BY / CC-BY).
- No muertos: esqueleto y cuerpo de zombi (OGA-BY). El zombi de LPC solo tiene un cuerpo, así que `py tools/art/gen_char_undead.py` hace los dos: el masculino es el zombi con los colores de piel de LPC, para que tome el tono de la cabeza, y el femenino es el cuerpo femenino de LPC con sus heridas. `lpc_import.py` lo ejecuta solo. **No usar la cabeza de zombi** (solo CC-BY-SA / GPL).
- Elfos: orejas élficas "medium" (OGA-BY / CC-BY). **No usar "Elven ears"** (solo CC-BY-SA / GPL).
- Enanos: cuerpo, cabeza, pelo y ropa propios, derivados de las hojas LPC con `py tools/art/gen_char_dwarf.py` (6 píxeles más bajos y 4 más anchos; los pies no se mueven). Todas las capas se cortan por el mismo sitio, así que la ropa encaja. Al añadir o cambiar una capa LPC, `lpc_import.py` genera también la de enano. Las barbas (`char.beard_dwarf`) bajan con la cabeza.
- Gnomos: orejas y nariz grandes propias sobre el cuerpo humano.
- Ropa y armaduras: pantalones, botas, armadura de placas y de cuero tienen opción OGA-BY.

**Obligaciones:**
- Un archivo `CREDITOS.md` en el juego con los autores de todas las piezas LPC usadas (el generador exporta la lista).
- Las piezas LPC vienen en blanco y se colorean con paletas: en el generador al exportar, o en Godot con un shader de intercambio de paleta. Así salen los tonos de piel de cada raza (orco verde, troll gris, no muerto pálido).

## Investigación anterior (descartada)
Se revisaron tiles compatibles con LPC, Mage City Arcanos, los iconos de Idylwild y packs de pago (Raven Fantasy, Minifantasy, Oryx). No se usan: todo lo que no son personajes lo genera Claude. La escena de prueba que se montó con esos recursos se quedó fuera del repo (en la carpeta del canal, `Juego del curso/assets-prueba/`), solo como referencia de escala y calidad.
