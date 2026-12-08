extends Control
## In the world. For now (C2) only shows where the character is and lets the
## player go back to the selection; the world itself arrives in C3.

const SELECT := "res://screens/character_select/character_select.tscn"

var _dispatcher := PacketDispatcher.new()
var _status: Label


func _ready() -> void:
	var character: Dictionary = Game.session.get("character", {})
	var position: Dictionary = Game.session.get("position", {})
	var center := UiKit.full_rect(CenterContainer.new())
	add_child(center)
	var box := UiKit.vbox(8)
	center.add_child(box)
	var info := UiKit.dynamic_label("Info")
	info.text = tr("WORLD_PLACEHOLDER").format({"name": character.get("name", "?"), "map": position.get("map_id", 0),
		"x": "%.1f" % position.get("x", 0.0), "y": "%.1f" % position.get("y", 0.0)})
	box.add_child(info)
	box.add_child(UiKit.button("WORLD_LOGOUT", _logout, "Logout"))
	_status = UiKit.label("", "Status")
	box.add_child(_status)
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.log_event = Log.info
	_dispatcher.register(Opcodes.SMSG_LOGOUT_RESPONSE, _on_logout_response)
	_dispatcher.register(Opcodes.SMSG_LOGOUT_COMPLETE, func(_f: Dictionary) -> void: Game.change_screen(SELECT))
	Game.world.packet_received.connect(_dispatcher.dispatch)
	if await Game.take_shot("world"):
		Game.quit(0, "shots_done")


func _logout() -> void:
	Game.world.send_fields(Opcodes.CMSG_LOGOUT_REQUEST, {})


func _on_logout_response(fields: Dictionary) -> void:
	if fields["result"] != Opcodes.LogoutResult.LOGOUT_OK:
		UiKit.show_status(_status, "WORLD_LOGOUT_%s" % Opcodes.LogoutResult.find_key(fields["result"]), true)
	elif fields["instant"] == 0:
		UiKit.show_status(_status, "WORLD_LOGOUT_WAIT", false)
