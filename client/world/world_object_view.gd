class_name WorldObjectView
extends Node2D
## A fixed object from a chunk: a tree, a house, a torch… The kind is an id of
## shared/data/world_objects.json, which says its picture (art, an id of
## client/assets/manifest.json), what it occupies (footprint), its frames and
## its light. The node is on the object's position and the picture rises from
## there, so characters sort correctly in front of and behind it.
##
## What changes with the time or with the player (the frames, the light, being
## seen through) is done by WorldObjectDirector.

const OBJECTS_PATH := "res://data/world_objects.json"
const ASSETS_MANIFEST := "res://assets/manifest.json"
const ASSETS_DIR := "res://assets"
const CELL := 256.0  # of the index of objects by place, in pixels

static var _objects := {}
static var _manifest := {}
static var _by_place := {}  # Vector2i cell -> {WorldObjectView: true}

var kind := 0
var frames: Array[Texture2D] = []
var _sprite: Sprite2D
var _cell := Vector2i.ZERO


static func object_data(id: int) -> Dictionary:
	if _objects.is_empty():
		for o in JSON.parse_string(FileAccess.get_file_as_string(OBJECTS_PATH))["objects"]:
			_objects[int(o["id"])] = o
	return _objects.get(id, {})


static func assets_manifest() -> Dictionary:
	if _manifest.is_empty() and FileAccess.file_exists(ASSETS_MANIFEST):
		_manifest = JSON.parse_string(FileAccess.get_file_as_string(ASSETS_MANIFEST))
	return _manifest


## Where a picture touches the ground, in its pixels: the first of its
## collision shapes, as wide as all of them. Without area if it has none.
static func base_of(art_id: String) -> Rect2:
	var collision: Variant = assets_manifest().get(art_id, {}).get("collision")
	var base := Rect2()
	if typeof(collision) != TYPE_STRING:
		return base
	for part in String(collision).split(";", false):
		var shape := part.strip_edges().split(" ")
		var n := shape[1].split_floats(",")
		var rect := Rect2(n[0] - n[2], n[1] - n[2], n[2] * 2, n[2] * 2) if shape[0] == "circle" else Rect2(n[0], n[1], n[2], n[3])
		if not base.has_area():
			base = rect
		else:
			var left := minf(base.position.x, rect.position.x)
			base = Rect2(left, base.position.y, maxf(base.end.x, rect.end.x) - left, base.size.y)
	return base


## Pixel of the picture that goes on the object's position: the centre of its
## base, or the bottom centre.
static func anchor_for(art_id: String, sprite_size: Vector2) -> Vector2:
	var base := base_of(art_id)
	return base.get_center() if base.has_area() else Vector2(sprite_size.x / 2, sprite_size.y - 2)


## The pictures of a kind of object, one per frame; none if not exported yet.
static func texture_paths(object_kind: int) -> Array:
	var data := object_data(object_kind)
	var art: String = data.get("art", "")
	var entry: Dictionary = assets_manifest().get(art, {})
	if entry.is_empty():
		return []
	var folder := ASSETS_DIR.path_join(entry["group"])
	var count := int(entry.get("frames", 1))
	if count <= 1:
		return [folder.path_join(art + ".png")]
	return range(mini(count, int(data.get("frames", 1)))).map(
		func(f: int) -> String: return folder.path_join("%s#%d.png" % [art, f]))


## The objects on screen whose position is around that area (in pixels of the
## world; whole cells). Looking at all of them every time would be slow.
static func near(area: Rect2) -> Array[WorldObjectView]:
	var found: Array[WorldObjectView] = []
	var first := Vector2i((area.position / CELL).floor())
	var last := Vector2i((area.end / CELL).floor())
	for y in range(first.y, last.y + 1):
		for x in range(first.x, last.x + 1):
			for object in _by_place.get(Vector2i(x, y), {}):
				found.append(object)
	return found


func setup(object_fields: Dictionary) -> void:
	kind = object_fields["kind"]
	position = (Vector2(object_fields["x"], object_fields["y"]) * TerrainData.TILE_PIXELS).round()
	for path in texture_paths(kind):
		var texture: Texture2D = load(path) if ResourceLoader.exists(path) else null
		if texture != null:
			frames.append(texture)
	if frames.is_empty():
		return
	var art: String = object_data(kind)["art"]
	var anchor := anchor_for(art, frames[0].get_size())
	if occupies():
		anchor.y = base_of(art).end.y  # its position is the near edge of what it occupies
	_sprite = Sprite2D.new()
	_sprite.texture = frames[0]
	_sprite.centered = false
	_sprite.position = -anchor.round()
	add_child(_sprite)


func _enter_tree() -> void:
	_cell = Vector2i((position / CELL).floor())
	if not _by_place.has(_cell):
		_by_place[_cell] = {}
	_by_place[_cell][self] = true


func _exit_tree() -> void:
	_by_place[_cell].erase(self)
	if _by_place[_cell].is_empty():
		_by_place.erase(_cell)


## Whether it takes up tiles (shared/data/world_objects.json, footprint).
func occupies() -> bool:
	return object_data(kind).has("footprint")


## What its picture covers, in pixels of the world.
func covered() -> Rect2:
	return Rect2(position + _sprite.position, _sprite.texture.get_size()) if _sprite != null else Rect2(position, Vector2.ZERO)


func show_frame(i: int) -> void:
	if frames.size() > 1 and _sprite.texture != frames[i % frames.size()]:
		_sprite.texture = frames[i % frames.size()]


## 1: whole; less: what is behind can be seen.
func set_opacity(alpha: float) -> void:
	_sprite.self_modulate.a = alpha


## {"radius" in tiles, "color"} or empty.
func light() -> Dictionary:
	return object_data(kind).get("light", {})


## Where the light comes from: the door of a building, the flame of a torch.
func light_point() -> Vector2:
	if _sprite == null:
		return position
	var footprint: Array = object_data(kind).get("footprint", [0, 0])
	if footprint[0] >= 3:
		return position - Vector2(0, 20)
	return position + Vector2(0, minf(0.0, _sprite.position.y + _sprite.texture.get_height() * 0.3))


func _draw() -> void:
	if _sprite != null:
		return
	# Provisional shape until the art exists.
	var color := Color(object_data(kind).get("color", "ff00ff"))
	draw_rect(Rect2(-8, -2, 16, 4), Color(0.196, 0.129, 0.145, 0.6))
	draw_circle(Vector2(0, -12), 9, color)
