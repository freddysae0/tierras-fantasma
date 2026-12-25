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
MAX_OBJECTS = 200  # in the 64 x 64 tiles of any chunk; the message carries 255 (docs/sistemas/22)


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

    def mark_mailbox(self):
        """The NPC that opens the mail stands on the mailbox (08, 11). Marked when everything
        is in its place: a mark moves what is filled in at random after it."""
        for x, y in [(x, y) for code, x, y in self.objects if code == "mailbox"]:
            self.mark("mailbox", int(x), int(y))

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
            if any(math.hypot(x - mx, y - my) < clear or (abs(x - mx) < 1.4 and 0 < y - my < 3)
                   for mx, my in self.marks.values()):      # nobody stands behind a tree
                continue
            if any(math.hypot(x - ox, y - oy) < apart for _, ox, oy in self.objects):
                continue
            if any(bx - 1 < x < bx + w + 1 and by - 1 < y < by + h + 2 for _, bx, by, w, h in self.houses):
                continue
            self.objects.append((self.random.choice(codes), round(x, 1), round(y, 1)))
            placed += 1

    # --- filling a place with life ------------------------------------------
    # The hand draws the streets, the square and what matters; these fill the
    # blocks between them, always the same way for the same name.
    def reached(self):
        """The tiles a player can walk to from the square."""
        solid = self.solid()
        w, h = self.width - 1, self.height - 1

        def free(x, y):
            if not (0 <= x < w and 0 <= y < h):
                return True
            return not (solid[y][x] or solid[y][x + 1] or solid[y + 1][x] or solid[y + 1][x + 1])

        start = tuple(int(v) for v in self.marks.get("plaza") or next(iter(self.marks.values())))
        seen, queue = {start}, deque([start])
        while queue:
            x, y = queue.popleft()
            for tile in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
                if -1 <= tile[0] <= w and -1 <= tile[1] <= h and tile not in seen and free(*tile):
                    seen.add(tile)
                    queue.append(tile)
        return seen

    def open_everywhere(self):
        """Every mark and every door can still be walked to, and the way out too."""
        seen = self.reached()
        return ((-1, -1) in seen and all((int(x), int(y)) in seen for x, y in self.marks.values())
                and all((bx + k, by + bh) in seen for _, bx, by, bw, bh in self.houses for k in range(bw)))

    def room(self, bx, by, w, h, over, side=1, behind=2):
        """Can something with that footprint stand there, on `over` and apart from the rest?"""
        if bx < 1 or by < 1 or bx + w + 1 >= self.width or by + h + 2 >= self.height:
            return False
        if any(self.grid[y][x] not in over for y in range(by, by + h + 1) for x in range(bx, bx + w + 1)):
            return False
        for _, ox, oy, ow, oh in self.houses:
            if bx < ox + ow + side and ox < bx + w + side and by < oy + oh + behind and oy < by + h + behind:
                return False
        for code, ox, oy in self.objects:
            ow, oh = self.footprint(code)
            if bx - ow / 2 - .4 < ox < bx + w + ow / 2 + .4 and by - .5 < oy < by + h + oh + .6:
                return False
        return not any(bx - 1 < mx < bx + w + 1 and by - 2 <= my < by + h + 1 for mx, my in self.marks.values())

    def distances(self, streets):
        """How far each corner is from a street."""
        far = {}
        queue = deque((x, y, 0) for y in range(self.height) for x in range(self.width) if self.grid[y][x] in streets)
        while queue:
            x, y, d = queue.popleft()
            if (x, y) not in far and 0 <= x < self.width and 0 <= y < self.height:
                far[x, y] = d
                queue.extend(((x + 1, y, d + 1), (x - 1, y, d + 1), (x, y + 1, d + 1), (x, y - 1, d + 1)))
        return far

    def fill(self, codes, count, over, streets=None, box=None, side=1, reach=5, lane=None, behind=2):
        """Up to `count` more buildings on `over`, in rows with the door to the closest street."""
        far = self.distances(streets) if streets else {}
        x0, y0, x1, y1 = box or (0, 0, self.width - 1, self.height - 1)
        spots = []
        for y in range(max(3, y0), min(self.height - 2, y1) + 1):
            for x in range(max(2, x0), min(self.width - 3, x1) + 1):
                d = far.get((x, y + 1), 99) if streets else 0
                if d <= reach:
                    spots.append((d + self.random.uniform(0, 2.5), x, y))
        done = 0
        for _, x, y in sorted(spots):
            if done == count:
                break
            for code in self.random.sample(codes, len(codes)):
                w, h = self.footprint(code)
                bx = x - w // 2
                if self.room(bx, y - h, w, h, over, side, behind):
                    break
            else:
                continue
            self.objects.append((code, bx + w / 2, y))
            self.houses.append((code, bx, y - h, w, h))
            if not self.open_everywhere():
                self.objects.pop(), self.houses.pop()
                continue
            step = next((k for k in range(1, 5) if far.get((x, y + k)) == 0), None)
            if lane and step and all(self.grid[y + k][x] in over for k in range(1, step)):
                self.rect(lane, x, y + 1, x + 1, y + step - 1)
            done += 1
        return done

    def clear(self, x, y, apart=0.9, marks=1.3):
        """Can a small thing stand at that exact point?"""
        tx, ty = int(x), int(y)
        if not (0 <= tx < self.width - 1 and 0 <= ty < self.height - 1):
            return False
        for t in (self.grid[ty + j][tx + i] for j in (0, 1) for i in (0, 1)):
            if t is not None and (t.startswith("water") or not TERRAIN[self.styled(t)].get("walkable", True)):
                return False
        if any(math.hypot(x - mx, y - my) < marks for mx, my in self.marks.values()):
            return False
        for code, ox, oy in self.objects:
            w, h = self.footprint(code)
            if w and ox - w / 2 - .4 < x < ox + w / 2 + .4 and oy - h - 1 < y < oy + .35:
                return False
            if not w and math.hypot(x - ox, y - oy) < apart:
                return False
        return True

    def dress(self, things, chance=0.8, most=99, first=0):
        """What people leave by the walls of their houses, at both sides of the front."""
        for code, bx, by, bw, bh in self.houses[first:]:
            for x, step in ((bx - .7, -.8), (bx + bw + .7, .8)):
                if self.random.random() > chance or most <= 0:
                    continue
                for k in range(self.random.randint(1, 2)):
                    at = round(x + step * k, 1), round(by + bh - .3 + .35 * k, 1)
                    if self.clear(*at, apart=.7):
                        self.object(self.random.choice(things), *at)
                        most -= 1

    def lights(self, code, streets, every=8.0, most=99):
        """Lamps at a steady pace along the edge of the streets."""
        lit = [(x, y) for c, x, y in self.objects if OBJECTS[self.styled(c)].get("light") and not self.footprint(c)[0]]
        for y in range(1, self.height - 1):
            for x in range(1, self.width - 1):
                if most <= 0 or self.grid[y][x] not in streets:
                    continue
                if all(self.grid[y + j][x + i] in streets for i, j in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                    continue
                at = x + .5, y + .5
                if all(math.hypot(at[0] - lx, at[1] - ly) >= every for lx, ly in lit) and self.clear(*at):
                    self.object(code, *at)
                    lit.append(at)
                    most -= 1

    def plots(self, count, over, plants, soil="farmland", fence="fence_h", size=(3, 5, 2, 3)):
        """Little gardens: tilled soil, a fence in front and rows of plants."""
        for _ in range(count * 80):
            if not count:
                return
            w, h = self.random.randint(size[0], size[1]), self.random.randint(size[2], size[3])
            x, y = self.random.randint(2, self.width - w - 3), self.random.randint(2, self.height - h - 3)
            if not self.room(x, y, w, h, over, 1, 1):
                continue
            self.rect(soil, x, y, x + w, y + h)
            for k in range(w):
                if fence:
                    self.object(fence, x + k + .5, y + h + .3)
                if plants and k % 2 == 0:
                    self.object(self.random.choice(plants), x + k + .8, y + h - .7)
            count -= 1

    def spread(self, codes, count, over, apart=2.5, box=None, tries=60):
        """Furniture of the streets, also what has a footprint, without closing any way."""
        x0, y0, x1, y1 = box or (1, 1, self.width - 3, self.height - 3)
        for _ in range(count * tries):
            if not count:
                return
            code = self.random.choice(codes)
            w, h = self.footprint(code)
            x, y = self.random.randint(x0, x1), self.random.randint(y0, y1)
            if w:
                if not self.room(x, y - h, w, h, over, 1, 2):
                    continue
                at = x + w / 2, y
            else:
                at = x + .5, y + .5
                if any(self.grid[y + j][x + i] not in over for j in (0, 1) for i in (0, 1)) or not self.clear(*at):
                    continue
            if any(math.hypot(at[0] - ox, at[1] - oy) < apart for _, ox, oy in self.objects):
                continue
            self.object(code, *at)
            if w and not self.open_everywhere():
                self.objects.pop()
                continue
            count -= 1

    def things(self, code, points):
        """The same thing at each of those tiles, where there is room."""
        for x, y in points:
            if self.clear(x + .5, y + .5):
                self.object(code, x + .5, y + .5)

    def yards(self, count, over, w=5, h=3, inside=("haystack", "sack_a", "haystack")):
        """Fenced pens, open to the south."""
        for _ in range(count * 200):
            x, y = self.random.randint(2, self.width - w - 3), self.random.randint(2, self.height - h - 3)
            if not count or not self.room(x, y, w, h, over, 2, 3):
                continue
            for k in range(w):
                self.object("fence_h", x + k + .5, y + .3)
                if k not in (w // 2, w // 2 - 1):
                    self.object("fence_h", x + k + .5, y + h + .3)
            for k in range(h):
                self.object("fence_v", x + .1, y + k + .9), self.object("fence_v", x + w - .1, y + k + .9)
            for i, code in enumerate(inside[:w // 2 + 1]):
                self.object(code, x + 1 + i * 1.5, y + 1.3 + (i % 2) * 1.2)
            count -= 1

    def hearths(self, count, over, seat="bench"):
        """Fires with a seat at each side."""
        for _ in range(count * 200):
            x, y = self.random.randint(3, self.width - 6), self.random.randint(3, self.height - 4)
            if count and self.room(x - 1, y - 1, 4, 2, over, 1, 1):
                self.object("campfire", x + .5, y + .5), self.object(seat, x - .9, y + .6), self.object(seat, x + 1.9, y + .6)
                count -= 1

    def crowd(self):
        """The 64 x 64 window with the most objects: (how many, x, y)."""
        return max((sum(x0 <= x < x0 + 64 and y0 <= y < y0 + 64 for _, x, y in self.objects), x0, y0)
                   for x0 in range(0, max(1, self.width - 63), 4) for y0 in range(0, max(1, self.height - 63), 4))

    def thin(self):
        """Takes away loose decor until no chunk can carry too much."""
        loose = ("bush", "tree_", "rock_", "debris_", "sack_", "crate_", "barrel", "woodpile", "reeds", "haystack")
        while True:
            many, x0, y0 = self.crowd()
            if many <= MAX_OBJECTS:
                return
            there = [o for o in self.objects if o[0].startswith(loose) and x0 <= o[1] < x0 + 64 and y0 <= o[2] < y0 + 64]
            self.objects.remove(self.random.choice(there))

    def moor(self, count, water="water_deep"):
        """Boats on the water, close to where people walk."""
        shore = [(x, y) for y in range(3, self.height - 3) for x in range(3, self.width - 3)
                 if all(self.grid[y + j][x + i] == water for i in (-2, -1, 0, 1, 2) for j in (-3, -2, -1, 0, 1))
                 and any((self.grid[y + j][x + i] or "water") in ("deck", "planks_ship") for i in (-3, 3) for j in (-1, 0))]
        self.random.shuffle(shore)
        for x, y in shore:
            if count and all(math.hypot(x - ox, y - oy) > 5 for _, ox, oy in self.objects):
                self.object("boat", x, y)
                count -= 1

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
        crowd = self.crowd()[0]
        if crowd > MAX_OBJECTS:
            problems.append(f"{crowd} objects may fall in one chunk, at most {MAX_OBJECTS}")
        w, h = self.width - 1, self.height - 1

        def free(x, y):
            if not (0 <= x < w and 0 <= y < h):
                return True
            return not (solid[y][x] or solid[y][x + 1] or solid[y + 1][x] or solid[y + 1][x + 1])

        def dry(x, y):
            return not any((self.grid[y + j][x + i] or "").startswith("water") for j in (0, 1) for i in (0, 1))

        seen = self.reached()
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
