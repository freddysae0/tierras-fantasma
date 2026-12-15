"""S8: both fonts draw every character of the texts the player reads."""

import json
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tools/art"))

from export_font import FONTS, BMFont  # noqa: E402

DEVELOPER_KEYS = ("notes", "_comment")   # explanations for whoever edits the data


def strings(value):
    if isinstance(value, str):
        yield value
    elif isinstance(value, list):
        for item in value:
            yield from strings(item)
    elif isinstance(value, dict):
        for key, item in value.items():
            if key not in DEVELOPER_KEYS:
                yield from strings(item)


def game_texts():
    """(source, text) of the interface, the data shared with the server and the credits."""
    sources = [ROOT / "client/i18n/es.json"]
    for folder in ("server/data", "shared/data"):
        sources += sorted((ROOT / folder).rglob("*.json"))
    for path in sources:
        for text in strings(json.loads(path.read_text(encoding="utf-8"))):
            yield path.relative_to(ROOT).as_posix(), text
    credits = ROOT / "client/assets/characters/CREDITOS.md"
    yield credits.relative_to(ROOT).as_posix(), credits.read_text(encoding="utf-8")


class FontCoverage(unittest.TestCase):
    def test_every_character_of_the_texts_has_a_drawing(self):
        used = {}
        for source, text in game_texts():
            for char in text:
                if not char.isspace():
                    used.setdefault(char, source)
        for name in FONTS.values():
            font = BMFont(ROOT / "client/assets/font" / f"{name}.fnt")
            missing = {}
            for char, source in used.items():
                glyph = font.chars.get(ord(char))
                box = None
                if glyph and glyph["width"]:
                    x, y = glyph["x"], glyph["y"]
                    box = font.texture.crop((x, y, x + glyph["width"], y + glyph["height"])).getbbox()
                if box is None:
                    missing[char] = source
            with self.subTest(font=name):
                self.assertEqual(missing, {})


if __name__ == "__main__":
    unittest.main()
