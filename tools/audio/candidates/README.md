# Versiones de cada sonido

Cada familia de `catalog.txt` tiene aquí su módulo, `<familia>.py`, con tres versiones de cada sonido para que Freddy elija una en la página (`py tools/audio/audition.py serve`).

```python
"""Versiones de la familia armas."""
from candidates.kit import *

def parry_a(r): return mix(struck(r, "blade", 900, 0.4, 0.9), (whoosh(r, 0.15, 800, 4000), 0, 0.3))
...
VERSIONS = {
    "parry": {"A": ("Limpia y aguda", parry_a), "B": ("Pesada, con chispas", parry_b), "C": ("Corta y seca", parry_c)},
}
```

En los sonidos con `@bucle` la función devuelve un fondo **que se repite sin corte**, mono o estéreo (2 × n). `ambiences.py` enseña cómo: ruido circular de `synth.noise`, ondas de vueltas enteras con `synth.slow_wave` y sucesos puestos con `synth.add_round`.

## Reglas

1. **Tres ideas, no tres ajustes.** Otro material, otro gesto u otro carácter. Cambiar el tono o el volumen no cuenta. Si ya existe en el juego (`+` en el catálogo), las tres tienen que proponer algo mejor o distinto de lo que hay.
2. **La etiqueta dice en 2-5 palabras en qué se diferencia**, en español y sin tecnicismos: "Madera seca", "Con cadenas".
3. **Por capas:** ataque (lo que se reconoce), cuerpo (el peso) y cola (el sitio). Un tono pelado suena a juego de 8 bits y aquí no pega: la época es 1347. Materiales de verdad: madera, hierro, cuero, pergamino, agua, hueso.
4. **Arranca ya.** Un golpe se oye antes de 20 ms. Lo que se oye mil veces (pasos, botones, golpes) es corto, oscuro y sin melodía.
5. **Que se oiga en un portátil:** lo grave lleva también armónicos medios (`push`, `thump`).
6. **Usa `r`** para que cada toma cambie un poco: el juego guarda varias de la elegida.
7. **Las del mismo grupo van a juego:** abrir y cerrar, o las cuatro voces de una criatura, se reconocen como pareja en cada letra (la A de una pega con la A de la otra).
8. Nada copiado ni imitado de otro juego. Sin archivos de audio de fuera.

## Comprobar

```
py tools/audio/audition.py render --family armas --only parry
py tools/audio/audition.py check  --family armas --only parry
py tools/audio/audition.py look   --family armas --only parry
```

`check` mide duración, arranque, brillo, parecido entre versiones y corte del bucle: no puede quedar ningún `FALLA`, y cada `aviso` se arregla o se explica. `look` saca una imagen con los espectros (hasta 14 sonidos).
