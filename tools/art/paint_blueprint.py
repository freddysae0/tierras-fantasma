"""Paint the blueprint of a place or a dungeon with the real art, without the game.

    python tools/art/paint_blueprint.py server/data/s22_worldgen/structures/city_human.json
    python tools/art/paint_blueprint.py <file.json> --marks --night --out folder/name.png

Reads the format of server/data/s22_worldgen/structures/README.md and draws it
like the client does (client/world: TerrainWalls, TerrainArt, WorldObjectView):
the same ground under the buildings, the same walls and the same order of the
objects. Writes art/build/blueprints/<name>.png, one game pixel per pixel.

    --marks         name of every mark, on its spot, and the tiles nobody can step on
    --night         as in the dark, to look at the lights
    --ground CODE   what there is where the blueprint paints nothing (grass; void in a dungeon)
    --people        an LPC character on each mark, to judge the sizes
    --scale N       bigger or smaller (0.5, 2...)

It prints the size, how many objects there are and the marks that a person
cannot stand on.
"""

from __future__ import annotations

import argparse
import json
import math
import sys
from functools import lru_cache
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

from sprite import REPO

ASSETS = REPO / "client" / "assets"
TILE, SHEET = 32, 128
EDGE_NOISE = 0.16      # TerrainArt.EDGE_NOISE
LIP = 7                # TerrainArt.VOID_LIP
NIGHT = (0.30, 0.32, 0.52)
PERSON = ("body_type/body_male", "feet/feet_boots_basic_male", "legs/legs_pants_male", "torso/torso_armour_leather_male", "head/heads_human_male_male", "hair_style/hair_plain_male")

# TerrainTileSet.LAYER_ORDER, read from the client so they cannot differ.
def layer_order() -> list[str]:
    text = (REPO / "client/world/terrain_tileset.gd").read_text(encoding="utf-8")
    return json.loads("[" + text.split("const LAYER_ORDER := [", 1)[1].split("]", 1)[0] + "]")


class Terrain:
    def __init__(self) -> None:
        data = json.loads((REPO / "shared/data/terrain.json").read_text(encoding="utf-8"))
        self.by_id = {t["id"]: t for t in data["terrains"]}
        self.ids = {t["code"]: t["id"] for t in data["terrains"]}
        self.pairs = {(self.ids[p["top"]], self.ids[p["bottom"]]): p["art"] for p in data["transitions"]}
        self.order = layer_order()

    def code(self, i: int) -> str:
        return self.by_id[i]["code"]

    def is_wall(self, i: int) -> bool:
        return self.code(i).startswith("wall_")

    def rank(self, i: int) -> int:
        code = self.code(i)
        return self.order.index(code if code in self.order else "dirt")


# ------------------------------------------------------------------ the blueprint

class Blueprint:
    def __init__(self, path: Path, terrain: Terrain, objects: dict) -> None:
        data = json.loads(path.read_text(encoding="utf-8"))
        rows = data["rows"]
        self.name = data.get("name", path.stem)
        self.w, self.h = max(map(len, rows)), len(rows)
        self.corners: list[list[int | None]] = [[None] * self.w for _ in range(self.h)]
        self.objects: list[tuple[dict, float, float]] = []
        self.marks: dict[str, tuple[float, float]] = {}
        for y, row in enumerate(rows):
            for x, char in enumerate(row):
                if char == " " and char not in data["legend"]:
                    continue
                if char not in data["legend"]:
                    raise SystemExit(f"{self.name}: '{char}' (fila {y}, columna {x}) no está en la leyenda")
                symbol = data["legend"][char]
                if "terrain" in symbol:
                    self.corners[y][x] = self.look_up(terrain.ids, symbol["terrain"], "terreno")
                if "object" in symbol:
                    o = self.look_up(objects, symbol["object"], "objeto")
                    foot = o.get("footprint")
                    self.objects.append((o, x + (0 if foot and foot[0] % 2 == 0 else 0.5), y + (0 if foot else 0.5)))
                if symbol.get("mark"):
                    self.marks[symbol["mark"]] = (x + 0.5, y + 0.5)
        for item in data.get("objects", []):
            self.objects.append((self.look_up(objects, item["object"], "objeto"), item["x"], item["y"]))
        for name, (x, y) in data.get("marks", {}).items():
            self.marks[name] = (x, y)
        for o, x, y in self.objects:
            if "footprint" in o:
                a, b = o["footprint"]
                left, bottom = round(x - a / 2 + 1e-6), round(y + 1e-6)
                if left < 0 or bottom - b < 0 or left + a >= self.w or bottom >= self.h:
                    raise SystemExit(f"{self.name}: {o['code']} en ({x}, {y}) no cabe")
                for cy in range(bottom - b + 1, bottom):
                    for cx in range(left + 1, left + a):
                        self.corners[cy][cx] = terrain.ids["foundation"]

    def look_up(self, table: dict, code: str, what: str):
        if code not in table:
            raise SystemExit(f"{self.name}: no existe el {what} \"{code}\"")
        return table[code]


# ------------------------------------------------------------------ the ground, like the client

def ground_of(corners: np.ndarray, terrain: Terrain) -> np.ndarray:
    """TerrainWalls.ground_of: what there is under walls and buildings."""
    covered = np.vectorize(lambda i: terrain.is_wall(i) or terrain.code(i) == "foundation")(corners)
    ground = corners.copy()
    h, w = corners.shape
    known = ~covered
    void = corners == terrain.ids["void"]
    for start in (known & ~void, known & void):      # the void, only if there is no other
        queue = [(int(x), int(y)) for y, x in np.argwhere(start)]
        for x, y in queue:
            for nx, ny in ((x, y + 1), (x - 1, y), (x + 1, y), (x, y - 1)):
                if 0 <= nx < w and 0 <= ny < h and covered[ny, nx]:
                    covered[ny, nx] = False
                    ground[ny, nx] = ground[y, x]
                    queue.append((nx, ny))
    return ground


def _hash(x, y, seed):
    h = (x * 374761393 + y * 668265263 + seed * 2147483647) & 0x7FFFFFFF
    h = ((h ^ (h >> 13)) * 1274126177) & 0x7FFFFFFF
    return (h & 0xFFFF) / 65535.0


def _value_noise(cell: int, seed: int) -> np.ndarray:
    period = SHEET // cell
    g = np.arange(SHEET) // cell
    f = (np.arange(SHEET) - g * cell) / cell
    f = f * f * (3 - 2 * f)
    lattice = np.array([[_hash(x, y, seed) for x in range(period)] for y in range(period)])
    n = (g + 1) % period
    top = lattice[g][:, g] * (1 - f) + lattice[g][:, n] * f
    low = lattice[n][:, g] * (1 - f) + lattice[n][:, n] * f
    return top * (1 - f)[:, None] + low * f[:, None]


class Painter:
    """The 4 x 4 sheet of every kind of tile (TerrainArt)."""

    def __init__(self, terrain: Terrain) -> None:
        self.t = terrain
        self.sheets: dict[tuple, np.ndarray] = {}

    @staticmethod
    @lru_cache(None)
    def art(name: str) -> np.ndarray | None:
        for path in (ASSETS / "terrain" / f"{name}.png", ASSETS / "terrain" / f"{name}#0.png"):
            if path.exists():
                return np.asarray(Image.open(path).convert("RGBA")).astype(float)
        return None

    def base(self, i: int) -> np.ndarray:
        image = self.art(f"terrain.{self.t.code(i)}")
        if image is None:
            color = self.t.by_id[i]["color"]
            image = np.full((SHEET, SHEET, 4), [int(color[k:k + 2], 16) for k in (0, 2, 4)] + [255.0])
        return image

    @lru_cache(None)
    def inside(self, i: int, mask: int) -> np.ndarray:
        u = (np.arange(SHEET) % TILE + 0.5) / TILE
        c = [mask >> k & 1 for k in range(4)]
        w = np.outer(1 - u, 1 - u) * c[0] + np.outer(1 - u, u) * c[1] + np.outer(u, 1 - u) * c[2] + np.outer(u, u) * c[3]
        if self.t.by_id[i].get("edge") == "straight":
            return w >= 0.5
        noise = 0.65 * _value_noise(8, i) + 0.35 * _value_noise(4, i + 97)
        return w + (noise - 0.5) * 2 * EDGE_NOISE * (1 - np.abs(w - 0.5) * 2) >= 0.5

    def ground(self, corners: tuple) -> np.ndarray:
        kinds = sorted(dict.fromkeys(corners), key=self.t.rank)
        if len(kinds) == 1:
            return self.base(kinds[0])
        if len(kinds) == 2:
            for top, bottom in (kinds, kinds[::-1]):
                if (top, bottom) in self.t.pairs:
                    mask = sum(1 << k for k in range(4) if corners[k] == top)
                    image = self.art(f"terrain.t.{self.t.pairs[(top, bottom)]}@{mask}")
                    if image is not None:
                        return image
        out = self.base(kinds[0]).copy()
        over_void = self.t.code(kinds[0]) == "void"
        for n, i in enumerate(kinds[1:], 1):
            mask = sum(1 << k for k in range(4) if kinds.index(corners[k]) >= n)
            inside = self.inside(i, mask)
            tiles = inside.reshape(4, TILE, 4, TILE)
            if over_void:
                lip = np.zeros_like(tiles)
                for d in range(1, LIP + 1):
                    lip[:, d:] |= tiles[:, :-d]
                lip = (lip & ~tiles).reshape(SHEET, SHEET)
                out[lip] = self.base(i)[lip] * [0.4, 0.4, 0.4, 1]
            rim = np.zeros_like(tiles)
            rim[:, :-1] |= ~tiles[:, 1:]
            rim[:, 1:] |= ~tiles[:, :-1]
            rim[..., :-1] |= ~tiles[..., 1:]
            rim[..., 1:] |= ~tiles[..., :-1]
            rim = (rim & tiles).reshape(SHEET, SHEET)
            out[inside] = self.base(i)[inside]
            out[rim] = self.base(i)[rim] * [0.62, 0.62, 0.62, 1]
        return out

    def sheet(self, ground: tuple, walls: tuple) -> np.ndarray:
        key = (ground, walls)
        if key not in self.sheets:
            mask = sum(1 << k for k in range(4) if self.t.is_wall(walls[k]))
            if mask:
                code = self.t.code(next(i for i in walls if self.t.is_wall(i)))
            if mask == 15:
                image = self.art(f"terrain.{code}")
            else:
                image = self.ground(ground)
                over = self.art(f"terrain.w.{code}@{mask}") if mask else None
                if over is not None:
                    a = over[..., 3:] / 255
                    image = image * (1 - a) + over * a
                    image[..., 3] = 255
            self.sheets[key] = image.astype(np.uint8)
        return self.sheets[key]


def paint_ground(corners: np.ndarray, terrain: Terrain) -> Image.Image:
    painter = Painter(terrain)
    ground = ground_of(corners, terrain)
    h, w = corners.shape
    out = np.zeros(((h - 1) * TILE, (w - 1) * TILE, 4), np.uint8)
    for y in range(h - 1):
        for x in range(w - 1):
            four = [tuple(int(a[y + j, x + i]) for j in (0, 1) for i in (0, 1)) for a in (ground, corners)]
            if terrain.ids["void"] in four[1]:            # TerrainWalls.resolve
                four[0] = tuple(terrain.ids["void"] if terrain.is_wall(c) else g for g, c in zip(*four))
            sx, sy = x % 4 * TILE, y % 4 * TILE
            out[y * TILE:(y + 1) * TILE, x * TILE:(x + 1) * TILE] = painter.sheet(*four)[sy:sy + TILE, sx:sx + TILE]
    return Image.fromarray(out)


# ------------------------------------------------------------------ the objects

@lru_cache(None)
def manifest() -> dict:
    return json.loads((ASSETS / "manifest.json").read_text(encoding="utf-8"))


def picture(art: str) -> Image.Image | None:
    entry = manifest().get(art)
    if entry is None:
        return None
    return Image.open(ASSETS / entry["group"] / f"{art}{'#0' if entry['frames'] > 1 else ''}.png").convert("RGBA")


def anchor(art: str, size: tuple[int, int], solid: bool) -> tuple[float, float]:
    """WorldObjectView.anchor_for."""
    collision = manifest()[art].get("collision")
    if not collision:
        return size[0] / 2, size[1] - 2
    boxes = []
    for part in collision.split(";"):
        shape, numbers = part.split()
        n = [float(v) for v in numbers.split(",")]
        boxes.append((n[0] - n[2], n[1] - n[2], n[0] + n[2], n[1] + n[2]) if shape == "circle" else (n[0], n[1], n[0] + n[2], n[1] + n[3]))
    x = (min(b[0] for b in boxes) + max(b[2] for b in boxes)) / 2
    return x, max(b[3] for b in boxes) if solid else (boxes[0][1] + boxes[0][3]) / 2


@lru_cache(None)
def person() -> Image.Image:
    """Somebody dressed, standing and looking at us."""
    figure = Image.new("RGBA", (64, 64))
    for name in PERSON:
        with Image.open(ASSETS / "characters/lpc" / f"{name}.png") as sheet:
            figure.alpha_composite(sheet.convert("RGBA").crop((0, 640, 64, 704)))
    return figure


def light_mask(size: tuple[int, int], lights: list[tuple[float, float, float, tuple]]) -> np.ndarray:
    glow = np.ones((size[1], size[0], 3)) * NIGHT
    for x, y, radius, color in lights:
        r = int(radius * TILE)
        x0, x1, y0, y1 = max(0, int(x) - r), min(size[0], int(x) + r), max(0, int(y) - r), min(size[1], int(y) + r)
        if x0 >= x1 or y0 >= y1:
            continue
        yy, xx = np.mgrid[y0:y1, x0:x1]
        d = np.clip(1 - np.hypot(xx - x, yy - y) / r, 0, 1)
        glow[y0:y1, x0:x1] += (d * d * (3 - 2 * d))[..., None] * color
    return np.clip(glow, 0, 1.25)


def paint(path: Path, ground: str | None = None, marks: bool = False, night: bool = False, people: bool = False) -> tuple[Image.Image, list[str]]:
    """(picture, notes for whoever draws the blueprint)."""
    terrain = Terrain()
    objects = {o["code"]: o for o in json.loads((REPO / "shared/data/world_objects.json").read_text(encoding="utf-8"))["objects"]}
    plan = Blueprint(path, terrain, objects)
    fill = terrain.ids[ground or ("void" if "s25_dungeons" in path.as_posix() else "grass")]
    margin = 0 if ground is None and terrain.code(fill) == "void" else 3
    pad = 8 if margin else 2                  # tall buildings of the first rows
    corners = np.full((plan.h + pad + margin + 1, plan.w + 2 * margin + 1), fill)
    for y, row in enumerate(plan.corners):
        for x, value in enumerate(row):
            if value is not None:
                corners[y + pad, x + margin] = value
    image = paint_ground(corners, terrain)
    notes, lights, things = [], [], []
    for o, x, y in plan.objects:
        sprite = picture(o.get("art", ""))
        if sprite is None:
            notes.append(f"sin dibujo: {o['code']}")
            continue
        ax, ay = anchor(o["art"], sprite.size, "footprint" in o)
        px, py = (x + margin) * TILE, (y + pad) * TILE
        things.append((py, sprite, round(px - ax), round(py - ay)))
        if "light" in o:
            color = tuple(int(o["light"]["color"][k:k + 2], 16) / 255 for k in (0, 2, 4))
            low = 20 if o.get("footprint", [0])[0] >= 3 else ay - min(ay, sprite.height * 0.3)
            lights.append((px, py - low, o["light"]["radius"], color))
    if people:
        for x, y in plan.marks.values():
            things.append(((y + pad) * TILE, person(), round((x + margin) * TILE - 32), round((y + pad) * TILE - 60)))
    for _, sprite, x, y in sorted(things, key=lambda t: t[0]):
        clip = sprite.crop((max(0, -x), max(0, -y), sprite.width, sprite.height))
        image.alpha_composite(clip, (max(0, x), max(0, y))) if clip.width and clip.height else None
    if night:
        pixels = np.asarray(image).astype(float)
        pixels[..., :3] = np.clip(pixels[..., :3] * light_mask(image.size, lights), 0, 255)
        image = Image.fromarray(pixels.astype(np.uint8))
    walkable = np.vectorize(lambda i: terrain.by_id[i]["walkable"])(corners)
    free = walkable[:-1, :-1] & walkable[1:, :-1] & walkable[:-1, 1:] & walkable[1:, 1:]
    for name, (x, y) in plan.marks.items():
        if not free[math.floor(y) + pad, math.floor(x) + margin]:
            notes.append(f"la marca {name} ({x}, {y}) cae donde no se puede pisar")
    if marks:
        veil = Image.new("RGBA", image.size)
        draw = ImageDraw.Draw(veil)
        for ty, tx in zip(*np.nonzero(~free)):
            draw.rectangle((tx * TILE, ty * TILE, tx * TILE + 31, ty * TILE + 31), fill=(255, 40, 40, 56))
        for name, (x, y) in plan.marks.items():
            px, py = (x + margin) * TILE, (y + pad) * TILE
            draw.ellipse((px - 4, py - 4, px + 4, py + 4), fill=(255, 230, 80, 255), outline=(40, 20, 30, 255))
            box = draw.textbbox((px + 7, py - 6), name)
            draw.rectangle((box[0] - 2, box[1] - 1, box[2] + 2, box[3] + 1), fill=(30, 20, 30, 200))
            draw.text((px + 7, py - 6), name, fill=(255, 240, 180, 255))
        image.alpha_composite(veil)
    notes.insert(0, f"{plan.name}: {plan.w} x {plan.h} esquinas, {len(plan.objects)} objetos, {len(lights)} luces, {len(plan.marks)} marcas")
    return image, notes


def main() -> int:
    sys.stdout.reconfigure(encoding="utf-8")
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("file", type=Path)
    parser.add_argument("--marks", action="store_true")
    parser.add_argument("--night", action="store_true")
    parser.add_argument("--people", action="store_true")
    parser.add_argument("--ground")
    parser.add_argument("--scale", type=float, default=1.0)
    parser.add_argument("--out", type=Path)
    args = parser.parse_args()
    image, notes = paint(args.file, args.ground, args.marks, args.night, args.people)
    if args.scale != 1:
        size = (round(image.width * args.scale), round(image.height * args.scale))
        image = image.resize(size, Image.Resampling.NEAREST if args.scale > 1 else Image.Resampling.BOX)
    out = args.out or REPO / "art/build/blueprints" / f"{args.file.stem}{'_noche' if args.night else ''}.png"
    out.parent.mkdir(parents=True, exist_ok=True)
    image.save(out)
    print("\n".join(notes))
    print(out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
