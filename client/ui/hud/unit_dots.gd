class_name UnitDots
extends RefCounted
## The units around, as the minimap and the big map draw them: in the colour
## of their names. Players are bigger and have corners, so an enemy player is
## not taken for a wolf, which is red too.

const RADIUS := 2.0
const PLAYER_RADIUS := 4.0


## Everyone in sight but us: [{guid, tiles, color, player}], players last, on top.
static func of(view: WorldView) -> Array[Dictionary]:
	var players: Array[Dictionary] = []
	var others: Array[Dictionary] = []
	for guid: int in view.views:
		var e: EntityView = view.views[guid]
		if e.is_local:
			continue
		var player: bool = e.fields["type"] == Opcodes.ObjectType.OBJECT_PLAYER
		(players if player else others).append({"guid": guid, "tiles": e.tile_position(),
			"color": UnitRelation.color(e.relation), "player": player})
	return others + players


## With a dark edge: green is also the colour of the grass.
static func draw(canvas: CanvasItem, at: Vector2, dot: Dictionary) -> void:
	if dot["player"]:
		canvas.draw_colored_polygon(_diamond(at, PLAYER_RADIUS + 1.5), UiTheme.color("window"))
		canvas.draw_colored_polygon(_diamond(at, PLAYER_RADIUS), dot["color"])
	else:
		canvas.draw_circle(at, RADIUS + 1.0, UiTheme.color("window"))
		canvas.draw_circle(at, RADIUS, dot["color"])


static func _diamond(at: Vector2, radius: float) -> PackedVector2Array:
	return PackedVector2Array([at + Vector2(0, -radius), at + Vector2(radius, 0), at + Vector2(0, radius), at + Vector2(-radius, 0)])
