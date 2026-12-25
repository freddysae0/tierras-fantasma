# Catálogo de assets · Tierras Fantasma

Lista **completa** de las piezas de arte que necesita el juego, con su identificador, su tamaño y la versión en que hacen falta. Es la spec de lo que se pinta: lo que no está aquí no se pinta, y lo que se pinta lleva el `id` de aquí.

Complementa a la [guía de arte](guia-de-arte.md) (estilo LPC, reglas y cómo se generan las piezas). Las piezas siguen el proceso de [`odd/tasks/assets-del-juego.md`](../../odd/tasks/assets-del-juego.md).

## Cómo se lee

- **id:** nombre de la pieza en el código y en `art/sprites/`. Puntos para los grupos (`terrain.grass`). Las variantes salen como `id@variante` (`nature.oak@autumn`) y los fotogramas como `id#n`.
- **Tamaño:** en píxeles, siempre múltiplo de 16. Los tiles de terreno son de 32 × 32.
- **Variantes:** se dibujan una vez y salen por **cambio de paleta** (`palette`), por **generador con semilla** (`seed`) o son dibujos distintos (`draw`).
- **Uds:** número de PNG que salen de la fila (variantes × fotogramas). Es lo que cuenta el progreso.
- **Versión:** la primera versión del juego que la necesita (`0.1`, `0.2`, `0.3`, `+` = más adelante).
- **Colisión:** el movimiento es libre y el servidor calcula las colisiones, así que todo lo que bloquea el paso (árboles, rocas, construcciones, Brechas, objetos grandes) lleva en su sprite la etiqueta `blocks` y una forma de colisión en la base (`rect` o `circle`, ver la guía de arte). El control de calidad lo exige.
- El progreso real lo calcula `python tools/art/catalog.py` (cuenta lo que ya está pintado y ha pasado el control de calidad).

### Reglas de los conjuntos de terreno

- **Textura, no tile suelto:** cada terreno es **una textura de 128 × 128** que se repite sin costuras (4 × 4 tiles de 32 × 32). El mundo pone en la casilla `(x, y)` el trozo `(x mod 4, y mod 4)` de la textura. Así el dibujo se repite cada 128 px en vez de cada tile y no se ve la rejilla. (Decisión del 2026-12-08: con tiles de 32 px repetidos se notaba la repetición, sobre todo en el agua.)
- **Detalles sueltos:** flores, piedras, matojos, conchas o grietas no van dentro de las texturas. Son **calcomanías** de 16 × 16 (`terrain.decal_*`) que el generador del mundo esparce con la semilla en posiciones libres, sin alinearse a la rejilla.
- **Transición:** el terreno A sobre el B con el sistema de **esquinas de Godot** (*match corners*): **16 formas** por pareja, índice = TL + 2·TR + 4·BL + 8·BR (1 = esa esquina es A). Cada forma es una hoja de 128 × 128 con la misma forma en sus 16 casillas, cada una rellena con su trozo de las texturas, y el mundo coge la casilla `(x mod 4, y mod 4)`, igual que con el terreno liso. Siempre se dibuja el terreno "de encima" sobre el de debajo.
- **Animados:** el agua y la lava llevan 4 fotogramas a 6 fps (la textura entera y sus transiciones).
- **Acantilados:** 20 piezas por material (caras, esquinas interiores y exteriores, remates y rampa).

---

## 1. Terreno

### 1.1 Terrenos base (32 × 32)

| id | Qué es | Tamaño | Variantes | Uds | Versión |
|---|---|---|---|---|---|
| terrain.grass | Hierba templada (bosque templado, valles de San Borondón) | 128×128 | 1 textura (4×4 tiles) | 1 | 0.1 |
| terrain.dirt | Tierra apisonada (caminos, plazas de aldea) | 128×128 | 1 textura (4×4 tiles) | 1 | 0.1 |
| terrain.sand | Arena de playa | 128×128 | 1 textura (4×4 tiles) | 1 | 0.1 |
| terrain.water_shallow | Agua poco profunda, animada | 128×128 | 4 fotogramas | 4 | 0.1 |
| terrain.water_deep | Agua profunda (mar y lagos), animada | 128×128 | 4 fotogramas | 4 | 0.1 |
| terrain.rock | Roca desnuda de montaña (granito) | 128×128 | 1 textura (4×4 tiles) | 1 | 0.1 |
| terrain.cobble | Adoquín de pueblo | 128×128 | 1 textura (4×4 tiles) | 1 | 0.1 |
| terrain.farmland | Campo arado | 128×128 | 1 textura (4×4 tiles) | 1 | 0.1 |
| terrain.breach_ground | Suelo rasgado por una Brecha (tierra agrietada con luz del Otro Mundo) | 128×128 | 1 textura (4×4 tiles) | 1 | 0.1 |
| terrain.grass_dry | Hierba seca (estepa) | 128×128 | 1 textura (4×4 tiles) | 1 | 0.2 |
| terrain.moss | Musgo y líquenes (tundra, taiga) | 128×128 | 1 textura (4×4 tiles) | 1 | 0.2 |
| terrain.mud | Barro y turba (pantano) | 128×128 | 1 textura (4×4 tiles) | 1 | 0.2 |
| terrain.water_swamp | Agua de pantano, animada | 128×128 | 4 fotogramas | 4 | 0.2 |
| terrain.snow | Nieve | 128×128 | 1 textura (4×4 tiles) | 1 | 0.2 |
| terrain.ice | Hielo | 128×128 | 1 textura (4×4 tiles) | 1 | 0.2 |
| terrain.desert | Arena de desierto, con ondas | 128×128 | 1 textura (4×4 tiles) | 1 | 0.2 |
| terrain.ash | Ceniza volcánica (Thule) | 128×128 | 1 textura (4×4 tiles) | 1 | 0.2 |
| terrain.lava | Lava, animada (Thule) | 128×128 | 4 fotogramas | 4 | 0.2 |
| terrain.flagstone | Losas de piedra (castillos, capitales) | 128×128 | 1 textura (4×4 tiles) | 1 | 0.2 |
| terrain.floor_wood | Suelo de madera (interiores) | 128×128 | 1 textura (4×4 tiles) | 1 | 0.2 |
| terrain.floor_stone | Suelo de piedra (interiores) | 128×128 | 1 textura (4×4 tiles) | 1 | 0.2 |
| terrain.cave | Suelo de cueva y galería de mina | 128×128 | 1 textura (4×4 tiles) | 1 | 0.2 |
| terrain.white_stone | Piedra blanca élfica (Tír na Ceo) | 128×128 | 1 textura (4×4 tiles) | 1 | 0.3 |
| terrain.basalt | Piedra volcánica pulida (Gorthul) | 128×128 | 1 textura (4×4 tiles) | 1 | 0.3 |
| terrain.planks_ship | Tablas de barco viejo (Último Puerto) | 128×128 | 1 textura (4×4 tiles) | 1 | 0.3 |
| terrain.otherworld | Suelo del Otro Mundo (dentro de las Brechas grandes) | 128×128 | 1 textura (4×4 tiles) | 1 | + |

### 1.2 Transiciones (16 tiles por pareja, esquinas de Godot)

| id | Qué es | Tamaño | Variantes | Uds | Versión |
|---|---|---|---|---|---|
| terrain.t.grass_dirt | Hierba sobre tierra | 128×128 | 16 formas de esquina | 16 | 0.1 |
| terrain.t.grass_sand | Hierba sobre arena | 128×128 | 16 formas de esquina | 16 | 0.1 |
| terrain.t.sand_water_shallow | Arena sobre agua somera (orilla) | 128×128 | 16 formas de esquina | 16 | 0.1 |
| terrain.t.water_shallow_deep | Agua somera sobre profunda | 128×128 | 16 formas de esquina | 16 | 0.1 |
| terrain.t.grass_rock | Hierba sobre roca | 128×128 | 16 formas de esquina | 16 | 0.1 |
| terrain.t.grass_cobble | Hierba sobre adoquín | 128×128 | 16 formas de esquina | 16 | 0.1 |
| terrain.t.grass_farmland | Hierba sobre campo arado | 128×128 | 16 formas de esquina | 16 | 0.1 |
| terrain.t.grass_breach | Hierba sobre suelo de Brecha | 128×128 | 16 formas de esquina | 16 | 0.1 |
| terrain.t.grass_water_shallow | Hierba sobre agua somera (ríos) | 128×128 | 16 formas de esquina | 16 | 0.1 |
| terrain.t.grass_grass_dry | Hierba sobre hierba seca | 128×128 | 16 formas de esquina | 16 | 0.2 |
| terrain.t.grass_moss | Hierba sobre musgo | 128×128 | 16 formas de esquina | 16 | 0.2 |
| terrain.t.grass_mud | Hierba sobre barro | 128×128 | 16 formas de esquina | 16 | 0.2 |
| terrain.t.mud_water_swamp | Barro sobre agua de pantano | 128×128 | 16 formas de esquina | 16 | 0.2 |
| terrain.t.snow_grass | Nieve sobre hierba | 128×128 | 16 formas de esquina | 16 | 0.2 |
| terrain.t.snow_rock | Nieve sobre roca | 128×128 | 16 formas de esquina | 16 | 0.2 |
| terrain.t.snow_moss | Nieve sobre musgo | 128×128 | 16 formas de esquina | 16 | 0.2 |
| terrain.t.ice_water_deep | Hielo sobre agua profunda | 128×128 | 16 formas de esquina | 16 | 0.2 |
| terrain.t.grass_dry_desert | Hierba seca sobre desierto | 128×128 | 16 formas de esquina | 16 | 0.2 |
| terrain.t.desert_rock | Desierto sobre roca | 128×128 | 16 formas de esquina | 16 | 0.2 |
| terrain.t.ash_rock | Ceniza sobre roca | 128×128 | 16 formas de esquina | 16 | 0.2 |
| terrain.t.ash_lava | Ceniza sobre lava | 128×128 | 16 formas de esquina | 16 | 0.2 |
| terrain.t.moss_rock | Musgo sobre roca | 128×128 | 16 formas de esquina | 16 | 0.2 |
| terrain.t.grass_flagstone | Hierba sobre losas | 128×128 | 16 formas de esquina | 16 | 0.2 |
| terrain.t.dirt_cobble | Tierra sobre adoquín | 128×128 | 16 formas de esquina | 16 | 0.2 |
| terrain.t.cave_rock | Suelo de cueva sobre roca de cueva | 128×128 | 16 formas de esquina | 16 | 0.2 |
| terrain.t.grass_white_stone | Hierba sobre piedra blanca | 128×128 | 16 formas de esquina | 16 | 0.3 |
| terrain.t.ash_basalt | Ceniza sobre piedra volcánica | 128×128 | 16 formas de esquina | 16 | 0.3 |
| terrain.t.sand_planks_ship | Arena sobre tablas de barco | 128×128 | 16 formas de esquina | 16 | 0.3 |
| terrain.t.breach_otherworld | Suelo de Brecha sobre suelo del Otro Mundo | 128×128 | 16 formas de esquina | 16 | + |
| terrain.t.carpet_marble | Alfombra con ribete dorado sobre mármol | 128×128 | 16 formas de esquina | 16 | 0.3 |
| terrain.t.carpet_floor_stone | Alfombra sobre suelo de piedra | 128×128 | 16 formas de esquina | 16 | 0.3 |
| terrain.t.carpet_floor_wood | Alfombra sobre madera | 128×128 | 16 formas de esquina | 16 | 0.3 |
| terrain.t.carpet_flagstone | Alfombra sobre losas | 128×128 | 16 formas de esquina | 16 | 0.3 |
| terrain.t.parchment_ink | Pergamino sobre tinta | 128×128 | 16 formas de esquina | 16 | 0.3 |
| terrain.t.parchment_floor_wood | Pergamino sobre madera | 128×128 | 16 formas de esquina | 16 | 0.3 |
| terrain.t.flesh_acid | Carne sobre ácido | 128×128 | 16 formas de esquina | 16 | 0.3 |
| terrain.t.bone_cave | Huesos sobre cueva | 128×128 | 16 formas de esquina | 16 | 0.3 |
| terrain.t.bone_flesh | Huesos sobre carne | 128×128 | 16 formas de esquina | 16 | 0.3 |
| terrain.t.brass_basalt | Latón sobre basalto | 128×128 | 16 formas de esquina | 16 | 0.3 |
| terrain.t.marble_flagstone | Mármol sobre losas | 128×128 | 16 formas de esquina | 16 | 0.3 |
| terrain.t.marble_water_shallow | Mármol sobre agua somera | 128×128 | 16 formas de esquina | 16 | 0.3 |
| terrain.t.deck_water_deep | Cubierta sobre agua profunda | 128×128 | 16 formas de esquina | 16 | 0.3 |
| terrain.t.grass_marble | Hierba sobre mármol | 128×128 | 16 formas de esquina | 16 | 0.3 |

### 1.3 Acantilados, orillas y detalles de terreno

| id | Qué es | Tamaño | Variantes | Uds | Versión |
|---|---|---|---|---|---|
| terrain.cliff_dirt | Acantilado de tierra con hierba arriba (caras, esquinas, remates, rampa) | 32×32 | 20 draw | 20 | 0.1 |
| terrain.cliff_rock | Acantilado de roca | 32×32 | 20 draw | 20 | 0.2 |
| terrain.cliff_snow | Acantilado nevado | 32×32 | 20 palette (de cliff_rock) | 20 | 0.2 |
| terrain.cliff_basalt | Acantilado de piedra volcánica (Thule) | 32×32 | 20 palette (de cliff_rock) | 20 | 0.2 |
| terrain.cliff_cave | Pared de cueva y mina | 32×32 | 20 draw | 20 | 0.2 |
| terrain.foam | Espuma de orilla, animada en 4 pasos; sigue las 14 formas con orilla de la transición arena-agua y se dibuja encima | 32×32 | 14 formas | 14 | 0.1 |
| terrain.waterfall | Cascada (cabeza, cuerpo, pie), animada | 32×32 | 3 piezas × 4 fotogramas | 12 | 0.2 |
| terrain.decal_grass | Calcomanías de hierba: matas, trébol, flores blancas, amarillas y azules, piedra, seta | 16×16 | 8 draw | 8 | 0.1 |
| terrain.decal_dirt | Calcomanías de tierra: guijarros, piedra, grieta, charco, raíz | 16×16 | 6 draw | 6 | 0.1 |
| terrain.decal_sand | Calcomanías de arena: concha, estrella de mar, algas, guijarro, restos de concha | 16×16 | 5 draw | 5 | 0.1 |
| terrain.decal_rock | Calcomanías de roca: musgo, liquen, grieta, gravilla | 16×16 | 4 draw | 4 | 0.1 |
| terrain.decal_breach | Calcomanías del suelo de Brecha: esquirla, cristal, ceniza | 16×16 | 3 draw | 3 | 0.1 |
| terrain.decal_snow | Calcomanías de nieve: huellas, carámbano, ramita | 16×16 | 4 draw | 4 | 0.2 |
| terrain.decal_swamp | Calcomanías de pantano: juncos pequeños, burbujas, hojas | 16×16 | 4 draw | 4 | 0.2 |
| terrain.decal_ash | Calcomanías de ceniza: brasas, piedra pómez, grieta humeante | 16×16 | 4 draw | 4 | 0.2 |
| terrain.path_decal | Huellas y rodadas sobre tierra (calcomanías) | 32×32 | 6 draw | 6 | 0.1 |
| terrain.stairs_stone | Escaleras de piedra para acantilados | 32×64 | 3 draw | 3 | 0.2 |
| terrain.bridge_wood | Puente de madera (inicio, tramo, fin; horizontal y vertical). Hace transitable el agua de debajo | 32×32 | 6 draw | 6 | 0.1 |
| terrain.bridge_stone | Puente de piedra | 32×32 | 6 draw | 6 | 0.2 |


### 1.4 Suelos y muros de ciudades y mazmorras

| id | Qué es | Tamaño | Variantes | Uds | Versión |
|---|---|---|---|---|---|
| terrain.deck | Cubierta de barco (La Santa Muerte) | 128×128 | 1 textura (4×4 tiles) | 1 | 0.3 |
| terrain.flesh | Carne viva (el vientre de la ballena) | 128×128 | 1 textura (4×4 tiles) | 1 | 0.3 |
| terrain.parchment | Pergamino con mapas y letras medio borrados (el Scriptorium) | 128×128 | 1 textura (4×4 tiles) | 1 | 0.3 |
| terrain.ink | Tinta derramada, animada | 128×128 | 4 fotogramas | 4 | 0.3 |
| terrain.acid | Ácido del estómago, animado | 128×128 | 4 fotogramas | 4 | 0.3 |
| terrain.bone | Suelo de huesos (osario) | 128×128 | 1 textura (4×4 tiles) | 1 | 0.3 |
| terrain.brass | Planchas de latón remachadas (el reloj) | 128×128 | 1 textura (4×4 tiles) | 1 | 0.3 |
| terrain.marble | Mármol en damero (catedrales y salones) | 128×128 | 1 textura (4×4 tiles) | 1 | 0.3 |
| terrain.carpet | Alfombra roja con rombos | 128×128 | 1 textura (4×4 tiles) | 1 | 0.3 |
| terrain.void | El vacío que rodea una mazmorra: el único negro del juego | 128×128 | 1 textura (4×4 tiles) | 1 | 0.3 |
| terrain.wall_stone | Muralla de piedra con almenas: el remate visto desde arriba | 128×128 | 1 textura (4×4 tiles) | 1 | 0.3 |
| terrain.w.wall_stone | Muralla de piedra con almenas: remate y cara, sobre fondo transparente | 128×128 | 14 formas de esquina | 14 | 0.3 |
| terrain.wall_wood | Empalizada de troncos: el remate visto desde arriba | 128×128 | 1 textura (4×4 tiles) | 1 | 0.3 |
| terrain.w.wall_wood | Empalizada de troncos: remate y cara, sobre fondo transparente | 128×128 | 14 formas de esquina | 14 | 0.3 |
| terrain.wall_cave | Roca de cueva y mina: el remate visto desde arriba | 128×128 | 1 textura (4×4 tiles) | 1 | 0.3 |
| terrain.w.wall_cave | Roca de cueva y mina: remate y cara, sobre fondo transparente | 128×128 | 14 formas de esquina | 14 | 0.3 |
| terrain.wall_ship | Casco de barco con cuadernas: el remate visto desde arriba | 128×128 | 1 textura (4×4 tiles) | 1 | 0.3 |
| terrain.w.wall_ship | Casco de barco con cuadernas: remate y cara, sobre fondo transparente | 128×128 | 14 formas de esquina | 14 | 0.3 |
| terrain.wall_flesh | Pared de carne: el remate visto desde arriba | 128×128 | 1 textura (4×4 tiles) | 1 | 0.3 |
| terrain.w.wall_flesh | Pared de carne: remate y cara, sobre fondo transparente | 128×128 | 14 formas de esquina | 14 | 0.3 |
| terrain.wall_brick | Ladrillo: el remate visto desde arriba | 128×128 | 1 textura (4×4 tiles) | 1 | 0.3 |
| terrain.w.wall_brick | Ladrillo: remate y cara, sobre fondo transparente | 128×128 | 14 formas de esquina | 14 | 0.3 |
| terrain.wall_marble | Mármol con pilastras: el remate visto desde arriba | 128×128 | 1 textura (4×4 tiles) | 1 | 0.3 |
| terrain.w.wall_marble | Mármol con pilastras: remate y cara, sobre fondo transparente | 128×128 | 14 formas de esquina | 14 | 0.3 |
| terrain.wall_basalt | Columnas de basalto: el remate visto desde arriba | 128×128 | 1 textura (4×4 tiles) | 1 | 0.3 |
| terrain.w.wall_basalt | Columnas de basalto: remate y cara, sobre fondo transparente | 128×128 | 14 formas de esquina | 14 | 0.3 |
| terrain.wall_brass | Latón con tubería de cobre: el remate visto desde arriba | 128×128 | 1 textura (4×4 tiles) | 1 | 0.3 |
| terrain.w.wall_brass | Latón con tubería de cobre: remate y cara, sobre fondo transparente | 128×128 | 14 formas de esquina | 14 | 0.3 |

- **Muros (`wall_*`):** un muro es una línea de esquinas y tapa las dos casillas que la tocan. Su dibujo va **encima del suelo** de cada lado y tiene altura: remate de 26 px de ancho y, debajo, 26 px de cara con su sombra. No sale nunca de las casillas que no se pisan, así que no hace falta ordenarlo con los personajes. Lo pinta `tools/art/gen_terrain_places.py`.
- **`foundation`** no tiene dibujo: es lo que el servidor pone debajo de un edificio y se ve como el suelo de al lado, sin borde.
- **`void`:** los suelos que dan al vacío enseñan 7 px de canto oscuro.
- **`edge: "straight"`** (`shared/data/terrain.json`): los suelos hechos a mano tienen el borde recto; los naturales, irregular.

---

## 2. Naturaleza

Los árboles son objetos de varios tiles con la sombra proyectada en `#322125` al 60 %, la copa por encima de los personajes y el tronco por debajo (Godot los ordena por Y).

### 2.1 Árboles

| id | Qué es | Tamaño | Variantes | Uds | Versión |
|---|---|---|---|---|---|
| nature.oak | Roble (bosque templado) | 96×128 | summer, autumn, snow (palette) | 3 | 0.1 |
| nature.beech | Haya | 96×128 | summer, autumn, snow (palette) | 3 | 0.2 |
| nature.pine | Pino (taiga, Buss) | 64×128 | summer, snow (palette) | 2 | 0.1 |
| nature.birch | Abedul | 64×128 | summer, autumn, snow (palette) | 3 | 0.2 |
| nature.willow | Sauce (orillas, pantano) | 96×128 | summer, autumn (palette) | 2 | 0.2 |
| nature.yew | Tejo (cementerios, bosques élficos) | 96×128 | summer, snow (palette) | 2 | 0.3 |
| nature.dragon_tree | Drago canario (San Borondón) | 96×128 | 1 | 1 | 0.1 |
| nature.dead_tree | Árbol muerto (cerca de las Brechas y en la Isla de los Demonios) | 64×128 | normal, breach (palette) | 2 | 0.1 |
| nature.mist_tree | Árbol de niebla del Otro Mundo (Hy-Brasil) | 96×128 | 1 | 1 | 0.3 |
| nature.sapling | Árbol joven (bosque denso, decoración) | 32×64 | oak, pine, birch (draw) | 3 | 0.1 |
| nature.stump | Tocón (árbol talado, para cuando se tale) | 32×32 | oak, pine, birch (draw) | 3 | 0.2 |
| nature.log | Tronco caído | 64×32 | normal, moss (palette) | 2 | 0.1 |

### 2.2 Arbustos, plantas y decoración

| id | Qué es | Tamaño | Variantes | Uds | Versión |
|---|---|---|---|---|---|
| nature.bush | Arbusto redondo | 32×32 | 3 seed × summer, autumn, snow | 9 | 0.1 |
| nature.bush_big | Arbusto grande | 64×64 | summer, autumn, snow (palette) | 3 | 0.1 |
| nature.berry_bush | Zarza con moras | 32×32 | ripe, empty (draw) | 2 | 0.2 |
| nature.tall_grass | Hierba alta (animada con el viento) | 32×32 | 3 seed × 2 fotogramas | 6 | 0.1 |
| nature.flowers | Matas de flores silvestres | 32×32 | white, yellow, blue, red (palette) | 4 | 0.1 |
| nature.reeds | Juncos de orilla | 32×32 | 3 seed | 3 | 0.1 |
| nature.water_lily | Nenúfares | 32×32 | 3 seed | 3 | 0.2 |
| nature.mushrooms | Setas de suelo (decoración) | 32×32 | 3 seed | 3 | 0.2 |
| nature.fern | Helechos | 32×32 | 3 seed | 3 | 0.2 |
| nature.cactus_shrub | Matorral espinoso (estepa y desierto) | 32×32 | 3 seed | 3 | 0.2 |
| nature.dead_grass | Hierba muerta (alrededor de las Brechas) | 32×32 | 3 seed | 3 | 0.1 |
| nature.breach_crystal | Cristales del Otro Mundo que brotan del suelo | 32×32 | 3 seed | 3 | 0.1 |
| nature.snowdrift | Montículo de nieve | 32×32 | 3 seed | 3 | 0.2 |
| nature.bones | Huesos y calaveras de animal (decoración) | 32×32 | 3 seed | 3 | 0.2 |
| nature.shells | Conchas y algas de playa | 32×32 | 3 seed | 3 | 0.1 |

### 2.3 Rocas

| id | Qué es | Tamaño | Variantes | Uds | Versión |
|---|---|---|---|---|---|
| nature.rock_small | Piedras pequeñas | 32×32 | 3 seed × granite, sandstone, basalt, snow | 12 | 0.1 (3) |
| nature.rock_medium | Roca mediana | 32×32 | 2 seed × granite, sandstone, basalt, snow | 8 | 0.1 (2) |
| nature.rock_big | Peñasco | 64×64 | 2 seed × granite, sandstone, basalt, snow | 8 | 0.1 (2) |
| nature.standing_stone | Menhir y piedras de un círculo (Sol Caído, colinas élficas) | 32×64 | 3 draw | 3 | 0.2 |
| nature.troll_stone | Troll petrificado (Sol Caído) | 64×96 | 3 draw | 3 | 0.3 |

### 2.4 Recursos recolectables (en el mundo)

Cada veta y cada planta tiene el estado **lleno** y el **agotado** (el que se ve mientras reaparece).

| id | Qué es | Tamaño | Variantes | Uds | Versión |
|---|---|---|---|---|---|
| node.ore_copper | Veta de cobre | 32×32 | full, depleted | 2 | 0.1 |
| node.ore_tin | Veta de estaño | 32×32 | full, depleted | 2 | 0.1 |
| node.ore_iron | Veta de hierro | 32×32 | full, depleted | 2 | 0.1 |
| node.ore_silver | Veta de plata | 32×32 | full, depleted | 2 | 0.1 |
| node.ore_coal | Veta de carbón | 32×32 | full, depleted | 2 | 0.1 |
| node.stone | Cantera de piedra | 32×32 | full, depleted | 2 | 0.1 |
| node.gem_cluster | Geoda con gemas en bruto | 32×32 | full, depleted | 2 | 0.1 |
| node.ore_veil | Veta de metal del Otro Mundo (solo en Brechas) | 32×32 | full, depleted | 2 | 0.3 |
| node.herb_sage | Salvia | 32×32 | full, picked | 2 | 0.1 |
| node.herb_rue | Ruda | 32×32 | full, picked | 2 | 0.1 |
| node.herb_yarrow | Milenrama | 32×32 | full, picked | 2 | 0.1 |
| node.herb_marigold | Caléndula | 32×32 | full, picked | 2 | 0.1 |
| node.herb_wormwood | Ajenjo | 32×32 | full, picked | 2 | 0.1 |
| node.herb_vervain | Verbena | 32×32 | full, picked | 2 | 0.1 |
| node.herb_henbane | Beleño | 32×32 | full, picked | 2 | 0.1 |
| node.herb_belladonna | Belladona | 32×32 | full, picked | 2 | 0.1 |
| node.herb_mandrake | Mandrágora | 32×32 | full, picked | 2 | 0.1 |
| node.herb_veil_lily | Lirio del Velo (planta del Otro Mundo, en Brechas) | 32×32 | full, picked | 2 | 0.1 |
| node.herb_mist_moss | Musgo de niebla (Otro Mundo) | 32×32 | full, picked | 2 | 0.2 |
| node.herb_ash_bloom | Flor de ceniza (Otro Mundo, Thule) | 32×32 | full, picked | 2 | 0.2 |
| node.mushroom_ring | Corro de setas (setas recolectables) | 32×32 | full, picked | 2 | 0.2 |
| node.fishing_spot | Banco de peces en el agua, animado | 32×32 | 4 fotogramas | 4 | 0.2 |
| node.cotton | Planta de lino (tela) | 32×32 | full, picked | 2 | 0.2 |


---

## 3. Construcciones

Las construcciones son **modulares**: paredes, tejados, puertas y ventanas en tiles de 32 × 32 que se combinan en casas de cualquier tamaño. Cada estilo de raza es un juego de piezas con la **misma plantilla** (mismas posiciones y tamaños), así que el editor de mapas y el generador del mundo sirven para todos.

### 3.1 Plantilla de un estilo de construcción (42 piezas)

| Pieza | Uds |
|---|---|
| Pared: izquierda, centro, derecha, con base (3 alturas: base, medio, remate) | 9 |
| Esquinas de pared | 2 |
| Puerta (cerrada y abierta) | 2 |
| Parte alta de la puerta (cerrada y abierta), en la casilla de encima: la puerta mide 2 tiles para que quepa un personaje LPC | 2 |
| Ventana (2 tipos) | 2 |
| Tejado: alero izq/centro/der, faldón izq/centro/der, cumbrera izq/centro/der | 9 |
| Hastial (frontal del tejado) izq/centro/der | 3 |
| Chimenea (con humo animado aparte) | 1 |
| Escalón de entrada | 1 |
| Letrero colgante (vacío, para los oficios) | 1 |
| Detalles de pared (viga, enredadera, grieta, antorcha de pared) | 4 |
| Piezas de interior: pared interior izq/centro/der, zócalo izq/centro/der | 6 |

### 3.2 Estilos

| id | Qué es | Tamaño | Variantes | Uds | Versión |
|---|---|---|---|---|---|
| build.human | Casa de colono: entramado de madera y tejado de paja | 32×32 | 42 piezas | 42 | 0.1 |
| build.human@tile | Variante con tejado de teja roja (Puerto Borondón) | 32×32 | 9 piezas de tejado (palette) | 9 | 0.2 |
| build.dwarf | Piedra tallada con runas y tejado de pizarra (Hondaveta) | 32×32 | 42 piezas | 42 | 0.2 |
| build.elf | Piedra blanca con arcos y tejado de hojas (Tír na Ceo) | 32×32 | 42 piezas | 42 | 0.3 |
| build.gnome | Ladrillo, lentes y chimeneas de alambique (Alambique) | 32×32 | 42 piezas | 42 | 0.3 |
| build.orc | Piedra volcánica y pieles (Gorthul) | 32×32 | 42 piezas | 42 | 0.2 |
| build.troll | Cabañas de troncos y piedra cubiertas de musgo (Buss) | 32×32 | 42 piezas | 42 | 0.3 |
| build.goblin | Madera pintada, toldos y lonas de mercado (Las Siete) | 32×32 | 42 piezas | 42 | 0.3 |
| build.undead | Madera de barco naufragado y velas rotas (Último Puerto) | 32×32 | 42 piezas | 42 | 0.2 |

### 3.3 Fortificaciones

| id | Qué es | Tamaño | Variantes | Uds | Versión |
|---|---|---|---|---|---|
| build.palisade | Empalizada de troncos (autotile: 16 piezas) | 32×32 | 16 draw | 16 | 0.1 |
| build.wall_stone | Muralla de piedra con almenas (autotile: 16 piezas) | 32×64 | 16 draw | 16 | 0.2 |
| build.gate_stone | Puerta de muralla (cerrada y abierta) | 96×96 | closed, open | 2 | 0.2 |
| build.tower_round | Torre redonda (base, tramo, almenas) | 96×64 | 3 draw | 3 | 0.2 |
| build.tower_square | Torre cuadrada (base, tramo, almenas) | 96×64 | 3 draw | 3 | 0.2 |
| build.keep | Torre del homenaje de un castillo (pieza grande) | 160×192 | seal, veil (palette) | 2 | 0.3 |
| build.watchtower | Atalaya de madera | 64×128 | 1 | 1 | 0.1 |
| build.siege_damage | Calcomanías de daño de asedio para paredes (grietas, quemado) | 32×32 | 4 draw | 4 | 0.3 |

### 3.4 Las Brechas

| id | Qué es | Tamaño | Variantes | Uds | Versión |
|---|---|---|---|---|---|
| breach.rift | La Brecha: rasgadura del Velo flotando sobre el suelo, animada | 96×128 | neutral, seal, veil (palette) × 6 fotogramas | 18 | 0.1 |
| breach.rift_sealed | Brecha sellada por el Sello (cicatriz de plata con sellos) | 96×128 | 1 | 1 | 0.1 |
| breach.rift_widened | Brecha ensanchada por el Velo, animada | 128×160 | 6 fotogramas | 6 | 0.1 |
| breach.pylon | Pilar de control alrededor de la Brecha (uno por bando) | 32×64 | neutral, seal, veil | 3 | 0.1 |
| breach.banner | Estandarte de facción clavado en el suelo, animado | 32×64 | seal, veil × 4 fotogramas | 8 | 0.1 |
| breach.seal_rune | Runa de sellado en el suelo (círculo de plata) | 64×64 | 1 | 1 | 0.1 |
| breach.veil_totem | Tótem del Velo que ensancha la Brecha | 32×64 | 1 | 1 | 0.1 |
| breach.debris | Escombros flotantes alrededor de la Brecha, animados | 32×32 | 3 seed × 4 fotogramas | 12 | 0.2 |

### 3.5 Objetos de pueblo y de oficio

| id | Qué es | Tamaño | Variantes | Uds | Versión |
|---|---|---|---|---|---|
| prop.barrel | Barril | 32×32 | closed, open | 2 | 0.1 |
| prop.crate | Caja de madera | 32×32 | 2 seed | 2 | 0.1 |
| prop.sack | Sacos de grano | 32×32 | 2 seed | 2 | 0.1 |
| prop.cart | Carro de mano | 64×64 | 1 | 1 | 0.1 |
| prop.well | Pozo | 64×64 | 1 | 1 | 0.1 |
| prop.fountain | Fuente de plaza, animada | 64×64 | 4 fotogramas | 4 | 0.2 |
| prop.fence_wood | Valla de madera (autotile: 16 piezas) | 32×32 | 16 draw | 16 | 0.1 |
| prop.fence_stone | Murete de piedra seca (autotile: 16 piezas) | 32×32 | 16 draw | 16 | 0.2 |
| prop.torch | Antorcha de pie, animada | 32×64 | 4 fotogramas | 4 | 0.1 |
| prop.campfire | Hoguera, animada | 32×32 | lit × 4 fotogramas, unlit | 5 | 0.1 |
| prop.lamp_post | Farol de aceite sobre poste, animado | 32×64 | 4 fotogramas | 4 | 0.2 |
| prop.signpost | Poste indicador de caminos | 32×64 | 1 | 1 | 0.1 |
| prop.notice_board | Tablón de anuncios (misiones) | 64×64 | 1 | 1 | 0.3 |
| prop.mailbox | Buzón de mensajería del gremio | 32×64 | 1 | 1 | 0.3 |
| prop.bench | Banco de madera | 64×32 | 1 | 1 | 0.1 |
| prop.table | Mesa de madera | 64×64 | 1 | 1 | 0.1 |
| prop.chair | Taburete | 32×32 | 1 | 1 | 0.1 |
| prop.bed | Cama de paja | 32×64 | 1 | 1 | 0.2 |
| prop.chest | Cofre | 32×32 | closed, open | 2 | 0.1 |
| prop.anvil | Yunque (Herrería) | 32×32 | 1 | 1 | 0.1 |
| prop.forge | Forja con fuelle, animada (Herrería) | 64×64 | 4 fotogramas | 4 | 0.1 |
| prop.alchemy_table | Mesa de alquimia con alambique, animada (Alquimia) | 64×64 | 4 fotogramas | 4 | 0.1 |
| prop.smelter | Horno de fundición, animado (Minería) | 64×96 | 4 fotogramas | 4 | 0.1 |
| prop.drying_rack | Secadero de hierbas (Herboristería) | 64×64 | 1 | 1 | 0.1 |
| prop.tanning_rack | Bastidor de curtir pieles (Desuello, Marroquinería) | 64×64 | 1 | 1 | 0.2 |
| prop.loom | Telar (Sastrería) | 64×64 | 1 | 1 | 0.2 |
| prop.jeweler_bench | Banco de orfebre (Joyería) | 64×64 | 1 | 1 | 0.3 |
| prop.scribe_desk | Atril de copista (Escribanía) | 64×64 | 1 | 1 | 0.3 |
| prop.workbench | Banco de ingeniero con engranajes (Ingeniería) | 64×64 | 1 | 1 | 0.3 |
| prop.cooking_pot | Caldero sobre fuego, animado (Cocina) | 32×32 | 4 fotogramas | 4 | 0.2 |
| prop.market_stall | Puesto de mercado con toldo | 96×64 | red, blue, green (palette) | 3 | 0.2 |
| prop.weapon_rack | Armero con armas | 64×64 | 1 | 1 | 0.2 |
| prop.training_dummy | Muñeco de entrenamiento | 32×64 | 1 | 1 | 0.1 |
| prop.gravestone | Lápidas | 32×32 | 3 draw | 3 | 0.2 |
| prop.grave_cross | Cruz de madera y túmulo de peste | 32×64 | 2 draw | 2 | 0.2 |
| prop.boat | Barca de remos varada | 64×96 | 1 | 1 | 0.2 |
| prop.dock | Muelle de madera (autotile: 16 piezas) | 32×32 | 16 draw | 16 | 0.2 |
| prop.shipwreck | Restos de barco de la peste | 128×96 | 1 | 1 | 0.2 |
| prop.haystack | Almiar | 32×32 | 1 | 1 | 0.1 |
| prop.woodpile | Pila de leña | 64×32 | 1 | 1 | 0.1 |
| prop.chimney_smoke | Humo de chimenea, animado | 32×64 | 6 fotogramas | 6 | 0.1 |
| prop.shrine_seal | Altar del Sello (reliquias y velas) | 64×64 | 1 | 1 | 0.2 |
| prop.shrine_veil | Altar de los espíritus del Velo | 64×64 | 1 | 1 | 0.2 |
| prop.flag_kingdom | Estandartes de los reinos colonos (Castilla, Portugal, Aragón, Inglaterra, Francia: heráldica de época) | 32×64 | 5 draw | 5 | 0.3 |


### 3.6 Edificios enteros

Cada uno es un dibujo de una pieza, montado con las piezas `build.*` de su raza. La base ocupa justo su `footprint` de `shared/data/world_objects.json`; lo demás sobresale hacia arriba. Tipos: `house_small` (casa pequeña), `house_large` (casa grande), `inn` (posada (jarra)), `workshop` (taller (martillo)), `shop` (tienda (bolsa y mostrador)), `hall` (gran salón), `tower` (torre), `temple` (templo). Los pintan `tools/art/gen_building.py` y `gen_building_entrance.py`.

| id | Qué es | Tamaño | Variantes | Uds | Versión |
|---|---|---|---|---|---|
| building.human | Edificios de los humanos: entramado de madera, paja y teja | según el tipo | 8 draw | 8 | 0.3 |
| building.dwarf | Edificios de los enanos: piedra con runas y pizarra | según el tipo | 8 draw | 8 | 0.3 |
| building.elf | Edificios de los elfos: piedra blanca, arcos y hojas | según el tipo | 8 draw | 8 | 0.3 |
| building.gnome | Edificios de los gnomos: ladrillo, lentes, engranajes y tuberías | según el tipo | 8 draw | 8 | 0.3 |
| building.orc | Edificios de los orcos: piedra volcánica, pieles, colmillos y pinchos | según el tipo | 8 draw | 8 | 0.3 |
| building.troll | Edificios de los trols: troncos, musgo y piedras en pie | según el tipo | 8 draw | 8 | 0.3 |
| building.goblin | Edificios de los goblins: madera pintada, toldos y banderines | según el tipo | 8 draw | 8 | 0.3 |
| building.undead | Edificios de los no muertos: madera de naufragio, velas rotas y luz verde | según el tipo | 8 draw | 8 | 0.3 |
| building.tower_round | Torre redonda de muralla | 128×208 | 1 | 1 | 0.3 |
| building.tower_square | Torre cuadrada de muralla | 128×224 | 1 | 1 | 0.3 |
| building.tent@seal | Tienda de campaña del Sello | 160×160 | 1 | 1 | 0.3 |
| building.tent@veil | Tienda de campaña del Velo | 160×160 | 1 | 1 | 0.3 |
| building.ruin@house | Casa en ruinas | 192×144 | 1 | 1 | 0.3 |
| building.ruin@tower | Torre en ruinas | 128×144 | 1 | 1 | 0.3 |
| building.ruin@arch | Arco en ruinas | 128×128 | 1 | 1 | 0.3 |
| building.entrance@ship | Entrada de mazmorra: el barco de la peste | 192×256 | 4 fotogramas | 4 | 0.3 |
| building.entrance@mine | Entrada: la mina | 192×160 | 4 fotogramas | 4 | 0.3 |
| building.entrance@scriptorium | Entrada: el Scriptorium, con la tinta que rebosa | 192×208 | 4 fotogramas | 4 | 0.3 |
| building.entrance@whale | Entrada: la boca de la ballena | 192×208 | 4 fotogramas | 4 | 0.3 |
| building.entrance@ossuary | Entrada: el osario de la danza | 192×192 | 4 fotogramas | 4 | 0.3 |
| building.entrance@clock | Entrada: el gran reloj | 192×208 | 4 fotogramas | 4 | 0.3 |
| building.entrance@cathedral | Entrada: la catedral | 192×256 | 4 fotogramas | 4 | 0.3 |
| building.entrance@rift | Entrada: el corazón del Velo | 192×224 | 4 fotogramas | 4 | 0.3 |

### 3.7 Objetos de mazmorra

Ids 500-699 de `shared/data/world_objects.json`. Los pinta `tools/art/gen_props_dungeon.py`.

| id | Qué es | Tamaño | Variantes | Uds | Versión |
|---|---|---|---|---|---|
| prop.ship_mast | Palo con la vela rota | 128×192 | 1 | 1 | 0.3 |
| prop.capstan | Cabrestante | 64×64 | 1 | 1 | 0.3 |
| prop.hammock | Hamaca | 64×48 | 1 | 1 | 0.3 |
| prop.rope_coil | Rollo de cabo | 32×32 | 1 | 1 | 0.3 |
| prop.ship_lantern | Fanal de barco con luz fantasma | 32×64 | 4 fotogramas | 4 | 0.3 |
| prop.mine_frame | Entibado de mina con farol (se pasa por debajo) | 96×96 | 1 | 1 | 0.3 |
| prop.mine_cart | Vagoneta con mineral | 64×64 | 1 | 1 | 0.3 |
| prop.canary_cage | Jaula del canario | 32×64 | 1 | 1 | 0.3 |
| prop.gas_vent | Grieta que suelta gas | 32×48 | 4 fotogramas | 4 | 0.3 |
| prop.bookshelf | Estantería | 96×112 | 1 | 1 | 0.3 |
| prop.lectern | Atril con libro | 32×64 | 1 | 1 | 0.3 |
| prop.candelabra | Candelabro | 32×64 | 4 fotogramas | 4 | 0.3 |
| prop.ink_cauldron | Caldera de tinta | 64×64 | 4 fotogramas | 4 | 0.3 |
| prop.map_table | Mesa de mapas | 96×64 | 1 | 1 | 0.3 |
| prop.whale_rib | Costilla de ballena | 96×144 | 1 | 1 | 0.3 |
| prop.acid_pustule | Pústula de ácido | 32×32 | 4 fotogramas | 4 | 0.3 |
| prop.bone_pile | Montón de huesos | 64×48 | 1 | 1 | 0.3 |
| prop.sarcophagus | Sarcófago con yacente | 64×96 | 1 | 1 | 0.3 |
| prop.skull_pile | Pila de calaveras | 32×32 | 1 | 1 | 0.3 |
| prop.ghost_brazier | Brasero de fuego fantasma | 32×64 | 4 fotogramas | 4 | 0.3 |
| prop.bone_column | Columna de calaveras | 64×128 | 1 | 1 | 0.3 |
| prop.great_gear | Gran engranaje | 96×96 | 4 fotogramas | 4 | 0.3 |
| prop.pendulum | Péndulo | 64×128 | 4 fotogramas | 4 | 0.3 |
| prop.brass_column | Columna de latón y cobre | 64×128 | 1 | 1 | 0.3 |
| prop.bronze_bell | Campana en su armazón | 64×96 | 1 | 1 | 0.3 |
| prop.pew | Banco de iglesia | 96×48 | 1 | 1 | 0.3 |
| prop.high_altar | Altar mayor | 96×96 | 1 | 1 | 0.3 |
| prop.candle_rack | Velas votivas | 64×48 | 4 fotogramas | 4 | 0.3 |
| prop.marble_column | Columna de mármol | 64×128 | 1 | 1 | 0.3 |
| prop.column_broken | Columna rota | 64×64 | 1 | 1 | 0.3 |
| prop.bishop_statue | Estatua de obispo sin ojos | 64×128 | 1 | 1 | 0.3 |
| prop.veil_crystal | Cristales del Velo | 64×96 | 4 fotogramas | 4 | 0.3 |
| prop.veil_heart | El Corazón del Velo | 96×128 | 4 fotogramas | 4 | 0.3 |
| prop.veil_mirror | Espejo del Otro Mundo | 64×96 | 4 fotogramas | 4 | 0.3 |
| prop.cobweb | Telaraña | 32×32 | 1 | 1 | 0.3 |
| prop.chains | Cadenas con grilletes | 32×64 | 1 | 1 | 0.3 |
| prop.dungeon_exit | Portal de salida de la mazmorra | 64×96 | 4 fotogramas | 4 | 0.3 |

---

## 4. Criaturas y enemigos

Mismo formato que los personajes LPC para reutilizar el código: hoja en celdas, filas en orden **espalda, izquierda, frente, derecha**. Animaciones mínimas: **andar** (4 fotogramas), **atacar** (4), **recibir golpe** (2) y **morir** (4) por dirección, salvo los voladores (sin morir en el aire: caen). Uds = número de hojas de sprites (una por criatura y variante).

| id | Qué es | Celda | Variantes | Uds | Versión |
|---|---|---|---|---|---|
| mob.wolf | Lobo | 64×64 | grey, white (palette) | 2 | 0.1 |
| mob.boar | Jabalí | 64×64 | 1 | 1 | 0.1 |
| mob.deer | Ciervo (pasivo, se caza para cuero) | 64×64 | 1 | 1 | 0.1 |
| mob.crow | Cuervo (volador) | 32×32 | 1 | 1 | 0.1 |
| mob.plague_rat | Rata de la peste | 32×32 | 1 | 1 | 0.1 |
| mob.wraith | Aparecido salido de una Brecha (fantasma) | 64×64 | 1 | 1 | 0.1 |
| mob.bear | Oso pardo | 96×96 | brown, white (palette) | 2 | 0.2 |
| mob.wild_goat | Carnero de montaña | 64×64 | 1 | 1 | 0.2 |
| mob.fox | Zorro | 32×32 | red, arctic (palette) | 2 | 0.2 |
| mob.hare | Liebre (pasiva) | 32×32 | 1 | 1 | 0.2 |
| mob.snake | Víbora | 32×32 | 1 | 1 | 0.2 |
| mob.giant_spider | Araña gigante de cueva | 64×64 | 1 | 1 | 0.2 |
| mob.bat | Murciélago (volador) | 32×32 | 1 | 1 | 0.2 |
| mob.crab | Cangrejo de playa | 32×32 | 1 | 1 | 0.2 |
| mob.bog_wisp | Fuego fatuo del pantano | 32×32 | 1 | 1 | 0.2 |
| mob.draugr | Draugr (no muerto nórdico armado; enemigo neutral) | 64×64 | 1 | 1 | 0.2 |
| mob.kobold | Kobold salvaje de las minas | 64×64 | 1 | 1 | 0.2 |
| mob.highwayman | Salteador de caminos (humanoide; suelta tela) | 64×64 | 3 (palette) | 3 | 0.2 |
| mob.cultist | Sectario de la peste (humanoide; suelta tela) | 64×64 | 2 (palette) | 2 | 0.2 |
| mob.pooka | Púca irlandés (cambia de forma: caballo negro) | 96×96 | 1 | 1 | 0.3 |
| mob.selkie | Selkie (foca que sale del mar) | 64×64 | 1 | 1 | 0.3 |
| mob.nuckelavee | Nuckelavee de las Orcadas (élite) | 96×96 | 1 | 1 | 0.3 |
| mob.lindworm | Lindworm (sierpe nórdica, élite) | 128×128 | 1 | 1 | 0.3 |
| mob.black_dog | Perro negro de los caminos ingleses (élite nocturno) | 64×64 | 1 | 1 | 0.3 |
| mob.will_o_wisp | Luz errante del Otro Mundo | 32×32 | 1 | 1 | 0.3 |
| mob.basilisk | Basilisco de los bestiarios medievales | 64×64 | 1 | 1 | 0.3 |
| mob.wyvern | Guiverno de los bestiarios (volador, élite) | 128×128 | 1 | 1 | + |
| mob.veil_horror | Horror del Otro Mundo (jefe de Brecha) | 128×128 | 3 (palette) | 3 | + |
| mob.giant | Gigante de piedra (jefe de mundo) | 160×160 | 1 | 1 | + |
| mob.kraken | Hafgufa, el monstruo marino de las sagas (jefe, solo cabeza y tentáculos) | 160×160 | 1 | 1 | + |
| mount.horse | Caballo de montar (montura) | 96×96 | brown, black, white (palette) | 3 | + |
| mount.ram | Carnero de montar enano | 96×96 | 1 | 1 | + |
| mount.wolf | Lobo de montar orco | 96×96 | 1 | 1 | + |
| pet.warlock_imp | Ayudante invocado del brujo | 32×32 | 1 | 1 | 0.2 |
| pet.hunter | Compañeros de cazador (reutilizan lobo, jabalí, oso, carnero) | — | — | 0 | 0.2 |


---

## 5. Iconos (32 × 32)

Fondo transparente, contorno oscuro del propio color, un poco de luz arriba a la izquierda. El **borde de calidad** (común, raro, épico) lo pone la interfaz, no el icono.

### 5.1 Materiales

| id | Qué es | Tamaño | Variantes | Uds | Versión |
|---|---|---|---|---|---|
| icon.ore | Mineral en bruto | 32×32 | copper, tin, iron, silver, coal, gold (palette) | 6 | 0.1 |
| icon.ore_veil | Mineral del Otro Mundo | 32×32 | 1 | 1 | 0.3 |
| icon.bar | Lingote | 32×32 | copper, tin, bronze, iron, steel, silver, gold (palette) | 7 | 0.1 |
| icon.bar_veil | Lingote del Otro Mundo | 32×32 | 1 | 1 | 0.3 |
| icon.stone | Piedra (bruta, tallada, bloque pesado) | 32×32 | 3 draw | 3 | 0.1 |
| icon.gem_rough | Gema en bruto | 32×32 | ruby, sapphire, emerald, amethyst, topaz, pearl (palette) | 6 | 0.1 |
| icon.gem_cut | Gema tallada | 32×32 | ruby, sapphire, emerald, amethyst, topaz, pearl (palette) | 6 | 0.3 |
| icon.herb | Hierbas (una por planta de `node.herb_*` y el corro de setas) | 32×32 | 12 draw | 12 | 0.1 (9) |
| icon.leather | Cuero (fino, medio, grueso) y piel con pelo | 32×32 | 4 draw | 4 | 0.2 |
| icon.scale | Escamas | 32×32 | 1 | 1 | 0.2 |
| icon.cloth | Tela (lino, lana, seda, tela del Velo) | 32×32 | 4 (palette) | 4 | 0.2 |
| icon.bolt | Rollo de tela (lino, lana, seda, del Velo) | 32×32 | 4 (palette) | 4 | 0.2 |
| icon.thread | Hilo | 32×32 | 1 | 1 | 0.2 |
| icon.flux | Fundente y carbón vegetal | 32×32 | 2 draw | 2 | 0.1 |
| icon.vial | Vial vacío (Alquimia) | 32×32 | 1 | 1 | 0.1 |
| icon.parchment | Pergamino en blanco y tinta | 32×32 | 2 draw | 2 | 0.3 |
| icon.gear | Engranajes, muelles, pólvora | 32×32 | 3 draw | 3 | 0.3 |
| icon.wood | Madera (tronco, tabla) | 32×32 | 2 draw | 2 | 0.2 |
| icon.essence_veil | Esencia del Velo (botín de las Brechas) | 32×32 | 1 | 1 | 0.1 |
| icon.fish | Pescado crudo (arenque, bacalao, salmón, trucha, anguila, raro del Velo) | 32×32 | 6 draw | 6 | 0.2 |
| icon.meat | Carne cruda (venado, jabalí, lobo) | 32×32 | 3 draw | 3 | 0.2 |

### 5.2 Consumibles

| id | Qué es | Tamaño | Variantes | Uds | Versión |
|---|---|---|---|---|---|
| icon.potion_health | Poción de salud | 32×32 | minor, normal, major (palette) | 3 | 0.1 |
| icon.potion_energy | Poción de energía | 32×32 | minor, normal, major (palette) | 3 | 0.1 |
| icon.elixir | Elixires (ataque, defensa, velocidad, recolección) | 32×32 | 4 (palette) | 4 | 0.1 |
| icon.poison | Venenos de pícaro | 32×32 | 3 (palette) | 3 | 0.2 |
| icon.oil_seal | Aceite para sellar Brechas | 32×32 | minor, normal, major (palette) | 3 | 0.1 |
| icon.oil_widen | Aceite para ensanchar Brechas | 32×32 | minor, normal, major (palette) | 3 | 0.1 |
| icon.food | Comida cocinada (pan, guiso, pescado asado, empanada, queso, sidra, hidromiel, potaje, asado, pastel) | 32×32 | 10 draw | 10 | 0.2 |
| icon.bandage | Vendas (lino, lana, seda) y ungüento | 32×32 | 4 draw | 4 | 0.2 |
| icon.scroll | Pergamino de hechizo (5 escuelas por color) | 32×32 | 5 (palette) | 5 | 0.3 |
| icon.map | Mapa de zona | 32×32 | 1 | 1 | 0.3 |
| icon.glyph | Glifos (10, uno por clase) | 32×32 | 10 (palette) | 10 | 0.3 |
| icon.siege | Máquinas de asedio de Ingeniería (ariete, mangonel, bombarda) | 32×32 | 3 draw | 3 | 0.3 |
| icon.trap | Trampas y cerraduras | 32×32 | 3 draw | 3 | 0.3 |
| icon.spyglass | Catalejo | 32×32 | 1 | 1 | 0.3 |

### 5.3 Armas

Cada arma se dibuja una vez y sale en 5 metales por paleta: **cobre, bronce, hierro, acero, plata**, más una versión **del Velo** dibujada aparte para el equipo épico.

| id | Qué es | Tamaño | Variantes | Uds | Versión |
|---|---|---|---|---|---|
| icon.sword | Espada | 32×32 | 5 palette + veil | 6 | 0.1 (3) |
| icon.greatsword | Mandoble | 32×32 | 5 palette + veil | 6 | 0.2 |
| icon.axe | Hacha | 32×32 | 5 palette + veil | 6 | 0.1 (3) |
| icon.greataxe | Hacha de dos manos | 32×32 | 5 palette + veil | 6 | 0.2 |
| icon.mace | Maza | 32×32 | 5 palette + veil | 6 | 0.1 (3) |
| icon.warhammer | Martillo de guerra | 32×32 | 5 palette + veil | 6 | 0.2 |
| icon.spear | Lanza | 32×32 | 5 palette + veil | 6 | 0.2 |
| icon.dagger | Daga | 32×32 | 5 palette + veil | 6 | 0.1 (3) |
| icon.bow | Arco largo (tejo, fresno, del Velo) | 32×32 | 3 (palette) | 3 | 0.1 (2) |
| icon.crossbow | Ballesta | 32×32 | 3 (palette) | 3 | 0.2 |
| icon.staff | Bastón (roble, tejo, del Velo) | 32×32 | 3 (palette) | 3 | 0.1 (2) |
| icon.wand | Vara de mago | 32×32 | 3 (palette) | 3 | 0.2 |
| icon.fist | Guanteletes de monje y vendas de puño | 32×32 | 3 (palette) | 3 | 0.2 |
| icon.shield | Escudo (redondo, de cometa, pavés) | 32×32 | 3 draw × 3 palette | 9 | 0.1 (3) |
| icon.ammo | Flechas y virotes | 32×32 | 2 draw | 2 | 0.1 (1) |
| icon.totem | Tótem de chamán (pieza de mano) | 32×32 | 3 (palette) | 3 | 0.2 |
| icon.relic | Relicario de mano (paladín, sacerdote) | 32×32 | 3 (palette) | 3 | 0.2 |
| icon.tome | Libro de hechizos de mano (mago, brujo) | 32×32 | 3 (palette) | 3 | 0.2 |

### 5.4 Armaduras

Ocho huecos de equipo × cuatro tipos (tela, cuero, malla, placas). Cada combinación se dibuja una vez y sale en **3 tonos** por paleta (de aprendiz, de oficial, de maestro).

| id | Qué es | Tamaño | Variantes | Uds | Versión |
|---|---|---|---|---|---|
| icon.armor_cloth | Tela: capucha, hombreras, túnica, guantes, calzas, botas, faja, capa | 32×32 | 8 draw × 3 palette | 24 | 0.1 (8) |
| icon.armor_leather | Cuero: capucha, hombreras, jubón, guantes, calzas, botas, cinturón, capa | 32×32 | 8 draw × 3 palette | 24 | 0.1 (8) |
| icon.armor_mail | Malla: almófar, hombreras, cota, guantes, calzas, escarpes, cinturón, sobreveste | 32×32 | 8 draw × 3 palette | 24 | 0.2 |
| icon.armor_plate | Placas: yelmo, hombreras, peto, guanteletes, quijotes, escarpes, cinturón, sobreveste | 32×32 | 8 draw × 3 palette | 24 | 0.1 (8) |
| icon.jewel | Anillo, amuleto y broche (3 metales) | 32×32 | 3 draw × 3 palette | 9 | 0.3 |
| icon.bag | Bolsas (tela, cuero, de buhonero goblin) | 32×32 | 3 draw | 3 | 0.2 |
| icon.quiver | Carcaj | 32×32 | 1 | 1 | 0.2 |

### 5.5 Herramientas, moneda y misceláneos

| id | Qué es | Tamaño | Variantes | Uds | Versión |
|---|---|---|---|---|---|
| icon.tool | Herramientas de oficio: pico, hoz, cuchillo de desollar, martillo de herrero, mortero, aguja, lupa de orfebre, pluma, llave inglesa, caña de pescar, sartén | 32×32 | 11 draw | 11 | 0.1 (4) |
| icon.coin | Monedas (cobre, plata, oro) y bolsa de monedas | 32×32 | 4 draw | 4 | 0.1 |
| icon.key | Llave | 32×32 | 1 | 1 | 0.2 |
| icon.quest_item | Objetos de misión (carta sellada, reliquia, diente, hueso, mechón de pelo) | 32×32 | 5 draw | 5 | 0.3 |
| icon.trophy | Trofeo de batalla (fragmento de Brecha) | 32×32 | seal, veil | 2 | 0.1 |
| icon.junk | Objetos sin valor (vasija rota, hueso, diente, trapo) | 32×32 | 4 draw | 4 | 0.1 |
| icon.field | Equipo y suministros (dos bolsas, arco corto, dos hondas, jabalinas, mangual, alabarda, dos brazales, odre, ámbar, ceniza, caja de herramientas, hebilla, herradura, moneda recortada, cuenta, ungüento de corteza, empalizada de campaña y estandartes del Sello y del Velo) | 32×32 | 22 draw | 22 | 0.1 |

### 5.6 Habilidades, profesiones y sistema

| id | Qué es | Tamaño | Variantes | Uds | Versión |
|---|---|---|---|---|---|
| icon.skill.warrior | Habilidades de guerrero | 32×32 | 8 draw | 8 | 0.1 |
| icon.skill.paladin | Habilidades de paladín | 32×32 | 8 draw | 8 | 0.1 |
| icon.skill.hunter | Habilidades de cazador | 32×32 | 8 draw | 8 | 0.1 |
| icon.skill.rogue | Habilidades de pícaro | 32×32 | 8 draw | 8 | 0.1 |
| icon.skill.priest | Habilidades de sacerdote | 32×32 | 8 draw | 8 | 0.2 |
| icon.skill.shaman | Habilidades de chamán | 32×32 | 8 draw | 8 | 0.2 |
| icon.skill.mage | Habilidades de mago | 32×32 | 8 draw | 8 | 0.1 |
| icon.skill.warlock | Habilidades de brujo | 32×32 | 8 draw | 8 | 0.2 |
| icon.skill.druid | Habilidades de druida | 32×32 | 8 draw | 8 | 0.2 |
| icon.skill.monk | Habilidades de monje | 32×32 | 8 draw | 8 | 0.2 |
| icon.racial | Habilidades raciales (una por raza) | 32×32 | 8 draw | 8 | 0.1 |
| icon.class | Emblema de cada clase (creación de personaje) | 32×32 | 10 draw | 10 | 0.1 |
| icon.race | Retrato de cada raza en la creación (hombre y mujer) | 64×64 | 16 draw | 16 | 0.1 |
| icon.profession | Emblema de cada profesión (las 10 principales que enumera `idea.md` y las 3 secundarias) | 32×32 | 13 draw | 13 | 0.1 (4) |
| icon.faction | Emblema del Sello y del Velo (pequeño y grande) | 32×32, 64×64 | 2 × 2 tamaños | 4 | 0.1 |
| icon.buff | Efectos de estado (bendición, veneno, sangrado, aturdido, miedo, sueño, invisible, escudo, regeneración, furia, ralentizado, comida) | 16×16 | 12 draw | 12 | 0.1 |
| icon.stat | Iconos de atributos (ataque, defensa, energía, experiencia, vida) | 16×16 | 5 draw | 5 | 0.1 |
| icon.map_marker | Marcadores del mapa y el minimapa (jugador, grupo, Brecha por bando, ciudad, vendedor, instructor, mina, hierba, misión) | 16×16 | 10 draw | 10 | 0.1 |


---

## 6. Interfaz

Estilo de la interfaz: madera oscura y metal envejecido con remaches, pergamino para los textos largos. Los marcos son **9-slice** (esquinas, bordes y centro) para que Godot los estire sin deformarlos. Los tamaños de esta tabla son los de la pieza dibujada; como los PNG del juego miden siempre múltiplos de 16, cada pieza va en la esquina superior izquierda de un lienzo redondeado, y `art/sprites/ui/ui_slices.json` da su región real, los márgenes 9-slice y los puntos de colocación (texto, barras, centro del retrato, punto de clic de los cursores, giro de la aguja). Disposición como en WoW (retratos redondos, barras de acción abajo, minimapa redondo arriba a la derecha, chat abajo a la izquierda).

| id | Qué es | Tamaño | Variantes | Uds | Versión |
|---|---|---|---|---|---|
| ui.frame_window | Marco de ventana 9-slice (madera y metal) | 48×48 | 1 | 1 | 0.1 |
| ui.frame_parchment | Panel de pergamino 9-slice (textos, misiones, crónica) | 48×48 | 1 | 1 | 0.1 |
| ui.frame_tooltip | Marco de tooltip 9-slice | 24×24 | 1 | 1 | 0.1 |
| ui.frame_quality | Borde de calidad de objeto (común, poco común, raro, épico) | 36×36 | 4 (palette) | 4 | 0.1 |
| ui.button | Botón 9-slice (normal, encima, pulsado, desactivado) | 48×24 | 4 draw | 4 | 0.1 |
| ui.button_close | Botón de cerrar (normal, encima, pulsado) | 16×16 | 3 draw | 3 | 0.1 |
| ui.button_small | Botones pequeños: más, menos, flechas, engranaje (con sus 3 estados) | 16×16 | 6 × 3 | 18 | 0.1 |
| ui.tab | Pestaña (activa, inactiva) | 48×24 | 2 draw | 2 | 0.1 |
| ui.checkbox | Casilla (vacía, marcada) | 16×16 | 2 draw | 2 | 0.1 |
| ui.slider | Deslizador (pista y tirador) | 16×16 | 2 draw | 2 | 0.2 |
| ui.scrollbar | Barra de desplazamiento (pista, tirador, flechas) | 16×16 | 4 draw | 4 | 0.1 |
| ui.input | Campo de texto 9-slice (normal, con foco) | 24×24 | 2 draw | 2 | 0.1 |
| ui.portrait_ring | Anillo del retrato redondo (jugador, objetivo, élite con dragón de piedra, grupo pequeño) | 64×64 | 4 draw | 4 | 0.1 |
| ui.unit_frame | Placa de las barras junto al retrato (jugador, objetivo, grupo) | 128×48 | 3 draw | 3 | 0.1 |
| ui.bar | Barras 9-slice: fondo y relleno de vida, energía, experiencia, lanzamiento, reputación | 32×8 | 6 draw | 6 | 0.1 |
| ui.action_slot | Hueco de la barra de acción (vacío, encima, pulsado, enfriamiento) | 40×40 | 4 draw | 4 | 0.1 |
| ui.action_bar | Remates decorativos de la barra de acción principal (izquierda, derecha, centro) | 64×64 | 3 draw | 3 | 0.1 |
| ui.bag_slot | Hueco de bolsa e inventario | 36×36 | 2 draw | 2 | 0.1 |
| ui.equip_slot | Huecos de equipo con silueta (cabeza, hombros, pecho, manos, piernas, pies, cintura, capa, armas, anillos, amuleto) | 36×36 | 13 draw | 13 | 0.1 |
| ui.minimap_ring | Marco redondo del minimapa con sus botones (zoom, mapa, calendario de batallas) | 160×160 | 1 + 3 botones × 3 estados | 10 | 0.1 |
| ui.chat | Fondo del chat 9-slice y pestañas de canal | 24×24 | 3 draw | 3 | 0.1 |
| ui.menu_bar | Iconos de la barra de menús (personaje, hechizos, profesiones, misiones, facción, mapa, bolsas, opciones) | 24×24 | 8 draw × 2 estados | 16 | 0.1 |
| ui.cursor | Cursores (normal, atacar, hablar, recolectar, minar, desollar, saquear, no se puede, cargando) | 32×32 | 9 draw | 9 | 0.1 |
| ui.target_ring | Círculo de selección bajo el objetivo (amistoso, neutral, hostil), animado | 64×32 | 3 palette × 4 fotogramas | 12 | 0.1 |
| ui.nameplate | Placa de nombre y vida sobre las cabezas | 64×8 | 3 (palette) | 3 | 0.1 |
| ui.cast_bar | Marco de la barra de lanzamiento | 160×24 | 1 | 1 | 0.1 |
| ui.battle_timer | Reloj de la próxima batalla (campana y aguja) | 64×64 | 1 + aguja | 2 | 0.1 |
| ui.breach_status | Estado de cada Brecha en el mapa (neutral, Sello, Velo, en disputa) | 32×32 | 4 draw | 4 | 0.1 |
| ui.loot_window | Elementos de la ventana de botín (marco de fila) | 160×40 | 1 | 1 | 0.1 |
| ui.login_frame | Marco y escudo de la pantalla de inicio de sesión | 256×128 | 1 | 1 | 0.1 |
| ui.char_select | Pedestal de la selección de personaje y placa de la lista | 128×64 | 2 draw | 2 | 0.1 |
| ui.logo | Logotipo de Tierras Fantasma (pixel art) | 320×96 | 1 | 1 | 0.1 |
| ui.realm_list | Iconos de la lista de reinos (población baja, media, alta, lleno; recomendado) | 16×16 | 5 draw | 5 | 0.1 |
| ui.map_frame | Marco del mapa del mundo (pergamino con rosa de los vientos y bordes de portulano) | 64×64 | 9-slice + rosa | 2 | 0.2 |
| ui.chronicle | Cabecera iluminada de la crónica de batalla (capitular y orla) | 128×64 | 2 draw | 2 | 0.3 |
| ui.guild | Escudos de órdenes (gremios): 8 formas de escudo para componer | 32×32 | 8 draw | 8 | + |


---

## 7. Piezas de personaje que faltan en LPC

Se dibujan sobre la plantilla del cuerpo LPC y con **todas sus animaciones** (andar, cortar, lanzar hechizo, estocada, disparar, herido) para que el generador las pueda superponer. Uds = hojas de sprites completas.

| id | Qué es | Celda | Variantes | Uds | Versión |
|---|---|---|---|---|---|
| char.beard_dwarf | Barbas de enano (trenzada, larga, bifurcada, corta) | 64×64 | 4 draw | 4 | 0.1 |
| char.ears_gnome | Orejas grandes de gnomo | 64×64 | 1 | 1 | 0.1 |
| char.nose_gnome | Nariz grande de gnomo | 64×64 | 1 | 1 | 0.1 |
| char.head_undead | Cabeza de no muerto (la de zombi LPC no se puede usar por licencia) | 64×64 | male, female | 2 | 0.1 |
| char.tusks_troll | Colmillos de troll | 64×64 | 1 | 1 | 0.1 |
| char.hair_troll | Crestas y melenas de troll | 64×64 | 3 draw | 3 | 0.2 |
| char.tusks_orc | Colmillos grandes de orco | 64×64 | 1 | 1 | 0.2 |
| char.ears_goblin | Orejas puntiagudas largas de goblin (si las del generador no sirven) | 64×64 | 1 | 1 | 0.2 |
| char.plague_marks | Marcas de la peste en la piel de no muerto (calcomanía) | 64×64 | 2 draw | 2 | 0.2 |
| char.tabard_faction | Sobrevestes con el emblema del Sello y del Velo | 64×64 | seal, veil | 2 | 0.2 |
| char.cloak_faction | Capas de facción | 64×64 | seal, veil | 2 | 0.3 |
| char.order_cross | Cruz de órdenes militares para la armadura (paladín humano y no muerto) | 64×64 | 3 (palette) | 3 | 0.3 |
| char.runes_dwarf | Runas grabadas para armaduras de enano | 64×64 | 1 | 1 | 0.3 |
| char.weapon_overlay | Armas de mano que el generador no tenga (bastón de chamán, tótem, relicario) | 64×64 | 3 draw | 3 | 0.3 |
| char.race_skins | Paletas de piel por raza (orco verde, troll gris azulado, no muerto pálido, gnomo, goblin verde amarillento, elfo) para el shader de intercambio | — | 6 paletas | 6 | 0.1 |


---

## 8. Efectos

Animaciones cortas (4 a 8 fotogramas a 12 fps), con colores luminosos pero sin negro. Uds = fotogramas.

| id | Qué es | Tamaño | Variantes | Uds | Versión |
|---|---|---|---|---|---|
| fx.hit | Impacto de golpe (cortante, contundente, perforante) | 32×32 | 3 × 4 fotogramas | 12 | 0.1 |
| fx.heal | Curación (luz dorada que sube) | 64×64 | 6 fotogramas | 6 | 0.1 |
| fx.fireball | Bola de fuego en vuelo e impacto | 32×32 | 4 + 6 fotogramas | 10 | 0.1 |
| fx.frost | Escarcha (proyectil e impacto) | 32×32 | 4 + 6 fotogramas | 10 | 0.2 |
| fx.lightning | Rayo de chamán | 32×96 | 4 fotogramas | 4 | 0.2 |
| fx.shadow | Proyectil de sombra del brujo e impacto | 32×32 | 4 + 6 fotogramas | 10 | 0.2 |
| fx.holy | Luz sagrada del paladín | 64×64 | 6 fotogramas | 6 | 0.1 |
| fx.nature | Enredaderas y hojas del druida | 64×64 | 6 fotogramas | 6 | 0.2 |
| fx.chi | Golpe de energía del monje | 32×32 | 6 fotogramas | 6 | 0.2 |
| fx.arrow | Flecha en vuelo (8 direcciones) | 32×32 | 8 draw | 8 | 0.1 |
| fx.smoke | Humo del pícaro (bomba de humo) | 64×64 | 6 fotogramas | 6 | 0.1 |
| fx.totem_aura | Aura de tótem en el suelo | 64×32 | 4 fotogramas | 4 | 0.2 |
| fx.levelup | Subida de nivel (columna de luz) | 64×128 | 8 fotogramas | 8 | 0.1 |
| fx.gather_sparks | Chispas al minar y hojas al recolectar | 32×32 | 2 × 4 fotogramas | 8 | 0.1 |
| fx.craft | Destello al fabricar un objeto | 32×32 | 6 fotogramas | 6 | 0.1 |
| fx.breach_particles | Partículas del Velo alrededor de las Brechas (por bando) | 16×16 | 3 palette × 4 fotogramas | 12 | 0.1 |
| fx.breach_capture | Cambio de bando de una Brecha (onda expansiva) | 128×128 | 2 palette × 8 fotogramas | 16 | 0.1 |
| fx.mist | Niebla que pasa sobre el mapa (se repite sin costuras) | 128×128 | 2 draw | 2 | 0.2 |
| fx.rain | Lluvia (capa de pantalla, repetible) | 64×64 | 4 fotogramas | 4 | 0.2 |
| fx.snow | Nieve cayendo (capa de pantalla, repetible) | 64×64 | 4 fotogramas | 4 | 0.2 |
| fx.splash | Salpicadura al entrar en el agua | 32×32 | 4 fotogramas | 4 | 0.1 |
| fx.footstep_dust | Polvo al correr | 16×16 | 4 fotogramas | 4 | 0.2 |
| fx.death_soul | Alma que se eleva al morir (el fantasma del jugador) | 32×64 | 6 fotogramas | 6 | 0.1 |
| fx.loot_glow | Brillo del botín en el suelo (común, raro, épico) | 32×32 | 3 palette × 4 fotogramas | 12 | 0.1 |
| fx.quest_mark | Signos de misión sobre los PNJ (disponible, en curso, entregar) | 16×32 | 3 draw × 2 fotogramas | 6 | 0.3 |
| fx.shadow_blob | Sombra redonda bajo personajes y criaturas (#322125 al 60 %) | 32×16 | small, medium, large | 3 | 0.1 |


---

## 9. Fuente

Fuente **bitmap propia**, dibujada por Claude en estilo LPC (no se usan fuentes de terceros, ni siquiera OFL). La usan todos los textos del cliente: menús, chat, nombres sobre los personajes y tooltips.

- **Caracteres (135):** los 95 imprimibles de ASCII más `á é í ó ú ü ñ Á É Í Ó Ú Ü Ñ ¿ ¡ « » · … º ö × — ↑ ↓ ç à è ì ò ù ï Ç À È Ì Ò Ù Ï`. La `ö` es por los autores de los créditos; las últimas, por las letras que admite un nombre de personaje ([R8 y R9](../sistemas/02-personajes.md)).
- **Fuente de los datos:** una hoja de glifos por tamaño en `art/sprites/font/` (un `.sprite` con todos los glifos en una rejilla fija) y un archivo con el orden de los caracteres y el ancho de cada uno (fuente proporcional).
- **Salida:** **BMFont** en texto (`.fnt`) + PNG, que Godot 4 importa directamente como `FontFile`. Lo genera `tools/art/`.
- Colores: glifo claro con contorno oscuro de 1 px (legible sobre el mundo y sobre los paneles); el color final lo pone Godot con `modulate`.

| id | Qué es | Tamaño | Variantes | Uds | Versión |
|---|---|---|---|---|---|
| ui.font_small | Fuente pequeña: chat, nombres, tooltips, barras (altura de línea 12 px, mayúsculas de 7 px) | 16×16 por celda | 135 glifos | 1 | 0.1 |
| ui.font_large | Fuente grande: títulos de ventana, pantalla de inicio, crónica (altura de línea 16 px, mayúsculas de 10 px) | 16×16 por celda | 135 glifos | 1 | 0.2 |


---

## Resumen

| Grupo | v0.1 | Completo |
|---|---|---|
| 1. Terreno | 231 | 1.062 |
| 2. Naturaleza | 88 | 163 |
| 3. Construcciones | 159 | 753 |
| 4. Criaturas (hojas) | 7 | 44 |
| 5. Iconos | 240 | 531 |
| 6. Interfaz | 147 | 161 |
| 7. Piezas de personaje (hojas) | 15 | 33 |
| 8. Efectos (fotogramas) | 123 | 183 |
| 9. Fuente (hojas) | 1 | 2 |
| **Total** | **1.011** | **2.932** |

**Estado (2026-12-25):** todo el catálogo está pintado, pulido y pasa el control de calidad (`python tools/art/catalog.py`: 2.932 de 2.932).

Los totales los recalcula `python tools/art/catalog.py` a partir de las tablas; si no cuadran con este resumen, manda el script y se corrige el resumen.

## Orden de producción

1. **Lote 1 · Terreno base v0.1** (hierba, tierra, arena, agua, roca, adoquín, campo, suelo de Brecha) y las primeras transiciones. Es lo que más pantalla ocupa: fija la paleta y el nivel de detalle de todo lo demás.
2. **Lote 2 · Naturaleza v0.1** (roble, pino, drago, arbustos, rocas, vetas y hierbas).
3. **Lote 3 · Pueblo humano y oficios v0.1** (estilo `build.human`, empalizada, objetos de pueblo, forja, mesa de alquimia).
4. **Lote 4 · Las Brechas** (rasgadura, pilares, estandartes, efectos de partículas y captura).
5. **Lote 5 · Iconos v0.1** (materiales, consumibles, armas y armaduras base, profesiones de partida, clases y razas).
6. **Lote 6 · Interfaz y fuente v0.1.**
7. **Lote 7 · Criaturas v0.1 y piezas de personaje v0.1.**
8. **Lote 8 · Efectos v0.1.**

Después, lo de v0.2 y v0.3 en el mismo orden de grupos.
