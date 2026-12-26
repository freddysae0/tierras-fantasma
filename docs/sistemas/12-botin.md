# Botín

> **Estado:** implementado: botín de criaturas en solitario, `roll` y `grant` (v0.1) y reparto en grupo con sus cuatro modos (v0.2); la recolección es del sistema 13 y la entrega de recompensas de Brechas del 18. · **Versión del juego:** v0.1 (botín de criaturas en solitario, recolección de Minería y Herboristería, botín de las batallas por Brechas) · v0.2 (reparto en grupo con los cuatro modos, Desuello, Pesca) · **Depende de:** objetos (`09-objetos.md`), inventario (`10-inventario-y-equipo.md`), moneda y correo (`11-moneda-vendedores-y-comercio.md`), profesiones (`13-profesiones-y-fabricacion.md`), criaturas y combate, grupos, batallas por Brechas, mundo por semilla.

## Qué es
Lo que se gana al matar una criatura, al picar una veta, al coger una planta, al desollar una piel y al terminar una batalla por una Brecha. El jugador abre el cadáver o el nodo, ve una ventana con monedas y objetos y los recoge. En grupo, el botín se reparte según el modo que elija el líder (libre, por turnos, maestro despojador o necesidad/codicia) y los objetos buenos se sortean. Después de cada batalla de las 00:00, 06:00, 12:00 y 18:00, el botín de la Brecha llega por correo.

## Cómo lo hace WoW (y sus emuladores)
- **Tablas de botín** en `world`: `creature_loot_template` (enlazada desde `creature_template.lootid`), `gameobject_loot_template` (cofres, vetas y plantas), `skinning_loot_template` (desuello, y minería y herboristería sobre criaturas), `fishing_loot_template` (por zona), `reference_loot_template` (tablas compartidas).
- **Campos:** `Entry` (qué tabla), `Item`, `Reference` (otra tabla que se procesa entera si sale), `Chance` (probabilidad), `QuestRequired` (solo cae si tienes la misión), `LootMode` (máscara para modos especiales), `GroupId`, `MinCount`, `MaxCount`. **De cada grupo cae como mucho un objeto**; si las probabilidades del grupo suman 100, siempre cae uno; las entradas con probabilidad 0 se reparten a partes iguales lo que falte. El cliente enseña como mucho 16 entradas (moneda incluida).
- **El objeto del botín todavía no existe:** el servidor guarda en memoria qué plantilla y cuántas; la instancia (con su guid) se crea al guardarlo en el inventario.
- **Derecho al botín ("tap"):** el primer jugador o grupo que daña a la criatura es el dueño de su botín.
- **Modos de reparto en grupo:** **libre** (cualquiera coge cualquier cosa), **por turnos** (cada cadáver es de un miembro, en rueda), **maestro despojador** (una persona elegida por el líder reparte), **botín de grupo / necesidad antes que codicia** (los objetos por encima del **umbral de calidad**, poco común por defecto, se sortean; por debajo, por turnos). En necesidad/codicia cada uno elige **necesidad**, **codicia** o **pasar**; la codicia solo cuenta si nadie pidió necesidad; quien no puede equiparse un objeto no puede pedir necesidad.
- **Mensajes:** `CMSG_LOOT` (guid del cadáver o nodo), `SMSG_LOOT_RESPONSE`, `CMSG_AUTOSTORE_LOOT_ITEM` (casilla del botín), `CMSG_LOOT_MONEY`, `CMSG_LOOT_RELEASE`, `SMSG_LOOT_REMOVED`, `SMSG_LOOT_START_ROLL`, `CMSG_LOOT_ROLL`, `SMSG_LOOT_ROLL_WON`, `CMSG_LOOT_MASTER_GIVE`.
- **Recolección:** las vetas y plantas son objetos del mundo con una tabla de botín; exigen la profesión con habilidad suficiente (y pico para minería), se agotan al recogerlas y reaparecen con un temporizador.

## Decisiones para Tierras Fantasma

### Qué copiamos
- Las tablas de botín con grupos, probabilidades, cantidades y referencias, en `world`.
- El botín en memoria hasta que se recoge, el derecho al botín del primero que daña y los cuatro modos de reparto con umbral de calidad.
- Necesidad solo si tu clase puede usar el objeto.

### Qué adaptamos
- **Distancias continuas:** el movimiento es libre; toda distancia de esta spec es la euclídea entre las posiciones del servidor, medida en casillas de 32 × 32 como unidad. Abrir un cadáver o un nodo exige estar a 2 casillas (64 px) o menos de su centro. El terreno y los nodos siguen colocados en casillas.
- **Azar con semilla registrada:** cada botín se tira con un generador sembrado con una semilla que se guarda en el evento del log. Igual que las batallas, cualquier botín se puede reproducir para investigar una queja o un bug.
- **Por turnos también respeta el umbral:** lo que esté por encima del umbral se sortea a necesidad/codicia aunque el modo sea por turnos (en WoW clásico, por turnos se lo quedaba todo uno). Es más justo y sigue la regla general de WoW de sortear lo bueno.
- **Si el ganador de una tirada no tiene sitio,** el objeto le llega por correo del sistema en vez de quedarse en el cadáver: nadie pierde lo que ganó.
- **Nodos de recolección por semilla:** la posición y el tipo de cada veta, planta o banco de peces salen de la semilla del mundo y del trozo de 64 × 64. La base de datos solo guarda si un nodo está agotado y hasta cuándo.
- **Un nodo lo trabaja una persona a la vez,** mientras dura el lanzamiento de recolectar. El siguiente espera.
- **Botín de las Brechas:** no hay cadáver ni ventana. El trabajo de la batalla calcula las recompensas de cada participante con la semilla de la batalla y las entrega por correo del sistema en la **misma transacción** que guarda el resultado de la batalla.
- **El pícaro "roba parte del botín"** (idea.md) con una tirada extra sobre la tabla de botín del bando perdedor; no se le quita nada a ningún jugador real.

### Qué dejamos fuera
- "Desencantar" como tercera opción de tirada (no hay profesión de desencantar).
- Botín personal (cada uno el suyo), que WoW añadió mucho después.
- Misiones (`QuestRequired`) hasta que exista el sistema de misiones; el campo existe desde el principio.

## Requisitos

**Generación**
R1. El botín de una criatura se genera en el servidor al morir, a partir de `creature_loot_template` y de la moneda de `creature_template` (mínimo y máximo), con un generador sembrado; la semilla se guarda en el evento `loot.generated`.
R2. De cada `group_id` distinto de 0 cae como mucho una entrada; las entradas con `group_id` 0 se tiran cada una por separado.
R3. Si las probabilidades de un grupo suman 100, siempre cae una entrada; al cargar, el servidor rechaza grupos que sumen más de 100 y referencias circulares, y no arranca.
R4. Una referencia que sale procesa entera su tabla de `reference_loot_template`, `max_count` veces.
R5. Una entrada con `min_game_version` mayor que la del reino nunca cae (`09-objetos.md` R31).
R6. El botín de un cadáver no tiene más de 16 entradas, moneda incluida.
R7. Los objetos del botín no son instancias: la instancia se crea, con guid nuevo, en la transacción que la guarda en el inventario de quien la recoge.

**Derechos y acceso**
R8. El dueño del botín es el primer personaje (o su grupo) que daña a la criatura; nadie más puede abrir el cadáver.
R9. Abrir un cadáver o un nodo exige estar vivo, a 2 casillas o menos y tener derecho; la ventana se cierra si el personaje se aleja más de 3 casillas.
R10. Un cadáver con botín dura 5 minutos (o hasta vaciarse); un cadáver con una tirada pendiente no desaparece hasta que se resuelve, y desde entonces queda al menos un minuto para recoger lo que nadie quiso.
R11. Cada entrada del botín tiene un estado: `AVAILABLE`, `TAKING` (escritura en curso), `TAKEN`, `ROLLING` o `ASSIGNED` (a un ganador); solo se puede recoger una entrada `AVAILABLE` (o `ASSIGNED` a ti).
R12. Al pedir una entrada, el servidor la pone en `TAKING` antes de lanzar la transacción; si la transacción falla, vuelve a `AVAILABLE`; si se confirma, pasa a `TAKEN`, se avisa con `SMSG_LOOT_REMOVED` a todos los que tienen la ventana abierta y solo entonces se envía `SMSG_ITEM_PUSH_RESULT`.
R13. Si quien recoge no tiene sitio, la entrada sigue `AVAILABLE` y recibe `INV_FULL`.
R14. Un objeto `ON_PICKUP` queda ligado al guardarse (`09-objetos.md` R15).

**Moneda**
R15. En solitario, la moneda va entera a quien la recoge.
R16. En grupo, la moneda se reparte a partes iguales entre los miembros vivos o muertos que estén en el mismo mapa y a 40 casillas o menos del cadáver; el resto de la división va a quien la recoge; todo en una transacción con una fila `LOOT_MONEY` por miembro.

**Reparto en grupo (v0.2)**
R17. El líder del grupo elige el modo (`FREE_FOR_ALL`, `ROUND_ROBIN`, `MASTER_LOOTER`, `NEED_BEFORE_GREED`), el umbral de calidad (por defecto, poco común) y, en maestro despojador, el maestro; el cambio se avisa a todo el grupo y solo afecta a los cadáveres posteriores.
R18. Libre: cualquier miembro con derecho puede recoger cualquier entrada (salvo R27b) y nada se sortea; gana la primera petición que procesa el hilo del mapa.
R19. Por turnos: cada cadáver se asigna en rueda al siguiente miembro elegible (en el mapa y a 40 casillas o menos); solo él ve y recoge las entradas por debajo del umbral. Cuando cierra la ventana o se va del mundo, lo que deja es de cualquiera del grupo.
R20. Por turnos y en necesidad o codicia, las entradas con calidad ≥ umbral pasan a `ROLLING` y se abre una tirada para los miembros elegibles en cuanto alguien abre el cadáver.
R21. En una tirada cada miembro elegible elige necesidad, codicia o pasar en 60 segundos; quien no elige, pasa. Quien se desconecta y vuelve a tiempo recibe otra vez la tirada con lo que queda.
R22. Solo pueden elegir necesidad quienes cumplen los requisitos para equiparse el objeto (`09-objetos.md` R13); para los no equipables, todos.
R23. Cuando todos han elegido o se acaba el tiempo, el servidor tira un número del 1 al 100 para cada uno de los que optan al objeto; gana el número más alto entre los que eligieron necesidad, o si nadie, entre los de codicia; un empate se repite entre los empatados.
R24. Si todos pasan, la entrada vuelve a `AVAILABLE` para el dueño del turno, o para cualquiera del grupo si ya cerró la ventana.
R25. El objeto va directo a las bolsas del ganador; si no tiene sitio o está desconectado, el servidor se lo envía por correo del sistema. La entrada solo se queda en `ASSIGNED` si no hay correo: espera a que el ganador esté en el mundo.
R26. Maestro despojador: abren el maestro y el dueño del turno, y cada uno ve lo suyo; las entradas ≥ umbral solo las puede asignar con `CMSG_LOOT_MASTER_GIVE` a un miembro elegible (en el mapa, a 40 casillas o menos, con sitio); las de debajo, por turnos. Si el maestro se va del mundo o del grupo, o no estaba cerca al morir la criatura, lo que no ha repartido se sortea.
R27. Ninguna tirada ni asignación puede dar un objeto a alguien que no estaba en el grupo cuando murió la criatura. Quien sale del grupo o es expulsado después conserva su derecho: nadie puede echar a otro para quedarse su premio.
R27b. Los objetos de misión no se sortean ni van por turnos: en todos los modos, también en libre, solo los ve y los coge quien tiene la misión. Con un solo miembro elegible no hay tirada: todo es suyo.

**Recolección**
R28. Los nodos (vetas, plantas, bancos de peces) se generan por semilla del mundo, trozo y versión del generador; el mismo trozo da siempre los mismos nodos.
R29. Recolectar exige: profesión aprendida con habilidad ≥ la del nodo, herramienta en el inventario si el tipo la pide, energía suficiente, nodo no agotado ni ocupado, y estar a 2 casillas o menos.
R30. La recolección es un lanzamiento (por defecto 3 segundos) que se interrumpe al moverse, recibir daño o alejarse; al terminar, se genera el botín con `gather_loot_template` y se abre la ventana.
R31. La energía se descuenta y la carga del nodo se resta en la transacción que guarda lo recogido; un nodo sin cargas queda agotado hasta `respawn_at`.
R32. Desollar (v0.2) solo es posible sobre un cadáver de criatura desollable, ya despojado de su botín, por quien tenía derecho o, pasados 30 segundos, por cualquier miembro de su facción.
R33. El estado agotado de un nodo se guarda en `world_node_state` y se envía a los clientes que tienen ese trozo cargado.

**Brechas**
R34. Al resolver una batalla, el trabajo calcula para cada participante sus recompensas con `battle_reward_template` según bando, resultado (ganó o perdió), papel (ataque o defensa) y categoría de la Brecha, usando la semilla de la batalla.
R35. Las recompensas de una batalla se guardan como cartas del sistema y filas de `battle_reward` en la misma transacción que el resultado de la batalla.
R36. `battle_reward` tiene clave única (`battle_id`, `character_guid`, `reward_index`): repetir el trabajo de la batalla no entrega dos veces.
R37. Repetir una batalla con la misma semilla y las mismas elecciones da exactamente las mismas recompensas.
R38. Los pícaros del bando ganador que participaron hacen una tirada extra con la tabla de botín del bando perdedor de esa Brecha; no se quita nada a ningún jugador.

## Datos

### `world`
- **`loot_template`** (una sola tabla con columna `source`, más fácil de leer que cinco copias): `source` (`CREATURE`, `GATHER`, `SKINNING`, `FISHING`, `REFERENCE`, `BATTLE`), `loot_id`, `item_entry` (o 0), `reference_id` (o 0), `chance` (en milésimas, 0-100.000), `group_id`, `min_count`, `max_count`, `quest_required`, `min_game_version`, `comment`. PK (`source`, `loot_id`, `item_entry`, `reference_id`).
- **`creature_template`** (de la spec de criaturas): `loot_id`, `skinning_loot_id`, `money_min`, `money_max`, `skinnable`.
- **`gather_node_template`**: `node_type` PK, `profession_id`, `required_skill`, `skill_yellow`, `skill_green`, `skill_grey` (para la subida de habilidad, ver `13-…`), `loot_id`, `tool_subclass` (o NULL), `energy_cost`, `cast_ms`, `charges_min`, `charges_max`, `respawn_seconds`, `biome_weights` (por bioma), `density_per_chunk`, `display_key`.
- **`fishing_zone`**: `biome` o región, `loot_id`, `required_skill`.
- **`battle_reward_template`**: `brecha_tier`, `outcome` (`WIN`, `LOSE`), `role` (`ATTACK`, `DEFEND`), `money_min`, `money_max`, `loot_id`, `xp`.

### `characters`
- **`world_node_state`**: `map_id`, `chunk_x`, `chunk_y`, `node_index`, `generator_version`, `charges_left`, `respawn_at`. PK (`map_id`, `chunk_x`, `chunk_y`, `node_index`). Solo hay fila si el nodo se ha tocado; se purga al reaparecer.
- **`group_loot_settings`** (o en la tabla de grupos): `group_id`, `method`, `threshold`, `master_guid`, `round_robin_index`.
- **`battle_reward`**: `battle_id`, `character_guid`, `reward_index`, `item_entry`, `count`, `money`, `mail_id`. UNIQUE (`battle_id`, `character_guid`, `reward_index`).
- El botín de cadáveres y nodos abiertos **vive solo en memoria** (en el hilo del mapa). No se guarda: si el servidor cae, ese botín no recogido se pierde, que es la opción segura (nunca duplica).

## Mensajes cliente-servidor
| Opcode | Dirección | Estado de sesión | Contenido | Validación del servidor |
|---|---|---|---|---|
| `CMSG_LOOT` | cliente → servidor | `in_world` | `target_guid` (cadáver o nodo ya recolectado) | R8-R10; vivo; no está comerciando |
| `SMSG_LOOT_RESPONSE` | servidor → cliente | — | `loot_id`, `money`, entradas (`loot_slot`, `entry`, `count`, `state`, `roll_id` si se sortea) | Solo las entradas que ese jugador puede ver |
| `CMSG_AUTOSTORE_LOOT_ITEM` | cliente → servidor | `in_world` | `request_id`, `loot_id`, `loot_slot` | Ventana abierta, a ≤ 3 casillas, entrada `AVAILABLE` (o `ASSIGNED` a él) según el modo; R11-R14 |
| `CMSG_LOOT_MONEY` | cliente → servidor | `in_world` | `request_id`, `loot_id` | Ventana abierta; la moneda no recogida aún; R15-R16 |
| `CMSG_LOOT_RELEASE` | cliente → servidor | `in_world` | `loot_id` | Cierra la ventana; si el cadáver queda vacío, se marca para desaparecer |
| `SMSG_LOOT_REMOVED` | servidor → cliente | — | `loot_id`, `loot_slot` | A todos los que tienen la ventana abierta |
| `SMSG_LOOT_MONEY_NOTIFY` | servidor → cliente | — | `amount`, `shared` (bool) | A cada miembro que recibe su parte |
| `CMSG_GROUP_SET_LOOT` (sistema 15) | cliente → servidor | `in_world` | `method`, `threshold`, `master_guid` | Es el líder; el maestro es miembro; umbral entre poco común y épico |
| `SMSG_LOOT_START_ROLL` | servidor → cliente | — | `roll_id`, `loot_id`, `loot_slot`, `entry`, `count`, `timeout_ms`, `can_need` | A los miembros elegibles |
| `CMSG_LOOT_ROLL` | cliente → servidor | `in_world` | `roll_id`, `choice` (`NEED`, `GREED`, `PASS`) | Es elegible, no ha elegido ya, tirada abierta, `NEED` solo si `can_need` |
| `SMSG_LOOT_ROLL` | servidor → cliente | — | `roll_id`, `player_guid`, `choice`, `number` (0 al elegir; el número, al final) | A los de la tirada |
| `SMSG_LOOT_ROLL_WON` | servidor → cliente | — | `roll_id`, `winner_guid`, `choice`, `number`, `by_mail` | A los de la tirada |
| `SMSG_LOOT_ALL_PASSED` | servidor → cliente | — | `roll_id` | A los de la tirada |
| `SMSG_LOOT_MASTER_LIST` | servidor → cliente | — | `loot_id`, `threshold`, candidatos (`guid`) | Al maestro, antes de cada `SMSG_LOOT_RESPONSE` con algo que repartir |
| `CMSG_LOOT_MASTER_GIVE` | cliente → servidor | `in_world` | `request_id`, `loot_id`, `loot_slot`, `target_guid` | Es el maestro; R26-R27 |
| `CMSG_GATHER` | cliente → servidor | `in_world` | `node_ref` (`chunk_x`, `chunk_y`, `node_index`) o `corpse_guid` para desollar | R29, R32; empieza el lanzamiento |
| `SMSG_GATHER_START` | servidor → cliente | — | `node_ref`, `cast_ms` | A quien recolecta y a los que lo ven (animación) |
| `SMSG_GATHER_FAILED` | servidor → cliente | — | `node_ref`, motivo (`SKILL_TOO_LOW`, `NO_TOOL`, `NO_ENERGY`, `NODE_BUSY`, `DEPLETED`, `INTERRUPTED`) | — |
| `SMSG_NODE_STATE` | servidor → cliente | — | `node_ref`, `depleted`, `respawn_at` | A quien tiene el trozo cargado |
| `SMSG_BATTLE_REWARDS` | servidor → cliente | — | `battle_id`, resumen (moneda, objetos, experiencia) | A los conectados tras la batalla; lo que cuenta es el correo |

## Reglas de autoridad y anti-trampas
- **El cliente nunca dice qué ha caído.** Solo pide abrir y recoger casillas de un botín que el servidor generó.
- **Dos recogidas a la vez de la misma entrada:** el hilo del mapa procesa las peticiones en orden; la primera pone la entrada en `TAKING` y la segunda la encuentra ocupada (`ALREADY_TAKEN`). Nunca hay dos transacciones para la misma entrada.
- **Recoger y caerse el servidor:** la entrada solo pasa a `TAKEN` tras confirmar la instancia en disco. Si el servidor cae antes, ni hay instancia ni hay botín (se pierde con la memoria); nunca hay dos.
- **Tirada manipulada:** los números los tira el servidor con un generador sembrado; el cliente solo elige necesidad, codicia o pasar. La semilla se guarda para auditarlo.
- **Necesidad para todo ("ninja"):** el servidor no deja pedir necesidad si no puedes equiparte el objeto.
- **Manipular el turno en por turnos:** el turno avanza por cadáver muerto, no por cadáver abierto. Le toca a quien lleva más tiempo sin turno. Se guarda en memoria: al reiniciar el servidor, la rueda empieza de nuevo.
- **Maestro despojador que se lo queda todo:** solo puede dar a miembros que estaban en el grupo cuando murió la criatura; todas sus asignaciones van al log (`loot.master_give`) para que el grupo pueda reclamar.
- **Saltar entre grupos para conseguir derecho:** el derecho se fija al morir la criatura (R27).
- **Abrir botín desde lejos o muerto:** distancia y estado validados al abrir y al recoger.
- **Recolectar con bots:** límite de recolecciones por minuto razonable por los lanzamientos; la energía limita el total diario; métrica de recolecciones por personaje para detectar patrones de 24 horas.
- **Repetir el trabajo de la batalla:** la clave única de `battle_reward` impide entregar dos veces; el trabajo puede reintentarse sin miedo.

## Observabilidad
- **Eventos anchos:** `loot.generated` (source, loot_id, target, seed, entries, money, owner_guid o group_id), `loot.taken` (loot_id, loot_slot, entry, count, item_guid, character_guid, mode), `loot.money_split` (loot_id, amount, members), `loot.roll` (roll_id, entry, elección de cada uno, números, winner), `loot.master_give` (loot_id, entry, target_guid), `loot.mailed_overflow` (character_guid, items, money; loot_id si es un premio), `gather.completed` (node_type, character_guid, energy, skill_before, skill_after), `node.depleted`, `battle.rewards_written` (battle_id, participants, money_total, items_total).
- **Métricas (fuentes de la economía):** `loot_money_created_total{source}` (criaturas, Brechas), `loot_items_created_total{source,quality}`, `gather_completed_total{node_type}`, `nodes_depleted` (por mapa), `rolls_total{result}`, `loot_take_conflict_total` (peticiones a entradas ya ocupadas), `battle_rewards_total{outcome,role}`.
- **Alertas:** tasa de épicos por hora muy por encima de la esperada según las tablas; un personaje con recolecciones constantes durante más de 12 horas seguidas; `battle.rewards_written` que no llega tras una batalla.
- Sin datos personales.

## Casos de prueba
1. Tabla con un grupo que suma 100: tras 10.000 tiradas con semillas distintas siempre cae una entrada, y las frecuencias están dentro de un margen del 2 % de las probabilidades.
2. Grupo que suma 120 o referencia circular: el servidor no arranca y dice cuál.
3. Misma semilla, misma tabla: mismo botín (test de reproducción).
4. Un jugador que no dañó a la criatura intenta abrir su cadáver: rechazado.
5. Abrir desde 3 casillas: rechazado; desde 2: aceptado.
6. Dos miembros, modo libre, piden la misma entrada en el mismo tick: uno la recibe, el otro `ALREADY_TAKEN`; solo hay una instancia.
7. Fallo inyectado en la transacción de recoger: la entrada vuelve a `AVAILABLE` y no existe instancia.
8. Inventario lleno al recoger: `INV_FULL`, la entrada sigue disponible.
9. Moneda de 101 cornados en un grupo de 4 (uno a 50 casillas): 3 elegibles, 33 a cada uno y 2 más a quien la recoge.
10. Necesidad/codicia: un sacerdote no puede pedir necesidad en un peto de placas; un guerrero sí.
11. Necesidad gana a codicia aunque el número de codicia sea más alto.
12. Nadie elige en 60 segundos: todos pasan y la entrada vuelve al dueño del turno.
13. El ganador tiene el inventario lleno: le llega por correo del sistema; hay una sola instancia.
14. Maestro despojador intenta dar un objeto a alguien que entró en el grupo después de la muerte: rechazado.
15. Por turnos: cuatro cadáveres seguidos van a los cuatro miembros en orden; un objeto raro con umbral poco común se sortea igualmente.
16. Recolectar sin pico una veta de hierro: `NO_TOOL`; con habilidad menor que la de la veta: `SKILL_TOO_LOW`.
17. Dos jugadores intentan la misma veta: el segundo recibe `NODE_BUSY` mientras dura el lanzamiento del primero.
18. Agotar una veta: queda agotada para todos, se guarda en `world_node_state` y reaparece en `respawn_at`; tras reiniciar el servidor sigue agotada.
19. Mismo trozo generado dos veces: mismos nodos en las mismas posiciones.
20. Reintentar el trabajo de una batalla ya escrita: no se crean cartas ni filas nuevas en `battle_reward`.
21. Repetir una batalla con su semilla: mismas recompensas, incluida la tirada extra de los pícaros.
22. Reino en v0.1: ninguna tabla entrega objetos de calidad rara o épica.

## Implementación v0.1 (decisiones tomadas al implementar)
- **Código:** `server/src/game/systems/s12_loot/` (`loot_tables.*`: carga, validación y tirada; `loot_service.*`: cadáveres, ventana, `grant`; `system.cpp`). Documento ODD: `odd/tasks/sistema-12-botin.md`.
- **Datos:** `server/data/s12_loot/*.json`, una tabla por `loot_id` con sus entradas (`item` o `reference`, `chance` en milésimas, `group`, `min`, `max`, `quest`, `min_game_version`). Un solo espacio de ids para todas las fuentes (`source` es informativo), así `ILoot::roll` sirve igual a criaturas, misiones y Brechas (tablas 1801-1804).
- **Botín de las zonas** (`zonas.json`, generado el equipo en `equipo.json`): cada criatura suelta lo de su especie (cuero, colmillos, telas, provisiones…), chatarra de su nivel (10120-10124) y equipo por referencia: común del tramo (10100 + tramo, 4 %), poco común (10200 + tramo, 1,8 %) y raro de la zona (10300 + orden de la zona). Una élite da poco común el 30 % de las veces y raro el 6 %; una rara con nombre, siempre poco común y raro el 65 %.
- **Generador:** SplitMix64 propio, no las distribuciones de la biblioteca estándar: la misma semilla da el mismo botín con cualquier compilador. La semilla va en `loot.generated`.
- **Moneda:** `money_min`/`money_max` de `creature_template` (08) si los da; si no, `money_per_level` de la tabla × nivel de la criatura.
- **Derecho:** exclusivo del que tiene el tap (y de los miembros de su grupo en el momento de la muerte, si existe 15) hasta que expira a los 5 minutos. `Loot.FreeForAllSeconds` (0 por defecto) permite liberarlo para la facción del dueño pasado un tiempo (pregunta abierta).
- **Fin del botín:** al vaciarse y cerrarse todas las ventanas, o al expirar, se publica `LootCleared` y, si se vació, se llama a `ICreatures::corpse_looted` (08 lo hace desaparecer al minuto). `SMSG_LOOT_AVAILABLE` marca el cadáver como saqueable para el dueño (1) y lo apaga (0). Se repite a quien entra en el mundo con derecho a un cadáver que aún tiene algo (vuelve de una desconexión).
- **`grant`:** guarda lo que cabe; el resto va por correo del sistema (`IMail` de 11, cartas de 12 adjuntos) y, si no hay correo, a un buzón pendiente propio (`character_loot_pending`) que se entrega al entrar al mundo y cada `Loot.PendingRetrySeconds`. `roll` no da objetos de misión (no conoce al jugador).
- **Fuera de este sistema:** recolección (13), recompensas de batalla en la transacción de 18 (las entrega 18 con `roll` + `grant`).

## Implementación v0.2: reparto en grupo
- **Código:** `loot_sharing.cpp`, con el resto en `loot_service.*`. En el cliente, `world/loot_rolls.gd`, `ui/hud/roll_panel.gd` y las ventanas de botín y de grupo.
- **Se fija al morir la criatura:** modo, umbral, maestro, miembros elegibles y turno. Un cambio del líder solo cuenta para las siguientes.
- **Ante la duda, WoW:** en libre no se sortea nada, y un grupo nuevo empieza en necesidad o codicia con umbral poco común. El umbral va de poco común a épico.
- **Misma semilla:** los números salen de la semilla del botín, que está en `loot.generated`; la tirada se puede repetir para revisarla.
- **Grupo deshecho antes de la muerte:** se reparte como en un grupo nuevo, así nadie puede echar a otro para quedarse con todo.
- **El cadáver espera:** el sistema 08 pregunta con `ILoot::holds_corpse` antes de retirarlo.
- **Ajuste:** `Loot.RollSeconds` (60).
- **Prueba con tres clientes reales:** `tools/jugar.ps1 -Botin`. Al final compara lo que ha caído con lo que hay en bolsas y correo.

## Preguntas abiertas
- **Duración del cadáver y del derecho:** propuesta de 5 minutos; ¿se libera el botín para cualquiera de la facción pasado un tiempo, como hace WoW con algunos objetos?
- **¿Ventana de 2 horas para comerciar un objeto ligado al recoger** con quienes estaban en el grupo? (ver también `11-…`).
- **Recompensas de las Brechas:** ¿cuánto más recibe el bando ganador?, ¿cuenta el equipo o la contribución individual?, ¿hay mínimo de participación (por ejemplo, haber estado conectado en las últimas 6 horas)? Lo decide la spec de batallas; aquí solo cómo se entrega.
- **Tirada extra del pícaro:** ¿una tirada por batalla ganada, o solo si el pícaro saboteó antes de la campana?
- **Energía de recolección:** cuánto cuesta cada nodo y cuánta energía hay al día depende de la spec de progresión; esta spec solo exige que exista y se descuente en la misma transacción.
- **¿Monstruos humanoides sueltan tela siempre?** idea.md dice que la tela viene de ellos; habrá que cuidar la proporción para que Sastrería no dependa solo de matar.

## Fuentes
- [AzerothCore wiki: loot_template](https://www.azerothcore.org/wiki/loot_template)
- [Warcraft Wiki: Group Loot](https://warcraft.wiki.gg/wiki/Group_Loot)
- [Warcraft Wiki: Round Robin](https://warcraft.wiki.gg/wiki/Round_Robin)
- [Warcraft Wiki: Need before Greed](https://warcraft.wiki.gg/wiki/Need_before_Greed)
- [Warcraft Wiki: Loot roll](https://warcraft.wiki.gg/wiki/Loot_roll)
- [Blizzard Watch: cómo evitar dramas con las reglas de botín del clásico](https://blizzardwatch.com/2019/08/12/minimize-drama-wow-classic-loot-rules-return)
- [wow_messages: CMSG_LOOT y mensajes de botín](https://gtker.com/wow_messages/docs/cmsg_loot.html)
- Estudio propio previo: [`docs/arquitectura/emuladores-wow.md`](../arquitectura/emuladores-wow.md)
