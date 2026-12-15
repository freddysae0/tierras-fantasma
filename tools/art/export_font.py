"""Export our bitmap font to BMFont (text .fnt + PNG) for Godot 4.

    python tools/art/export_font.py                     # both sizes -> art/build/font/
    python tools/art/export_font.py --sample out.png    # also a sample text image

Input (written by tools/art/gen_ui_font.py):
    art/sprites/font/<id>.sprite   glyph sheet, fixed grid of 16 x 16 cells
    art/sprites/font/<id>.json     character order, widths, advances, line height, base

Output:
    art/build/font/font_small.fnt + font_small.png
    art/build/font/font_large.fnt + font_large.png

In Godot 4 a .fnt is imported as a FontFile ("Font Data (BMFont)" importer).
The PNG keeps its colours (light glyph, dark outline): the .fnt declares
every channel as glyph data, so Godot draws it as a colour font and the final
tint comes from `modulate` or the font colour. Use it at its own size (12 or
16) or integer multiples, with the texture filter on "Nearest".

After writing, every .fnt is parsed back and checked: all 135 characters,
each rectangle inside the texture, and each width matching the drawn pixels.
"""

from __future__ import annotations

import argparse
import json
import shlex
import sys
from pathlib import Path

from PIL import Image

from sprite import REPO, Palette, Sprite

FONT_SRC = REPO / "art" / "sprites" / "font"
FONT_OUT = REPO / "art" / "build" / "font"
FONTS = {"ui.font_small": "font_small", "ui.font_large": "font_large"}
FACE = {"ui.font_small": "Tierras Fantasma Small", "ui.font_large": "Tierras Fantasma Large"}


def export(sprite_id: str, out_dir: Path = FONT_OUT) -> Path:
    data = json.loads((FONT_SRC / f"{sprite_id}.json").read_text(encoding="utf-8"))
    sprite = Sprite.load(FONT_SRC / f"{sprite_id}.sprite")
    image = sprite.render(Palette.load())[0]
    name = FONTS[sprite_id]
    out_dir.mkdir(parents=True, exist_ok=True)
    image.save(out_dir / f"{name}.png")

    cell, columns = data["cell"], data["columns"]
    lines = [
        f'info face="{FACE[sprite_id]}" size={data["size"]} bold=0 italic=0 charset="" unicode=1 '
        f"stretchH=100 smooth=0 aa=1 padding=0,0,0,0 spacing=0,0 outline=0",
        f'common lineHeight={data["line_height"]} base={data["base"]} scaleW={image.width} '
        f"scaleH={image.height} pages=1 packed=0 alphaChnl=0 redChnl=0 greenChnl=0 blueChnl=0",
        f'page id=0 file="{name}.png"',
        f'chars count={len(data["chars"])}',
    ]
    for index, char in enumerate(data["chars"]):
        x, y = (index % columns) * cell, (index // columns) * cell
        width = data["widths"][index]
        height = cell if width else 0
        lines.append(
            f"char id={ord(char)} x={x} y={y} width={width} height={height} xoffset=0 yoffset=0 "
            f'xadvance={data["advances"][index]} page=0 chnl=15'
        )
    lines.append("kernings count=0")
    path = out_dir / f"{name}.fnt"
    path.write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")
    return path


# ------------------------------------------------------------------ reading back

class BMFont:
    """Minimal reader of text BMFont files: enough to check and to draw text."""

    def __init__(self, path: Path):
        self.path = path
        self.info: dict[str, str] = {}
        self.common: dict[str, str] = {}
        self.pages: dict[int, str] = {}
        self.chars: dict[int, dict[str, int]] = {}
        declared = None
        for line in path.read_text(encoding="utf-8").splitlines():
            if not line.strip():
                continue
            tag, *pairs = shlex.split(line)
            values = dict(pair.split("=", 1) for pair in pairs)
            if tag == "info":
                self.info = values
            elif tag == "common":
                self.common = values
            elif tag == "page":
                self.pages[int(values["id"])] = values["file"]
            elif tag == "chars":
                declared = int(values["count"])
            elif tag == "char":
                self.chars[int(values["id"])] = {k: int(v) for k, v in values.items()}
        if declared is not None and declared != len(self.chars):
            raise ValueError(f"{path.name}: says {declared} chars, has {len(self.chars)}")
        self.line_height = int(self.common["lineHeight"])
        self.base = int(self.common["base"])
        self.texture = Image.open(path.parent / self.pages[0]).convert("RGBA")

    def measure(self, text: str) -> int:
        return sum(self.chars[ord(c)]["xadvance"] for c in text if ord(c) in self.chars) + 1

    def draw(self, target: Image.Image, x: int, y: int, text: str, tint=None) -> int:
        """Draw one line with its top-left at (x, y); returns the width. `tint`
        multiplies the colours, like `modulate` in Godot."""
        pen = x
        for c in text:
            ch = self.chars.get(ord(c))
            if ch is None:
                raise KeyError(f"no glyph for {c!r}")
            if ch["width"]:
                glyph = self.texture.crop((ch["x"], ch["y"], ch["x"] + ch["width"], ch["y"] + ch["height"]))
                if tint:
                    r, g, b, a = glyph.split()
                    r = r.point(lambda v: v * tint[0] // 255)
                    g = g.point(lambda v: v * tint[1] // 255)
                    b = b.point(lambda v: v * tint[2] // 255)
                    glyph = Image.merge("RGBA", (r, g, b, a))
                target.alpha_composite(glyph, (pen + ch["xoffset"], y + ch["yoffset"]))
            pen += ch["xadvance"]
        return pen - x + 1


def verify(sprite_id: str, out_dir: Path = FONT_OUT) -> list[str]:
    data = json.loads((FONT_SRC / f"{sprite_id}.json").read_text(encoding="utf-8"))
    font = BMFont(out_dir / f"{FONTS[sprite_id]}.fnt")
    problems = []
    tex = font.texture
    if (tex.width, tex.height) != (int(font.common["scaleW"]), int(font.common["scaleH"])):
        problems.append("scaleW/scaleH do not match the PNG")
    for char in data["chars"]:
        ch = font.chars.get(ord(char))
        if ch is None:
            problems.append(f"missing {char!r}")
            continue
        if ch["xadvance"] <= 0:
            problems.append(f"{char!r}: no advance")
        if not ch["width"]:
            if char != " ":
                problems.append(f"{char!r}: empty glyph")
            continue
        if ch["x"] + ch["width"] > tex.width or ch["y"] + ch["height"] > tex.height:
            problems.append(f"{char!r}: rectangle outside the texture")
            continue
        box = tex.crop((ch["x"], ch["y"], ch["x"] + 16, ch["y"] + 16)).getchannel("A").getbbox()
        if box is None or box[0] != 0 or box[2] != ch["width"]:
            problems.append(f"{char!r}: width {ch['width']} does not match the drawn pixels {box}")
    if len(font.chars) != len(data["chars"]):
        problems.append(f"{len(font.chars)} chars, expected {len(data['chars'])}")
    return problems


SAMPLE = [
    "¿Quién vigila la Brecha? ¡El Sello y el Velo!",
    "Año 1347: la peste rasga el Velo «Tierras Fantasma».",
    "Pingüino, cigüeña, niño, acción, después, río, útil.",
    "ÁÉÍÓÚÜÑ áéíóúüñ ¿¡«»",
    "Nivel 1 · Humano · 1.º… Johannes Sjölund",
    "Ruda ×3 — ↑12 ↓48 x * - i I",
    "çàèìòùï ÇÀÈÌÒÙÏ Òscar Lluïsa Çelia",
    "ABCDEFGHIJKLMNOPQRSTUVWXYZ abcdefghijklmnopqrstuvwxyz",
    "0123456789 !\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~",
]


def sample(path: Path, out_dir: Path = FONT_OUT, scale: int = 3) -> Path:
    fonts = [BMFont(out_dir / f"{name}.fnt") for name in FONTS.values()]
    width = max(f.measure(t) for f in fonts for t in SAMPLE) + 16
    height = sum(f.line_height * len(SAMPLE) + 12 for f in fonts) + 4
    image = Image.new("RGBA", (width * 2 + 8, height), (0, 0, 0, 0))
    backgrounds = [(58, 74, 52, 255), (230, 212, 162, 255)]  # the world (grass) and parchment
    for column, bg in enumerate(backgrounds):
        x0 = column * (width + 8)
        image.paste(bg, (x0, 0, x0 + width, image.height))
        y = 6
        for font in fonts:
            for line in SAMPLE:
                font.draw(image, x0 + 6, y, line)
                y += font.line_height
            y += 12
    image = image.resize((image.width * scale, image.height * scale), Image.NEAREST)
    image.save(path)
    return path


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--sample", type=Path)
    args = parser.parse_args()
    failed = False
    for sprite_id in FONTS:
        path = export(sprite_id)
        problems = verify(sprite_id)
        print(f"{'FAIL' if problems else 'ok  '} {path.relative_to(REPO).as_posix()}")
        for problem in problems:
            print(f"       - {problem}")
        failed |= bool(problems)
    if args.sample:
        print(sample(args.sample))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
