class_name TrainerWindow
extends GameWindow
## Class trainer (06): what it teaches, the price and whether we can learn it.

var spells: SpellState
var _npc := 0
var _list := UiKit.vbox(2)
var _status := UiKit.label("", "Status")


func _init() -> void:
	super("TRAINER_TITLE", Vector2(300, 200))
	name = "TrainerWindow"


func setup(state: SpellState) -> void:
	spells = state
	state.trainer_opened.connect(_show)
	state.trainer_result.connect(func(key: String, ok: bool) -> void:
		UiKit.show_status(_status, key, not ok)
		if ok:
			spells.trainer_list(_npc))


func _ready() -> void:
	super()
	body.add_child(_list)
	body.add_child(_status)


func _show(f: Dictionary) -> void:
	_npc = f["npc_guid"]
	if not visible:  # the message of the last visit
		UiKit.show_status(_status, "", false)
	open()
	for child in _list.get_children():
		child.queue_free()
	for s in f["spells"]:
		var info := SpellState.info(s["spell_id"])
		var text := "%s · %s" % [info.get("name", str(s["spell_id"])), LootController.format_money(s["cost_copper"])]
		var b := UiKit.dynamic_button(text, spells.trainer_buy.bind(_npc, s["spell_id"]))
		b.alignment = HORIZONTAL_ALIGNMENT_LEFT
		b.disabled = s["state"] != Opcodes.TrainerSpellState.TRAINER_SPELL_AVAILABLE
		b.tooltip_text = info.get("description", "")
		if s["state"] == Opcodes.TrainerSpellState.TRAINER_SPELL_LEVEL_TOO_LOW:
			b.text += " · " + tr("TRAINER_LEVEL").format({"level": s["required_level"]})
		elif s["state"] == Opcodes.TrainerSpellState.TRAINER_SPELL_KNOWN:
			b.text += " · " + tr("TRAINER_KNOWN")
		_list.add_child(b)
