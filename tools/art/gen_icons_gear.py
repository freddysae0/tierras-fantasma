"""Generator for the weapon and armor icons (catalog sections 5.3 and 5.4).

    python tools/art/gen_icons_gear.py    # rewrites art/sprites/icons_gear/**/*.sprite

Every item is drawn once and comes out in several metals or tones by swapping
the ramps of its roles. A drawing does not use palette names directly: it uses
roles ("m" = metal, "h" = haft, "c" = cloth...) and each variant says which
ramp plays each role. That is how one sword becomes copper, bronze, iron,
steel and silver.

A drawing is a 32 x 32 text grid. Each character of its legend is either
  - an automatic region: (role, None), shaded from its own edges (light from
    the top-left: lit rim on the top and left, shadow on the bottom and right);
  - an explicit pixel: (role, shade), with shade 0 (darkest) to 5 (lightest).
The outline is added afterwards around the whole silhouette, in shade 0 of the
role it touches (a dark tone of the item's own color, never black). Drawings
leave 2 px free at the border: 1 px for the outline and 1 px of transparent
margin that the quality frame of the interface needs.

The drawings live in gen_icons_gear_weapons.py and gen_icons_gear_armor.py.
"""

from __future__ import annotations

from dataclasses import dataclass, field

from sprite import REPO, from_pixels

OUT = REPO / "art" / "sprites" / "icons_gear"
SIZE = 32

# Metal variants of the weapons (catalog 5.3): role "m" takes the metal ramp.
METALS = {
    "copper": "copper",
    "bronze": "gear_bronze",
    "iron": "iron",
    "steel": "gear_steel",
    "silver": "gear_silver",
}


@dataclass
class Drawing:
    """A 32 x 32 grid of (role, shade, region) cells; None = transparent."""
    cells: list[list[tuple[str, int | None, str] | None]] = field(
        default_factory=lambda: [[None] * SIZE for _ in range(SIZE)])
    # roles shaded as metal: the top-left corner of a region gets shade 5
    shiny: set[str] = field(default_factory=lambda: {"m", "g", "v", "e"})
    # roles that get no outline of their own (a bow string, a thin glow)
    bare: set[str] = field(default_factory=lambda: {"s"})
    # rows from here down are a step darker (light from above)
    dim_y: int = 21

    def put(self, x: int, y: int, role: str, shade: int | None = None, region: str | None = None) -> None:
        if 0 <= x < SIZE and 0 <= y < SIZE:
            self.cells[y][x] = (role, shade, region or f"{role}{shade}")

    def clear(self, x: int, y: int) -> None:
        if 0 <= x < SIZE and 0 <= y < SIZE:
            self.cells[y][x] = None

    def grid(self, rows: list[str], legend: dict[str, tuple[str, int | None]], ox: int = 0, oy: int = 0) -> "Drawing":
        """Stamp a text grid. Characters missing from the legend are see-through
        ("." and " "); "_" erases what is below."""
        for dy, row in enumerate(rows):
            for dx, char in enumerate(row):
                if char == "_":
                    self.clear(ox + dx, oy + dy)
                elif char in legend:
                    role, shade = legend[char]
                    self.put(ox + dx, oy + dy, role, shade, char)
        return self

    def dim_below(self, y0: int) -> "Drawing":
        """Explicit pixels from row y0 down get a step darker (light from above)."""
        for y in range(y0, SIZE):
            for x in range(SIZE):
                cell = self.cells[y][x]
                if cell and isinstance(cell[1], int) and cell[1] > 1:
                    self.cells[y][x] = (cell[0], cell[1] - 1, cell[2])
        return self

    def mirror(self, rows: list[str]) -> list[str]:
        """Helper for symmetric pieces: each row is the left half, mirrored."""
        return [row + row[::-1] for row in rows]

    # ------------------------------------------------------------ shading

    def _region(self, x: int, y: int) -> str | None:
        if 0 <= x < SIZE and 0 <= y < SIZE and self.cells[y][x]:
            return self.cells[y][x][2]
        return None

    def resolve(self) -> list[list[tuple[str, int] | None]]:
        """Automatic shades plus the outline."""
        out: list[list[tuple[str, int] | None]] = [[None] * SIZE for _ in range(SIZE)]
        boxes: dict[str, list[int]] = {}
        for y in range(SIZE):
            for x in range(SIZE):
                cell = self.cells[y][x]
                if cell and not isinstance(cell[1], int):
                    b = boxes.setdefault(cell[2], [x, y, x, y])
                    b[0], b[1], b[2], b[3] = min(b[0], x), min(b[1], y), max(b[2], x), max(b[3], y)
        for y in range(SIZE):
            for x in range(SIZE):
                cell = self.cells[y][x]
                if not cell:
                    continue
                role, shade, region = cell
                if shade is None:
                    shade = self._auto_shade(x, y, role, region, boxes[region])
                elif shade == "mail":
                    shade = self._mail_shade(x, y, role, region, boxes[region])
                out[y][x] = (role, shade)
        # outline: transparent pixels touching the silhouette (4 neighbours)
        lined = [row[:] for row in out]
        for y in range(SIZE):
            for x in range(SIZE):
                if out[y][x]:
                    continue
                near = [out[ny][nx] for nx, ny in ((x, y - 1), (x - 1, y), (x + 1, y), (x, y + 1))
                        if 0 <= nx < SIZE and 0 <= ny < SIZE and out[ny][nx] and out[ny][nx][0] not in self.bare]
                if near:
                    roles = [r for r, _ in near]
                    lined[y][x] = (max(roles, key=roles.count), 0)
        return lined

    def _auto_shade(self, x: int, y: int, role: str, region: str, box: list[int]) -> int:
        shade = self._edge_shade(x, y, role, region, box)
        return shade - 1 if y >= self.dim_y else shade

    def _edge_shade(self, x: int, y: int, role: str, region: str, box: list[int]) -> int:
        """Lit rim on the top and left edges of the region, shadow on the bottom
        and right ones. Low in the icon everything is a step darker: the light
        comes from above."""
        up = self._region(x, y - 1) != region
        left = self._region(x - 1, y) != region
        down = self._region(x, y + 1) != region
        right = self._region(x + 1, y) != region
        if up and left:
            return 5 if role in self.shiny else 4
        if up or left:
            return 4
        if down or right:
            return 2
        x0, y0, x1, y1 = box
        w, h = x1 - x0 + 1, y1 - y0 + 1
        # big regions get a block of shadow on the side away from the light
        if w >= 7 and h >= 7 and (x - x0) / w + (y - y0) / h > 1.25:
            return 2
        return 3

    def _mail_shade(self, x: int, y: int, role: str, region: str, box: list[int]) -> int:
        """Riveted rings: rows of 2-pixel links over dark rows, offset every
        other row. The light is a broad gradient over the whole region (lit
        top-left, shadowed bottom-right), not a rim, so the rings stay whole."""
        x0, y0, x1, y1 = box
        p = (x - x0) / (x1 - x0 + 1) + (y - y0) / (y1 - y0 + 1)
        base = 4 if p < 0.7 else (3 if p < 1.35 else 2)
        if y >= self.dim_y:
            base = max(2, base - 1)
        row = y - y0
        if row % 2:
            return max(1, base - 2)
        link = (x + (row // 2) * 2) % 4 < 2
        return base if link else max(1, base - 1)


def render(drawing: Drawing, ramps: dict[str, str]) -> list[list[str]]:
    """Palette names for one variant: each role mapped to its ramp."""
    resolved = drawing.resolve()
    return [[f"{ramps[c[0]]}.{c[1]}" if c else "clear" for c in row] for row in resolved]


def save_icon(sprite_id: str, drawing: Drawing, ramps: dict[str, str]) -> None:
    family, _, variant = sprite_id.partition("@")
    sprite = from_pixels(sprite_id, "icon", [render(drawing, ramps)])
    folder = OUT / family.split(".", 1)[1]
    sprite.save(folder / f"{variant or 'base'}.sprite")


def main() -> None:
    import gen_icons_gear_armor
    import gen_icons_gear_weapons

    count = gen_icons_gear_weapons.write_all() + gen_icons_gear_armor.write_all()
    print(f"{count} gear icons written to {OUT.relative_to(REPO).as_posix()}")


if __name__ == "__main__":
    main()
