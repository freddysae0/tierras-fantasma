class_name WorldObjectView
extends Node2D
## A fixed object from a chunk (tree, rock, bush…). The kind is an id of
## shared/data/world_objects.json. Nature is drawn by code (SceneryPuppet); the
## rest, with a picture whose base (the collision shape in
## client/assets/manifest.json, or the bottom centre) sits on the object's
## position, so characters sort correctly in front of and behind it.

const OBJECTS_PATH := "res://data/world_objects.json"
const ASSETS_MANIFEST := "res://assets/manifest.json"
const NATURE_DIR := "res://assets/nature"
## world_objects code -> art id, for the kinds that still use a picture.
const ART := {}

static var _objects := {}
static var _manifest := {}

var kind := 0
## Its drawing, or null if it uses a picture.
var puppet: SceneryPuppet
var _sprite: Sprite2D


static func object_data(id: int) -> Dictionary:
	if _objects.is_empty():
		for o in JSON.parse_string(FileAccess.get_file_as_string(OBJECTS_PATH))["objects"]:
			_objects[int(o["id"])] = o
	return _objects.get(id, {})


static func assets_manifest() -> Dictionary:
	if _manifest.is_empty() and FileAccess.file_exists(ASSETS_MANIFEST):
		_manifest = JSON.parse_string(FileAccess.get_file_as_string(ASSETS_MANIFEST))
	return _manifest


## Pixel of the sprite that goes on the object's position: the centre of its
## first collision shape, or the bottom centre.
static func anchor_for(art_id: String, sprite_size: Vector2) -> Vector2:
	var entry: Dictionary = assets_manifest().get(art_id, {})
	var collision: Variant = entry.get("collision")
	if typeof(collision) == TYPE_STRING and collision != "":
		var shape: PackedStringArray = String(collision).split(";")[0].strip_edges().split(" ")
		var numbers := shape[1].split(",")
		if shape[0] == "circle":
			return Vector2(numbers[0].to_float(), numbers[1].to_float())
		if shape[0] == "rect":
			return Vector2(numbers[0].to_float() + numbers[2].to_float() / 2, numbers[1].to_float() + numbers[3].to_float() / 2)
	return Vector2(sprite_size.x / 2, sprite_size.y - 2)


## The picture of a kind of object, or "" if it is not exported yet.
static func texture_path(object_kind: int) -> String:
	var code: String = object_data(object_kind).get("code", "")
	var path := NATURE_DIR.path_join(ART.get(code, "") + ".png")
	return path if ART.has(code) and ResourceLoader.exists(path) else ""


func setup(object_fields: Dictionary) -> void:
	kind = object_fields["kind"]
	position = (Vector2(object_fields["x"], object_fields["y"]) * TerrainData.TILE_PIXELS).round()
	scale = WorldTilt.UPRIGHT
	var code: String = object_data(kind).get("code", "")
	if SceneryPuppet.has_card(code):
		puppet = SceneryPuppet.new()
		puppet.setup(code, position)
		add_child(puppet)
		return
	var path := texture_path(kind)
	if path != "":
		_sprite = Sprite2D.new()
		_sprite.texture = load(path)
		_sprite.centered = false
		_sprite.position = -anchor_for(ART[code], _sprite.texture.get_size()).round()
		add_child(_sprite)


## Casts its shadow in the layer of shadows, if it is drawn by code. It has to
## be in its place already: the shadow does not follow it.
func cast_shadow_in(layer: Node) -> void:
	if puppet != null:
		puppet.cast_shadow_in(layer, self)
		puppet.shadow.still = true


func _notification(what: int) -> void:
	# A still shadow does not look for its owner, so it goes with it.
	if what == NOTIFICATION_PREDELETE and is_instance_valid(puppet) and is_instance_valid(puppet.shadow):
		puppet.shadow.queue_free()


func _draw() -> void:
	if _sprite != null or puppet != null:
		return
	# Provisional shape until the art exists.
	var color := Color(object_data(kind).get("color", "ff00ff"))
	draw_rect(Rect2(-8, -2, 16, 4), Color(0.196, 0.129, 0.145, 0.6))
	draw_circle(Vector2(0, -12), 9, color)
