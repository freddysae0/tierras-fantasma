class_name ActionBar
extends HBoxContainer
## The action bar: the castable spells in slots 1-0 (keys 1 to 0), with the
## key above, their icon, the cooldown shading and a tooltip with name, cost and description.

const SLOTS := 10
const SLOT_SIZE := 32  # that of the icons: any other scale spoils them
const NUMBER_HEIGHT := 14

var spells: SpellState
var cast_on_target: Callable  # func(spell_id) -> void
var _ids: Array[int] = []


func setup(state: SpellState, on_cast: Callable) -> void:
	spells = state
	cast_on_target = on_cast
	state.spellbook_changed.connect(_refresh)
	_refresh()


func _ready() -> void:
	name = "ActionBar"
	add_theme_constant_override("separation", 2)
	for i in SLOTS:
		var b := Button.new()
		b.custom_minimum_size = Vector2(SLOT_SIZE, SLOT_SIZE)
		b.focus_mode = Control.FOCUS_NONE
		b.expand_icon = true
		b.auto_translate_mode = Node.AUTO_TRANSLATE_MODE_DISABLED
		b.pressed.connect(_press.bind(i))
		b.draw.connect(_draw_slot.bind(b, i))
		var number := UiKit.dynamic_label("Number")
		number.text = str((i + 1) % 10)
		number.modulate = UiTheme.color("gold")
		number.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		number.mouse_filter = Control.MOUSE_FILTER_IGNORE
		add_child(b)
		_fill_with_icon(b)  # now that it has the theme
		b.add_child(number)
		number.position = Vector2(0, -NUMBER_HEIGHT)
		number.size = Vector2(SLOT_SIZE, NUMBER_HEIGHT)


## The icon takes the whole slot, without the margins that buttons with text need.
func _fill_with_icon(b: Button) -> void:
	for state in ["normal", "hover", "pressed", "disabled"]:
		var style: StyleBox = b.get_theme_stylebox(state).duplicate()
		style.set_content_margin_all(0)
		b.add_theme_stylebox_override(state, style)


func _process(_delta: float) -> void:
	for i in get_child_count():
		get_child(i).queue_redraw()


## Keys 1..9 and 0 press slots 1..10 (not while typing: the chat takes them first).
func handle_key(event: InputEvent) -> bool:
	if event is InputEventKey and event.pressed and not event.echo:
		var k: int = event.physical_keycode
		if k >= KEY_1 and k <= KEY_9:
			_press(k - KEY_1)
			return true
		if k == KEY_0:
			_press(9)
			return true
	return false


func _press(index: int) -> void:
	if index < _ids.size():
		cast_on_target.call(_ids[index])


func _refresh() -> void:
	_ids = spells.castable() if spells != null else ([] as Array[int])
	for i in get_child_count():
		var b: Button = get_child(i)
		if i < _ids.size():
			var info := SpellState.info(_ids[i])
			var path := "res://assets/icons/%s.png" % info.get("icon", "")
			b.icon = load(path) if ResourceLoader.exists(path) else null
			b.text = "" if b.icon != null else String(info.get("name", "?")).left(2)
			b.tooltip_text = "%s\n%s" % [info.get("name", ""), info.get("description", "")]
			if int(info.get("power_cost", 0)) > 0:
				b.tooltip_text += "\n" + tr("SPELL_COST").format({"cost": info["power_cost"]})
		else:
			b.icon = null
			b.text = ""
			b.tooltip_text = ""


func _draw_slot(b: Button, index: int) -> void:
	var font := b.get_theme_default_font()
	if spells == null or index >= _ids.size():
		return
	if b.is_hovered():  # the icon covers the border of the button
		b.draw_rect(Rect2(Vector2.ZERO, b.size), UiTheme.color("gold" if b.button_pressed else "panel_border_light"), false, 1.0)
	var left := spells.cooldown_left(_ids[index])
	if left > 0.0:
		b.draw_rect(Rect2(Vector2.ZERO, b.size), Color(0, 0, 0, 0.6))
		if left >= 1.0:
			b.draw_string(font, Vector2(0, b.size.y / 2 + 4), str(ceili(left)), HORIZONTAL_ALIGNMENT_CENTER, b.size.x, UiTheme.size("font"), Color.WHITE)
