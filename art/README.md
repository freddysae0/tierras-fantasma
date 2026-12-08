# art · fuentes del pixel art

- **Arte propio** (todo lo que no son personajes): cada pieza se guarda como datos (cuadrícula de colores de una paleta fija) y un script de `tools/` la convierte en PNG y tilesets.
- **Personajes LPC:** piezas exportadas del generador LPC con licencias CC0, CC-BY u OGA-BY, con su archivo de créditos.

Guía de estilo y reglas en [`docs/arte/guia-de-arte.md`](../docs/arte/guia-de-arte.md).

Estructura:
- `palettes/lpc.json`: la paleta fija.
- `sprites/<grupo>/*.sprite`: las piezas como texto (formato en `tools/art/sprite.py`).
- `build/`: PNG y hojas de revisión generadas por `tools/art/` (no se versiona).

Qué hay que pintar: [`docs/arte/catalogo-de-assets.md`](../docs/arte/catalogo-de-assets.md).

**Estado:** lotes 1a y 1b hechos: texturas de terreno v0.1 (9 texturas de 128 × 128), transiciones v0.1 (9 parejas × 16 formas) y 26 calcomanías de suelo.
