class_name TerrainData
extends RefCounted
## Terrain types shared with the server (shared/data/terrain.json, copied to
## client/data/). The terrain lives on the corners of the tiles: four of them
## decide what is drawn in a tile (cartoon/ground.gdshader) and whether it can
## be walked on.

const PATH := "res://data/terrain.json"
const CHUNK_SIZE := 64
const CORNERS := CHUNK_SIZE + 1
const TILE_PIXELS := 32

static var _data := {}
static var _by_id := {}


static func data() -> Dictionary:
	if _data.is_empty():
		_data = JSON.parse_string(FileAccess.get_file_as_string(PATH))
		for t in _data["terrains"]:
			_by_id[int(t["id"])] = t
	return _data


static func terrain(id: int) -> Dictionary:
	data()
	return _by_id.get(id, {})


static func code(id: int) -> String:
	return terrain(id).get("code", "")


static func is_walkable(id: int) -> bool:
	return bool(terrain(id).get("walkable", false))


## Water you swim in (water_shallow, water_swamp…): "swim" in terrain.json,
## or by code until the shared file has it.
static func is_swim(id: int) -> bool:
	var t := terrain(id)
	if t.has("swim"):
		return bool(t["swim"])
	return String(t.get("code", "")).begins_with("water")


static func color(id: int) -> Color:
	return Color(terrain(id).get("color", "ff00ff"))


static func ids() -> Array:
	data()
	return _by_id.keys()


## Terrain id of corner (x, y) of a chunk's corner grid (65 × 65 bytes, row by row).
static func corner(corners: PackedByteArray, x: int, y: int) -> int:
	return corners[y * CORNERS + x]


## Whether a world position (in tiles) can be walked on, using the tile's corners:
## a tile is walkable only if all four corners are.
static func tile_walkable(corners: PackedByteArray, tx: int, ty: int) -> bool:
	for c in [corner(corners, tx, ty), corner(corners, tx + 1, ty), corner(corners, tx, ty + 1), corner(corners, tx + 1, ty + 1)]:
		if not is_walkable(c):
			return false
	return true
