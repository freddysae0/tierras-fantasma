"""Import the character layers from the Universal LPC Spritesheet Character Generator.

    python tools/art/lpc_import.py [--repo <path of the generator clone>]

The generator (https://github.com/LiberatedPixelCup/Universal-LPC-Spritesheet-Character-Generator)
is cloned sparsely outside this repository, by default in
"../Juego del curso/lpc-generator" (only sheet_definitions, palette_definitions
and the spritesheets of the selected layers are downloaded).

For every layer in art/lpc/selection.json it:
  1. checks the licences of the files it uses: every credited file needs at least
     one of CC0, CC-BY or OGA-BY (CC-BY-SA and GPL alone are rejected);
  2. assembles the universal LPC sheet (832 x 1344: rows 0-3 spellcast, 4-7 thrust,
     8-11 walk, 12-15 slash, 16-19 shoot, 20 hurt; directions back, left, front,
     right); a missing animation stays transparent;
  3. writes art/lpc/sheets/<slot>/<name>.png, art/lpc/CREDITOS.md (authors,
     licence used, links) and art/lpc/manifest.json for the client.

Our own character pieces (char.*) are added to the same manifest. The dwarf
sheets (gen_char_dwarf.py) and the undead bodies
(gen_char_undead.py) are derived from these ones.
"""

from __future__ import annotations

import argparse
import json
import subprocess
import sys
from pathlib import Path

from PIL import Image

from gen_char_dwarf import add_dwarf_layers
from gen_char_undead import make_undead_bodies
from sprite import REPO

LPC = REPO / "art" / "lpc"
DEFAULT_GENERATOR = REPO.parent / "Juego del curso" / "lpc-generator"
CELL = 64
UNIVERSAL = (13 * CELL, 21 * CELL)
ROW_OF = {"spellcast": 0, "thrust": 4, "walk": 8, "slash": 12, "shoot": 16, "hurt": 20}
# CC-BY asks to say what was changed.
DWARF_NOTE = ("**Cambios:** las hojas de `lpc/dwarf/` (cuerpo, cabeza, pelo y ropa de enano) son versiones modificadas de las de esta lista: "
              "más bajas y anchas. Las genera `tools/art/gen_char_dwarf.py`, con los mismos autores y licencias.")
UNDEAD_NOTE = ("**Cambios:** `body_zombie_male` es `body/bodies/zombie` con los colores de la piel base. `body_zombie_female` es "
               "`body/bodies/female`, con las luces más oscuras y las heridas de `body/bodies/zombie`. Los genera `tools/art/gen_char_undead.py`, con los mismos "
               "autores y licencias.")
ALLOWED = ("CC0", "CC-BY 3.0", "CC-BY 4.0", "OGA-BY 3.0", "OGA-BY 4.0")


def usable_licence(licences: list[str]) -> str | None:
    """The first licence of the list we may use, or None."""
    for licence in licences:
        if licence.strip().rstrip("+") in ALLOWED:  # "OGA-BY 3.0+" = 3.0 or later
            return licence.strip()
    return None


def credits_for(definition: dict, path: str) -> list[dict]:
    """Credits whose file is the layer folder or inside it (or contains it)."""
    folder = path.rstrip("/")
    return [c for c in definition.get("credits", [])
            if c["file"].rstrip("/").startswith(folder) or folder.startswith(c["file"].rstrip("/"))]


def layer_path(definition: dict, body_type: str) -> str | None:
    layer = definition.get("layer_1", {})
    return layer.get(body_type) or layer.get("male")


def fetch(generator: Path, folders: list[str]) -> None:
    """Download only the needed spritesheet folders (sparse checkout)."""
    wanted = ["sheet_definitions", "palette_definitions"] + [f"spritesheets/{f.rstrip('/')}" for f in sorted(set(folders))]
    subprocess.run(["git", "-C", str(generator), "sparse-checkout", "set", *wanted], check=True)


# The LPC orc, troll and goblin heads come painted in green instead of the base
# "light" skin, so the client's skin swap would leave them green on a body of
# another tone. We rebase them to the light skin (tone by tone, dark to light);
# then the race tone applies to head and body alike.
GREEN_SKIN_TO_LIGHT = {
    "#09320b": "#271920", "#0e2f15": "#271920", "#19541d": "#99423c", "#228236": "#cc8665",
    "#39aa4e": "#e4a47c", "#53bf71": "#f9d5ba", "#a1c7a6": "#faece7",
}


def rebase_skin(sheet: Image.Image) -> Image.Image:
    mapping = {tuple(int(k[i:i + 2], 16) for i in (1, 3, 5)): tuple(int(v[i:i + 2], 16) for i in (1, 3, 5))
               for k, v in GREEN_SKIN_TO_LIGHT.items()}
    pixels = sheet.load()
    for y in range(sheet.height):
        for x in range(sheet.width):
            c = pixels[x, y]
            if c[3] and c[:3] in mapping:
                pixels[x, y] = (*mapping[c[:3]], c[3])
    return sheet


def universal_sheet(generator: Path, path: str, animations: list[str], variant: str = "") -> Image.Image:
    sheet = Image.new("RGBA", UNIVERSAL)
    for animation in animations:
        folder = generator / "spritesheets" / path
        source = folder / animation / f"{variant}.png" if variant else folder / f"{animation}.png"
        if not source.exists():
            continue
        image = Image.open(source).convert("RGBA")
        rows = 1 if animation == "hurt" else 4
        image = image.crop((0, 0, min(image.width, UNIVERSAL[0]), min(image.height, rows * CELL)))
        sheet.alpha_composite(image, (0, ROW_OF[animation] * CELL))
    if not sheet.getbbox():
        raise ValueError(f"Empty LPC layer: {path} ({variant})")
    return sheet


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--repo", type=Path, default=DEFAULT_GENERATOR)
    args = parser.parse_args()
    generator: Path = args.repo
    selection = json.loads((LPC / "selection.json").read_text(encoding="utf-8"))
    body_names = selection["body_types"]

    # 1. resolve each layer to a folder for each body type, and check its licence
    jobs, rejected, folders = [], [], []
    for layer in selection["layers"]:
        definition = json.loads((generator / "sheet_definitions" / layer["def"]).read_text(encoding="utf-8"))
        types = [layer["body_type"]] if layer["body_type"] >= 0 else [0, 1]
        for body_type in types:
            path = layer_path(definition, body_names[str(body_type)])
            if not path:
                rejected.append(f"{layer['def']} ({body_names[str(body_type)]}): no sheet for this body")
                continue
            credits = credits_for(definition, path)
            licences = [usable_licence(c["licenses"]) for c in credits]
            if not credits or None in licences:
                rejected.append(f"{layer['def']} ({body_names[str(body_type)]}): licence not allowed")
                continue
            folders.append(path)
            jobs.append((layer, definition, body_type, path, list(zip(credits, licences))))

    fetch(generator, folders)

    # 2. sheets
    manifest_layers, credit_rows = [], {}
    for layer, definition, body_type, path, credits in jobs:
        name = layer["def"].split("/")[-1].removesuffix(".json")
        out_name = f"{layer['slot']}/{name}_{body_names[str(body_type)]}.png"
        target = LPC / "sheets" / out_name
        target.parent.mkdir(parents=True, exist_ok=True)
        sheet = universal_sheet(generator, path, selection["animations"], layer.get("variant", ""))
        if layer.get("rebase_skin"):
            sheet = rebase_skin(sheet)
        sheet.save(target)
        for race in layer["races"] or [0]:
            manifest_layers.append({
                "race_id": race, "slot": layer["slot"], "option": layer["option"], "body_type": body_type,
                "file": f"lpc/{out_name}", "palette": layer["palette"], "z": definition["layer_1"].get("zPos", 0),
            })
        for credit, licence in credits:
            credit_rows[credit["file"]] = (credit, licence)

    make_undead_bodies()

    # our own pieces (walk only for now; exported by tools/art/export.py)
    for piece in selection["our_pieces"]:
        types = [piece["body_type"]] if piece["body_type"] >= 0 else [0, 1]
        for body_type in types:
            for race in piece["races"] or [0]:
                manifest_layers.append({
                    "race_id": race, "slot": piece["slot"], "option": piece["option"], "body_type": body_type,
                    "file": f"{piece['id']}.png", "palette": piece["palette"], "z": piece["z"],
                })

    manifest_layers = add_dwarf_layers(manifest_layers)

    # 3. palettes: skin per race (LPC tones for the peoples of our world, our
    # ramps for the others) and hair colours, both colour-for-colour swaps
    body_palettes = json.loads((generator / "palette_definitions/body/body_ulpc.json").read_text(encoding="utf-8"))
    hair_palettes = json.loads((generator / "palette_definitions/hair/hair_ulpc.json").read_text(encoding="utf-8"))
    ours = json.loads((REPO / "art/palettes/char.json").read_text(encoding="utf-8"))
    human_tones = [body_palettes[t] for t in ("light", "amber", "olive", "taupe", "bronze") if t in body_palettes]
    race_ramp = {3: "char_skin_elf", 4: "char_skin_gnome", 5: "char_skin_orc", 6: "char_skin_troll",
                 7: "char_skin_goblin", 8: "char_skin_undead"}
    skin = {"from": [c.lower() for c in body_palettes["light"]]}
    for race in range(1, 9):
        if race in (1, 2):
            skin[str(race)] = [[c.lower() for c in tone] for tone in human_tones]
        else:
            ramp = ours["ramps"][race_ramp[race]]
            skin[str(race)] = [ramp + ours["ramps"]["char_skin_lpc_glint"][:max(0, 6 - len(ramp))]]
    hair = []
    for name in selection["hair_colors"]:
        if name in hair_palettes:
            hair.append([c.lower() for c in hair_palettes[name]])
    hair_names = [n for n in selection["hair_colors"] if n in hair_palettes]

    manifest = {
        "_comment": "Character layers for the client. Universal LPC sheets (832x1344). race_id 0 = any race; body_type -1 = any. palette: skin = colour-for-colour swap from skin_swap.from to the race tone; hair = swap from hair_from to the chosen colour.",
        "layers": manifest_layers,
        # LPC hair and beards are painted in the "orange" hair palette
        "palettes": {"skin_swap": skin, "hair_from": [c.lower() for c in hair_palettes["orange"]],
                     "hair": hair, "hair_names": hair_names},
    }
    (LPC / "manifest.json").write_text(json.dumps(manifest, indent=1, ensure_ascii=False) + "\n", encoding="utf-8")

    lines = ["# Créditos de los personajes LPC", "",
             "Capas del [Universal LPC Spritesheet Character Generator](https://github.com/LiberatedPixelCup/Universal-LPC-Spritesheet-Character-Generator), "
             "usadas bajo la licencia indicada en cada una (solo CC0, CC-BY u OGA-BY). Generado por `tools/art/lpc_import.py`.", "",
             DWARF_NOTE, "", UNDEAD_NOTE, ""]
    for file, (credit, licence) in sorted(credit_rows.items()):
        lines.append(f"## {file}")
        lines.append(f"- **Licencia usada:** {licence}")
        lines.append(f"- **Autores:** {', '.join(credit.get('authors', []))}")
        for url in credit.get("urls", []):
            lines.append(f"- {url}")
        if credit.get("notes"):
            lines.append(f"- Notas: {credit['notes']}")
        lines.append("")
    (LPC / "CREDITOS.md").write_text("\n".join(lines), encoding="utf-8")

    print(f"{len(jobs)} sheets, {len(manifest_layers)} manifest layers, {len(credit_rows)} credited files")
    for line in rejected:
        print("REJECTED", line)
    return 0


if __name__ == "__main__":
    sys.exit(main())
