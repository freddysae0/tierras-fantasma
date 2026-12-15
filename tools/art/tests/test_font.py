"""S8, S10: both fonts draw every character of the texts the player reads."""

import json
import re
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


# A string of GDScript or of a scene, or a comment (which is skipped).
TOKEN = re.compile(r'"""(.*?)"""|"((?:\\.|[^"\\])*)"|\'((?:\\.|[^\'\\])*)\'|#[^\n]*', re.DOTALL)
NOT_THE_GAME = ("addons", "tests", "build", ".godot")


def code_texts():
    """(source, text) of the strings written in the code and the scenes of the client."""
    client = ROOT / "client"
    for path in sorted([*client.rglob("*.gd"), *client.rglob("*.tscn")]):
        if path.relative_to(client).parts[0] in NOT_THE_GAME:
            continue
        for found in TOKEN.finditer(path.read_text(encoding="utf-8")):
            yield path.relative_to(ROOT).as_posix(), "".join(filter(None, found.groups()))


def name_letters():
    """(source, letters) allowed in a character name (R8). The list is in the code of
    the server: names.json only has the reserved names and the filter. The first
    letter is shown as a capital (R9), so both cases count."""
    path = ROOT / "server/src/game/systems/s02_characters/names.cpp"
    table = re.search(r"kExtra\[\] = \{(.*?)\}", path.read_text(encoding="utf-8"), re.DOTALL)[1]
    letters = "abcdefghijklmnopqrstuvwxyz" + "".join(chr(int(code, 16)) for code in re.findall(r"0x[0-9A-F]+", table))
    return path.relative_to(ROOT).as_posix(), letters + letters.upper()


class FontCoverage(unittest.TestCase):
    def test_every_character_of_the_texts_has_a_drawing(self):
        used = {}
        for source, text in [*game_texts(), *code_texts(), name_letters()]:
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

    def test_the_scan_finds_the_strings_of_the_code_and_the_letters_of_the_names(self):
        self.assertIn("×", "".join(text for _, text in code_texts()))
        self.assertLessEqual(set("ñçáéíóúàèìòùüïÇÏ"), set(name_letters()[1]))


if __name__ == "__main__":
    unittest.main()
