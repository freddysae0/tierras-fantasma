"""The chart of the world for the big map of the client: client/data/world_chart.json
(names and centres of continents and zones, routes of the ships) and
client/assets/ui/world_chart.png (the ground, one pixel for every CELL tiles).

    tf_worldmap --terrain painted.bin > painted.json      # with places and roads
    py tools/world/chart.py painted.json painted.bin      # needs numpy; after places.py and lanes.py
    py tools/world/chart.py --places                      # only client/data/travel_places.json

The client only shows the colours where the character has been: the rest is a
drawing of the coast, as in the charts that promised these islands.
"""
import json
import struct
import sys
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CELL = 16


def png(rows, width, height):
    raw = b"".join(b"\0" + rows[y].tobytes() for y in range(height))
    part = lambda kind, data: struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    return (b"\x89PNG\r\n\x1a\n" + part(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0))
            + part(b"IDAT", zlib.compress(raw, 9)) + part(b"IEND", b""))


def travel_places():
    """Where the staff panel of the client can go (.tele <key>), by zone."""
    zone = {p["key"]: p["zone"] for p in json.loads((ROOT / "tools/content/regions.json").read_text("utf8"))["places"]}
    places = json.loads((ROOT / "server/data/s22_worldgen/places.json").read_text("utf8"))["places"]
    kinds = ["capital", "start_location", "town", "port", "hamlet", "camp", "dungeon"]
    rows = sorted(({"key": p["key"], "name": p["name"], "kind": p["kind"], "zone_id": zone[p["key"]]} for p in places if p["kind"] in kinds),
                  key=lambda p: (p["zone_id"], kinds.index(p["kind"]), p["key"]))
    lines = ",\n".join("  " + json.dumps(p, ensure_ascii=False) for p in rows)
    note = "Escrito por tools/world/chart.py --places: no se edita a mano."
    (ROOT / "client/data/travel_places.json").write_text(f'{{"notes": "{note}", "places": [\n{lines}\n]}}\n', "utf8", newline="\n")
    print(f"{len(rows)} lugares")


def main():
    travel_places()
    if sys.argv[1:] == ["--places"]:
        return
    import numpy as np

    world = json.loads(Path(sys.argv[1]).read_text("utf8"))
    size = world["map_tiles"]
    ground = np.memmap(sys.argv[2], np.uint8, "r", shape=(size, size))[CELL // 2::CELL, CELL // 2::CELL]
    colors = np.zeros((256, 4), np.uint8)
    for t in json.loads((ROOT / "shared/data/terrain.json").read_text("utf8"))["terrains"]:
        value = t.get("color", "ff00ff").lstrip("#")
        # Opaque land, and the sea half there: the client tells the coast by it.
        colors[t["id"]] = [int(value[i:i + 2], 16) for i in (0, 2, 4)] + [128 if t["code"] == "water_deep" else 255]
    side = size // CELL
    (ROOT / "client/assets/ui/world_chart.png").write_bytes(png(colors[ground], side, side))

    atlas = json.loads((ROOT / "server/data/s22_worldgen/atlas.json").read_text("utf8"))
    ships = json.loads((ROOT / "server/data/s17_zones/ships.json").read_text("utf8"))
    centre = lambda rows: [round(sum(r[k] for r in rows) / len(rows)) for k in ("x", "y")]
    land = [r for r in world["regions"] if r["continent"]]

    def heart(rows):  # the province closest to the middle: a zone may be bent
        x, y = centre(rows)
        best = min(rows, key=lambda r: (r["x"] - x) ** 2 + (r["y"] - y) ** 2)
        return [round(best["x"]), round(best["y"])]
    chart = {
        "notes": "Escrito por tools/world/chart.py: no se edita a mano. En casillas del mapa 0.",
        "map_id": 0, "map_tiles": size, "cell": CELL,
        "continents": [{"name": c["name"], "x": x, "y": min(r["y"] for r in land if r["continent"] == c["id"])}
                       for c in atlas["continents"] for x, _ in [centre([r for r in land if r["continent"] == c["id"]])]],
        "zones": [{"zone_id": z, "at": heart([r for r in land if r["zone"] == z])} for z in sorted({r["zone"] for r in land if r["zone"]})],
        "ships": [[end["lane"][0] for end in route["ends"]] for route in ships["routes"]],
    }
    (ROOT / "client/data/world_chart.json").write_text(json.dumps(chart, ensure_ascii=False, indent=1) + "\n", "utf8", newline="\n")
    print(f"{side}x{side}, {len(chart['zones'])} zonas")


if __name__ == "__main__":
    main()
