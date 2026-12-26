# Sonido del juego

Los ambientes y los efectos los genera un programa del repositorio, `tools/audio/`. No hay ninguna grabación ni recurso ajeno, así que no hay licencias que apuntar.

La **música definitiva se hace con Suno** (decisión del autor, 2026-12-25): los prompts están en [`musica-suno.md`](musica-suno.md). Mientras un tema no esté, suena la pieza de `pieces.py`.

## El catálogo y las versiones para elegir

`tools/audio/catalog.txt` lista **todos** los sonidos del juego, los que hay y los que faltan. De cada uno se proponen tres versiones en `tools/audio/candidates/`. Claude elige una por encargo de Freddy, que puede cambiarla en una página:

```
py tools/audio/audition.py render     genera lo que haya cambiado, en client/build/sonido/
py tools/audio/audition.py check      mide las versiones y avisa de las que fallan o se parecen
py tools/audio/audition.py serve      la página: http://localhost:8347
```

La versión que está en el juego la dice `tools/audio/picks.txt` (`parry=A`). Lo que se marca en la página queda en `tools/audio/choices.json` y manda sobre `picks.txt`; después hay que ejecutar `build.py`. `chosen.py` la hace con sus tomas y al mismo volumen que las demás. Cómo se escribe una versión: [`candidates/README.md`](../../tools/audio/candidates/README.md).

## Cómo se genera

```
py tools/audio/build.py               lo que haya cambiado
py tools/audio/build.py --only boss   solo lo que lleve "boss" en el nombre
py tools/audio/build.py --check       falla si los archivos no son los de este código
py -m unittest discover -s tools/audio/tests
```

Hace falta numpy. Con ffmpeg escribe Ogg Vorbis; sin él, WAV mono de 22 kHz, que ocupa mucho más. El resultado va a `client/assets/audio/`, con un `manifest.json` que dice qué hay. El mismo código da siempre el mismo sonido.

| Archivo | Qué hace |
|---|---|
| `synth.py` | Instrumentos (laúd, arpa, salterio, flauta, chirimía, zanfona, viola, coro, campanas…), percusión y eco |
| `score.py` | Lee las partituras y las toca |
| `pieces.py` | Las partituras: melodía, acordes, instrumentos y orden de las partes |
| `ambiences.py` | Los fondos en bucle (`AMBIENCES`) y los de un punto, como un fuego (`PLACES`) |
| `candidates/` y `chosen.py` | Los efectos y fondos del juego: tres versiones de cada uno y cuál se usa |
| `effects.py` | La primera tanda de efectos: piezas que usan las versiones nuevas, y la «versión 0» de la página |
| `master.py` | Volumen final y escritura |
| `measure.py` | Pico, volumen medio y continuidad del bucle |

Los bucles se generan en círculo: la cola de la última nota suena encima del principio. Por eso no se oye el corte.

## Cómo se elige qué suena

- `client/data/ambience.json`: música y fondos de cada zona, mazmorra, posada, jefe y muerte. También los sonidos sueltos de cada sitio (`stray`): una gaviota, un búho o una gota cada 18-40 segundos, alrededor del jugador. Callan con lluvia fuerte, con un jefe y en la muerte.
- `client/data/sounds.json`: volumen, variación de tono, prioridad, alcance y número máximo de cada efecto; qué paso suena en cada suelo y qué voz tiene cada criatura. También qué suena al abrir y cerrar cada ventana (`windows`), al ponerse o usar un objeto (`equip` y `use`, por clase, subclase y ranura) y en cada oficio (`craft`).
- `client/data/spell_sounds.json`: los hechizos, estados y jefes con sonido propio. El de un hechizo sustituye al de su escuela; el de un jefe suena debajo del aviso `danger`, que nunca falta, o en su golpe.

Cada suceso tiene un solo sonido. `ui_sounds.gd` oye botones y ventanas (si lo que hace un botón ya suena, su clic se calla), `event_sounds.gd` lo que cuenta el servidor fuera del combate y `world_sounds.gd` el combate. Nada suena por lo que ya estaba así al entrar en el mundo. Los PNJ saludan y se despiden (la Plañidera, con su llanto), con el tono más alto si son mujeres; si eliges una de sus opciones, no hay despedida.

A la hora de las Brechas todo va por turnos: las campanadas (con el Velo que se rasga debajo), el resultado (ganas, pierdes o, si no participaste, la batalla que se cierra) y, al acabar este, la música de victoria y la crónica.

La prioridad de la música es: jefe, muerte (silencio), mazmorra, posada y zona. Entre pieza y pieza hay un silencio de 45 a 110 segundos para que no canse. Cruzar una frontera no cambia la música hasta pasados 4 segundos.

## Añadir cosas

**Un efecto.** Apúntalo en `catalog.txt`, escribe sus versiones en `candidates/<familia>.py`, di cuál se usa en `picks.txt` y genera con `build.py --only`. Las tomas las decide `chosen.py`. Si no le vale la regla general, dale la suya en `sounds.json`. Se toca con `Audio.play("nombre")` o, en un punto del mundo, `Audio.sfx.play("nombre", posición)`.

**Una zona.** Añade su id a `zones` en `ambience.json`: el nombre de una familia (`"coast"`), o un objeto con la familia y lo que cambia (`{"family": "forest", "climate": "snow"}`).

**Una mazmorra.** Lo mismo en `dungeons`, con `music`, `ambience` y `light`.

**Una pieza.** Añade un `Piece` en `pieces.py`. Cada compás tiene que sumar los tiempos que dice `beats`; si no, da un error con el compás. Debe durar entre 60 y 120 segundos.

**La voz de una criatura.** Pon su arte en `voices` de `sounds.json`. Si no está, se busca por palabras de su nombre (`voices_by_word`). Si varias familias comparten dibujo, manda `voices_by_family`. Las personas hablan con la voz de su raza y su sexo (`voice_by_race` más `_m` o `_f`).

**Un golpe.** Suena según el arma de quien pega (`weapons`, `attacks`) y, si el cuerpo no es de carne, según lo que es (`bodies`, `body_hits`), en `sounds.json`.

**Un objeto que suena.** Dale `"sound": "fire"` (o `forge`, `water`, `veil`) en `shared/data/world_objects.json`.
