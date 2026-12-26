"""The ships between the continents (server/data/s17_zones/ships.json): their
timetable, which ports each route joins, and the way every ship takes from its
berth to the open sea.

    tf_worldmap --natural 1 --terrain land.bin > land.json
    py tools/world/lanes.py land.json land.bin       # needs numpy and scipy, after places.py

A ship is only seen near the ports: once out at sea it appears on the other
side, so a lane is just the first stretch of water, wide enough for the hull.
"""
import json
import math
import sys

from plan import ROOT, TERRAIN

DATA = ROOT / "server" / "data"
OUT = DATA / "s17_zones" / "ships.json"
BERTH = -5                       # a ship moors this many tiles from its jetty (west)
HALF_HULL = 5                    # water it needs around its middle, once out of the port
LENGTH = (62, 90)                # tiles to sail before the sea swallows it
WATER = ("water_deep", "water_shallow")
REACH = 130                      # tiles around the port that are looked at

# route: (id, port and jetty at each end)
ROUTES = [
    (1, ("port_lindes", 1), ("port_frislanda", 1)),
    (2, ("port_feria", 1), ("port_thule", 1)),
    (3, ("port_lindes", 3), ("port_franco", 1)),
    (4, ("port_feria", 3), ("port_franco", 3)),
    (5, ("port_franco", 2), ("port_arena", 1)),
    (6, ("port_arena", 3), ("port_sudario", 2)),
    (7, ("port_frislanda", 3), ("port_thule", 3)),
]
NOTES = (
    "Barcos entre continentes (docs/sistemas/17, R26-R27). Lo escribe tools/world/lanes.py: no se edita a mano. Cada ruta tiene dos barcos que se cruzan: "
    "cada every_s segundos sale uno de cada puerto, y las rutas salen escalonadas stagger_s segundos. Son gratis y llevan a las dos facciones. "
    "board_radius: a cuántas casillas del muelle hay que estar cuando zarpa. ship_entry: la criatura (08) que se ve como barco. "
    "lane: del amarre a mar abierto, en casillas; de ahí el barco aparece al final de la del otro puerto.")


def lane(terrain, port, plan, jetty):
    """Points from the berth to the open sea."""
    import numpy as np
    from scipy import ndimage

    x0, y0 = max(0, port["x"] - REACH), max(0, port["y"] - REACH)
    box = np.array(terrain[y0:port["y"] + REACH, x0:port["x"] + REACH])
    water = np.isin(box, [t["id"] for code, t in TERRAIN.items() if code in WATER])
    # The plan of the port is painted over the land.
    left, top = port["x"] - plan["origin"][0] - x0, port["y"] - plan["origin"][1] - y0
    for r, row in enumerate(plan["rows"]):
        for c, char in enumerate(row):
            name = plan["legend"].get(char, {})
            name = name.get("terrain") if isinstance(name, dict) else name
            if name:
                water[top + r, left + c] = name in WATER
    room = ndimage.distance_transform_edt(water)
    mark = plan["marks"][f"pier_{jetty}"]
    berth = (top + int(mark[1]), left + int(mark[0]) + BERTH)
    if not water[berth]:
        raise SystemExit(f"{port['key']}: el amarre {jetty} no está en el agua")
    inside = np.zeros_like(water)
    inside[max(0, top - 2):top + len(plan["rows"]) + 2, max(0, left - 2):left + len(plan["rows"][0]) + 2] = True
    open_water = water & ((room >= HALF_HULL) | (inside & (room >= 3)))
    steps = {berth: 0}
    back = {}
    queue = [berth]
    for here in queue:                               # breadth first: straight out of the port
        if steps[here] >= LENGTH[1]:
            continue
        for dr, dc in ((-1, 0), (1, 0), (0, -1), (0, 1), (-1, -1), (-1, 1), (1, -1), (1, 1)):
            there = (here[0] + dr, here[1] + dc)
            if there not in steps and 0 <= there[0] < water.shape[0] and 0 <= there[1] < water.shape[1] and open_water[there]:
                steps[there], back[there] = steps[here] + 1, here
                queue.append(there)
    ends = [s for s, n in steps.items() if n >= LENGTH[0]]
    if not ends:
        raise SystemExit(f"{port['key']}: no hay salida al mar desde el amarre {jetty}")
    # Sideways, as a ship is drawn: the first jetty sails west and the last one east.
    side = 1 if jetty == 3 else -1
    end = max(ends, key=lambda s: (min(room[s], 25), (s[1] - berth[1]) * side - steps[s] / 2))
    path = [end]
    while path[-1] != berth:
        path.append(back[path[-1]])
    path.reverse()

    def clear(a, b):
        n = int(math.dist(a, b) * 2) + 1
        return all(open_water[round(a[0] + (b[0] - a[0]) * i / n), round(a[1] + (b[1] - a[1]) * i / n)] for i in range(n + 1))
    line, i = [path[0]], 0
    while i < len(path) - 1:                         # as few turns as it can
        i = next(j for j in range(len(path) - 1, i, -1) if j == i + 1 or clear(path[i], path[j]))
        line.append(path[i])
    return [[x0 + c + .5, y0 + r + .5] for r, c in line]


def main():
    import numpy as np

    size = json.loads(open(sys.argv[1], encoding="utf8").read())["map_tiles"]
    terrain = np.memmap(sys.argv[2], np.uint8, "r", shape=(size, size))
    ports = {p["key"]: p for p in json.loads((DATA / "s22_worldgen" / "places.json").read_text("utf8"))["places"] if p["kind"] == "port"}

    def end(key, jetty):
        port = ports[key]
        plan = json.loads((DATA / "s22_worldgen" / "structures" / f"{port['plan']}.json").read_text("utf8"))
        return {"port": key, "jetty": jetty, "lane": lane(terrain, port, plan, jetty)}
    routes = [{"id": number, "ends": [end(*a), end(*b)]} for number, a, b in ROUTES]
    head = {"notes": NOTES, "every_s": 60, "stagger_s": 7, "speed_tiles_per_s": 7.0, "board_radius": 26.0, "ship_entry": 132}
    text = json.dumps(head, ensure_ascii=False, indent=2)[:-2] + ',\n  "routes": [\n'
    text += ",\n".join("    " + json.dumps(r, ensure_ascii=False) for r in routes) + "\n  ]\n}\n"
    OUT.write_text(text, "utf8", newline="\n")
    for r in routes:
        print(r["id"], *(f"{e['port']} {sum(math.dist(a, b) for a, b in zip(e['lane'], e['lane'][1:])):.0f}" for e in r["ends"]))


if __name__ == "__main__":
    main()
