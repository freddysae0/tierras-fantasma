# tools/agentes · subagentes de ODD para todas las herramientas

Una sola fuente por subagente y un script que genera los archivos que lee cada herramienta. **Edita siempre la fuente** (`<nombre>.md` de esta carpeta) y después ejecuta:

```bash
python tools/agentes/sync.py          # regenera todo
python tools/agentes/sync.py --check  # comprueba que lo generado está al día
```

## Fuentes

| Agente | Acceso | Para qué |
|---|---|---|
| [explorador.md](explorador.md) | `lectura` | Exploración de solo lectura; devuelve un mapa con `archivo:línea` |
| [escritor.md](escritor.md) | `escritura` | Implementa una tarea `T#` con tests primero; no hace commits |
| [verificador.md](verificador.md) | `lectura-y-ejecucion` | Verificación independiente de lo de alto riesgo; veredicto por spec |

Frontmatter de cada fuente: `name`, `description` (es lo que lee la sesión principal para decidir cuándo delegar), `acceso` y `modelo_claude`. El cuerpo es el prompt del agente, escrito sin depender de ninguna herramienta.

## Qué genera y cómo se respeta el acceso

| Herramienta | Archivos | Cómo limita al explorador y al verificador |
|---|---|---|
| Claude Code | `.claude/agents/*.md` | Lista de herramientas sin `Edit` ni `Write` |
| OpenCode | `.opencode/agents/*.md` | Regla de permisos `edit: deny` |
| Gemini CLI | `.gemini/agents/*.md` | Lista de herramientas de lectura y terminal |
| Codex | `.codex/agents/*.toml` | Solo con instrucciones: Codex no admite un sandbox propio por agente; el de la sesión principal es el que manda |

En todas, el prompt de los agentes de lectura empieza con un aviso de que no pueden modificar archivos, porque la terminal (que necesitan para `git` y para ejecutar tests) podría escribir igualmente.

## Notas
- **Cursor** no aparece: no se ha podido confirmar en su documentación que admita subagentes por proyecto.
- En **Gemini CLI**, los nombres `read_file`, `grep_search` y `run_shell_command` vienen de su documentación; `read_many_files`, `glob` y `list_directory` son los nombres habituales de sus herramientas, pero conviene confirmarlos con `/agents` la primera vez.
- Los formatos de estas herramientas cambian a menudo. Si una deja de reconocer los archivos, se ajusta `sync.py` y se regenera.
