"""Sprites as text: parse, write and render the .sprite files in art/sprites/.

A .sprite file is a small header followed by the pixel grid:

    id: nature.oak
    size: 96x128
    kind: object            # tile | object | icon | ui | fx | character
    tags: seamless, base    # optional flags read by the quality checks
    collision: circle 48,118,10   # blocking objects: shape at the base, in pixels
    legend:
      . = clear
      o = wood.0
      L = leaf.3
    variants:
      autumn = leaf>leaf_autumn
      snow = leaf>leaf_snow
    ---
    ....oooo....
    ...oLLLLo...

Each grid character is looked up in the legend, and each legend name in the
palette (art/palettes/lpc.json): "ramp.index", "clear" or "shadow".
Animations put several frames one after another, separated by a line "~~~".
A variant swaps whole ramps (leaf -> leaf_autumn) and renders another PNG.

Movement in the game is free (not tile by tile) and the server computes the
collisions, so every object that blocks the way (tag "blocks") declares its
shape: "rect x,y,w,h" or "circle cx,cy,r", in pixels from the top-left corner
of the sprite (several shapes separated by ";"). Usually it covers only the
base (the trunk, not the crown).
"""

from __future__ import annotations

import json
import time
from dataclasses import dataclass, field
from pathlib import Path

from PIL import Image

REPO = Path(__file__).resolve().parents[2]
PALETTE_DIR = REPO / "art" / "palettes"
FRAME_SEPARATOR = "~~~"

RGBA = tuple[int, int, int, int]


@dataclass
class Palette:
    ramps: dict[str, list[str]]
    shadow: str
    shadow_alpha: int
    alphas: dict[str, list[int]] = field(default_factory=dict)   # translucent ramps: the opacity of each tone

    @classmethod
    def load(cls, name: str = "lpc") -> "Palette":
        """The base palette plus the ramps of every other file in art/palettes/
        (each group of assets can add its own ramps in its own file; a ramp
        name may only be defined once)."""
        data = json.loads((PALETTE_DIR / f"{name}.json").read_text(encoding="utf-8"))
        ramps = dict(data["ramps"])
        alphas: dict[str, list[int]] = {}
        for extra in sorted(PALETTE_DIR.glob("*.json")):
            if extra.stem == name:
                continue
            more = json.loads(extra.read_text(encoding="utf-8"))
            alphas.update(more.get("alphas", {}))
            for ramp, colors in more.get("ramps", {}).items():
                if ramp in ramps:
                    raise ValueError(f"ramp '{ramp}' defined twice (again in {extra.name})")
                ramps[ramp] = colors
        return cls(ramps, data["shadow"], data["shadow_alpha"], alphas)

    def color(self, name: str, swaps: dict[str, str] | None = None) -> RGBA:
        """Resolve a legend name ("grass.2", "clear", "shadow") to RGBA."""
        if name == "clear":
            return (0, 0, 0, 0)
        if name == "shadow":
            return (*hex_to_rgb(self.shadow), self.shadow_alpha)
        ramp, _, index = name.partition(".")
        if swaps and ramp in swaps:
            ramp = swaps[ramp]
        if ramp not in self.ramps:
            raise KeyError(f"unknown ramp '{ramp}'")
        colors = self.ramps[ramp]
        i = int(index)
        if not 0 <= i < len(colors):
            raise KeyError(f"ramp '{ramp}' has no index {i}")
        return (*hex_to_rgb(colors[i]), self.alphas[ramp][i] if ramp in self.alphas else 255)


def hex_to_rgb(value: str) -> tuple[int, int, int]:
    value = value.lstrip("#")
    return int(value[0:2], 16), int(value[2:4], 16), int(value[4:6], 16)


@dataclass
class Sprite:
    id: str
    width: int
    height: int
    kind: str
    legend: dict[str, str]
    frames: list[list[str]]
    tags: set[str] = field(default_factory=set)
    variants: dict[str, dict[str, str]] = field(default_factory=dict)
    path: Path | None = None
    collision: str = ""

    # ---------- text format ----------

    @classmethod
    def parse(cls, text: str, path: Path | None = None) -> "Sprite":
        header, sep, body = text.partition("\n---\n")
        if not sep:
            raise ValueError("missing '---' line between header and grid")
        fields: dict[str, str] = {}
        legend: dict[str, str] = {}
        variants: dict[str, dict[str, str]] = {}
        section = None
        for raw in header.splitlines():
            line = raw.split("#", 1)[0].rstrip() if not raw.lstrip().startswith("#") else ""
            if not line.strip():
                continue
            if raw.startswith((" ", "\t")) and section:
                key, _, value = line.strip().partition("=")
                key, value = key.strip(), value.strip()
                if section == "legend":
                    legend[key if key else " "] = value
                else:
                    variants[key] = dict(
                        pair.strip().split(">") for pair in value.split(",") if pair.strip()
                    )
                continue
            key, _, value = line.partition(":")
            key, value = key.strip(), value.strip()
            if key in ("legend", "variants") and not value:
                section = key
            else:
                section = None
                fields[key] = value
        for required in ("id", "size", "kind"):
            if required not in fields:
                raise ValueError(f"missing header field '{required}'")
        width, height = (int(n) for n in fields["size"].lower().split("x"))
        frames = [
            [row for row in chunk.strip("\n").splitlines()]
            for chunk in body.rstrip("\n").split(f"\n{FRAME_SEPARATOR}\n")
        ]
        tags = {t.strip() for t in fields.get("tags", "").split(",") if t.strip()}
        return cls(fields["id"], width, height, fields["kind"], legend, frames, tags, variants, path,
                   fields.get("collision", ""))

    @classmethod
    def load(cls, path: Path) -> "Sprite":
        return cls.parse(path.read_text(encoding="utf-8"), path)

    def dump(self) -> str:
        lines = [f"id: {self.id}", f"size: {self.width}x{self.height}", f"kind: {self.kind}"]
        if self.tags:
            lines.append("tags: " + ", ".join(sorted(self.tags)))
        if self.collision:
            lines.append(f"collision: {self.collision}")
        lines.append("legend:")
        lines += [f"  {char} = {name}" for char, name in self.legend.items()]
        if self.variants:
            lines.append("variants:")
            for name, swaps in self.variants.items():
                lines.append(f"  {name} = " + ", ".join(f"{a}>{b}" for a, b in swaps.items()))
        lines.append("---")
        body = f"\n{FRAME_SEPARATOR}\n".join("\n".join(rows) for rows in self.frames)
        return "\n".join(lines) + "\n" + body + "\n"

    def save(self, path: Path) -> None:
        """Write the file only if it changed. On Windows the antivirus or the
        search indexer can hold a file for a moment, so a failed write is retried."""
        text = self.dump()
        path.parent.mkdir(parents=True, exist_ok=True)
        if path.exists() and path.read_text(encoding="utf-8") == text:
            return
        for attempt in range(5):
            try:
                path.write_text(text, encoding="utf-8", newline="\n")
                return
            except OSError:
                if attempt == 4:
                    raise
                time.sleep(0.2 * (attempt + 1))

    # ---------- rendering ----------

    def outputs(self) -> list[tuple[str, dict[str, str] | None]]:
        """Every PNG this sprite produces: the base one and one per variant."""
        return [(self.id, None)] + [(f"{self.id}@{name}", swaps) for name, swaps in self.variants.items()]

    def render(self, palette: Palette, swaps: dict[str, str] | None = None) -> list[Image.Image]:
        """One RGBA image per frame."""
        images = []
        cache: dict[str, RGBA] = {}
        for rows in self.frames:
            image = Image.new("RGBA", (self.width, self.height))
            pixels = image.load()
            for y, row in enumerate(rows):
                for x, char in enumerate(row):
                    if char not in cache:
                        cache[char] = palette.color(self.legend[char], swaps)
                    pixels[x, y] = cache[char]
            images.append(image)
        return images


def frame_names(output_id: str, frame_count: int) -> list[str]:
    """terrain.water_deep -> terrain.water_deep#0 ... #3 when animated."""
    if frame_count == 1:
        return [output_id]
    return [f"{output_id}#{i}" for i in range(frame_count)]


def from_pixels(sprite_id: str, kind: str, frames: list[list[list[str]]], tags=(), variants=None,
                collision: str = "") -> Sprite:
    """Build a Sprite from frames of palette names (used by the generators).

    The legend is assigned automatically: one character per distinct name.
    """
    alphabet = ".abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789+*=%&@$!?<>/^~"
    legend: dict[str, str] = {}
    by_name: dict[str, str] = {}
    names = sorted({name for frame in frames for row in frame for name in row}, key=_legend_order)
    for name in names:
        char = "." if name == "clear" else alphabet[len([c for c in legend if c != "."]) + 1]
        legend[char] = name
        by_name[name] = char
    text_frames = [["".join(by_name[name] for name in row) for row in frame] for frame in frames]
    height = len(frames[0])
    width = len(frames[0][0])
    return Sprite(sprite_id, width, height, kind, legend, text_frames, set(tags), variants or {}, None, collision)


def _legend_order(name: str) -> tuple:
    if name == "clear":
        return (0, "", 0)
    if name == "shadow":
        return (1, "", 0)
    ramp, _, index = name.partition(".")
    return (2, ramp, int(index))
