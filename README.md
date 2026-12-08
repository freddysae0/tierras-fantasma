# Tierras Fantasma

MMO 2D en pixel art, ambientado en 1347: la peste negra rasga el Velo entre nuestro mundo y el de la mitología, y en el Atlántico emergen las islas fantasma de los mapas medievales. Dos facciones, batallas cada 6 horas por las Brechas del Velo y un mundo enorme generado por semillas.

Se construye en público con agentes de IA, como parte del curso "Software Engineer Senior en 2027".

**Estado:** diseño. Todavía no hay código.

| Carpeta | Qué hay |
|---|---|
| [`docs/`](docs/) | Diseño, lore, arte, arquitectura y proceso |
| [`odd/tasks/`](odd/tasks/) | Documentos de funcionalidad de los trabajos grandes |
| [`client/`](client/) | El juego (Godot) |
| [`server/`](server/) | authserver y worldserver (C++) |
| [`art/`](art/) | Fuentes del pixel art |
| [`tools/`](tools/) | Scripts del proyecto |

## Cómo trabajamos: ODD

Este proyecto sigue **ODD (Organic Driven Development)**, el protocolo de trabajo con agentes de IA de [Gentle AI](https://github.com/Gentleman-Programming/gentle-ai) (Gentleman Programming). Lo pequeño se queda pequeño y lo grande no pierde el contexto:

1. **Autorizar:** una pregunta o una revisión no cambia código; solo se toca código cuando se pide un cambio.
2. **Explorar** el código y los documentos de `docs/` antes de cambiar nada.
3. **Resolver dudas:** preguntar solo lo que es decisión de la persona.
4. **Clasificar:** **pequeño** si se entiende, el riesgo es acotado y se podría retomar con el `git diff`; si no, **grande**.
5. **Registrar** (solo lo grande): antes de escribir código, un documento de funcionalidad en [`odd/tasks/`](odd/tasks/) con la petición literal, las specs y las tareas.
6. **Implementar tarea a tarea**, con **tests primero** (rojo, verde, refactor) y un commit pequeño por unidad de trabajo.
7. **Cerrar:** resultado verificado, lo que falló o quedó pendiente, y el siguiente paso.

El proceso completo está en [`docs/proceso/odd.md`](docs/proceso/odd.md).

Si eres un agente de IA, empieza por [`AGENTS.md`](AGENTS.md).
