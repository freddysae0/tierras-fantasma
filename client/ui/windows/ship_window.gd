class_name ShipWindow
extends GameWindow
## The ships that leave from this port (17): where to, for which levels, and
## how long until the next one. They are free, for both factions.

var support: SupportController
var _npc := 0
var _list := UiKit.vbox(2)
## [{button, route, leaves_at (msec)}]: the wait counts down while it is open.
var _rows: Array[Dictionary] = []


func _init() -> void:
	super("SHIPS_TITLE", Vector2(320, 120))
	name = "ShipWindow"


func setup(controller: SupportController, npc_guid_of_target: Callable) -> void:
	support = controller
	controller.ship_routes.connect(func(f: Dictionary) -> void:
		_npc = npc_guid_of_target.call()
		open()
		_fill(f["routes"]))


func _ready() -> void:
	super()
	body.add_child(_list)


func _fill(routes: Array) -> void:
	_rows.clear()
	for child in _list.get_children():
		child.queue_free()
	for route: Dictionary in routes:
		var button := UiKit.dynamic_button("", func() -> void:
			support.board_ship(_npc, route["route_id"])
			close())
		button.alignment = HORIZONTAL_ALIGNMENT_LEFT
		_list.add_child(button)
		_rows.append({"button": button, "route": route, "leaves_at": Time.get_ticks_msec() + int(route["departs_in_s"]) * 1000})
	if routes.is_empty():
		_list.add_child(UiKit.label("SHIPS_NONE"))
	_count_down()


func _process(_delta: float) -> void:
	if visible:
		_count_down()


func _count_down() -> void:
	for row in _rows:
		var route: Dictionary = row["route"]
		var left := int(row["leaves_at"]) - Time.get_ticks_msec()
		if left < 0:  # there is another one every minute, as the server says when asked
			(row["button"] as Button).text = tr("SHIPS_LEFT").format({"port": route["name"]})
			continue
		(row["button"] as Button).text = tr("SHIPS_ROUTE").format({"port": route["name"], "zone": route["zone"],
			"min": route["min_level"], "max": route["max_level"], "s": ceili(left / 1000.0)})
