"""The undead bodies: the LPC zombie, in the skin tone of the undead head.

    py tools/art/gen_char_undead.py

The zombie of the LPC generator has two problems for us: it comes painted in
its own beige, which the client's skin swap does not know, and it has only a
male build, which shows around the female clothes. So:

  - the male body is the zombie with its colours rebased to the LPC light skin,
    the one that the client turns into the race tone (as lpc_import.py does
    with the orc, troll and goblin heads);
  - the female body is the LPC female body with the zombie's wounds, where the
    two bodies overlap, and its lights in half shade: the undead head is
    painted that way, and next to it the LPC lights look like another skin.

Wounds keep a dark red of their own, from the undead head's mouth. Rewrites the
two sheets in art/lpc/sheets/body_type/. Running it again changes nothing.
lpc_import.py runs this step too.
"""

from __future__ import annotations

import numpy as np
from PIL import Image

from sprite import REPO

BODIES = REPO / "art" / "lpc" / "sheets" / "body_type"
OUTLINE = (0x27, 0x19, 0x20)
DEEP_WOUND, WOUND = "#4e1e34", "#78304a"

ZOMBIE_TO_LIGHT = {
    "#281820": "#271920",
    "#5e3e33": "#99423c", "#6b5c40": "#99423c", "#7c4d3c": "#99423c",
    "#805f58": "#cc8665", "#928364": "#cc8665", "#a79778": "#cc8665", "#c5b595": "#cc8665",
    "#ac7676": "#cc8665", "#d0755d": "#cc8665",
    "#c5b38f": "#e4a47c", "#f78e73": "#e4a47c",
    "#dbcbab": "#f9d5ba", "#ead7ca": "#f9d5ba",
    "#9f2828": DEEP_WOUND, "#9d3f3f": WOUND,
}
# The lights of the LPC light skin, in half shade.
HALF_SHADE = {"#faece7": "#e4a47c", "#f9d5ba": "#e4a47c", "#e4a47c": "#cc8665"}


def rgb(colour: str) -> tuple[int, int, int]:
    return tuple(int(colour[i:i + 2], 16) for i in (1, 3, 5))


def is_colour(pixels: np.ndarray, colour: tuple[int, int, int]) -> np.ndarray:
    return (pixels[..., :3] == colour).all(axis=-1) & (pixels[..., 3] > 0)


def swap(pixels: np.ndarray, colours: dict[str, str]) -> np.ndarray:
    out = pixels.copy()
    for old, new in colours.items():
        out[is_colour(pixels, rgb(old)), :3] = rgb(new)
    return out


def wounded(body: np.ndarray, zombie: np.ndarray) -> np.ndarray:
    """`body` with the wounds of `zombie`, never on the outline or outside."""
    out = body.copy()
    skin = (body[..., 3] > 0) & ~is_colour(body, OUTLINE)
    for colour in (DEEP_WOUND, WOUND):
        out[skin & is_colour(zombie, rgb(colour)), :3] = rgb(colour)
    return out


def load(name: str) -> np.ndarray:
    with Image.open(BODIES / f"{name}.png") as image:
        return np.asarray(image.convert("RGBA")).copy()


def make_undead_bodies() -> None:
    male = swap(load("body_zombie_male"), ZOMBIE_TO_LIGHT)
    Image.fromarray(male).save(BODIES / "body_zombie_male.png")
    female = wounded(swap(load("body_female"), HALF_SHADE), male)
    Image.fromarray(female).save(BODIES / "body_zombie_female.png")


if __name__ == "__main__":
    make_undead_bodies()
    print("2 undead bodies")
