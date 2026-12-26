"""Lo propio de la partida de reparto de botin (tools/jugar.ps1 -Botin, S18 de
odd/tasks/sistema-12-botin.md): los datos y el recuento.

    py tools/partida_botin.py CARPETA

deja en CARPETA una copia de server/data en la que cada criatura suelta seguro
un objeto bueno y otro comun. Al acabar, multijugador.py cuenta los buenos en la
base de datos: tiene que haber uno por criatura muerta, ni mas ni menos.
"""

from __future__ import annotations

import json
import shutil
import sqlite3
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
GOOD = 241  # the same as in client/dev/loot_player.gd
COMMON = 414


def write_data(folder: Path) -> None:
    shutil.copytree(ROOT / "server/data", folder)
    tables = folder / "s12_loot"
    additions = []
    for path in sorted(tables.glob("*.json")):
        for table in json.loads(path.read_text(encoding="utf-8"))["tables"]:
            if table["source"] == "CREATURE":
                additions.append({"loot_id": table["loot_id"], "entries": [{"item": i, "chance": 100000} for i in (GOOD, COMMON)]})
    (tables / "partida.json").write_text(json.dumps({"tables": [], "additions": additions}), encoding="utf-8")


def wait_until_saved(database: Path, patience: float = 40.0) -> bool:
    """Everybody out of the world, and so in the database."""
    db = sqlite3.connect(database, timeout=10)
    try:
        until = time.monotonic() + patience
        while time.monotonic() < until:
            if db.execute("SELECT COUNT(*) FROM characters WHERE online <> 0").fetchone()[0] == 0:
                return True
            time.sleep(0.5)
        return False
    finally:
        db.close()


def count(database: Path, server_log: Path) -> dict:
    """The good ones that dropped (log) against those that exist (database)."""
    dropped = 0
    for line in server_log.read_text(encoding="utf-8", errors="replace").splitlines():
        if '"loot.generated"' in line and json.loads(line).get("entries", 0) > 0:
            dropped += 1
    db = sqlite3.connect(database, timeout=10)
    try:
        where = dict(db.execute("SELECT location, COUNT(*) FROM item_instance WHERE entry = ? GROUP BY location", (GOOD,)))
        # What comes in a letter is not an item_instance until somebody takes it (11).
        in_letters = db.execute("SELECT COALESCE(SUM(count), 0) FROM mail_items WHERE item_entry = ?", (GOOD,)).fetchone()[0]
    finally:
        db.close()
    return {"dropped": dropped, "in_bags": where.get(1, 0), "in_mail": in_letters, "all": sum(where.values()) + in_letters}


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    write_data(Path(sys.argv[1]))
