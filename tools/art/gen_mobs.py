"""Generator of the creatures, mounts and pets (catalog section 4).

    python tools/art/gen_mobs.py            # every sheet
    python tools/art/gen_mobs.py mob.wolf   # only ids that start with this

Each creature (and each palette variant) is ONE sprite: the whole sheet as a
single image, kind "character" (near-black outlines allowed, like LPC).

Sheet layout (the same for every creature, like the LPC character sheets):

    cell size   the "Celda" column of the catalog (32, 64, 96, 128 or 160 px)
    columns     4 = the frames of an animation, left to right
    rows        16 = 4 animations x 4 directions, top to bottom:
                 0- 3  walk    (4 frames)   back, left, front, right
                 4- 7  attack  (4 frames)   back, left, front, right
                 8-11  hurt    (2 frames; columns 2-3 are empty)
                12-15  death   (4 frames; the last one is the body at rest)
    anchor      the creature stands on the cell's horizontal centre (it slides
                sideways only when a pose would leave the cell, e.g. a body
                lying on the ground), on a ground line 1/8 of the cell above
                the bottom edge (a few creatures that rear up high use a lower
                line: see `ground` in their Mob); its cast shadow is drawn
                there in the shadow color

Flying creatures (crow, bat, wyvern) hover above their shadow; their "death"
is the fall to the ground. Ghosts and lights have no legs: they float.
Dying, a ghost drops to the ground as an empty shroud and a light goes out and
leaves an ember. The sea monster rises from the water: there is
no ground, a foam line marks where the body breaks the surface.

Creatures are puppets (gen_mobs_rigs.py) drawn by a small renderer
(gen_mobs_render.py); the files gen_mobs_*.py describe each one. The views of
the smallest ones that a puppet cannot make readable are drawn by hand in
gen_mobs_drawn.py.
"""

from __future__ import annotations

import sys
from dataclasses import dataclass, field

from gen_mobs_render import Material, render_sheet
from sprite import REPO, from_pixels

OUT = REPO / "art" / "sprites" / "mobs"


@dataclass
class Mob:
    id: str
    size: int
    materials: dict[str, Material]
    pose: object                      # pose(anim, frame, facing) -> Puppet
    variants: dict[str, dict[str, str]] = field(default_factory=dict)
    ground: float | None = None       # ground line (y in the cell); default 7/8 of the cell
    scale: float = 1.0                # grow the puppet (measures are written for ~64 px cells)
    drawn: object = None              # views drawn by hand (gen_mobs_drawn.py), for the smallest ones

    def build(self):
        ground = self.ground if self.ground is not None else self.size * 7 / 8

        def pose(anim, frame, facing):
            puppet = self.pose(anim, frame, facing)
            puppet.scale(self.scale)
            return puppet
        sheet = render_sheet(pose, self.size, self.materials, ground, self.drawn)
        return from_pixels(self.id, "character", [sheet], variants=self.variants)


def all_mobs() -> list[Mob]:
    from gen_mobs_beasts import beasts
    from gen_mobs_folk import folk
    from gen_mobs_otherworld import otherworld
    from gen_mobs_wild import wild
    return beasts() + folk() + wild() + otherworld()


def main() -> int:
    prefix = sys.argv[1] if len(sys.argv) > 1 else ""
    for mob in all_mobs():
        if not mob.id.startswith(prefix):
            continue
        sprite = mob.build()
        sprite.save(OUT / f"{mob.id}.sprite")
        print(f"{mob.id}: {sprite.width}x{sprite.height}, {len(sprite.legend)} colors")
    return 0


if __name__ == "__main__":
    sys.exit(main())
