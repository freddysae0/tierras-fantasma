# Mundo: zonas y viaje

> **Estado:** implementado (v0.1) (`server/src/game/systems/s17_zones/`; ver «Implementación v0.1» y `odd/tasks/sistema-17-zones.md`) · **Versión del juego:** v0.1 (regiones, zonas iniciales, capitales, descubrimiento, mapa y minimapa, posadas, insignia de hogar, cementerios) / v0.2 (casas de postas, barcos entre continentes, monturas) / más adelante (rutas nuevas por eventos) · **Depende de:** generación del mundo por semilla y trozos de 64 × 64 casillas (`multijugador.md`), movimiento libre (posiciones continuas; ver `docs/arquitectura/multijugador.md` y `docs/arquitectura/cliente.md`), personajes (`02-personajes.md`), experiencia y niveles (`04-experiencia-y-niveles.md`: experiencia por explorar y descanso), combate (`05-combate.md`), muerte y resurrección (`07-muerte-y-resurreccion.md`), criaturas y PNJ (`08-criaturas-y-pnj.md`), Brechas y JcJ (`18-brechas-y-jcj.md`)

## Qué es
Cómo se organiza el mundo generado por semilla en lugares con sentido para el jugador: **regiones** (las provincias del generador) con su nivel y su tipo (inicial, capital, de nivel, en disputa), cómo se **descubren**, el **mapa** y el **minimapa**, las **posadas** y la **insignia de hogar** para volver a ellas, el **viaje rápido** por casas de postas y barcos, las **monturas** y los **cementerios** a los que vuelve el espíritu al morir.

## Cómo lo hace WoW (y sus emuladores)
- **Zonas y áreas:** cada mapa (continente) se divide en zonas y subzonas (`AreaTable.dbc`) con nivel recomendado, facción dueña y marcas (santuario, ciudad, zona en disputa). Las zonas iniciales de cada raza tienen su capital al lado. En los reinos JcJ, las zonas de la facción contraria y las disputadas tienen el JcJ siempre activo; las propias, solo si lo activas.
- **Exploración:** el personaje guarda una máscara de bits de las zonas exploradas (`characters.exploredZones`); descubrir una subzona da experiencia y la revela en el mapa (niebla de guerra del mapa).
- **Hogar:** el posadero liga tu **piedra de hogar** a su posada. La piedra se canaliza 10 segundos (el daño la interrumpe) y te devuelve allí; tiempo de reutilización de 30 minutos desde el parche 3.1 (antes, una hora). Dentro de una posada o capital se acumula **experiencia descansada**.
- **Viaje rápido:** los **maestros de vuelo** (`TaxiNodes`, `TaxiPath`) llevan por rutas fijas entre nodos que el personaje ha descubierto (`characters.taximask`, una lista de nodos conocidos), pagando según la distancia. Entre continentes, barcos y zepelines con horario.
- **Monturas:** en el clásico, montura al nivel 40 (+60 % de velocidad) y épica al 60 (+100 %); no se monta en combate ni en interiores, y montar tarda unos segundos. En WotLK las monturas son hechizos aprendidos.
- **Muerte:** al morir se aparece como espíritu en el **cementerio** más cercano de tu facción. Puedes correr hasta tu cadáver y resucitar allí sin coste, o pedir al **sanador espiritual** del cementerio que te resucite con **debilidad por resurrección** (en el clásico, -75 % de atributos durante hasta 10 minutos desde el nivel 20) y un 25 % de pérdida de durabilidad.

> Solo para aprender: no se copia código de los emuladores (GPL/AGPL).

## Decisiones para Tierras Fantasma
**Distancias:** el movimiento es libre (decisión del 2026-12-08); todas las distancias de este documento se miden entre las posiciones continuas que simula el servidor, usando la casilla de 32 × 32 px solo como unidad (1 casilla = 32 px). El terreno y los trozos de 64 × 64 siguen siendo de casillas.

1. **La unidad es la región.** El generador divide cada continente en provincias con diagramas de Voronoi (`idea.md`). Cada provincia es una **región** con nombre (cadenas de Markov), nivel y tipo. Es también la unidad de descubrimiento que ya usa `04-experiencia-y-niveles.md`.
2. **Plantillas de lugar.** Las zonas iniciales y las capitales no salen del ruido: son **plantillas diseñadas a mano** (como trozos de mapa prefabricados) que el generador coloca en sitios reservados de cada semilla, aplanando y adaptando el terreno de alrededor. Así se pueden escribir sus misiones y su introducción al lore. El resto del mundo es generado.
3. **Tipos de región:**
   - **Inicial** (8, una por raza): nivel 1-10, solo su facción, sin JcJ.
   - **Capital** (8): santuario, sin JcJ, guardias, posada, comercio, casa de postas.
   - **De nivel:** el nivel sube con la distancia al territorio inicial de su facción (`idea.md`: «cuanto más lejos, más riesgo y mejor botín»).
   - **En disputa:** en la frontera entre facciones, con al menos una Brecha y JcJ siempre activo (reglas en `18-brechas-y-jcj.md`).
4. **Mapa y minimapa con niebla de guerra real.** El servidor solo envía los trozos cercanos; el mapa grande se dibuja con un **resumen de baja resolución** de los trozos que el personaje ha visto, que también envía el servidor. Nadie ve el mapa de lo que no ha explorado.
5. **Insignia de hogar** en lugar de piedra de hogar: las **insignias de peregrino** eran recuerdos reales de los santuarios medievales. El posadero la «bendice» para su posada. 10 s de canalización, 30 minutos de reutilización.
6. **Viaje rápido medieval:** **casas de postas** (relevos reales de caballos y carruajes en los caminos) entre poblaciones de un continente, y **barcos** entre continentes desde los puertos, con horario. El viaje no es instantáneo: el personaje recorre la ruta a velocidad fija.
7. **Monturas propias de cada raza**, aprendidas como colección del personaje (estilo WotLK). Primera montura al nivel **20** (+60 %); montura veloz al **30** (+100 %), adaptado al nivel máximo de 30 (`04-experiencia-y-niveles.md`). Propuestas que no copian a WoW (ver preguntas abiertas): humanos, caballos de tiro y de guerra; enanos, carneros de montaña (ya en `razas.md`); elfos, ciervos de Hy-Brasil; gnomos, mulas de Mayda; orcos, renos de la tundra de Thule; trolls, alces de Buss; goblins, asnos de carga de las Siete; no muertos, caballos ahogados.
8. **Cementerios: dónde están y de quién son.** Este documento decide la **colocación** de los cementerios en el mundo generado y su **dueño**; las reglas de muerte (espíritu, cadáver, resurrección, penalización) son de `07-muerte-y-resurreccion.md`. Propuesta de nombre para el PNJ que resucita en el cementerio: la **plañidera** (las plañideras lloraban a los muertos por oficio en la Edad Media), a confirmar en 07. En las regiones en disputa, el cementerio junto a la Brecha es del bando que la controla.
9. **Fuera:** vuelo libre, teletransportes de clase (los magos de WoW abren portales; aquí no por ahora), mapas dibujados a mano, instancias (ver `20-progresion-extra.md`).

## Requisitos

**Regiones**
R1. El generador asigna a cada región, de forma determinista con la semilla: `region_id` estable, nombre, continente, tipo (`starter`, `capital`, `leveled`, `contested`), facción dueña (`seal`, `veil`, `none`), rango de nivel y lista de trozos que ocupa.
R2. Misma semilla y misma versión del generador producen las mismas regiones con los mismos ids. Un cambio de versión del generador que mueva regiones exige una migración de datos de los jugadores (descubrimientos, ligaduras de hogar, postas conocidas); el servidor no arranca si la versión guardada no coincide con la del generador y no hay migración.
R3. El nivel de una región de nivel crece con la distancia en casillas al centro del territorio de su facción, según una tabla en datos, y nunca supera el nivel máximo del juego.
R4. Las regiones en disputa están en la frontera entre los territorios de las dos facciones y cada una contiene al menos una Brecha.
R5. El servidor conoce en todo momento la región de cada personaje a partir de su posición libre: la casilla del terreno que hay bajo esa posición (posición / 32 px, redondeo hacia abajo) da el trozo y la región, sin recorrer todas las regiones. Al cambiar de región, envía `SMSG_REGION_CHANGED`.
R6. **Plantillas de lugar:** las 8 zonas iniciales y las 8 capitales se colocan en posiciones reservadas por el generador. Una semilla que no puede colocar alguna se descarta en la validación del mundo (el servidor no arranca con ella).
R7. Cada región tiene una marca `sanctuary` (sin JcJ, sin daño entre jugadores) que es verdadera en capitales y zonas iniciales.

**Descubrimiento**
R8. Un personaje descubre una región la primera vez que su posición, según el servidor, entra en ella. El descubrimiento y la experiencia (fórmula en `04-experiencia-y-niveles.md`) se guardan en la misma transacción y se envían con `SMSG_REGION_DISCOVERED`.
R9. Cada región da experiencia de exploración una sola vez por personaje.
R10. Descubrir una Brecha, una casa de postas o un puerto también se guarda y se notifica.
R11. **Niebla del mapa:** el servidor guarda qué trozos ha visto cada personaje (un bit por trozo y continente). Un trozo se marca como visto cuando entra en el radio de visión del personaje.
R12. **Mapa grande:** `CMSG_MAP_QUERY` devuelve, para un continente, el resumen de los trozos vistos: un color de bioma por bloque de 8 × 8 casillas, ríos, caminos, nombres de regiones descubiertas y lugares descubiertos (posadas, postas, Brechas con su dueño, cementerios). Nunca datos de trozos no vistos.
R13. **Minimapa:** el cliente lo dibuja con los trozos que ya tiene cargados; el servidor añade marcas de miembros del grupo (`15-social-grupos-y-hermandades.md`) y de PNJ de misión visibles.
R14. El resumen del mapa se genera en el servidor fuera del tick y se puede cachear por (semilla, versión, trozo).

**Posadas, descanso e insignia de hogar**
R15. Cada capital y cada aldea generada con posada tiene un posadero (PNJ) y un área de posada (rectángulo de casillas). Dentro de esa área y dentro de las capitales, el personaje está «descansando» (zona de descanso de `04-experiencia-y-niveles.md`).
R16. Hablar con un posadero a 3 casillas o menos permite ligar la insignia de hogar a esa posada. Solo hay una ligadura por personaje.
R17. Al crear un personaje, su insignia está ligada a la posada de su zona inicial.
R18. Usar la insignia inicia una canalización de 10 s; se interrumpe al moverse, al recibir daño o al entrar en combate. Al completarse, el servidor teletransporta al personaje a la posada ligada.
R19. La insignia tiene 30 minutos de reutilización, guardados en el servidor y que corren también desconectado.
R20. No se puede usar la insignia en combate, muerto, como espíritu, durante un viaje de postas o barco, ni en los últimos 2 minutos antes de la campana si el personaje está dentro de una región en disputa (por decidir; ver preguntas abiertas).

**Casas de postas y barcos **
R21. El generador coloca casas de postas en las capitales y en algunas aldeas de cada continente, unidas por caminos, y calcula las rutas entre postas conectadas (grafo determinista con la semilla).
R22. Un personaje descubre una posta hablando con su maestro de postas. Solo puede viajar entre postas descubiertas por él y de su facción (o neutrales).
R23. El precio lo calcula el servidor según la distancia de la ruta (tabla en datos) y se cobra al empezar, en la misma operación que inicia el viaje.
R24. Durante el viaje, el servidor mueve al personaje por la ruta a velocidad fija (por defecto, 3 veces la velocidad a pie). El personaje no puede actuar, no puede ser atacado y no recibe experiencia por descubrir regiones (sí marca trozos vistos). Al llegar, aparece junto a la posta de destino.
R25. Si el personaje se desconecta durante el viaje, al volver aparece en la posta de destino.
R26. **Barcos:** cada puerto tiene rutas a puertos de otros continentes con horario fijo: cada 60 segundos sale uno de cada punta. El personaje habla con el capitán, elige ruta y espera en el muelle; quien no está cerca cuando zarpa, se queda en tierra. Son **gratis** y llevan a las dos facciones, como en WoW.
R27. Todos los continentes están en el mapa 0, con mar en medio. El barco navega hasta mar abierto, el servidor lo pasa a las aguas del otro puerto y entra navegando: se ve zarpar y se ve llegar, sin cruzar miles de casillas de agua.

**Monturas (v0.2)**
R28. Las monturas son una colección por personaje (`character_mount`): se aprenden con un objeto o un entrenador y no ocupan inventario.
R29. Requisitos: nivel 20 y la habilidad de equitación básica para monturas normales (+60 % de velocidad); nivel 30 y equitación veloz para monturas veloces (+100 %). Cada montura indica su tipo. Valores en datos.
R30. Montar tarda 1,5 s de lanzamiento; se interrumpe con movimiento o daño. No se puede montar en combate, dentro de edificios o mazmorras, como espíritu ni durante un viaje.
R31. El personaje desmonta al entrar en combate, al recibir daño de un jugador, al entrar en un edificio o al usar cualquier acción que no sea moverse o hablar.
R32. La velocidad de movimiento de un personaje montado la decide el servidor según la montura y la equitación. La validación del movimiento usa siempre la velocidad que el servidor tiene guardada, nunca la que dice el cliente.
R33. Cualquier montura puede usarse por cualquier raza de la facción si se tiene; las raciales se compran a su capital con reputación Amigo o más (`16-misiones-y-reputacion.md`). Las de la otra facción, nunca.

**Cementerios (colocación y dueño; la mecánica de muerte está en `07-muerte-y-resurreccion.md`)**
R34. El generador coloca al menos un cementerio por región (y uno más cada 150 casillas en regiones grandes), dentro o junto a una población y en terreno transitable. Cada cementerio tiene facción (`seal`, `veil`, `neutral`) y un PNJ que resucita.
R35. El cementerio que corresponde a un personaje muerto es el más cercano a su cadáver (distancia euclídea entre posiciones) de su facción o neutral en el mismo continente. El servidor ofrece esta consulta a `07-muerte-y-resurreccion.md`.
R36. En regiones en disputa, el cementerio de la Brecha pertenece al bando que controla la Brecha y cambia de dueño en la misma transacción en la que cambia la Brecha (`18-brechas-y-jcj.md`). Los espíritus de la facción que lo pierde pasan al siguiente cementerio válido.
R37. Ningún cementerio de una facción está a menos de 40 casillas de un cementerio de la otra, para que no se pueda acampar a la salida.
R38. **Atascado:** un comando de ayuda (`/atascado`) lleva al personaje (vivo o espíritu) al cementerio válido más cercano; reutilización de 30 minutos; la penalización, si la hay, la define `07-muerte-y-resurreccion.md`. Para casos graves existe el ticket de ayuda (`19-gm-y-moderacion.md`).

## Datos

### `world` (contenido y configuración)
**`region_level_curve`**: (`distance_from`, `distance_to`, `min_level`, `max_level`) para R3.
**`place_prefab`**: (`id`, `kind` `starter|capital|village|outpost`, `race_id` nullable, `width`, `height`, `tiles_ref` (archivo de datos), `anchors_ref`) para las plantillas de lugar.
**`travel_price`**: (`distance_from`, `distance_to`, `price`) para postas y barcos.
**`ship_route_template`**: (`id`, `from_port_anchor`, `to_port_anchor`, `departure_every_s`, `duration_s`, `price`, `faction_side`).
**`mount_template`**: (`id`, `name_key`, `race_id` nullable, `faction_side`, `speed_pct`, `required_riding`, `required_level`, `source` `vendor|quest|achievement|event`, `sprite_ref`).
**`riding_skill`**: (`id`, `name_key`, `required_level`, `max_speed_pct`, `price`).
**`unstuck_config`**: `cooldown_s` (1800).
**`hearth_config`**: `cast_s` (10), `cooldown_s` (1800).

### `characters` (estado de la semilla y del jugador)
**`world_region`** (lo genera el servidor y lo guarda como caché verificable)
| Campo | Tipo | Notas |
|---|---|---|
| `region_id` | u32 PK | Estable para (semilla, versión) |
| `continent_id` | u16 | |
| `name` | texto | Generado |
| `kind` | enum | `starter`, `capital`, `leveled`, `contested` |
| `faction_side` | enum | |
| `min_level`, `max_level` | u8 | |
| `sanctuary` | bool | |
| `generator_version` | u32 | Para R2 |

**`world_poi`**: (`poi_id`, `region_id`, `kind` `inn|post_house|port|graveyard|brecha|village`, `tile_x`, `tile_y`, `faction_side`, `npc_spawn_id`). Generado y determinista.
**`world_route`**: (`route_id`, `from_poi`, `to_poi`, `length_tiles`, `path_ref`).
**`world_meta`**: (`seed`, `generator_version`, `generated_at`).

**`character_exploration`** ya definida en `04-experiencia-y-niveles.md` (`character_guid`, `region_id`, `discovered_at`). Este sistema la usa tal cual.
**`character_poi_known`**: (`character_guid`, `poi_id`, `discovered_at`) para postas, puertos, Brechas.
**`character_seen_chunks`**: (`character_guid`, `continent_id`, `bitmap` binario comprimido).
**`character_homebind`**: (`character_guid` PK, `poi_id` (posada), `hearth_ready_at`).
**`character_mount`**: (`character_guid`, `mount_template_id`, `learned_at`).
**`character_riding`**: (`character_guid`, `riding_skill_id`).
Cadáveres y espíritus: datos en `07-muerte-y-resurreccion.md`.
**`character_travel`**: (`character_guid` PK, `kind` `post|ship`, `route_id`, `started_at`, `arrives_at`, `dest_poi`) mientras dura el viaje (R25).

## Implementación v0.1
Lo que hace el servidor hoy (`server/src/game/systems/s17_zones/`, datos en `server/data/s17_zones/`):
- **Seis continentes en un mapa** (`odd/tasks/mundo-grande.md`): **San Borondón** e **Hy-Brasil** (Sello), **Antilia** y **Thule** (Velo), las **Tierras Rasgadas** (en disputa) y las **Islas del Sudario**. 8 zonas iniciales, 8 capitales, 9 zonas de nivel por facción y 7 en disputa (tabla abajo). Cada zona es de una pieza y su nivel crece desde la entrada: entre dos provincias seguidas de una zona hay 4 niveles como mucho, y dos zonas que se tocan tienen franjas que se encuentran.
- **Barcos:** 7 rutas en `server/data/s17_zones/ships.json` (lo escribe `tools/world/lanes.py`): las Lindes–Frislanda, la Feria–Thule, las Lindes–Puerto Franco, la Feria–Puerto Franco, Puerto Franco–las Arenas, las Arenas–el Sudario y Frislanda–Thule. Desde cualquier continente se llega a todos. El horario es una cuenta pura (`ship_lines.cpp`): sale del reloj del mundo, así que no se guarda nada. Embarcado no se puede actuar ni pelear. Quien se desconecta a bordo aparece en el puerto de destino.
- **Zona y región:** una **zona** (nombre, niveles, dueño, santuario, descanso) agrupa **regiones** del sistema 22. Qué provincias son de cada zona lo dice el atlas (`server/data/s22_worldgen/atlas.json`), y `RegionInfo.zone_id` manda sobre cualquier otra cuenta. En un mundo sin atlas (los de los tests), la región con la capital o el inicio de una raza es su zona, y el resto va a la primera zona de nivel de la facción dueña o a la primera en disputa. La tabla `region_zones` (o `IZones::map_region_to_zone`) fuerza una región. Sin regiones se usan rectángulos en datos. La región es la unidad de exploración. Una ciudad es entera de su zona, aunque su planta pise la región vecina.
- **JcJ (decisión B7):** solo entre facciones distintas, con los dos personajes en una zona en disputa (no santuario) y con nivel ≥ 10. En el territorio de una facción no hay JcJ para nadie, salvo el daño periódico que ya se llevaba al cruzar, que sigue hasta acabarse (05, R20).
- **Descanso:** dentro de la planta de una capital, a 8 casillas o menos de la marca `inn` de un pueblo o de un poblado inicial, y a 8 de cada punto de inicio. En una capital sin planta, 24 casillas alrededor.
- **Insignia de hogar:** se liga en un posadero (`CMSG_BINDER_ACTIVATE` o la opción del menú del 08) a la posición del posadero; sin ligar, al punto de inicio de la raza. 10 s de canalización (se interrumpe al moverse, al recibir daño o al entrar en combate; no se gasta la reutilización) y **30 minutos** de reutilización, en datos (la petición hablaba de 1 hora; manda la decisión 5).
- **Casas de postas (adelantadas a la v0.1, sin monturas):** una posta en cada capital, pueblo, campamento, puerto, punto de inicio y Brecha, en la marca `flight` si el lugar tiene planta; rutas generadas (cada punto de inicio con la capital más cercana de su facción, las capitales de cada facción en árbol, los pueblos de cada facción en árbol con su capital más cercana, y cada Brecha con la parada más cercana de cada facción). La red es **de cada continente**: ninguna ruta cruza el mar, para eso están los barcos. Las postas de los puertos son neutrales. Se descubre una posta hablando con su maestro; se viaja por la ruta más corta entre postas conocidas y de tu facción o neutrales, pagando `max(10, 2 × casillas)` cornados con `IMoney`. El servidor mueve al personaje tramo a tramo a 12 casillas/s (`IVisibility::relocate`) y al llegar envía `SMSG_TELEPORT`. Si sale del mundo a mitad de viaje, aparece en el destino.
- **Lugares con nombre:** al entrar en la planta de un lugar (o a 24 casillas de un punto de inicio sin planta, en un mundo con otra semilla) se publica `PlaceEntered` (`key`, `poi_id`, `first`), que usan las misiones de explorar. La primera vez, el lugar se guarda y se manda en `SMSG_MAP_PLACES`; al entrar al mundo se mandan todos los que conoce el personaje, de 100 en 100 (`more` = 1 si falta otro mensaje). El cliente no recibe nunca un lugar que el personaje no ha visto.
- **Insignia en un muro:** si la posada ligada cae ahora en un sitio que no se pisa, se aparece en la casilla andable más cercana.
- **Persistencia:** `character_zone`, `character_homebind`, `character_taxi_node`, `character_place` (lugares que conoce) y las filas de `character_exploration` (tabla del 04).
- **Fuera de la v0.1 de este sistema:** mapa grande y niebla del mapa (R11-R14), cementerios (los coloca el 22 y los usa el 07), monturas y `/atascado`.

Zonas de nivel y en disputa (las iniciales son 1-10 y las capitales, 5-10):

| Id | Zona | Dueño | Niveles |
|---|---|---|---|
| 20 | Marcas del Concilio | Sello | 9-18 |
| 22 | Sierra de la Plata Negra | Sello | 17-26 |
| 42 | Prados de Frislanda | Sello | 9-18 |
| 44 | Cumbres de la Escarcha | Sello | 18-27 |
| 24 | Costa de los Calafates | Sello | 25-33 |
| 26 | Bosque de Mag Mell | Sello | 32-40 |
| 28 | Páramos de la Vigilia | Sello | 38-46 |
| 29 | Confín de los Relojes | Sello | 45-53 |
| 40 | Islas del Sudario | Sello | 51-58 |
| 21 | Costas del Juramento | Velo | 9-18 |
| 23 | Marismas de los Remeros | Velo | 17-26 |
| 43 | Tundra de los Libres | Velo | 9-18 |
| 45 | Fiordos de Buss | Velo | 18-27 |
| 25 | Estepa de los Tratos | Velo | 25-33 |
| 27 | Bosques de Piedra | Velo | 32-40 |
| 31 | Riberas de Antilia | Velo | 38-46 |
| 33 | Colmillos de Thule | Velo | 45-53 |
| 41 | Arenas del Fin del Mapa | Velo | 51-58 |
| 46 | Costa Franca | En disputa | 22-31 |
| 47 | Collados del Peregrino | En disputa | 29-38 |
| 48 | Selva de los Mapas | En disputa | 35-44 |
| 30 | Tierras Rasgadas | En disputa | 40-50 |
| 32 | Bosque Partido | En disputa | 46-54 |
| 34 | Desierto de la Sed | En disputa | 50-58 |
| 36 | Cima del Velo | En disputa | 56-60 |

Opcodes reales (`shared/protocol/opcodes/17-zones.json`, 0x1101-0x1111): `SMSG_ZONE_CHANGED`, `SMSG_EXPLORATION`, `CMSG_BINDER_ACTIVATE`, `SMSG_BIND_POINT`, `CMSG_USE_HEARTHSTONE`, `SMSG_HEARTHSTONE_RESULT`, `SMSG_TELEPORT` (el cliente se coloca y reinicia la predicción), `CMSG_TAXI_NODES`, `SMSG_TAXI_NODES`, `CMSG_ACTIVATE_TAXI`, `SMSG_TAXI_RESULT`, `SMSG_TAXI_NODE_DISCOVERED`, `SMSG_MAP_PLACES`, `CMSG_SHIP_ROUTES`, `SMSG_SHIP_ROUTES`, `CMSG_SHIP_BOARD` y `SMSG_SHIP_RESULT`. Sustituyen a los nombres provisionales de la tabla de mensajes.

## Mensajes cliente-servidor
| Opcode | Dirección | Estado de sesión | Contenido | Validación del servidor |
|---|---|---|---|---|
| `SMSG_REGION_CHANGED` | servidor → cliente | — | `region_id`, nombre, tipo, niveles, `sanctuary`, `pvp_state` | — |
| `SMSG_REGION_DISCOVERED` | servidor → cliente | — | `region_id`, `xp` | — |
| `SMSG_POI_DISCOVERED` | servidor → cliente | — | `poi_id`, `kind` | — |
| `CMSG_MAP_QUERY` | cliente → servidor | `in_world` | `continent_id` | Continente existe; ritmo: 1 cada 10 s; la respuesta solo incluye trozos vistos (R12) |
| `SMSG_MAP_DATA` | servidor → cliente | — | Resumen por bloques, nombres y lugares descubiertos | — |
| `CMSG_BINDER_ACTIVATE` | cliente → servidor | `in_world` | `npc_guid` | Es posadero; distancia ≤ 3; vivo |
| `SMSG_BINDPOINT_UPDATE` | servidor → cliente | — | `poi_id`, nombre de la posada | — |
| `CMSG_USE_HEARTH` | cliente → servidor | `in_world` | — | R18-R20; reutilización en el servidor |
| `SMSG_HEARTH_RESULT` | servidor → cliente | — | `result` (`casting`, `interrupted`, `cooldown`, `not_allowed`, `done`), `seconds` | — |
| `CMSG_POST_HOUSE_HELLO` | cliente → servidor | `in_world` | `npc_guid` | Maestro de postas; distancia; facción; descubre la posta si no la conocía |
| `SMSG_POST_HOUSE_ROUTES` | servidor → cliente | — | Destinos conocidos con precio y duración | — |
| `CMSG_POST_HOUSE_TRAVEL` | cliente → servidor | `in_world` | `npc_guid`, `dest_poi` | Distancia; destino conocido y conectado; no en combate ni montado (desmonta); moneda (transacción) |
| `CMSG_SHIP_BOARD` | cliente → servidor | `in_world` | `npc_guid`, `route_id` | Capitán; distancia; facción; moneda; plazas de la salida |
| `SMSG_TRAVEL_STATE` | servidor → cliente | — | `kind`, `route_id`, `progress`, `arrives_in_s` | — |
| `CMSG_MOUNT` | cliente → servidor | `in_world` | `mount_template_id` | La tiene; R29-R30 |
| `CMSG_DISMOUNT` | cliente → servidor | `in_world` | — | Está montado |
| `SMSG_MOUNT_STATE` | servidor → cliente | — | `guid`, `mount_template_id` o 0, `speed_pct` (a todos los que lo ven) | — |
| `CMSG_UNSTUCK` | cliente → servidor | `in_world` | — | Reutilización (R41) |

## Reglas de autoridad y anti-trampas
- **La posición es siempre la del servidor.** Descubrir, entrar en una posada, reclamar el cadáver, hablar con PNJ: todo se mide con la posición libre que el servidor ha simulado a partir de las entradas del cliente; la casilla es solo la unidad de distancia (32 px) y la forma de saber qué terreno hay debajo.
- **Niebla real:** el servidor no envía trozos lejanos ni el mapa de lo no visto (R12). Un cliente modificado no puede revelar el mapa.
- **Velocidad montada en el servidor** (R32): el «speedhack» con una montura falsa no sirve.
- **Viajes cobrados y movidos por el servidor** (R23-R24): no se puede pedir una ruta no descubierta ni saltar al destino.
- **Insignia y atascado como teletransporte gratis:** reutilización guardada en el servidor (R19, R38); si atascado no tuviera penalización, se usaría como atajo: lo decide 07.
- **Huir del combate o de la batalla:** la insignia se interrumpe con daño y no se usa en combate (R18, R20).
- **Acampar cadáveres** (matar a alguien una y otra vez al resucitar): distancia mínima entre cementerios enemigos (R37), protección al resucitar (07) y reglas de honor decreciente en `18-brechas-y-jcj.md`.
- **Plantillas y semillas validadas al arrancar** (R2, R6): un mundo mal generado no llega a los jugadores.

## Observabilidad
Sin nombres de personajes. Los nombres de regiones son contenido generado, no datos personales.

**Eventos anchos:**
- `world.generated`: `seed_hash`, `generator_version`, `regions`, `pois`, `duration_ms`, `prefab_failures`.
- `region.discovered`: `region_id`, `region_kind`, `char_level`, `region_min_level`.
- `travel.started` / `travel.arrived`: `kind`, `route_id`, `length_tiles`, `price`.
- `hearth.used`: `result`, `from_region_kind`.
- `mount.changed`: `action` (`mount`, `dismount`, `forced_dismount`), `reason`.
- `graveyard.owner_changed`: `poi_id`, `region_id`, `new_side`, `cycle_id`.
- `unstuck.used`: `region_kind`, `alive` bool.
- `map.query`: `continent_id`, `chunks_seen`, `duration_ms`.

**Métricas:**
- `regions_discovered_total{region_kind}`, histograma de distancia del cadáver al cementerio asignado (si es muy alta, faltan cementerios).
- `travel_trips_total{kind}`, `money_spent_total{sink="travel"}` (salida de moneda para la economía).
- `map_summary_generation_ms`, `map_summary_cache_hit_ratio`.
- Mapa de calor agregado de muertes por región (sin ids de personaje) para encontrar zonas mal ajustadas.

## Casos de prueba
**Normales**
1. Generar dos veces con la misma semilla y versión: mismas regiones, ids, nombres, posadas, postas y cementerios.
2. Entrar en una región nueva: experiencia concedida y región marcada en la misma transacción; volver a entrar no da nada.
3. Ligar la insignia en una posada y usarla desde lejos: a los 10 s aparece en la posada; volver a usarla a los 29 minutos da `cooldown`.
4. Descubrir dos postas y viajar entre ellas: se cobra el precio, el personaje recorre la ruta y aparece en el destino.
5. Desconectarse a mitad de viaje y volver: aparece en el destino.
6. Montar con nivel 20 y equitación básica: velocidad +60 % validada por el servidor.
7. Un personaje muere entre un cementerio propio a 60 casillas y uno enemigo a 20: se le asigna el propio.
8. Todas las regiones de una semilla de prueba tienen al menos un cementerio en terreno transitable.
9. La Brecha de una región en disputa cambia de bando: su cementerio cambia de facción.

**Límites**
10. Personaje con su posición justo en la línea entre dos casillas de regiones distintas: pertenece a una sola región (la de la casilla que da el redondeo hacia abajo), siempre la misma.
11. Ningún par de cementerios de facciones distintas está a menos de 40 casillas en una semilla de prueba.
12. Personaje del bando que pierde una Brecha, como espíritu en su cementerio: pasa al siguiente cementerio válido.
13. Montura veloz con nivel 29: rechazada.

**Abusos**
14. `/atascado` usado para cruzar un río sin puente: lleva al cementerio más cercano, nunca a la otra orilla elegida por el jugador.
15. `CMSG_MAP_QUERY` de un continente no visitado: respuesta vacía, sin trozos.
16. `CMSG_POST_HOUSE_TRAVEL` a una posta no descubierta o de la otra facción: rechazado y sin cobro.
17. Movimiento a velocidad montada sin estar montado según el servidor: corregido por la validación del movimiento.
18. Usar la insignia y recibir daño a los 9 s: interrumpida, sin teletransporte, sin gastar la reutilización.
19. `CMSG_UNSTUCK` dos veces en 10 minutos: la segunda rechazada.
20. Cambiar la versión del generador sin migración: el servidor no arranca y lo explica en el log.

## Preguntas abiertas
1. ~~**v0.1 tiene un solo continente**~~ Primero se decidió uno solo (C5); con el mundo grande son seis, y cada raza empieza en el de su facción. Pregunta original: (`idea.md`), pero `razas.md` da a cada raza una isla natal distinta (San Borondón, Frislanda, Hy-Brasil, Mayda, Thule, Buss, Antilia, Isla de los Demonios). ¿En la v0.1 las 8 zonas iniciales están en el mismo continente (cada facción en un extremo) y las islas natales llegan en la v0.2? Hay que decidirlo antes de diseñar el generador.
2. **Nombres:** «insignia de hogar» (insignia de peregrino), «casas de postas» y «plañidera» (esta última, a decidir junto con `07-muerte-y-resurreccion.md`). ¿Te gustan?
3. **Monturas por raza:** caballos, carneros, ciervos, mulas, renos, alces, asnos y caballos ahogados. ¿Vale, o prefieres otras? (He evitado lobos, raptores y mecazancudos por ser demasiado de WoW).
4. **Niveles de montura:** 20 y 30 con nivel máximo 30. ¿O la montura antes (nivel 10) para que el mundo enorme no se haga pesado?
5. **Insignia antes de la campana:** ¿se bloquea su uso en regiones en disputa justo antes de la batalla? Como la batalla se resuelve en lote, quizá no hace falta.
6. **Cementerio de la Brecha:** ¿cambia de dueño con la Brecha (como los cementerios de los campos de batalla de WoW) o es siempre neutral?
7. **Barcos con horario:** ¿cada 10 minutos? Hacen bonito pero obligan a esperar.
8. ~~**Tamaño del mundo**~~ Decidido (`odd/tasks/mundo-grande.md`): 64 × 64 provincias de 256 casillas, 891 con tierra. Pregunta original: ¿cuántas regiones por continente y de qué tamaño? Afecta al ritmo de descubrimiento (experiencia) y a cuántos cementerios y postas hay.

## Fuentes
- [Warcraft Wiki: Hearthstone (posadero, 10 s de canalización, 30 minutos desde el parche 3.1)](https://warcraft.wiki.gg/wiki/Hearthstone)
- [Warcraft Wiki: Spirit Healer (sanador espiritual)](https://warcraft.wiki.gg/wiki/Spirit_Healer)
- [Warcraft Wiki: Resurrection Sickness (debilidad por resurrección)](https://warcraft.wiki.gg/wiki/Resurrection_sickness)
- [Resurrection Sickness (WoW), Allakhazam (-75 %, hasta 10 minutos, 25 % de durabilidad)](https://wow.allakhazam.com/wiki/Resurrection_Sickness_(WoW))
- [Blizzard Support: personaje atascado muerto (Character Stuck)](https://support.blizzard.com/de/article/12728)
- [AzerothCore wiki: characters (taximask, exploredZones)](https://www.azerothcore.org/wiki/characters)
- [TrinityCore: NGrid (carga de grids y visibilidad)](https://trinitycore.net/d1/de5/ngrid_8cpp_source)
- [Foro de TrinityCore: el sistema de grids](https://talk.trinitycore.org/t/grid-system/30188)
