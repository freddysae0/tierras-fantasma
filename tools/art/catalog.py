"""Read the asset catalog (docs/arte/catalogo-de-assets.md) and report progress.

    python tools/art/catalog.py          # totals per group and version, and progress
    python tools/art/catalog.py --todo   # pending rows for v0.1

An asset counts as done when its PNGs exist in art/build/png and its sprite
passed the checks in art/build/qa.json (run tools/art/build.py first).
"""

from __future__ import annotations

import json
import re
import sys
from dataclasses import dataclass

from sprite import REPO

CATALOG = REPO / "docs" / "arte" / "catalogo-de-assets.md"
QA = REPO / "art" / "build" / "qa.json"


@dataclass
class Row:
    group: str
    id: str
    description: str
    units: int
    version: str   # "0.1", "0.2", "0.3" or "+"
    units_v01: int  # how many of the units are needed already in v0.1
    frames_count: bool = False  # the units column counts animation frames


def parse_catalog(text: str) -> list[Row]:
    rows, group = [], ""
    for line in text.splitlines():
        heading = re.match(r"^## (\d+)\. (.+)", line)
        if heading:
            group = f"{heading.group(1)}. {heading.group(2)}"
            continue
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        if len(cells) != 6 or not re.match(r"^[a-z]+\.[a-z0-9_.@]+$", cells[0]):
            continue
        units = int(cells[4])
        version_cell = cells[5]
        version = version_cell.split()[0]
        partial = re.search(r"\((\d+)\)", version_cell)
        units_v01 = 0
        if version == "0.1":
            units_v01 = int(partial.group(1)) if partial else units
        rows.append(Row(group, cells[0], cells[1], units, version, units_v01, "fotograma" in cells[3]))
    return rows


def done_outputs() -> dict[str, int]:
    """Number of passing PNG outputs per catalog id (prefix match on output names)."""
    if not QA.exists():
        return {}
    report = json.loads(QA.read_text(encoding="utf-8"))
    passing = [name for entry in report["sprites"].values() if not entry["problems"] for name in entry["outputs"]]
    return {"__all__": passing}  # resolved per row in count_done


def count_done(row_id: str, passing: list[str], frames_count: bool = True, other_ids: tuple = ()) -> int:
    """Passing outputs of a catalog row. Frames (#n) count as units only when the
    row counts frames ("4 fotogramas"); otherwise an animated tile counts once.
    Outputs of a more specific row (build.human@tile under build.human) are
    left to that row: pass every catalog id in other_ids."""
    pattern = re.compile(rf"^{re.escape(row_id)}([@#].*)?$")
    narrower = [re.compile(rf"^{re.escape(o)}([@#].*)?$") for o in other_ids if o != row_id and o.startswith(row_id)]
    names = [n for n in passing if pattern.match(n) and not any(m.match(n) for m in narrower)]
    if not frames_count:
        names = {n.split("#")[0] for n in names}
    return len(names)


def main() -> int:
    rows = parse_catalog(CATALOG.read_text(encoding="utf-8"))
    passing = done_outputs().get("__all__", [])
    ids = tuple(r.id for r in rows)
    groups: dict[str, list[Row]] = {}
    for row in rows:
        groups.setdefault(row.group, []).append(row)

    if "--todo" in sys.argv:
        for row in rows:
            if row.units_v01 and count_done(row.id, passing, row.frames_count, ids) < row.units_v01:
                print(f"{row.id:32} {count_done(row.id, passing, row.frames_count, ids):>3}/{row.units_v01:<3} {row.description}")
        return 0

    print(f"{'Grupo':34} {'v0.1':>6} {'hecho':>6} {'total':>7} {'hecho':>6}")
    sums = [0, 0, 0, 0]
    for group, items in groups.items():
        v01 = sum(r.units_v01 for r in items)
        total = sum(r.units for r in items)
        done_v01 = sum(min(count_done(r.id, passing, r.frames_count, ids), r.units_v01) for r in items)
        done = sum(min(count_done(r.id, passing, r.frames_count, ids), r.units) for r in items)
        sums = [a + b for a, b in zip(sums, (v01, done_v01, total, done))]
        print(f"{group:34} {v01:>6} {done_v01:>6} {total:>7} {done:>6}")
    print(f"{'Total':34} {sums[0]:>6} {sums[1]:>6} {sums[2]:>7} {sums[3]:>6}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
