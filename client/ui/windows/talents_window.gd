class_name TalentsWindow
extends GameWindow
## Talents (N; 06, R7-R8): a row every ten levels with three options, of which
## one is chosen. Changing it is free, resting and out of combat.

const DATA_PATH := "res://data/talents.json"
const LEVELS_PER_ROW := 10
const OPTION_WIDTH := 184
const NAME_WIDTH := 148  # without the icon and the margins
static var _data := {}

var spells: SpellState
var _rows := UiKit.vbox(4)
var _status := UiKit.label("", "Status")
var _wait := UiKit.dynamic_label("Wait")
var _next_change_at := 0


## The rows of a class: each one, three spell ids.
static func rows_of(class_id: int) -> Array:
	if _data.is_empty():
		_data = JSON.parse_string(FileAccess.get_file_as_string(DATA_PATH))["classes"]
	return _data.get(str(class_id), [])


func fitting(talent: String) -> String:
	return UiKit.shortened(talent, get_theme_default_font(), NAME_WIDTH)


func _init() -> void:
	super("TALENTS_TITLE", Vector2(440, 160))
	name = "TalentsWindow"


func setup(state: SpellState) -> void:
	spells = state
	state.talents_changed.connect(func(f: Dictionary) -> void:
		_next_change_at = Time.get_ticks_msec() + f["next_change_ms"]
		if f["result"] != Opcodes.TalentResult.TALENT_INFO:
			UiKit.show_status(_status, Opcodes.TalentResult.find_key(f["result"]), f["result"] != Opcodes.TalentResult.TALENT_OK)
		if visible:
			_rebuild())


func _ready() -> void:
	super()
	body.add_child(UiKit.label("TALENTS_HINT"))
	body.add_child(_rows)
	_status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	body.add_child(_status)
	body.add_child(_wait)


func _on_open() -> void:
	UiKit.show_status(_status, "", false)
	_rebuild()


func _process(_delta: float) -> void:
	if visible:
		var left := ceili((_next_change_at - Time.get_ticks_msec()) / 1000.0)
		_wait.text = tr("TALENTS_WAIT").format({"s": left}) if left > 0 else ""


## The column chosen in a row, or -1.
func chosen(row: int) -> int:
	for c in spells.talents.get("choices", []):
		if c["row"] == row:
			return c["column"]
	return -1


func _rebuild() -> void:
	for child in _rows.get_children():
		child.queue_free()
	var rows := rows_of(int(Game.session.get("character", {}).get("class_id", 0)))
	var unlocked := int(spells.talents.get("unlocked_rows", 0))
	for row in rows.size():
		var line := UiKit.hbox(4)
		var at_level := UiKit.dynamic_label()
		at_level.text = str((row + 1) * LEVELS_PER_ROW)
		at_level.custom_minimum_size.x = 22
		at_level.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
		UiKit.color_text(at_level, UiTheme.on_paper("gold" if row < unlocked else "text_disabled"))
		line.add_child(at_level)
		for column in (rows[row] as Array).size():
			line.add_child(_option(int(rows[row][column]), row, column, row < unlocked))
		_rows.add_child(line)


func _option(spell_id: int, row: int, column: int, unlocked: bool) -> Button:
	var info := SpellState.info(spell_id)
	var is_chosen := chosen(row) == column
	var b := UiKit.dynamic_button("", spells.learn_talent.bind(row, column))
	b.name = "Talent_%d_%d" % [row, column]
	b.custom_minimum_size = Vector2(OPTION_WIDTH, 36)
	b.text = fitting(info.get("name", str(spell_id)))
	b.alignment = HORIZONTAL_ALIGNMENT_LEFT
	b.disabled = not unlocked or is_chosen
	b.tooltip_text = "%s\n%s" % [info.get("name", ""), info.get("description", "")]
	if is_chosen:
		b.add_theme_color_override("font_disabled_color", UiTheme.color("gold"))
		var frame: StyleBoxFlat = UiTheme.window_style().duplicate()
		frame.border_color = UiTheme.color("gold")
		frame.set_border_width_all(2)
		b.add_theme_stylebox_override("disabled", frame)
	b.expand_icon = true
	b.add_theme_constant_override("icon_max_width", 24)
	if info.get("icon", "") != "":
		IconStore.give(info["icon"], b.set_button_icon)
	return b
