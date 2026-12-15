"""Junta las capturas de una partida de cuatro en cuatro, a tamaño real y con
su nombre, para mirarlas todas sin abrir decenas de archivos.

    py tools/hojas.py client/build/partidas/<partida>
"""
import sys
from pathlib import Path

from PIL import Image, ImageDraw


def main(folder: Path) -> None:
    shots = sorted(p for p in folder.glob("*.png") if not p.name.startswith("hoja"))
    for n, start in enumerate(range(0, len(shots), 4), 1):
        sheet = Image.new("RGB", (1920, 1120), "black")
        for i, path in enumerate(shots[start:start + 4]):
            x, y = (i % 2) * 960, (i // 2) * 560
            sheet.paste(Image.open(path).convert("RGB").crop((0, 0, 960, 540)), (x, y + 20))
            ImageDraw.Draw(sheet).text((x + 6, y + 4), path.name, fill="yellow")
        sheet.save(folder / f"hoja_{n:02d}.png")
    print(f"{len(shots)} capturas")


if __name__ == "__main__":
    main(Path(sys.argv[1]))
