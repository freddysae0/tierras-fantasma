# Profesiones y fabricación

> **Estado:** implementado (v0.1). · **Versión del juego:** v0.1 (Minería, Herboristería, Herrería, Alquimia) · v0.2 (Desuello, Marroquinería, Sastrería, Cocina, Pesca, Primeros auxilios) · v0.3 (Joyería, Escribanía, Ingeniería) · **Depende de:** objetos (`09-objetos.md`), inventario (`10-inventario-y-equipo.md`), moneda (`11-moneda-vendedores-y-comercio.md`), botín y nodos de recolección (`12-botin.md`), personajes (raza, clase, nivel, energía), mundo por semilla, batallas por Brechas.

## Qué es
Los oficios del siglo XIV que practica cada personaje. Como en WoW, cada uno elige **2 de las 9 profesiones principales** (3 de recolección y 6 de fabricación) y puede aprender las **3 secundarias**. El jugador aprende el oficio con un maestro en una capital, sube su habilidad trabajando, aprende recetas, recoge materiales en el mundo (vetas, plantas, pieles, peces) y fabrica equipo y consumibles en forjas, alambiques y telares. Lo que fabrica sirve para equiparse, para comerciar y para inclinar las batallas por las Brechas.

## Cómo lo hace WoW (y sus emuladores)
- **Dos principales y las secundarias que quieras.** Olvidar una principal borra su habilidad y sus recetas; al volver a aprenderla se empieza en 1. Las secundarias no se olvidan.
- **Rangos con tope de habilidad** (clásico): Aprendiz (tope 75, nivel 5), Oficial (150, nivel 10, exige 50 de habilidad), Experto (225, nivel 20, exige 125), Artesano (300, nivel 35, exige 200). Recolección y pesca piden niveles más bajos. Cada rango se compra a un instructor.
- **Colores de receta y subida de habilidad:** naranja (siempre sube 1 punto), amarillo (sube a menudo), verde (rara vez), gris (nunca). Cada receta guarda los umbrales en los que cambia de color. En los emuladores viven en los datos de habilidades (`SkillLineAbility`: `TrivialSkillLineRankHigh`/`Low`), y la probabilidad entre amarillo y gris baja de forma lineal.
- **Recetas:** se aprenden del instructor o de objetos "receta" (`item_template` clase 9) que caen o se compran. Fabricar es lanzar un hechizo con reactivos; puede exigir un **foco** (yunque, forja) cerca y una herramienta en la bolsa (martillo de herrero, pico de minero).
- **Recolección:** vetas y plantas son objetos del mundo con tabla de botín; piden habilidad mínima y, en minería, pico. Desollar se hace sobre el cadáver ya despojado (`skinning_loot_template`). La pesca usa una tabla por zona.
- **Sin fallo en general:** en WoW la fabricación siempre sale (con excepciones). Algunos oficios tienen "procs" de más unidades o de calidad mejor.
- **Fabricado por:** el objeto guarda quién lo hizo (`creatorGuid`).

## Decisiones para Tierras Fantasma

### Qué copiamos
- 2 principales + 3 secundarias, olvidar borra todo, rangos con tope comprados a un instructor, colores de receta con la misma idea de subida, recetas de instructor y de objeto, estaciones (foco) y herramientas, recolección con habilidad mínima.

### Qué adaptamos
- **Rangos con nombres de gremio medieval:**

| Rango | Tope | Nivel (fabricación / recolección y secundarias) | Habilidad para aprenderlo |
|---|---|---|---|
| Aprendiz | 75 | 5 / 1 | — |
| Oficial | 150 | 10 / 10 | 50 |
| Maestro | 225 | 20 / 15 | 125 |
| Maestro de gremio | 300 | 30 / 25 | 200 |

  Los niveles son una propuesta: dependen del nivel máximo del personaje (preguntas abiertas). Todo está en datos.
- **Éxito y fallo al fabricar** (lo pide idea.md por el bonus gnomo):
  - `probabilidad_de_éxito = min(98 %, éxito_base_de_la_receta + 1 punto × (habilidad − habilidad_requerida) + bonus)`. Éxito base típico: 75 % en naranja.
  - **Gnomos: +5 puntos** de éxito (razas.md, "+5 % de éxito al fabricar").
  - **Si falla:** se pierde la mitad de cada material (redondeada hacia arriba), nunca las herramientas; no se crea nada; la habilidad puede subir igual con la mitad de probabilidad (se aprende del error).
  - El azar usa un generador sembrado y la semilla queda en el evento, como en las batallas: cualquier fabricación se puede reproducir.
- **Recolección por semilla:** los nodos salen de la semilla del mundo por trozo y bioma (`12-botin.md`). Minería en montaña y colinas, Herboristería en bosques, pantanos y estepa, plantas del Otro Mundo cerca de las Brechas, Pesca en costas y ríos, Desuello sobre criaturas.
- **Vigor** (decisión C1 de `decisiones-pendientes.md`: el recurso de recolección se llama Vigor, y *energía* queda para el combate del pícaro y el monje): recolectar gasta Vigor (idea.md: quien juega 30 minutos puede competir con quien juega 8 horas). Máximo 100; se recupera 1 punto cada 6 minutos, también desconectado (lleno en 10 horas); cada tipo de nodo cuesta su `vigor_cost`. Fabricar no gasta Vigor, pero sí materiales que lo costaron.
- **Bonus de raza y clase en datos:** elfos +5 % de probabilidad de una unidad extra al recoger plantas; druidas, +10 % más en hierbas (idea.md: "recolecta hierbas mejor que nadie"); el resto, en la spec de clases.
- **Estaciones en las ciudades:** forja y yunque (Herrería, Joyería, Ingeniería), alambique (Alquimia), mesa de curtidor (Marroquinería), telar (Sastrería), atril de copista (Escribanía), fogón u hoguera (Cocina). Las del mundo se colocan con la generación de capitales y aldeas.
- **Fabricación en serie:** se puede pedir hasta 20 de una receta; cada una es una transacción propia, de modo que si te interrumpen se conservan las ya hechas.

### Las 12 profesiones

| Profesión | Tipo | Versión | Herramienta / estación | Qué da (ejemplos de 1347) |
|---|---|---|---|---|
| Minería | Recolección | v0.1 | Pico de minero | Mineral de cobre, estaño, hierro, plata y carbón; piedra; gemas en bruto. Fundir en lingotes (bronce, hierro, acero) en la forja |
| Herboristería | Recolección | v0.1 | Hoz de herbolario (opcional, +10 % de velocidad) | Ruda, salvia, beleño, mandrágora, setas; en las Brechas, "flor de bruma" del Otro Mundo |
| Desuello | Recolección | v0.2 | Cuchillo de desollar | Pieles de lobo, oso y ciervo, cuero, escamas |
| Herrería | Fabricación | v0.1 | Martillo de herrero / forja y yunque | Espadas, hachas, mazas, lanzas, cotas de malla, cota de placas, bacinetes, escudos, herramientas, piedras de afilar |
| Alquimia | Fabricación | v0.1 | Alambique | Pociones, elixires, venenos (pícaros), tinturas, **aceite de sello** (Sello) y **aceite de ensanche** (Velo) para las Brechas |
| Marroquinería | Fabricación | v0.2 | Mesa de curtidor | Armaduras de cuero cocido, brigantinas, bolsas, alforjas, carcajes, refuerzos de cuero |
| Sastrería | Fabricación | v0.2 | Telar | Túnicas, capas, gambesones, ropas de lino, lana y seda, bolsas de tela, **estandartes** de compañía |
| Joyería | Fabricación | v0.3 | Forja y yunque | Anillos, amuletos, broches; tallar y engarzar gemas |
| Escribanía | Fabricación | v0.3 | Atril de copista + utensilios de escriba | Pergaminos, mapas de zona, sellos y glifos |
| Ingeniería | Fabricación | v0.3 | Herramientas de ingenio + forja | Manteletes, arietes, trabuquetes, trampas, cerraduras, catalejos, **pólvora** (muy rara) y bombardas |
| Cocina | Secundaria | v0.2 | Fogón u hoguera | Comida con bonus temporales (energía, defensa) |
| Pesca | Secundaria | v0.2 | Caña de pescar | Pescado (bacalao, arenque, salmón) y hallazgos raros |
| Primeros auxilios | Secundaria | v0.2 | — | Vendas de lino y lana, ungüentos |

Cadenas (de idea.md): Minería → Herrería, Joyería, Ingeniería; Herboristería → Alquimia, Escribanía (tintas), Primeros auxilios; Desuello → Marroquinería, Escribanía (pergamino); tela de humanoides → Sastrería; Pesca → Cocina.

### Cómo ayudan en las batallas por las Brechas
Antes de la campana, cada participante puede **aportar suministros** a la Brecha que ataca o defiende. Se consumen en la transacción de la batalla. El efecto exacto y la fórmula de la batalla son de la spec de batallas; esta spec fija qué objetos existen y que se consumen sin duplicarse.

| Profesión | Suministro | Efecto propuesto |
|---|---|---|
| Alquimia | Aceite de sello (solo Sello) / aceite de ensanche (solo Velo) | +defensa al defender o +ataque al atacar esa Brecha |
| Ingeniería | Mantelete, ariete, trabuquete; bombarda (con pólvora) | +ataque de asedio (las máquinas, solo al atacar) |
| Herrería | Piedra de afilar, contrapeso | +ataque del portador durante esa batalla |
| Marroquinería | Refuerzo de cuero | +defensa del portador |
| Sastrería | Estandarte de compañía | +moral: menos bajas del grupo |
| Primeros auxilios | Vendas | Menos bajas propias |
| Cocina | Raciones de campaña | +energía y +defensa del portador |
| Escribanía | Mapa de la Brecha | Muestra antes de la campana una estimación de la defensa enemiga |
| Joyería | Amuleto de la Brecha | +efecto de la habilidad racial en la batalla |
| Recolección | Materiales | Indirecto: sin ellos no hay suministros |

- **Topes:** como mucho un suministro de cada grupo por personaje y batalla, y un tope por Brecha del bonus total de suministros (propuesta: +20 %), para que la profesión pese pero no decida sola.

### Decisiones de la implementación (v0.1)
- **Datos:** `server/data/s13_professions/` (`professions.json`, `recipes.json`, `nodes.json`, `stations.json`) en vez de tablas `world`. Materiales, herramientas y resultados son objetos del catálogo del 09. Instructores: entradas de criatura 1301, 1302, 1304 y 1305, e Inés la Herbolaria (106), que enseña Herboristería en la capital del Sello.
- **Versión del reino** en `Professions.RealmGameVersion` (1 = v0.1). En la v0.1 se aprenden Minería, Herboristería, Herrería y Alquimia; las secundarias son de la v0.2.
- **Materiales, vetas, hierbas y recetas hasta el nivel 60** en `recipes/hasta_60.json` y `nodes/hasta_60.json`; `region_rules` de `nodes.json` dice qué sale en cada nivel de región.
- **Fundir** (mineral a lingote) es una receta de Minería en la forja, como en WoW.
- **Nodos:** con el mundo generado, `per_region` nodos alrededor del centro de cada región de tierra, con los tipos según el nivel de la región; sin regiones, zonas fijas de los datos. Semilla del mapa (`ITerrain::seed`) o la de los datos. El cliente los ve como `OBJECT_GAMEOBJECT` (`IVisibility::add_entity` del 21); el estado agotado no se guarda todavía (`world_node_state` queda pendiente).
- **Estaciones:** puntos fijos de los datos y, en cada capital, las marcas `forge`, `anvil` y `alembic` de su planta (sin planta, a 8 casillas de su centro).
- **Recolección:** los objetos van directos al inventario (sin ventana de botín). Solo el recurso principal da experiencia (04).
- **Opcodes** en `shared/protocol/opcodes/13-professions.json`: `CMSG_LEARN_PROFESSION` aprende el siguiente rango; `SMSG_LEARN_PROFESSION_RESULT`, `CMSG_UNLEARN_PROFESSION`, `CMSG_LEARN_RECIPE`, `SMSG_LEARN_RECIPE_RESULT`, `SMSG_PROFESSIONS`, `SMSG_SKILL_UPDATE`, `CMSG_GATHER`, `SMSG_GATHER_START`, `SMSG_GATHER_RESULT`, `CMSG_CRAFT`, `SMSG_CRAFT_START`, `SMSG_CRAFT_RESULT` (por unidad, también los rechazos) y `CMSG_CRAFT_CANCEL`.
- **Pendiente:** bloqueo de materiales durante el lanzamiento (R14), `request_id`, transacción única materiales + resultado, `creator_guid`, recetas de objeto y aportar suministros (lo hace el 18; `IProfessions::is_battle_supply` dice cuáles fabrica una profesión).

### Qué dejamos fuera
- Descubrir recetas experimentando, especializaciones (armero, espadero) y pedidos de fabricación entre jugadores (más adelante).
- Calidad variable del resultado ("obra maestra"): ver preguntas abiertas.
- Desencantar.

## Requisitos

**Aprender y olvidar**
R1. Las 12 profesiones, sus rangos, recetas y nodos viven en datos (`world`); una profesión cuya `min_game_version` es mayor que la del reino no se puede aprender.
R2. Un personaje puede tener como mucho 2 profesiones principales; las 3 secundarias no cuentan para ese límite.
R3. Aprender una profesión o un rango exige estar a 4 casillas (distancia euclídea en casillas de 32 × 32 sobre posiciones del servidor) o menos de un instructor de esa profesión, el nivel del rango, la habilidad mínima del rango y pagar su coste; todo en una transacción con `money_ledger` motivo `TRAINING`.
R4. Al aprender el rango Aprendiz, la habilidad es 1, el tope 75 y se aprenden las recetas iniciales de la profesión.
R5. Olvidar una profesión principal exige confirmación, borra su fila de `character_profession` y todas sus recetas en una transacción; las secundarias no se pueden olvidar.
R6. Aprender una receta del instructor exige la profesión, la habilidad requerida y pagar su coste; aprender una receta de un objeto exige lo mismo, y consume el objeto en la misma transacción.
R7. No se puede aprender una receta ya conocida (el objeto no se consume).

**Habilidad**
R8. La habilidad de una profesión está siempre entre 1 y el tope de su rango; nunca sube por encima del tope.
R9. Cada receta y cada tipo de nodo tienen umbrales `skill_yellow` < `skill_green` < `skill_grey`; el color para un personaje es naranja si su habilidad < amarillo, amarillo si < verde, verde si < gris, y gris si no.
R10. Probabilidad de subir 1 punto al terminar una fabricación o recolección con éxito: naranja 100 %; amarillo y verde `(gris − habilidad) / (gris − amarillo)`; gris 0 %. Al fallar una fabricación, la mitad.
R11. Ninguna acción sube más de 1 punto de habilidad.

**Fabricar**
R12. Fabricar exige: conocer la receta, habilidad ≥ la requerida, todos los materiales en el inventario (mochila y bolsas, no el banco), la herramienta si la pide, estar a 3 casillas o menos de la estación si la pide, sitio para el resultado, estar vivo, fuera de combate y sin otro lanzamiento.
R13. Fabricar es un lanzamiento de `cast_ms` que se cancela al moverse, recibir daño, entrar en combate o alejarse de la estación; cancelar no consume nada.
R14. Mientras dura el lanzamiento, los materiales necesarios quedan bloqueados (`10-…` R20).
R15. Al terminar el lanzamiento, el servidor tira el éxito con un generador sembrado y registra la semilla; probabilidad según la fórmula de Decisiones, con tope del 98 % y bonus gnomo de +5 puntos.
R16. Con éxito: en una sola transacción se consumen los materiales (motivo `CRAFT_REAGENT`), se crea el resultado con `creator_guid` del personaje (motivo `CRAFT_RESULT`, cantidad entre `result_min` y `result_max`), se sube la habilidad si toca y se escribe el registro.
R17. Con fallo: en una sola transacción se consume la mitad de cada material redondeada hacia arriba (motivo `CRAFT_FAIL_LOSS`), no se crea nada, y la habilidad puede subir según R10.
R18. Las herramientas nunca se consumen.
R19. Fabricar en serie (hasta 20) hace una transacción por unidad y se detiene al primer requisito que falle (materiales, sitio, interrupción), conservando lo ya fabricado.
R20. El cliente solo envía qué receta y cuántas veces; nunca qué materiales usar ni qué resultado obtener.
R21. Si un material está repartido entre varias pilas, el servidor elige cuáles consumir (primero las más pequeñas) de forma determinista.

**Recolectar**
R22. Las reglas de nodos, distancias, herramienta, energía y agotamiento son las de `12-botin.md` (R28-R33).
R23. Recolectar con éxito sube la habilidad de la profesión de recolección según el color del nodo (R9-R10).
R24. El bonus de unidad extra (elfos en plantas, druidas en hierbas) se tira en el servidor al generar el botín del nodo, con la semilla registrada.
R25. Herboristería sin hoz funciona; con hoz el lanzamiento dura un 10 % menos. Minería sin pico y Desuello sin cuchillo no funcionan.

**Brechas**
R26. Los suministros de batalla son objetos con `battle_effect_id`; aportarlos a una Brecha los bloquea hasta la campana.
R27. Los suministros aportados se destruyen (motivo `BATTLE_SUPPLY`) en la misma transacción que guarda el resultado de la batalla; si el personaje los movió, vendió o destruyó antes, no se aplican (no pueden estar bloqueados y fuera a la vez).
R28. Los aceites de sello solo los puede aportar el Sello y los de ensanche solo el Velo.
R29. Como mucho un suministro de cada `stack_group` por personaje y batalla, y el bonus total de suministros de una Brecha no supera el tope de `economy_config`.
R30. Un suministro aportado a una batalla que se cancela vuelve a estar disponible (se desbloquea) sin consumirse.

## Datos

### `world`
- **`profession_template`**: `profession_id` PK, `name_key`, `kind` (`GATHERING`, `CRAFTING`, `SECONDARY`), `min_game_version`, `tool_subclass` (o NULL), `icon_key`.
- **`profession_rank`**: `profession_id`, `rank` (1-4), `name_key`, `max_skill`, `min_level`, `min_skill_to_learn`, `cost`. PK (`profession_id`, `rank`).
- **`profession_trainer`**: `creature_entry`, `profession_id`, `max_rank_taught`.
- **`recipe_template`**: `recipe_id` PK, `profession_id`, `name_key`, `skill_required`, `skill_yellow`, `skill_green`, `skill_grey`, `result_entry`, `result_min`, `result_max`, `cast_ms`, `base_success_pct` (por defecto 75), `tool_subclass` (o NULL), `station_type` (o NULL), `learned_from` (`START`, `TRAINER`, `ITEM`), `trainer_cost`, `recipe_item_entry` (si se aprende de objeto), `min_game_version`.
- **`recipe_reagent`**: `recipe_id`, `item_entry`, `count`. PK (`recipe_id`, `item_entry`).
- **`crafting_station`**: `station_type` (`FORGE`, `ANVIL`, `ALEMBIC`, `TANNING_TABLE`, `LOOM`, `SCRIBE_DESK`, `COOKING_FIRE`), `display_key`; las posiciones salen de la generación de capitales y aldeas.
- **`profession_modifier`**: `race_id` o `class_id`, `profession_id`, `kind` (`CRAFT_SUCCESS_PTS`, `EXTRA_YIELD_PCT`, `CAST_SPEED_PCT`), `value`. Ejemplos: gnomo, todas las de fabricación, `CRAFT_SUCCESS_PTS` 5; elfo, Herboristería, `EXTRA_YIELD_PCT` 5; druida, Herboristería, `EXTRA_YIELD_PCT` 10.
- **`battle_effect`**: `battle_effect_id` PK, `effect` (`ATTACK_PCT`, `DEFENSE_PCT`, `SIEGE_ATTACK_PCT`, `CASUALTY_REDUCTION_PCT`, `INTEL`, `RACIAL_BOOST_PCT`), `value`, `faction` (NULL, Sello o Velo), `role` (NULL, ataque o defensa), `stack_group`.
- `gather_node_template` y `loot_template` están en `12-botin.md`.

### `characters`
- **`character_profession`**: `character_guid`, `profession_id`, `skill`, `max_skill`, `rank`, `learned_at`. PK (`character_guid`, `profession_id`). CHECK 1 ≤ `skill` ≤ `max_skill`. El límite de 2 principales se comprueba en la transacción de aprender.
- **`character_recipe`**: `character_guid`, `recipe_id`, `learned_at`, `source`. PK (`character_guid`, `recipe_id`).
- **`brecha_supply`**: `battle_id`, `character_guid`, `item_guid`, `battle_effect_id`, `brecha_id`, `committed_at`, `state` (`COMMITTED`, `CONSUMED`, `RELEASED`). UNIQUE (`battle_id`, `item_guid`).
- Los registros de fabricación van a `item_ledger` (con `correlation_id` = id de la fabricación) y al evento `craft.completed`.

## Mensajes cliente-servidor
| Opcode | Dirección | Estado de sesión | Contenido | Validación del servidor |
|---|---|---|---|---|
| `CMSG_TRAINER_LIST` | cliente → servidor | `in_world` | `trainer_guid` | Instructor a ≤ 4 casillas, de su facción o neutral |
| `SMSG_TRAINER_LIST` | servidor → cliente | — | Rangos y recetas que enseña, con coste y si el jugador puede aprenderlos | — |
| `CMSG_TRAINER_BUY` | cliente → servidor | `in_world` | `request_id`, `trainer_guid`, `kind` (`RANK`, `RECIPE`), `id` | R2-R4, R6-R7 |
| `CMSG_UNLEARN_PROFESSION` | cliente → servidor | `in_world` | `request_id`, `profession_id`, `confirm` | Principal, aprendida, `confirm` = 1; R5 |
| `SMSG_PROFESSION_UPDATE` | servidor → cliente | — | `profession_id`, `skill`, `max_skill`, `rank` | Tras confirmar |
| `SMSG_RECIPE_LEARNED` | servidor → cliente | — | `recipe_id` | Tras confirmar |
| `CMSG_CRAFT` | cliente → servidor | `in_world` | `request_id`, `recipe_id`, `repeat` (1-20) | R12, R20; empieza el lanzamiento |
| `CMSG_CRAFT_CANCEL` | cliente → servidor | `in_world` | — | Hay un lanzamiento de fabricación; R13 |
| `SMSG_CRAFT_START` | servidor → cliente | — | `recipe_id`, `cast_ms`, `remaining` | A quien fabrica y a los que lo ven (animación) |
| `SMSG_CRAFT_RESULT` | servidor → cliente | — | `request_id`, `recipe_id`, `success`, objetos creados, materiales perdidos, `skill_after` | Tras confirmar la transacción |
| `SMSG_CRAFT_FAILED` | servidor → cliente | — | `request_id`, motivo (`MISSING_REAGENTS`, `NO_TOOL`, `NO_STATION`, `INV_FULL`, `INTERRUPTED`, `SKILL_TOO_LOW`, `IN_COMBAT`) | — |
| `CMSG_GATHER` | cliente → servidor | `in_world` | ver `12-botin.md` | Ver `12-botin.md` |
| `CMSG_BRECHA_COMMIT_SUPPLY` | cliente → servidor | `in_world` | `request_id`, `brecha_id`, `item_guid` | Elección de batalla hecha (spec de batallas), objeto del jugador con `battle_effect_id`, facción y papel válidos, R29, antes de la campana; bloquea el objeto |
| `CMSG_BRECHA_WITHDRAW_SUPPLY` | cliente → servidor | `in_world` | `request_id`, `brecha_id`, `item_guid` | Aportado por él y antes de la campana; desbloquea |
| `SMSG_BRECHA_SUPPLY_STATE` | servidor → cliente | — | Suministros aportados y bonus total estimado de la Brecha | — |

## Reglas de autoridad y anti-trampas
- **El cliente no elige materiales ni resultado.** Solo dice qué receta; el servidor busca los materiales, tira el éxito y crea el objeto.
- **Duplicar fabricando:** consumir materiales y crear el resultado ocurren en la misma transacción, con control optimista sobre cada pila consumida (`WHERE guid = ? AND count = ? AND version = ?`). Si algo no cuadra, no se hace nada.
- **Mover los materiales durante el lanzamiento:** están bloqueados; venderlos, comerciarlos o meterlos en el correo se rechaza con `ITEM_LOCKED`.
- **Caída a mitad de fabricación en serie:** cada unidad es su propia transacción; tras la caída, las hechas existen con sus materiales consumidos y las otras no empezaron.
- **Reintentos:** `request_id` evita fabricar dos veces la misma petición.
- **Habilidad inflada:** la sube solo el servidor, como mucho 1 punto por acción y nunca por encima del tope (CHECK en la base de datos).
- **Bonus gnomo, élfico o de druida falsos:** salen de la raza y la clase guardadas en el servidor, nunca del cliente.
- **Suministros de Brecha usados dos veces:** clave única (`battle_id`, `item_guid`), objeto bloqueado hasta la campana y consumo en la transacción de la batalla.
- **Bots de fabricación:** la fabricación no gasta energía, pero sí materiales que sí la gastan; métricas por personaje para ver patrones de 24 horas.

## Observabilidad
- **Eventos anchos:** `profession.learned` (character_guid, profession_id, rank, cost), `profession.unlearned`, `recipe.learned` (recipe_id, source), `craft.completed` (character_guid, recipe_id, seed, success, success_chance, reagents_used, reagents_lost, result_entry, result_count, skill_before, skill_after, duration_ms), `gather.completed` (en `12-botin.md`), `brecha.supply_committed`, `brecha.supply_consumed` (battle_id, brecha_id, effect, value).
- **Métricas:**
  - Sumideros de objetos: `craft_reagents_consumed_total{profession}`, `craft_fail_loss_total{profession}`, `brecha_supplies_consumed_total{effect}`.
  - Fuentes de objetos: `craft_results_created_total{profession,quality}`.
  - Sumidero de moneda: `training_spent_total{profession}`.
  - Juego: `craft_success_rate{profession,race}` (para comprobar que el +5 % gnomo es +5 % y no más), `profession_skill_distribution{profession}`, `professions_chosen_total{profession}` (qué parejas elige la gente), `craft_cancelled_total{reason}`.
- **Alertas:** tasa de éxito de una raza o profesión fuera de lo esperado por la fórmula; un personaje fabricando sin parar más de 12 horas.
- Sin datos personales.

## Casos de prueba
1. Aprender una tercera profesión principal: rechazado; aprender una secundaria con dos principales: aceptado.
2. Aprender Oficial con habilidad 49: rechazado; con 50 y el nivel: aceptado, tope 150 y moneda cobrada con motivo `TRAINING`.
3. Olvidar Herrería: desaparecen habilidad y recetas; al volver, empieza en 1 con las recetas iniciales.
4. Olvidar Cocina: rechazado.
5. Usar un objeto receta ya conocida: rechazado y el objeto no se consume.
6. Colores: receta con amarillo 100, verde 120, gris 140; con habilidad 90 sube siempre; con 130, `(140 − 130) / (140 − 100)` = 25 %; con 140, nunca. Comprobado con 10.000 semillas.
7. Habilidad en el tope: no sube aunque la receta sea naranja.
8. Fabricar con un material de menos: `MISSING_REAGENTS`, nada se consume.
9. Fabricar una espada lejos de la forja: `NO_STATION`; sin martillo: `NO_TOOL`.
10. Moverse durante el lanzamiento: `INTERRUPTED`, nada se consume, los materiales se desbloquean.
11. Intentar vender un material bloqueado durante el lanzamiento: `ITEM_LOCKED`.
12. Éxito: materiales consumidos, resultado con "Hecho por", todo en una transacción y con filas en `item_ledger`.
13. Fallo con 3 lingotes y 1 cuero: se pierden 2 lingotes y 1 cuero, no hay resultado, la habilidad puede subir con la mitad de probabilidad.
14. Gnomo frente a humano con misma habilidad y receta: tras 10.000 fabricaciones, la diferencia de éxito es de 5 puntos ± el margen.
15. Probabilidad nunca mayor que 98 %, aunque la habilidad supere en 100 a la requerida.
16. Misma semilla, misma receta y mismo personaje: mismo resultado (reproducción).
17. Fabricar 20 y quedarse sin materiales en la 12.ª: hay 11 resultados y se detiene con `MISSING_REAGENTS`.
18. Matar el servidor en mitad de una serie: las unidades confirmadas existen; ningún material se consumió sin su resultado.
19. Repetir `CMSG_CRAFT` con el mismo `request_id`: una sola fabricación.
20. Elfo recogiendo ruda: frecuencia de unidad extra ≈ 5 % en 10.000 tiradas; humano: 0 %.
21. Personaje del Velo intenta aportar aceite de sello: rechazado.
22. Aportar dos aceites del mismo grupo a la misma batalla: el segundo se rechaza.
23. Aportar un suministro y venderlo antes de la campana: la venta se rechaza (`ITEM_LOCKED`); retirarlo primero y venderlo: aceptado, y no cuenta en la batalla.
24. Batalla resuelta: los suministros aportados se destruyen con motivo `BATTLE_SUPPLY` en la misma transacción que el resultado; repetir el trabajo no los consume dos veces.
25. Reino en v0.1: no se puede aprender Desuello ni ninguna profesión de v0.2 o v0.3.

## Preguntas abiertas
- **Niveles de los rangos:** dependen del nivel máximo del personaje, que aún no está decidido.
- **Fórmula de éxito y fallo:** 75 % base en naranja y la mitad de materiales perdidos al fallar es una propuesta; WoW casi nunca falla. ¿Queremos que fallar duela tanto? ¿Fallo solo en recetas naranjas?
- **Bonus gnomo:** ¿+5 puntos absolutos (de 75 % a 80 %) o +5 % relativo (de 75 % a 78,75 %)? La spec propone puntos.
- **¿Obra maestra?** Una pequeña probabilidad de que lo fabricado salga una calidad por encima daría vida a los artesanos; complica el equilibrio.
- **¿Fabricar gasta energía?** idea.md solo lo dice de recolectar.
- **Topes de suministros en las Brechas:** +20 % por Brecha es una propuesta; lo cierra la spec de batallas con datos de partidas.
- **Pólvora "muy rara":** ¿de dónde sale (salitre de nodos raros, solo en ciertas Brechas, receta de maestro de gremio)? Es el gran momento de Ingeniería en v0.3.
- **Ayudante del brujo que recolecta** (idea.md): ¿recoge de verdad de nodos (otro consumidor de nodos) o da una pequeña renta de materiales?
- **Desuello en v0.2 frente a la marroquinería:** hasta v0.2 no hay cuero; ¿los vendedores venden cuero básico en v0.1 para que existan bolsas?

## Fuentes
- [Warcraft Wiki: Profession](https://warcraft.wiki.gg/wiki/Profession)
- [Warcraft Wiki: Classic proficiency (rangos y topes)](https://warcraft.wiki.gg/wiki/Classic_proficiency)
- [Wowhead: resumen de profesiones del clásico](https://cn.classic.wowhead.com/classic/cn/guide/professions-overview-wow-classic)
- [Magic Game World: WoW Classic, rangos de profesión](https://www.magicgameworld.com/wow-classic-profession-ranks/)
- [AzerothCore wiki: loot_template (recolección y desuello)](https://www.azerothcore.org/wiki/loot_template)
- [AzerothCore wiki: item_template (RequiredSkill, recetas)](https://www.azerothcore.org/wiki/item_template)
- [AzerothCore wiki: item_instance (creatorGuid)](https://www.azerothcore.org/wiki/item_instance)
- Estudio propio previo: [`docs/arquitectura/emuladores-wow.md`](../arquitectura/emuladores-wow.md)
