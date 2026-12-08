"""Where the LPC body is in every frame of the universal sheet.

The character pieces are drawn once per direction, at the head position of
the first walk frame (see gen_char_lib.py). To place them in every frame of
every animation, this module MEASURES the LPC templates in art/lpc/sheets/
(it never copies their pixels into our art):

  - the head pose of each cell: which direction the head is seen from, whether
    it is upside down (the last frame of "hurt", lying on the back) and how far
    it moved from the first walk frame. The head layer is the same drawing
    moved around, so we find it by matching the cell against the four
    reference heads;
  - the hand of each cell: the far end of the arm that holds a weapon.

Universal LPC layout (832 x 1344, 64 px cells): rows 0-3 spellcast (7 frames),
4-7 thrust (8), 8-11 walk (9), 12-15 slash (6), 16-19 shoot (13), 20 hurt (6,
front only). Rows go back, left, front, right inside each animation.
"""

from __future__ import annotations

from dataclasses import dataclass
from functools import lru_cache

import numpy as np
from PIL import Image

from sprite import REPO

SHEETS = REPO / "art" / "lpc" / "sheets"
CELL = 64
WIDTH, HEIGHT = 832, 1344
ANIMATIONS = (  # name, first row, frames
    ("spellcast", 0, 7),
    ("thrust", 4, 8),
    ("walk", 8, 9),
    ("slash", 12, 6),
    ("shoot", 16, 13),
    ("hurt", 20, 6),
)
WALK_ROW = 8

TEMPLATES = {
    "male": ("body_type/body_male.png", "head/heads_human_male_male.png"),
    "female": ("body_type/body_female.png", "head/heads_human_female_female.png"),
    "orc": ("body_type/body_male.png", "head/heads_orc_male_male.png"),
    "troll": ("body_type/body_male.png", "head/heads_troll_male.png"),
    "goblin": ("body_type/body_male.png", "head/heads_goblin_male.png"),
}


def cells():
    """Every (row, frame, animation, direction) of the universal sheet."""
    for name, first, frames in ANIMATIONS:
        rows = 1 if name == "hurt" else 4
        for d in range(rows):
            for f in range(frames):
                yield first + d, f, name, (2 if name == "hurt" else d)


# In "hurt" the character falls: the face is seen until it bows its head
# (frames 0-3), then the top of the head (4) and, lying, the head upside down (5).
HURT_DIRECTION = (2, 2, 2, 2, 0, 0)


@dataclass(frozen=True)
class Pose:
    direction: int   # 0 back, 1 left, 2 front, 3 right: which glyph to draw
    flipped: bool    # upside down (lying on the back)
    dx: int          # move from the first walk frame of that direction
    dy: int
    hand: tuple[int, int] | None  # the weapon hand, in cell coordinates
    head_box: tuple[int, int, int, int]  # where the head is drawn in this cell (x0, y0, x1, y1)
    arms: frozenset = frozenset()  # front views: arm pixels crossing the chest
    lying: tuple[int, int, int, int] | None = None  # last "hurt" frame: the head's box, pieces stay inside it


def _load(path: str) -> np.ndarray:
    return np.asarray(Image.open(SHEETS / path).convert("RGBA"), dtype=np.int16)


def _cell(sheet: np.ndarray, row: int, frame: int) -> np.ndarray:
    return sheet[row * CELL:(row + 1) * CELL, frame * CELL:(frame + 1) * CELL]


def _bbox(alpha: np.ndarray):
    ys, xs = np.nonzero(alpha)
    if len(xs) == 0:
        return None
    return xs.min(), ys.min(), xs.max(), ys.max()


@lru_cache(maxsize=None)
def poses(template: str = "male") -> dict[tuple[int, int], Pose]:
    """The pose of every non-empty cell, measured on the template's head."""
    body_path, head_path = TEMPLATES[template]
    body, head = _load(body_path), _load(head_path)
    refs = {}
    for d in range(4):
        ref = _cell(head, WALK_ROW + d, 0)
        refs[d] = (ref, _bbox(ref[:, :, 3]))
    cores = {d: _core(body, d) for d in range(4)}
    out = {}
    for row, frame, anim, expected in cells():
        cell = _cell(head, row, frame)
        box = _bbox(cell[:, :, 3])
        if box is None:
            continue
        best = None
        for d, (ref, rbox) in refs.items():
            if anim == "hurt" and d != HURT_DIRECTION[frame]:
                continue
            for flipped in (False, True):
                if flipped and not (anim == "hurt" and frame == 5):
                    continue
                r = ref[::-1] if flipped else ref
                rb = _bbox(r[:, :, 3])
                # align the boxes' centres, then try a few pixels around
                cx = round((box[0] + box[2] - rb[0] - rb[2]) / 2)
                cy = round((box[1] + box[3] - rb[1] - rb[3]) / 2)
                for dy in range(cy - 2, cy + 3):
                    for dx in range(cx - 2, cx + 3):
                        score = _match(cell, r, dx, dy)
                        if d == expected and not flipped:
                            score += 4  # prefer the row's own direction on a tie
                        if best is None or score > best[0]:
                            best = (score, d, flipped, dx, dy)
        _, d, flipped, dx, dy = best
        hand = _hand(body, head, row, frame, expected, anim, cores[expected])
        arms = _arms_on_chest(body, row, frame, expected, dx, dy) if expected == 2 else frozenset()
        box = tuple(int(v) for v in box)
        lying = (box[0] - 2, box[1] - 2, box[2] + 2, box[3] + 2) if anim == "hurt" and frame == 5 else None
        out[(row, frame)] = Pose(d, flipped, dx, dy, hand, box, arms, lying)
    return out


# The chest in the first front walk frame: where an arm can cross in front of
# the torso (and where our pieces sit).
CHEST = (23, 34, 40, 52)


OUTLINE = (39, 25, 32)  # the LPC body outline color


def _arms_on_chest(body: np.ndarray, row: int, frame: int, direction: int, dx: int, dy: int) -> frozenset:
    """Front views: an arm that crosses in front of the chest is a band of
    skin drawn between two dark outline lines INSIDE the body (the torso only
    has its outline around the silhouette). A skin pixel of the chest with an
    inner outline pixel a few px above it and another a few px below it is on
    such a band. Only the mask is kept: our pieces leave it uncovered."""
    if row == WALK_ROW + 2:
        return frozenset()  # in the walk the arms hang at the sides
    cell = _cell(body, row, frame)
    opaque = cell[:, :, 3] > 0
    line = opaque & np.all(cell[:, :, :3] == OUTLINE, axis=2)
    padded = np.pad(opaque, 1)
    inside = padded[:-2, 1:-1] & padded[2:, 1:-1] & padded[1:-1, :-2] & padded[1:-1, 2:]
    inner_line = line & inside  # outline pixels with body all around: drawn over the body
    skin = opaque & ~line
    x0, y0, x1, y1 = CHEST
    out = set()
    reach = 6
    for y in range(max(0, y0 + dy), min(CELL, y1 + dy + 1)):
        for x in range(max(0, x0 + dx), min(CELL, x1 + dx + 1)):
            if not skin[y, x]:
                continue
            above = inner_line[max(0, y - reach):y, x].any()
            below = inner_line[y + 1:y + 1 + reach, x].any()
            if above and below:
                out.add((x, y))
    # the band's own outline goes with it, and a lone pixel is not an arm
    band = {p for p in out if sum((p[0] + a, p[1] + b) in out for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1))) >= 2}
    edges = set()
    for x, y in band:
        for nx in (x - 1, x, x + 1):
            for ny in (y - 1, y, y + 1):
                if 0 <= nx < CELL and 0 <= ny < CELL and inner_line[ny, nx]:
                    edges.add((nx, ny))
    return frozenset(band | edges)


def _match(cell: np.ndarray, ref: np.ndarray, dx: int, dy: int) -> int:
    """How many opaque pixels of ref land on exactly the same color in cell."""
    h, w = ref.shape[:2]
    shifted = np.zeros_like(ref)
    ys = slice(max(0, dy), min(h, h + dy))
    xs = slice(max(0, dx), min(w, w + dx))
    ys_src = slice(max(0, -dy), min(h, h - dy))
    xs_src = slice(max(0, -dx), min(w, w - dx))
    shifted[ys, xs] = ref[ys_src, xs_src]
    opaque = shifted[:, :, 3] > 0
    same = np.all(shifted == cell, axis=2) & opaque
    differ = opaque & ~same
    return int(same.sum()) - int(differ.sum())


# Where the weapon arm starts, per direction, for a body whose shoulders are
# at y 32: the far end of the arm from this point is the hand.
SHOULDER = {0: (40, 37), 1: (34, 37), 2: (40, 37), 3: (29, 37)}

# The hand in the walk (measured by hand on the walk sheet, see gen_char_lib):
# the walk keeps the arms close to the body, where the arm can't be told
# apart from the torso.
HAND_WALK = {
    0: [(43, 47)] * 9,
    1: [(40, 47), (36, 48), (37, 48), (43, 48), (42, 48), (44, 48), (43, 48), (40, 47), (38, 47)],
    2: [(43, 47)] * 9,
}
HAND_WALK[3] = [(63 - x, y) for x, y in HAND_WALK[1]]


def _core(body: np.ndarray, direction: int) -> np.ndarray:
    """The part of the body that never moves in the walk: torso and hips.
    What sticks out of it in another animation is an arm."""
    row = WALK_ROW + direction
    core = None
    for f in range(9):
        alpha = _cell(body, row, f)[:, :, 3] > 0
        top = _bbox(alpha)[1]
        alpha = np.roll(alpha, 32 - top, axis=0)  # undo the bob
        core = alpha if core is None else core & alpha
    return core


def _hand(body: np.ndarray, head: np.ndarray, row: int, frame: int, direction: int, anim: str, core: np.ndarray):
    """The far end of the weapon arm: a body pixel outside the walk's core
    (and not head, not legs), the farthest from the shoulder."""
    cell = _cell(body, row, frame)
    box = _bbox(cell[:, :, 3])
    if box is None or anim == "hurt" and frame >= 4:
        return None  # lying on the ground: the weapon is dropped
    top = box[1]  # the top of the shoulders (y 32 when standing)
    sx, sy = SHOULDER[direction]
    sy += top - 32
    if anim in ("walk", "hurt"):
        x, y = HAND_WALK[direction][frame if anim == "walk" else 0]
        return x, int(y + top - 32)
    alpha = (cell[:, :, 3] > 0) & ~(_cell(head, row, frame)[:, :, 3] > 0)
    alpha &= ~np.roll(core, top - 32, axis=0)
    ys, xs = np.nonzero(alpha)
    keep = ys <= top + 17  # above the hips: legs are not arms
    if direction in (0, 2):
        keep &= xs >= 30  # the weapon arm is on the viewer's right, as in the LPC slash
    ys, xs = ys[keep], xs[keep]
    if len(xs) < 4:
        x, y = HAND_WALK[direction][0]
        return x, int(y + top - 32)
    d = (xs - sx) ** 2 + (ys - sy) ** 2
    i = int(np.argmax(d))
    hx, hy = int(xs[i]), int(ys[i])
    # step back toward the shoulder: the centre of the fist, not its edge
    vx, vy = sx - hx, sy - hy
    n = max(1.0, (vx * vx + vy * vy) ** 0.5)
    return round(hx + vx / n * 1.5), round(hy + vy / n * 1.5)
