# Criaturas y PNJ

> **Estado:** implementado (v0.1). · **Versión del juego:** v0.1 (plantillas, aparición por semilla, reaparición, IA básica, rangos, PNJ de capitales y aldeas, botín de criaturas) / v0.2 (reaparición dinámica, robo de bolsillos, casas de postas) · **Depende de:** mundo por semilla y regiones (`17-mundo-zonas-y-viaje.md`), movimiento libre ([`cliente.md`](../arquitectura/cliente.md), [`multijugador.md`](../arquitectura/multijugador.md)), [03](03-atributos-y-recursos.md), [04](04-experiencia-y-niveles.md), [05 · Combate](05-combate.md), [06 · Habilidades, talentos y auras](06-habilidades-talentos-y-auras.md), [07 · Muerte y resurrección](07-muerte-y-resurreccion.md), botín (`12-botin.md`), moneda y vendedores (`11-moneda-vendedores-y-comercio.md`), inventario y banco (`10-inventario-y-equipo.md`), profesiones (`13-profesiones-y-fabricacion.md`), misiones (`16-misiones-y-reputacion.md`), Brechas y JcJ (`18-brechas-y-jcj.md`)

## Qué es
Todo lo que vive en el mundo y no es un jugador. Las **criaturas** (lobos, bandidos, aparecidos de la peste, fuegos fatuos, el Cuélebre) aparecen por las regiones según el bioma y el nivel de cada zona, patrullan o merodean, atacan a quien se acerca, persiguen, huyen, piden ayuda, vuelven a su sitio si se las aleja demasiado, sueltan botín al morir y reaparecen con el tiempo. Los **PNJ amistosos** (vendedores, entrenadores, maestros de profesión, posaderos, banqueros, plañideras, guardias) dan servicio en las capitales y aldeas de cada facción. El jugador ve su nombre, su nivel con el color de dificultad y, para las criaturas especiales, un marco de élite, rara o jefe.

## Cómo lo hace WoW (y sus emuladores)

- **Plantilla y aparición separadas.** `world.creature_template` describe *qué es* una criatura: `entry`, `name`, `minlevel`/`maxlevel` (al aparecer se elige un nivel del rango), `faction` (hostilidad), `npcflag` (máscara de oficios: dador de misiones 2, entrenador 16, vendedor 128, reparador 4096, maestro de vuelo 8192, posadero 65536…), velocidades, `rank` (0 normal, 1 élite, 2 élite rara, 3 jefe, 4 rara; sobre todo visual, pero cambia la reaparición), `dmgschool`, `BaseAttackTime`, `unit_class` (fija la salud y el maná base), `unit_flags`, `type` (bestia, humanoide, no muerto…), `family` (lobo, raptor…), `lootid`, `pickpocketloot`, `skinloot`, `mingold`/`maxgold`, `AIName`, `MovementType`, multiplicadores `HealthModifier`, `ManaModifier`, `ArmorModifier`, `DamageModifier` y `ExperienceModifier`, `RegenHealth` y `flags_extra` (no da experiencia, civil, no entra en combate…). `world.creature` guarda *dónde* está cada una: `guid`, `id` (plantilla), mapa, posición, orientación, `spawntimesecs` (reaparición, 120 s por defecto), `wander_distance` y `MovementType` (0 quieta, 1 al azar dentro de la distancia, 2 ruta de puntos).
- **Estadísticas por nivel.** `creature_classlevelstats` da, por clase de unidad y nivel, la salud base (`basehp0-2` según la expansión), el maná, la armadura, el poder de ataque y el daño base; la plantilla los multiplica por sus modificadores.
- **IA por datos.** **SmartAI** (`smart_scripts`) define el comportamiento con filas evento → acción → objetivo: por ejemplo, "en combate, cada 8-12 s, lanza este hechizo al objetivo actual" (`SMART_EVENT_UPDATE_IC`) o "al bajar del 30 % de salud, huye o pide ayuda" (`SMART_EVENT_HEALTH_PCT`). Lo complejo (jefes) se escribe en scripts C++.
- **Comportamiento clásico:** las criaturas hostiles atacan a quien entra en su radio de agresión (unas 20 yardas a igual nivel, ±1 por nivel); las humanoides huyen con poca salud y llaman a las cercanas; si el perseguido se aleja demasiado o la persecución dura sin hacer nada, la criatura **evade**: se vuelve inmune, borra su tabla de amenaza, vuelve corriendo a su sitio y se cura del todo (*leash*).
- **Reaparición.** Cada aparición reaparece a los `spawntimesecs` de morir; las raras tienen tiempos largos y a veces comparten punto con criaturas normales. TrinityCore guarda los temporizadores pendientes en `characters.creature_respawn`. Las expansiones modernas añadieron la reaparición dinámica (más rápida cuanta más gente hay).
- **Botín.** `creature_loot_template` enlazada desde `lootid`, con grupos donde solo sale un objeto por grupo, probabilidades, referencias a tablas compartidas, cantidades mínima y máxima y objetos de misión.
- **PNJ amistosos.** Son criaturas con `npcflag`. Los vendedores listan objetos en `npc_vendor` (con existencias y reposición), los entrenadores en `npc_trainer`; los menús de conversación en `gossip_menu`.

## Decisiones para Tierras Fantasma

1. **Plantilla en datos, aparición por semilla.** Las plantillas son filas de `world.creature_template` (como WoW). Las apariciones **no se colocan a mano** salvo en lugares diseñados (zonas iniciales, capitales, anclas de misión): el servidor las genera para cada trozo de 64 × 64 casillas a partir de la semilla del mundo, el bioma, el tipo y el nivel de la región (`17-mundo-zonas-y-viaje.md`) y unas **reglas de aparición** (`creature_spawn_rule`).
2. **Determinista y estable.** Cada aparición generada tiene un `spawn_id` de 64 bits = hash(semilla, mapa, trozo, regla, índice). La misma semilla da siempre las mismas apariciones en los mismos sitios, y el `spawn_id` sirve para guardar su temporizador de reaparición aunque el trozo se descargue.
3. **Nivel por región:** cada instancia toma un nivel del cruce entre el rango de su plantilla y el rango de la región (elegido con el generador sembrado). Una misma plantilla ("Lobo gris") sirve para varios niveles.
4. **Estadísticas por tablas, como los emuladores:** `creature_class_level_stats` (clase de unidad × nivel) por los multiplicadores de la plantilla y por los del **rango**.
5. **Rangos** (mismos valores que WoW para facilitar la lectura): 0 Normal, 1 Élite, 2 Élite rara, 3 Jefe, 4 Rara.

| Rango | Salud | Daño | Experiencia (04) | Reaparición por defecto | Marco |
|---|---|---|---|---|---|
| Normal | ×1 | ×1 | ×1 | 4 min | — |
| Élite | ×3 | ×1,5 | ×2 | 8 min | Orla dorada (como el dragón dorado de WoW) |
| Élite rara | ×4 | ×1,8 | ×3 | 2-6 h al azar | Orla plateada con gema |
| Jefe | ×15 | ×3 | ×5 | 6 h (una vez por ciclo de campana) | Calavera en lugar del nivel |
| Rara | ×1,5 | ×1,2 | ×2 | 1-3 h al azar | Orla plateada |

6. **Cuatro tipos de lugar donde aparecen:** campo abierto (reglas por bioma), puntos de interés (ruinas, cuevas, minas abandonadas: élites y raras), alrededores de las Brechas (criaturas del Otro Mundo, nivel de la región +2) y lugares diseñados a mano (apariciones fijas en `creature_spawn_fixed`).
7. **Efecto de las Brechas** (`18-brechas-y-jcj.md`, decisión 8): si el Sello controla la Brecha de una región, las reglas de aparición de esa región reducen densidad y probabilidad de élites (valores en datos); si la controla el Velo, se mantienen y sus jugadores reciben el bono que defina 18.
8. **Reaparición:** temporizador por `spawn_id` en memoria del mapa (sobrevive a que el trozo se descargue). Al cargar un trozo, solo aparecen las criaturas cuyo temporizador ha vencido. Los de élite rara, rara y jefe se guardan además en `characters.creature_respawn` (como TrinityCore) para que un reinicio no los regale. Al apagar el servidor de forma ordenada se guardan todos los de más de 60 s.
9. **No aparecer encima de nadie:** si al vencer el temporizador hay un jugador a menos de 2 casillas del punto, se retrasa 10 s (hasta 3 veces).
10. **Reaparición dinámica (v0.2):** si en la región hay muchos jugadores (umbral en datos), el tiempo de las criaturas normales se reduce hasta la mitad, nunca por debajo de 60 s.
11. **IA como máquina de estados sencilla y por datos.** Estados: **Inactiva/Merodeo/Patrulla → Alerta → Combate (persecución) → Huida → Evasión (vuelta a casa)**. Parámetros en la plantilla. Habilidades con disparadores tipo SmartAI pero muy reducidos (`creature_spell`). Solo los jefes pueden tener un script con nombre en C++ (`ai_script`), y aun así sus habilidades viven en datos.
12. **Movimiento libre como los jugadores:** las criaturas usan el mismo cálculo de movimiento y colisión que los jugadores, a su velocidad. Para perseguir, el servidor busca ruta con **A\*** sobre la rejilla de casillas transitables (como mucho 1.024 nodos por búsqueda) y la suaviza en segmentos rectos; si no hay ruta, la criatura evade. Cada mapa tiene un presupuesto de búsquedas por tic (2 ms) y una caché de rutas por destino.
13. **Radio de combate por tamaño** (`combat_radius`, 05): bichos 0,3; humanos y bestias medianas 0,35; grandes (oso, gigante pequeño) 0,8; enormes (jefes) 1,2. Las colisiones entre criaturas se ignoran (como WoW); con el terreno, no.
14. **Evasión (leash) por distancia y por tiempo:** evade si se aleja más de `leash_radius` (25 casillas por defecto) del punto donde empezó el combate, si lleva 10 s persiguiendo sin hacer ni recibir daño, o si no encuentra ruta hasta su objetivo. Al evadir: borra la tabla de amenaza y el derecho de botín, es inmune, vuelve a ×1,5 de velocidad y se cura del todo al llegar.
15. **Ayuda y manadas:** las criaturas de la misma `assist_group` a menos de `assist_radius` (3 casillas) del atacado entran en combate con él. Las apariciones de una misma manada (regla con tamaño de grupo) entran juntas siempre.
16. **Huida:** las plantillas con `flee_health_pct` (humanoides: 15 %) huyen 6 s en dirección contraria al atacante buscando ayuda y vuelven al combate; una vez por combate.
17. **Criaturas a distancia:** las que tienen `preferred_range` > 0 se quedan a esa distancia y lanzan; si el objetivo se pega, siguen lanzando (no huyen salvo regla de huida).
18. **Tipos de criatura propios:** Bestia, Humanoide, No muerto, **Espíritu** (seres del Otro Mundo: fuegos fatuos, sídhe hostiles), Elemental, Gigante, **Bicho** (animalillos inofensivos, sin experiencia ni botín). Las familias de bestia (lobo, oso, jabalí, ciervo, carnero, águila…) sirven para el desuello y para los compañeros del cazador (v0.2).
19. **PNJ amistosos = criaturas con oficios** (`npc_flags`), como WoW. Las marcas que ya usan otras specs: `VENDOR`, `REPAIR`, `BANKER`, `MAILBOX`, `AUCTIONEER`, `TRAINER` (11), más `QUEST_GIVER` (16), `PROFESSION_TRAINER` (13, tabla `profession_trainer`), `INNKEEPER` (17), `SPIRIT_HEALER` (la plañidera, 07), `POST_MASTER` (17, v0.2) y `GOSSIP`. Una criatura puede tener varias.
20. **Dónde están los PNJ:** las capitales y zonas iniciales son plantillas de lugar diseñadas a mano (17) con apariciones fijas. Las aldeas generadas reciben PNJ según `settlement_npc_rule` (tipo de población × oficio × facción): toda aldea con posada tiene posadero, vendedor de suministros y reparador; las grandes, además, entrenadores de clase de su facción y un maestro de profesión.
21. **Guardias:** criaturas de la facción de la población con `GUARD` en `flags_extra`: nivel alto (élite, nivel máximo del juego), atacan a criaturas hostiles y a jugadores enemigos **marcados para JcJ** (05) dentro de 10 casillas, piden ayuda a otros guardias a 8 casillas y tienen un `leash_radius` de 15. No se pueden "farmear": no dan experiencia ni botín.
22. **Civiles:** PNJ con `CIVILIAN` en `flags_extra` (vendedores, posaderos…): matarlos siendo del otro bando es una muerte deshonrosa (18). No dan experiencia. Los PNJ con algún oficio en `npc_flags` y facción `NEUTRAL_PASSIVE` no se pueden atacar ni les afectan las áreas de daño, como la plañidera; no hace falta ninguna marca más.
23. **Alcance de interacción:** **4 casillas** de distancia de combate (la que usan 10 y 11) para abrir cualquier ventana de PNJ; la ventana se cierra si el jugador se aleja más de 6. (16 y 17 usan 3: ver pregunta abierta 1.)
24. **Botín de criaturas:** lo genera el sistema de botín (`12-botin.md`) desde `creature_template.loot_id`, `money_min`/`money_max`, `skinning_loot_id` y `skinnable`. Este documento fija las reglas de contenido: los humanoides sueltan **tela** (materia prima de Sastrería, `idea.md`), las bestias carne y pieles, los no muertos y espíritus restos del Otro Mundo (reactivos de Alquimia y Escribanía), y todas pueden soltar objetos de chatarra y equipo poco común según su nivel. Las criaturas grises para el jugador siguen soltando botín (como WoW). Bichos, guardias, invocaciones y civiles no sueltan nada.
25. **Cadáveres de criatura:** se quedan 5 minutos (1 minuto si se despojan del todo; el desuello los alarga según 12) y después desaparecen.
26. **Contenido de muestra** (para la v0.1; nombres de folclore europeo, nunca de WoW):

| Plantilla | Tipo | Rango | Niveles | Bioma o lugar | Notas |
|---|---|---|---|---|---|
| Lobo gris | Bestia (lobo) | Normal | 2-8 | Bosque templado, taiga | Manadas de 2-3, desollable |
| Jabalí de monte | Bestia (jabalí) | Normal | 1-6 | Bosque, estepa | Defensivo (solo ataca si le atacan) |
| Ciervo | Bestia (ciervo) | Normal | 1-10 | Bosque | Pasivo, huye al recibir daño |
| Bandido de los caminos | Humanoide | Normal | 4-14 | Caminos, ruinas | Huye al 15 %, suelta tela y moneda |
| Aparecido de la peste | No muerto | Normal | 8-18 | Pantano, cementerios abandonados | Aplica la Peste "Fiebre negra" (06) |
| Ahogado | No muerto | Normal | 6-16 | Costa | Sale del agua, lento |
| Fuego fatuo | Espíritu | Normal | 10-22 | Pantano, alrededores de Brechas | A distancia (Velo), radio 0,3 |
| Trasgo de la Brecha | Espíritu | Normal / Élite | 12-30 | Alrededores de Brechas | Manadas; el élite lanza miedo |
| Gigante de piedra | Gigante | Élite | 18-26 | Montaña | Radio 0,8, golpea en área |
| La Santa Compaña | Espíritu | Élite rara | 20 | Bosque de noche (punto de interés) | Procesión de ánimas del folclore gallego; suelta un objeto raro |
| El Cuélebre | Gigante (serpiente alada) | Jefe | 28 | Cueva junto a una Brecha | Dragón-serpiente del folclore asturiano; radio 1,2; habilidades por fases |
| Liebre, rata, cuervo | Bicho | — | 1 | Todos | Decorado vivo |

## Requisitos

R1. Cada tipo de criatura o PNJ es una fila de `world.creature_template`; cambiarla no exige recompilar, y al arrancar se validan sus referencias (botín, hechizos, entrenador, vendedor, tabla de estadísticas) o el servidor no arranca.
R2. Las apariciones de campo abierto de un trozo se generan con `creature_spawn_rule`, la semilla del mundo y los datos de la región; dos generaciones con la misma semilla y versión de contenido producen exactamente las mismas apariciones (`spawn_id`, plantilla, posición, nivel).
R3. Ninguna aparición cae en el agua ni en una casilla no transitable. Las generadas tampoco caen dentro del área de una población o posada, ni a menos de 10 casillas de un cementerio.
R4. El nivel de cada instancia está en el cruce entre el rango de la plantilla y el de la región; si no hay cruce, la regla no puede usar esa plantilla en esa región (se comprueba al validar el contenido).
R5. La salud, el maná, la armadura, el poder de ataque y el daño de una instancia son `creature_class_level_stats(unit_class, nivel) × modificador_plantilla × modificador_rango`.
R6. Al morir una criatura, su `spawn_id` recibe un temporizador de reaparición (`respawn_secs` de la regla o de la plantilla, o el valor por defecto de su rango); no reaparece antes aunque su trozo se descargue y se vuelva a cargar.
R7. Los temporizadores de élite rara, rara y jefe se guardan en `characters.creature_respawn` y sobreviven a un reinicio; en un apagado ordenado se guardan también todos los de más de 60 s.
R8. Si al vencer el temporizador hay un jugador a menos de 2 casillas del punto de aparición, se retrasa 10 s, hasta 3 veces.
R9. Una criatura agresiva entra en combate con el jugador que entra en su radio de agresión (05, R17) y con quien la ataque; una defensiva, solo con quien la ataque; una pasiva nunca ataca y huye si recibe daño. Solo atacan primero las agresivas `HOSTILE` y los guardias (`CreatureTemplate::attacks_first`). El servidor se lo dice al cliente en `disposition`, y de ahí sale el color del nombre ([`cliente.md`](../arquitectura/cliente.md)).
R10. Una criatura en combate persigue a su objetivo (el primero de su tabla de amenaza según 05) con ruta A\* limitada a 1.024 nodos; si no hay ruta, evade.
R11. Una criatura evade si se aleja más de `leash_radius` del punto donde empezó el combate, si pasa 10 s persiguiendo sin hacer ni recibir daño, o si no tiene ruta; al evadir borra su tabla de amenaza y el derecho de botín, es inmune a todo, vuelve a su punto a ×1,5 de velocidad y llega con la salud y el maná al máximo.
R12. Al entrar en combate, las criaturas de su misma `assist_group` a `assist_radius` o menos, y todas las de su manada, entran en combate con el mismo objetivo.
R13. Una criatura con `flee_health_pct` huye una vez por combate al bajar de ese porcentaje, durante 6 s, alejándose del atacante, y después vuelve a combatir.
R14. Las habilidades de criatura se lanzan según `creature_spell` (disparador, probabilidad, enfriamiento, objetivo) y pasan por las mismas validaciones de alcance, línea de visión y enfriamiento que las de los jugadores (05).
R15. Fuera de combate, una criatura con `regen_health` recupera el 100 % de su salud en 10 s; en combate, nada salvo habilidades.
R16. Los jefes son inmunes a aturdir, miedo, incapacitar, sueño, silencio, raíces y ralentizar (`immune_to` en datos, por rango o por plantilla). Las provocaciones y el corte de un lanzamiento interrumpible sí les afectan.
R17. El servidor envía al cliente de cada criatura visible su plantilla (una sola vez, bajo petición y cacheable), su nivel real, su salud en porcentaje (exacta solo para el que tiene el derecho de botín o su grupo), sus auras visibles y su movimiento como segmentos de ruta.
R18. Los PNJ con oficio solo atienden a jugadores vivos, de su facción o neutrales, a 4 casillas o menos; la ventana se cierra si el jugador se aleja más de 6.
R19. Cada población generada recibe los PNJ de `settlement_npc_rule` para su tipo y facción; toda aldea con posada tiene al menos posadero, vendedor de suministros y reparador.
R20. Los guardias atacan a las criaturas hostiles y a los jugadores enemigos marcados para JcJ a 10 casillas o menos, piden ayuda a otros guardias a 8 casillas, evaden a 15 casillas y no dan experiencia ni botín.
R21. Los PNJ civiles, guardias, bichos e invocaciones no dan experiencia (04, `NO_XP`) ni botín. Lo que darían los que invoca un jefe está en la tabla del jefe (`tools/content/check.py` lo comprueba con los guiones).
R22. El cadáver de una criatura desaparece a los 5 minutos, o a 1 minuto de quedar despojado sin nada que desollar.
R23. En las regiones cuya Brecha controla el Sello, las reglas de aparición aplican los multiplicadores de densidad y de probabilidad de élite de `breach_spawn_modifier`; el cambio se aplica a las apariciones siguientes, no a las criaturas vivas.
R24. El coste de la IA está acotado: como mucho una comprobación de radio de agresión cada 250 ms por criatura y un presupuesto de 2 ms de búsquedas de ruta por tic y mapa; lo que no cabe espera al tic siguiente.
R25. Las criaturas de trozos sin jugadores en su radio de visión no ejecutan IA (están dormidas) salvo las que están en combate o evadiendo.
R26. Los textos de criaturas y PNJ (nombres, saludos, gritos de jefe) viven en tablas de textos, no en el código.
R27. **Sigilo.** Una criatura solo nota a un jugador en `STEALTH` si lo tiene delante (en el cuarto de círculo hacia el que mira) a `3 + 0,5 × (nivel de la criatura − nivel del jugador)` casillas o menos, siempre entre 1 y 6. Por los lados y por detrás, a 0,5: casi rozándola. A quien está en `INVISIBILITY` no lo nota nunca. Fuera de eso valen las reglas de siempre (radio de agresión, línea de visión, criaturas grises). Se ajusta en `s08_creatures.conf.dist` (`Creatures.Stealth*`).

## Datos

### `world`
**`creature_template`**: PK `entry`.
| Campo | Notas |
|---|---|
| `entry`, `name_key`, `subname_key` | `subname`: "Herrero", "Posadera"… |
| `level_min`, `level_max` | |
| `faction` | `SEAL`, `VEIL`, `HOSTILE`, `NEUTRAL_PASSIVE`, `NEUTRAL_DEFENSIVE` |
| `npc_flags` | Máscara de oficios (decisión 19) |
| `flags_extra` | `NO_XP`, `CIVILIAN`, `GUARD`, `NO_LOOT`, `CRITTER`, `NO_CORPSE` |
| `rank` | 0-4 |
| `type`, `family` | Decisión 18 |
| `unit_class` | Para `creature_class_level_stats`: `WARRIOR`, `PALADIN`, `ROGUE`, `MAGE` |
| `health_mod`, `mana_mod`, `armor_mod`, `damage_mod`, `experience_modifier` | |
| `damage_school`, `base_attack_ms`, `ranged_attack_ms` | |
| `speed_walk`, `speed_run` | Casillas por segundo |
| `combat_radius` | Casillas (decisión 13) |
| `ai_type` | `PASSIVE`, `DEFENSIVE`, `AGGRESSIVE` |
| `aggro_radius_override` | NULL = fórmula de 05 |
| `assist_group`, `assist_radius` | Decisión 15 |
| `flee_health_pct` | 0 = no huye |
| `preferred_range` | 0 = cuerpo a cuerpo |
| `leash_radius` | 25 por defecto |
| `movement_type`, `wander_radius` | `IDLE`, `WANDER`, `PATROL` |
| `regen_health` | bool |
| `immune_to` | Controles que no le hacen nada: lista de `STUN`, `ROOT`, `FEAR`, `INCAPACITATE`, `SILENCE`, `SLOW`, `SLEEP`. Sin el campo, los de su rango; `[]` = ninguno. `school_immune_mask` está sin hacer |
| `loot_id`, `skinning_loot_id`, `pickpocket_loot_id`, `money_min`, `money_max`, `skinnable` | Botín (`12-botin.md`) |
| `trainer_id`, `vendor_entry` | Si es entrenador (06) o vendedor (11). El `trainer_id` tiene que existir en la lista de entrenadores del 06 o el servidor no arranca (R1) |
| `gossip_menu_id` | Menú de saludo |
| `ai_script` | Solo jefes; NULL el resto |
| `respawn_secs_override` | NULL = por rango |
| `sprite_key` | Aspecto en el cliente |
| `appearance` | Cuerpo del PNJ con las 6 opciones de la creación de personaje (02): `body_type` (0 hombre, 1 mujer), `skin_tone`, `head`, `hair_style`, `hair_color`, `beard`. Obligatorio si tiene `npc_flags`; el cuerpo concuerda con el nombre |
| `min_game_version` | |

**`creature_class_level_stats`**: PK (`unit_class`, `level`); `base_health`, `base_mana`, `base_armor`, `attack_power`, `damage_min`, `damage_max`.

**`creature_rank_modifier`**: PK `rank`; `health_mult`, `damage_mult`, `xp_mult`, `respawn_min_secs`, `respawn_max_secs`.

**`creature_spell`**: PK (`entry`, `slot`); `spell_id`, `trigger` (`ON_AGGRO`, `TIMER_IN_COMBAT`, `TIMER_OUT_OF_COMBAT`, `HEALTH_BELOW_PCT`, `ON_DEATH`, `ON_EVADE`, `TARGET_CASTING`), `param_min`, `param_max` (tiempos en ms o porcentaje), `chance_pct`, `target` (`CURRENT`, `RANDOM_PLAYER`, `SELF`, `LOWEST_HEALTH_ALLY`, `FARTHEST_PLAYER`), `phase_mask` (fases de jefe).

**`creature_spawn_rule`**: PK `rule_id`.
| Campo | Notas |
|---|---|
| `biome`, `region_kind`, `place_kind` | Dónde aplica (`OPEN`, `POI_RUINS`, `POI_CAVE`, `BREACH_SURROUNDINGS`…) |
| `creature_entry` | Plantilla |
| `level_offset` | +2 junto a Brechas, por ejemplo |
| `per_chunk_min`, `per_chunk_max` | Densidad por trozo |
| `pack_min`, `pack_max`, `pack_spread` | Tamaño y dispersión de la manada |
| `rare_chance_pct` | Para raras y élites raras: probabilidad de que el punto genere la rara en vez de la normal en cada reaparición |
| `respawn_secs` | NULL = por rango |
| `movement_type`, `wander_radius` | |
| `min_game_version` | |

**`creature_spawn_fixed`**: apariciones a mano en lugares diseñados: `spawn_id`, `place_template_id` (17), `creature_entry`, `x`, `y` (relativos al lugar), `facing`, `respawn_secs`, `patrol_path_id`.

**`creature_patrol_path`**: `path_id`, `point_index`, `x`, `y`, `wait_ms`. (Para fijas; las generadas patrullan por los caminos entre puntos de interés que da el generador.)

**`settlement_npc_rule`**: `settlement_kind` (`VILLAGE_SMALL`, `VILLAGE_INN`, `TOWN`), `faction`, `role` (`INNKEEPER`, `SUPPLY_VENDOR`, `REPAIR`, `CLASS_TRAINER`, `PROFESSION_TRAINER`, `BANKER`, `GUARD`), `creature_entry`, `count`.

**`breach_spawn_modifier`**: `controller` (`SEAL`, `VEIL`), `density_mult`, `elite_chance_mult`.

**`gossip_menu`**: `menu_id`, `text_key`, opciones (`option_index`, `text_key`, `action`: `OPEN_VENDOR`, `OPEN_TRAINER`, `OPEN_BANK`, `BIND_HOME`, `SPIRIT_HEAL`, `QUEST_LIST`, `CLOSE`).

**`creature_text`**: `entry`, `group`, `text_key`, `type` (`SAY`, `YELL`, `EMOTE`), `trigger` (para gritos de jefe).

Las tablas de botín (`loot_template`) son de `12-botin.md`; `npc_vendor` de `11-…`; `npc_trainer_spell` de [06](06-habilidades-talentos-y-auras.md); `profession_trainer` de `13-…`; los lugares y sus PNJ (`world_poi`) de `17-…`.

### `characters`
**`creature_respawn`**: PK (`map`, `spawn_id`); `respawn_at` (UTC), `rank`. (Estado del mundo, que el modelo de bases de datos guarda en `characters` junto al de las Brechas.)

Las instancias vivas (posición, salud, tabla de amenaza, estado de IA) son **estado en memoria** del mapa; no se guardan.

## Mensajes cliente-servidor
| Opcode | Dirección | Estado de sesión | Contenido | Validación del servidor |
|---|---|---|---|---|
| `CMSG_CREATURE_QUERY` | cliente → servidor | `in_world` | `entry` | La plantilla existe y el jugador ha recibido alguna vez una criatura con ella en esta sesión; límite 20 por segundo |
| `SMSG_CREATURE_QUERY_RESPONSE` | servidor → cliente | — | `entry`, `name_key`, `subname_key`, `type`, `family`, `rank`, `sprite_key`, `combat_radius`, `npc_flags`, `disposition` (`CREATURE_PASSIVE`, `CREATURE_DEFENSIVE`, `CREATURE_AGGRESSIVE`: ataca primero) | — (el cliente lo guarda en caché por versión de contenido) |
| `SMSG_MONSTER_MOVE` | servidor → cliente | — | `guid`, posición de salida, lista de puntos, `speed`, `start_time_ms` | — (a los que la ven; el cliente interpola por la ruta) |
| `SMSG_AI_REACTION` | servidor → cliente | — | `guid`, `reaction` (`AGGRO`, `FLEE`, `EVADE`, `CALL_HELP`) | — (para el "!" y los avisos) |
| `SMSG_CREATURE_TEXT` | servidor → cliente | — | `guid`, `text_key`, `type` | — (a los que la oyen según `14-chat.md`) |
| `CMSG_GOSSIP_HELLO` | cliente → servidor | `in_world` | `npc_guid` | R18: vivo, facción, a ≤ 4 casillas, el PNJ tiene `GOSSIP` u otro oficio, no está en combate; límite 2 por segundo |
| `SMSG_GOSSIP_MENU` | servidor → cliente | — | `npc_guid`, `text_key`, opciones disponibles para ese jugador | — |
| `CMSG_GOSSIP_SELECT_OPTION` | cliente → servidor | `in_world` | `npc_guid`, `option_index` | La opción está en el menú enviado a ese jugador; se repite R18; la acción la valida su sistema (11, 06, 10, 17, 07, 16) |
| `SMSG_GOSSIP_CLOSE` | servidor → cliente | — | `npc_guid` | — (al alejarse más de 6 casillas) |

Las ventanas de cada oficio usan los opcodes de su sistema: vendedor y reparación (11), entrenador de clase (06), maestro de profesión (13), banco (10), posadero e insignia de hogar (17), plañidera (07), misiones (16), botín del cadáver (12).

## Reglas de autoridad y anti-trampas
- **El cliente no sabe lo que no ve:** solo recibe las criaturas de su radio de visión; nunca la lista de raras de una región ni sus temporizadores.
- **Raras y jefes reiniciando trozos o el servidor:** temporizadores por `spawn_id` en memoria y en base de datos (R6, R7).
- **Arrastrar criaturas** a otros jugadores, a ciudades o a guardias: evasión por distancia al punto de inicio del combate (R11); los guardias evaden a 15 casillas.
- **Atacar desde un sitio inalcanzable** (una roca a la que la criatura no puede llegar): sin ruta, la criatura evade, se vuelve inmune y se cura; no se puede matar "gratis".
- **Robar el derecho de botín:** el derecho es del primero que hace daño o una acción hostil (05, R18); al evadir se borra, y quien provocó la evasión no lo conserva.
- **Abrir ventanas de PNJ a distancia o del otro bando:** R18 en cada petición y en cada opción del menú.
- **Bots que "farmean" un punto:** métricas de muertes por hora por personaje y por regla de aparición; avisos a los GM (`19-gm-y-moderacion.md`), nunca castigo automático.
- **Información de salud exacta:** solo para quien tiene el derecho de botín y su grupo (R17), como WoW clásico.

## Observabilidad
- `creature.rare_spawned`: `map`, `spawn_id`, `entry`, `region_id`.
- `creature.boss_killed`: `entry`, `region_id`, `duration_ms`, `participants`, `killer_group_size`.
- `creature.evade`: muestreado: `entry`, `reason` (`LEASH_DISTANCE`, `NO_PROGRESS`, `NO_PATH`), `duration_ms`.
- `boss.fight_started`: `entry`, `map`, `players`. `boss.phase`: `entry`, `phase`, `elapsed_ms`. `boss.shield` y `boss.enrage`: `entry`.
- `boss.killed` y `boss.reset`: `entry`, `map`, `duration_ms`, `players` (cuántos, nunca quiénes), `phase` y, al reiniciarse, `reason`.
- `boss.script_problem`: `script`, `where`, `problem` (lo que solo se ve con el mapa delante: una marca que falta).
- `creatures.load`, cada minuto: `total`, `awake`, `fights`, `tick_us`, `max_tick_us`.
- Contadores implementados: `creatures.awake_ticks`, `creatures.ticks`, `creatures.tick_us`, `creatures.path_searches`, `creatures.path_failures`, `creatures.path_deferred`, `creatures.casts`, `boss.fights`, `boss.kills`, `boss.resets`, `boss.phases`, `boss.zones`, `boss.zone_hits`, `boss.casts_missed`.
- `content.creature_invalid` (error al arrancar): `entry`, `problem`.
- `chunk.creatures_generated`: `map`, `chunk`, `count`, `duration_us`.
- Métricas: `creatures_active{map}`, `creatures_awake{map}`, `ai_tick_us{map}`, `pathfinding_requests_total`, `pathfinding_failures_total`, `pathfinding_budget_exhausted_total`, `evade_total{reason}`, `respawn_pending{map}`, `kills_per_hour{rule_id}` (para encontrar puntos de farmeo), histograma `time_to_kill_seconds{rank}` (compartido con 05).

## Casos de prueba
1. Generar el mismo trozo dos veces con la misma semilla: mismas apariciones, mismos `spawn_id`, posiciones y niveles.
2. Ninguna aparición generada en agua, roca, dentro de una aldea o a menos de 10 casillas de un cementerio (sobre 1.000 trozos de una semilla de prueba).
3. Lobo gris (2-8) en una región de nivel 6-10: niveles entre 6 y 8. En una región 12-16: la regla no lo usa (falla la validación si se intenta).
4. Estadísticas: lobo de nivel 5, clase `WARRIOR`, `health_mod` 1, normal: salud = base de la tabla. Élite: ×3.
5. Matar una criatura normal y descargar y recargar el trozo antes de 4 minutos: no está. Después de 4 minutos: está.
6. Matar a la Santa Compaña y reiniciar el servidor: el temporizador se conserva.
7. Jugador de pie sobre el punto de aparición: la criatura aparece 10 s después de que se vaya, o tras 3 retrasos.
8. Agresión: lobo agresivo de nivel 6 y jugador de nivel 6 a 6,0 casillas de distancia de combate y con línea de visión: ataca; a 6,1: no; detrás de un muro: no.
9. Jabalí defensivo: no ataca al acercarse; atacado, se defiende. Ciervo pasivo atacado: huye.
10. Ayuda: tres bandidos de la misma `assist_group` a 2 casillas; se ataca a uno: entran los tres. Uno a 5 casillas: no entra.
11. Huida: bandido al 14 % huye 6 s y vuelve; al 10 % no vuelve a huir.
12. Evasión por distancia: arrastrar un lobo 26 casillas desde donde empezó el combate: evade, inmune, vuelve y llega al 100 % de salud; el derecho de botín se borra.
13. Evasión por tiempo: el jugador se sube a un punto al que la criatura no llega y la ataca a distancia: sin ruta → evade.
14. Criatura que persigue rodea un muro con A\*; con más de 1.024 nodos necesarios, evade.
15. `creature_spell` con `HEALTH_BELOW_PCT 30`: se lanza una sola vez al cruzar el 30 %.
16. Jefe con una provocación y un aturdimiento: inmune al aturdimiento.
17. Abrir un vendedor a 4,0 casillas: se abre; a 4,1: rechazado. Alejarse a 6,1 con la ventana abierta: `SMSG_GOSSIP_CLOSE`.
18. Jugador del Velo intenta hablar con un vendedor del Sello: rechazado.
19. Guardia del Sello y jugador del Velo sin marca JcJ a 5 casillas: no ataca; marcado: ataca y llama a otro guardia a 7 casillas.
20. Matar a un posadero enemigo: no da experiencia ni botín; 18 registra la muerte deshonrosa.
21. Región cuya Brecha pasa al Sello: las siguientes apariciones de la región usan menos densidad; las criaturas vivas no desaparecen.
22. Trozo sin jugadores cerca: sus criaturas no consumen tiempo de IA (`creatures_awake` baja).
23. `CMSG_CREATURE_QUERY` de una plantilla que el jugador nunca ha visto: rechazada.
24. Cadáver despojado sin desuello: desaparece al minuto; sin despojar: a los 5 minutos.

## Implementación v0.1 (decisiones tomadas al implementar)

Código en `server/src/game/systems/s08_creatures/`, datos en `server/data/s08_creatures/`, documento ODD en `odd/tasks/sistema-08-criaturas.md`.

- **Criaturas de las zonas del 1 al 60** en `creature_templates/zonas.json` (ids 2000 + 20 × orden de la zona, ver `tools/content/zones.py`): 7 por zona de nivel (5 normales, una élite y una rara con nombre) y 6 por zona inicial, con el campo `spells` del contrato de `odd/tasks/juego-completo.md`. Los puestos +17 y +18 de cada zona son sus mercaderes (equipo y provisiones). Dónde y cuántas, en `zone_spawns.json`.
- **Animales de las capitales:** ratas, cuervos, liebres y cabras (13, 14, 15 y 2520), en las filas de `zone_spawns.json` de las zonas 11-18. Son `CRITTER`: huyen, no dan experiencia ni botín. Faltan dibujos de gato, gallina y perro doméstico.
- **Varios archivos por tabla:** el servidor junta cada JSON con los de la carpeta que se llama igual (`creature_templates.json` + `creature_templates/*.json`). Vale para criaturas, objetos y sus textos, vendedores, recetas, nodos y textos de hechizos.
- **Datos en JSON**, no en tablas `world`: `creature_templates.json`, `creature_ranks.json`, `creature_damage.json` (daño por nivel, interpolado), `gossip_menus.json` (+ textos en `gossip_texts.es-ES.json`) y `creature_spawns.json`. La salud, el maná y la armadura por nivel y rango los calcula el 03 (`IUnitStats::init_creature`); aquí solo el daño, la experiencia por rango y la reaparición.
- **Referencias que se validan al arrancar (R1):** el `trainer_id` contra `s06_spells/trainers.json` y el `gossip_menu_id` contra los menús propios. Las demás (vendedor, botín, oficios) las comprueba por ahora un test con los datos reales (`server/tests/test_content_references.cpp`), no el arranque.
- **Cormac el Curtidor (116)** tiene plantilla pero no aparece: su oficio, Marroquinería, es de la v0.2 (13).
- **Apariciones ancladas a lugares y zonas del 22**: las fijas (`fixed`, decisión 20) ponen un PNJ en su sitio; las reglas (`rules`) siembran grupos y manadas entre `min_distance` y `radius` casillas del ancla. El ancla es una de estas:
  - `{"place": "city_human", "mark": "bank"}`: la marca de un lugar (sin `mark`, su centro).
  - `{"poi": "TOWN", "faction": "SEAL", "mark": "inn"}`: esa marca en todos los lugares del tipo.
  - `{"zone": 20, "regions": [148]}`: solo en `rules`, repartida por las regiones de la zona (o por esas) con `density` grupos por cada 10 000 casillas.
  - `{"map": 0, "x": 10, "y": 10}`.
- **Buzones (11):** la criatura 131, con la marca `MAILBOX`, en la marca `mailbox` de capitales, pueblos y poblados iniciales. `tools/world/plan.py` pone esa marca donde la planta dibuja el objeto buzón, y `places.py` no deja escribir una de esas plantas sin él. Como la plañidera, no se puede atacar (05).
- Las reglas no caen dentro de un lugar ni a menos de 6 casillas de él, salvo las ancladas a ese lugar. Un ancla que no existe sale en el log como error (`creature.anchor_missing`, métrica `creature_anchor_missing_total`). Con `own_ground`, solo caen donde su pueblo inicial es el más cercano: el humano y el élfico están a 93 casillas, y sin esto las criaturas fuertes de uno viven junto al otro y las poblaciones se suman. Lo que cae en el mar o en terreno ajeno se pierde, para que la densidad sea pareja; `attempts` da más intentos a lo que no se puede perder (élites y raros). Con `start_clearance`, no caen a menos de esas casillas de ningún pueblo inicial: la provincia de al lado puede ser de quince niveles más. `spawn_id` = hash(semilla del mundo, mapa, regla o índice fijo, punto de interés, grupo, miembro): lo nuevo se añade al final de la lista. Se generan en el primer tic, tras leer `creature_respawn`.
- Un ancla por tipo de lugar puede llevar `faction`: `SEAL`, `VEIL` o `NONE` (los puestos y puertos que no son de nadie).
- En los puertos (`PORT`) hay posada, tienda, posta, buzón, dos guardias neutrales y el capitán de cada barco, con quien se habla para embarcar (ver `17-mundo-zonas-y-viaje.md`).
- **Provincias vecinas:** las criaturas de una provincia no caen a menos de 45 casillas de un sitio (`poi_*`) de otra cinco niveles o más por debajo: quien va allí por una misión no encuentra en la puerta a las de la provincia fuerte.
- **Cementerios:** las reglas dejan 24 casillas libres alrededor, más de las 10 de R3: una criatura mucho más fuerte ve a 12 y además merodea unas 6; con 10, quien resucitaba moría otra vez.
- **Nivel por región:** `[nivel de la región, +3] + level_offset` cruzado con el rango de la plantilla; si no cruzan, se usa el de la plantilla (la validación estricta de R4 llegará con las regiones del 17).
- **Rodear obstáculos (R10):** en línea recta mientras se pueda; si algo la corta, A\* por casillas (`pathfinder.*`) en una ventana de 97 x 97, sin cortar esquinas. Mira el camino otra vez cada 300 ms. Está acotado en casillas, no en milisegundos (R24): 1.024 por búsqueda (`Creatures.PathMaxNodes`) y 6.000 por tic entre todas (`Creatures.PathNodesPerTick`); la que no cabe espera al tic siguiente. Si no hay camino, evade (`NO_PATH`); un jefe con guion y sus invocados esperan antes 10 s. La vuelta a casa, si no hay camino, recoloca a la criatura en su punto. El merodeo y la huida usan el mismo buscador. **Merodeo:** no elige un punto dentro de un muro ni del agua, y si el rodeo la sacaría de su zona (`wander_radius` + 2) piensa otro. **Huida:** recto si hay sitio; si no, hacia un lado, cada vez más; si no hay ninguno libre, rodeando. Lo piensa otra vez cada 1,5 s. Dormida no busca nada.
- **Patrullas:** `patrol` en una aparición fija: `{"mode": "LOOP" | "PING_PONG", "points": [...]}`. Cada punto es `dx`, `dy` desde el ancla, o `mark` (con `place` si es de otro lugar, y `dx`, `dy` de desplazamiento), más `wait_ms`. Una marca que no existe se salta y se apunta `creature.patrol_mark_missing`. Tras un combate sigue por donde iba. Con `ICreatures::spawn_at` va en `SpawnRequest::patrol`.
- **Habilidades (R14):** en la plantilla, no en una tabla `creature_spell`: `spells`, `preferred_range`, `keep_distance` y `stationary`. Lanza el primero que esté listo, a través de `ISpells::cast`: barra visible, interrumpible. Con hechizos a distancia pelea desde `preferred_range` y con el objetivo a la vista. Quieta y sin golpear mientras lanza.
- **Guiones de jefe:** `script` en la plantilla. Fases, temporizadores y acciones como datos. El formato entero está en [`server/data/s08_creatures/scripts/README.md`](../../server/data/s08_creatures/scripts/README.md). Un guion mal escrito impide arrancar y dice qué y dónde. La pelea acaba si no queda nadie en la arena, no por distancia ni por falta de progreso, y al acabar se limpia todo lo que hizo.
- **Inmunidad a los controles (R16):** `immune_to` en `creature_ranks.json` (los jefes, todos; el resto, ninguno) y en la plantilla, que manda sobre el rango. Un código mal escrito impide arrancar. El 08 solo contesta `ICreatures::immune_mechanics`; quien decide es el 06.
- **Áreas avisadas:** `SMSG_GROUND_ZONE`, `SMSG_GROUND_ZONE_REMOVED` y `SMSG_ENCOUNTER` (contrato en `shared/protocol/opcodes/08-creatures.json`). El golpe cuenta la posición del centro de cada jugador al acabar el aviso. Quien se acerca con el área puesta la recibe con el tiempo que le queda. Una banda (`GROUND_LINE`) empieza en `x`, `y` y va hacia `angle`. Un área que dura hasta el final de la pelea se manda con una hora y se quita con `SMSG_GROUND_ZONE_REMOVED`; una que acaba sola no avisa. Quien vuelve a su cuerpo en mitad de la pelea recibe otra vez `SMSG_ENCOUNTER` con el inicio, la fase y el tiempo.
- **Empujar no es teletransportar:** usa `IMovement::carry` (21).
- **Apariciones a petición:** `spawn_at` (nivel, multiplicadores de salud y daño, grupo y patrulla), `despawn_map` e `in_combat`. El multiplicador de daño vale para golpes, hechizos y áreas.
- **Dormidas (R25):** el tic solo visita a las despiertas. Una vez por segundo se despierta a las que tienen un jugador a `Creatures.SleepRadius`; también las despierta un golpe. Una que patrulla se para si no la ve nadie. Las reapariciones van en una cola por hora.
- **Agua:** las criaturas aparecen y pasean solo por tierra seca (`ITerrain::is_dry_land`); perseguir, huir y volver a casa sí cruzan el agua que se vadea. Los PNJ fijos van a la casilla más cercana a su sitio a la que se llega andando desde el ancla.
- **Sitio libre para los PNJ fijos:** ninguno queda a menos de 3 casillas de un punto de inicio ni a menos de 2 de otro PNJ fijo (entre centros). Si su sitio no cumple, va a la casilla más cercana que sí. Si no hay ninguna a 16 casillas, se queda en la más cercana y se apunta `creature.npc_crowded` (`entry`, `poi_id`).
- **El ataque cuerpo a cuerpo lo hace el 05:** la IA llama a `ICombat::start_attack` al llegar al alcance y el 05 usa `ICreatures::attack_info`. La amenaza es la de `ICombat`; al evadir se llama a `clear_threat`.
- **Guardias:** atacan a criaturas `HOSTILE` y a jugadores del otro bando a los que el 05 deja atacar (`can_attack`, que incluye la marca JcJ) a 10 casillas.
- **Fin de la huida de una pasiva:** huye hasta pasar 6 s sin recibir daño. Entonces se borran su tabla de amenaza y el derecho de botín, y los dos salen de combate según el 05 (R19). No evade: no es inmune y se la puede volver a cazar. Si no pasea (`IDLE`), vuelve corriendo a su punto, aunque no haya nadie cerca; si el camino está bloqueado, se recoloca en él.
- **La plañidera no es atacable:** el 05 (`can_attack`) rechaza a cualquier atacante si el objetivo tiene `SPIRIT_HEALER`, así que nunca sale de su cementerio.
- **Ataques sin daño:** un golpe fallado, una provocación o un hechizo hostil que no hace daño (raíz, miedo, interrupción…) solo suman amenaza y dan el derecho de botín (05, R18), sin `DamageDealt`. Una criatura quieta con alguien vivo en su tabla reacciona como si la hubiera golpeado: la pasiva huye y las demás pelean. Al llegar a casa tras evadir, la tabla se borra otra vez.
- **Controles (06, R16):** la IA consulta `ISpells::control_flags`. Aturdida, dormida, incapacitada o con miedo, una criatura no hace nada (con miedo la mueve el 06); inmovilizada no anda, pero pega a quien tenga a alcance. Ese tiempo no cuenta para evadir por falta de progreso, y una pasiva huye 6 s cuando queda libre. Si una inmovilizada evade, pierde la raíz y vuelve a casa; si se queda sin objetivo sin poder actuar, evade al recuperarse.
- **Inmunidad al evadir:** la aplican el 05 (golpes, daño y amenaza) y el 06 (hechizos y auras) con `ICreatures::is_evading`; el 06 le quita las auras dañinas al oír `CreatureEvaded`. Un guardia deja de pelear con una criatura que evade.
- **Gossip:** las opciones salen de `npc_flags` (una por oficio, `REPAIR` va dentro del vendedor) y del `gossip_menu`; al elegir una, el 08 publica `GossipOptionSelected` y el sistema dueño abre su ventana. Los que tienen ventana propia comprueban R18 con `ICreatures::can_interact`. Rechazos con `SMSG_GOSSIP_FAILED`.
- **Fuera de la v0.1 implementada:** `creature_text` (los gritos de jefe van en su guion), `SMSG_MONSTER_MOVE` (el 21 difunde el movimiento), `settlement_npc_rule`, `breach_spawn_modifier`, `school_immune_mask` y el límite de `CMSG_CREATURE_QUERY` a plantillas ya vistas.

## Preguntas abiertas
1. **Alcance de interacción con PNJ:** 10 y 11 usan 4 casillas; 16 y 17 usan 3. Se propone **4 para todos** (con movimiento libre, 3 resulta justo). ¿Se unifica?
2. **Densidad del mundo:** ¿cuántas criaturas por trozo de 64 × 64? Se propone 12-20 en campo abierto. Afecta al coste del servidor y al ritmo de experiencia (04).
3. **Jefes del mundo:** ¿uno por región en disputa que reaparece cada ciclo de campana (y quizá influye en la batalla), o jefes solo como contenido de exploración?
4. **Ciclo de día y noche:** la Santa Compaña "de noche" pide un reloj del mundo. ¿Lo hay en la v0.1 o se deja como punto de interés sin horario?
5. **Robo de bolsillos del pícaro** (`pickpocket_loot_id`): ¿entra en la v0.2?
6. **Nombres del contenido de muestra** (folclore gallego y asturiano): ¿se aceptan o se prefieren criaturas del folclore de cada raza (nórdico, irlandés, anglosajón)?

## Fuentes
- [AzerothCore wiki: `creature_template`](https://www.azerothcore.org/wiki/creature_template)
- [AzerothCore wiki: `creature` (apariciones)](https://www.azerothcore.org/wiki/creature)
- [AzerothCore wiki: `creature_classlevelstats`](https://azerothcore.org/wiki/creature_classlevelstats)
- [TrinityCore wiki: `creature_classlevelstats`](https://trinitycore.atlassian.net/wiki/spaces/tc/pages/2129999/creature_classlevelstats)
- [AzerothCore wiki: `smart_scripts` (SmartAI)](https://www.azerothcore.org/wiki/smart_scripts)
- [AzerothCore wiki: `loot_template`](https://www.azerothcore.org/wiki/loot_template)
- [Warcraft Wiki: Aggro radius](https://warcraft.wiki.gg/wiki/Aggro_radius)
- [Warcraft Wiki: Leash](https://warcraft.wiki.gg/wiki/leash)
- [Allakhazam: Evade](https://wow.allakhazam.com/wiki/Evade_(WoW))
- [Warcraft Tavern: comportamiento del leash en Classic](https://warcrafttavern.com/wow-classic/guides/leash-behavior)
- [Warcraft Wiki: Mob experience (élites)](https://warcraft.wiki.gg/wiki/Mob_experience)
