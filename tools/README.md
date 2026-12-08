# tools · scripts del proyecto

- [`agentes/`](agentes/): fuente única de los subagentes de ODD y el script que los genera para Claude Code, OpenCode, Gemini CLI y Codex.

- [`art/`](art/): el pipeline del pixel art: render de los `.sprite` a PNG (`build.py`), control de calidad (`checks.py`), hoja de revisión (`review.py`), progreso del catálogo (`catalog.py`) y generadores (`gen_*.py`). Tests: `python -m unittest discover -s tools/art/tests`. Solo necesita Python 3.10 y Pillow.

Aquí irán también la importación de tiles a Godot y utilidades de desarrollo.
