"""Verify that real item templates resolve to icons in the client."""

import json
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]


class ItemIconTests(unittest.TestCase):
    def test_every_template_has_a_client_icon(self):
        source = ROOT / "server/data/s09_items/items.json"
        icons = {path.stem for path in (ROOT / "client/assets/icons").glob("icon.*.png")}
        files = [source, *sorted(source.with_suffix("").glob("*.json"))]
        items = [i for file in files for i in json.loads(file.read_text(encoding="utf-8"))["items"]]
        missing = {item["entry"]: item.get("icon_key") for item in items
                   if item.get("icon_key") not in icons}
        self.assertEqual(missing, {})
