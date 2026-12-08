"""Render every art/sprites/**/*.sprite to PNG and run the quality checks.

    python tools/art/build.py            # everything
    python tools/art/build.py terrain    # only ids that start with "terrain"

Writes:
    art/build/png/<id>.png      one PNG per output and frame (art/build is not versioned)
    art/build/qa.json           result of the checks of a full build, read by catalog.py
    art/build/qa/<prefix>.json  result of a partial build (several builds can run at once)
Exit code 1 if any sprite fails a check.
"""

from __future__ import annotations

import json
import sys
from pathlib import Path

from checks import check_palette, check_sprite
from sprite import REPO, Palette, Sprite, frame_names

SPRITES = REPO / "art" / "sprites"
BUILD = REPO / "art" / "build"


def build(prefix: str = "") -> dict:
    palette = Palette.load()
    out = BUILD / "png"
    out.mkdir(parents=True, exist_ok=True)
    report = {"palette": [str(p) for p in check_palette(palette)], "sprites": {}}

    for path in sorted(SPRITES.rglob("*.sprite")):
        try:
            sprite = Sprite.load(path)
        except ValueError as error:
            report["sprites"][path.stem] = {"file": rel(path), "outputs": [], "problems": [f"parse: {error}"]}
            continue
        if not sprite.id.startswith(prefix):
            continue
        entry = {"file": rel(path), "kind": sprite.kind, "outputs": [], "problems": []}
        for output_id, swaps in sprite.outputs():
            try:
                frames = sprite.render(palette, swaps)
            except (KeyError, IndexError) as error:
                entry["problems"].append(f"render {output_id}: {error}")
                continue
            for problem in check_sprite(sprite, frames, palette):
                entry["problems"].append(f"{output_id} · {problem}")
            for name, frame in zip(frame_names(output_id, len(frames)), frames):
                frame.save(out / f"{name}.png")
                entry["outputs"].append(name)
        report["sprites"][sprite.id] = entry

    target = BUILD / "qa" / f"{prefix}.json" if prefix else BUILD / "qa.json"
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(json.dumps(report, indent=2, ensure_ascii=False), encoding="utf-8")
    return report


def rel(path: Path) -> str:
    return path.relative_to(REPO).as_posix()


def main() -> int:
    prefix = sys.argv[1] if len(sys.argv) > 1 else ""
    report = build(prefix)
    failed = 0
    for problem in report["palette"]:
        print(f"PALETTE  {problem}")
    for sprite_id, entry in report["sprites"].items():
        status = "FAIL" if entry["problems"] else "ok  "
        failed += bool(entry["problems"])
        print(f"{status} {sprite_id}  ({len(entry['outputs'])} png)")
        for problem in entry["problems"]:
            print(f"       - {problem}")
    total = len(report["sprites"])
    print(f"\n{total - failed}/{total} sprites pass; palette {'ok' if not report['palette'] else 'FAIL'}")
    return 1 if failed or report["palette"] else 0


if __name__ == "__main__":
    sys.exit(main())
