class_name TerrainWalls
extends RefCounted
## Walls and buildings over the ground. Terrain lives on the corners of the
## tiles, and three kinds of it are not ground but what stands on it:
## - foundation: what the server puts under a building so nobody walks there.
##   It is drawn like the ground next to it: no border around a house;
## - wall_*: drawn over the ground of its sides, with its top and its front
##   (terrain.w.<code>@<mask>, tools/art/gen_terrain_places.py);
## - void: the tiles of a wall that touch it have nothing under the wall, and
##   those of its other side, the floor of the room.
## The real corners still decide where you can walk.
## tools/art/paint_blueprint.py does the same in Python: change both.

const FOUNDATION := "foundation"
const VOID := "void"
const WALL_PREFIX := "wall_"

static var _walls := {}  # ids of the wall_* terrains
static var _covers := {}  # those and foundation
static var _void := -1


## Reads which terrains are walls (from the main thread, before the workers).
static func prepare() -> void:
	if not _covers.is_empty():
		return
	for id in TerrainData.ids():
		var code := TerrainData.code(id)
		if code.begins_with(WALL_PREFIX):
			_walls[id] = true
		if code == VOID:
			_void = id
	var covers := _walls.duplicate()
	for id in TerrainData.ids():
		if TerrainData.code(id) == FOUNDATION:
			covers[id] = true
	_covers = covers


static func is_wall(id: int) -> bool:
	prepare()
	return _walls.has(id)


## The corners of a chunk with the ground that there is under its walls and
## buildings: the nearest one (the void, only if there is no other). The same
## array if there are none, which is nearly always.
static func ground_of(corners: PackedByteArray) -> PackedByteArray:
	prepare()
	var covered := PackedInt32Array()
	for id in _covers:
		var at := corners.find(id)
		while at != -1:
			covered.append(at)
			at = corners.find(id, at + 1)
	if covered.is_empty():
		return corners
	var size := TerrainData.CORNERS
	var ground := corners.duplicate()
	var pending := {}
	for i in covered:
		pending[i] = true
	# Spreads the ground from its edge.
	var queue := PackedInt32Array()
	var from_void := PackedInt32Array()
	for i in pending:
		for n in _neighbours(i, size):
			if not pending.has(n):
				(from_void if ground[n] == _void else queue).append(n)
	var next := 0
	while next < queue.size() or not from_void.is_empty():
		if next == queue.size():
			queue.append_array(from_void)
			from_void.clear()
		var i := queue[next]
		next += 1
		for n in _neighbours(i, size):
			if pending.has(n):
				pending.erase(n)
				ground[n] = ground[i]
				queue.append(n)
	return ground


static func _neighbours(i: int, size: int) -> PackedInt32Array:
	var found := PackedInt32Array()
	if i + size < size * size:
		found.append(i + size)
	if i % size > 0:
		found.append(i - 1)
	if i % size < size - 1:
		found.append(i + 1)
	if i >= size:
		found.append(i - size)
	return found


## What to draw in a tile: TerrainData.resolve() of its ground, and over it
## {"wall": id, "mask": TL + 2·TR + 4·BL + 8·BR, "ground": that}.
static func resolve(ground: Array, corners: Array) -> Dictionary:
	var wall := 0
	var mask := 0
	for c in 4:
		if _walls.has(corners[c]):
			mask |= 1 << c
			wall = corners[c] if wall == 0 else wall
	if mask == 15:
		return {"terrain": wall}
	if mask != 0 and corners.has(_void):
		ground = ground.duplicate()
		for c in 4:
			if mask >> c & 1:
				ground[c] = _void
	var under := TerrainData.resolve(ground[0], ground[1], ground[2], ground[3])
	return under if mask == 0 else {"wall": wall, "mask": mask, "ground": under}
