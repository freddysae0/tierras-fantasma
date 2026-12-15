class_name NodeSprite
extends Node2D
## A gathering node (ore vein, herb…; OBJECT_GAMEOBJECT) drawn with its art
## (client/assets/nature/node.<kind>@full.png), its base on the position.

## node_type (server/data/s13_professions/nodes.json) -> art. Provisional:
## the server will send the art id with the node (asked); Caléndula has no
## art of its own yet (yarrow is the closest).
const ART_BY_TYPE := {1: "node.ore_copper", 2: "node.ore_tin", 3: "node.herb_rue", 4: "node.herb_sage", 5: "node.herb_yarrow"}
## Fallback by name words, for node types this table does not know yet.
const ART_BY_WORD := {"cobre": "node.ore_copper", "estaño": "node.ore_tin", "hierro": "node.ore_iron", "plata": "node.ore_silver",
	"carbón": "node.ore_coal", "piedra": "node.stone", "ruda": "node.herb_rue", "salvia": "node.herb_sage", "milenrama": "node.herb_yarrow",
	"belladona": "node.herb_belladonna", "beleño": "node.herb_henbane", "mandrágora": "node.herb_mandrake", "verbena": "node.herb_vervain",
	"ajenjo": "node.herb_wormwood", "algodón": "node.cotton", "seta": "node.mushroom_ring", "gema": "node.gem_cluster"}
const DIR := "res://assets/nature"

var moving := false  # same interface as the characters
var facing := 0
var _provisional := false


static func art_for(node_type: int, name: String) -> String:
	if ART_BY_TYPE.has(node_type):
		return ART_BY_TYPE[node_type]
	var lower := name.to_lower()
	for word in ART_BY_WORD:
		if lower.contains(word):
			return ART_BY_WORD[word]
	return ""


## [art id, texture path], or ["", ""] if the node has no art.
static func picture_for(node_type: int, name: String) -> Array[String]:
	var art := art_for(node_type, name)
	for suffix in ["@full", ""]:
		var path := DIR.path_join(art + suffix + ".png")
		if art != "" and ResourceLoader.exists(path):
			return [art + suffix, path]
	return ["", ""]


func setup(node_type: int, name: String) -> void:
	var picture := picture_for(node_type, name)
	if picture[1] != "":
		var sprite := Sprite2D.new()
		sprite.texture = load(picture[1])
		sprite.centered = false
		var size := sprite.texture.get_size()
		sprite.position = -WorldObjectView.anchor_for(picture[0], size).round()
		add_child(sprite)
	_provisional = picture[1] == ""
	queue_redraw()


func _draw() -> void:
	if _provisional:
		draw_circle(Vector2(0, -6), 6, Color(0.8, 0.6, 0.3))
