"""The dwarf build: shorter and broader than a human, for every layer at once.

    py tools/art/gen_char_dwarf.py

The LPC generator has no dwarf body under our licences, so we derive it from
the sheets in art/lpc/sheets/. Every cell is cut the same way in the body and
in the clothes, so the layers still fit each other:

  - body and clothes lose a few rows of the chest and the legs (shorter) and
    repeat a few columns on both sides of the spine (broader);
  - head and hair keep their drawing and only go down with the shoulders. Our
    own dwarf beards do the same (gen_char_head.py).

The feet stay where they were: the client draws every race with the same
origin. Writes art/lpc/sheets/dwarf/<slot>/<name>.png and points race 2 to
them in art/lpc/manifest.json. lpc_import.py runs this step too.
"""

from __future__ import annotations

import json

import numpy as np
from PIL import Image

from sprite import REPO

LPC = REPO / "art" / "lpc"
CELL = 64
DWARF = 2
RACES = range(1, 9)
FOLDER = "dwarf/"
HURT_ROW = 20
HEAD_SLOTS = ("head", "hair_style")

# Rows taken out of a standing body, the least noticeable first.
CUT_ROWS = (54, 52, 43, 55, 46, 40)
# In "hurt" the character kneels and falls: a lying body is not shorter.
HURT_CUTS = (6, 6, 4, 2, 0, 0)
# Columns painted twice, the same number on each side of the spine. From the
# front, the ones of the arms would double the outline of the boots.
FRONT_COLUMNS = (20, 26, 37, 43)
LEG_COLUMNS = (25, 26, 37, 38)
SIDE_COLUMNS = (27, 30, 33, 36)
LEGS_TOP = 51


def drop(row: int, frame: int) -> int:
    """How many pixels the shoulders (and the head) go down in a cell."""
    if row != HURT_ROW:
        return len(CUT_ROWS)
    return HURT_CUTS[frame] if frame < len(HURT_CUTS) else 0


def lower(cell: np.ndarray, pixels: int) -> np.ndarray:
    """Head layers: the same drawing, further down."""
    out = np.zeros_like(cell)
    out[pixels:] = cell[:CELL - pixels]
    return out


def widen(rows: np.ndarray, columns: tuple[int, ...]) -> np.ndarray:
    half = len(columns) // 2
    return rows[:, sorted([*range(CELL), *columns])[half:half + CELL]]


def squash(cell: np.ndarray, side: bool, pixels: int) -> np.ndarray:
    """Body and clothes: with the repeated columns and without the cut rows."""
    top, legs = (SIDE_COLUMNS, SIDE_COLUMNS) if side else (FRONT_COLUMNS, LEG_COLUMNS)
    broad = np.concatenate([widen(cell[:LEGS_TOP], top), widen(cell[LEGS_TOP:], legs)])
    kept = np.delete(broad, CUT_ROWS[:pixels], axis=0)
    return np.concatenate([np.zeros_like(cell[:pixels]), kept])


def dwarf_sheet(sheet: Image.Image, slot: str) -> Image.Image:
    pixels = np.asarray(sheet.convert("RGBA")).copy()
    for row in range(pixels.shape[0] // CELL):
        for frame in range(pixels.shape[1] // CELL):
            area = np.s_[row * CELL:(row + 1) * CELL, frame * CELL:(frame + 1) * CELL]
            if slot in HEAD_SLOTS:
                pixels[area] = lower(pixels[area], drop(row, frame))
            else:
                side = row != HURT_ROW and row % 2 == 1
                pixels[area] = squash(pixels[area], side, drop(row, frame))
    return Image.fromarray(pixels)


def add_dwarf_layers(layers: list[dict]) -> list[dict]:
    """The manifest layers with race 2 on its own sheets, which are written
    here. A layer for any race (0) is split among the others, so each race
    still finds one layer per piece. Running it again changes nothing."""
    out, written = [], set()
    for layer in layers:
        file = layer["file"]
        if not file.startswith("lpc/") or layer["race_id"] not in (0, DWARF):
            out.append(layer)
            continue
        name = file.removeprefix("lpc/").removeprefix(FOLDER)
        if name not in written:
            written.add(name)
            target = LPC / "sheets" / FOLDER / name
            target.parent.mkdir(parents=True, exist_ok=True)
            with Image.open(LPC / "sheets" / name) as sheet:
                dwarf_sheet(sheet, layer["slot"]).save(target)
        for race in RACES if layer["race_id"] == 0 else (DWARF,):
            own = f"lpc/{FOLDER}{name}" if race == DWARF else file
            out.append({**layer, "race_id": race, "file": own})
    return out


def main() -> None:
    path = LPC / "manifest.json"
    manifest = json.loads(path.read_text(encoding="utf-8"))
    manifest["layers"] = add_dwarf_layers(manifest["layers"])
    path.write_text(json.dumps(manifest, indent=1, ensure_ascii=False) + "\n", encoding="utf-8")
    count = sum(1 for _ in (LPC / "sheets" / FOLDER).rglob("*.png"))
    print(f"{count} dwarf sheets, {len(manifest['layers'])} manifest layers")


if __name__ == "__main__":
    main()
