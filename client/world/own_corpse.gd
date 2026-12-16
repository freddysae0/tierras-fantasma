class_name OwnCorpse
extends Node
## Our body while we are a spirit (07): it lies where the server says we died,
## looking like us, so we know where to go back to. It is only a drawing: not
## one of the world's units, so it cannot be selected or attacked, and only
## we see it.

var view: WorldView
var minimap: Minimap
var _body: EntityView
var _map_id := -1
var _at := Vector2.INF


## Called each time our death changes. [param look]: the fields of our character.
func follow(death: DeathController, look: Dictionary) -> void:
	if death.state != DeathController.State.GHOST or death.corpse.is_empty():
		_remove()
		return
	var at := Vector2(death.corpse["x"], death.corpse["y"])
	_map_id = death.corpse["map_id"]
	if _body == null or at != _at:
		_remove()
		_map_id = death.corpse["map_id"]
		_at = at
		_body = EntityView.new()
		_body.setup(look.merged({"x": at.x, "y": at.y}, true), true)
		_body.name = "OwnCorpse"
		_body.water_at = view.water_at
		_body.set_label_visible(false)
		_body.set_dead(true, true)
		view.entities.add_child(_body)
	_refresh()


func _remove() -> void:
	if _body != null:
		_body.queue_free()
		_body = null
	_map_id = -1
	_at = Vector2.INF
	minimap.corpse_position = Vector2.INF


func _process(_delta: float) -> void:
	if _body != null:
		_refresh()


## The map and its water can arrive later than the body, or change.
func _refresh() -> void:
	var here := _map_id == view.map_id
	_body.visible = here
	_body.set_water(view.water_at(_at) if here else 0.0)
	minimap.corpse_position = _at if here else Vector2.INF
