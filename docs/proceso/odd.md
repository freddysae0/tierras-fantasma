# Proceso: Organic Driven Development (ODD)

**Así trabajamos en este repositorio, personas y agentes.** Todo cambio pasa por este protocolo.

ODD es el protocolo de trabajo con agentes de IA de **Gentleman Programming** (Alan Buscaglia), parte de su ecosistema open source **Gentle AI** (licencia MIT). Este documento lo resume con nuestras palabras y lo adapta al proyecto; la fuente manda en caso de duda.

## La idea en una frase

**Lo pequeño se queda pequeño y lo grande no pierde el contexto.** Un cambio entendido y de poco riesgo se hace directamente, sin plan ni documentos. Un trabajo grande y autorizado tiene **un único documento de funcionalidad** que guarda la petición tal cual, las specs y las tareas, para poder retomarlo en otra sesión sin reconstruir nada.

Nace como respuesta a los procesos tipo Spec-Driven Development aplicados a todo: obligar a planificar y documentar un cambio de tres líneas es lento y caro, y parafrasear la petición en cada traspaso entre agentes hace que se pierdan requisitos.

## El protocolo (se aplica a todas las peticiones)

1. **Autorizar.** ¿La petición pide un cambio? Preguntas, explicaciones, revisiones y propuestas son **solo lectura**: se responde sin tocar código.
2. **Explorar.** Antes de cambiar nada, leer el código y los requisitos existentes, en proporción a lo que se pide (los documentos de `docs/` son la fuente de verdad).
3. **Resolver la incertidumbre.** Investigar solo lo que haga falta, cuestionar como mucho una premisa importante que no esté probada, y **preguntar a la persona solo si queda una decisión que es suya** (las de la lista "Pendiente de decidir" de `AGENTS.md` lo son siempre).
4. **Clasificar el tamaño.** No por número de archivos ni de líneas, sino por **comprensión, riesgo y si se puede retomar**:
   - **Pequeño:** se entiende, el riesgo está acotado y se podría retomar solo con la petición y el `git diff`. Se hace directamente: sin subagentes y sin documento de funcionalidad.
   - **Grande:** solo cuando falla esa prueba de retomarlo: varias sesiones, esperas externas o requisitos demasiado largos para sobrevivir a una compactación del contexto.
5. **Registrar antes de escribir** (solo trabajo grande). Antes de tocar el primer archivo de código se crea el documento de funcionalidad en `odd/tasks/<nombre-de-la-funcionalidad>.md` y se avisa en una línea de qué documento se creó y cuántas tareas tiene.
6. **Implementar tarea a tarea.** Cada tarea por el camino más simple que sirva, **primero el test** cuando aplica, y marcada como hecha **solo con prueba observada**. Commits pequeños y revisables (unas 400 líneas como orientación, no como límite) en una rama de la funcionalidad, con tests y documentación junto al cambio y mensaje en formato Conventional Commits. El documento apunta el commit de cada tarea.
7. **Cerrar.** Informar del resultado verificado, de cualquier comprobación fallida o pendiente, y del siguiente paso.

## El documento de funcionalidad

Un solo archivo por funcionalidad grande: `odd/tasks/<nombre>.md` (plantilla en [`odd/tasks/_plantilla.md`](../../odd/tasks/_plantilla.md)). Siempre con este orden:

1. **Cabecera corta:** qué es y su alcance.
2. **`## Specs`:** requisitos numerados `S1`, `S2`… que **citan literalmente** lo que pidió la persona (textos, mensajes de error, ejemplos), con criterios de aceptación y cómo comprobarlos.
3. **`## Tasks`:** una línea por tarea: `T1 | S1-S2 | descripción y quién la hace | estado | commit`.
4. **`## Log`** (siempre al final): `L1` es la petición original **palabra por palabra**; después se añaden correcciones, decisiones, pruebas y su porqué.

Reglas:
- **Nunca se parafrasea la petición.** Cuando se delega una tarea en un subagente, recibe la referencia al documento, su tarea y sus `S#`, no un resumen. Lee hasta `## Log` y dice qué specs ha cubierto.
- **Si cambia un requisito**, se reescribe solo la spec afectada y se reabre solo su tarea. Lo ya hecho y válido se conserva.
- Una revisión o una verificación **no amplía el alcance por sí sola**: el alcance nuevo lo autoriza la persona.

## Tests primero

Cuando existe un test ejecutable relevante y un resultado esperado claro:

1. **ROJO:** un test que falla por cada regla pedida, comprobando sus efectos observables (salida, datos guardados, mensajes) a través de la interfaz pública.
2. **VERDE:** el cambio mínimo que lo hace pasar.
3. **REFACTOR** con los tests en verde.

Además, por cada comando o comportamiento existente que comparte el código tocado, un test que demuestra que sigue funcionando como antes. Nada de tests de relleno. Si no hay un test que tenga sentido, se explica la excepción y se hacen las comprobaciones funcionales que apliquen.

En este proyecto:
- **Servidor C++:** tests con doctest; el comando para ejecutarlos se apunta en el documento de funcionalidad.
- **Cliente Godot:** tests de la lógica en GDScript (cuando haya un runner definido) y comprobaciones funcionales del juego. **Antes de abrir una ventana del juego, preguntar** (ver `AGENTS.md`).
- **Protocolo cliente-servidor:** tests de cada opcode (aceptado, rechazado por estado, datos inválidos).

## Delegar solo con un motivo

Un subagente cuesta una sesión nueva, lecturas sin caché y un traspaso. Se delega solo cuando se puede nombrar el motivo:

| Motivo | Cuándo |
|---|---|
| **Exploración** | Entender el problema necesita más que una tanda corta de lecturas; el explorador (solo lectura) devuelve un mapa breve con `archivo:línea` como prueba |
| **Escritores en paralelo** | Dos o más partes independientes, que no tocan los mismos archivos y que llevan varios minutos cada una |
| **Relevo de contexto** | Una sesión larga pasa la siguiente parte acotada a un trabajador nuevo |
| **Verificador independiente** | El cambio toca algo de alto riesgo: datos, seguridad, contratos compartidos (como el protocolo de red), concurrencia o despliegue, o no hay test que detectaría una regresión |

Ante la duda, se trabaja directamente. El tamaño de la tarea o el número de archivos nunca deciden por sí solos.

### Los roles y sus subagentes

| Rol | Qué hace | Dónde está definido | Herramientas |
|---|---|---|---|
| **principal** | La sesión que trabaja con la persona: autoriza, explora, clasifica, crea el documento, implementa lo que no delega, hace los commits y cierra | No necesita archivo | Todas |
| **explorador** | Exploración de solo lectura; devuelve un mapa breve con `archivo:línea` | [`tools/agentes/explorador.md`](../../tools/agentes/explorador.md) | Leer y buscar (sin editar) |
| **escritor** | Implementa una tarea `T#` con tests primero; escritores en paralelo o relevo de contexto. No hace commits | [`tools/agentes/escritor.md`](../../tools/agentes/escritor.md) | Leer, editar, ejecutar |
| **verificador** | Verificación independiente de lo de alto riesgo; veredicto por spec | [`tools/agentes/verificador.md`](../../tools/agentes/verificador.md) | Leer y ejecutar (sin editar) |

Cada subagente tiene **una sola fuente** en `tools/agentes/`, y `python tools/agentes/sync.py` genera las versiones para Claude Code (`.claude/agents/`), OpenCode (`.opencode/agents/`), Gemini CLI (`.gemini/agents/`) y Codex (`.codex/agents/`). Detalles en [`tools/agentes/README.md`](../../tools/agentes/README.md).

El principal es quien decide delegar, y solo con uno de los motivos de la tabla anterior. Cada subagente recibe la ruta del documento, su tarea y sus `S#`, nunca un resumen.

## Publicar

- Los commits locales por unidad de trabajo forman parte del protocolo.
- **Hacer push o abrir un PR solo cuando la persona lo pida.** Si la funcionalidad pasa de unas 400 líneas, se pregunta cómo trocearla en PRs.

## Encaje con el resto del proyecto

- **Observabilidad:** sigue siendo obligatoria (ver `docs/arquitectura/multijugador.md`). En las funcionalidades grandes, el documento incluye como spec qué eventos y métricas emite el cambio y cómo se comprobará en producción.
- **Diseño:** las specs de un documento de funcionalidad nunca contradicen `docs/`. Si un cambio altera el diseño, se actualiza el documento de `docs/` correspondiente en la misma tarea.

## Ejemplos en este proyecto

| Petición | Tamaño | Qué se hace |
|---|---|---|
| "¿Cómo funciona el login?" | Solo lectura | Se explica, sin tocar nada |
| "Cambia el nombre del reino a Brumaria" | Pequeño | Se cambia directamente, con su test si aplica, y un commit |
| "Corrige que el orco no pueda ser chamán" | Pequeño | Test rojo con la regla, arreglo, test verde, commit |
| "Implementa la creación de personajes" | Grande | Documento `odd/tasks/creacion-de-personajes.md`, tareas por partes (opcodes, validación, base de datos, pantalla de Godot), commits por tarea |
| "Implementa las batallas cada 6 horas" | Grande | Documento propio; la resolución de batallas y la concurrencia van con verificador independiente |

## Fuentes
- [Gentle AI (GitHub, licencia MIT)](https://github.com/Gentleman-Programming/gentle-ai), sección "ODD — Keep small work small" del README.
- [Documentación de ODD en Gentle AI](https://github.com/Gentleman-Programming/gentle-ai/blob/main/docs/usage.md#organic-driven-development-odd).
- [Reglas de delegación de Gentle AI](https://github.com/Gentleman-Programming/gentle-ai/blob/main/docs/trigger-rules.md).
- [Playlist "Gentle AI: el ecosistema (ODD, RDD, Engram y Gentle Shell)"](https://www.youtube.com/playlist?list=PLXvzl0zFBWGs).
