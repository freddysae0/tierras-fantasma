# Objetos

> **Estado:** implementado (v0.1). · **Versión del juego:** v0.1 (plantillas, instancias, vinculación, durabilidad, todas las calidades y armaduras hasta el nivel 60) · v0.3 (encantamientos y gemas) · **Depende de:** personajes (clase, raza, nivel), inventario y equipo (`10-inventario-y-equipo.md`), moneda y vendedores (`11-moneda-vendedores-y-comercio.md`), botín (`12-botin.md`), profesiones (`13-profesiones-y-fabricacion.md`), combate y batallas por Brechas.

## Qué es
Todo lo que un personaje puede llevar encima: espadas, ballestas, cotas de malla, pociones, mineral de hierro, recetas. Cada objeto sale de una **plantilla** (qué es: "Espada de armas de hierro", calidad, nivel, estadísticas) y existe en el mundo como una **instancia única** (esta espada concreta, con su dueño, su durabilidad y quién la forjó). El jugador ve el icono, el nombre con el color de su calidad y una descripción emergente con requisitos, estadísticas, durabilidad y vinculación.

## Cómo lo hace WoW (y sus emuladores)
- **Plantilla e instancia separadas.** En TrinityCore, AzerothCore y CMaNGOS el contenido fijo vive en `world.item_template` (una fila por tipo de objeto) y cada objeto real en `characters.item_instance` (una fila por objeto, con su `guid`).
- **`item_template`** guarda, entre otros: `entry` (id), `class` y `subclass` (categoría: consumible, contenedor, arma, armadura, material, receta, misión…), `Quality` (0 pobre/gris, 1 común/blanco, 2 poco común/verde, 3 raro/azul, 4 épico/morado, 5 legendario/naranja…), `Flags`, `BuyPrice` y `SellPrice` en cobre (0 = no se puede vender), `InventoryType` (la ranura: cabeza, cuello, una mano, dos manos, escudo, a distancia, bolsa…), `AllowableClass` y `AllowableRace` (máscaras de bits), `ItemLevel`, `RequiredLevel`, `RequiredSkill` y `RequiredSkillRank`, `maxcount` (cuántos puede tener un personaje; 0 = sin límite), `stackable` (tamaño máximo de pila), `ContainerSlots`, pares `stat_type1..10`/`stat_value1..10`, `dmg_min`/`dmg_max`/`dmg_type`, `armor`, `delay` (velocidad del arma en ms), `bonding` y `MaxDurability`.
- **Vinculación (`bonding`):** 0 sin vincular, 1 se liga al recogerlo, 2 se liga al equiparlo, 3 se liga al usarlo, 4 objeto de misión. Un objeto ligado no se puede comerciar, enviar por correo ni subastar; sí venderlo a un PNJ o destruirlo.
- **`item_instance`** guarda `guid`, `itemEntry` (la plantilla), `owner_guid`, `creatorGuid` (quién lo fabricó: "Hecho por…"), `count` (tamaño de la pila), `duration`, `charges`, `flags` (ligado, envuelto para regalo…), `enchantments`, `randomPropertyId`, `durability` y `text`.
- **Durabilidad:** al morir se pierde el 10 % de la durabilidad máxima del equipo puesto (no en muertes JcJ). A 0 el objeto está **roto**: no da estadísticas ni armadura, y un arma rota es como luchar desarmado; nunca desaparece y siempre se puede reparar en un vendedor de armas, armaduras o suministros de herrería. Cuello, anillos, abalorios, espalda y tabardo no tienen durabilidad.
- **Competencias por clase:** cada clase solo puede equipar ciertos tipos de armadura (tela, cuero, malla, placas) y de arma. En el WoW clásico guerreros y paladines pasan de malla a placas en el nivel 40 y cazadores y chamanes de cuero a malla en el mismo nivel.
- **Guid único:** el servidor reparte los `guid` de objeto con un contador que arranca en el máximo guardado en la base de datos. Un objeto nunca cambia de `guid` al moverse, comerciarse o enviarse por correo: lo que cambia es dónde está (`character_inventory`, `mail_items`, `auctionhouse`).

## Decisiones para Tierras Fantasma

### Qué copiamos
- La separación **plantilla (`world`) / instancia (`characters`)** y la lista de campos de la plantilla, simplificada.
- Las calidades por color, la vinculación, la durabilidad con roturas sin pérdida, y las competencias de armadura y arma por clase.
- El **guid de instancia de 64 bits que nunca se reutiliza** y que no cambia al moverse el objeto.

### Qué adaptamos
- **Todo es medieval de 1347.** Nada de pistolas, varitas modernas ni munición mágica. Las armas a distancia son arcos, arcos largos, ballestas, hondas y armas arrojadizas. La "armadura de placas" de 1347 es la de transición: cota de placas, bacinete, grebas y guanteletes; los nombres de los objetos lo reflejan.
- **Estadísticas pocas y legibles**, alineadas con los números de idea.md (ataque, defensa, energía): son las que suman en las batallas por las Brechas.
- **Sin munición:** WoW la quitó en 2010 y aquí solo añadiría micro-gestión. Los arcos y ballestas disparan sin gastar flechas.
- **Sin propiedades aleatorias** ("…del oso") en v0.1-v0.3: cada plantilla da siempre las mismas estadísticas. Lo variable llega con encantamientos (magos) y gemas (Joyería), que se guardan en la instancia.
- **El guid se reserva por bloques** en la base de datos antes de usarse: tras una caída nunca se repite un guid ya entregado (ver Datos).
- **Calidad "chatarra" (0, gris)** como en WoW: objetos que solo sirven para vender. Es una fuente de moneda controlada y la medimos.
- **Bendición de paladín** (idea.md: "puede bendecir equipo, más durabilidad") y **encantamiento de mago** se guardan en la instancia, no en la plantilla.

### Qué dejamos fuera
- Legendario, artefacto y reliquia familiar (calidades 5-7 de WoW). Ver preguntas abiertas.
- Objetos ligados a la cuenta, transfiguración y conjuntos con bonus (más adelante).
- Objetos con texto escrito por el jugador (cartas): el correo ya cubre ese uso.

### Tipos y subtipos (clase y subclase)

| Clase (`item_class`) | Subclases (`item_subclass`) | Ejemplos de 1347 |
|---|---|---|
| 0 Consumible | 0 poción, 1 elixir, 2 aceite (de arma o de Brecha), 3 comida, 4 bebida, 5 venda o ungüento, 6 pergamino, 7 artefacto de asedio (v0.3) | Poción de sangría, aceite de sello, pan de centeno, venda de lino |
| 1 Contenedor | 0 bolsa, 1 bolsa de herbolario, 2 bolsa de minero, 3 bolsa de peletero | Faltriquera de lana, alforja de cuero |
| 2 Arma | 0 espada (1M), 1 mandoble (2M), 2 hacha (1M), 3 hacha de batalla (2M), 4 maza (1M, incluye mangual), 5 martillo de guerra (2M), 6 daga, 7 arma de asta (2M: lanza, alabarda, guja), 8 bastón (2M), 9 arco, 10 arco largo, 11 ballesta, 12 honda, 13 arma arrojadiza | Espada de armas, falcata, daga de rondel, hacha danesa, alabarda, arco largo de tejo, ballesta de estribo, jabalina |
| 3 Armadura | 0 varios (cuello, anillos, abalorios, objetos de mano izquierda), 1 tela, 2 cuero, 3 malla, 4 placas, 5 escudo | Capucha de lana, gambesón, jubón de cuero cocido, brigantina, almófar, loriga, cota de placas, bacinete, grebas, rodela, escudo de lágrima, pavés, libro de horas, relicario |
| 4 Material | 0 metal y piedra, 1 hierba, 2 cuero y piel, 3 tela, 4 gema en bruto, 5 esencia del Otro Mundo, 6 carne y pescado, 7 tinta y pergamino, 8 pieza de ingenio | Mineral de hierro, lingote de estaño, ruda, piel de lobo, rollo de lino, ámbar en bruto |
| 5 Receta | una por profesión (0 Herrería … 11 Primeros auxilios) | "Plano: yelmo de hierro" |
| 6 Herramienta | 0 pico de minero, 1 cuchillo de desollar, 2 hoz de herbolario, 3 martillo de herrero, 4 caña de pescar, 5 utensilios de escriba, 6 herramientas de ingenio | Pico de minero, cuchillo de curtidor |
| 7 Misión | 0 | Carta sellada del Concilio |
| 8 Varios | 0 chatarra, 1 llave, 2 recuerdo | Hebilla rota, llave de hierro |

### Calidades

| Valor | Nombre | Color | Versión | Para qué |
|---|---|---|---|---|
| 0 | Chatarra | Gris | v0.1 | Solo se vende a PNJ |
| 1 | Común | Blanco | v0.1 | Equipo básico, materiales, consumibles |
| 2 | Poco común | Verde | v0.1 | Equipo fabricado y botín normal |
| 3 | Raro | Azul | v0.1 | Botín de criaturas difíciles, recetas avanzadas, Brechas |
| 4 | Épico | Morado | v0.1 | Botín de Brechas y fabricación de maestro de gremio |

### Nivel de objeto, requisitos y estadísticas
- **Nivel de objeto** (`item_level`): mide lo bueno que es. Decide el presupuesto de estadísticas (la herramienta de contenido lo usa para proponer valores) y el coste de reparación.
- **Requisitos:** `required_level`, `allowed_classes` (máscara; 0 = todas las que tengan la competencia), `allowed_races` (máscara; casi siempre 0), `required_profession` y `required_skill` (herramientas y recetas).
- **Estadísticas** (hasta 4 por objeto): `ATTACK` (ataque), `DEFENSE` (defensa), `ENERGY` (energía máxima), `HEALTH` (vida), `CRIT` (probabilidad de golpe crítico, en décimas de punto), `ENERGY_REGEN` (recuperación de energía). Aparte: `armor` (armadura), daño mínimo y máximo y velocidad del arma, y `block` para escudos.

### Qué puede llevar cada clase

| Clase | Armadura | Armas | Mano izquierda |
|---|---|---|---|
| Guerrero | Tela, cuero, malla; **placas** desde el nivel de mejora | Espada, mandoble, hacha, hacha de batalla, maza, martillo, daga, asta, bastón, arco, arco largo, ballesta, arrojadiza | Escudo, segunda arma |
| Paladín | Tela, cuero, malla; **placas** desde el nivel de mejora | Espada, mandoble, hacha, hacha de batalla, maza, martillo, asta, arrojadiza | Escudo, objeto de mano izquierda |
| Cazador | Tela, cuero; **malla** desde el nivel de mejora | Espada, hacha, hacha de batalla, daga, asta, bastón, arco, arco largo, ballesta, arrojadiza | Segunda arma |
| Pícaro | Tela, cuero | Espada, maza, daga, arco, ballesta, honda, arrojadiza | Segunda arma |
| Sacerdote | Tela | Maza, daga, bastón, honda | Objeto de mano izquierda |
| Chamán | Tela, cuero; **malla** desde el nivel de mejora | Hacha, hacha de batalla, maza, martillo, daga, bastón, arrojadiza | Escudo, objeto de mano izquierda |
| Mago | Tela | Espada, daga, bastón, honda | Objeto de mano izquierda |
| Brujo | Tela | Espada, daga, bastón, honda | Objeto de mano izquierda |
| Druida | Tela, cuero | Maza, martillo, daga, asta, bastón, honda | Objeto de mano izquierda |
| Monje | Tela, cuero | Espada, hacha, maza, asta, bastón, arrojadiza | Segunda arma |

La tabla vive en datos (`class_item_proficiency`), no en código. "Nivel de mejora" es un dato: **40**, como WoW clásico (nivel máximo 60, decidido el 2026-12-08).

### Vinculación
- `NONE` (0), `ON_PICKUP` (1, al recoger), `ON_EQUIP` (2, al equipar), `ON_USE` (3, al usar), `QUEST` (4).
- Ligado = no se comercia, no se envía por correo, no va al mercado. Sí se vende a un PNJ, se destruye y se guarda en el banco.
- Antes de ligar un objeto al equiparlo o usarlo, el cliente pide confirmación ("Al equiparlo quedará ligado a ti"); el servidor exige esa confirmación en el mensaje.

### Durabilidad y reparación
- Tienen durabilidad: cabeza, hombros, pecho, muñecas, manos, cintura, piernas, pies, armas y escudos. No tienen: cuello, espalda, anillos, abalorios y objetos de mano izquierda.
- **Pérdidas:** 10 % de la durabilidad máxima de todo lo equipado al morir a manos de una criatura o del entorno; nada al morir a manos de otro jugador. Propuesta: 5 % por participar en una batalla por una Brecha (sumidero de moneda; ver preguntas abiertas). Sin pérdidas aleatorias por golpe: más fácil de explicar y de probar.
- **Roto (0):** no da estadísticas, armadura ni bloqueo; un arma rota pega como sin arma. No se destruye nunca.
- **Reparación** en vendedores con la marca de reparar (armeros, herreros): `coste = puntos_perdidos × coste_por_punto(item_level, calidad) × factor_ranura`, todo en datos. Es uno de los grandes sumideros de moneda.
- **Bendición de paladín:** +10 % de durabilidad máxima en esa instancia, una sola vez por objeto (los detalles de la habilidad, en la spec de clases).

## Requisitos
R1. Cada tipo de objeto existe una sola vez como plantilla en `world.item_template`, identificada por `entry`; cambiar una plantilla no exige recompilar el servidor.
R2. Cada objeto real es una fila de `characters.item_instance` con un `guid` de 64 bits único en todo el reino.
R3. Un `guid` de objeto no se reutiliza nunca, ni después de destruir el objeto ni después de una caída del servidor.
R4. El servidor reserva los guid por bloques en `guid_allocator` dentro de una transacción confirmada **antes** de entregar cualquier guid del bloque.
R5. El `guid` de una instancia no cambia al moverla, comerciarla, enviarla por correo, subastarla o equiparla.
R6. Una instancia está en un único lugar a la vez (`location`: inventario, correo, mercado o borrada), y la base de datos lo garantiza con restricciones (ver Datos).
R7. Toda creación y destrucción de instancias deja una fila en `item_ledger` con su motivo (fuente o sumidero), en la misma transacción que el cambio.
R8. Las calidades válidas son 0 (chatarra) a 4 (épico); el servidor rechaza al cargar cualquier plantilla con otra calidad y registra el error.
R9. Al arrancar, el servidor valida todas las plantillas (clase y subclase coherentes, ranura compatible con el tipo, `stack_size` ≥ 1, objetos equipables con `stack_size` = 1, precios ≥ 0, referencias a visualización existentes) y no arranca si alguna falla.
R10. Una instancia nunca tiene `count` mayor que el `stack_size` de su plantilla ni menor que 1.
R11. Un personaje no puede tener más copias de una plantilla que su `max_count` (si es mayor que 0), sumando inventario, banco y correo sin recoger.
R12. Un objeto con `unique_equipped` no se puede equipar dos veces a la vez (por ejemplo, dos anillos iguales).
R13. Un personaje solo puede equipar un objeto si cumple a la vez: nivel ≥ `required_level`, clase en `allowed_classes` (o 0), raza en `allowed_races` (o 0), competencia de su clase para ese tipo y subclase a su nivel, y profesión y habilidad si las exige.
R14. Las competencias de armadura y arma por clase viven en `world.class_item_proficiency` e incluyen el nivel desde el que se obtienen.
R15. Un objeto `ON_PICKUP` queda ligado en la misma transacción en que entra en el inventario del personaje.
R16. Un objeto `ON_EQUIP` queda ligado en la misma transacción en que se equipa, y solo si el cliente envió la confirmación de vinculación; sin ella, el servidor rechaza y responde pidiendo confirmación.
R17. Un objeto ligado no puede salir del personaje por comercio, correo ni mercado; sí puede venderse a un PNJ, destruirse o guardarse en el banco.
R18. Las estadísticas, armadura y daño de un objeto se calculan siempre en el servidor a partir de la plantilla y la instancia (encantamiento, gemas, bendición); el cliente solo las muestra.
R19. Un objeto con durabilidad 0 no aporta estadísticas, armadura, bloqueo ni daño, y el servidor recalcula las estadísticas del personaje en el mismo tick en que se rompe.
R20. Al morir por una criatura o el entorno, cada objeto equipado con durabilidad pierde el 10 % de su durabilidad máxima (redondeado hacia arriba, mínimo 0); al morir por un jugador no pierde nada.
R21. La durabilidad de una instancia está siempre entre 0 y su durabilidad máxima (la de la plantilla más la bendición).
R22. Reparar devuelve la durabilidad al máximo, cobra exactamente el coste calculado por el servidor y falla sin cambios si el personaje no tiene moneda suficiente.
R23. Ninguna acción del cliente puede fijar la durabilidad, el número de usos, la calidad, las estadísticas, el creador ni la vinculación de una instancia.
R24. Los objetos fabricados guardan `creator_guid`, y la descripción emergente muestra "Hecho por <nombre>".
R25. Un objeto con `sell_price` 0 no se puede vender a un PNJ.
R26. Los objetos de misión (`QUEST`) no se pueden vender, comerciar, enviar ni guardar en el banco, y se borran al abandonar o completar su misión.
R27. Los textos que ve el jugador (nombres y descripciones) viven en una tabla de textos (`item_template_locale`), nunca en el código.
R28. Toda plantilla equipable tiene una visualización (`display_id`) válida para su ranura si la ranura es visible (ver `10-inventario-y-equipo.md`).
R29. Los consumibles con `charges` pierden un uso al usarlos y la instancia se destruye al llegar a 0, en la misma transacción.
R30. Las calidades raro y épico entran en la v0.1 (decisión L3 de `odd/tasks/juego-completo.md`). Una plantilla con `min_game_version` posterior a la del reino no se carga, sea de la calidad que sea.
R31. Un personaje nunca recibe un objeto con requisitos de versión (`min_game_version`) superiores a la versión del reino.

## Datos

### `world` (contenido, solo lectura para el servidor)

**`item_template`**
| Campo | Tipo | Notas |
|---|---|---|
| `entry` | INT PK | Id de la plantilla |
| `item_class`, `item_subclass` | SMALLINT | Ver tabla de tipos |
| `name_key`, `description_key` | TEXT | Claves de `item_template_locale` |
| `quality` | SMALLINT | 0-4 |
| `item_level` | SMALLINT | 1-… |
| `inventory_type` | SMALLINT | Ranura: ver `10-inventario-y-equipo.md` (0 = no equipable) |
| `required_level` | SMALLINT | |
| `allowed_classes`, `allowed_races` | INT | Máscaras de bits; 0 = sin restricción extra |
| `required_profession`, `required_skill` | SMALLINT | 0 = ninguno |
| `bonding` | SMALLINT | 0-4 |
| `stack_size` | SMALLINT | 1 para equipables |
| `max_count` | SMALLINT | 0 = sin límite |
| `unique_equipped` | BOOL | |
| `container_slots` | SMALLINT | Solo bolsas |
| `buy_price`, `sell_price` | BIGINT | En cornados (moneda mínima, ver `11-…`) |
| `armor`, `block` | INT | |
| `damage_min`, `damage_max`, `weapon_speed_ms` | INT | Solo armas |
| `stat_type1..4`, `stat_value1..4` | SMALLINT/INT | |
| `max_durability` | INT | 0 = sin durabilidad |
| `charges` | SMALLINT | 0 = no consumible por usos |
| `use_effect_id` | INT | Efecto al usar (consumibles, recetas) |
| `battle_effect_id` | INT | Efecto en una batalla por Brecha (ver `13-…`) |
| `display_id` | INT | FK a `item_display` (ver `10-…`) |
| `icon_key` | TEXT | Icono del inventario |
| `min_game_version` | TEXT | "0.1", "0.2"… |
| `flags` | INT | `NO_DESTROY`, `NO_SELL`, `CONJURED`… |

**`item_template_locale`**: `entry`, `locale` (es-ES), `name`, `description`.

**`class_item_proficiency`**: `class_id`, `item_class`, `item_subclass`, `min_level`. PK (`class_id`, `item_class`, `item_subclass`).

**`repair_cost`**: `quality`, `item_level_from`, `item_level_to`, `cost_per_point`; y **`repair_slot_factor`**: `inventory_type`, `factor` (en milésimas).

### `characters` (estado)

**`item_instance`**
| Campo | Tipo | Notas |
|---|---|---|
| `guid` | BIGINT PK | Nunca se reutiliza |
| `entry` | INT | Plantilla |
| `owner_guid` | BIGINT | Personaje dueño; en el mercado, el vendedor |
| `location` | SMALLINT | 1 inventario, 2 correo, 3 mercado, 9 borrado lógico (para auditoría, se purga) |
| `count` | SMALLINT | CHECK 1 ≤ count |
| `durability` | INT | CHECK ≥ 0 |
| `bound` | BOOL | |
| `charges` | SMALLINT | |
| `creator_guid` | BIGINT NULL | |
| `blessing_bonus_pct` | SMALLINT | 0 o 10 |
| `enchant_id` | INT | v0.3 |
| `gem1`, `gem2`, `gem3` | INT | v0.3 |
| `created_source` | SMALLINT | Motivo de creación (mismo catálogo que el registro) |
| `created_at` | TIMESTAMP | |
| `version` | INT | Se incrementa en cada cambio; control optimista en las transacciones |

**Invariante de lugar:** si `location` = 1, existe exactamente una fila en `character_inventory` con ese `item_guid`; si = 2, una en `mail_items`; si = 3, una en `auction`. Las tres tablas tienen `item_guid` como clave única, así que un objeto no puede aparecer dos veces en la misma tabla, y un trabajo de auditoría comprueba cada hora que no aparece en dos tablas distintas (en PostgreSQL, además, con disparadores).

**`guid_allocator`**: `kind` (item, mail, auction, trade…) PK, `next_free` BIGINT. Al arrancar y cada vez que se agota el bloque: `UPDATE guid_allocator SET next_free = next_free + 1000 WHERE kind = 'item'` en una transacción; solo tras confirmarla se usan esos 1000 guid. Los no usados se pierden en una caída, y es lo correcto.

**`item_ledger`** (solo se añaden filas)
| Campo | Notas |
|---|---|
| `id` | Autoincremental |
| `at` | Momento |
| `item_guid`, `entry`, `count` | |
| `character_guid` | Dueño antes/después |
| `event` | `CREATE`, `DESTROY`, `TRANSFER`, `SPLIT`, `MERGE` |
| `reason` | `LOOT_CREATURE`, `LOOT_GATHER`, `LOOT_BATTLE`, `VENDOR_BUY`, `VENDOR_SELL`, `CRAFT_RESULT`, `CRAFT_REAGENT`, `CRAFT_FAIL_LOSS`, `TRADE`, `MAIL`, `MAIL_EXPIRED`, `AUCTION`, `BATTLE_SUPPLY`, `DESTROY_BY_PLAYER`, `QUEST`, `USE`, `GM` |
| `correlation_id` | Id del comercio, del correo, de la receta, de la batalla… |

## Mensajes cliente-servidor
| Opcode | Dirección | Estado de sesión | Contenido | Validación del servidor |
|---|---|---|---|---|
| `CMSG_ITEM_QUERY` | cliente → servidor | `in_world` | `entry` | Que la plantilla exista y su versión esté publicada; límite de 20 por segundo |
| `SMSG_ITEM_QUERY_RESPONSE` | servidor → cliente | — | Plantilla visible (nombre, calidad, requisitos, estadísticas, precio de venta, ranura, icono, display) | — |
| `SMSG_ITEM_INSTANCE_DATA` | servidor → cliente | — | `guid`, `entry`, `count`, `durability`, `max_durability`, `bound`, `charges`, `creator_name`, encantamiento, gemas | Se envía al aparecer o cambiar una instancia del jugador |
| `CMSG_USE_ITEM` (0x0904) | cliente → servidor | `in_world` | `request_id`, `container`, `slot`, `item_guid`, `target_guid`, `confirm_bind` | El objeto está en ese lugar y es del jugador, tiene efecto de uso, cumple requisitos, no está bloqueado (comercio, correo), el jugador está vivo y fuera de un lanzamiento; si liga al usarse, exige `confirm_bind` |
| `SMSG_USE_ITEM_RESULT` (0x0905) | servidor → cliente | — | `request_id`, `result` (`UseItemResult`), `reason` (`SpellFailReason`, solo con `USE_ITEM_CAST_FAILED`) | — |
| `SMSG_BIND_CONFIRM_REQUIRED` | servidor → cliente | — | `request_id`, `item_guid` | — |
| `SMSG_DURABILITY_UPDATE` | servidor → cliente | — | Lista de (`item_guid`, `durability`) | — |
| `SMSG_ITEM_PUSH_RESULT` | servidor → cliente | — | `item_guid`, `entry`, `count`, `reason` (botín, compra, fabricación…), `container`, `slot` | Solo tras confirmar la transacción |

El equipar, mover y destruir están en `10-inventario-y-equipo.md`; reparar, comprar y vender en `11-moneda-vendedores-y-comercio.md`.

## Reglas de autoridad y anti-trampas
- **El cliente nunca envía datos de un objeto,** solo referencias (`container`, `slot`, `item_guid`). Todo lo demás lo lee el servidor de su memoria.
- **Referencias dobles:** cada petición lleva el lugar y el `item_guid` esperado. Si no coinciden (otro mensaje lo movió antes), se rechaza: evita que un mensaje viejo actúe sobre otro objeto.
- **Duplicación por guid repetido:** imposible por R3-R4 (bloques reservados y confirmados antes de usarse) y por la clave primaria de `item_instance`.
- **Duplicación por estar en dos sitios:** imposible por la invariante de lugar y las claves únicas de `item_guid` en cada tabla de ubicación; la auditoría horaria avisa si un objeto aparece en dos tablas.
- **Duplicación por reintento:** cada petición que cambia objetos lleva `request_id` creciente por sesión. El servidor guarda los últimos 64 por sesión y responde el mismo resultado sin volver a aplicar si llega repetido.
- **Duplicación por caída del servidor:** todo lo que crea, destruye o cambia de dueño un objeto se confirma en una transacción antes de avisar al cliente; ver `10-…` y `11-…` para el orden de escritura.
- **Pilas:** dividir y juntar conservan la suma exacta (`item_ledger` con `SPLIT`/`MERGE`), comprobada en tests.
- **Requisitos:** se comprueban al equipar y otra vez al recalcular estadísticas (si un personaje pierde una competencia, el objeto deja de aportar).
- **Plantillas manipuladas:** el cliente nunca sube plantillas; las suyas son una caché que el servidor puede invalidar por versión.

## Observabilidad
- **Eventos anchos:** `item.created` (guid, entry, quality, count, reason, character_guid, correlation_id), `item.destroyed` (mismos campos), `item.bound` (guid, entry, bind_type), `item.broken` (guid, entry, slot), `item.repaired` (guid, cost), `item.request_rejected` (opcode, motivo, character_guid).
- **Métricas:** `items_created_total{reason,quality}`, `items_destroyed_total{reason,quality}`, `items_alive{quality}` (se calcula cada hora), `guid_block_reserved_total`, `item_request_rejected_total{opcode,reason}`, `repair_spent_total`, `durability_broken_total`.
- **Alertas:** cualquier fallo de la auditoría de lugar (página al autor), más de N rechazos por "objeto no está ahí" de un mismo personaje en un minuto (posible cliente modificado), crecimiento anormal de `items_created_total{reason="GM"}`.
- Sin datos personales: solo guids de personaje y de objeto.

## Casos de prueba
1. Crear una instancia consume un guid del bloque reservado; reiniciar el servidor sin usar el bloque y crear otra da un guid mayor que todos los anteriores.
2. Simular una caída tras reservar un bloque: el siguiente arranque reserva un bloque nuevo y nunca repite guid.
3. Cargar una plantilla con calidad 7, con `stack_size` 0 o equipable con `stack_size` 20: el servidor no arranca y dice qué plantilla falla.
4. Equipar una espada siendo sacerdote: rechazado por competencia.
5. Guerrero de nivel 39 intenta equipar placas con nivel de mejora 40: rechazado; al subir a 40, aceptado.
6. Equipar un objeto `ON_EQUIP` sin `confirm_bind`: llega `SMSG_BIND_CONFIRM_REQUIRED`; con la confirmación, queda ligado y la fila de `item_instance` tiene `bound` = 1.
7. Recoger un objeto `ON_PICKUP`: queda ligado en la misma transacción.
8. Intentar comerciar, enviar o subastar un objeto ligado: rechazado; venderlo al PNJ: aceptado.
9. Morir por una criatura con equipo de durabilidad 100/100: queda a 90/100; morir por otro jugador: sigue igual.
10. Objeto a 5/100 y muerte: queda a 0 (no negativo) y deja de aportar estadísticas ese mismo tick.
11. Reparar con moneda justa: durabilidad al máximo y moneda a 0; con un cornado menos: falla y nada cambia.
12. Enviar dos veces el mismo `CMSG_USE_ITEM` con el mismo `request_id`: solo se gasta un uso.
13. Consumible de 1 uso: al usarlo, la instancia desaparece y hay una fila `DESTROY/USE` en el registro.
14. Superar `max_count` sumando una copia en el correo sin recoger: rechazado.
15. Dos anillos `unique_equipped` iguales: el segundo se rechaza.
16. La auditoría detecta una instancia insertada a mano en `character_inventory` y en `mail_items` a la vez.
17. Petición con `item_guid` que no coincide con el del lugar indicado: rechazada sin cambios.
18. Reino en v0.1: una plantilla con `min_game_version` 0.2 no aparece en ningún botín, vendedor ni receta; una rara sin esa marca, sí.

## Implementación (v0.1)
Decisiones tomadas al implementar (detalle en [`odd/tasks/sistema-09-objetos.md`](../../odd/tasks/sistema-09-objetos.md)):
- **Equipo del 4 al 60 generado** con `python tools/content/items.py` (reproducible; `--check` avisa si está desactualizado): 15 tramos, uno cada 4 niveles, con tela, cuero, malla, placas, armas, escudos, capas y joyas. Ids 2000-4699 (tramo × 180), piezas raras con nombre 5000-5519 (20 por zona). Provisiones, bolsas y materiales: 4700-4914.
  - Nivel de objeto = nivel requerido + 2 (común), + 4 (poco común) o + 5 (raro).
  - Puntos = nivel de objeto × parte de la ranura × calidad (poco común 1, raro 1,25, épico 1,5; el común no da estadísticas). Se reparten según el perfil: físico (ataque 46 %, salud 38 %, crítico 16 %), de hechizos (energía 32 %, ataque 30 %, salud 32 %, regeneración 6 %) o de escudo (defensa 30 %, salud 50 %, ataque 20 %).
  - Lo que cuesta cada punto de estadística: ataque 2, defensa 1,5, regeneración 2, el resto 1.
  - Precio = `14 × nivel de objeto^1,53 × calidad × ranura`; se vende por la cuarta parte.
- **Contenido como JSON** en `server/data/s09_items/` (en vez de tablas `world`): `items.json` (item_template), `item_texts.es-ES.json` (item_template_locale), `proficiency.json` (class_item_proficiency, compacta por clase, con `armor_upgrade_level` = 40) y `durability.json` (repair_cost, repair_slot_factor y los porcentajes de pérdida: 10 % al morir, 25 % con la plañidera). Catálogo de 121 plantillas para los niveles 1-20.
- **Armadura "varios"** (subclase 0: cuello, anillos, abalorios) la lleva cualquier clase; el objeto sostenido en la mano izquierda (`inventory_type` 17) solo las clases con `held_off_hand`.
- **Guid:** bloques de 1000 en `guid_allocator` reservados antes de usarse y, además, semilla desde `MAX(item_instance.guid) + 1`. El siguiente bloque se pide por adelantado a mitad del actual, sin bloquear el tic.
- **La plañidera** quita el 25 % de la durabilidad máxima de todo lo que lleva el personaje (equipado y en bolsas), como en WoW clásico.
- **Uso de cargas en pilas:** al gastar la última carga de una pila de más de uno se quita un objeto de la pila; la instancia solo se destruye cuando es el último.
- **Usar un objeto** (`use_item.cpp`):
  1. El servidor comprueba, en este orden: que el objeto está en ese hueco de la mochila o de una bolsa y es del jugador, que tiene efecto, los requisitos, que no está puesto en un comercio y, si se liga al usarlo, la confirmación.
  2. Lanza el hechizo `use_effect_id` (06, "Hechizos de objetos"), que mira si está vivo, el alcance, la espera y el combate. Si dice que no, el objeto no se gasta.
  3. Gasta un uso y quita la unidad de la bolsa, todo en el mismo tic. Así no se puede gastar dos veces.
  4. El personaje se guarda en ese momento (24). El registro de objetos se escribe un instante antes que las bolsas: si el servidor cae justo entre las dos cosas, al cargar manda el registro y el hueco queda vacío (10). Con lo que se junta, se divide o se entrega es al revés: mandan las bolsas guardadas, y todo lo que hay en ellas vuelve entero y se puede usar.
  - Un `request_id` repetido recibe la respuesta de antes y no gasta nada (los últimos 64 por sesión).
  - Máximo 5 por segundo (`Items.UseRateLimit`); los que pasan se rechazan con `SPELL_FAILED_RATE_LIMITED`.
  - La insignia de peregrino (`use_effect_id` 1) empieza el viaje a la posada (17) y no se gasta. Contesta además con `SMSG_HEARTHSTONE_RESULT`.
  - En el cliente, clic derecho en la bolsa. Va sin objetivo: las vendas, a uno mismo.
  - La confirmación de ligar va en `USE_ITEM_CONFIRM_BIND`, sin `SMSG_BIND_CONFIRM_REQUIRED`. Ningún objeto se liga al usarse todavía.
- **Pendiente:** `SMSG_BIND_CONFIRM_REQUIRED` al equipar y `SMSG_ITEM_PUSH_RESULT`, objetos en la barra de acciones, validar `display_id` contra `item_display` del 10, auditoría horaria de lugar y `items_alive{quality}`.

## Preguntas abiertas
- **¿Calidades legendarias?** WoW tiene naranja; aquí podría reservarse para objetos únicos del lore (reliquias de las órdenes militares). Propuesta: no antes de "más adelante".
- **Pérdida de durabilidad por batalla de Brecha (5 %)**: buen sumidero, pero castiga participar. ¿Sí, no, o solo al bando perdedor?
- **Bendición del paladín**: ¿permanente (+10 % de durabilidad máxima) o temporal (menos desgaste durante un día)?
- **Carcajes** (Marroquinería, idea.md): sin munición no tienen función. ¿Contenedor, objeto de mano izquierda para cazadores o solo aspecto?
- **¿Varitas para los lanzadores?** Esta spec les da honda en la ranura a distancia; una "vara" mágica encajaría en el lore, pero se aleja de lo medieval.
- **Ranura a distancia del paladín**: esta spec le da armas arrojadizas; WoW le daba una reliquia. ¿Relicario como objeto a distancia?

## Fuentes
- [AzerothCore wiki: item_template](https://www.azerothcore.org/wiki/item_template)
- [AzerothCore wiki: item_instance](https://www.azerothcore.org/wiki/item_instance)
- [AzerothCore wiki: character_inventory](https://www.azerothcore.org/wiki/character_inventory)
- [Warcraft Wiki: Durability](https://warcraft.wiki.gg/wiki/Durability)
- [Warcraft Wiki: Soulbound](https://warcraft.wiki.gg/wiki/Soulbound)
- [wow_messages (documentación del protocolo 1.12-3.3.5): CMSG_SWAP_ITEM](https://gtker.com/wow_messages/docs/cmsg_swap_item.html)
- [Wikipedia: Duping (video games)](https://en.wikipedia.org/wiki/Duping_(video_games))
- Estudio propio previo: [`docs/arquitectura/emuladores-wow.md`](../arquitectura/emuladores-wow.md)
