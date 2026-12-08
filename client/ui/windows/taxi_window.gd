class_name TaxiWindow
extends GameWindow
## Post-house routes (17): known destinations with price and duration.

var support: SupportController
var _npc := 0
var _list := UiKit.vbox(2)


func _init() -> void:
	super("TAXI_TITLE", Vector2(260, 120))
	name = "TaxiWindow"


func setup(controller: SupportController, npc_guid_of_target: Callable) -> void:
	support = controller
	controller.taxi_nodes.connect(func(f: Dictionary) -> void:
		_npc = npc_guid_of_target.call()
		open()
		for child in _list.get_children():
			child.queue_free()
		for d in f["destinations"]:
			var b := UiKit.dynamic_button("%s · %s · %d s" % [d["name"], LootController.format_money(d["price"]), d["duration_s"]], func() -> void:
				support.take_taxi(_npc, d["node_id"])
				close())
			b.alignment = HORIZONTAL_ALIGNMENT_LEFT
			_list.add_child(b)
		if f["destinations"].is_empty():
			_list.add_child(UiKit.label("TAXI_NONE")))


func _ready() -> void:
	super()
	body.add_child(_list)
