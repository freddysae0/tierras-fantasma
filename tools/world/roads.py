"""The roads of a continent: which places they join and where they go
(server/data/s22_worldgen/roads.json). places.py calls it; the generator paints
them, with a bridge over every river.

Two places have a road between them when no other place is in the circle that
joins them (a Gabriel graph): every place is reached and nobody goes round.
"""
import heapq
import json
import math

CELL = 8                      # tiles of a step
RIVER, PLACE, OLD = 9.0, 60.0, .35  # what a step costs: a bridge, the plan of a place, a road already there
KINDS = ("start_location", "capital", "town", "hamlet", "camp", "port", "dungeon")
SPURS = ("landmark",)         # they only get a path to the closest place


def joined(spots):
    """Pairs of places that share a road."""
    main = [k for k, s in spots.items() if s["kind"] in KINDS]
    at = {k: (s["x"], s["y"]) for k, s in spots.items()}
    out = []
    for i, a in enumerate(main):
        for b in main[i + 1:]:
            middle = ((at[a][0] + at[b][0]) / 2, (at[a][1] + at[b][1]) / 2)
            half = math.dist(at[a], at[b]) / 2
            if all(math.dist(at[c], middle) >= half for c in main if c not in (a, b)):
                out.append((a, b))
    for k, s in spots.items():
        if s["kind"] in SPURS:
            out.append((k, min(main, key=lambda m: math.dist(at[m], at[k]))))
    return sorted(out, key=lambda pair: math.dist(at[pair[0]], at[pair[1]]))


def gate(place, plan, towards):
    """Where the road leaves a place: its gate closest to where it goes."""
    x0, y0 = place["x"] - plan.origin[0], place["y"] - plan.origin[1]
    gates = [(x0 + x, y0 + y) for name, (x, y) in plan.marks.items() if name.startswith("gate_")]
    return min(gates or [(place["x"] + .5, place["y"] + .5)], key=lambda g: math.dist(g, (towards["x"], towards["y"])))


def build(number, land, places, everything):
    import numpy as np

    rows, cols = land.main.shape[0] // CELL, land.main.shape[1] // CELL
    blocks = lambda table: table[:rows * CELL, :cols * CELL].reshape(rows, CELL, cols, CELL)
    closed = blocks(land.deep).any((1, 3))
    # The middle of a step must be ground: the line goes through it.
    cost = 1 + RIVER * blocks(land.water).mean((1, 3)) + np.random.default_rng(number).random((rows, cols)) * .6
    spots = {p["key"]: p for p in places if 0 <= p["x"] - land.x0 < cols * CELL and 0 <= p["y"] - land.y0 < rows * CELL
             and int(land.region_of[p["y"] - land.y0, p["x"] - land.x0]) in land.regions
             or p.get("region") in land.regions}
    for p in spots.values():
        plan = everything[p["plan"]][0]
        x, y = p["x"] - plan.origin[0] - land.x0, p["y"] - plan.origin[1] - land.y0
        box = slice(y // CELL, (y + plan.height) // CELL + 1), slice(x // CELL, (x + plan.width) // CELL + 1)
        cost[box] = PLACE
        closed[box] = False
    lines = []
    for a, b in joined(spots):
        start, end = gate(spots[a], everything[spots[a]["plan"]][0], spots[b]), gate(spots[b], everything[spots[b]["plan"]][0], spots[a])
        cell = lambda p: (int(p[1] - land.y0) // CELL, int(p[0] - land.x0) // CELL)
        path = shortest(cost, closed, cell(start), cell(end))
        if path is None:
            print("sin camino por tierra:", a, b)
            continue
        for c in path[2:-2]:
            cost[c] = min(cost[c], OLD)
        middle = [(land.x0 + c * CELL + CELL / 2, land.y0 + r * CELL + CELL / 2) for r, c in path[1:-1]]
        lines.append((a, b, smooth([start, *middle, end])))
    return lines


def shortest(cost, closed, start, end):
    best, back, queue = {start: 0.0}, {}, [(0.0, start)]
    rows, cols = cost.shape
    while queue:
        _, here = heapq.heappop(queue)
        if here == end:
            path = [end]
            while path[-1] != start:
                path.append(back[path[-1]])
            return path[::-1]
        r, c = here
        for dr, dc in ((0, 1), (1, 0), (0, -1), (-1, 0), (1, 1), (1, -1), (-1, 1), (-1, -1)):
            n = (r + dr, c + dc)
            if not (0 <= n[0] < rows and 0 <= n[1] < cols) or closed[n]:
                continue
            total = best[here] + float(cost[n]) * (1.414 if dr and dc else 1)
            if total < best.get(n, math.inf):
                best[n], back[n] = total, here
                heapq.heappush(queue, (total + OLD * math.dist(n, end), n))
    return None


def smooth(points):
    """Fewer corners, and rounder: the average of three, then only the points that bend."""
    for _ in range(3):
        points = [points[0]] + [((a[0] + 2 * b[0] + c[0]) / 4, (a[1] + 2 * b[1] + c[1]) / 4)
                                for a, b, c in zip(points, points[1:], points[2:])] + [points[-1]]

    def keep(first, last):
        (ax, ay), (bx, by) = points[first], points[last]
        length = math.hypot(bx - ax, by - ay) or 1e-6
        far = [(abs((bx - ax) * (ay - y) - (ax - x) * (by - ay)) / length, i) for i, (x, y) in enumerate(points[first + 1:last], first + 1)]
        if not far or max(far)[0] < .6:
            return [last]
        middle = max(far)[1]
        return keep(first, middle) + keep(middle, last)

    return [points[0]] + [points[i] for i in keep(0, len(points) - 1)]


def to_json(lines):
    notes = "Caminos entre los lugares: puntos x, y en casillas. Generado por tools/world/places.py: no lo edites a mano."
    row = lambda a, b, points: json.dumps({"from": a, "to": b, "points": [round(v, 1) for p in points for v in p]}, ensure_ascii=False)
    return "{\n" + f'  "notes": {json.dumps(notes, ensure_ascii=False)},\n  "roads": [\n' + ",\n".join("    " + row(*line) for line in lines) + "\n  ]\n}\n"
