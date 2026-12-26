# Brechas y JcJ

> **Estado:** implementado (v0.1). · **Versión del juego:** v0.1 (ciclo de 6 horas, elegir atacar o defender, resolución en lote con semilla, cambio de dueño, recompensas, crónica con plantillas, honor básico) / v0.2 (rangos de JcJ por temporada) / v0.3 (crónica con IA) · **Depende de:** personajes (`02-personajes.md`), atributos (`03-atributos-y-recursos.md`), experiencia (`04-experiencia-y-niveles.md`: experiencia de batalla), combate y JcJ en el mundo (`05-combate.md`), equipo (`10-inventario-y-equipo.md`: resumen de equipo), botín (`12-botin.md`: recompensas de batalla), profesiones (`13-profesiones-y-fabricacion.md`: suministros), social (`15-social-grupos-y-hermandades.md`), misiones (`16-misiones-y-reputacion.md`: encargos y preparación), mundo (`17-mundo-zonas-y-viaje.md`), clasificaciones (`20-progresion-extra.md`)

## Qué es
El corazón del juego. Las **Brechas** son rasgaduras del Velo repartidas por la frontera entre el Sello y el Velo. Cada 6 horas suena la **campana**: el servidor resuelve a la vez todas las batallas con lo que cada jugador eligió antes (atacar una Brecha enemiga o defender una propia), con su clase, su equipo, sus suministros y un poco de azar con semilla. Las Brechas con más ataque que defensa **cambian de bando**. Todos los participantes ganan experiencia, honor y botín (más el bando ganador), y se publica la **crónica** de la batalla. Además, este documento fija el **honor**, los **rangos de JcJ** y las reglas de honor del **JcJ en el mundo abierto**.

## Cómo lo hace WoW (y sus emuladores)
WoW no tiene batallas en lote: sus campos de batalla son partidas en tiempo real. Lo que sí aprendemos:
- **Objetivos que cambian de dueño:** en los campos de batalla y en las zonas JcJ del mundo hay torres, minas y cementerios que pasan de una facción a otra; el cementerio cambia con el objetivo y la facción que lo controla recibe un beneficio en la zona.
- **Sistema de honor clásico (antes de 2.0):** matar a un jugador enemigo de nivel suficiente (no «gris») es una **muerte honorable** y da puntos de contribución. Matar al mismo jugador varias veces en 24 horas da cada vez menos (en la versión clásica relanzada: 100 %, 75 %, 50 %, 25 % y 0 % a partir de la quinta). Matar a civiles PNJ de la otra facción es una **muerte deshonrosa** y resta progreso. Hay **14 rangos** con título propio para cada facción, que se recalculan cada semana según tu puesto entre los jugadores del reino; con menos de 15 muertes honorables en la semana, cuentas como 0. Los títulos se pierden si bajas de rango, pero los objetos comprados se conservan.
- **Tablas:** el personaje guarda `totalHonorPoints`, `totalKills`, `todayKills` y `yesterdayKills` en `characters`; los títulos ganados en `knownTitles` y el elegido en `chosenTitle`.
- **JcJ en el mundo:** voluntario con bandera salvo en territorio enemigo y zonas en disputa (ya recogido en `05-combate.md`).

> Solo para aprender: no se copia código de los emuladores (GPL/AGPL).

## Decisiones para Tierras Fantasma
**Distancias:** el movimiento es libre (decisión del 2026-12-08); las distancias se miden entre las posiciones continuas que simula el servidor, con la casilla de 32 × 32 px como unidad.

1. **La batalla es un trabajo programado, no tiempo real** (`multijugador.md`). No hace falta estar conectado a la hora de la campana (`02-personajes.md`): la elección se guarda.
2. **Ciclo con estados:** `open` (se elige) → `locked` (5 minutos antes de la campana ya no se puede cambiar) → `resolving` → `published`. Horario por configuración: **00:00, 06:00, 12:00 y 18:00, hora de Madrid** (decidido el 2026-12-08; la primera del día es la de medianoche).
3. **Una elección por personaje y ciclo**: una Brecha y un lado (atacar una enemiga del frente o defender una propia). El druida elige además su modo (ataque o defensa), como dice `idea.md`.
4. **Fórmula con enteros y versionada.** Todo se calcula con aritmética entera (puntos fijos en milésimas), nunca con coma flotante, para que la repetición dé exactamente lo mismo en cualquier máquina. La fórmula y el generador de azar tienen número de versión que se guarda con cada batalla.
5. **Azar reproducible:** semilla `H(semilla_del_mundo, battle_id, brecha_id)` con un generador propio pequeño y documentado (por ejemplo, de la familia PCG o xoshiro, escrito por nosotros). Se guardan la foto de las entradas y la semilla: cualquier batalla se puede volver a ejecutar para investigar un fallo o comprobar que no hubo trampa.
6. **Topes para que las horas no decidan:** el aporte de cada participante tiene rendimientos decrecientes según el poder del personaje, los suministros tienen tope (+20 %, `13-profesiones-y-fabricacion.md`), la preparación de los encargos tiene tope (+10 %, `16-misiones-y-reputacion.md`), y el azar es pequeño (±10 %).
7. **Cambio de dueño:** si el ataque final supera la defensa final, la Brecha cambia de bando. **Empate: se queda el defensor.** El cementerio de la Brecha cambia con ella (`17-mundo-zonas-y-viaje.md`).
8. **Efecto de controlar una Brecha** (`idea.md`): si es del Sello, la cierra y la región se vuelve más segura (menos criaturas hostiles y de menor rango); si es del Velo, la ensancha y su gente es más fuerte en la región (bonus pequeño a recolección y experiencia de criaturas allí). Valores en datos.
9. **Recompensas:** experiencia (fórmula de `04-experiencia-y-niveles.md`), botín por correo del sistema (`12-botin.md`), honor y reputación con la facción grande. El bando ganador de cada Brecha recibe más.
10. **Crónica:** en la v0.1 se genera con **plantillas** de frases en español con sabor medieval y los datos de la batalla. En la v0.3, la escribe un cronista con IA (vídeo 12) tratando los nombres de jugadores como datos, nunca como instrucciones.
11. **Honor y rangos (v0.2):** honor por batallas y por muertes honorables en el mundo, con rendimientos decrecientes; **8 rangos por temporada** con títulos propios de cada facción. Los rangos dan títulos y aspecto, **nunca poder**.
12. **Cambio de bando del jugador: no.** Un personaje no puede pasar del Sello al Velo. Si una misma cuenta puede tener personajes en las dos facciones es una pregunta abierta de `02-personajes.md`; aquí se añaden las consecuencias para las batallas.
13. **Fuera:** campos de batalla en tiempo real, arenas, asedios jugados en directo, apuestas.

### Fórmula de la batalla (versión 1, propuesta)
Para cada Brecha `b`, con `A` los atacantes y `D` los defensores:

1. **Poder de cada participante** `p = poder_base(nivel) + poder_equipo(resumen de equipo)`, leído del servidor en la foto.
2. **Aporte con rendimiento decreciente:** `aporte = p × 1000 / (1000 + p × k_dr)` (en milésimas), para que un personaje muy equipado valga más, pero no diez veces más.
3. **Modificadores** (en milésimas, en este orden, todos en datos):
   - Clase: Guerrero +ataque; Paladín +defensa y menos bajas; Cazador +ataque; Pícaro resta defensa enemiga antes de sumar; Sacerdote menos bajas y más experiencia para su bando; Chamán tótems: +defensa plana; Mago +ataque por cada 5 defensores; Brujo debilita la Brecha durante varios ciclos (marca guardada en el estado de la Brecha); Druida según su modo; Monje ataque y defensa medios y nunca «cae».
   - Raza: Enanos +5 % defensa, Orcos +5 % ataque, No muertos +5 % resistencia a bajas.
4. **Suma por lado** más suministros (tope +20 %) más preparación de encargos (tope +10 %) más la **defensa propia de la Brecha** (fortificación base, en datos según su categoría) más la debilitación de brujos activa.
5. **Azar:** `A_final = A × (1000 + r_a) / 1000`, `D_final = D × (1000 + r_d) / 1000`, con `r_a`, `r_d` en [-100, +100] sacados del generador con la semilla de la Brecha.
6. **Resultado:** `A_final > D_final` → cambia de bando. Si no hay atacantes, no hay batalla en esa Brecha (la defensa no gana nada salvo la experiencia de participación mínima).
7. **Bajas:** cada participante tiene una probabilidad de «caer» que depende de la relación entre fuerzas, reducida por paladines, sacerdotes y la raza no muerta. Caer reduce sus recompensas a la mitad. No hay muerte real ni pérdida de objetos.

Los números concretos se ajustan con los datos de cada batalla (`idea.md`). La fórmula queda escrita en una tabla de constantes con versión.

### Rangos de JcJ por temporada (propuesta)
| Rango | Honor de temporada | Sello | Velo |
|---|---|---|---|
| 1 | 500 | Escudero | Desatado |
| 2 | 1 500 | Hombre de armas | Remero libre |
| 3 | 3 500 | Sargento | Guardián del Velo |
| 4 | 7 000 | Alférez | Jurado de la Orilla |
| 5 | 12 000 | Capitán | Portador de la niebla |
| 6 | 20 000 | Condestable | Señor de la rasgadura |
| 7 | 32 000 | Mariscal del Sello | Heraldo del Otro Mundo |
| 8 | 50 000 | Guardián del Concilio | Voz del Juramento |

Umbrales fijos (no por puesto relativo como en el WoW clásico, que obligaba a jugar sin parar). Títulos inspirados en el lore (Concilio de las Brumas, Juramento de la Orilla).

### Decisiones de implementación (v0.1, 2026-12-08)
Código en `server/src/game/systems/s18_breaches/`, datos en `server/data/s18_breaches/`, tablas en `server/sql/characters/18_001_breaches.sql`, opcodes en `shared/protocol/opcodes/18-breaches.json` y documento de trabajo en `odd/tasks/sistema-18-brechas.md`.
- **Zona horaria:** reglas de la UE escritas a mano (invierno +60 min; verano +60 más entre el último domingo de marzo y el de octubre a la 01:00 UTC), sin la tzdb del sistema, para que cualquier máquina calcule el mismo instante. Configurable en `s18_breaches.conf.dist` (`Breaches.BellHours`, `Breaches.UtcOffsetMinutes`, `Breaches.EuSummerTime`).
- **Azar (rng_version 1):** SplitMix64 para mezclar la semilla y PCG32 para los números. **Fórmula v1** en `formula_v1.json`; un test dorado falla si cambia sin subir de versión (caso 19).
- **Los seis suministros** (`supplies.json`, objetos 18001 a 18006): de momento solo se consiguen el aceite de asedio y el ungüento de corteza, con Alquimia. La empalizada, las vendas y los dos estandartes existen como objetos, pero nada los da todavía: esperan a las recetas de sus oficios.
- **Suministros por `item_id`** (el contrato de inventario trabaja por plantilla): al elegir salen de la bolsa (`remove_item`), así no se pueden vender ni comerciar; vuelven al anular o si la Brecha no tiene atacantes (a los desconectados, al volver).
- **Foto y resolución** son trabajos del DbWorker de `characters` (su propio hilo). El paso a `locked` ocurre antes en el hilo del mundo: una elección procesada en el mismo tick, antes del cambio, entra entera en la foto; cualquier otra posterior recibe `locked`.
- **Debilitación de brujo:** no se acumula (vale la mayor), dura 3 ciclos y se borra si la Brecha cambia de dueño (pregunta abierta 10).
- **Brecha sin atacantes:** sus defensores solo reciben la experiencia de perder (0,05); ni honor ni botín, y sus suministros vuelven.
- **Druida:** la clase que debe elegir modo se deduce de los datos (tiene efectos con `mode`); a las demás se les ignora el modo.
- **Protocolo:** `CMSG_BATTLE_CANCEL_CHOICE` (en vez de `CMSG_BATTLE_CANCEL`), `CMSG_BATTLE_CHRONICLE` con `battle_id` 0 = la última (en vez de `CMSG_BATTLE_CHRONICLE_QUERY`) y el crédito de muerte (`SMSG_PVP_CREDIT`) va dentro de `SMSG_HONOR_UPDATE`. `CMSG_PVP_INFO_QUERY` y `SMSG_PVP_INFO` quedan para la v0.2 con los rangos.
- **Pendiente (fuera de la v0.1 o sin contrato todavía):** R11 (baneados en el bloqueo), R13 (propuestas de grupo), R29 (reputación), R32 filtro de nombres, R25 comando de GM (la repetición existe en `IBreaches::replay_battle`; falta registrarla en 19), preparación de encargos (16), efectos de controlar una Brecha en la región (17 y 08), un banco cronometrado de R23 y la regla de una facción por cuenta.

## Requisitos

**Ciclo**
R1. El servidor crea un ciclo (`battle_id`) para cada campana programada. Las horas vienen de configuración y se interpretan en la zona horaria configurada (por defecto `Europe/Madrid`), con los cambios de horario de verano bien resueltos.
R2. La hora de la campana la decide solo el servidor. El cliente recibe la hora en UTC y la cuenta atrás; nunca la envía.
R3. Estados: `open` desde que termina la batalla anterior hasta 5 minutos antes de la campana (configurable); `locked` hasta la campana; `resolving` mientras corre el trabajo; `published` al terminar.
R4. Avisos a todos los conectados con `SMSG_BATTLE_BELL_WARNING` a 30, 15 y 5 minutos y por el canal de Defensa (`14-chat.md`).

**Elegir**
R5. Un personaje de nivel 10 o más (configurable) puede elegir una Brecha y un lado mientras el ciclo está `open`. Puede cambiar o anular su elección sin límite mientras siga `open` (con un ritmo máximo de 1 cambio cada 10 s).
R6. **Defender:** solo Brechas que controla su facción. **Atacar:** solo Brechas enemigas **del frente**: las que están en una región en disputa contigua a una región de su facción o a una Brecha que controla su facción.
R7. Solo se puede elegir una Brecha cuya región el personaje haya descubierto (`17-mundo-zonas-y-viaje.md`).
R8. El druida debe indicar su modo (`attack` o `defense`) al elegir; los demás no.
R9. **Suministros:** al elegir, el personaje puede aportar suministros de su inventario (`13-profesiones-y-fabricacion.md`): como mucho uno de cada grupo, válidos para su facción y su lado. Quedan bloqueados hasta la campana; si anula la elección mientras está `open`, vuelven al inventario. Se consumen en la transacción de la batalla.
R10. La elección y los suministros se guardan en `characters` al momento (no en el guardado periódico), para que un reinicio no los pierda.
R11. Un personaje borrado pierde su elección (`02-personajes.md`); un personaje baneado o suspendido en el momento del bloqueo queda fuera de la batalla y sus suministros vuelven al inventario.
R12. **Información antes de la campana:** cada jugador ve, de las Brechas de su frente, el dueño, la categoría y una estimación cualitativa de su propio bando (`pocos`, `bastantes`, `muchos`). Nunca ve números del bando enemigo, salvo con el suministro «Mapa de la Brecha» de Escribanía, que da una estimación con un error del ±25 %.
R13. **Grupo:** el líder puede proponer a su grupo una Brecha y un lado (`15-social-grupos-y-hermandades.md`); cada miembro recibe la propuesta y la acepta o no con su propia elección.

**Resolver**
R14. Al pasar a `locked`, el servidor hace una **foto** de las entradas: por participante, Brecha, lado, modo, nivel, clase, raza, poder del resumen de equipo (`10-inventario-y-equipo.md`), suministros; por Brecha, dueño, categoría, fortificación, debilitaciones activas y preparación acumulada. La foto se guarda en la base de datos antes de la campana.
R15. A la hora de la campana, el trabajo resuelve todas las Brechas con la foto, la versión de la fórmula y la semilla de cada Brecha, en un hilo aparte que no bloquea el tick de los mapas.
R16. Toda la aritmética de la resolución es entera; la misma foto, versión y semilla producen siempre el mismo resultado bit a bit.
R17. El resultado completo (totales, tiradas, dueño anterior y nuevo, bajas, recompensas, consumo de suministros, cambio de cementerio, experiencia, honor, reputación y correo del sistema con el botín) se guarda en **una sola transacción**.
R18. El trabajo es **idempotente**: si se cae a mitad, al volver a ejecutarlo con el mismo `battle_id` produce el mismo resultado y no entrega nada dos veces (claves únicas de `battle_reward` de `12-botin.md`).
R19. Una Brecha sin atacantes conserva su dueño. Una Brecha sin defensores se defiende solo con su fortificación.
R20. Si `A_final > D_final`, la Brecha cambia de dueño; en empate, se queda el defensor.
R21. Una Brecha que acaba de cambiar de dueño tiene **un ciclo de gracia** con +25 % de fortificación (configurable), para que no cambie de bando en todas las campanas.
R22. Las debilitaciones de brujo duran los ciclos indicados en datos y se guardan en el estado de la Brecha.
R23. Tiempo objetivo: resolver 200 Brechas con 5 000 participantes en menos de 5 segundos en el servidor de referencia (se mide en un banco de pruebas).
R24. Al terminar, el servidor envía `SMSG_BATTLE_RESULT` a todos los conectados (resumen) y a cada participante conectado su resultado personal; los desconectados lo ven al entrar.
R25. **Repetición:** un comando de administrador vuelve a ejecutar una batalla guardada con su foto, versión y semilla, sin escribir nada, y compara el resultado con el guardado. Cualquier diferencia es un error grave y se registra.

**Recompensas**
R26. Experiencia según `04-experiencia-y-niveles.md` (0,08 o 0,05 de la experiencia del nivel según gane o pierda su bando en esa Brecha), reducida a la mitad si «cayó».
R27. Botín según `battle_reward_template` de `12-botin.md` (bando, resultado, papel, categoría), por correo del sistema.
R28. Honor: una cantidad base por participar, multiplicada si su bando ganó esa Brecha y si la Brecha cambió de dueño. Valores en datos.
R29. Reputación con la facción grande (Sello o Velo) por participar (`16-misiones-y-reputacion.md`).
R30. **Participación mínima:** solo reciben recompensas los personajes que estuvieron conectados al menos 10 minutos en las 24 horas anteriores a la campana (configurable), para que las cuentas abandonadas o los bots que solo eligen no cobren.

**Crónica**
R31. Tras cada batalla se genera una crónica en español con: hora, Brechas que cambiaron de dueño, la batalla más reñida, participación por facción y hechos destacados (por ejemplo, la Brecha mejor defendida). En la v0.1, con plantillas de frases en datos y elección de frases con la semilla de la batalla.
R32. La crónica no incluye nombres de personajes salvo los que han activado «aparecer en la crónica» en sus opciones (por defecto, desactivado). Los nombres que aparecen pasan por el filtro de nombres.
R33. La crónica se guarda con la batalla y se puede pedir desde el juego (`CMSG_BATTLE_CHRONICLE_QUERY`) para las últimas 28 batallas.
R34. (v0.3) Si la escribe un modelo de IA, recibe solo los datos estructurados de la batalla, los nombres van marcados como datos, el texto resultante pasa el filtro del chat y, si falla la IA, se usa la crónica de plantillas.

**Honor y rangos (v0.2)**
R35. Cada personaje acumula honor de temporada y honor total. El honor de temporada se pone a cero al empezar una temporada (`20-progresion-extra.md`).
R36. El rango de JcJ de la temporada se calcula con los umbrales de `world.pvp_rank`. El rango más alto alcanzado en cada temporada queda guardado; su título se conserva para siempre.
R37. Los rangos solo dan títulos y aspecto (tabardos, estandartes), nunca atributos.

**JcJ en el mundo abierto (honor)**
R38. Quién puede atacar a quién lo define `05-combate.md` (zonas, bandera, nivel de novato). Este documento solo define el honor.
R39. Una muerte de jugador es **honorable** si la víctima es de la otra facción y su nivel no es gris para el que la mata (regla de nivel gris de `04-experiencia-y-niveles.md`). El honor se reparte entre el grupo del que la mata que estuvo a 40 casillas o menos.
R40. **Rendimientos decrecientes por víctima:** matar a la misma víctima en las últimas 24 horas da 100 %, 75 %, 50 %, 25 % y, desde la quinta vez, 0 % del honor.
R41. Una víctima que acaba de resucitar (en sus 60 primeros segundos) no da honor.
R42. Matar a un PNJ civil de la otra facción (marcado como civil en datos) es una **muerte deshonrosa**: resta honor de temporada (cantidad en datos) y nunca da honor.
R43. Un personaje solo puede recibir honor por muertes en el mundo de como mucho 50 víctimas distintas al día (configurable).
R44. **Intercambio de muertes:** si dos cuentas se matan entre sí repetidamente (más de 10 veces en 24 horas entre los mismos dos personajes), el servidor deja de dar honor entre ellos y crea una alerta de moderación.

## Datos

### `world` (contenido y configuración)
**`brecha_category`**: (`id`, `name_key`, `base_fortification`, `reward_tier`, `effect_seal_ref`, `effect_veil_ref`).
**`battle_formula_constant`**: (`formula_version`, `key`, `value_milli`): `k_dr`, modificadores de clase y raza, topes, rango de azar (100), gracia (250), probabilidad de baja…
**`battle_class_effect`**: (`formula_version`, `class_id`, `effect` `attack_pct|defense_pct|enemy_defense_pct|flat_defense|casualty_reduction|xp_bonus|multi_cycle_debuff|never_falls`, `value_milli`, `duration_cycles`).
**`chronicle_phrase`**: (`id`, `situation` `flip|hold|close_call|no_attack|big_turnout`, `side`, `text_key`, `weight`).
**`pvp_rank`**: (`rank`, `honor_required`, `title_seal_id`, `title_veil_id`).
**`honor_config`**: `participation_base`, `win_mult`, `flip_mult`, `dr_steps` (100, 75, 50, 25, 0), `dishonor_penalty`, `daily_victims_cap`, `res_grace_s` (60), `kill_trade_threshold` (10).

### `characters` (estado)
**`brecha`** (estado vivo de cada Brecha; la posición la da el generador)
| Campo | Tipo | Notas |
|---|---|---|
| `brecha_id` | u32 PK | Estable para (semilla, versión) |
| `region_id` | u32 | la provincia del mapa donde está la Brecha; sale siempre del contenido (`brechas.json`), no de la base de datos |
| `category_id` | u16 | |
| `owner_side` | enum | `seal`, `veil` |
| `owned_since_battle` | u32 | |
| `grace_until_battle` | u32 | R21 |
| `debuff_value_milli` | i32 | Debilitación de brujos activa |
| `debuff_until_battle` | u32 | |

**`battle_cycle`**
| Campo | Tipo | Notas |
|---|---|---|
| `battle_id` | u32 PK | |
| `bell_at` | timestamp UTC | |
| `status` | enum | `open`, `locked`, `resolving`, `published`, `failed` |
| `formula_version` | u16 | |
| `rng_version` | u16 | |
| `world_seed_hash` | binario | Para comprobar que es la misma semilla |
| `locked_at`, `resolved_at` | timestamp | |
| `duration_ms` | u32 | |

**`battle_choice`**: (`battle_id`, `character_guid` PK compuesta, `brecha_id`, `side` `attack|defense`, `druid_mode`, `chosen_at`, `updated_at`).
**`battle_supply`**: (`battle_id`, `character_guid`, `item_guid`, `supply_group`, `battle_effect_id`, `status` `locked|consumed|returned`).
**`battle_snapshot_participant`**: (`battle_id`, `character_guid`, `brecha_id`, `side`, `druid_mode`, `level`, `class_id`, `race_id`, `power`, `supplies_bonus_milli`, `eligible_rewards` bool).
**`battle_snapshot_brecha`**: (`battle_id`, `brecha_id`, `owner_side`, `category_id`, `fortification`, `debuff_milli`, `preparation_attack`, `preparation_defense`, `seed`).
**`battle_result`**: (`battle_id`, `brecha_id`, `attackers`, `defenders`, `attack_raw`, `defense_raw`, `roll_attack`, `roll_defense`, `attack_final`, `defense_final`, `old_owner`, `new_owner`).
**`battle_participant_result`**: (`battle_id`, `character_guid`, `fallen` bool, `xp`, `honor`, `reputation`). El botín va en `battle_reward` de `12-botin.md`.
**`battle_chronicle`**: (`battle_id` PK, `generator` `template|ai`, `generator_version`, `text`, `created_at`).
**`character_pvp`**: (`character_guid` PK, `honor_total`, `honor_season`, `season_id`, `honorable_kills_total`, `honorable_kills_today`, `dishonorable_kills_total`, `current_rank`, `show_in_chronicle` bool).
**`character_pvp_season`**: (`character_guid`, `season_id`, `highest_rank`, `honor`).
**`pvp_kill_log`**: (`id`, `killer_guid`, `victim_guid`, `killed_at`, `region_id`, `honor_awarded`, `dr_step`). Se purga a los 7 días; sirve para R40, R43 y R44.

## Mensajes cliente-servidor
| Opcode | Dirección | Estado de sesión | Contenido | Validación del servidor |
|---|---|---|---|---|
| `CMSG_BATTLE_STATE_QUERY` | cliente → servidor | `in_world` | — | Ritmo 1 cada 5 s |
| `SMSG_BATTLE_STATE` | servidor → cliente | — | `battle_id`, `status`, `bell_at_utc`, `seconds_left`, Brechas del frente (id, región, dueño, categoría, gracia, estimación propia R12), elección actual | — |
| `CMSG_BATTLE_CHOOSE` | cliente → servidor | `in_world` | `brecha_id`, `side`, `druid_mode`, lista de `item_guid` de suministros | Ciclo `open`; nivel (R5); Brecha válida para el lado (R6); región descubierta (R7); modo si es druida (R8); suministros suyos, válidos, uno por grupo (R9); ritmo |
| `CMSG_BATTLE_CANCEL` | cliente → servidor | `in_world` | — | Ciclo `open`; tiene elección; devuelve suministros |
| `SMSG_BATTLE_CHOICE_RESULT` | servidor → cliente | — | `result` (`ok`, `locked`, `level_too_low`, `invalid_brecha`, `not_discovered`, `invalid_supply`, `throttled`), elección guardada | — |
| `CMSG_BATTLE_PROPOSE_GROUP` | cliente → servidor | `in_world` | `brecha_id`, `side` | Es líder; misma validación que R6 para el líder; ritmo 1 cada 30 s |
| `SMSG_BATTLE_GROUP_PROPOSAL` | servidor → cliente | — | `leader_name`, `brecha_id`, `side` | — |
| `SMSG_BATTLE_BELL_WARNING` | servidor → cliente | — | `minutes_left` | — |
| `SMSG_BATTLE_RESULT` | servidor → cliente | — | Resumen por Brecha (dueño anterior y nuevo, participación cualitativa) y, si participó, resultado personal (cayó, xp, honor, reputación, aviso de correo) | — |
| `CMSG_BATTLE_CHRONICLE_QUERY` | cliente → servidor | `in_world` | `battle_id` | Una de las 28 últimas; ritmo |
| `SMSG_BATTLE_CHRONICLE` | servidor → cliente | — | `battle_id`, `text` | — |
| `CMSG_PVP_INFO_QUERY` | cliente → servidor | `in_world` | — | Ritmo |
| `SMSG_PVP_INFO` | servidor → cliente | — | Honor de temporada y total, muertes honorables de hoy y totales, rango actual y más alto | — |
| `SMSG_PVP_CREDIT` | servidor → cliente | — | `victim_name`, `honor`, `dr_step` | — |
| `CMSG_SET_CHRONICLE_OPT_IN` | cliente → servidor | `in_world` | `enabled` | Ritmo 1 cada 10 s |
| `SMSG_CHRONICLE_OPT_IN` | servidor → cliente | — | `enabled` | Lo que hay guardado: al entrar en el mundo y como respuesta a cada petición, también a la que llega demasiado pronto |

La bandera de JcJ (`CMSG_TOGGLE_PVP`, `SMSG_PVP_STATE`) está en `05-combate.md`.

## Reglas de autoridad y anti-trampas
- **Nada de la batalla viene del cliente** salvo la elección (Brecha, lado, modo, suministros), y todo eso se valida. Poder, nivel, clase, equipo, hora y resultado los pone el servidor.
- **Foto antes de la campana** (R14): cambiarse el equipo justo después del bloqueo no sirve.
- **Duplicar suministros:** quedan bloqueados al elegir (R9) y se consumen en la transacción de la batalla; un suministro bloqueado no se puede vender, comerciar ni usar.
- **Repetición y auditoría** (R25): cualquiera del equipo puede demostrar que una batalla salió como salió.
- **Espionaje entre facciones:** el cliente nunca recibe números del bando enemigo (R12). Si una cuenta puede tener personajes en las dos facciones (pregunta de `02-personajes.md`), puede ver la estimación cualitativa de los dos lados: si se permite, se añade la regla de que **una cuenta solo puede tener elecciones en un bando por ciclo** (el segundo bando se rechaza con `invalid_brecha`).
- **Bots y cuentas abandonadas:** participación mínima (R30), nivel mínimo (R5).
- **Granjeo de honor:** nivel gris (R39), rendimientos decrecientes (R40), gracia tras resucitar (R41), tope diario (R43), detección de intercambio de muertes (R44).
- **Acampar a jugadores de bajo nivel:** sin honor por víctimas grises; las protecciones de novato están en `05-combate.md`.
- **Carrera en el bloqueo:** una elección que llega en el mismo tick que el paso a `locked` se rechaza si se procesa después del cambio de estado; el cambio de estado y la foto ocurren en el hilo de batallas con una sola fuente de verdad.
- **Inyección en la crónica con IA** (R34): los nombres son datos marcados; la salida pasa por el filtro; nombres solo de quien lo autoriza (R32).

## Observabilidad
Sin nombres. Ids de personaje solo en las tablas de la batalla, no en métricas.

**Eventos anchos:**
- `battle.locked`: `battle_id`, `participants`, `participants_by_side`, `brechas_contested`, `snapshot_ms`.
- `battle.resolved`: `battle_id`, `formula_version`, `rng_version`, `brechas`, `flips`, `duration_ms`, `transaction_ms`.
- `battle.brecha_result`: `battle_id`, `brecha_id`, `attackers`, `defenders`, `attack_final`, `defense_final`, `margin_pct`, `flipped`.
- `battle.replay_checked`: `battle_id`, `match` bool.
- `battle.choice`: `side`, `class_id`, `level_bucket`, `changed` bool (sin id de personaje).
- `pvp.honorable_kill`: `region_kind`, `dr_step`, `level_diff`, `group_size`.
- `pvp.kill_trade_suspected`: `pair_kills_24h`.

**Métricas:**
- `battle_participants{side,class}`, `battle_flips_total{to_side}`, histograma `battle_margin_pct` (si siempre es enorme, la fórmula está mal equilibrada).
- `battle_resolve_duration_ms`, `battle_transaction_duration_ms`, `battle_replay_mismatch_total` (debe ser 0).
- `brechas_owned{side}` en cada momento (equilibrio entre facciones, `idea.md`).
- Conexiones activas en los 30 minutos antes de la campana (el pico del vídeo 8).
- `honor_awarded_total{source}`, `dishonorable_kills_total`.

**Alertas:** `battle_replay_mismatch_total > 0`, batalla que no llega a `published` en 60 s, una facción con más del 80 % de las Brechas durante 3 ciclos seguidos (señal de desequilibrio para la persona).

## Casos de prueba
**Normales**
1. Un personaje de nivel 10 elige defender una Brecha propia: se guarda. Cambia a atacar una enemiga del frente: se guarda la nueva.
2. Con el ciclo en `locked`, cambiar la elección da `locked`.
3. Brecha con ataque final mayor que la defensa final: cambia de dueño, su cementerio también, y queda en gracia un ciclo.
4. Empate exacto: se queda el defensor.
5. Brecha sin atacantes: conserva su dueño y no consume suministros de nadie.
6. Recompensas: el bando ganador recibe más experiencia, honor y botín que el perdedor; el botín llega por correo del sistema.
7. Druida en modo defensa suma a la defensa aunque su clase sea híbrida.
8. Debilitación de brujo de 3 ciclos: afecta a las tres batallas siguientes y desaparece en la cuarta.
9. La crónica se genera tras la batalla y no contiene nombres de quien no lo ha autorizado.

**Límites**
10. Nivel 9 no puede elegir.
11. Brecha enemiga que no está en el frente: `invalid_brecha`. Región no descubierta: `not_discovered`.
12. Dos suministros del mismo grupo: `invalid_supply`.
13. Suministros con tope: el bonus total de suministros en una Brecha no pasa del 20 %.
14. Cambio de horario de verano: la campana de las 06:00 de Madrid cae a la hora correcta en UTC el día del cambio.
15. 200 Brechas y 5 000 participantes sintéticos: resolución en menos de 5 s.
16. Personaje sin conexión en las últimas 24 horas: su elección cuenta para la batalla pero no recibe recompensas.

**Reproducibilidad e idempotencia**
17. Resolver la misma foto dos veces da resultados idénticos campo a campo; en dos máquinas distintas, también.
18. Matar el proceso a mitad de la transacción y volver a ejecutar: un solo resultado, una sola entrega de recompensas.
19. Cambiar una constante de la fórmula sin subir `formula_version`: el test de repetición de batallas antiguas falla (protege contra cambios silenciosos).

**Abusos**
20. Elección con un `item_guid` de otro personaje: rechazada.
21. Vender un suministro bloqueado: rechazado.
22. Matar a la misma víctima 6 veces en un día: honor 100, 75, 50, 25, 0, 0 %.
23. Matar a una víctima gris: muerte no honorable, 0 honor.
24. Dos personajes que se matan 11 veces entre sí en 24 horas: sin honor desde la undécima y alerta de moderación.
25. Matar a un civil de la otra facción: muerte deshonrosa y resta de honor.
26. Elección que llega en el mismo tick que el bloqueo: rechazada con `locked`, nunca a medias.

## Preguntas abiertas
1. ~~Horario de las campanas~~: decidido, 00:00, 06:00, 12:00 y 18:00 de Madrid.
2. **¿Qué Brechas se pueden atacar?** Propuesta: solo las del frente (contiguas a tu territorio). Alternativa: cualquiera, para que haya sorpresas.
3. **Participación mínima para cobrar:** ¿10 minutos conectado en las últimas 24 horas te parece bien, o es demasiado exigente para «quien juega 30 minutos al día»?
4. **Equilibrio entre facciones:** si una facción tiene muchos más jugadores, ¿añadimos un bonus para la facción en minoría (por ejemplo, más fortificación en sus Brechas)? WoW nunca lo resolvió bien.
5. **Cuentas con personajes en las dos facciones:** si se permiten (`02-personajes.md`), ¿aplicamos la regla de una sola facción por cuenta y ciclo?
6. **Honor por JcJ en el mundo:** ¿lo queremos? Da vida a las regiones en disputa, pero con menores en la comunidad puede convertirse en acoso; los topes ayudan, no lo eliminan.
7. **Rangos:** ¿8 rangos con umbrales fijos y estos títulos, o prefieres puesto relativo (los mejores de la temporada)?
8. **Crónica pública:** ¿solo en el juego o también en una web y en los vídeos? Si sale del juego, los nombres de jugadores (aunque hayan dado permiso) se publican fuera.
9. **Durabilidad por batalla:** `09-objetos.md` propone un 5 % por participar. ¿Sí, no o solo al bando perdedor? Afecta a las recompensas de este documento.
10. **Brujo «debilita una Brecha durante varias batallas»:** ¿cuántos ciclos (propuesta: 3) y se acumula entre brujos o no?

## Fuentes
- [Warcraft Wiki: Honor system (Classic) (muertes honorables, deshonrosas, 14 rangos, cálculo semanal)](https://warcraft.wiki.gg/wiki/Honor_system_(Classic))
- [Blizzard: sistema de JcJ del WoW Classic (rendimientos decrecientes 100/75/50/25/0)](https://news.blizzard.com/en-us/article/23221132/pvp)
- [Icy Veins: WoW Classic Honor System Overview](https://www.icy-veins.com/wow-classic/honor-system-overview)
- [Warcraft Wiki: Honor system (pre-2.0 formulas)](https://warcraft.wiki.gg/wiki/Honor_system_(pre-2.0_formulas))
- [Massively OP: retirada del decaimiento de honor en Classic (2023)](https://massivelyop.com/2023/11/29/world-of-warcrafts-classic-servers-are-removing-honor-decay-altogether-with-the-next-weekly-maintenance/)
- [AzerothCore wiki: characters (totalHonorPoints, totalKills, todayKills, knownTitles, chosenTitle)](https://www.azerothcore.org/wiki/characters)
- [Foros de Blizzard: ¿funcionan los rendimientos decrecientes del honor?](https://us.forums.blizzard.com/en/wow/t/botched-pvp-implementation-are-diminishing-returns-even-functioning/364532)
