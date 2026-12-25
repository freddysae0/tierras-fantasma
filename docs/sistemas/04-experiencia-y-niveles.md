# Experiencia y niveles

> **Estado:** implementado (v0.1). · **Versión del juego:** v0.1 (criaturas, exploración, recolección, fabricación, Brechas, descanso, bono humano) y reparto en grupo / v0.3 (misiones) · **Depende de:** personajes (`02-personajes.md`), [03 · Atributos y recursos](03-atributos-y-recursos.md), [05 · Combate](05-combate.md) (quién mata a quién), [06 · Habilidades, talentos y auras](06-habilidades-talentos-y-auras.md), [08 · Criaturas y PNJ](08-criaturas-y-pnj.md), profesiones (`13-profesiones-y-fabricacion.md`), social y grupos (`15-social-grupos-y-hermandades.md`), mundo y zonas (`17-mundo-zonas-y-viaje.md`), batallas por las Brechas (`18-brechas-y-jcj.md`)

## Qué es
Los personajes empiezan en el nivel 1 y suben hasta un **nivel máximo** ganando **experiencia** (PX): matando criaturas, descubriendo regiones, recolectando, fabricando, participando en las batallas por las Brechas y, desde la v0.3, completando misiones. Cada nivel da más salud, recurso y atributos, habilidades nuevas en el entrenador y, cada cinco niveles, un talento. El jugador ve una barra de experiencia con una parte "descansada" en otro color y un aviso al subir de nivel.

## Cómo lo hace WoW (y sus emuladores)

**Curva.** La experiencia para pasar del nivel *n* al *n+1* sigue, en la clásica, `((8 × n) + Dif(n)) × MXP(n)`, redondeado a la centena, con `MXP(n) = 45 + 5 × n` (la experiencia de una criatura de tu nivel en los continentes originales) y `Dif(n)` un factor de dificultad que es 0 hasta el nivel 28 y crece después (1 en el 29, 3 en el 30, 6 en el 31 y `5 × (n − 30)` del 32 al 59). En el parche 2.3 se añadió un factor de reducción entre los niveles 11 y 59. Resultado: 400 PX del 1 al 2, 7.600 del 10 al 11 y unos 217.000 del 59 al 60 en la clásica. Los emuladores no calculan la curva: la leen de la tabla **`player_xp_for_level`** (nivel y PX para el siguiente), con valores tomados del cliente original.

**Criaturas.** La experiencia base de una criatura de tu nivel es `5 × nivel + 45` (más en Terrallende y Rasganorte). Si la criatura es de nivel superior, `base × (1 + 0,05 × diferencia)`, con un tope en +4 niveles. Si es inferior, `base × (1 − diferencia / ZD)`, donde **ZD** ("diferencia cero") depende de tu nivel (5 en los niveles 1-7, 11 en los 20-29, 12 en los 30-39, 17 a partir de 60). Por debajo del **nivel gris** no da nada: `nivel − floor(nivel / 10) − 5` entre los niveles 6 y 39; `nivel − floor(nivel / 5) − 1` entre 40 y 59; `nivel − 9` desde el 60. Las élites dan el doble. En grupo, la experiencia se reparte en proporción al nivel y, con 3, 4 o 5 miembros, se multiplica por 1,166, 1,3 o 1,4. `creature_template.ExperienceModifier` ajusta cada criatura y `flags_extra` puede marcar "no da experiencia".

**Misiones.** Cada misión tiene su experiencia; si el jugador la supera en más de 5 niveles, se reduce por tramos (80 %, 60 %, 40 %, 20 % y 10 %).

**Exploración.** Descubrir por primera vez una subzona da experiencia (una vez por personaje).

**Descanso.** Fuera de línea o dentro de una posada o capital, el personaje acumula **experiencia descansada**: el 5 % de la experiencia de su nivel cada 8 horas en una posada o capital, y la cuarta parte fuera de ellas, hasta un máximo de 1,5 niveles (150 %). Mientras queda reserva, cada criatura muerta da el doble (la mitad extra se descuenta de la reserva). Las misiones no consumen descanso.

**Lo que da cada nivel.** Atributos y salud (tablas de 03), habilidades nuevas en el entrenador (en la clásica, en los niveles pares) y, desde el nivel 10, un punto de talento por nivel (71 a nivel 80 en Wrath).

## Decisiones para Tierras Fantasma

1. **Nivel máximo: 60, como WoW clásico** (decidido el 2026-12-08). El tope vive en configuración (`Experience.MaxPlayerLevel`, en `server/config/worldserver.d/s04_experience.conf.dist`), así que se puede subir en expansiones posteriores.
2. **Curva: la de WoW clásico**, calculada con su fórmula. Es un punto de partida; se ajusta con las métricas de "tiempo por nivel".
   - `PX_siguiente(n) = redondeo_a_100((8 × n + D(n)) × MXP(n))`, con `MXP(n) = 45 + 5 × n` y `D(n) = 0` hasta el nivel 28, 1 en el 29, 3 en el 30, 6 en el 31 y `5 × (n − 30)` del 32 al 59.
   - Total del 1 al 60: **4.084.700 PX**. Con el contenido de la v0.1 se podrá subir hasta donde llegue el mundo; las zonas de nivel alto llegan con las versiones.
3. **Las seis fuentes de la v0.1** (misiones en v0.3): criaturas, exploración, recolección, fabricación y batallas por las Brechas. Que se pueda subir sin matar es importante para los jugadores de 30 minutos al día que propone `idea.md`.
4. **Exploración adaptada al mundo por semilla:** la unidad de descubrimiento es la **región** (la provincia del diagrama de Voronoi del generador). Es finita en cada continente y no se puede "farmear".
5. **Recolección y fabricación** dan experiencia solo si la acción da también punto de profesión (color naranja, amarillo o verde). Si la receta o el recurso es gris, nada. Así no se puede subir de nivel fabricando lo mismo sin parar. La recolección además está limitada por la energía de recolección de `idea.md`.
6. **Brechas:** la experiencia de la batalla la reparte el job por lotes, no el combate en tiempo real. Este documento fija la fórmula y el punto de entrada (`GrantXp` con fuente `BREACH_BATTLE`); el sistema de batallas decide quién participó y quién ganó.
7. **Descanso como WoW** (5 % cada 8 h en posada o capital, la cuarta parte fuera, tope 150 %), pero aplicado **solo a las criaturas**. Nuestras posadas son las de las capitales y aldeas generadas (08).
8. **Bono racial humano (+5 %)** sobre todas las fuentes, incluidas las Brechas. Se aplica **antes** del descanso y el descanso no lo dobla: el bono es pequeño a propósito.
9. **Sin pérdida de experiencia ni de nivel** al morir (como WoW).
10. **Al nivel máximo** la experiencia no se acumula. Lo que sobra no se convierte en moneda en la v0.1 (ver pregunta abierta).
11. **Experiencia de jugadores:** matar a un jugador no da experiencia (evita que dos amigos se maten en bucle).
12. **Nos dejamos fuera:** la penalización por "matar criaturas grises" en grupo de WoW moderno, el bloqueo voluntario de experiencia y los objetos que aumentan la experiencia.

### Curva (nivel → PX para el siguiente)

| Nivel | PX | Acumulado | | Nivel | PX | Acumulado |
|---|---|---|---|---|---|---|
| 1 | 400 | 400 | | 31 | 50.800 | 597.200 |
| 2 | 900 | 1.300 | | 32 | 54.500 | 651.700 |
| 3 | 1.400 | 2.700 | | 33 | 58.600 | 710.300 |
| 4 | 2.100 | 4.800 | | 34 | 62.800 | 773.100 |
| 5 | 2.800 | 7.600 | | 35 | 67.100 | 840.200 |
| 6 | 3.600 | 11.200 | | 36 | 71.600 | 911.800 |
| 7 | 4.500 | 15.700 | | 37 | 76.100 | 987.900 |
| 8 | 5.400 | 21.100 | | 38 | 80.800 | 1.068.700 |
| 9 | 6.500 | 27.600 | | 39 | 85.700 | 1.154.400 |
| 10 | 7.600 | 35.200 | | 40 | 90.700 | 1.245.100 |
| 11 | 8.800 | 44.000 | | 41 | 95.800 | 1.340.900 |
| 12 | 10.100 | 54.100 | | 42 | 101.000 | 1.441.900 |
| 13 | 11.400 | 65.500 | | 43 | 106.300 | 1.548.200 |
| 14 | 12.900 | 78.400 | | 44 | 111.800 | 1.660.000 |
| 15 | 14.400 | 92.800 | | 45 | 117.500 | 1.777.500 |
| 16 | 16.000 | 108.800 | | 46 | 123.200 | 1.900.700 |
| 17 | 17.700 | 126.500 | | 47 | 129.100 | 2.029.800 |
| 18 | 19.400 | 145.900 | | 48 | 135.100 | 2.164.900 |
| 19 | 21.300 | 167.200 | | 49 | 141.200 | 2.306.100 |
| 20 | 23.200 | 190.400 | | 50 | 147.500 | 2.453.600 |
| 21 | 25.200 | 215.600 | | 51 | 153.900 | 2.607.500 |
| 22 | 27.300 | 242.900 | | 52 | 160.400 | 2.767.900 |
| 23 | 29.400 | 272.300 | | 53 | 167.100 | 2.935.000 |
| 24 | 31.700 | 304.000 | | 54 | 173.900 | 3.108.900 |
| 25 | 34.000 | 338.000 | | 55 | 180.800 | 3.289.700 |
| 26 | 36.400 | 374.400 | | 56 | 187.900 | 3.477.600 |
| 27 | 38.900 | 413.300 | | 57 | 195.000 | 3.672.600 |
| 28 | 41.400 | 454.700 | | 58 | 202.300 | 3.874.900 |
| 29 | 44.300 | 499.000 | | 59 | 209.800 | 4.084.700 |
| 30 | 47.400 | 546.400 | | 60 | — (máximo) | — |

### Fórmulas por fuente

Sea `P` el nivel del personaje y `MXP(x) = 45 + 5 × x`.

| Fuente | Experiencia base |
|---|---|
| **Criatura** de nivel `C` | Si `C ≤ gris(P)`: 0. Si `C ≥ P`: `MXP(C) × (1 + 0,05 × min(C − P, 4))`. Si `C < P`: `MXP(C) × (1 − (P − C) / ZD(P))`. Después × multiplicador de rango (normal 1, élite 2, élite rara 3, rara 2, jefe 5) × `experience_modifier` de la plantilla. Redondeo hacia abajo |
| **Exploración** de una región de nivel `R` | `3 × MXP(R)`, reducida con la misma regla gris que las criaturas (si `R ≤ gris(P)`: 10 % del valor). Descubrir una **Brecha**: `6 × MXP(R)` |
| **Recolección** de un recurso de nivel `R` | `factor_color × 0,4 × MXP(R)`: naranja 1, amarillo 0,75, verde 0,5, gris 0 |
| **Fabricación** de una receta de nivel `R` | `factor_color × 0,6 × MXP(R)` (mismo factor de color) |
| **Batalla por una Brecha** | `k × PX_siguiente(P)`: `k = 0,08` si su bando gana esa Brecha, `0,05` si pierde. Solo si participó (eligió atacar o defender antes de la campana). Se reduce a la mitad si su personaje "cayó" en la batalla (`18-brechas-y-jcj.md` R26). Al nivel máximo, 0 |
| **Misión** (v0.3) de nivel `Q` | La de la plantilla; si `P > Q + 5`: 80 %, 60 %, 40 %, 20 % y 10 % para `P − Q` = 6, 7, 8, 9 y 10 o más |

**Nivel gris:** `gris(P) = 0` para `P ≤ 5`; `P − floor(P / 10) − 5` del 6 al 39; `P − floor(P / 5) − 1` del 40 al 59; `P − 9` en el 60.

**ZD (diferencia cero):**
| Nivel P | 1-7 | 8-9 | 10-11 | 12-15 | 16-19 | 20-29 | 30-39 | 40-44 | 45-49 | 50-54 | 55-59 | 60 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| ZD | 5 | 6 | 7 | 8 | 9 | 11 | 12 | 13 | 14 | 15 | 16 | 17 |

**Grupo:** la experiencia de cada criatura se calcula con el nivel del **miembro de nivel más alto** (MXP del grupo) y se reparte en proporción a los niveles: `PX_i = MXP_grupo × multiplicador × P_i / Σ P`. Multiplicador por tamaño: 1 (1-2), 1,166 (3), 1,3 (4), 1,4 (5). Solo cuentan los miembros vivos a 40 casillas o menos del cadáver, en su mismo mapa. Si la criatura es gris para el miembro de nivel más alto, nadie gana nada.

**Orden de aplicación** (cada concesión):
1. Base según la fuente (con rango, grupo y modificadores de plantilla).
2. × (1 + 0,05) si es humano. Redondeo hacia abajo.
3. Si la fuente es una criatura y hay descanso: `bono = min(reserva, resultado_paso_1)`; se suma y se descuenta de la reserva.
4. Se suma al personaje; si llega al tope del nivel, sube uno o más niveles (una concesión grande puede subir varios).

### Descanso
- **Reserva máxima:** `1,5 × PX_siguiente(P)`.
- **Ritmo:** `0,05 × PX_siguiente(P)` cada 8 h si el personaje está en una **zona de descanso** (posada, capital) conectado o desconectado; la cuarta parte si se desconecta fuera de ellas. Conectado y fuera de una zona de descanso: no acumula.
- Se calcula al conectar y al entrar o salir de una zona de descanso, a partir de la marca de tiempo guardada (no hay temporizadores por personaje desconectado).
- Al subir de nivel, la reserva se conserva en PX absolutos (no en porcentaje) y se recorta al nuevo máximo.
- Al nivel máximo la reserva no crece.

### Qué da cada nivel
| Recompensa | Cuándo | Dónde se define |
|---|---|---|
| Salud, maná y atributos base nuevos | Cada nivel | `player_class_level_stats` (03) |
| Salud y recurso al máximo | Al subir | Este documento (R14) |
| Habilidades nuevas para aprender en el entrenador | Niveles pares del 2 al 60, como WoW clásico según la clase | `spell_learn` (06) |
| Un talento (elegir 1 de 3) | Niveles 10, 20, 30, 40, 50 y 60 (06) | `talent_template` (06) |
| Acceso a equipo y recetas de más nivel | Cada nivel | `item_template.required_level` (09) |
| Fin de la protección de novato en JcJ | Nivel 10 | [05 · Combate](05-combate.md) |
| Debilidad del retorno al resucitar en el camposanto | Desde nivel 11 | [07 · Muerte y resurrección](07-muerte-y-resurreccion.md) |

### Implementación v0.1 (decisiones)
Código en `server/src/game/systems/s04_experience/`; documento ODD en `odd/tasks/sistema-04-experience.md`.
- **Datos:** las tablas `player_xp_for_level`, `xp_level_rules` y `xp_source_config` son JSON en `server/data/s04_experience/`. El bono racial vive en `xp_source_config.race_xp_bonus_pct` (`{"1": 5}`) mientras 02 no exponga `race_template.xp_bonus_pct`.
- **Tablas propias:** `character_experience` (`xp`, `rest_xp`, `rest_state`, `rest_updated_at`) y `character_exploration`, en vez de columnas en `characters`. El nivel sigue en `characters.level` (lo guarda 02).
- **Grupo:** el reparto de R17 está en `XpRules::group_share`, con la prima (`group_mult`) y la distancia (`group_range_tiles`) en `xp_source_config.json`. Quiénes reparten lo decide `kill_sharers` (`game/core/kill_credit.hpp`), que también usan las misiones (16). `group_bonus` de `SMSG_XP_GAINED` es la parte del total que da la prima. Cada miembro aplica después su bono de raza y su descanso.
- **Quién reparte:** los miembros vivos, en el mismo mapa que el cadáver y a 40 casillas o menos. La criatura es del grupo que la reclamó con el primer golpe: si quien lo dio muere, se desconecta o deja el grupo, no cobra, pero el resto sí. Si ese grupo se deshace, cuentan quienes lo formaban al reclamarla. Quien va solo también tiene que estar vivo y cerca. Si solo queda uno, se lleva la experiencia entera, calculada con su nivel. Vale igual dentro de una mazmorra.
- **Recolección y fabricación:** el color y el nivel llegan en los campos `difficulty_color` y `content_level` de `ResourceGathered` e `ItemCrafted`, que rellena 13. Si el color es desconocido (255), no se da experiencia.
- **Brechas:** 18 calcula `k × PX_siguiente(P)` y llama a `grant_xp(..., BREACH_BATTLE, brecha)`; aquí solo se aplica el bono humano (sin descanso).
- **Descanso:** el reloj es el de pared del arranque más el reloj del mundo. La zona de descanso se comprueba cada segundo con `IZones::is_rest_area` (sin 17, nadie descansa conectado).
- **Subida de nivel:** se publica `LevelUp` una vez por concesión (aunque suba varios niveles); 03 recalcula y llena salud y recurso, y 24 guarda. `SMSG_LEVELUP_INFO` lleva las diferencias que deja 03; `new_spells_available` cuenta los niveles pares cruzados y `talent_points` los múltiplos de 10.
- **Fuera de la v0.1:** `SMSG_REGION_DISCOVERED` (necesita el nombre de la región de 17/22) y el ×6 por descubrir una Brecha (`RegionDiscovered` no dice si la región es una Brecha). R7 y R16 (misma transacción) se cumplen con el guardado de 24, no en la misma transacción que la causa.

## Requisitos

R1. El nivel máximo se lee de configuración (`Experience.MaxPlayerLevel`, 60); `player_xp_for_level` debe tener una fila para cada nivel de 1 a `MaxPlayerLevel − 1` o el worldserver no arranca.
R2. Toda la experiencia la concede el servidor a través de un único punto de entrada (`GrantXp(character, amount, source, context)`); ningún opcode del cliente puede pedir experiencia.
R3. La experiencia de una criatura se calcula con las fórmulas de este documento usando el nivel real de la instancia de la criatura (no el de la plantilla) y el nivel del personaje en el momento de la muerte.
R4. Una criatura de nivel igual o inferior a `gris(P)` da 0 PX al personaje `P`, y la ventana del cliente la muestra en gris.
R5. Solo recibe experiencia de una criatura quien tiene el **derecho de botín** sobre ella (el primer personaje o grupo que la daña, definido en 05 y 08). Matar una criatura que otro ha marcado no da experiencia.
R6. Una criatura marcada con `flags_extra & NO_XP` (por ejemplo, criaturas invocadas o de evento) no da experiencia.
R7. Cada región da experiencia de exploración una sola vez por personaje; la concesión y la marca de "descubierta" se guardan en la misma transacción.
R8. La recolección y la fabricación dan experiencia solo cuando la misma acción concede al menos la posibilidad de punto de profesión (color distinto de gris), con el factor de color de la tabla.
R9. La experiencia de las Brechas la concede el job de batallas a cada participante, dentro de la transacción que guarda el resultado de la batalla, con la fuente `BREACH_BATTLE` y el identificador de la batalla.
R10. El bono humano multiplica la experiencia base de todas las fuentes por 1,05 (redondeo hacia abajo) y se aplica antes del descanso.
R11. El descanso solo se consume con criaturas; el bono por criatura es `min(reserva, PX_tras_paso_1)`.
R12. La reserva de descanso se calcula con las reglas de la sección "Descanso" a partir de `rest_updated_at` y `rest_state`, y nunca supera `1,5 × PX_siguiente(P)`.
R13. Una concesión que supera el tope del nivel sube todos los niveles que correspondan y conserva el sobrante; al llegar al máximo, la experiencia del nivel queda en 0 y no se acumula más.
R14. Al subir de nivel, el servidor recalcula atributos (03), pone salud y recurso principal al máximo (la ira, a su valor actual) y envía `SMSG_LEVELUP_INFO` con las diferencias.
R15. Al subir de nivel se notifica a los jugadores cercanos (efecto visual) y al grupo.
R16. La experiencia y el nivel se guardan en `characters` en la misma transacción que la causa cuando la causa ya es transaccional (exploración, fabricación, Brechas); en el resto, en el guardado periódico y al desconectar, como el resto del estado del personaje.
R17. En grupo, el reparto sigue la fórmula de la sección "Grupo" y solo incluye miembros vivos a menos de 40 casillas del cadáver.
R18. Matar a otro jugador no concede experiencia.
R19. Todos los valores numéricos de este documento (multiplicadores de rango, factores de color, ZD, gris, `k` de las Brechas, ritmo de descanso) viven en datos o configuración.
R20. Cada concesión emite el evento `xp.granted` con su desglose (base, racial, descanso, fuente).
R21. Un GM puede fijar el nivel de un personaje con un comando auditado (`19-gm-y-moderacion.md`), que pasa por el mismo flujo de subida de nivel (R14).

## Datos

### `world`
**`player_xp_for_level`**: PK `level`.
| Campo | Tipo | Notas |
|---|---|---|
| `level` | u8 | 1 … `MaxPlayerLevel − 1` |
| `xp_to_next` | u32 | De la tabla de la curva |

**`xp_level_rules`**: PK `level`.
| Campo | Notas |
|---|---|
| `level` | Nivel del personaje |
| `gray_level` | Precalculado con la fórmula |
| `zero_difference` | ZD |

**`xp_source_config`**: clave-valor de constantes: `rank_mult_normal` … `rank_mult_boss`, `explore_mult` (3), `explore_breach_mult` (6), `gather_mult` (0,4), `craft_mult` (0,6), `color_mult_orange/yellow/green/gray`, `breach_k_win` (0,08), `breach_k_loss` (0,05), `rest_rate_inn` (0,05 / 8 h), `rest_rate_outside_mult` (0,25), `rest_cap_mult` (1,5), `group_mult_3/4/5`, `group_range_tiles` (40).

**`race_template.xp_bonus_pct`** (la tabla de razas la define `02-personajes.md`): 5 para humanos, 0 para el resto.

Las regiones y su nivel salen del generador del mundo (`17-mundo-zonas-y-viaje.md`); este sistema solo usa `region_id` y `region_level`.

### `characters`
En **`characters`** (de `02-personajes.md`) este sistema usa `level` (1 … 60) y `xp` (experiencia dentro del nivel actual) y añade:
| Campo | Tipo | Notas |
|---|---|---|
| `rest_xp` | u32 | Reserva de descanso |
| `rest_state` | u8 | 0 fuera de zona de descanso, 1 en posada o capital |
| `rest_updated_at` | timestamp | Último cálculo de la reserva |

**`character_exploration`**: PK (`character_guid`, `region_id`); `discovered_at`. (Una fila por región descubierta. Con cientos de regiones por continente, sigue siendo pequeña.)

## Mensajes cliente-servidor

| Opcode | Dirección | Estado de sesión | Contenido | Validación del servidor |
|---|---|---|---|---|
| `SMSG_XP_GAINED` | servidor → cliente | `in_world` | `amount`, `source` (`CREATURE`, `EXPLORATION`, `GATHERING`, `CRAFTING`, `BREACH_BATTLE`, `QUEST`), `source_ref` (guid de criatura, región, receta…), `rest_bonus`, `racial_bonus`, `group_bonus`, `xp` y `rest_xp` tras la concesión | — |
| `SMSG_XP_STATE` | servidor → cliente | `in_world` | `level`, `max_level`, `xp`, `xp_to_next`, `rest_xp`, `rest_state` | — (al entrar en el mundo, al cambiar de zona de descanso y tras subir de nivel) |
| `SMSG_LEVELUP_INFO` | servidor → cliente | `in_world` | `new_level`, deltas de salud, recurso y cada atributo, `new_spells_available` (cantidad), `talent_point` (bool) | — |
| `SMSG_REGION_DISCOVERED` | servidor → cliente | `in_world` | `region_id`, `name_key`, `xp` | — |
| `SMSG_LEVELUP_VISUAL` | servidor → cliente | — | `guid` del que sube | — (a los que lo ven) |

No hay opcodes cliente → servidor: la experiencia nunca se pide.

## Reglas de autoridad y anti-trampas
- **El cliente no informa de nada que dé experiencia:** ni muertes, ni descubrimientos, ni recolecciones. El descubrimiento lo detecta el servidor cuando la posición validada del personaje entra en una región nueva.
- **"Farmear" criaturas grises:** no dan nada (R4).
- **Robo de experiencia:** quien no tiene el derecho de botín no gana nada (R5). Ayudar a matar una criatura ajena no la "comparte".
- **Arrastrar a personajes de nivel bajo** ("power-leveling") en grupo: el reparto usa el MXP del miembro de nivel más alto y se divide por nivel, como en WoW. Un personaje de nivel 5 con uno de nivel 60 apenas gana nada, porque las criaturas útiles para el de 60 tienen MXP alto pero se reparte `5 / 65` y las criaturas grises para el de 60 no dan nada a nadie.
- **Fabricar o recolectar sin parar:** solo da experiencia con color no gris (R8), y la recolección cuesta energía de recolección.
- **Descanso falso:** el estado de descanso lo fija el servidor por la posición validada; desconectar no cuenta si el personaje no estaba en zona de descanso según el servidor. El reloj es el del servidor.
- **Multicuenta en Brechas** para cosechar experiencia: la experiencia de las Brechas es un porcentaje del nivel (no se acumula por personaje) y requiere haberse apuntado antes de la campana; se vigila con métricas de participación por cuenta (`19-gm-y-moderacion.md`).
- **Desbordamiento:** la experiencia se suma en enteros de 64 bits y se comprueba contra el tope antes de guardar.

## Observabilidad
- `xp.granted`: `character_id`, `character_level`, `source`, `source_ref`, `base`, `racial`, `rest`, `group_size`, `total`. (Muestreado al 10 % para `CREATURE`; completo para el resto.)
- `level.up`: `character_id`, `class`, `race`, `new_level`, `played_seconds_total`, `played_seconds_this_level`.
- `region.discovered`: `character_id`, `region_id`, `region_level`, `character_level`.
- Métricas: `xp_granted_total{source}`, histograma `time_to_level_seconds{level}` (la base para ajustar la curva), `rest_xp_consumed_total`, `characters_at_max_level`, `gray_kills_total` (señal de jugadores atascados o de bots).
- Panel: tiempo medio por nivel y reparto de experiencia por fuente. Si las criaturas superan el 80 % del total, faltan otras fuentes.

## Casos de prueba
1. Personaje de nivel 1 mata criatura de nivel 1: 50 PX. Humano: 52 (50 × 1,05 = 52,5 → 52).
2. Nivel 10 mata criatura de nivel 13: `MXP(13) × 1,15 = 110 × 1,15 = 126`. De nivel 16 (+6): tope en +4 → `MXP(16) × 1,2 = 150`.
3. Nivel 20 mata criatura de nivel 15: `MXP(15) × (1 − 5/11) = 120 × 0,545 = 65`.
4. Nivel 20 mata criatura de nivel 13 (gris(20) = 13): 0 PX.
5. Nivel 5 mata criatura de nivel 1 (gris(5) = 0): `MXP(1) × (1 − 4/5) = 10`.
6. Élite de nivel 10 para personaje de nivel 10: `95 × 2 = 190`.
7. Descanso con reserva 30 y criatura de 50 PX: total 80, reserva 0. Con reserva 500: total 100, reserva 450.
8. Humano con descanso: base 50 → 52; bono de descanso 50 (no 52); total 102.
9. Concesión que cruza dos niveles (por ejemplo, 1.500 PX de un comando de GM a nivel 1): sube a nivel 3 y conserva el sobrante (1.500 − 400 − 900 = 200).
10. Al nivel 60: cualquier concesión deja `xp` en 0; no hay error.
11. Descubrir la misma región dos veces: la segunda no da nada; dos descubrimientos simultáneos (dos paquetes de movimiento en el mismo tic) solo conceden una vez.
12. Recolectar con color gris: 0 PX y sí consume energía de recolección.
13. Descanso: desconectar en una posada 16 h a nivel 10 → reserva += 2 × 0,05 × 7.600 = 760. Fuera de posada: 190. Más de 240 h: tope 11.400.
14. Subir de nivel con reserva de 11.400 (tope 1,5 × 7.600): la reserva se mantiene y el nuevo tope es 13.200.
15. Batalla por una Brecha a nivel 12, bando ganador: `0,08 × 10.100 = 808`; humano: 848.
16. Matar una criatura marcada por otro jugador: 0 PX y sin derecho de botín.
17. Grupo de 3 (niveles 10, 10, 12) mata criatura de nivel 12: `MXP(12) = 105 × 1,166 = 122,4`; reparto 10/32, 10/32, 12/32 → 38, 38, 45.
18. Falta la fila de nivel 17 en `player_xp_for_level`: el servidor no arranca.
19. Un cliente modificado envía un opcode inventado de "dar experiencia": no existe en la tabla de opcodes; se descarta y se registra.

## Preguntas abiertas
1. ~~Nivel máximo~~: decidido, 60.
2. **Experiencia de las Brechas:** ¿8 % / 5 % de un nivel por batalla es demasiado? Con 4 batallas al día, un jugador que solo participe en Brechas subiría un tercio de nivel al día. ¿Se quiere que las Brechas sean una fuente principal o secundaria?
3. **Experiencia al nivel máximo:** ¿se convierte en algo (moneda, reputación de facción, puntos para la clasificación de temporada) o se pierde, como en WoW clásico?
4. **Descanso solo en criaturas:** WoW moderno también lo aplica a la recolección. ¿Lo extendemos a recolección y fabricación para favorecer a quien juega poco?
5. **Exploración:** ¿la experiencia por región es suficiente incentivo, o se añade un logro o título por continente explorado (más adelante)?

## Fuentes
- [Warcraft Wiki: Experience to level (fórmula, Dif, MXP y factor de reducción)](https://warcraft.wiki.gg/wiki/Experience_to_level)
- [Warcraft Wiki: Mob experience (base, ZD, nivel gris, élites y grupos)](https://warcraft.wiki.gg/wiki/Mob_experience)
- [Warcraft Wiki: Experience](https://warcraft.wiki.gg/wiki/Experience)
- [Warcraft Wiki: Mob difficulty colors](https://warcraft.wiki.gg/wiki/Mob_difficulty_colors)
- [Warcraft Wiki: Rested bonus](https://warcraft.wiki.gg/wiki/Rested_bonus)
- [Warcraft Wiki: Rest area](https://warcraft.wiki.gg/wiki/Rest_area)
- [Icy Veins: Rested XP, a detailed overview](https://icy-veins.com/wow/rested-xp-a-detailed-overview)
- [AzerothCore wiki: `player_xp_for_level`](https://www.azerothcore.org/wiki/player_xp_for_level)
- [TrinityCore wiki: `player_xp_for_level`](https://trinitycore.atlassian.net/wiki/spaces/tc/pages/2130277/player_xp_for_level)
- [AzerothCore wiki: `creature_template` (`ExperienceModifier`, `flags_extra`)](https://www.azerothcore.org/wiki/creature_template)
- [Warcraft Wiki: Talent (puntos por nivel en Wrath)](https://warcraft.wiki.gg/wiki/Talent)
