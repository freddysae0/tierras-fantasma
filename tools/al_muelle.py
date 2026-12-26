"""Leaves every character of a test game at the pier of the first ship line (jugar.ps1 -Viaje).

    python tools/al_muelle.py server/data/s17_zones/ships.json <characters.db of the test game>
"""
import json
import sqlite3
import sys
from pathlib import Path

ships, database = sys.argv[1:]
x, y = json.loads(Path(ships).read_text("utf-8"))["routes"][0]["ends"][0]["lane"][0]
with sqlite3.connect(database) as db:
    moved = db.execute("UPDATE characters SET map_id = 0, position_x = ?, position_y = ?", (x, y)).rowcount
sys.exit(0 if moved else "no hay personajes guardados")
