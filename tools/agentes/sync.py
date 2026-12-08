"""Genera los subagentes de ODD para cada herramienta a partir de una sola fuente.

Fuente:  tools/agentes/<nombre>.md   (frontmatter: name, description, acceso, modelo_claude)
Salida:  .claude/agents/   Claude Code   (Markdown, lista de herramientas)
         .opencode/agents/ OpenCode      (Markdown, reglas de permisos)
         .gemini/agents/   Gemini CLI    (Markdown, lista de herramientas)
         .codex/agents/    Codex         (TOML, solo instrucciones: el sandbox lo pone la sesión principal)

Uso: python tools/agentes/sync.py          (desde la raíz del repo o desde cualquier sitio)
     python tools/agentes/sync.py --check  (falla si los archivos generados no están al día)

Edita siempre la fuente; los archivos generados se sobrescriben.
"""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SRC = Path(__file__).resolve().parent
NOTE = "Generado por tools/agentes/sync.py a partir de tools/agentes/{name}.md. No lo edites a mano."

# Qué puede hacer cada nivel de acceso en cada herramienta.
CLAUDE_TOOLS = {
    "lectura": "Read, Grep, Glob, Bash",
    "lectura-y-ejecucion": "Read, Grep, Glob, Bash",
    "escritura": "Read, Edit, Write, Grep, Glob, Bash",
}
OPENCODE_PERMISSIONS = {
    # La terminal se permite en todos: el explorador la usa para git y búsquedas,
    # el verificador para ejecutar tests. Editar archivos solo el escritor.
    "lectura": [("edit", "deny"), ("shell", "allow")],
    "lectura-y-ejecucion": [("edit", "deny"), ("shell", "allow")],
    "escritura": [("edit", "allow"), ("shell", "allow")],
}
GEMINI_TOOLS = {
    "lectura": ["read_file", "read_many_files", "grep_search", "glob", "list_directory", "run_shell_command"],
    "lectura-y-ejecucion": ["read_file", "read_many_files", "grep_search", "glob", "list_directory", "run_shell_command"],
    "escritura": None,  # sin lista: hereda todas las herramientas de la sesión principal
}
READ_ONLY_WARNING = {
    "lectura": "IMPORTANTE: eres de solo lectura. No edites, crees ni borres archivos, tampoco desde la terminal.",
    "lectura-y-ejecucion": "IMPORTANTE: puedes ejecutar tests y comandos, pero no edites, crees ni borres archivos del repositorio, tampoco desde la terminal.",
    "escritura": "",
}


def parse(path):
    text = path.read_text(encoding="utf-8")
    if not text.startswith("---"):
        raise SystemExit(f"{path}: falta el frontmatter")
    _, fm, body = text.split("---", 2)
    meta = {}
    for line in fm.strip().splitlines():
        key, _, value = line.partition(":")
        meta[key.strip()] = value.strip()
    for key in ("name", "description", "acceso", "modelo_claude"):
        if not meta.get(key):
            raise SystemExit(f"{path}: falta el campo {key}")
    if meta["acceso"] not in CLAUDE_TOOLS:
        raise SystemExit(f"{path}: acceso desconocido {meta['acceso']}")
    return meta, body.strip() + "\n"


def yaml_str(value):
    # Comillas dobles para que los dos puntos o guiones de la descripción no rompan el YAML.
    return '"' + value.replace("\\", "\\\\").replace('"', '\\"') + '"'


def toml_multiline(value):
    return '"""\n' + value.replace("\\", "\\\\").replace('"""', '\\"\\"\\"') + '"""'


def render(meta, body):
    name, desc, acc = meta["name"], meta["description"], meta["acceso"]
    note = NOTE.format(name=name)
    warning = READ_ONLY_WARNING[acc]
    body_with_warning = (warning + "\n\n" + body) if warning else body
    files = {}

    files[f".claude/agents/{name}.md"] = (
        f"---\nname: {name}\ndescription: {yaml_str(desc)}\ntools: {CLAUDE_TOOLS[acc]}\n"
        f"model: {meta['modelo_claude']}\n---\n<!-- {note} -->\n\n{body}"
    )

    perms = "".join(
        f"  - action: {action}\n    resource: \"*\"\n    effect: {effect}\n"
        for action, effect in OPENCODE_PERMISSIONS[acc]
    )
    files[f".opencode/agents/{name}.md"] = (
        f"---\ndescription: {yaml_str(desc)}\nmode: subagent\npermissions:\n{perms}---\n"
        f"<!-- {note} -->\n\n{body_with_warning}"
    )

    tools = GEMINI_TOOLS[acc]
    tools_yaml = ("tools:\n" + "".join(f"  - {t}\n" for t in tools)) if tools else ""
    files[f".gemini/agents/{name}.md"] = (
        f"---\nname: {name}\ndescription: {yaml_str(desc)}\nkind: local\n{tools_yaml}---\n"
        f"<!-- {note} -->\n\n{body_with_warning}"
    )

    files[f".codex/agents/{name}.toml"] = (
        f"# {note}\n"
        f"name = {yaml_str(name)}\n"
        f"description = {yaml_str(desc)}\n"
        f"developer_instructions = {toml_multiline(body_with_warning)}\n"
    )
    return files


def main():
    check = "--check" in sys.argv
    sources = sorted(p for p in SRC.glob("*.md") if p.name.lower() != "readme.md")
    expected = {}
    for path in sources:
        meta, body = parse(path)
        expected.update(render(meta, body))

    stale = []
    for rel, content in expected.items():
        target = ROOT / rel
        current = target.read_text(encoding="utf-8") if target.exists() else None
        if current != content:
            stale.append(rel)
            if not check:
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_text(content, encoding="utf-8", newline="\n")

    if check:
        if stale:
            print("Subagentes desactualizados (ejecuta python tools/agentes/sync.py):")
            print("\n".join("  " + s for s in stale))
            sys.exit(1)
        print(f"{len(expected)} archivos de subagentes al día")
    else:
        print(f"{len(sources)} agentes, {len(expected)} archivos ({len(stale)} actualizados)")


if __name__ == "__main__":
    main()
