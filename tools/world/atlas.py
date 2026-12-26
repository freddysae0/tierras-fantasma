"""The atlas: which zone every province of the world belongs to.

    py tools/world/atlas.py            writes server/data/s22_worldgen/atlas.json
    py tools/world/atlas.py --check    fails if that file is out of date
    py tools/world/atlas.py --png map.png    the same, painted by level

The world is one map of 64 x 64 provinces (cells of 256 tiles), like the
generator's Voronoi grid. Here every zone says where its heart is and how many
provinces it takes; it grows from there without leaving its continent. What no
zone takes is sea. The shape of the coast inside a province is the
generator's business (generator.cpp, layers_at).
"""
import heapq
import json
import math
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "server/data/s22_worldgen/atlas.json"
ZONES_FILE = ROOT / "server/data/s17_zones/zones.json"
SIDE = 64
SEA = "."
MAX_GAP = 6  # levels between two zones that touch: farther apart, there is sea between them
MAX_JUMP = 11  # levels between two provinces that touch
LETTERS = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"

# id: (name, box of cells x0, y0, x1, y1 that it never leaves, both included)
CONTINENTS = {
    1: ("San Borondón", (3, 26, 22, 53)),
    2: ("Hy-Brasil", (3, 3, 21, 20)),
    3: ("Antilia", (42, 26, 60, 59)),
    4: ("Thule", (42, 3, 60, 23)),
    5: ("Tierras Rasgadas", (26, 5, 38, 59)),
    6: ("Islas del Sudario", (3, 56, 21, 61)),
}

# zone: (continent, heart x, heart y, provinces, lowest side x, y, climate)
# The level of a province grows with its distance to the lowest side: the way in.
# climate: temperature and moisture (0-1), height (0 = plain, 1 = peaks).
ATLAS = {
    # San Borondón
    1: (1, 6, 33, 13, 5, 33, (.52, .50, .20)), 11: (1, 8, 34, 5, 9, 34, (.52, .46, .15)),
    4: (1, 6, 40, 12, 5, 41, (.56, .54, .35)), 14: (1, 9, 38, 4, 9, 38, (.56, .50, .25)),
    20: (1, 12, 36, 28, 10, 36, (.52, .46, .20)), 22: (1, 13, 30, 28, 12, 34, (.42, .42, .75)),
    24: (1, 18, 32, 30, 16, 29, (.58, .60, .15)), 28: (1, 18, 39, 33, 20, 36, (.38, .30, .40)),
    29: (1, 16, 45, 30, 17, 44, (.50, .40, .50)),
    # Hy-Brasil
    3: (2, 6, 14, 12, 5, 15, (.50, .70, .20)), 13: (2, 9, 13, 4, 9, 13, (.50, .64, .15)),
    2: (2, 7, 6, 12, 5, 6, (.24, .45, .70)), 12: (2, 9, 8, 4, 9, 8, (.26, .42, .55)),
    42: (2, 12, 10, 28, 10, 10, (.36, .52, .35)), 44: (2, 17, 6, 30, 13, 8, (.22, .50, .60)),
    26: (2, 18, 12, 34, 20, 8, (.54, .74, .25)),
    # Antilia
    7: (3, 57, 32, 12, 58, 32, (.60, .48, .15)), 17: (3, 54, 34, 4, 54, 34, (.60, .46, .10)),
    8: (3, 57, 40, 12, 58, 41, (.46, .68, .15)), 18: (3, 55, 38, 5, 54, 38, (.48, .64, .10)),
    21: (3, 51, 36, 28, 53, 36, (.54, .40, .25)), 23: (3, 50, 30, 28, 51, 34, (.50, .82, .05)),
    25: (3, 45, 33, 28, 47, 30, (.62, .34, .15)), 31: (3, 45, 38, 32, 43, 36, (.60, .56, .25)),
    41: (3, 48, 45, 36, 45, 42, (.88, .12, .20)),
    # Thule
    5: (4, 57, 6, 12, 58, 6, (.26, .32, .45)), 15: (4, 54, 8, 4, 54, 8, (.26, .30, .35)),
    6: (4, 57, 14, 12, 58, 15, (.28, .60, .45)), 16: (4, 54, 13, 6, 54, 13, (.30, .56, .35)),
    43: (4, 51, 10, 28, 53, 10, (.20, .40, .30)), 45: (4, 46, 6, 30, 50, 8, (.12, .45, .45)),
    27: (4, 45, 12, 34, 43, 8, (.28, .60, .65)),
    33: (4, 48, 17, 30, 44, 16, (.22, .30, .75)),
    # Tierras Rasgadas
    46: (5, 32, 14, 30, 32, 11, (.46, .56, .20)), 47: (5, 32, 19, 30, 32, 17, (.44, .48, .45)),
    48: (5, 32, 25, 30, 32, 23, (.58, .70, .20)), 30: (5, 32, 31, 32, 32, 29, (.50, .38, .35)),
    32: (5, 29, 36, 30, 31, 34, (.42, .62, .30)), 34: (5, 35, 41, 34, 34, 38, (.90, .10, .15)),
    36: (5, 29, 43, 26, 29, 41, (.24, .40, .90)),
    # Islas del Sudario
    40: (6, 12, 59, 34, 18, 57, (.40, .50, .10)),
}

# Provinces put by hand where carve() closed the only way between two zones.
PASSES = {(43, 9): 27, (44, 9): 27}


def zone_levels():
    return {z["zone_id"]: (z["min_level"], z["max_level"]) for z in json.loads(ZONES_FILE.read_text("utf8"))["zones"]}


def grow(continent, ranges):
    """Every zone of a continent takes the free province closest to its heart, in turns, always touching its own."""
    x0, y0, x1, y1 = CONTINENTS[continent][1]
    zones = {z: row for z, row in ATLAS.items() if row[0] == continent}
    owner, size = {}, dict.fromkeys(zones, 0)
    fronts = {z: [(0.0, row[1], row[2])] for z, row in zones.items()}
    # The capitals first: they are few and they must be whole.
    order = sorted(zones, key=lambda z: (zones[z][3], z))
    while True:
        waiting = [z for z in order if size[z] < zones[z][3] and fronts[z]]
        if not waiting:
            break
        zone = min(waiting, key=lambda z: (size[z] / zones[z][3], zones[z][3], z))
        _, hx, hy, *_ = zones[zone]
        _, x, y = heapq.heappop(fronts[zone])
        if (x, y) in owner:
            continue
        low, high = ranges[zone]
        around = {owner.get((x + dx, y + dy), zone) for dx in (-1, 0, 1) for dy in (-1, 0, 1)}
        if any(max(low, ranges[z][0]) - min(high, ranges[z][1]) > MAX_GAP for z in around):
            continue
        owner[x, y] = zone
        size[zone] += 1
        for nx, ny in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
            if x0 <= nx <= x1 and y0 <= ny <= y1 and (nx, ny) not in owner:
                ragged = .35 * math.sin(nx * 12.9898 + ny * 78.233 + zone)  # not a perfect circle
                heapq.heappush(fronts[zone], (math.hypot(nx - hx, ny - hy) + ragged, nx, ny))
    lost = {z: (size[z], row[3]) for z, row in zones.items() if size[z] < row[3]}
    return owner, lost


def carve(owner, ranges):
    """Sea where two provinces that touch are too many levels apart: what is left is the way through."""
    while True:
        level = {}
        for zone, row in ATLAS.items():
            own = [c for c, z in owner.items() if z == zone]
            level.update(spread(own, way_in(own, row), ranges[zone]))
        drowned = {max(c, n, key=level.get) for c in owner for n in ((c[0] + dx, c[1] + dy) for dx in (-1, 0, 1) for dy in (-1, 0, 1))
                   if n in owner and abs(level[n] - level[c]) > MAX_JUMP}
        if not drowned:
            return
        for c in drowned:
            del owner[c]


def way_in(own, row):
    """The province of the zone closest to where we want its way in: it always has land."""
    return min(own, key=lambda c: (math.dist(c, (row[4], row[5])), c))


def spread(own, way_in, levels):
    """The level of each province of a zone, as in generator.cpp, level_zones."""
    low, high = levels
    far = {c: math.dist(c, way_in) for c in own}
    near, top = min(far.values()), max(far.values())
    return {c: low + round((far[c] - near) / max(top - near, 1e-6) * max(0, high - low - 3)) for c in own}


def build():
    owner, ranges = {}, zone_levels()
    for continent in CONTINENTS:
        cells, lost = grow(continent, ranges)
        if lost:
            print(f"continente {continent}, zonas sin todo su sitio:", lost, file=sys.stderr)
        owner.update(cells)
    carve(owner, ranges)
    owner.update(PASSES)
    letter = dict(zip(ATLAS, LETTERS))
    rows = ["".join(letter[owner[x, y]] if (x, y) in owner else SEA for x in range(SIDE)) for y in range(SIDE)]
    return {
        "notes": "Generado por tools/world/atlas.py: no lo edites a mano. rows: a qué zona pertenece cada provincia (celda de 256 casillas, de oeste a este y de norte a sur); el punto es mar. way_in: celda por la que se entra a la zona; el nivel de cada provincia crece con la distancia a ella. climate: temperatura, humedad y altura (0-1).",
        "map_chunks": SIDE * 4,
        "continents": [{"id": i, "name": name} for i, (name, _) in CONTINENTS.items()],
        "zones": [{"zone_id": z, "letter": letter[z], "continent": r[0], "way_in": list(way_in([c for c, o in owner.items() if o == z], r)),
                   "climate": dict(zip(("temperature", "moisture", "height"), r[6]))} for z, r in ATLAS.items()],
        "rows": rows,
    }


def text_of(atlas):
    row = lambda v: json.dumps(v, ensure_ascii=False)
    block = lambda key: f'  "{key}": [\n' + ",\n".join("    " + row(v) for v in atlas[key]) + "\n  ]"
    return "{\n" + ",\n".join([f'  "notes": {row(atlas["notes"])}', f'  "map_chunks": {atlas["map_chunks"]}',
                               block("continents"), block("zones"), block("rows")]) + "\n}\n"


def levels(atlas, zones):
    """(x, y) -> level of each province, as the generator spreads them (generator.cpp, level_zones)."""
    out = {}
    by_letter = {z["letter"]: z for z in atlas["zones"]}
    cells = {}
    for y, line in enumerate(atlas["rows"]):
        for x, letter in enumerate(line):
            if letter != SEA:
                cells.setdefault(letter, []).append((x, y))
    for letter, own in cells.items():
        zone = by_letter[letter]
        out.update(spread(own, zone["way_in"], zones[zone["zone_id"]]))
    return out


def problems(atlas, ranges):
    """What would break the world: a zone in two pieces, a continent in two pieces, a jump of levels."""
    letter = {z["letter"]: z for z in atlas["zones"]}
    cells = {(x, y): letter[c] for y, row in enumerate(atlas["rows"]) for x, c in enumerate(row) if c != SEA}

    def pieces(own):
        left, count = set(own), 0
        while left:
            count, todo = count + 1, [left.pop()]
            while todo:
                x, y = todo.pop()
                for c in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
                    if c in left:
                        left.remove(c)
                        todo.append(c)
        return count

    out = []
    for z in atlas["zones"]:
        if pieces(c for c, o in cells.items() if o is z) != 1:
            out.append(f"zone {z['zone_id']} is in pieces")
    for k in atlas["continents"]:
        if pieces(c for c, o in cells.items() if o["continent"] == k["id"]) != 1:
            out.append(f"continent {k['id']} is in pieces")
    level = levels(atlas, ranges)
    for (x, y), v in level.items():
        for c in ((x + 1, y), (x, y + 1), (x + 1, y + 1), (x - 1, y + 1)):
            if c in level and cells[c]["continent"] != cells[x, y]["continent"]:
                out.append(f"two continents touch at {c}")
            elif c in level and abs(level[c] - v) > MAX_JUMP:
                out.append(f"from level {v} at {(x, y)} to level {level[c]} at {c}")
    return out


def png(atlas, path):
    from PIL import Image, ImageDraw
    level, s = levels(atlas, zone_levels()), 18
    image = Image.new("RGB", (SIDE * s, SIDE * s), (38, 70, 104))
    draw = ImageDraw.Draw(image)
    for (x, y), v in level.items():
        t = v / 60
        draw.rectangle((x * s, y * s, x * s + s - 1, y * s + s - 1), fill=(int(60 + 190 * t), int(170 - 110 * t), 70))
        for dx, dy, line in ((1, 0, (x * s + s, y * s, x * s + s, y * s + s)), (0, 1, (x * s, y * s + s, x * s + s, y * s + s))):
            if x + dx < SIDE and y + dy < SIDE and atlas["rows"][y][x] != atlas["rows"][y + dy][x + dx]:
                draw.line(line, fill=(0, 0, 0), width=2)
        draw.text((x * s + 3, y * s + 3), str(v), fill=(255, 255, 255))
    image.save(path)


def main(args):
    atlas = build()
    text = text_of(atlas)
    bad = problems(atlas, zone_levels())
    print("\n".join(bad))
    if "--png" in args:
        png(atlas, args[args.index("--png") + 1])
        return 0
    if "--check" in args:
        same = OUT.exists() and OUT.read_text("utf8") == text
        print("atlas al día" if same else "atlas sin regenerar: py tools/world/atlas.py")
        return 0 if same and not bad else 1
    OUT.write_text(text, "utf8", newline="\n")
    print(f"{sum(c != SEA for r in atlas['rows'] for c in r)} provincias en {len(ATLAS)} zonas")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
