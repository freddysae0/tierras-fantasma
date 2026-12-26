class_name WorldChart
extends RefCounted
## The chart of the world (tools/world/chart.py): one picture with the ground
## of every continent. Where we have not been, only the coast on the parchment,
## as in the old charts; where we have, its colours.

const DATA_PATH := "res://data/world_chart.json"
const PICTURE := "res://assets/ui/world_chart.png"
const COAST := Color("5b452f")
const UNKNOWN_LAND := Color("b99b6b")
static var _data := {}
static var _ground: Image  # the whole picture, with its colours
static var _drawing: Image  # the same with nothing discovered

var _shown: ImageTexture
var _known := -1  # how many chunks are revealed in it


static func data() -> Dictionary:
	if _data.is_empty():
		_data = JSON.parse_string(FileAccess.get_file_as_string(DATA_PATH))
	return _data


static func map_id() -> int:
	return int(data()["map_id"])


## Every zone, known or not: a chart is to choose where to go.
static func zones() -> Array[Dictionary]:
	var list: Array[Dictionary] = []
	for z: Dictionary in data()["zones"]:
		var info := PlacesState.zone_info(int(z["zone_id"]))
		if not info.is_empty():
			list.append({"zone_id": int(z["zone_id"]), "name": info["name"], "min_level": int(info["min_level"]),
				"max_level": int(info["max_level"]), "at": Vector2(z["at"][0], z["at"][1])})
	return list


static func continents() -> Array[Dictionary]:
	var list: Array[Dictionary] = []
	for c: Dictionary in data()["continents"]:
		list.append({"name": c["name"], "at": Vector2(c["x"], c["y"])})
	return list


## Opening the map again: there may be new land.
func forget() -> void:
	_known = -1


## [param chunks]: func() -> Array[Vector2i], the chunks we have been in.
func reveal(chunks: Callable) -> void:
	if _known >= 0:
		return
	if _ground == null:
		_ground = (load(PICTURE) as Texture2D).get_image()
		if _ground.is_compressed():
			_ground.decompress()
		_ground.convert(Image.FORMAT_RGBA8)
		_drawing = _only_coast(_ground)
	var picture := _drawing.duplicate() as Image
	var side := TerrainData.CHUNK_SIZE / int(data()["cell"])
	var seen: Array[Vector2i] = chunks.call()
	for at in seen:
		picture.blit_rect(_ground, Rect2i(at * side, Vector2i.ONE * side), at * side)
	_known = seen.size()
	_shown = ImageTexture.create_from_image(picture)


## The deep sea is half transparent in the picture: that is how the coast is known.
static func _only_coast(ground: Image) -> Image:
	var wide := ground.get_width()
	var high := ground.get_height()
	var from := ground.get_data()
	var pixels := PackedByteArray()
	pixels.resize(from.size())
	for y in high:
		for x in wide:
			var i := (y * wide + x) * 4
			if from[i + 3] < 200:
				continue  # the sea is the parchment itself
			var edge := x == 0 or y == 0 or x == wide - 1 or y == high - 1 \
				or from[i - 1] < 200 or from[i + 7] < 200 or from[i + 3 - wide * 4] < 200 or from[i + 3 + wide * 4] < 200
			var color := COAST if edge else UNKNOWN_LAND
			pixels[i] = color.r8
			pixels[i + 1] = color.g8
			pixels[i + 2] = color.b8
			pixels[i + 3] = 255
	return Image.create_from_data(wide, high, false, Image.FORMAT_RGBA8, pixels)


## [param origin]: where the corner of the world is, in pixels.
func draw(canvas: CanvasItem, origin: Vector2, tiles_per_pixel: float) -> void:
	if _shown == null:
		return
	canvas.draw_texture_rect(_shown, Rect2(origin, Vector2.ONE * float(data()["map_tiles"]) / tiles_per_pixel), false)
	for route: Array in data()["ships"]:
		var from := origin + Vector2(route[0][0], route[0][1]) / tiles_per_pixel
		var to := origin + Vector2(route[1][0], route[1][1]) / tiles_per_pixel
		canvas.draw_dashed_line(from, to, Color(COAST, 0.8), 1.5, 5.0)
