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
- T1 | S1-S2 | Catálogo, prompts, herramienta y página · principal | en curso | commit: —
- T2 | S3-S4 | `interfaz` y `recompensas` · escritor | pendiente | commit: —
- T3 | S3-S4 | `movimiento` y `oficios` · escritor | pendiente | commit: —
- T4 | S3-S4 | `armas` y `clases_a` · escritor | pendiente | commit: —
- T5 | S3-S4 | `magia` y `clases_b` · escritor | pendiente | commit: —
- T6 | S3-S4 | `bestias` · escritor | pendiente | commit: —
- T7 | S3-S4 | `monstruos` · escritor | pendiente | commit: —
- T8 | S3-S4 | `jefes` y `brechas` · escritor | pendiente | commit: —
- T9 | S3-S4 | `voces` y `ambientes` · escritor | pendiente | commit: —
- T10 | S4 | Meter en el juego lo que elija Freddy, con sus tomas · principal | esperando a que elija | commit: —

## Log
L1. Petición original, palabra por palabra: "Hola, tu trabajo va a ser encargarte de todo el sonido del juego. Vamos a listar absolutamente todo el sonido que necesitamos. Tanto SFX como temas de canciones. Los temas de canciones los vamos a generar con Sonnet. Así que para cada tema de canción necesito el prompt que lo vamos a pasar a Sonnet. No es Sonnet, es SUNO Y pues lista todos los SFX y lo vas a ir CREANDO orquestando con SUBagenteS. Quiero varias versiones por sonido. Y yo te voy a decir cuál me gusta."
L2. Ya había un sintetizador y una primera tanda en `tools/audio/` (juego-completo, T6). Se parte de `jc/integracion` y se aprovecha: la versión actual sale en la página junto a las nuevas.
L3. La música pasa a hacerse con Suno porque lo pide el autor (L1). Es la excepción a "todo el audio se genera en el repo"; mientras no haya tema de Suno, suena la pieza actual.
L4. Los subagentes no oyen: comprueban con medidas y espectros. Quien juzga cómo suena es Freddy.
