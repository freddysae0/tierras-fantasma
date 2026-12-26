# tools · scripts del proyecto

- [`agentes/`](agentes/): fuente única de los subagentes de ODD y el script que los genera para Claude Code, OpenCode, Gemini CLI y Codex.

- [`art/`](art/): el pipeline del pixel art: render de los `.sprite` a PNG (`build.py`), control de calidad (`checks.py`), hoja de revisión (`review.py`), progreso del catálogo (`catalog.py`) y generadores (`gen_*.py`). Tests: `python -m unittest discover -s tools/art/tests`. Solo necesita Python 3.10 y Pillow.

- [`content/`](content/): el contenido de `server/data`. `check.py` comprueba referencias, ids, textos, iconos, economía y que haya criaturas, equipo y hechizos en cada nivel (y avisa de dónde faltan misiones); `balance.py` simula cuánto tarda y cómo acaba cada clase del 1 al 60; `items.py` genera el equipo. Tests: `python tools/content/tests/test_check.py` (también en `ctest`, `content_checked`).
- [`audio/`](audio/): el sintetizador que genera toda la música, los ambientes y los efectos (`build.py`). Tests: `py -m unittest discover -s tools/audio/tests`. Necesita numpy y, para escribir Ogg, ffmpeg. Ver [`docs/arte/audio.md`](../docs/arte/audio.md).

- `turno.ps1`: ejecuta una orden pesada (compilar, tests, Godot) por turnos y con prioridad baja, para que varios agentes en paralelo no agoten la memoria.

- `carga.ps1`: cuántos jugadores aguanta el worldserver, con bots sin gráficos ([`prueba-de-carga.md`](../docs/arquitectura/prueba-de-carga.md)). Tests: `py -m unittest discover -s tools/tests`.

- `jugar.ps1`: el juego se juega solo y deja capturas e informe ([`bucle-de-calidad.md`](../docs/proceso/bucle-de-calidad.md)). Con `-Multijugador` usa `multijugador.py`, que abre tres clientes a la vez; con `-Botin`, los tres se reparten el botín (`partida_botin.py`); con `-Viaje`, un personaje cruza el mar en barco (`al_muelle.py`); con `-Social`, dos prueban la hermandad, la fama, la privacidad y los canales. Tests: `py -m unittest discover -s tools/tests`.

- `tf_playthrough` (en `server/tools/playthrough/`): un personaje juega solo del 1 al 60 contra el servidor de verdad, sin cliente. Ver [`server/README.md`](../server/README.md).

Aquí irán también la importación de tiles a Godot y utilidades de desarrollo.
