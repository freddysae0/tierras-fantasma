"""Runs every nature generator (catalog section 2: trees, plants, rocks, nodes).

    python tools/art/gen_nature.py
"""

import gen_nature_nodes
import gen_nature_plants
import gen_nature_rocks
import gen_nature_trees

if __name__ == "__main__":
    for module in (gen_nature_trees, gen_nature_plants, gen_nature_rocks, gen_nature_nodes):
        module.main()
