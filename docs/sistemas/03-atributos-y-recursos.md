# Atributos y recursos

> **Estado:** implementado (v0.1). · **Versión del juego:** v0.1 (atributos, salud, maná, ira, energía, foco) / v0.2 (formas del druida, Temple del monje si el monje no entra en v0.1) · **Depende de:** personajes (`02-personajes.md`: raza, clase, tabla `characters`), objetos ([09](09-objetos.md)) e inventario y equipo (`10-inventario-y-equipo.md`: bonos de atributos), [04 · Experiencia y niveles](04-experiencia-y-niveles.md), [05 · Combate](05-combate.md), [06 · Habilidades, talentos y auras](06-habilidades-talentos-y-auras.md)

## Qué es
Los números que definen a un personaje: cinco **atributos primarios** (Fuerza, Agilidad, Aguante, Intelecto y Espíritu), los **atributos secundarios** que salen de ellos y del equipo (poder de ataque, crítico, esquiva, armadura…), la **salud** y el **recurso de clase** con el que se pagan las habilidades (maná, ira, energía o foco). El jugador los ve en la hoja de personaje y en las barras de salud y recurso. El servidor los calcula siempre; el cliente solo los enseña.

## Cómo lo hace WoW (y sus emuladores)

**Atributos.** En las versiones clásicas (hasta Wrath of the Lich King) hay cinco primarios: Fuerza, Agilidad, Aguante, Intelecto y Espíritu. Cada uno alimenta valores derivados: el Aguante da salud (los primeros 20 puntos dan 1 de salud cada uno; el resto, 10), el Intelecto da maná (15 por punto a partir de 20) y crítico de hechizos, la Agilidad da crítico físico, esquiva y armadura, la Fuerza da poder de ataque y el Espíritu da regeneración de salud y maná fuera de combate.

**Tablas de los emuladores.** Los atributos base no se calculan con una fórmula en el servidor: se leen de tablas de la base de datos `world`:
- `player_classlevelstats` (TrinityCore): salud y maná base por clase y nivel.
- `player_levelstats` (TrinityCore, CMaNGOS): atributos base por combinación de raza, clase y nivel.
- AzerothCore lo ha separado en `player_class_stats` (clase, nivel, BaseHP, BaseMana, Fuerza, Agilidad, Aguante, Intelecto, Espíritu) y `player_race_stats` (modificadores por raza que se suman a la base de clase).
El equipo y las auras se suman encima en el momento; el resultado no se guarda: se recalcula al cargar el personaje o al cambiar de equipo.

**Tipos de poder.** El núcleo de los emuladores tiene un enum de poderes: maná (0), ira (1), foco (2), energía (3), felicidad de la mascota (4), runas (5) y poder rúnico (6). Cada clase tiene uno principal:
- **Maná:** paladín, cazador (hasta Cataclysm), sacerdote, chamán, mago, brujo, druida. Se regenera cada 2 segundos según Espíritu e Intelecto, pero se corta durante 5 segundos después de gastar maná (la **regla de los 5 segundos**). En combate solo queda una regeneración base (del orden del 5 % del maná base cada 5 segundos) y, con talentos, parte de la del Espíritu.
- **Ira:** guerrero (y druida en forma de oso). Máximo 100, empieza en 0, se gana al hacer daño y al recibirlo y cae fuera de combate (1,25 por segundo en la versión actual). En la clásica, la ira por golpe dependía del daño y de una constante de conversión por nivel.
- **Energía:** pícaro (y druida en forma felina). Máximo 100. Hasta el parche 3.0.2 subía 20 cada 2 segundos; desde entonces sube continuamente, 10 por segundo. Va con **puntos de combo** que generan unas habilidades y gastan otras.
- **Foco:** al principio solo lo usaban las mascotas del cazador (máximo 100, unos 5 por segundo); desde Cataclysm, también el propio cazador.
- **Runas y poder rúnico:** solo el Caballero de la Muerte (seis runas que se recargan en 10 segundos y un poder que se gana al gastarlas). Es una clase propia de WoW: no la imitamos.

**Regeneración de salud.** Fuera de combate, cada 2 segundos, según el Espíritu y la clase (en la clásica, por ejemplo, el guerrero regeneraba `Espíritu × 0,8 + 6` por tic). Sentado se regenera un 33 % más. En combate no hay regeneración natural, salvo efectos concretos (la regeneración racial de los trols de WoW mantiene una parte).

## Decisiones para Tierras Fantasma

1. **Copiamos la estructura de cinco primarios** con nombres genéricos en español: **Fuerza, Agilidad, Aguante, Intelecto y Espíritu**. Son palabras comunes del género, no contenido de WoW.
2. **Atributos base por tablas, como los emuladores:** `player_class_level_stats` (clase × nivel) más `player_race_stat_mods` (modificador fijo por raza). Así un ajuste de equilibrio es un cambio de datos, sin recompilar. Las tablas se generan al principio con un script (en `tools/`) a partir de los valores de nivel 1 y crecimiento por nivel de este documento, y después se retocan a mano.
3. **Valores derivados recalculados, nunca guardados** (salvo la salud y el recurso actuales). Se recalculan al entrar en el mundo, al cambiar de equipo, al subir de nivel y al aplicar o quitar un aura que los modifique.
4. **Puntuaciones de combate simplificadas:** el equipo da puntuaciones (crítico, celeridad, precisión, esquiva, parada, bloqueo) y una tabla por nivel las convierte en porcentaje, como en Wrath. Así un objeto de nivel 5 no rompe el juego a nivel 60. Dejamos fuera la pericia, la penetración de armadura y la resiliencia (demasiado detalle para el tamaño del juego; se pueden añadir después como columnas nuevas).
5. **Cuatro recursos principales** y dos secundarios (puntos):
   - **Maná**, **Ira**, **Energía** y **Foco** (principales).
   - **Ventaja** (0-5 puntos, pícaro y druida en forma de lince): el equivalente de los puntos de combo.
   - **Temple** (0-4 puntos, monje): se acumula con golpes de preparación y se gasta en remates.
   - Sin runas: son la seña de una clase propia de WoW.
6. **Asignación clase → recurso** (con su motivo):

| Clase | Recurso principal | Secundario | Por qué |
|---|---|---|---|
| **Guerrero** | Ira | — | Lucha en la primera línea: cuanto más golpea y más le golpean, más puede hacer. Premia meterse en la refriega |
| **Paladín** | Maná | — | Su poder viene de las reliquias y la fe: es magia sagrada y se agota como tal. Equilibra su defensa alta con un límite de curación |
| **Cazador** | Foco | — | Ballesteros y monteros sin magia. El foco es la concentración del tirador: se recupera a ritmo fijo y obliga a escoger disparos, no a vaciar una barra de maná. (Decisión distinta de la WoW clásica, donde usaba maná: allí era un parche histórico y el propio WoW lo cambió) |
| **Pícaro** | Energía | Ventaja | Ritmo rápido y constante, ráfagas cortas. La energía se recupera sola y no castiga los combates largos ni cortos |
| **Sacerdote** | Maná | — | Lanzador de curaciones: la gestión del maná es su reto principal |
| **Chamán** | Maná | — | Habla con los espíritus de la roca y del monte: magia elemental |
| **Mago** | Maná | — | El lanzador por excelencia. Daño de área caro en maná, que obliga a dosificar |
| **Brujo** | Maná | — | Magia del Otro Mundo oscuro. Tiene una habilidad que convierte salud en maná (paga con su propio cuerpo), que encaja con su papel de desgaste |
| **Druida** | Maná | Ira en forma de oso; Energía y Ventaja en forma de lince | Híbrido: cambia de recurso al cambiar de forma, como en WoW. Encaja con su papel ("elige si va de ataque o de defensa") |
| **Monje** | Energía | Temple | Disciplina del cuerpo: recurso físico que se recupera solo. El Temple da la sensación de "acumular calma y soltarla". Recupera energía un 10 % más rápido que el pícaro (en `idea.md`, "su energía se recupera más rápido") |

7. **Regeneración perezosa:** el servidor no recorre a todos los personajes cada tic. Guarda el valor y el instante de la última actualización y calcula el valor actual cuando hace falta (al gastar, al recibir daño, al enviar actualizaciones). Para salud y maná se aplica en **tics de 2 s** (como WoW, porque el jugador "ve" los tics); para energía y foco, de forma **continua**.
8. **Fuera de combate** y **en combate** los define [05 · Combate](05-combate.md) (lista de amenaza y daño reciente).
9. **Comida y bebida** (Cocina, v0.2) regeneran salud o maná solo sentado y fuera de combate; el efecto lo definen las auras (06) y los objetos.
10. **Bonos raciales pasivos:** el de los trols ("+5 % de recuperación de energía") se aplica aquí **a la energía de recolección** del ciclo de juego, no a la energía de combate. Ver pregunta abierta 1: el nombre "energía" choca.

## Requisitos

R1. El servidor calcula los cinco atributos primarios de cada personaje como `base(clase, nivel) + mod(raza) + equipo + auras`, y nunca acepta un valor de atributo enviado por el cliente.
R2. Los atributos base de clase y nivel se leen de `world.player_class_level_stats`; los modificadores raciales, de `world.player_race_stat_mods`. Si falta una fila para una combinación válida de clase y nivel, el worldserver no arranca y lo registra como error de contenido.
R3. La salud máxima es `salud_base(clase, nivel) + min(Aguante, 20) + 10 × max(Aguante − 20, 0) + bonos planos`, redondeada hacia abajo.
R4. El maná máximo de las clases con maná es `maná_base(clase, nivel) + min(Intelecto, 20) + 15 × max(Intelecto − 20, 0) + bonos planos`.
R5. Ira, energía y foco tienen máximo 100 (modificable por talentos y auras, nunca por encima de 150). Ventaja, máximo 5. Temple, máximo 4.
R6. Los valores derivados se calculan con las fórmulas de la tabla "Valores derivados" de este documento, con las constantes leídas de `world.stat_conversion`, y se recalculan en los cinco momentos de la decisión 3.
R7. Las puntuaciones de combate del equipo se convierten en porcentaje con `world.combat_rating_per_level`: `porcentaje = puntuación / puntos_por_1 %(tipo, nivel)`.
R8. Cada clase usa el recurso de la tabla de la decisión 6. El druida cambia de recurso al cambiar de forma: al entrar en forma de oso la ira empieza en 0; al entrar en forma de lince la energía empieza en 0 (v0.2 con talentos que lo modifiquen); el maná se conserva y no se regenera durante la forma.
R9. Salud fuera de combate: cada 2 s se recupera `regen_salud_base(clase) + Espíritu × coef_espíritu_salud(clase)`. Sentado, ×1,33. En combate, 0, salvo auras.
R10. Maná: cada 2 s se recupera siempre `2 % del maná base` (regeneración de combate). Además, si han pasado **5 s** desde el último gasto de maná, se suma `Espíritu × coef_espíritu_maná(clase) + raíz(Intelecto)` (regeneración por Espíritu), redondeado hacia abajo. Fuera de combate y sentado, la parte de Espíritu ×1,33.
R11. Ira: se gana al acertar con el ataque automático `round(2,5 × velocidad_arma_s × factor_mano)` (factor 1 la mano principal, 0,5 la secundaria; ×2 en crítico), y al recibir daño `ceil(50 × daño_recibido / salud_máxima)`, como mucho 15 por golpe. Fuera de combate pierde 2,5 cada 2 s, empezando 3 s después de salir de combate. Al entrar en el mundo, al resucitar y al cambiar de forma, vale 0.
R12. Energía: sube 10 por segundo (monje: 11) de forma continua, dentro y fuera de combate. Al entrar en el mundo y al resucitar, vale el máximo.
R13. Foco: sube 5 por segundo de forma continua; algunas habilidades lo generan (06). Al entrar en el mundo y al resucitar, vale el máximo.
R14. Ventaja y Temple se guardan en el personaje (no en el objetivo). Si pasan 10 s fuera de combate, se pierde 1 punto cada 2 s.
R15. La celeridad reduce los tiempos de lanzamiento y el GCD de las habilidades de maná, ira y foco, según [05 · Combate](05-combate.md); no acelera la regeneración de energía ni de foco en v0.1.
R16. El servidor envía al cliente la salud y el recurso actuales y máximos solo cuando cambian, con el envío por diferencias del worldserver, y como mucho una vez por tic de 2 s para la regeneración (los gastos y daños se envían en el momento). Quien empieza a ver una unidad recibe los suyos justo después de su bloque de creación, aunque no hayan cambiado.
R17. Al desconectarse se guardan la salud y el recurso actuales; al volver, la regeneración pendiente se aplica como si hubiera estado fuera de combate (salud y maná hasta el máximo; ira a 0).
R18. Los atributos que aparecen en la hoja de personaje los envía el servidor (`SMSG_STATS_UPDATE`); el cliente nunca los calcula para mostrarlos.
R19. Un aura o un objeto no puede dejar un atributo primario por debajo de 0 ni la salud máxima por debajo de 1.
R20. Todas las constantes de este documento (coeficientes, ritmos, 5 s, ×1,33, máximos) viven en datos (`world.power_type_template`, `world.stat_conversion`) y no en el código.

## Valores derivados

| Valor | Fórmula (constantes en `world.stat_conversion`) |
|---|---|
| Poder de ataque cuerpo a cuerpo (PA) | Guerrero, Paladín, Chamán, Druida (oso): `2 × Fuerza + 2 × nivel − 20`. Pícaro, Cazador, Monje, Druida (lince): `Fuerza + Agilidad + 2 × nivel − 20`. Resto: `Fuerza − 10`. Mínimo 0 |
| Poder de ataque a distancia | Cazador: `2 × Agilidad + 2 × nivel − 10`. Pícaro y Guerrero (armas arrojadizas): `Agilidad − 10` |
| Poder con hechizos (PH) | Solo del equipo, talentos y auras (no sale de atributos), como en Wrath |
| Crítico físico % | `5 + Agilidad / agi_por_crítico(clase, nivel) + puntuación` |
| Crítico de hechizos % | `2 + Intelecto / int_por_crítico(clase, nivel) + puntuación` (solo clases con maná) |
| Esquiva % | `3 + Agilidad / agi_por_esquiva(clase, nivel) + puntuación` |
| Parada % | `5 + puntuación` si la clase puede parar (Guerrero, Paladín, Pícaro, Monje, Druida en oso no) y lleva arma cuerpo a cuerpo; si no, 0 |
| Bloqueo % y valor de bloqueo | `5 + puntuación` si lleva escudo (Guerrero, Paladín, Chamán). Valor de bloqueo: `valor_escudo + Fuerza / 2` |
| Armadura | `armadura_equipo + 2 × Agilidad + auras` |
| Resistencias (6 escuelas mágicas) | `equipo + auras` (ver escuelas en [05](05-combate.md)) |
| Celeridad % | `puntuación` + auras |
| Precisión % | `puntuación` (reduce la probabilidad de fallar, 05) |
| Maná cada 5 s | Bono plano del equipo; se suma a la regeneración de combate de R10 (no se corta por la regla de los 5 s) |

### Valores iniciales y crecimiento por clase (para generar las tablas)

Nivel 1 y crecimiento medio por nivel (el script redondea por nivel, de forma que el total a nivel 60 sea el doble del indicado a nivel 30: hasta tener las tablas de 31-60, se extrapola con el mismo crecimiento medio):

| Clase | Salud n1 | +Salud/nivel | Maná n1 | +Maná/nivel | Fue | Agi | Agu | Int | Esp | Crecimiento/nivel (Fue/Agi/Agu/Int/Esp) | Regen salud base / coef Espíritu | Coef Espíritu maná |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Guerrero | 60 | 16 | — | — | 23 | 20 | 22 | 17 | 18 | 1,2 / 0,7 / 1,1 / 0,2 / 0,3 | 6 / 0,8 | — |
| Paladín | 55 | 14 | 60 | 16 | 22 | 17 | 21 | 20 | 20 | 1,0 / 0,4 / 0,9 / 0,6 / 0,6 | 6 / 0,25 | 0,20 |
| Cazador | 50 | 13 | — | — | 17 | 25 | 20 | 18 | 19 | 0,4 / 1,3 / 0,8 / 0,4 / 0,5 | 5 / 0,4 | — |
| Pícaro | 48 | 12 | — | — | 18 | 25 | 19 | 17 | 18 | 0,6 / 1,3 / 0,7 / 0,2 / 0,3 | 2 / 0,5 | — |
| Sacerdote | 42 | 10 | 110 | 20 | 15 | 17 | 17 | 24 | 25 | 0,2 / 0,3 / 0,4 / 1,1 / 1,2 | 6 / 0,1 | 0,25 |
| Chamán | 52 | 13 | 70 | 17 | 20 | 17 | 21 | 21 | 22 | 0,8 / 0,4 / 0,9 / 0,8 / 0,9 | 6 / 0,1 | 0,20 |
| Mago | 40 | 10 | 120 | 21 | 15 | 17 | 17 | 25 | 23 | 0,2 / 0,3 / 0,4 / 1,3 / 1,0 | 6 / 0,1 | 0,25 |
| Brujo | 45 | 11 | 100 | 19 | 16 | 17 | 18 | 23 | 24 | 0,3 / 0,3 / 0,7 / 1,0 / 1,0 | 6 / 0,07 | 0,20 |
| Druida | 48 | 12 | 80 | 18 | 18 | 18 | 19 | 22 | 23 | 0,5 / 0,5 / 0,7 / 0,9 / 1,0 | 6 / 0,1 | 0,22 |
| Monje | 50 | 13 | — | — | 19 | 23 | 20 | 18 | 21 | 0,6 / 1,1 / 0,8 / 0,3 / 0,7 | 4 / 0,4 | — |

Modificadores raciales (suman 0; la raza da personalidad, no decide):

| Raza | Fue | Agi | Agu | Int | Esp |
|---|---|---|---|---|---|
| Humanos | 0 | 0 | 0 | 0 | +1 |
| Enanos | +2 | −2 | +2 | −1 | −1 |
| Elfos | −2 | +3 | −1 | +1 | −1 |
| Gnomos | −3 | +2 | −1 | +3 | −1 |
| Orcos | +3 | −2 | +1 | −3 | +1 |
| Trolls | +1 | +2 | 0 | −3 | 0 |
| Goblins | −2 | +2 | −1 | +2 | −1 |
| No muertos | −1 | −1 | 0 | −1 | +3 |

## Datos

### `world` (contenido, solo lectura)

**`class_template`** (la define `02-personajes.md`; este sistema le añade columnas):
| Campo | Tipo | Notas |
|---|---|---|
| `power_type` | u8 | `MANA=0, RAGE=1, FOCUS=2, ENERGY=3` |
| `secondary_power` | u8 | `NONE=0, ADVANTAGE=1, TEMPER=2` |
| `can_parry`, `can_block`, `can_dual_wield` | bool | Para la tabla de ataque (05) |
| `armor_class_max` | u8 | Tela, cuero, malla, placas (lo usa objetos y equipo) |
| `melee_ap_formula` | u8 | Cuál de las fórmulas de PA usa |

**`player_class_level_stats`**: PK (`class_id`, `level`).
| Campo | Tipo |
|---|---|
| `class_id`, `level` | u8 |
| `base_health`, `base_mana` | u32 |
| `strength`, `agility`, `stamina`, `intellect`, `spirit` | u16 |

**`player_race_stat_mods`**: PK `race_id`; `strength_mod` … `spirit_mod` (i8).

**`power_type_template`**: PK `power_type`.
| Campo | Notas |
|---|---|
| `power_type` | 0-3, y 100-101 para Ventaja y Temple |
| `max_default` | 100 / 5 / 4 (el maná no usa este campo) |
| `regen_mode` | `TICK_2S` (salud, maná) o `CONTINUOUS` (energía, foco) |
| `regen_per_second_base` | 10 energía, 5 foco, 0 ira |
| `out_of_combat_decay_per_tick`, `decay_delay_ms` | Ira: 2,5 y 3000. Ventaja y Temple: 1 y 10000 |
| `value_on_login`, `value_on_resurrect` | `ZERO`, `MAX` o `KEEP` |
| `spend_pause_ms` | 5000 para el maná (regla de los 5 s); 0 el resto |

**`stat_conversion`**: PK (`class_id`, `level`): `agi_per_crit`, `int_per_spell_crit`, `agi_per_dodge`, `hp_regen_base`, `hp_regen_spirit_coef`, `mana_regen_spirit_coef`, `combat_mana_regen_pct` (2), `sitting_regen_mult` (1,33).

**`combat_rating_per_level`**: PK (`rating_type`, `level`): `points_per_percent`. Tipos: `CRIT_MELEE, CRIT_RANGED, CRIT_SPELL, HASTE, HIT_MELEE, HIT_SPELL, DODGE, PARRY, BLOCK`.

### `characters` (estado)

En **`characters`** (la tabla de personajes, que define `02-personajes.md`) este sistema añade:
| Campo | Notas |
|---|---|
| `health` | Salud actual (u32) |
| `power_main` | Recurso principal actual |
| `power_mana_stored` | Maná guardado del druida mientras está en forma |
| `power_secondary` | Ventaja o Temple actuales (u8) |
| `shapeshift_form` | 0 ninguna, 1 oso, 2 lince (v0.2) |
| `last_power_update_ms` | Para la regeneración perezosa al volver |

Los atributos derivados no se guardan. El equipo ya está en las tablas de inventario.

## Mensajes cliente-servidor

| Opcode | Dirección | Estado de sesión | Contenido | Validación del servidor |
|---|---|---|---|---|
| `SMSG_STATS_UPDATE` | servidor → cliente | `in_world` | primarios (base y total), derivados (PA, PH, crítico, esquiva, parada, bloqueo, armadura, resistencias, celeridad, precisión) | — (se envía al entrar, al cambiar equipo, nivel o aura que modifique) |
| `SMSG_POWER_UPDATE` | servidor → cliente | `in_world` | `guid`, `power_type`, `current`, `max` | — (al propio jugador siempre; a otros solo la salud y el tipo de recurso, y solo a los que lo ven y su grupo) |
| `SMSG_HEALTH_UPDATE` | servidor → cliente | `in_world` | `guid`, `current`, `max` | — |
| `CMSG_STAND_STATE_CHANGE` | cliente → servidor | `in_world` | `state` (de pie, sentado) | Estado válido; no se puede sentar en combate, muerto, lanzando ni en forma de animal; límite 4 cambios por segundo |
| `CMSG_SHAPESHIFT` | cliente → servidor | `in_world` | `form_id` | Es druida, conoce la forma, no está muerto ni controlado; pasa por las validaciones de lanzamiento de 05 (es una habilidad) |
| `CMSG_REQUEST_STATS` | cliente → servidor | `in_world` | — | Límite de 1 por segundo; responde con `SMSG_STATS_UPDATE` |

## Reglas de autoridad y anti-trampas
- El cliente **nunca** envía atributos, salud, recurso ni regeneración. Solo pide acciones (lanzar, sentarse, cambiar de forma).
- La regeneración la calcula el servidor con su propio reloj monotónico. Un cliente que acelere su reloj no regenera más.
- **Sentarse para regenerar:** el ×1,33 solo se aplica si el servidor tiene al personaje sentado desde el inicio del tic; cualquier acción lo levanta. Evita alternar sentado y de pie para "colar" tics.
- **Cambio de forma para reiniciar recursos:** al salir de forma de oso la ira se pierde; al volver empieza en 0. El cambio de forma tiene GCD y cuesta maná: no se puede abusar para conseguir ira o energía gratis.
- **Cambio de equipo en combate** para inflar la salud máxima y curarse: al cambiar de equipo, la salud actual conserva el **porcentaje**, no el valor absoluto (y nunca sube por encima del valor previo en combate).
- **Desconexión para regenerar:** al reconectar se aplica la regeneración fuera de combate, pero el estado "en combate" se mantiene 6 s tras desconectar (el personaje se queda en el mundo, como en WoW). No se gana nada desconectando en mitad de un combate.

## Observabilidad
- Evento `stats.recalculated` (muestreado al 1 %): `character_id`, `class`, `unit_level`, `trigger` (`login`, `equip`, `level_up`, `aura`), `duration_us`.
- Evento `content.stats_missing` (error, al arrancar): `class`, `class_level`, `table`.
- Evento `power.anomaly`: cuando un valor queda fuera de [0, máximo] tras un cálculo (no debería pasar nunca): `character_id`, `power_type`, `value`, `max`, `source`.
- Métricas: `stats_recalc_total{trigger}`, histograma `stats_recalc_duration_us`, `power_spent_total{class,power_type}`, `power_capped_seconds{class}` (tiempo con el recurso al máximo, señal de que una clase no tiene en qué gastarlo), `ooc_regen_ticks_total`.
- Sin nombres de personaje ni datos de cuenta en los eventos: solo identificadores internos.

## Casos de prueba
1. Guerrero humano de nivel 1 sin equipo: salud = 60 + 20 + 10 × (22 − 20) = 100. Atributos = tabla + modificadores (Espíritu 19).
2. Mago de nivel 30 con Intelecto 60: maná = base + 20 + 15 × 40.
3. Aguante exactamente 20: salud = base + 20 (frontera de la fórmula).
4. Falta la fila (Pícaro, 17) en `player_class_level_stats`: el servidor no arranca y emite `content.stats_missing`.
5. Regla de los 5 s: un sacerdote gasta maná en t = 0; en t = 2 s y 4 s solo recibe la regeneración de combate; en t = 6 s recibe también la de Espíritu.
6. Ira: un guerrero con arma de 2,6 s acierta un golpe normal → +7 (round(6,5)); en crítico → +13.
7. Ira por daño recibido: 30 de daño con 300 de salud máxima → +5; 200 de daño → 15 (tope).
8. La ira baja 2,5 cada 2 s empezando 3 s después de salir de combate, y no baja de 0.
9. Energía de 0 a 100 en 10 s (monje: en 9,1 s). Foco de 0 a 100 en 20 s.
10. Sentado fuera de combate: regeneración ×1,33; levantarse a mitad del tic anula el bono de ese tic.
11. Intentar sentarse en combate: rechazado, sin cambio de estado.
12. Druida entra en forma de oso con 40 % de maná: ira 0, maná guardado; sale: maná igual al guardado.
13. Cambiar un objeto de Aguante en combate: la salud conserva el porcentaje y no supera el valor anterior.
14. Aura que resta 50 de Fuerza a un personaje con 30: Fuerza total 0, no negativa.
15. Desconectar fuera de combate con 10 % de salud y volver: salud al máximo; ira a 0; energía al máximo.
16. Un cliente modificado envía un paquete inventado con atributos: no existe ese opcode en estado `in_world` y se descarta y registra.
17. Ventaja: 3 puntos, 10 s fuera de combate, después baja 1 cada 2 s hasta 0.
18. Conversión de puntuación: 46 de puntuación de crítico a nivel 30 con `points_per_percent` 23 → +2 %.

## Implementación v0.1 (decisiones tomadas al implementar)
- **Auras en porcentaje (06):** la armadura, los críticos, la celeridad y la regeneración de recurso (maná, energía y foco) suman `MOD_ARMOR_PCT`, `MOD_CRIT_PCT`, `MOD_HASTE_PCT` y `MOD_POWER_REGEN_PCT` al recalcular. También en las criaturas.
- **`MOD_STAT_PCT` (06):** multiplica el atributo al final, después de la base, el equipo y los bonos planos: `(base + bonos) × (1 + % / 100)`.
- **Sentar a alguien** desde otro sistema: `IUnitStats::sit_down` (el 06, al comer y beber). No cuenta para el límite de cambios de postura del cliente.
Código en `server/src/game/systems/s03_stats/`; documento ODD en [`odd/tasks/sistema-03-atributos-y-recursos.md`](../../odd/tasks/sistema-03-atributos-y-recursos.md).
- **Datos como JSON**, no tablas `world`: `server/data/s03_stats/` con `class_level_stats.json`, `stat_conversion.json`, `combat_ratings.json` y `creature_level_stats.json` (generados por `tools/stats/gen_s03_stats.py`), y `classes.json`, `races.json`, `power_types.json` (con las constantes de R20) y `creature_ranks.json` (escritos a mano). Los valores de `stat_conversion` y `combat_rating_per_level` no venían en la spec: a nivel 60, 20 de Agilidad por 1 % de crítico (pícaro 29, cazador 33, monje 25), unos 60 de Intelecto por 1 % de crítico de hechizos, 20 de Agilidad por 1 % de esquiva (pícaro 14,5, monje 15, cazador 26,5); a nivel 1, la quinta parte. Puntuaciones: 46 puntos por 1 % de crítico a nivel 60, lineal con el nivel y suelo en el nivel 10 (así se cumple el caso 18).
- **Enum de recursos** del contrato `IUnitStats`: `none=0, mana=1, rage=2, energy=3, focus=4` (distinto de la tabla `power_type_template` de arriba, que empezaba en maná = 0). Es el valor que viaja en los paquetes.
- **Mensajes:** `SMSG_UNIT_STATS` (0x0300) es el `SMSG_STATS_UPDATE` de la spec. `SMSG_UNIT_HEALTH` (0x0301) reúne `SMSG_HEALTH_UPDATE` y `SMSG_POWER_UPDATE`, y se envía a todos los que ven a la unidad, recurso incluido (como WoW, cuyo marco de objetivo muestra el maná). `CMSG_REQUEST_STATS` (0x0302), `CMSG_STAND_STATE_CHANGE` (0x0303) y `SMSG_STAND_STATE_UPDATE` (0x0304). `CMSG_SHAPESHIFT` queda para la v0.2.
- **Persistencia en tabla propia** `character_stats` (guid, health, power, power_secondary, saved_at), no en columnas de `characters`, por la regla de sistemas en paralelo. Al volver se aplica la regeneración pendiente fuera de combate: ticks de 2 s desde `saved_at`.
- **Criaturas:** `IUnitStats::init_creature(criatura, nivel, rango, mods)` usa la salud, maná, armadura y poder de ataque base por nivel de `creature_level_stats.json` y el multiplicador de salud del rango (×1, ×3, ×4, ×15, ×1,5), por los modificadores de plantilla que pase 08. Fuera de combate recuperan un 20 % de la salud por tic (100 % en 10 s, R15 de 08).
- **Criaturas en reposo:** el tic visita a los jugadores y solo a las criaturas que tienen algo que recuperar o que contar (heridas, sin todo el recurso, en combate o con un cambio sin enviar). Las demás se ponen al día al consultarlas, con los mismos tics de 2 s y el mismo resultado. Métrica `stats.creatures_visited`.
- **Ira por golpe:** el evento `DamageDealt` no dice con qué mano se golpea; en v0.1 cuenta siempre como mano principal (con la velocidad del arma de la ranura 14, o 2,0 s sin arma). El daño de habilidades (`spell_id` ≠ 0) no da ira al atacante. 03 da la ira escuchando `DamageDealt`: 05 no debe darla otra vez.
- **Combate:** se pregunta a `ICombat::in_combat`; si 05 no está, se usan los eventos `EnteredCombat`/`LeftCombat`.
- **Ventaja y Temple:** el primer punto se pierde en el primer tic con 10 s fuera de combate.
- **Redondeo:** salud y maná suben en enteros por tic (hacia abajo); energía, foco e ira se guardan con decimales y se muestran hacia abajo.
- **Equipo:** se suman las ranuras 0-16 de 10 con `IItems::stat_bonuses`. La parada exige un arma en la mano principal y el bloqueo un escudo en la secundaria.

## Preguntas abiertas
1. **Choque de nombres "energía":** `idea.md` llama *energía* al recurso que se gasta al recolectar y se recupera con el tiempo, y los bonos de trols, chamanes y monjes hablan de "recuperar energía". Este documento usa *energía* como recurso de combate del pícaro y el monje. Propuesta: renombrar el de recolección (por ejemplo, **Jornada** o **Vigor**) y dejar *energía* para el combate, como en WoW. ¿Lo cambiamos en `idea.md`?
2. **"Puntos para repartir en ataque, defensa y energía"** (`idea.md`, Progresión): choca con atributos que crecen solos por tablas, como en WoW. Propuesta: no hay reparto manual de atributos; la personalización viene de los talentos (06) y el equipo. ¿Se acepta, o se quiere un reparto parcial (por ejemplo, 1 punto libre cada 5 niveles)?
3. **Clases de la v0.1:** `idea.md` dice que puede salir con 4-5. Propuesta: Guerrero (ira), Cazador (foco), Pícaro (energía), Sacerdote y Mago (maná), que prueban los cuatro recursos. El monje (Temple) y el druida (formas) piden más arte y sistema.
4. **Formas del druida:** el generador LPC no trae formas de oso ni de lince jugables. ¿Se dibujan (lo genera Claude según la guía), se aplazan, o el druida no cambia de forma y usa solo maná?
5. **Bonos raciales "de batalla"** (Enanos +5 % de defensa, Orcos +5 % de ataque, No muertos +5 % de resistencia a las bajas): ¿solo en la resolución por lotes de las Brechas, o también en el combate en tiempo real (por ejemplo, +5 % de armadura y +5 % de poder de ataque)? Propuesta: solo en las Brechas, para que la raza no decida los duelos.

## Fuentes
- [AzerothCore wiki: `player_class_stats`](https://azerothcore.org/wiki/player_class_stats)
- [TrinityCore wiki: `player_classlevelstats`](https://trinitycore.atlassian.net/wiki/spaces/tc/pages/2130238/player_classlevelstats)
- [TrinityCore wiki: `player_levelstats`](https://trinitycore.atlassian.net/wiki/spaces/tc/pages/2130280/player_levelstats)
- [Esquema de CMaNGOS/UDB: `player_levelstats`](https://schemaspy.sourceforge.net/unifieddb/mangos/tables/player_levelstats.html)
- [WoW Modding wiki: reequilibrar atributos (fórmula de salud con `player_classlevelstats`)](https://wotlkdev.github.io/wiki/tutorials/stat_rebalancing)
- [AzerothCore Eluna: `Unit:GetPowerType` (enum de poderes)](https://www.azerothcore.org/pages/eluna/Unit/GetPowerType.html)
- [Warcraft Wiki: Energy](https://warcraft.wiki.gg/wiki/Energy)
- [Warcraft Wiki: Rage](https://warcraft.wiki.gg/wiki/Rage)
- [Allakhazam: Rage (fórmula clásica de conversión)](https://wow.allakhazam.com/wiki/Rage_(WoW))
- [Warcraft Wiki: Focus](https://warcraft.wiki.gg/wiki/Focus)
- [Warcraft Wiki: Rune (game resource)](https://warcraft.wiki.gg/wiki/Rune_(game_resource))
- [Warcraft Wiki: Five second rule](https://warcraft.wiki.gg/wiki/Five_second_rule)
- [Warcraft Wiki: Mana regeneration](https://warcraft.wiki.gg/wiki/Mana_regeneration)
- [Warcraft Wiki: Spirit (statistic)](https://warcraft.wiki.gg/wiki/Spirit_(statistic))
- [Warcraft Wiki: Health regeneration](https://warcraft.wiki.gg/wiki/Health_regeneration)
- [Allakhazam: HP Regen](https://wow.allakhazam.com/wiki/HP_Regen_(WoW))
