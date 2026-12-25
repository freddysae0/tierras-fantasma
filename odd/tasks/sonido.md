# Sonido: catálogo completo, música y versiones para elegir
Lista de todo el sonido del juego, prompts de Suno para la música y tres versiones de cada efecto para que Freddy elija. Queda fuera: grabar voces con palabras.
Rama: feature/sonido · Tests: `py -m unittest discover -s tools/audio/tests` y `py tools/audio/audition.py check --family <familia>`

## Specs
S1. "Vamos a listar absolutamente todo el sonido que necesitamos. Tanto SFX como temas de canciones".
    Aceptación: `tools/audio/catalog.txt` (efectos y fondos) y `tools/audio/suno.py` (música) cubren interfaz, movimiento, oficios, combate, las 10 clases, criaturas, razas, las 8 mazmorras, Brechas, zonas y capitales.
S2. "para cada tema de canción necesito el prompt que lo vamos a pasar" a SUNO.
    Aceptación: cada tema tiene estilo, estructura y exclusiones listos para copiar en `docs/arte/musica-suno.md` y en la página.
S3. "lista todos los SFX y lo vas a ir CREANDO orquestando con SUBagenteS".
    Aceptación: cada sonido del catálogo se genera con código del repositorio, sin audio de fuera. Comprobación: `audition.py render`.
S4. "Quiero varias versiones por sonido. Y yo te voy a decir cuál me gusta."
    Aceptación: tres versiones distintas de cada sonido, además de la que ya hay en el juego; `audition.py check` sin fallos; una página donde escuchar, elegir y dejar notas, que se guardan en `tools/audio/choices.json`.
S5. Observabilidad: no aplica; es una herramienta de contenido y no cambia nada en los servidores.

## Tasks
- T1 | S1-S2 | Catálogo, prompts, herramienta y página · principal | hecha | commit: 3540cd5
- T2 | S3-S4 | `interfaz` y `recompensas` · escritor | hecha | commit: 8e05ca9
- T3 | S3-S4 | `movimiento` y `oficios` · escritor | hecha | commit: c74f365
- T4 | S3-S4 | `armas` y `clases_a` · escritor | hecha | commit: c1ac315
- T5 | S3-S4 | `magia` y `clases_b` · escritor | hecha | commit: d9c0b73
- T6 | S3-S4 | `bestias` · escritor | hecha | commit: 437a2df
- T7 | S3-S4 | `monstruos` · escritor | hecha | commit: f6933d7
- T8 | S3-S4 | `jefes` y `brechas` · escritor | hecha | commit: c0bdbf6
- T9 | S3-S4 | `voces` y `ambientes` · escritor | hecha | commit: 31e382f
- T10 | S4 | Versiones elegidas al juego: `chosen.py`, `picks.txt`, 1.035 archivos · principal | hecha | commit: 5d54ae1, 10f806e
- T10a | S4 | Conectar combate, hechizos, jefes y voces de razas (`world_sounds.gd`, `spell_sounds.gd`, `state_sounds.gd`, `boss_sounds.gd`, `unit_blow.gd`) · escritor | hecha | commit: 10f806e, 14c4355
- T10b | S4 | Conectar interfaz, premios, oficios, movimiento, Brechas, PNJ, vida suelta y fondos nuevos (`event_sounds.gd`, `ui_sounds.gd`, `stray_sounds.gd`) · escritor | hecha | commit: 10f806e, 14c4355, 414a741
- T11 | S4 | Retirar las voces `human_*`, `goblin_*` y `undead_*` sin sexo y pasar los tests del cliente · principal | hecha | commit: 3cd27e6
- T12 | S4 | Escucharlo en el juego y ajustar volúmenes · Freddy y principal | pendiente: abre una ventana, hay que preguntar | commit: —
- T13 | S2 | Meter los temas de Suno (bucle y volumen) · principal | pendiente de que Freddy los descargue | commit: —

## Log
L1. Petición original, palabra por palabra: "Hola, tu trabajo va a ser encargarte de todo el sonido del juego. Vamos a listar absolutamente todo el sonido que necesitamos. Tanto SFX como temas de canciones. Los temas de canciones los vamos a generar con Sonnet. Así que para cada tema de canción necesito el prompt que lo vamos a pasar a Sonnet. No es Sonnet, es SUNO Y pues lista todos los SFX y lo vas a ir CREANDO orquestando con SUBagenteS. Quiero varias versiones por sonido. Y yo te voy a decir cuál me gusta."
L2. Ya había un sintetizador y una primera tanda en `tools/audio/` (juego-completo, T6). Se parte de `jc/integracion` y se aprovecha: la versión actual sale en la página junto a las nuevas.
L3. La música pasa a hacerse con Suno porque lo pide el autor (L1). Es la excepción a "todo el audio se genera en el repo"; mientras no haya tema de Suno, suena la pieza actual.
L4. Los subagentes no oyen: comprueban con medidas y espectros. Quien juzga cómo suena es Freddy.
L5. 2026-12-25, Freddy: "Confío en ti plenamente para que elijas el mejor. Y lo uses." Claude elige en `picks.txt`; lo que Freddy marca en la página (`choices.json`) manda.
L6. Godot no se lanza sobre la copia de F: (tarda más de una hora). Se prueba en una copia en el SSD con `client/build/sonido/probar.sh`, que está fuera de git.
L7. Hechos pero sin conectar, porque el cliente no se entera de que ocurren: cuenta atrás (`countdown_*`), cofres (`chest_*`), sellado de la sala de un jefe (`door_seal`), desollar, pesca, montar a caballo, trampas (`trap_*`), templar en la herrería, `scribe_draw`, los dos finales del Corazón (`heart_open`, `heart_close`) y las risas de cada raza (`*_laugh`).
