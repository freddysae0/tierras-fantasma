# Documentación

| Carpeta | Documento | De qué trata |
|---|---|---|
| `diseno/` | [idea.md](diseno/idea.md) | La idea completa del juego: mundo, facciones, clases, razas, profesiones, ciclo de juego, progresión y versiones |
| `lore/` | [razas.md](lore/razas.md) | Cronología, historia de cada raza, tierras natales, habilidades raciales y tabla de razas y clases |
| `lore/` | [historia.md](lore/historia.md) | La trama del 1 al 60: qué es el Velo, personajes, qué se descubre en cada zona y mazmorra, y cómo se escriben las misiones |
| `diseno/` | [mazmorras.md](diseno/mazmorras.md) | Las ocho mazmorras: idea, recorrido, jefes y mecánicas de cada una |
| `arte/` | [guia-de-arte.md](arte/guia-de-arte.md) | Qué arte se usa, guía de estilo LPC, cómo se genera el pixel art y licencias |
| `arte/` | [audio.md](arte/audio.md) | La música, los ambientes y los efectos: cómo se generan, cómo se eligen y cómo se añade un sonido o una zona |
| `arte/` | [musica-suno.md](arte/musica-suno.md) | Los temas de música del juego y el prompt de cada uno para Suno (generado por `tools/audio/suno.py`) |
| `arquitectura/` | [multijugador.md](arquitectura/multijugador.md) | authserver y worldserver, cuentas y personajes, bases de datos, protocolo, movimiento, batallas, stack del servidor |
| `arquitectura/` | [cliente.md](arquitectura/cliente.md) | El cliente Godot: flujos de pantallas, interfaz, red, mundo, tests, observabilidad y fases |
| `arquitectura/` | [prueba-de-carga.md](arquitectura/prueba-de-carga.md) | Cuántos jugadores aguanta el worldserver: los bots, cómo se mide, el límite medido y qué lo frena |
| `arquitectura/` | [emuladores-wow.md](arquitectura/emuladores-wow.md) | Lo que aprendemos de TrinityCore, AzerothCore y CMaNGOS |
| `proceso/` | [odd.md](proceso/odd.md) | Cómo trabajamos: Organic Driven Development (ODD) |
| `proceso/` | [criterio-de-calidad.md](proceso/criterio-de-calidad.md) | Las seis reglas que tiene que cumplir el juego para darlo por bueno y cómo se comprueba cada una |
| `proceso/` | [bucle-de-calidad.md](proceso/bucle-de-calidad.md) | El bucle de jugar, mirar, apuntar, arreglar y verificar, y la herramienta que juega sola |
| `arte/` | [catalogo-de-assets.md](arte/catalogo-de-assets.md) | Todas las piezas de arte que hay que pintar: id, tamaño, variantes, versión y orden de producción |

Cuando se añadan documentos nuevos (protocolo de red, esquema de base de datos, decisiones de arquitectura), van en la carpeta que les toque y se apuntan aquí y en [`AGENTS.md`](../AGENTS.md).
