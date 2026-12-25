"""Export the finished art to the Godot client.

    python tools/art/export.py            # build everything, then export what passes
    python tools/art/export.py --no-build # export from the last full build

Copies every PNG of a sprite that passed the quality checks to
client/assets/<group>/ (flat folders, same names as in the catalog, e.g.
client/assets/terrain/terrain.t.grass_dirt@5.png) and writes
client/assets/manifest.json with, for each output: its group, size, number of
animation frames, tags and collision shape. The server can read the same
manifest for the collisions of blocking objects (tag "blocks").

A sprite that fails a check is not exported: the client keeps its placeholder.
"""

from __future__ import annotations

import json
import shutil
import subprocess
import sys

from build import BUILD, build
from sprite import REPO, Sprite

CLIENT_ASSETS = REPO / "client" / "assets"

GROUPS = {  # id prefix -> folder in client/assets
    "terrain.": "terrain",
    "nature.": "nature",
    "node.": "nature",
    "build.": "build",
    "building.": "buildings",
    "breach.": "props",
    "prop.": "props",
    "icon.": "icons",
    "ui.": "ui",
    "mob.": "mobs",
    "mount.": "mobs",
    "pet.": "mobs",
    "char.": "characters",
    "fx.": "fx",
}


WALK_SHEET = (576, 256)      # 9 frames x 4 directions of 64 px: the LPC walk animation
UNIVERSAL_LPC = (832, 1344)  # 13 columns x 21 rows of the universal LPC sheet
WALK_ROW = 8                 # rows 8-11 of the universal sheet are the walk


def to_universal_lpc(source, target) -> None:
    """Character pieces only have the walk so far: place it where the universal
    LPC sheet keeps it (rows 8-11), leaving the other animations transparent."""
    from PIL import Image
    sheet = Image.new("RGBA", UNIVERSAL_LPC)
    sheet.alpha_composite(Image.open(source).convert("RGBA"), (0, WALK_ROW * 64))
    sheet.save(target)


def group_of(sprite_id: str) -> str:
    for prefix, folder in GROUPS.items():
        if sprite_id.startswith(prefix):
            return folder
    return "misc"


def export_creature_art() -> None:
    """Only public visual IDs, for the frame before the template reply."""
    source = REPO / "server/data/s08_creatures/creature_templates.json"
    files = [source, *sorted(source.with_suffix("").glob("*.json"))]
    templates = [t for file in files for t in json.loads(file.read_text(encoding="utf-8"))["templates"]]
    keys = {str(t["entry"]): t["sprite_key"] for t in templates if t["sprite_key"].startswith("mob.")}
    (CLIENT_ASSETS / "creature_art.json").write_text(json.dumps(keys, indent=1) + "\n", encoding="utf-8")


def export_lpc() -> None:
    """LPC generator layers, their credits and the layer manifest. Keeps the
    .import files: they hold the resource ids Godot gave to each sheet."""
    lpc = REPO / "art" / "lpc"
    if not (lpc / "manifest.json").exists():
        return
    target = CLIENT_ASSETS / "characters"
    for old in (target / "lpc").rglob("*.png"):
        if not (lpc / "sheets" / old.relative_to(target / "lpc")).exists():
            old.unlink()
            old.with_name(old.name + ".import").unlink(missing_ok=True)
    shutil.copytree(lpc / "sheets", target / "lpc", dirs_exist_ok=True)
    shutil.copyfile(lpc / "manifest.json", target / "manifest.json")
    shutil.copyfile(lpc / "CREDITOS.md", target / "CREDITOS.md")


def export(report: dict) -> dict:
    export_creature_art()
    manifest: dict[str, dict] = {}
    for sprite_id, entry in sorted(report["sprites"].items()):
        if entry["problems"] or not entry["outputs"]:
            continue
        sprite = Sprite.load(REPO / entry["file"])
        folder = CLIENT_ASSETS / group_of(sprite_id)
        folder.mkdir(parents=True, exist_ok=True)
        for output in entry["outputs"]:
            source = BUILD / "png" / f"{output}.png"
            if sprite_id.startswith("char.") and (sprite.width, sprite.height) == WALK_SHEET:
                to_universal_lpc(source, folder / f"{output}.png")
            else:
                shutil.copyfile(source, folder / f"{output}.png")
        base_outputs = sorted({o.split("#")[0] for o in entry["outputs"]})
        for output in base_outputs:
            manifest[output] = {
                "group": group_of(sprite_id),
                "size": [sprite.width, sprite.height],
                "frames": len(sprite.frames),
                "tags": sorted(sprite.tags),
                "collision": sprite.collision or None,
            }
    export_lpc()
    slices = REPO / "art" / "sprites" / "ui" / "ui_slices.json"
    if slices.exists():  # real regions and 9-slice margins of the UI pieces
        (CLIENT_ASSETS / "ui").mkdir(parents=True, exist_ok=True)
        shutil.copyfile(slices, CLIENT_ASSETS / "ui" / "ui_slices.json")
    if (REPO / "tools" / "art" / "export_font.py").exists():
        subprocess.run([sys.executable, str(REPO / "tools" / "art" / "export_font.py")], check=True)
    fonts = BUILD / "font"
    if fonts.exists():
        target = CLIENT_ASSETS / "font"
        target.mkdir(parents=True, exist_ok=True)
        for path in fonts.iterdir():
            if path.suffix in (".fnt", ".png"):
                shutil.copyfile(path, target / path.name)
    (CLIENT_ASSETS / "manifest.json").write_text(json.dumps(manifest, indent=1, ensure_ascii=False) + "\n", encoding="utf-8")
    return manifest


def main() -> int:
    if "--no-build" in sys.argv:
        report = json.loads((BUILD / "qa.json").read_text(encoding="utf-8"))
    else:
        report = build()
    manifest = export(report)
    failed = sum(1 for e in report["sprites"].values() if e["problems"])
    print(f"{len(manifest)} pieces exported to {CLIENT_ASSETS.relative_to(REPO).as_posix()}; {failed} sprites skipped (failed checks)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
