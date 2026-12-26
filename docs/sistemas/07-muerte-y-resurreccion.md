# Muerte y resurrección

> **Estado:** implementado (v0.1). · **Versión del juego:** v0.1 · **Depende de:** [03 · Atributos y recursos](03-atributos-y-recursos.md), [05 · Combate](05-combate.md), [06 · Habilidades, talentos y auras](06-habilidades-talentos-y-auras.md), [08 · Criaturas y PNJ](08-criaturas-y-pnj.md) (plañideras), objetos ([09](09-objetos.md): durabilidad), movimiento libre y mundo (`17-mundo-zonas-y-viaje.md`, [`cliente.md`](../arquitectura/cliente.md))

## Qué es
Lo que pasa cuando la salud de un personaje llega a 0 en el mundo. Como en WoW: el cuerpo se queda en el suelo, el jugador **libera su espíritu** y aparece como **ánima** en el **cementerio** más cercano de su bando; desde allí vuelve corriendo hasta su cadáver para resucitar gratis, o pide a la **plañidera** del cementerio que lo devuelva allí mismo a cambio de durabilidad y de la **Debilidad del retorno**. Otro jugador con un hechizo de resurrección puede devolverlo a la vida donde cayó. Encaja con el lore: el Velo está rasgado y los muertos vuelven… pero no gratis.

Las "bajas" de las batallas por las Brechas (cada 6 horas, por lotes) no son muertes de este sistema.

## Cómo lo hace WoW (y sus emuladores)
- **Al morir** el personaje queda como cadáver. Puede **liberar el espíritu** (en los emuladores, `CMSG_REPOP_REQUEST`); si no lo hace, se libera solo a los **6 minutos**. Aparece como **fantasma** con 1 de salud en el **cementerio** más cercano de su facción (tabla `graveyard_zone` de AzerothCore: qué cementerio sirve a cada zona y qué facción acepta, 0 cualquiera).
- **Fantasma:** corre un 25 % más rápido, puede andar sobre el agua y solo ve a otros fantasmas, a los sanadores de espíritus y su cadáver. Si vuelve hasta él, resucita (`CMSG_RECLAIM_CORPSE`) con la mitad de salud y maná y sin más castigo. Tras varias muertes JcJ seguidas, el servidor impone un **retraso para recuperar el cadáver** que crece con cada muerte, para evitar que acampen sobre él.
- **Sanador de espíritus:** resucita en el cementerio al momento, pero quita un **25 % de durabilidad** al equipo y aplica **Resurrection Sickness**: −75 % a los atributos base y al daño durante 10 minutos en la clásica (1 minuto en el WoW actual). Los personajes de nivel 10 o menos no la reciben (en la clásica, la duración crecía 1 minuto por nivel por encima de 10 hasta un tope de 10 minutos).
- **Durabilidad:** morir quita un 10 % de durabilidad al equipo puesto; morir a manos de otro jugador no quita ese 10 %.
- **Resurrección por jugadores:** sacerdotes, paladines, chamanes y druidas (este último también en combate, con un enfriamiento largo) lanzan un hechizo sobre el cadáver; el muerto recibe una petición (`SMSG_RESURRECT_REQUEST`) y puede aceptarla (`CMSG_RESURRECT_RESPONSE`). El brujo tiene una piedra de alma que permite al aliado resucitar donde muera.

## Decisiones para Tierras Fantasma
1. **Copiamos el ciclo de WoW** (cadáver → ánima en el cementerio → volver al cuerpo o pedir a la plañidera). Es conocido, castiga poco y obliga a pensar dónde se lucha.
2. **Nombres propios:** "fantasma" pasa a **ánima** (las ánimas del purgatorio de la tradición castellana) y el sanador de espíritus a **plañidera** (las plañideras lloraban a los muertos por oficio en la Edad Media; propuesta de `17-mundo-zonas-y-viaje.md`, que aquí se confirma). El lugar sigue siendo el **cementerio**. El castigo, **Debilidad del retorno**.
3. **Cementerios generados por semilla:** dónde están, de quién son y cuál corresponde a cada muerto lo decide `17-mundo-zonas-y-viaje.md` (R34-R37: al menos uno por región, el más cercano al cadáver de tu facción o neutral en el mismo continente, el de la Brecha cambia de dueño con ella, y nunca dos de facciones distintas a menos de 40 casillas). Este documento solo pide esa consulta al liberar.
4. **Ánima con movimiento libre:** usa el mismo cálculo de movimiento que los vivos con velocidad ×1,25 y la marca `ghost` que hace transitable el agua (no los muros). No choca con criaturas ni jugadores. Los vivos no la ven; las ánimas se ven entre ellas, y ven a los vivos. Las criaturas la ignoran. El cuerpo se ve hasta que libera el espíritu. Tampoco oyen lo que dice, grita o gesticula, ni sus anuncios de logros (los mensajes de grupo, hermandad y susurros llegan igual).
5. **Recuperar el cuerpo:** a **3 casillas** o menos del cadáver (distancia continua entre la posición del ánima y la del cadáver), con 50 % de salud y de maná (la ira a 0, la energía y el foco al máximo, 03). El ánima puede elegir resucitar en cualquier punto transitable a 3 casillas o menos, para no reaparecer encima de la criatura que la mató: el servidor usa la posición del ánima si es transitable.
6. **Retraso en JcJ:** tras morir a manos de jugadores, el retraso para recuperar el cuerpo es 0 s la primera vez, 30 s la segunda y 60 s la tercera y siguientes, dentro de una ventana de 10 minutos.
7. **Plañidera:** resucita al momento en el cementerio con 50 % de salud y maná, **25 % de durabilidad** del equipo puesto (no de lo que va en las bolsas, para no castigar a quien recolecta) y la Debilidad del retorno desde el nivel 11: −75 % a los atributos y al daño hecho, **1 minuto por nivel por encima de 10, hasta 10 minutos** (la regla de la WoW clásica, escalada a nuestro tope de 30).
8. **Durabilidad al morir:** 10 % del equipo puesto si mata una criatura o el entorno, 0 % si mata un jugador ([09](09-objetos.md) R20). El 25 % de la plañidera se aplica también tras una muerte JcJ (no es un castigo por morir sino por el atajo).
9. **Sin pérdida de objetos, moneda ni experiencia.** Nadie saquea el cadáver de un jugador.
10. **Resurrección por jugadores:** los hechizos de 06 (Retorno de los fieles, Volver a la vida, Llamada a los ancestros, Despertar fuera de combate; Renacer del druida en combate; Ancla del alma del brujo). La petición dura **60 s**; al aceptar, el personaje vuelve a la vida en la posición de su cadáver (o junto al lanzador si el cadáver es inaccesible) con la salud y el maná que diga el hechizo, sin Debilidad ni durabilidad extra. Se puede aceptar siendo cadáver o ánima.
11. **Liberación automática** a los 6 minutos, como en WoW.
12. **Desconexión estando muerto:** al volver, el personaje sigue en el mismo estado (cadáver o ánima) y en el mismo sitio; si lleva más de 6 minutos como cadáver, aparece ya como ánima en el cementerio.
13. **Protección al resucitar** (la pide `17-mundo-zonas-y-viaje.md` contra el acampe): al volver a la vida por cualquier vía, el personaje recibe **Aliento del retorno**: 5 s en los que otros jugadores no pueden dañarlo ni controlarlo; se rompe si ataca o lanza una habilidad hostil. Las criaturas sí pueden atacarlo.
14. **`/atascado`** (`17-mundo-zonas-y-viaje.md` R38): sin penalización de muerte. Si el personaje está vivo, lo lleva al cementerio válido más cercano tal cual; si es ánima, igual. No resucita a nadie.

## Requisitos
R1. Cuando la salud de un personaje llega a 0 (y ninguna aura `CHEAT_DEATH` lo evita), el servidor lo marca como muerto, detiene su ataque y lanzamientos, lo saca de todas las tablas de amenaza, quita sus auras salvo las `persists_through_death` (06) y crea su cadáver en la posición de la muerte.
R2. Al morir por una criatura o el entorno, cada objeto equipado con durabilidad pierde el 10 % de su durabilidad máxima; al morir por un jugador, nada ([09](09-objetos.md)).
R3. Un personaje muerto no puede moverse, atacar, lanzar, comerciar ni interactuar, salvo liberar el espíritu y responder a una resurrección.
R4. Liberar el espíritu solo se acepta en estado cadáver; el servidor coloca el ánima en el cementerio que devuelve la consulta de `17-mundo-zonas-y-viaje.md` (R35) y la pasa a estado `GHOST`.
R5. Si el personaje sigue como cadáver 6 minutos, el servidor libera el espíritu automáticamente.
R6. El ánima se mueve con el cálculo de movimiento común, velocidad ×1,25 y el agua transitable; no puede atacar, lanzar, recolectar, comerciar ni hablar con PNJ salvo la plañidera, y no aparece para los vivos ni para las criaturas.
R7. Recuperar el cadáver solo se acepta en estado `GHOST`, con el ánima a 3 casillas o menos del cadáver y pasado el retraso de recuperación; el personaje resucita con 50 % de salud y maná en la posición del ánima si es transitable, o en la del cadáver si no.
R8. El retraso de recuperación es 0, 30 y 60 s para la 1.ª, 2.ª y 3.ª o siguientes muertes JcJ dentro de una ventana de 10 minutos; las muertes por criaturas no lo aumentan.
R9. La plañidera solo resucita a ánimas a su alcance de interacción; aplica un 25 % de pérdida de durabilidad al equipo puesto y, a partir de nivel 11, la Debilidad del retorno con duración `min(10, nivel − 10)` minutos; y elimina el cadáver.
R10. La Debilidad del retorno reduce un 75 % los atributos primarios y el daño hecho, persiste al morir y al desconectar (con el tiempo restante pausado) y no se puede cancelar ni disipar.
R11. Un hechizo de resurrección solo puede lanzarse sobre el cadáver de un aliado de la misma facción cuyo jugador esté conectado, a alcance y con línea de visión del cadáver; solo los marcados como de combate (Renacer) se pueden lanzar en combate.
R12. Al terminar el hechizo, el servidor envía una petición al muerto, válida 60 s; si acepta dentro de plazo, vive en la posición de su cadáver con la salud y el maná del hechizo; si rechaza o caduca, no pasa nada (el lanzador ya pagó).
R13. Solo puede haber una petición de resurrección pendiente por muerto; una nueva sustituye a la anterior.
R14. El estado de muerte (vivo, cadáver, ánima), la posición del cadáver, el momento de la muerte y el contador de muertes JcJ se guardan en `characters` y sobreviven a la desconexión y a una caída del servidor.
R15. Si el cadáver queda en un punto que deja de ser transitable o se descarga el trozo, el cadáver se conserva en la base de datos y reaparece al cargar el trozo; al resucitar, el servidor busca el punto transitable más cercano.
R16. Al volver a la vida, el personaje recibe el aura Aliento del retorno (5 s sin daño ni control de jugadores; se rompe al actuar de forma hostil).
R17. El servidor avisa a los jugadores que ven al personaje de su muerte (`SMSG_UNIT_DIED`) y de su resurrección (bloque de actualización).
R18. Todas las constantes (6 min, ×1,25, 3 casillas, 50 %, 25 %, 10 %, 75 %, retrasos y ventana JcJ, 60 s) viven en `world.death_config`.
R19. Dentro de una mazmorra no hay espíritu ni cementerio: al liberar, se vuelve con vida al punto que diga [`25-mazmorras.md`](25-mazmorras.md) (R13).

## Datos

### `world`
**`death_config`**: clave-valor: `auto_release_ms` (360.000), `ghost_speed_mult` (1,25), `reclaim_radius` (3,0), `reclaim_health_pct` y `reclaim_mana_pct` (50), `durability_loss_death_pct` (10), `durability_loss_guardian_pct` (25), `weakness_min_level` (11), `weakness_minutes_per_level` (1), `weakness_max_minutes` (10), `weakness_stat_pct` (75), `pvp_reclaim_delays_ms` (0, 30.000, 60.000), `pvp_death_window_ms` (600.000), `resurrect_request_ttl_ms` (60.000).

Los cementerios (`world_poi` con `kind = graveyard`) y su PNJ los coloca el generador según `17-mundo-zonas-y-viaje.md`; la plañidera es una plantilla de criatura con la marca `SPIRIT_HEALER` ([08](08-criaturas-y-pnj.md)). Este sistema añade `return_breath_ms` (5.000) a `death_config`.

El hechizo de la Debilidad del retorno es una fila de `spell_template` (06) con `PERSISTS_THROUGH_DEATH` y sin `CANCELLABLE`.

### `characters`
En **`characters`**: `death_state` (0 vivo, 1 cadáver, 2 ánima), `died_at`, `pvp_deaths_in_window`, `pvp_window_started_at`.

**`character_corpse`**: PK `character_guid`; `map`, `x`, `y` (continuos), `died_at`, `killer_type` (`CREATURE`, `PLAYER`, `ENVIRONMENT`), `reclaim_not_before`.

## Mensajes cliente-servidor
| Opcode | Dirección | Estado de sesión | Contenido | Validación del servidor |
|---|---|---|---|---|
| `SMSG_UNIT_DIED` | servidor → cliente | — | `guid`, `killer_guid` (0 si entorno) | — (a quien lo ve) |
| `SMSG_PLAYER_DEATH` | servidor → cliente | `in_world` | `killer_type`, `durability_lost_pct`, `auto_release_at` | — (al muerto) |
| `CMSG_REPOP_REQUEST` | cliente → servidor | `in_world` | — | `death_state` = cadáver; 1 por segundo como mucho |
| `SMSG_DEATH_RELEASE_LOC` | servidor → cliente | — | `map`, `x`, `y` del cementerio | — |
| `SMSG_CORPSE_LOCATION` | servidor → cliente | — | `map`, `x`, `y`, `reclaim_not_before` | — (al ánima, al liberar y al entrar en el mundo) |
| `CMSG_RECLAIM_CORPSE` | cliente → servidor | `in_world` | — | R7 (estado ánima, distancia ≤ 3 calculada con posiciones del servidor, retraso cumplido) |
| `CMSG_GUARDIAN_RESURRECT` | cliente → servidor | `in_world` | `npc_guid` | Estado ánima; el PNJ es una plañidera (`SPIRIT_HEALER`), viva y a alcance de interacción (08) |
| `SMSG_RESURRECT_REQUEST` | servidor → cliente | — | `caster_guid`, `caster_name`, `spell_id`, `expires_at` | — |
| `CMSG_RESURRECT_RESPONSE` | cliente → servidor | `in_world` | `caster_guid`, `accept` | Hay una petición pendiente de ese lanzador y no ha caducado; estado cadáver o ánima |
| `SMSG_RESURRECTED` | servidor → cliente | — | `x`, `y`, `health`, `power`, `source` (`CORPSE`, `GUARDIAN`, `SPELL`) | — |

El hechizo de resurrección lo lanza el vivo con `CMSG_CAST_SPELL` ([05](05-combate.md)) con objetivo `DEAD_ALLY`.

## Reglas de autoridad y anti-trampas
- **Recuperar el cuerpo desde lejos:** la distancia la calcula el servidor con la posición simulada del ánima (R7).
- **Revivir en el sitio para escapar** de una criatura: el ánima elige un punto a 3 casillas o menos, pero las criaturas que la mataron siguen allí si no han evadido; es el mismo riesgo que en WoW.
- **Acampar sobre el cadáver en JcJ:** retraso creciente de recuperación (R8) y libertad de elegir el punto de resurrección dentro del radio; además, los cementerios enemigos están a 40 casillas o más (17) y al resucitar hay 5 s de Aliento del retorno.
- **Evitar el castigo desconectando:** el estado de muerte y la Debilidad (pausada) se guardan (R10, R14).
- **Duplicar resurrecciones** (aceptar dos peticiones o aceptar y recuperar el cuerpo a la vez): el cambio de estado es atómico en el tic del mapa; la segunda acción encuentra al personaje vivo y se descarta.
- **Ver a los vivos siendo ánima** para espiar: el ánima recibe a los vivos (lo hace en WoW), pero no puede interactuar ni hablar en canales de decir/gritar con los vivos de la otra facción (`14-chat.md`).
- **Explorar como ánima** (el agua es transitable y nadie la ataca): el descubrimiento de regiones (04) no cuenta en estado ánima.

## Observabilidad
- `player.death`: `character_id`, `character_level`, `class`, `region_id`, `killer_type`, `killer_entry` o `killer_level`, `durability_lost_pct`, `in_party`.
- `player.resurrected`: `character_id`, `source` (`CORPSE`, `GUARDIAN`, `SPELL`), `seconds_dead`, `distance_run` (para ánimas).
- `death.pvp_reclaim_delay`: `character_id`, `deaths_in_window`, `delay_ms`.
- Métricas: `deaths_total{region_id,killer_type}` (mapa de calor de zonas demasiado duras), `resurrections_total{source}`, histograma `seconds_dead`, `spirit_healer_resurrections_ratio` (si es muy alto, los cementerios están demasiado lejos), `corpses_persisted`.

## Casos de prueba
1. Muerte por criatura: 10 % de durabilidad en el equipo puesto, auras quitadas salvo las persistentes, cadáver creado y amenaza borrada.
2. Muerte por jugador: 0 % de durabilidad.
3. Liberar como vivo: rechazado. Liberar como cadáver: ánima en el cementerio que devuelve la consulta de 17 (de su facción o neutral); nunca uno enemigo.
4. Sin liberar en 6 minutos: liberación automática.
5. Ánima a 3,0 casillas del cadáver: resucita; a 3,1: rechazado.
6. Ánima cruza un río: puede; un muro: no.
7. Tres muertes JcJ en 5 minutos: retrasos 0, 30 y 60 s. Cuarta muerte 11 minutos después de la primera: la ventana se reinicia y el retraso vuelve a 0.
8. Plañidera con personaje de nivel 10: sin Debilidad, 25 % de durabilidad. Nivel 15: 5 minutos. Nivel 25: 10 minutos (tope).
9. Debilidad: Fuerza 100 → 25; daño de un golpe de 200 → 50. Morir con la Debilidad activa: se conserva. Desconectar con 4 minutos restantes: al volver, 4 minutos.
10. Resurrección por un sacerdote: petición de 60 s; aceptar a los 59 s: vive en la posición del cadáver sin durabilidad extra. A los 61 s: rechazado.
11. Dos sacerdotes resucitan a la vez: solo la última petición es válida; aceptar la primera falla.
12. Aceptar una resurrección y enviar `CMSG_RECLAIM_CORPSE` en el mismo tic: solo una se aplica.
13. Lanzar Volver a la vida en combate: rechazado. Renacer en combate: aceptado.
14. Resucitar a un jugador de la otra facción: rechazado.
15. Caída del servidor con un personaje como ánima: al reiniciar, sigue como ánima con su cadáver en el mismo sitio.
16. Cadáver en un trozo descargado: al volver el ánima, el trozo se carga y el cadáver está.
17. Monje con Último aliento disponible recibe un golpe mortal: no muere (06).
18. Ánima entra en una región no descubierta: no da experiencia de exploración.
19. Resucitar con un enemigo marcado al lado: durante 5 s su ataque se rechaza; si el resucitado ataca antes, el Aliento se rompe.

## Implementación v0.1 (decisiones tomadas al implementar)
Código en `server/src/game/systems/s07_death/`, opcodes en `shared/protocol/opcodes/07-death.json`, tabla en `server/sql/characters/07_001_death.sql`, datos en `server/data/s07_death/` y documento ODD en [`odd/tasks/sistema-07-death.md`](../../odd/tasks/sistema-07-death.md).
- **Opcodes:** `SMSG_PLAYER_DIED` (antes `SMSG_PLAYER_DEATH`) y `CMSG_SPIRIT_HEALER_ACTIVATE` (antes `CMSG_GUARDIAN_RESURRECT`); se añade `SMSG_DEATH_ACTION_FAILED` con el motivo del rechazo. Los tiempos viajan como milisegundos restantes (`auto_release_in_ms`, `reclaim_in_ms`, `expires_in_ms`), no como instantes.
- **Constantes** (R18) en `server/data/s07_death/death_config.json`, más `repop_min_interval_ms`, `spirit_healer_range`, `spirit_healer_entry` y `spawn_spirit_healers`.
- **Cementerios:** primero el que da el generador (`ITerrain::nearest_poi`, 22); si no hay, `graveyards.json` (provisional), cuya facción `none` la decide el dueño de la zona (`IZones`). Sin ninguno, el ánima aparece junto al cadáver.
- **Plañideras:** si existe `ICreatures`, 07 coloca una (plantilla `spirit_healer_entry`) junto a cada cementerio en el primer tic. Vale como plañidera la criatura con `NpcFlag::spirit_healer` (o, sin 08, con esa plantilla). Nadie la puede atacar (05), así que está siempre en su sitio.
- **Durabilidad:** la aplica 09 (`IItems::apply_death_durability_loss` y `apply_spirit_healer_durability_loss`); 09 quita el 25 % de la plañidera a todo lo que lleva el personaje, no solo al equipo puesto (pregunta abierta 1).
- **Debilidad del retorno:** componente propio con el tiempo restante (se pausa desconectado); 03 y 05 leen `IDeath::primary_stat_multiplier` y `damage_done_multiplier`. Si `weakness_spell_id` ≠ 0 y existe 06, además se aplica ese aura para que se vea.
- **Aliento del retorno:** 5 s; 05 y 06 consultan `IDeath::is_protected_from_players` y llaman a `break_return_breath`.
- **Persistencia:** tabla propia `character_death` (estado, cadáver, `died_at`, tipo de asesino, retraso y ventana JcJ y Debilidad restantes) en vez de columnas en `characters` y `character_corpse`.
- **Teleporte** con `IVisibility::relocate` (21). La salud del ánima se queda en 0: los demás sistemas preguntan a `IDeath::is_dead`.
- **Fuera de v0.1:** `/atascado` (17), descubrimiento de regiones como ánima (04/17), chat de ánimas (14) y la visibilidad de ánimas (21).

## Preguntas abiertas
1. **Durabilidad de la plañidera:** se propone 25 % solo del equipo puesto (WoW también castigaba lo que llevas en las bolsas). ¿De acuerdo? Hay que añadirlo a [09](09-objetos.md), que hoy solo recoge el 10 % por muerte.
2. **Duración de la Debilidad del retorno:** 10 minutos de tope (WoW clásico) o 1 minuto (WoW actual)? Con una comunidad que juega poco, 10 minutos pueden ser la mitad de la sesión.
3. **¿La muerte en el mundo afecta a las Brechas?** Por ejemplo, que la Debilidad activa a la hora de la campana reduzca tu aportación. Se propone que no.
4. **Ánimas y chat:** ¿pueden las ánimas hablar con los vivos de su facción (como en WoW) o solo por el chat de facción?

## Fuentes
- [Warcraft Wiki: Death (gameplay)](https://warcraft.wiki.gg/wiki/Death_(gameplay))
- [Warcraft Wiki: Resurrection sickness](https://warcraft.wiki.gg/wiki/Resurrection_sickness)
- [AzerothCore wiki: `graveyard_zone`](https://www.azerothcore.org/wiki/graveyard_zone)
- [Warcraft Wiki: Rest area](https://warcraft.wiki.gg/wiki/Rest_area)
- [AzerothCore wiki: `creature_template` (banderas de PNJ, como el sanador de espíritus)](https://www.azerothcore.org/wiki/creature_template)
- [AzerothCore: clase WorldSession (manejadores de muerte y resurrección)](https://www.azerothcore.org/doxygen/d8/d74/classWorldSession.html)
