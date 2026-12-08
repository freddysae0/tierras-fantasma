class_name TerrainData
extends RefCounted
## Terrain types shared with the server (shared/data/terrain.json, copied to
## client/data/), and the rule that turns the four corners of a tile into
## what to draw (docs/arte/catalogo-de-assets.md, "Reglas de los conjuntos
## de terreno"):
## - four equal corners: the terrain texture;
## - two terrains with a transition pair: the pair sheet with the corner
##   mask TL + 2·TR + 4·BL + 8·BR (1 = that corner is the top terrain);
## - anything else: the texture of the most common corner.
## In every case the tile at world (x, y) uses the atlas cell (x mod 4, y mod 4).

const PATH := "res://data/terrain.json"
const CHUNK_SIZE := 64
const CORNERS := CHUNK_SIZE + 1
const TILE_PIXELS := 32

static var _data := {}
static var _by_id := {}
static var _pairs := {}  # "top:bottom" -> pair index


static func data() -> Dictionary:
	if _data.is_empty():
		_data = JSON.parse_string(FileAccess.get_file_as_string(PATH))
		for t in _data["terrains"]:
			_by_id[int(t["id"])] = t
		var codes := {}
		for t in _data["terrains"]:
			codes[t["code"]] = int(t["id"])
		for i in _data["transitions"].size():
			var pair: Dictionary = _data["transitions"][i]
			_pairs["%d:%d" % [codes[pair["top"]], codes[pair["bottom"]]]] = i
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


## Transition pair {"top", "bottom", "art"} by index.
static func pair(index: int) -> Dictionary:
	return data()["transitions"][index]


static func pair_count() -> int:
	return data()["transitions"].size()


## What to draw for a tile with these corner terrains.
## Returns {"terrain": id} or {"pair": index, "mask": 0..15}.
static func resolve(tl: int, tr: int, bl: int, br: int) -> Dictionary:
	if tl == tr and tl == bl and tl == br:
		return {"terrain": tl}
	var counts := {}
	for id in [tl, tr, bl, br]:
		counts[id] = counts.get(id, 0) + 1
	if counts.size() == 2:
		data()
		var a: int = counts.keys()[0]
		var b: int = counts.keys()[1]
		for top_bottom in [[a, b], [b, a]]:
			var key := "%d:%d" % top_bottom
			if _pairs.has(key):
				var top: int = top_bottom[0]
				var mask := int(tl == top) + 2 * int(tr == top) + 4 * int(bl == top) + 8 * int(br == top)
				return {"pair": _pairs[key], "mask": mask}
	# No drawn transition for these terrains (or three or four meet here): the
	# tileset composes the tile by layers, never a whole tile of one terrain
	# (that gave stair-step coasts).
	return {"blend": [tl, tr, bl, br]}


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
