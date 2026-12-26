class_name StaffWindow
extends GameWindow
## To test the game (F4), only for accounts of the staff (19): immortal, faster,
## another level, and any town of the world. Each button writes the GM command
## in the chat, where the answer comes; who may use it, the server says.

const PLACES_PATH := "res://data/travel_places.json"
const ZONES_PATH := "res://data/zones.json"
const REASON := "panel de pruebas"  # every gift of the staff is written down with one
const SPEEDS: Array[int] = [1, 2, 4, 8]

var chat: ChatController
var _zones := OptionButton.new()
var _places := UiKit.vbox(2)
var _by_zone := {}  # zone_id -> its places


func _init() -> void:
	super("STAFF_TITLE", Vector2(320, 260))
	name = "StaffWindow"


func _ready() -> void:
	super()
	_row("STAFF_IMMORTAL", [["STAFF_ON", ".inmortal on", "ImmortalOn"], ["STAFF_OFF", ".inmortal off", "ImmortalOff"]])
	var speeds := UiKit.hbox()
	speeds.add_child(UiKit.label("STAFF_SPEED"))
	for times in SPEEDS:
		speeds.add_child(_command("× %d" % times, func() -> String: return ".velocidad %d" % times, "Speed%d" % times))
	body.add_child(speeds)
	var levels := UiKit.hbox()
	levels.add_child(UiKit.label("STAFF_LEVEL"))
	for more: int in [1, 5, 10]:
		levels.add_child(_command("+%d" % more, func() -> String:
			return ".dar nivel %s %d %s" % [_me()["name"], mini(_level() + more, 60), REASON], "Level%d" % more))
	levels.add_child(_command(tr("STAFF_REVIVE"), func() -> String: return ".revivir %s" % _me()["name"], "Revive"))
	body.add_child(levels)
	body.add_child(UiKit.label("STAFF_TRAVEL"))
	_zones.auto_translate_mode = Node.AUTO_TRANSLATE_MODE_DISABLED  # names, not keys
	body.add_child(_zones)
	body.add_child(_places)
	body.add_child(_command(tr("STAFF_BACK"), func() -> String: return ".volver", "Back"))
	_fill_zones()
	_zones.item_selected.connect(func(_index: int) -> void: _fill_places())
	_fill_places()


func _row(title: String, buttons: Array) -> void:
	var row := UiKit.hbox()
	row.add_child(UiKit.label(title))
	for b: Array in buttons:
		row.add_child(_command(tr(b[0]), func() -> String: return b[1], b[2]))
	body.add_child(row)


## [param line] is asked when it is pressed: it may depend on our level.
func _command(text: String, line: Callable, node_name: String) -> Button:
	var button := UiKit.dynamic_button(text, func() -> void: chat.submit(line.call()))
	button.name = node_name
	return button


func _me() -> Dictionary:
	return Game.session["character"]


func _level() -> int:
	var hud := get_parent() as Hud
	return int(hud.state.units.get(hud.player_frame.guid, {}).get("level", 1)) if hud != null else 1


## The zones from the lowest level up: the way a character goes through them.
func _fill_zones() -> void:
	for place: Dictionary in JSON.parse_string(FileAccess.get_file_as_string(PLACES_PATH))["places"]:
		_by_zone.get_or_add(int(place["zone_id"]), []).append(place)
	var zones: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(ZONES_PATH))["zones"]
	var ids := _by_zone.keys().filter(func(id: int) -> bool: return zones.has(str(id)))
	ids.sort_custom(func(a: int, b: int) -> bool:
		var za: Dictionary = zones[str(a)]
		var zb: Dictionary = zones[str(b)]
		return [za["min_level"], za["max_level"], a] < [zb["min_level"], zb["max_level"], b])
	for id: int in ids:
		var zone: Dictionary = zones[str(id)]
		_zones.add_item(tr("STAFF_ZONE").format({"min": int(zone["min_level"]), "max": int(zone["max_level"]), "name": zone["name"]}), id)


func _fill_places() -> void:
	UiKit.empty([_places])
	for place: Dictionary in _by_zone.get(_zones.get_selected_id(), []):
		var button := _command("%s (%s)" % [place["name"], tr("STAFF_KIND_" + String(place["kind"]).to_upper())],
				func() -> String: return ".tele %s" % place["key"], "Go_" + String(place["key"]))
		button.alignment = HORIZONTAL_ALIGNMENT_LEFT
		_places.add_child(button)
