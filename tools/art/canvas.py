"""A tiny drawing surface for the generators: a grid of palette names.

Generators draw with palette names ("grass.3"), never with RGB, so every piece
stays inside the fixed palette. Coordinates wrap around when the canvas is
seamless, so whatever crosses one edge comes back on the other side and the
tile repeats without a visible seam.
"""

from __future__ import annotations

import random


class Canvas:
    def __init__(self, width: int, height: int, fill: str = "clear", wrap: bool = False):
        self.width, self.height, self.wrap = width, height, wrap
        self.cells = [[fill] * width for _ in range(height)]

    def get(self, x: int, y: int) -> str | None:
        if self.wrap:
            return self.cells[y % self.height][x % self.width]
        if 0 <= x < self.width and 0 <= y < self.height:
            return self.cells[y][x]
        return None

    def set(self, x: int, y: int, name: str) -> None:
        if self.wrap:
            self.cells[y % self.height][x % self.width] = name
        elif 0 <= x < self.width and 0 <= y < self.height:
            self.cells[y][x] = name

    def stamp(self, x: int, y: int, glyph: list[str], colors: dict[str, str]) -> None:
        """Draw a small text pattern; characters missing from `colors` are see-through."""
        for dy, row in enumerate(glyph):
            for dx, char in enumerate(row):
                if char in colors:
                    self.set(x + dx, y + dy, colors[char])

    def blob(self, cx: int, cy: int, rx: float, ry: float, name: str, rng: random.Random, rough: float = 0.25) -> None:
        """Filled rough ellipse, for patches of a lighter or darker shade."""
        for y in range(int(cy - ry - 1), int(cy + ry + 2)):
            for x in range(int(cx - rx - 1), int(cx + rx + 2)):
                d = ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2
                if d <= 1 - rng.uniform(0, rough):
                    self.set(x, y, name)

    def line(self, points: list[tuple[int, int]], name: str) -> None:
        for (x0, y0), (x1, y1) in zip(points, points[1:]):
            steps = max(abs(x1 - x0), abs(y1 - y0), 1)
            for i in range(steps + 1):
                self.set(round(x0 + (x1 - x0) * i / steps), round(y0 + (y1 - y0) * i / steps), name)

    def copy(self) -> "Canvas":
        other = Canvas(self.width, self.height, wrap=self.wrap)
        other.cells = [row[:] for row in self.cells]
        return other

    def rows(self) -> list[list[str]]:
        return [row[:] for row in self.cells]


def scatter(rng: random.Random, count: int, size: int, margin: int = 0, min_gap: int = 5,
            avoid_center: bool = False) -> list[tuple[int, int]]:
    """Random points spread out (no two closer than min_gap, measured with wrap)."""
    points: list[tuple[int, int]] = []
    tries = 0
    while len(points) < count and tries < count * 200:
        tries += 1
        x, y = rng.randrange(margin, size - margin), rng.randrange(margin, size - margin)
        if avoid_center and size * 0.25 <= x < size * 0.75 and size * 0.25 <= y < size * 0.75:
            continue
        if all(_wrap_dist(x, y, px, py, size) >= min_gap for px, py in points):
            points.append((x, y))
    return points


def _wrap_dist(x0, y0, x1, y1, size):
    dx = min(abs(x0 - x1), size - abs(x0 - x1))
    dy = min(abs(y0 - y1), size - abs(y0 - y1))
    return max(dx, dy)
