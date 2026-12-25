class_name NodeSprite
extends Node2D
## A gathering node (ore vein, herb…; OBJECT_GAMEOBJECT), drawn by code with
## the card of its art id (client/data/scenery_cartoon.json).

## node_type (server/data/s13_professions/nodes.json) -> art. Provisional:
## the server will send the art id with the node (asked).
const ART_BY_TYPE := {1: "node.ore_copper", 2: "node.ore_tin", 3: "node.herb_rue", 4: "node.herb_sage", 5: "node.herb_marigold"}
## Fallback by name words, for node types this table does not know yet.
const ART_BY_WORD := {"cobre": "node.ore_copper", "estaño": "node.ore_tin", "hierro": "node.ore_iron", "plata": "node.ore_silver",
	"carbón": "node.ore_coal", "piedra": "node.stone", "ruda": "node.herb_rue", "salvia": "node.herb_sage", "milenrama": "node.herb_yarrow", "caléndula": "node.herb_marigold",
	"belladona": "node.herb_belladonna", "beleño": "node.herb_henbane", "mandrágora": "node.herb_mandrake", "verbena": "node.herb_vervain",
	"ajenjo": "node.herb_wormwood", "algodón": "node.cotton", "seta": "node.mushroom_ring", "gema": "node.gem_cluster"}

var moving := false  # same interface as the characters
var facing := 0
## Its drawing, or null if nobody knows what it is.
var puppet: Puppet
var _provisional := false


static func art_for(node_type: int, name: String) -> String:
	if ART_BY_TYPE.has(node_type):
		return ART_BY_TYPE[node_type]
	var lower := name.to_lower()
	for word in ART_BY_WORD:
		if lower.contains(word):
			return ART_BY_WORD[word]
	return ""


## [art id, texture path] of the picture it needs: none, it is drawn by code.
static func picture_for(_node_type: int, _name: String) -> Array[String]:
	return ["", ""]


func setup(node_type: int, name: String) -> void:
	if puppet != null:
		puppet.queue_free()
		puppet = null
	var art := art_for(node_type, name)
	_provisional = not SceneryPuppet.has_card(art)
	if not _provisional:
		var drawing := SceneryPuppet.new()
		drawing.setup(art, global_position if is_inside_tree() else Vector2.ZERO)
		add_child(drawing)
		puppet = drawing
	queue_redraw()


func _draw() -> void:
	if _provisional:
		draw_circle(Vector2(0, -6), 6, Color(0.8, 0.6, 0.3))
