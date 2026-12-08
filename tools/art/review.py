"""Review sheet: our pieces at game scale, repeated, next to LPC references.

    python tools/art/review.py terrain [--ref <folder with LPC test assets>] [--scale 3]

Writes art/build/review/<prefix>.png. For each sprite it shows:
  - tiles: a 3x3 repetition (any seam shows up as a grid) and, if the tile has
    variants, a 6x4 field mixing them the way the world generator will;
  - objects and icons: the piece on grass, with an LPC character beside it
    for scale.
The LPC references (CC-BY-SA, not in the repo) are read from --ref; by default
the channel's test folder "Juego del curso/assets-prueba".
"""

from __future__ import annotations

import argparse
import json
import random
from collections import defaultdict
from pathlib import Path

from PIL import Image, ImageDraw

from sprite import REPO

BUILD = REPO / "art" / "build"
DEFAULT_REF = REPO.parent / "Juego del curso" / "assets-prueba"
BACKGROUND = (27, 27, 27, 255)
TEXT = (220, 220, 220, 255)


def load_png(name: str) -> Image.Image:
    return Image.open(BUILD / "png" / f"{name}.png").convert("RGBA")


def family(output: str) -> str:
    """terrain.grass@2 -> terrain.grass ; terrain.water_deep#1 -> terrain.water_deep"""
    return output.split("@")[0].split("#")[0]


def lpc_references(ref: Path) -> list[tuple[str, Image.Image]]:
    refs = []
    a5 = ref / "tiles" / "lpc_base" / "Tilesets" / "Outside_A5.png"
    if a5.exists():
        refs.append(("LPC hierba", Image.open(a5).convert("RGBA").crop((0, 0, 96, 32))))
    a2 = ref / "tiles" / "lpc_base" / "Tilesets" / "Outside_A2.png"
    if a2.exists():
        refs.append(("LPC tierra", Image.open(a2).convert("RGBA").crop((0, 96, 32, 128))))
    body = ref / "personaje" / "body_male_walk.png"
    if body.exists():
        figure = Image.new("RGBA", (64, 64))
        for layer in ("body_male_walk", "legs_pants_male_walk", "feet_boots_fold_male_walk",
                      "torso_armour_leather_male_walk", "head_heads_human_male_walk"):
            path = ref / "personaje" / f"{layer}.png"
            if path.exists():
                figure.alpha_composite(Image.open(path).convert("RGBA").crop((0, 128, 64, 192)))
        refs.append(("LPC personaje", figure))
    return refs


def tile_field(images: list[Image.Image], cols: int, rows: int, seed: int) -> Image.Image:
    rng = random.Random(seed)
    w, h = images[0].size
    field = Image.new("RGBA", (w * cols, h * rows))
    for y in range(rows):
        for x in range(cols):
            # like the world: mostly the calm tile, sometimes a detailed one
            image = images[0] if rng.random() < 0.6 or len(images) == 1 else rng.choice(images[1:])
            field.alpha_composite(image, (x * w, y * h))
    return field


def transition_panel(outputs: list[str]) -> Image.Image:
    """The 16 corner tiles in a row, and a small map built from random corners.

    Like the world generator: every grid point is terrain A or B, and each cell
    uses the tile whose index matches its 4 corners (TL + 2TR + 4BL + 8BR).
    Only the first animation frame is shown.
    """
    tiles: dict[int, Image.Image] = {}
    for output in outputs:
        index_part = output.split("@")[1]
        index = int(index_part.split("#")[0])
        if "#" not in index_part or index_part.endswith("#0"):
            tiles[index] = load_png(output)
    strip = Image.new("RGBA", (16 * 34, 32))
    for i in range(16):
        strip.alpha_composite(tiles[i], (i * 34, 0))
    cols, rows = 10, 6
    rng = random.Random(len(outputs) + len(outputs[0]))
    # blobs of A rather than pure salt and pepper, so shapes look like terrain
    points = [[0] * (cols + 1) for _ in range(rows + 1)]
    for _ in range(4):
        cx, cy, r = rng.randrange(cols + 1), rng.randrange(rows + 1), rng.uniform(1.2, 2.6)
        for y in range(rows + 1):
            for x in range(cols + 1):
                if (x - cx) ** 2 + (y - cy) ** 2 <= r * r:
                    points[y][x] = 1
    world = Image.new("RGBA", (cols * 32, rows * 32))
    for y in range(rows):
        for x in range(cols):
            index = points[y][x] + 2 * points[y][x + 1] + 4 * points[y + 1][x] + 8 * points[y + 1][x + 1]
            world.alpha_composite(tiles[index], (x * 32, y * 32))
    panel = Image.new("RGBA", (max(strip.width, world.width), world.height + 40), BACKGROUND)
    panel.alpha_composite(strip, (0, 0))
    panel.alpha_composite(world, (0, 40))
    return panel


def make_sheet(prefix: str, ref: Path, scale: int) -> Path:
    report = json.loads((BUILD / "qa.json").read_text(encoding="utf-8"))
    families: dict[str, list[str]] = defaultdict(list)
    failed: set[str] = set()
    for sprite_id, entry in report["sprites"].items():
        if not sprite_id.startswith(prefix):
            continue
        for output in entry["outputs"]:
            families[family(output)].append(output)
            if entry["problems"]:
                failed.add(family(output))

    panels: list[tuple[str, Image.Image]] = []
    for name, outputs in sorted(families.items()):
        if name.startswith("terrain.t."):
            panels.append((name + ("  ✗ QA" if name in failed else ""), transition_panel(outputs)))
            continue
        images = [load_png(o) for o in sorted(outputs)]
        if images[0].size == (32, 32) and name.startswith("terrain."):
            animated = any("#" in o for o in outputs)
            field = tile_field(images if not animated else images[:1], 6, 3, seed=len(name))
            strip = Image.new("RGBA", (len(images) * 36, 32))
            for i, image in enumerate(images):
                strip.alpha_composite(image, (i * 36, 0))
            panel = Image.new("RGBA", (max(field.width, strip.width), field.height + 40), BACKGROUND)
            panel.alpha_composite(strip, (0, 0))
            panel.alpha_composite(field, (0, 40))
        else:
            grass = load_png("terrain.grass@0") if (BUILD / "png" / "terrain.grass@0.png").exists() else None
            width = sum(i.width + 8 for i in images)
            height = max(i.height for i in images)
            panel = Image.new("RGBA", (width, height), BACKGROUND)
            x = 0
            for image in images:
                if grass is not None:
                    for gy in range(0, image.height, 32):
                        for gx in range(0, image.width, 32):
                            panel.alpha_composite(grass.crop((0, 0, min(32, image.width - gx), min(32, image.height - gy))), (x + gx, gy))
                panel.alpha_composite(image, (x, 0))
                x += image.width + 8
        label = name + ("  ✗ QA" if name in failed else "")
        panels.append((label, panel))

    refs = lpc_references(ref)
    if refs:
        width = sum(i.width + 16 for _, i in refs)
        strip = Image.new("RGBA", (width, max(i.height for _, i in refs)), BACKGROUND)
        x = 0
        for _, image in refs:
            strip.alpha_composite(image, (x, 0))
            x += image.width + 16
        panels.insert(0, ("Referencia LPC (no está en el repo)", strip))

    pad, label_h = 6, 12
    widths = [p.width * scale for _, p in panels]
    columns = 2
    col_w = max(widths) + pad * 2
    rows_h = []
    for i in range(0, len(panels), columns):
        rows_h.append(max(p.height * scale for _, p in panels[i:i + columns]) + label_h + pad * 2)
    sheet = Image.new("RGBA", (col_w * columns, sum(rows_h)), BACKGROUND)
    draw = ImageDraw.Draw(sheet)
    y = 0
    for r, height in enumerate(rows_h):
        for c in range(columns):
            index = r * columns + c
            if index >= len(panels):
                break
            label, panel = panels[index]
            x = c * col_w + pad
            draw.text((x, y + pad - 2), label, fill=TEXT)
            sheet.alpha_composite(panel.resize((panel.width * scale, panel.height * scale), Image.NEAREST), (x, y + pad + label_h))
        y += height
    out = BUILD / "review" / f"{prefix or 'all'}.png"
    out.parent.mkdir(parents=True, exist_ok=True)
    sheet.save(out)
    return out


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("prefix", nargs="?", default="")
    parser.add_argument("--ref", type=Path, default=DEFAULT_REF)
    parser.add_argument("--scale", type=int, default=3)
    args = parser.parse_args()
    print(make_sheet(args.prefix, args.ref, args.scale))


if __name__ == "__main__":
    main()
