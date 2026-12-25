class_name WorldObjectView
extends Node2D
## A fixed object from a chunk: a tree, a house, a torch… The kind is an id of
## shared/data/world_objects.json, which says its picture (art, an id of
## client/assets/manifest.json), what it occupies (footprint), its frames and
## its light. Those with a card are drawn by code instead (drawer_of). The node
## is on the object's position and the drawing rises from there, so
## characters sort correctly in front of and behind it.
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
## Its drawing, or null if it uses a picture.
var puppet: Puppet
var _sprite: Sprite2D
var _veil: CanvasGroup  # around the puppet while it is seen through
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


## Reads every file now. The threads that prepare the chunks also ask about the
## objects: two of them reading a file for the first time would break the memory.
static func prepare() -> void:
	object_data(0)
	assets_manifest()
	for drawer in _drawers():
		drawer.has_card("")


static func _drawers() -> Array[GDScript]:
	return [SceneryPuppet, BuildingPuppet, LandmarkPuppet, PropPuppet, DungeonPropPuppet]


## The class of puppet that draws a kind of object, or null if none has its card.
static func drawer_of(object_kind: int) -> GDScript:
	for drawer in _drawers():
		if drawer.has_card(card_key(object_kind, drawer)):
			return drawer
	return null


## Nature is known by its code, because all the oaks share one; the rest, by its art.
static func card_key(object_kind: int, drawer: GDScript) -> String:
	return object_data(object_kind).get("code" if drawer == SceneryPuppet else "art", "")


## The pictures of a kind of object, one per frame; none if it is drawn by code
## or not exported yet.
static func texture_paths(object_kind: int) -> Array:
	var data := object_data(object_kind)
	if drawer_of(object_kind) != null:
		return []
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
	scale = WorldTilt.UPRIGHT
	var drawer := drawer_of(kind)
	if drawer != null:
		puppet = drawer.new()
		puppet.setup(card_key(kind, drawer), position)
		add_child(puppet)
		return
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


## Casts its shadow in the layer of shadows, if it is drawn by code. It has to
## be in its place already: the shadow does not follow it.
func cast_shadow_in(layer: Node) -> void:
	if puppet != null:
		puppet.cast_shadow_in(layer, self)
		if puppet.shadow != null:  # what hangs on a wall casts none
			puppet.shadow.still = true


func _notification(what: int) -> void:
	# A still shadow does not look for its owner, so it goes with it.
	if what == NOTIFICATION_PREDELETE and is_instance_valid(puppet) and is_instance_valid(puppet.shadow):
		puppet.shadow.queue_free()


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


## What its drawing covers, in pixels of the world.
func covered() -> Rect2:
	var drawn := Rect2()
	if puppet != null:
		var tall := puppet.body_size * puppet.scale
		drawn = Rect2(Vector2(-tall.x / 2.0, -tall.y), tall)
	elif _sprite != null:
		drawn = Rect2(_sprite.position, _sprite.texture.get_size())
	return Rect2(position + drawn.position * scale, drawn.size * scale)


func show_frame(i: int) -> void:
	if frames.size() > 1 and _sprite.texture != frames[i % frames.size()]:
		_sprite.texture = frames[i % frames.size()]


## 1: whole; less: what is behind can be seen.
func set_opacity(alpha: float) -> void:
	if _sprite != null:
		_sprite.self_modulate.a = alpha
	elif puppet != null:
		_veil_puppet(alpha)


## The pieces of a puppet are one over another: they have to fade as a single
## drawing, or the ones below would show.
func _veil_puppet(alpha: float) -> void:
	if alpha < 1.0 and _veil == null:
		_veil = CanvasGroup.new()
		add_child(_veil)
		puppet.reparent(_veil, false)
	elif alpha >= 1.0 and _veil != null:
		puppet.reparent(self, false)
		_veil.queue_free()
		_veil = null
	if _veil != null:
		_veil.self_modulate.a = alpha


## {"radius" in tiles, "color"} or empty.
func light() -> Dictionary:
	return object_data(kind).get("light", {})


## Where the light comes from: the door of a building, the flame of a torch.
func light_point() -> Vector2:
	if puppet != null:
		return position - Vector2(0, puppet.light_height() * puppet.scale.y) * scale
	if _sprite == null:
		return position
	var footprint: Array = object_data(kind).get("footprint", [0, 0])
	if footprint[0] >= 3:
		return position - Vector2(0, 20) * scale
	return position + Vector2(0, minf(0.0, _sprite.position.y + _sprite.texture.get_height() * 0.3)) * scale


func _draw() -> void:
	if _sprite != null or puppet != null:
		return
	# Provisional shape until the art exists.
	var color := Color(object_data(kind).get("color", "ff00ff"))
	draw_rect(Rect2(-8, -2, 16, 4), Color(0.196, 0.129, 0.145, 0.6))
	draw_circle(Vector2(0, -12), 9, color)
