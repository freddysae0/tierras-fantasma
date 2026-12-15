class_name CharacterWindow
extends GameWindow
## Character sheet (C): name, level, race and class, and the stats the server
## sends (03-atributos-y-recursos.md). Equipment slots arrive with the
## inventory (10).

var state: UnitState
var _header := UiKit.dynamic_label("Header")
var _stats := GridContainer.new()


func _init() -> void:
	super("CHARACTER_TITLE", Vector2(240, 200))
	name = "CharacterWindow"


func setup(unit_state: UnitState) -> void:
	state = unit_state
	state.stats_changed.connect(_refresh)
	state.xp_changed.connect(_refresh)


func _ready() -> void:
	super()
	body.add_child(_header)
	_stats.columns = 2
	_stats.add_theme_constant_override("h_separation", 16)
	body.add_child(_stats)


func _on_open() -> void:
	if Game.world != null:
		Game.world.send_fields(Opcodes.CMSG_REQUEST_STATS, {})
	_refresh()


func _refresh() -> void:
	var c: Dictionary = Game.session.get("character", {})
	_header.text = "%s\n%s" % [c.get("name", ""), tr("CHAR_ROW").format({"level": state.level,
		"race": GameData.race(c.get("race_id", 1)).get("name", ""), "class": GameData.klass(c.get("class_id", 1)).get("name", "")})]
	for child in _stats.get_children():
		child.queue_free()
	if state.stats.is_empty():
		return
	# SMSG_UNIT_STATS (03): 5 primaries in the order strength, agility,
	# stamina, intellect, spirit; percentages already in %.
	var names := ["STAT_STRENGTH", "STAT_AGILITY", "STAT_STAMINA", "STAT_INTELLECT", "STAT_SPIRIT"]
	for i in mini(names.size(), state.stats["stats"].size()):
		var s: Dictionary = state.stats["stats"][i]
		_row(names[i], str(s["total"]) + ("" if s["total"] == s["base"] else " (%d)" % s["base"]))
	_row("STAT_HEALTH", str(state.stats["max_health"]))
	_row("STAT_ATTACK_POWER", str(state.stats["attack_power"]))
	_row("STAT_SPELL_POWER", str(state.stats["spell_power"]))
	_row("STAT_ARMOR", str(state.stats["armor"]))
	_row("STAT_CRIT", UiKit.decimal(state.stats["crit_melee"], 1) + " %")
	_row("STAT_DODGE", UiKit.decimal(state.stats["dodge"], 1) + " %")


func _row(key: String, value: String) -> void:
	_stats.add_child(UiKit.label(key))
	var v := UiKit.dynamic_label()
	v.text = value
	v.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	_stats.add_child(v)
