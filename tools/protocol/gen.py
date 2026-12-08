"""Genera el código de los opcodes a partir de shared/protocol/opcodes.json.

Fuente:  shared/protocol/opcodes.json           (núcleo: 0x0001-0x00FF)
         shared/protocol/opcodes/NN-sistema.json (uno por sistema de docs/sistemas/,
                                                  cada uno con su rango 0xNN00-0xNNFF)
Salidas: server/src/common/opcodes.hpp   (C++)
         (el cliente añadirá client/net/opcodes.gd como otro destino)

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

TYPES = {"u8", "u16", "u32", "u64", "i32", "f32", "string"}
STATES = ["unauthenticated", "authenticated", "in_world"]
DIRECTIONS = {"client_to_server", "server_to_client"}
SERVICES = {"authserver", "worldserver"}
ENUM_TYPES = {"u8", "u16", "u32"}
NAME_RE = re.compile(r"^(CMSG|SMSG)_[A-Z0-9_]+$")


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
        for field in op.get("fields", []):
            if field["type"] not in TYPES:
                problems.append(f"tipo desconocido en {field['name']}: {field['type']}")
            if "enum" in field:
                enum = enums.get(field["enum"])
                if enum is None:
                    problems.append(f"enum desconocido en {field['name']}: {field['enum']}")
                elif enum["type"] != field["type"]:
                    problems.append(f"{field['name']}: el tipo no coincide con el de su enum {field['enum']}")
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
        fields = ", ".join(f"{f['name']}:{f.get('enum', f['type'])}" for f in op.get("fields", [])) or "sin campos"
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


# Destinos: ruta relativa a la raíz -> función que genera su contenido.
# El cliente añadirá aquí "client/net/opcodes.gd".
TARGETS = {
    "server/src/common/opcodes.hpp": cpp_header,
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
