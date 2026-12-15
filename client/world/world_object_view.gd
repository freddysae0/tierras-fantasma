class_name WorldObjectView
extends Node2D
## A fixed object from a chunk (tree, rock, bush…). The kind is an id of
## shared/data/world_objects.json; its sprite is nature.<art> exported by the
## art pipeline. The sprite is placed so its base (the collision shape in
## client/assets/manifest.json, or the bottom centre) sits on the object's
## position, so characters sort correctly in front of and behind it.

const OBJECTS_PATH := "res://data/world_objects.json"
const ASSETS_MANIFEST := "res://assets/manifest.json"
const NATURE_DIR := "res://assets/nature"
## world_objects code -> art id (client concern: which picture shows a kind).
const ART := {
	"tree_oak": "nature.oak", "tree_pine": "nature.pine", "tree_dead": "nature.dead_tree", "tree_birch": "nature.birch",
	"bush": "nature.bush@0", "rock_small": "nature.rock_small@0", "rock_large": "nature.rock_big@0", "reeds": "nature.reeds@0",
	"cactus_scrub": "nature.cactus_shrub@0",
}

static var _objects := {}
static var _manifest := {}

var kind := 0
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
	var code: String = object_data(kind).get("code", "")
	var path := NATURE_DIR.path_join(ART.get(code, "") + ".png")
	if ART.has(code) and ResourceLoader.exists(path):
		_sprite = Sprite2D.new()
		_sprite.texture = load(path)
		_sprite.centered = false
		_sprite.position = -anchor_for(ART[code], _sprite.texture.get_size()).round()
		add_child(_sprite)


func _draw() -> void:
	if _sprite != null:
		return
	# Provisional shape until the art exists.
	var color := Color(object_data(kind).get("color", "ff00ff"))
	draw_rect(Rect2(-8, -2, 16, 4), Color(0.196, 0.129, 0.145, 0.6))
	draw_circle(Vector2(0, -12), 9, color)
