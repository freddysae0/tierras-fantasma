"""A canvas to draw the plans of the places (server/data/s22_worldgen/structures/).

Coordinates are terrain corners, x to the right and y down. A tile is the square
between a corner and the next ones, and you can walk on it if its 4 corners can
be walked on: that is the rule of the server (blueprint.hpp). check() walks the
plan like a player and refuses what the server would let through but nobody
could use: a mark behind a wall, two buildings in the same place, a sealed gate.
"""
import json
import math
import random
from collections import deque
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SHARED = ROOT / "shared" / "data"
TERRAIN = {t["code"]: t for t in json.loads((SHARED / "terrain.json").read_text("utf8"))["terrains"]}
OBJECTS = {o["code"]: o for o in json.loads((SHARED / "world_objects.json").read_text("utf8"))["objects"]}

# One character per terrain in the rows; styles name theirs with {ground}, {road}...
SYMBOLS = {
    None: " ", "cobble": ".", "flagstone": ":", "dirt": ",", "grass": "g", "moss": "m", "mud": "u", "ash": "a",
    "basalt": "b", "white_stone": "w", "marble": "M", "brass": "o", "deck": "=", "planks_ship": "-", "sand": "s",
    "snow": "n", "rock": "r", "cave": "c", "floor_wood": "f", "floor_stone": "t", "carpet": "k", "farmland": "l",
    "grass_dry": "y", "water_deep": "W", "water_shallow": "~", "water_swamp": "S", "breach_ground": "x",
    "lava": "L", "bone": "B", "otherworld": "O", "wall_stone": "#", "wall_wood": "H", "wall_cave": "C",
    "wall_ship": "P", "wall_brick": "R", "wall_marble": "A", "wall_basalt": "X", "wall_brass": "G",
    "foundation": "F", "{ground}": "1", "{road}": "2", "{plaza}": "3", "{wall}": "4", "{floor}": "5",
}


class Plan:
    def __init__(self, name, width, height, style=None, seed=1347):
        self.name, self.width, self.height = name, width, height
        self.style = style or {}  # sample values, to check a plan with {names}
        self.grid = [[None] * width for _ in range(height)]
        self.objects, self.marks, self.houses = [], {}, []
        self.origin = None
        self.gates = 0
        self.random = random.Random(f"{name}-{seed}")

    # --- ground ---------------------------------------------------------
    def put(self, terrain, x, y):
        x, y = int(round(x)), int(round(y))
        if 0 <= x < self.width and 0 <= y < self.height:
            self.grid[y][x] = terrain

    def rect(self, terrain, x0, y0, x1, y1):
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                self.put(terrain, x, y)

    def frame(self, terrain, x0, y0, x1, y1):
        for x in range(x0, x1 + 1):
            self.put(terrain, x, y0), self.put(terrain, x, y1)
        for y in range(y0, y1 + 1):
            self.put(terrain, x0, y), self.put(terrain, x1, y)

    def disc(self, terrain, cx, cy, rx, ry=None, inner=0.0, start=0, end=360, over=None):
        """An ellipse, a ring (inner: 0..1 of the radius) or an arc of it, in degrees clockwise from the east."""
        ry = ry or rx
        for y in range(self.height):
            for x in range(self.width):
                d = math.hypot((x - cx) / rx, (y - cy) / ry)
                angle = math.degrees(math.atan2(y - cy, x - cx)) % 360
                inside = (angle - start) % 360 <= (end - start if end - start >= 360 else (end - start) % 360)
                if inner <= d < 1 and inside and (over is None or self.grid[y][x] in over):
                    self.grid[y][x] = terrain

    def polygon(self, terrain, points):
        for y in range(self.height):
            for x in range(self.width):
                if inside_polygon(points, x, y):
                    self.grid[y][x] = terrain

    def path(self, terrain, points, width=4, over=None):
        """A road: every corner at width / 2 or less of the line."""
        half = width / 2
        for (x0, y0), (x1, y1) in zip(points, points[1:]):
            length = max(1e-6, (x1 - x0) ** 2 + (y1 - y0) ** 2)
            for y in range(int(min(y0, y1) - half), int(max(y0, y1) + half) + 2):
                for x in range(int(min(x0, x1) - half), int(max(x0, x1) + half) + 2):
                    if not (0 <= x < self.width and 0 <= y < self.height):
                        continue
                    t = min(1, max(0, ((x - x0) * (x1 - x0) + (y - y0) * (y1 - y0)) / length))
                    d = math.hypot(x - x0 - t * (x1 - x0), y - y0 - t * (y1 - y0))
                    if d < half + 0.01 and (over is None or self.grid[y][x] in over):
                        self.grid[y][x] = terrain

    def wall(self, terrain, points, width=1.5, closed=True):
        self.path(terrain, points + points[:1] if closed else points, width)

    def gate(self, terrain, x0, y0, x1, y1, mark):
        """An opening in the walls; the mark is the tile in its middle."""
        self.rect(terrain, x0, y0, x1, y1)
        self.gates += 1
        self.mark(f"gate_{self.gates}", *mark)

    # --- things -----------------------------------------------------------
    def object(self, code, x, y):
        self.objects.append((code, x, y))

    def build(self, code, x, y, mark=None, dx=0):
        """A building with the centre of its base at (x, y). `mark` stands in front of it."""
        w, h = self.footprint(code)
        cx = x + 0.5 if w % 2 else x
        self.objects.append((code, cx, y))
        self.houses.append((code, int(cx - w / 2), y - h, w, h))
        if mark:
            self.mark(mark, x + dx, y + 1)

    def mark(self, name, x, y):
        assert name not in self.marks, f"{self.name}: mark {name} repeated"
        self.marks[name] = (x + 0.5, y + 0.5)
        if name in ("plaza", "center", "entrance") and self.origin is None:
            self.origin = (x, y)

    def scatter(self, codes, count, x0, y0, x1, y1, over, apart=3.0, clear=2.0):
        """Loose decor on the given terrains, away from marks, buildings and each other."""
        placed = 0
        for _ in range(count * 30):
            if placed == count:
                return
            x, y = self.random.uniform(x0, x1), self.random.uniform(y0, y1)
            tx, ty = int(x), int(y)
            if not (0 <= tx < self.width - 1 and 0 <= ty < self.height - 1):
                continue
            if any(self.grid[ty + j][tx + i] not in over for j in (0, 1) for i in (0, 1)):
                continue
            if any(math.hypot(x - mx, y - my) < clear for mx, my in self.marks.values()):
                continue
            if any(math.hypot(x - ox, y - oy) < apart for _, ox, oy in self.objects):
                continue
            if any(bx - 1 < x < bx + w + 1 and by - 1 < y < by + h + 2 for _, bx, by, w, h in self.houses):
                continue
            self.objects.append((self.random.choice(codes), round(x, 1), round(y, 1)))
            placed += 1

    # --- checks -------------------------------------------------------------
    def styled(self, text):
        for key, value in self.style.items():
            text = text.replace("{" + key + "}", value)
        return text

    def footprint(self, code):
        return OBJECTS[self.styled(code)].get("footprint", [0, 0])

    def solid(self):
        """True where a corner cannot be walked on (outside: free land)."""
        out = [[t is not None and not TERRAIN[self.styled(t)].get("walkable", True) for t in row] for row in self.grid]
        for code, x, y in self.objects:
            w, h = self.footprint(code)
            if w:
                left = round(x - w / 2)
                for cy in range(y - h + 1, y):
                    for cx in range(left + 1, left + w):
                        out[cy][cx] = True
        return out

    def check(self, required):
        solid, problems = self.solid(), []
        w, h = self.width - 1, self.height - 1

        def free(x, y):
            if not (0 <= x < w and 0 <= y < h):
                return True
            return not (solid[y][x] or solid[y][x + 1] or solid[y + 1][x] or solid[y + 1][x + 1])

        def dry(x, y):
            return not any((self.grid[y + j][x + i] or "").startswith("water") for j in (0, 1) for i in (0, 1))

        start = tuple(int(v) for v in self.marks[next(iter(self.marks))])
        if "plaza" in self.marks:
            start = tuple(int(v) for v in self.marks["plaza"])
        seen, queue = {start}, deque([start])
        while queue:
            x, y = queue.popleft()
            for tile in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
                if -1 <= tile[0] <= w and -1 <= tile[1] <= h and tile not in seen and free(*tile):
                    seen.add(tile)
                    queue.append(tile)
        if (-1, -1) not in seen:
            problems.append("nobody can get out")
        for name in required:
            if name not in self.marks:
                problems.append(f"mark {name} is missing")
        for name, (mx, my) in self.marks.items():
            tile = (int(mx), int(my))
            if tile not in seen or not free(*tile):
                problems.append(f"mark {name} at {tile} cannot be reached")
            elif not dry(*tile):
                problems.append(f"mark {name} at {tile} is in the water")
            for other, (ox, oy) in self.marks.items():
                if name < other and math.hypot(mx - ox, my - oy) < 2:
                    problems.append(f"marks {name} and {other} are together")
            for code, bx, by, bw, bh in self.houses:
                if bx <= mx <= bx + bw and by - 2 < my < by:
                    problems.append(f"mark {name} is hidden behind {code}")
        for i, (code, bx, by, bw, bh) in enumerate(self.houses):
            if bx < 0 or by < 0 or bx + bw > w or by + bh > h:
                problems.append(f"{code} at {(bx, by)} does not fit")
                continue
            if any((bx + k, by + bh) not in seen for k in range(bw)):
                problems.append(f"{code} at {(bx, by)} has its front blocked")
            for other, ox, oy, ow, oh in self.houses[i + 1:]:
                if bx < ox + ow and ox < bx + bw and by < oy + oh and oy < by + bh:
                    problems.append(f"{code} at {(bx, by)} overlaps {other} at {(ox, oy)}")
        if problems:
            raise SystemExit(f"{self.name}:\n  " + "\n  ".join(problems))

    # --- output ---------------------------------------------------------------
    def to_json(self, notes=""):
        used = sorted({t for row in self.grid for t in row if t}, key=lambda t: SYMBOLS[t])
        lines = ["{", f'  "name": {json.dumps(self.name, ensure_ascii=False)},']
        if notes:
            lines.append(f'  "notes": {json.dumps(notes, ensure_ascii=False)},')
        legend = ", ".join(f'"{SYMBOLS[t]}": {{ "terrain": "{t}" }}' for t in used)
        lines += [f'  "legend": {{ {legend} }},', f'  "origin": [{self.origin[0]}, {self.origin[1]}],', '  "rows": [']
        lines.append(",\n".join('    "' + "".join(SYMBOLS[t] for t in row) + '"' for row in self.grid))
        lines += ["  ],", '  "objects": [']
        lines.append(",\n".join(f'    {{ "object": "{c}", "x": {x:g}, "y": {y:g} }}' for c, x, y in self.objects))
        lines += ["  ],", '  "marks": {']
        lines.append(",\n".join(f'    "{k}": [{x:g}, {y:g}]' for k, (x, y) in self.marks.items()))
        return "\n".join(lines + ["  }", "}"]) + "\n"


def inside_polygon(points, x, y):
    inside = False
    for (x0, y0), (x1, y1) in zip(points, points[1:] + points[:1]):
        if (y0 > y) != (y1 > y) and x < (x1 - x0) * (y - y0) / (y1 - y0) + x0:
            inside = not inside
    return inside


def around(cx, cy, r, degrees, ry=None):
    """The corner at that angle of a circle, clockwise from the east."""
    a = math.radians(degrees)
    return round(cx + r * math.cos(a)), round(cy + (ry or r) * math.sin(a))
