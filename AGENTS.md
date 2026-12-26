# AGENTS.md · Tierras Fantasma

Instrucciones para cualquier agente de IA (Claude Code, OpenCode…) que trabaje en este repositorio. Léelo entero antes de tocar nada.

## Qué es

**Tierras Fantasma** (título provisional): un MMO 2D de estilo cartoon. Mundo medieval de 1347, cuando la peste negra rasga el Velo entre nuestro mundo y el Otro Mundo de la mitología, y emergen en el Atlántico las islas fantasma de los mapas medievales. Dos facciones (el **Sello** y el **Velo**) se disputan las **Brechas** en batallas cada 6 horas. Mundo enorme generado por semillas.

Se construye en público, con agentes, como hilo conductor de un curso de YouTube sobre ingeniería de software ("Software Engineer Senior en 2027"), y lo juega la comunidad del canal. El código tiene que ser **legible**: es material del curso.

**Estado actual:** en construcción. El servidor (`server/`, `tools/server.ps1`) tiene authserver HTTPS y worldserver ENet. El cliente (`client/`, `tools/client.ps1`) recorre login, reinos, personajes, mundo por trozos, movimiento libre e interfaz v0.1: contra el servidor real hasta entrar en el reino y, para lo demás, contra un servidor simulado (`--mock`). Comparten protocolo y datos en `shared/`.

## Dónde está cada cosa

| Necesito saber… | Archivo |
|---|---|
| La idea completa: mundo, facciones, clases, razas, profesiones, ciclo de juego, batallas, progresión, versiones | [`docs/diseno/idea.md`](docs/diseno/idea.md) |
| El lore de cada raza, su cronología y **qué clases puede ser cada raza** (y por qué) | [`docs/lore/razas.md`](docs/lore/razas.md) |
| La historia que se juega (trama, personajes, zonas, mazmorras) y cómo se escriben las misiones | [`docs/lore/historia.md`](docs/lore/historia.md) |
| El diseño de las ocho mazmorras: recorrido, jefes y mecánicas | [`docs/diseno/mazmorras.md`](docs/diseno/mazmorras.md) |
| El arte: el estilo cartoon, sus reglas, y el histórico del pixel art y sus licencias | [`docs/arte/guia-de-arte.md`](docs/arte/guia-de-arte.md) |
| El sonido: cómo se genera la música y los efectos, y cómo se añade un sonido, una zona o un clima | [`docs/arte/audio.md`](docs/arte/audio.md), [`tools/audio/`](tools/audio/) |
| La arquitectura multijugador: authserver, worldserver, cuentas y personajes, bases de datos, protocolo, movimiento, batallas, stack del servidor | [`docs/arquitectura/multijugador.md`](docs/arquitectura/multijugador.md) |
| El cliente: pantallas, interfaz, red, mundo, tests y fases | [`docs/arquitectura/cliente.md`](docs/arquitectura/cliente.md) |
| Cuántos jugadores aguanta el servidor y cómo se mide (`tools/carga.ps1`) | [`docs/arquitectura/prueba-de-carga.md`](docs/arquitectura/prueba-de-carga.md) |
| Lo que aprendemos de los emuladores de WoW (TrinityCore, AzerothCore, CMaNGOS) | [`docs/arquitectura/emuladores-wow.md`](docs/arquitectura/emuladores-wow.md) |
| **Cómo trabajamos (ODD): el protocolo que sigues en cada petición** | [`docs/proceso/odd.md`](docs/proceso/odd.md) |
| **El criterio de calidad del juego: las seis reglas que tiene que cumplir para darlo por bueno** | [`docs/proceso/criterio-de-calidad.md`](docs/proceso/criterio-de-calidad.md) |
| Cómo un agente juega solo y arregla lo que está mal (`/jugar`) | [`docs/proceso/bucle-de-calidad.md`](docs/proceso/bucle-de-calidad.md) |
| Documentos de funcionalidades grandes en curso | [`odd/tasks/`](odd/tasks/) |
| Los subagentes de ODD (explorador, escritor, verificador): fuente única y generador para cada herramienta | [`tools/agentes/`](tools/agentes/) |
| Índice de toda la documentación | [`docs/README.md`](docs/README.md) |
| **Todos los assets que hay que pintar** (id, tamaño, versión) y el pipeline de arte | [`docs/arte/catalogo-de-assets.md`](docs/arte/catalogo-de-assets.md), [`tools/art/`](tools/art/) |

## Estructura del monorepo

```
tierras-fantasma/
├── AGENTS.md        este archivo
├── CLAUDE.md        remite aquí
├── .claude/ .opencode/ .gemini/ .codex/   subagentes de ODD generados (no se editan a mano)
├── docs/            diseño, lore, arte, arquitectura y proceso (la fuente de verdad)
├── odd/tasks/       documentos de funcionalidad (ODD) de los trabajos grandes
├── client/          el juego: proyecto Godot (GDScript)
├── server/          authserver y worldserver en C++ (CMake)
├── art/             fuentes del pixel art propio (sprites como datos) y piezas LPC exportadas
└── tools/           scripts: render del pixel art, importación de tiles, utilidades
```

## Decisiones tomadas (no las cambies sin preguntar)

1. **Ante cualquier duda de diseño o arquitectura, haz lo que hace World of Warcraft**: sus flujos y su estructura (cuenta con varios personajes, pantalla de creación, authserver y worldserver, lista de reinos, zonas iniciales por raza, profesiones principales y secundarias, habilidades raciales…). **Nunca copies** sus nombres, su lore, su arte ni sus razas o clases propias (Tauren, Draenei, Worgen, Pandaren, Caballero de la Muerte, Cazador de demonios, Evocador…).
2. **Cliente:** Godot 4.7 con GDScript. Solo dibuja, anima, lee la entrada y enseña la interfaz.
3. **Servidor:** C++ propio (CMake + Build Tools de MSVC), con **autoridad total**. El cliente pide; el servidor valida, decide y avisa. Nunca te fíes de lo que mande el cliente.
4. **Red:** protocolo propio con opcodes sobre **ENet** (`ENetConnection` de Godot) para el juego; el login va por HTTPS. Sin versión web. **No uses** el multijugador de alto nivel de Godot (RPCs, `MultiplayerSynchronizer`, `MultiplayerSpawner`).
5. **Servidor ligero:** el disco del autor es limitado. **Nada de Boost** ni dependencias grandes. Librerías pequeñas y de licencia permisiva (ver la tabla en `multijugador.md`).
6. **Emuladores de WoW:** se estudian para aprender su arquitectura, **nunca se copia su código** (son GPL/AGPL y contaminarían la licencia del servidor).
7. **Arte (redefinido el 2026-12-25):** el mundo es **cartoon vectorial dibujado por código** en el cliente (`client/cartoon/`), en la línea de Among Us: contorno grueso, brazos de goma, cámara inclinada, parallax, sombras y luces. Nada de pixel art nuevo para el mundo. No se usan librerías de arte externas. Reglas en `docs/arte/guia-de-arte.md`.
8. **Licencias de cualquier recurso externo:** solo **CC0, CC-BY u OGA-BY**; en las **fuentes**, también **OFL**. Nada de CC-BY-SA, GPL ni packs de pago. Cada recurso externo se apunta en un archivo de créditos.
9. **Mundo por semilla generado en el servidor** y enviado al cliente por trozos de 64 × 64 casillas.
10. **Proceso de trabajo: ODD (Organic Driven Development)**, el protocolo de Gentle AI. Lo pequeño se hace directamente; lo grande tiene un documento de funcionalidad en `odd/tasks/`. Léelo en [`docs/proceso/odd.md`](docs/proceso/odd.md) y síguelo en cada petición.
11. **Observabilidad desde el día 1:** logs estructurados, métricas y trazas en los servidores.
12. **Seguridad:** contraseñas con Argon2, TLS en todas las conexiones, límite de intentos de login, nunca datos sensibles en los logs.
13. **Sin dinero real** en el juego.
14. **Movimiento libre** (no por casillas), con predicción en el cliente y reconciliación con el servidor.
15. **Login por HTTPS, juego por ENet:** el authserver es un servicio HTTPS (cuentas, lista de reinos, pase al reino); el worldserver habla el protocolo de opcodes sobre ENet. Ver `docs/sistemas/23-protocolo-de-red.md`.
16. **Nivel máximo 60, las 10 clases desde la v0.1, edad mínima como Blizzard** (la edad de consentimiento digital: 14 en España) y **Brechas a las 00:00, 06:00, 12:00 y 18:00 de Madrid**.

## Pendiente de decidir
- Título definitivo.
- Alojamiento de los servidores.
- Acceso abierto o solo para miembros del canal.

Si una tarea depende de algo de esta lista, **pregunta antes de decidir**.

## Convenciones

- **Documentación en español** (España: "vídeo", con tilde). Frases cortas y concretas.
- **Código en inglés** (nombres de variables, funciones, clases, opcodes y comentarios). Los textos que ve el jugador, en español y fuera del código (archivos de textos o contenido en la base de datos).
- **`docs/` es la fuente de verdad.** Si cambias algo del diseño, actualiza el documento correspondiente en el mismo cambio. Si encuentras una contradicción entre documentos, avisa en vez de elegir tú.
- **Contenido por datos, no por código:** objetos, recetas, criaturas, clases y razas viven en datos (JSON o tablas), no escritos a mano en el código.
- **Commits pequeños** por unidad de trabajo, en formato Conventional Commits, en una rama de la funcionalidad. **Push y PR solo cuando la persona lo pida.**
- **Subagentes:** se editan en `tools/agentes/<nombre>.md` y se regeneran con `python tools/agentes/sync.py`. Nunca edites a mano los de `.claude/agents/`, `.opencode/agents/`, `.gemini/agents/` ni `.codex/agents/`.
- **Nada de datos personales** ni secretos en el repositorio (tokens, contraseñas, claves).
- Antes de abrir el juego en una ventana, pregunta: el autor puede estar usando el ordenador para otra cosa.
