"""Generator of the whole interface (catalog section 6, ids ui.*).

    python tools/art/gen_ui.py        # rewrites art/sprites/ui/*.sprite and ui_slices.json
                                      # and the font (art/sprites/font/)

The pieces are drawn in three modules that share gen_ui_lib.py:
    gen_ui_frames.py   windows, parchment, tooltip, buttons, controls, bars
    gen_ui_hud.py      portraits, unit frames, action bar, slots, minimap, menu, markers
    gen_ui_screens.py  cursors, login, character select, logo, map, chronicle, guild shields
The font has its own generator (gen_ui_font.py) and exporter (export_font.py).
"""

from __future__ import annotations

import gen_ui_font
import gen_ui_frames
import gen_ui_hud
import gen_ui_screens
from gen_ui_lib import OUT, SLICES, write_slices
from sprite import REPO


def main() -> None:
    for old in OUT.glob("*.sprite"):
        old.unlink()  # a renamed piece must not leave its old file behind
    gen_ui_frames.generate()
    gen_ui_hud.generate()
    gen_ui_screens.generate()
    write_slices()
    gen_ui_font.main()
    print(f"{len(SLICES)} interface outputs -> {OUT.relative_to(REPO).as_posix()}")


if __name__ == "__main__":
    main()
