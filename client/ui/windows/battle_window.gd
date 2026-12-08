class_name BattleWindow
extends GameWindow
## Breach window (B): countdown to the bell, the Breaches of the front with
## their owner, category and our side's estimate, and Attack / Defend buttons
## on each, as the server allows (R6-R7). The current choice is highlighted.

var controller: BattleController
var _countdown := UiKit.dynamic_label("Countdown")
var _status := UiKit.label("", "Status")
var _list := UiKit.vbox(4)
var _cancel: Button


func _init() -> void:
	super("BATTLE_TITLE", Vector2(380, 220))
	name = "BattleWindow"


func setup(battle: BattleController) -> void:
	controller = battle
	controller.state_changed.connect(_rebuild)
	controller.choice_result.connect(func(key: String, is_error: bool) -> void: UiKit.show_status(_status, key, is_error))


func _ready() -> void:
	super()
	_countdown.add_theme_font_size_override("font_size", UiTheme.size("font_title"))
	body.add_child(_countdown)
	body.add_child(_list)
	_cancel = UiKit.button("BATTLE_CANCEL", func() -> void: controller.cancel(), "Cancel")
	body.add_child(_cancel)
	_status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	body.add_child(_status)


func _on_open() -> void:
	controller.refresh()


func _process(_delta: float) -> void:
	if visible and controller != null and not controller.state.is_empty():
		_countdown.text = "%s  %s" % [tr("BATTLE_BELL_IN"), BattleController.format_countdown(controller.seconds_left())]


func _rebuild() -> void:
	for child in _list.get_children():
		child.queue_free()
	var s := controller.state
	var open := controller.is_open()
	if not open:
		_list.add_child(UiKit.label("BATTLE_STATUS_%s" % Opcodes.BattleStatus.find_key(s["status"])))
	for b in s["brechas"]:
		var row := UiKit.hbox()
		var info := UiKit.dynamic_label()
		info.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		info.text = "%s · %s · %s" % [b["region_name"], GameData.faction_name(b["owner"]),
			tr("BATTLE_%s" % Opcodes.BattleEstimate.find_key(b["estimate"]))]
		info.modulate = UiTheme.faction_color(b["owner"])
		row.add_child(info)
		var chosen: bool = s["choice_brecha_id"] == b["brecha_id"]
		var attack := UiKit.button("BATTLE_ATTACK", controller.choose.bind(b["brecha_id"], Opcodes.BattleSide.SIDE_ATTACK))
		attack.disabled = not open or b["can_attack"] == 0
		attack.button_pressed = chosen and s["choice_side"] == Opcodes.BattleSide.SIDE_ATTACK
		attack.toggle_mode = true
		row.add_child(attack)
		var defend := UiKit.button("BATTLE_DEFEND", controller.choose.bind(b["brecha_id"], Opcodes.BattleSide.SIDE_DEFEND))
		defend.disabled = not open or b["can_defend"] == 0
		defend.button_pressed = chosen and s["choice_side"] == Opcodes.BattleSide.SIDE_DEFEND
		defend.toggle_mode = true
		row.add_child(defend)
		_list.add_child(row)
	_cancel.disabled = not open or s["choice_side"] == Opcodes.BattleSide.SIDE_NONE
