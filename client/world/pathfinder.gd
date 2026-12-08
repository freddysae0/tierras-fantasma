class_name Pathfinder
extends RefCounted
## Click-to-move routes (cliente.md, "Movimiento libre"): an A* search over the
## walkable tiles between the player and the clicked point, inside a box
## around both. The route is only a guide for the client's input: each step
## is still a normal movement input that the server validates.

## Tiles of margin around the start and the goal.
const MARGIN := 12
## Largest side of the search box, so a far click never stalls a frame.
const MAX_SIDE := 160


## Waypoints (tile centres, in tiles) from [param from] to [param to], without
## the start tile. Empty if there is no route inside the box.
## [param is_walkable]: func(tile_x: int, tile_y: int) -> bool.
static func find_path(from: Vector2, to: Vector2, is_walkable: Callable) -> Array[Vector2]:
	var start := Vector2i(floori(from.x), floori(from.y))
	var goal := Vector2i(floori(to.x), floori(to.y))
	var result: Array[Vector2] = []
	if start == goal:
		result.append(to)
		return result
	var region := Rect2i(start, Vector2i.ZERO).expand(goal).grow(MARGIN)
	region.size = region.size.min(Vector2i(MAX_SIDE, MAX_SIDE))
	if not region.has_point(goal) or not is_walkable.call(goal.x, goal.y):
		return result
	var grid := AStarGrid2D.new()
	grid.region = region
	grid.cell_size = Vector2.ONE
	grid.diagonal_mode = AStarGrid2D.DIAGONAL_MODE_ONLY_IF_NO_OBSTACLES
	grid.update()
	for y in range(region.position.y, region.end.y):
		for x in range(region.position.x, region.end.x):
			if not is_walkable.call(x, y):
				grid.set_point_solid(Vector2i(x, y))
	var cells := grid.get_id_path(start, goal)
	for i in range(1, cells.size()):
		result.append(Vector2(cells[i]) + Vector2(0.5, 0.5))
	if not result.is_empty():
		result[result.size() - 1] = to  # end exactly where the player clicked
	return result
