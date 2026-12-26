"""Genera el código de los opcodes a partir de shared/protocol/opcodes.json.

Fuente:  shared/protocol/opcodes.json           (núcleo: 0x0001-0x00FF)
         shared/protocol/opcodes/NN-sistema.json (uno por sistema de docs/sistemas/,
                                                  cada uno con su rango 0xNN00-0xNNFF)
Salidas: server/src/common/opcodes.hpp   (C++)
         client/net/opcodes.gd            (GDScript, clase Opcodes)
         client/data/*.json               (copias de shared/data/ para el cliente)

Uso: python tools/protocol/gen.py          regenera los archivos
     python tools/protocol/gen.py --check  falla si alguno está desactualizado (lo usan los tests)

No edites los archivos generados: edita opcodes.json.
"""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / "shared" / "protocol" / "opcodes.json"
SYSTEMS_DIR = ROOT / "shared" / "protocol" / "opcodes"

TYPES = {"u8", "u16", "u32", "u64", "i32", "f32", "string", "bytes", "array"}
# bytes: u16 de longitud + bytes. array: u8 con el número de elementos y, para
# cada uno, los campos de "of" (que no pueden ser otro array).
STATES = ["unauthenticated", "authenticated", "in_world"]
DIRECTIONS = {"client_to_server", "server_to_client"}
SERVICES = {"authserver", "worldserver"}
ENUM_TYPES = {"u8", "u16", "u32"}
NAME_RE = re.compile(r"^(CMSG|SMSG)_[A-Z0-9_]+$")


def check_fields(fields, enums, problems, nested):
    for field in fields:
        if field["type"] not in TYPES:
            problems.append(f"tipo desconocido en {field['name']}: {field['type']}")
        if field["type"] == "array":
            if nested:
                problems.append(f"{field['name']}: un array no puede ir dentro de otro")
            elif not field.get("of"):
                problems.append(f"{field['name']}: un array necesita sus campos en \"of\"")
            else:
                check_fields(field["of"], enums, problems, nested=True)
        if "enum" in field:
            enum = enums.get(field["enum"])
            if enum is None:
                problems.append(f"enum desconocido en {field['name']}: {field['enum']}")
            elif enum["type"] != field["type"]:
                problems.append(f"{field['name']}: el tipo no coincide con el de su enum {field['enum']}")


def field_summary(field):
    if field["type"] == "array":
        return f"{field['name']}:[" + ", ".join(field_summary(f) for f in field["of"]) + "]"
    return f"{field['name']}:{field.get('enum', field['type'])}"


def gd_field(field):
    if field["type"] == "array":
        return f'["{field["name"]}", "array", [' + ", ".join(gd_field(f) for f in field["of"]) + "]]"
    return f'["{field["name"]}", "{field["type"]}"]'


def read_sources():
    """Une opcodes.json con los archivos por sistema. Cada archivo de sistema
    declara su rango y solo puede usar valores dentro de él: así cada sistema
    añade opcodes sin tocar los archivos de los demás."""
    data = json.loads(SOURCE.read_text(encoding="utf-8"))
    for op in data["opcodes"]:
        if not 0 < int(op["opcode"], 16) <= 0xFF:
            raise SystemExit(f"opcodes.json, {op['name']}: el núcleo solo usa 0x0001-0x00FF")
    data.setdefault("enums", {})
    for path in sorted(SYSTEMS_DIR.glob("*.json")) if SYSTEMS_DIR.exists() else []:
        part = json.loads(path.read_text(encoding="utf-8"))
        low, high = (int(v, 16) for v in part["range"])
        for enum_name, enum in part.get("enums", {}).items():
            if enum_name in data["enums"]:
                raise SystemExit(f"{path.name}: el enum {enum_name} ya existe")
            data["enums"][enum_name] = enum
        for op in part.get("opcodes", []):
            if not low <= int(op["opcode"], 16) <= high:
                raise SystemExit(f"{path.name}, {op['name']}: fuera del rango {part['range']}")
            data["opcodes"].append(op)
    data["opcodes"].sort(key=lambda op: int(op["opcode"], 16))
    return data


def load():
    data = read_sources()
    enums = data.get("enums", {})
    for enum_name, enum in enums.items():
        if enum["type"] not in ENUM_TYPES or not enum["values"] or len(set(enum["values"])) != len(enum["values"]):
            raise SystemExit(f"opcodes.json, enum {enum_name}: tipo u8/u16/u32 y valores no vacíos ni repetidos")
    seen_names, seen_values = set(), set()
    for op in data["opcodes"]:
        name, value = op["name"], int(op["opcode"], 16)
        problems = []
        if not NAME_RE.match(name):
            problems.append("el nombre debe empezar por CMSG_ o SMSG_ y ir en mayúsculas")
        if name in seen_names or value in seen_values:
            problems.append("nombre o valor repetido")
        if not 0 < value <= 0xFFFF:
            problems.append("el valor debe caber en u16 y no ser 0")
        if op["direction"] not in DIRECTIONS:
            problems.append(f"dirección desconocida: {op['direction']}")
        if (op["direction"] == "client_to_server") != name.startswith("CMSG_"):
            problems.append("CMSG_ va de cliente a servidor y SMSG_ de servidor a cliente")
        if op.get("service", "worldserver") not in SERVICES:
            problems.append(f"service desconocido: {op.get('service')}")
        if op["state"] not in STATES:
            problems.append(f"estado desconocido: {op['state']}")
        check_fields(op.get("fields", []), enums, problems, nested=False)
        if problems:
            raise SystemExit(f"opcodes.json, {name}: " + "; ".join(problems))
        seen_names.add(name)
        seen_values.add(value)
    return data


def cpp_header(data):
    note = "// GENERADO por tools/protocol/gen.py a partir de shared/protocol/opcodes*.json. No lo edites a mano."
    lines = [note, "#pragma once", "", "#include <cstdint>", "", "namespace tf {", ""]
    lines.append(f"constexpr std::uint32_t kProtocolVersion = {data['version']};")
    lines.append("")
    for enum_name, enum in data.get("enums", {}).items():
        lines.append(f"// {enum.get('doc', '')}".rstrip())
        lines.append(f"enum class {enum_name} : std::{enum['type'].replace('u', 'uint')}_t {{")
        for i, value in enumerate(enum["values"]):
            lines.append(f"    {value} = {i},")
        lines.append("};")
        lines.append("")
    lines.append("enum class Opcode : std::uint16_t {")
    for op in data["opcodes"]:
        fields = ", ".join(field_summary(f) for f in op.get("fields", [])) or "sin campos"
        service = op.get("service", "worldserver")
        lines.append(f"    {op['name']} = 0x{int(op['opcode'], 16):04X},  // {service} · {fields}")
    lines.append("};")
    lines.append("")
    lines.append("// Minimum session state, as declared in opcodes.json:")
    lines.append("// 0 = unauthenticated, 1 = authenticated, 2 = in_world.")
    lines.append("inline constexpr std::uint8_t opcode_min_state(Opcode opcode) {")
    lines.append("    switch (opcode) {")
    for op in data["opcodes"]:
        lines.append(f"        case Opcode::{op['name']}: return {STATES.index(op['state'])};")
    lines.append("    }")
    lines.append("    return 0xFF;")
    lines.append("}")
    lines.append("")
    lines.append("inline constexpr const char* opcode_name(Opcode opcode) {")
    lines.append("    switch (opcode) {")
    for op in data["opcodes"]:
        lines.append(f"        case Opcode::{op['name']}: return \"{op['name']}\";")
    lines.append("    }")
    lines.append("    return \"UNKNOWN\";")
    lines.append("}")
    lines.append("")
    lines.append("}  // namespace tf")
    return "\n".join(lines) + "\n"


TAB = "\t"  # GDScript indents with tabs


def gdscript(data):
    """client/net/opcodes.gd: constantes, enums y el esquema de campos de cada
    opcode, que PacketCodec usa para leer y escribir los paquetes."""
    lines = [
        "# GENERADO por tools/protocol/gen.py a partir de shared/protocol/opcodes.json. No lo edites a mano.",
        "class_name Opcodes",
        "extends RefCounted",
        "",
        f"const PROTOCOL_VERSION := {data['version']}",
        "",
        "## Session states, lowest to highest (as declared in opcodes.json).",
    ]
    for i, state in enumerate(STATES):
        lines.append(f"const STATE_{state.upper()} := {i}")
    lines.append("")
    for enum_name, enum in data.get("enums", {}).items():
        if enum.get("doc"):
            lines.append(f"## {enum['doc']}")
        values = ", ".join(f"{v} = {i}" for i, v in enumerate(enum["values"]))
        lines.append(f"enum {enum_name} {{ {values} }}")
        lines.append("")
    for op in data["opcodes"]:
        service = op.get("service", "worldserver")
        lines.append(f"const {op['name']} := 0x{int(op['opcode'], 16):04X}  # {service}")
    lines.append("")

    def table(title, const, value_of):
        lines.append(f"## {title}")
        lines.append(f"const {const} := {{")
        for op in data["opcodes"]:
            lines.append(f"{TAB}{op['name']}: {value_of(op)},")
        lines.append("}")
        lines.append("")

    table("Opcode -> name.", "NAMES", lambda op: f'"{op["name"]}"')
    table("Opcode -> minimum session state in which it is accepted.", "MIN_STATE",
          lambda op: f"STATE_{op['state'].upper()}")
    table("Opcode -> service that handles it.", "SERVICE", lambda op: f'"{op.get("service", "worldserver")}"')
    table("Opcode -> fields in wire order: [name, type] or [name, \"array\", [element fields]].", "FIELDS",
          lambda op: "[" + ", ".join(gd_field(f) for f in op.get("fields", [])) + "]")
    lines.append("")
    lines.append("static func name_of(opcode: int) -> String:")
    lines.append(TAB + 'return NAMES.get(opcode, "UNKNOWN_0x%04X" % opcode)')
    lines.append("")
    lines.append("")
    lines.append("static func is_known(opcode: int) -> bool:")
    lines.append(TAB + "return NAMES.has(opcode)")
    return "\n".join(lines) + "\n"


def shared_copy(name):
    """El proyecto Godot no puede leer fuera de client/: copia de un archivo de
    shared/data/ en client/data/ (el --check comprueba que es idéntica)."""
    def render(_data):
        return (ROOT / "shared" / "data" / name).read_text(encoding="utf-8")
    return render


CLASS_CODES = ["warrior", "paladin", "hunter", "rogue", "priest", "shaman", "mage", "warlock", "druid", "monk"]


def client_spells(_data):
    """client/data/spells.json: lo que el cliente necesita de cada hechizo para
    la barra de acción y el libro (server/data/s06_spells): nombre y
    descripción, clase, objetivo, alcance, tiempo de lanzamiento, coste e icono.
    El icono es el icon_key del hechizo (elegido por su significado); si falta,
    uno de los 8 icon.skill.<clase>@* del arte en orden de nivel."""
    base = ROOT / "server" / "data" / "s06_spells"
    texts = json.loads((base / "texts_es.json").read_text(encoding="utf-8"))
    for path in sorted((base / "texts_es").glob("*.json")):
        texts.update(json.loads(path.read_text(encoding="utf-8")))
    icons_dir = ROOT / "client" / "assets" / "icons"
    out = {}
    for path in sorted((base / "spells").glob("*.json")):
        raw = json.loads(path.read_text(encoding="utf-8"))
        spells = raw if isinstance(raw, list) else raw.get("spells", [])
        spells = sorted(spells, key=lambda sp: (sp.get("spell_level", 0), sp["spell_id"]))
        icon_names = []
        for sp in spells:
            code = CLASS_CODES[sp["class_id"] - 1] if 1 <= sp.get("class_id", 0) <= 10 else ""
            if code and not icon_names:
                icon_names = sorted(f.stem for f in icons_dir.glob(f"icon.skill.{code}@*.png")) if icons_dir.exists() else []
        passive_count = 0
        for i, sp in enumerate(spells):
            text = texts.get(str(sp["spell_id"]), {})
            passive = "PASSIVE" in sp.get("attributes", [])
            icon = sp.get("icon_key") or (icon_names[(i - passive_count) % len(icon_names)] if icon_names and not passive else "")
            passive_count += int(passive)
            out[str(sp["spell_id"])] = {
                "name": text.get("name", str(sp["spell_id"])), "description": text.get("description", ""),
                "class_id": sp.get("class_id", 0), "level": sp.get("spell_level", 1), "target_type": sp.get("target_type", "SELF"),
                "range": sp.get("range", 0), "cast_time_ms": sp.get("cast_time_ms", 0), "power_cost": sp.get("power_cost", 0),
                "power_type": sp.get("power_type", ""), "passive": passive, "icon": icon, "school": sp.get("school", ""),
            }
    return json.dumps({"notes": "Generado por tools/protocol/gen.py desde server/data/s06_spells. No lo edites a mano.", "spells": out},
                      ensure_ascii=False, indent=1) + "\n"


GENERATED = "Generado por tools/protocol/gen.py desde {}. No lo edites a mano."


def server_json(name):
    return json.loads((ROOT / "server" / "data" / name).read_text(encoding="utf-8"))


def client_json(source, content):
    return json.dumps({"notes": GENERATED.format("server/data/" + source), **content}, ensure_ascii=False, indent=1) + "\n"


def client_zones(_data):
    """client/data/zones.json: nombre y rango de nivel de cada zona, para el mapa grande."""
    zones = {str(z["zone_id"]): {k: z.get(k, 0) for k in ("name", "min_level", "max_level", "owner", "map_id")}
             for z in server_json("s17_zones/zones.json")["zones"]}
    return client_json("s17_zones", {"zones": zones})


def client_talents(_data):
    """client/data/talents.json: clase -> filas (niveles 10 a 60) de 3 hechizos."""
    classes = {}
    for path in sorted((ROOT / "server" / "data" / "s06_spells" / "spells").glob("*.json")):
        raw = json.loads(path.read_text(encoding="utf-8"))
        for t in sorted(raw.get("talents", []) if isinstance(raw, dict) else [], key=lambda t: (t["row"], t["column"])):
            rows = classes.setdefault(str(t["class_id"]), [])
            while len(rows) <= t["row"]:
                rows.append([])
            rows[t["row"]].append(t["spell_id"])
    return client_json("s06_spells", {"classes": classes})


def client_professions(_data):
    """client/data/professions.json: profesiones que ya se pueden aprender (v0.1),
    rangos, quién las enseña y recetas. El servidor no manda la lista de un
    instructor de profesión: el cliente la saca de aquí y el servidor valida."""
    raw = server_json("s13_professions/professions.json")
    professions = [p for p in raw["professions"] if p.get("min_game_version", 1) <= 1]
    known = {p["profession_id"] for p in professions}
    recipes = [r for r in server_json("s13_professions/recipes.json")["recipes"] if r["profession_id"] in known]
    trainers = [t for t in raw["trainers"] if t["profession_id"] in known]
    return client_json("s13_professions", {
        "professions": professions, "ranks": raw["ranks"], "trainers": trainers, "recipes": recipes})


def client_achievements(_data):
    """client/data/achievements.json: categorías, logros con sus criterios, títulos y nombres de las temporadas."""
    raw = server_json("s20_progression/achievements.json")
    titles = server_json("s20_progression/titles.json")["titles"]
    seasons = server_json("s20_progression/seasons.json")["seasons"]
    return client_json("s20_progression", {
        "categories": raw["categories"], "achievements": raw["achievements"],
        "titles": [{k: t[k] for k in ("id", "text_male", "text_female", "position")} for t in titles],
        "seasons": [{k: s[k] for k in ("season_id", "name")} for s in seasons],
    })


# Destinos: ruta relativa a la raíz -> función que genera su contenido.
TARGETS = {
    "server/src/common/opcodes.hpp": cpp_header,
    "client/net/opcodes.gd": gdscript,
    "client/data/characters.json": shared_copy("characters.json"),
    "client/data/terrain.json": shared_copy("terrain.json"),
    "client/data/world_objects.json": shared_copy("world_objects.json"),
    "client/data/spells.json": client_spells,
    "client/data/reputation.json": shared_copy("reputation.json"),
    "client/data/zones.json": client_zones,
    "client/data/talents.json": client_talents,
    "client/data/professions.json": client_professions,
    "client/data/achievements.json": client_achievements,
}


def main():
    check = "--check" in sys.argv
    data = load()
    stale = []
    for rel, render in TARGETS.items():
        target = ROOT / rel
        content = render(data)
        current = target.read_text(encoding="utf-8") if target.exists() else None
        if current != content:
            stale.append(rel)
            if not check:
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_text(content, encoding="utf-8", newline="\n")
    if check:
        if stale:
            print("Opcodes generados desactualizados (ejecuta python tools/protocol/gen.py):")
            print("\n".join("  " + s for s in stale))
            sys.exit(1)
        print(f"{len(TARGETS)} archivos de opcodes al día ({len(data['opcodes'])} opcodes)")
    else:
        print(f"{len(data['opcodes'])} opcodes, {len(TARGETS)} archivos ({len(stale)} actualizados)")


if __name__ == "__main__":
    main()
