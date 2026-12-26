# Guiones de jefe

Un guion es la pelea de un jefe escrita como datos: `scripts/<clave>.json`. La criatura lo usa si su plantilla dice `"script": "<clave>"`. El motor está en `server/src/game/systems/s08_creatures/` (`boss_script.*`, `boss_fights.*`, `ground_zones.*`).

[`ejemplo.json`](ejemplo.json) tiene todas las acciones y se puede copiar. No lo usa ninguna criatura.

**Si algo está mal, el servidor no arranca** y dice qué y dónde. También con un campo mal escrito:

```
script nao_capitan: phases[1].timers[0].actions[2].radio: unknown field
```

Para comprobarlo sin arrancar el servidor: `server/build/bin/tf_tests.exe boss_script_the_real`.

## Reglas generales

- **Tiempos** en milisegundos. **Distancias** en casillas. **Velocidades** en casillas por segundo (un jugador anda a 4).
- **Ángulos** en grados: 0 = este (derecha), 90 = sur (abajo), 180 = oeste, 270 = norte.
- **Hechizos y auras** (`spell_id`, `aura`) son los de `server/data/s06_spells/spells/`. Tienen que existir, y los que lance una criatura no deben costar maná ni otro recurso.
- `"notes"` se puede poner en cualquier objeto: es un comentario.
- **Escuelas** (`school`): `PHYSICAL` (por defecto), `HOLY`, `FIRE`, `NATURE`, `FROST`, `SHADOW`, `VEIL`.
- El daño se escribe para el grupo normal. El tamaño del grupo (`damage_mult` de la copia) y `enrage` lo multiplican solos.

## La pelea

Empieza cuando el jefe entra en combate y acaba cuando muere o se rinde. Participan los jugadores vivos que estén a menos de `arena_radius` del sitio del jefe. Quien se aleja más sale de la pelea; si no queda nadie, el jefe vuelve a su sitio y se cura.

**Al acabar se limpia todo**: invocados, áreas, escudo, furia y fases. La siguiente vez empieza de cero.

```json
{
  "name": "El capitán de la nao",
  "arena_radius": 20,
  "place": "poi_20_ruinas",
  "on_start": [ ACCIONES ],
  "on_death": "La mar... me reclama...",
  "on_reset": [ "¡Al agua con ellos!" ],
  "timers":  [ TEMPORIZADORES ],
  "phases":  [ FASES ]
}
```

| Campo | Qué es |
|---|---|
| `phases` | **Obligatorio.** Lista de fases; empieza en la primera |
| `arena_radius` | De 5 a 128. Por defecto, 25 |
| `place` | Lugar cuyas marcas usa, si el jefe está en el continente. En una mazmorra no hace falta |
| `on_start` | Acciones al empezar. Duran toda la pelea |
| `on_death`, `on_reset` | Solo frases: un texto o una lista |
| `timers` | Temporizadores de toda la pelea, sea cual sea la fase |
| `name` | Para quien lea el archivo |

### Fases

```json
{ "id": "remeros", "health_below_pct": 60, "movement": "home", "on_enter": [ ACCIONES ], "timers": [ TEMPORIZADORES ] }
```

| Campo | Qué es |
|---|---|
| `id` | **Obligatorio.** Nombre de la fase. Lo usan `set_phase`, `next` y el campo `phase` de los hechizos de la plantilla |
| `health_below_pct` | Entra al bajar de ese % de salud, **una vez** por pelea. Si un golpe salta varias, entra en la más baja |
| `duration_ms` | Dura eso como mucho (mínimo 1000) y pasa a `next` |
| `next` | Fase siguiente. Por defecto, la de después en la lista |
| `movement` | `chase` persigue (por defecto), `stay` se queda donde está, `home` vuelve a su sitio |
| `on_enter` | Acciones al entrar |
| `timers` | Empiezan a contar al entrar en la fase y se paran al salir |

Al cambiar de fase se quitan sus áreas y sus acciones pendientes, salvo las que digan `"keep": true`. Los invocados, el escudo y la furia siguen.

Una fase a la que solo se llega con `set_phase` o `next` no lleva `health_below_pct`.

### Temporizadores

```json
{ "at_ms": 8000, "every_ms": 15000, "times": 3, "actions": [ ACCIONES ] }
```

| Campo | Qué es |
|---|---|
| `at_ms` | Cuándo salta la primera vez. Si falta, a los `every_ms` |
| `every_ms` | Cada cuánto se repite (mínimo 250). Si falta, salta una sola vez |
| `times` | Cuántas veces en total. Si falta, sin límite |
| `actions` | **Obligatorio.** Lista de acciones |

## Acciones

Todas llevan `action` y pueden llevar `delay_ms` (esperar después de que toque).

### `say`: hablar

```json
{ "action": "say", "text": "¡Nadie desembarca de esta nao!", "yell": true }
```

`text`: hasta 255 bytes (las letras con tilde ocupan 2). `yell`: `true` se oye a 80 casillas (por defecto); `false`, a 20.

### `cast`: lanzar un hechizo

```json
{ "action": "cast", "spell_id": 8001, "target": "random", "wait_ms": 3000 }
```

Con su barra de lanzamiento, y se puede interrumpir como cualquier otro. Si no puede ahora (está lanzando otro, nadie a la vista o a distancia), lo intenta durante `wait_ms`.

`target`: `victim` (a quien ataca, por defecto), `random`, `farthest`, `self` (los hechizos sobre uno mismo), `lowest_ally` (el aliado con menos salud, para curar).

Para los hechizos normales de una criatura es más cómodo el campo `spells` de su plantilla (abajo).

### `summon`: invocar

```json
{ "action": "summon", "entry": 1, "at": { "from": "home", "distance": 6, "count": 4 }, "group": "remeros", "max_alive": 6, "level": 12 }
```

| Campo | Qué es |
|---|---|
| `entry` | **Obligatorio.** Criatura de `creature_templates.json` |
| `at` | Dónde (ver "Sitios"). Una por sitio. Por defecto, donde el jefe |
| `group` | Nombre para `shield_until_dead` y `max_alive` |
| `max_alive` | No invoca más si ya hay tantas vivas de ese grupo |
| `level` | Por defecto, el de su plantilla |

La criatura lleva `NO_XP` y `NO_LOOT` y no tiene `loot_id` ni monedas: si la pelea se reinicia, se la vuelve a invocar. Lo que tenga que dar va en la tabla del jefe. `tools/content/check.py` lo comprueba.

Aparecen peleando contra alguien al azar, con la salud y el daño ajustados al grupo como el jefe.

### `shield_until_dead`: escudo mientras vivan

```json
{ "action": "shield_until_dead", "group": "remeros", "damage_taken_pct": 0, "aura": 5003, "delay_ms": 100 }
```

El jefe recibe solo ese % del daño (0 por defecto) hasta que mueran todos los de `group` (sin `group`, todos los invocados). `aura` es opcional: la que se ve en el jefe. Va **después** del `summon` en la lista; si no hay nadie vivo, no hace nada.

### `enrage`: furia

```json
{ "action": "enrage", "damage_pct": 200, "haste_pct": 50, "aura": 1002 }
```

Más daño (golpes, hechizos y áreas) y golpes más rápidos hasta el final. Hace falta al menos uno de los dos. `aura`, opcional. Otra furia sustituye a la anterior.

### `set_phase`: cambiar de fase

```json
{ "action": "set_phase", "phase": "naufragio" }
```

### `zone`: área avisada en el suelo

```json
{ "action": "zone", "shape": "circle", "radius": 3, "at": "each_player", "warn_ms": 1800, "damage": [60, 80], "school": "FIRE", "style": "fire" }
```

Se dibuja, pasa el aviso, y entonces cuenta **dónde está cada uno en ese momento**.

| `shape` | Campos | Cómo es |
|---|---|---|
| `circle` | `radius` | Círculo con el centro en `at` |
| `ring` | `radius`, `inner_radius` | Anillo: el hueco de dentro es seguro |
| `line` | `length`, `width`, `angle` | Banda que **empieza** en `at` y va hacia `angle` |
| `cone` | `length`, `opening`, `angle` | Abanico desde `at` hacia `angle`; `opening`, grados en total |

| Campo | Qué es |
|---|---|
| `at` | Sitio o sitios. Por defecto, el jefe |
| `angle` | Grados, `"victim"` (por defecto), `"random_player"` o `"random"` |
| `arms` | En `line` y `cone`: cuántas iguales alrededor del mismo punto (2 = aguja con dos puntas) |
| `warn_ms` | Aviso. Por defecto, 1500 |
| `active_ms` | Cuánto sigue puesta después. 0 (por defecto) = un solo golpe |
| `tick_ms` | Cada cuánto golpea mientras está activa. Por defecto, 1000 |
| `until_reset` | `true` = se queda hasta que acabe la pelea, aunque cambie la fase |
| `keep` | `true` = no se quita al cambiar de fase |
| `safe` | `true` = golpea a los que están **fuera** (nichos, casillas seguras) |
| `style` | Dibujo: `danger` (por defecto), `safe`, `fire`, `poison`, `water`, `shadow`, `holy`, `ink` |
| `sweep` | La repite moviéndola (abajo) |

Lo que hace al que pilla (hace falta al menos una cosa):

| Campo | Qué es |
|---|---|
| `damage` | Número o `[mínimo, máximo]` |
| `damage_pct` | % de la salud máxima de la víctima. Se suma a `damage` |
| `school` | Escuela del daño |
| `spell_id` | Hechizo con cuyo nombre sale el daño en el registro. No se lanza |
| `aura` | Aura que le pone |
| `knockback` | Casillas que sale despedido, desde el centro del área (máximo 20) |

**`sweep`** pone el área `steps` veces, una cada `step_ms`, cada una un paso más allá:

```json
"sweep": { "steps": 24, "step_ms": 500, "angle": 15, "dx": 0, "dy": 0, "grow": 0 }
```

`angle` la gira (negativo, al revés del reloj), `dx` y `dy` la mueven, `grow` la agranda. El `angle` del área se elige una vez, al empezar.

### `push`: empujar

```json
{ "action": "push", "direction": 0, "speed": 2.2, "warn_ms": 1500, "duration_ms": 4000 }
```

Arrastra de forma continua. No quita el control: se puede andar en contra, y a menos de 4 casillas por segundo se le gana. Las paredes paran.

| Campo | Qué es |
|---|---|
| `direction` | **Obligatorio.** Grados, `"away"` (alejar del centro) o `"toward"` (atraer), y también `"random"`, `"victim"` o `"random_player"` |
| `speed` | **Obligatorio.** De 0,1 a 40 |
| `duration_ms` | **Obligatorio.** Cuánto dura |
| `warn_ms` | Aviso. Por defecto, 1500 |
| `shape`, `at`, tamaños, `angle`, `arms`, `safe`, `style`, `keep` | Como en `zone`. **Sin `shape` empuja a toda la pelea y no se dibuja**: avisa con un `say` |

### `hazard_map`: dibujo de casillas

```json
{ "action": "hazard_map", "at": "home", "mode": "ping_pong", "times": 2, "warn_ms": 1000, "step_ms": 2500, "damage": 25,
  "frames": [ [ "###..", "###.." ], [ "..###", "..###" ] ] }
```

Cada dibujo es una lista de filas: `#` es una casilla marcada; `.` o espacio, libre. Las casillas por las que no se puede andar se ignoran, así que el dibujo puede ser más grande que la sala (hasta 128 x 128).

| Campo | Qué es |
|---|---|
| `tiles` o `frames` | Un dibujo, o varios que van saliendo uno tras otro |
| `at` | El centro del dibujo. Con `"anchor": "top_left"`, su casilla de arriba a la izquierda |
| `mode` | `once` (por defecto), `loop` (vuelve al primero) o `ping_pong` (ida y vuelta) |
| `times` | Vueltas completas de `loop` y `ping_pong`. Si falta, sin límite |
| `step_ms` | De un dibujo al siguiente. Por defecto, `warn_ms` + `active_ms` |
| `warn_ms`, `active_ms`, `tick_ms`, `until_reset`, `keep`, `safe`, `style` y lo que hace | Como en `zone` |

## Sitios (`at`)

Un sitio, o una lista de sitios. Un texto:

`"boss"` (donde está ahora), `"home"` (donde empezó), `"victim"` (a quien ataca), `"random"` (un jugador al azar), `"farthest"` (el más lejano), `"each_player"` (uno por jugador).

O un objeto con **uno** de estos orígenes: `from` (los textos de arriba), `mark` (una marca del mapa, con `place` si es de otro lugar) o `x` e `y` (casillas del mapa). Y además, si hace falta:

| Campo | Qué es |
|---|---|
| `dx`, `dy` | Desplazamiento |
| `distance`, `angle` | A esa distancia en esa dirección |
| `scatter` | Al azar hasta esa distancia |
| `count` | Varios: al azar con `scatter`, o en círculo con `distance` |

```json
"at": { "mark": "popa", "dy": 2 }
"at": { "from": "home", "distance": 6, "count": 4 }
"at": [ { "x": 20, "y": 14 }, { "x": 28, "y": 14 } ]
```

Si la marca no existe, la acción se salta y queda un `boss.script_problem` en el registro.

## Recetas

| Idea | Cómo |
|---|---|
| La cubierta arrastra a todos hacia una banda | `push` sin `shape`, con `direction` fija, y una `zone` `line` con `until_reset` en esa banda |
| Nichos seguros mientras la sala hace daño | `zone` con `safe: true` y los nichos en `at` (por marcas) |
| Casillas que se borran | `hazard_map` con `mode: "once"`, `until_reset: true` y un dibujo con las casillas nuevas de cada paso |
| Marea que sube y baja | `hazard_map` con `mode: "ping_pong"`; cada dibujo, una altura. `active_ms` igual a `step_ms` |
| Pasos seguros al compás | `hazard_map` con `safe: true`, `mode: "loop"` y `step_ms` igual al compás |
| Agujas que barren la sala | `zone` `line` con `arms` y `sweep.angle`. `warn_ms` corto y parecido a `step_ms` |
| Reglas que cambian con cada campanada | Una fase por regla, con `duration_ms` y `next` |
| Dos estados de la sala que se turnan | Dos fases que se apuntan con `next`, cada una con su `hazard_map` en `on_enter` |

Dos fases que se turnan y, al 30 %, la última:

```json
"phases": [
  { "id": "vivos",   "duration_ms": 20000, "next": "muertos", "on_enter": [ { "action": "hazard_map", "mode": "loop", "damage": 20, "tiles": [ "##..", "##.." ] } ] },
  { "id": "muertos", "duration_ms": 20000, "next": "vivos",   "on_enter": [ { "action": "hazard_map", "mode": "loop", "damage": 20, "tiles": [ "..##", "..##" ] } ] },
  { "id": "final",   "health_below_pct": 30 }
]
```

## En la plantilla de la criatura

En `creature_templates.json`. Sirve para cualquier criatura, no solo para jefes.

```json
"script": "nao_capitan",
"preferred_range": 7,
"keep_distance": true,
"spells": [
  { "spell_id": 8001, "cooldown_ms": 6000, "initial_ms": 1000, "target": "victim" },
  { "spell_id": 5003, "cooldown_ms": 0, "target": "lowest_ally", "below_health_pct": 50, "phase": "remeros" }
]
```

| Campo | Qué es |
|---|---|
| `spells` | Por orden de preferencia: lanza el primero que esté listo |
| `spells[].cooldown_ms` | **Obligatorio.** 0 = una vez por combate |
| `spells[].initial_ms` | Antes de eso, no |
| `spells[].target` | Como en `cast` |
| `spells[].below_health_pct` | Solo si la salud **de quien lanza** está por debajo |
| `spells[].phase` | Solo en esa fase del guion |
| `preferred_range` | Si tiene hechizos a distancia, pelea desde ahí y a la vista |
| `keep_distance` | Retrocede si se le acercan a menos de la mitad |
| `stationary` | No se mueve nunca |
| `immune_to` | Controles que no le hacen nada: `STUN`, `ROOT`, `FEAR`, `INCAPACITATE`, `SILENCE`, `SLOW`, `SLEEP`. Sin el campo, los de su rango (un jefe, todos); `[]` = ninguno. Cortarle un lanzamiento y provocarlo funciona siempre |
