class_name ActionBar
extends HBoxContainer
## The action bar: the castable spells in slots 1-0 (keys 1 to 0), with the
## key above, their icon and a tooltip with name, cost and description. Each
## slot is an eye: a spell that is not ready sleeps under its eyelids, which
## open little by little.

const SLOTS := 10
const ICON_SIZE := 32  # any other scale spoils them
const MARGIN := 4
const SLOT_SIZE := ICON_SIZE + MARGIN * 2
const CORNER := 11
## The blink of the global cooldown: only half closed, and without a number.
const BLINK := 0.6
const NUMBER_HEIGHT := 15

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
	add_theme_constant_override("separation", 3)
	for i in SLOTS:
		var b := Button.new()
		b.custom_minimum_size = Vector2(SLOT_SIZE, SLOT_SIZE)
		b.focus_mode = Control.FOCUS_NONE
		b.expand_icon = true
		b.texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS
		b.auto_translate_mode = Node.AUTO_TRANSLATE_MODE_DISABLED
		b.pressed.connect(_press.bind(i))
		b.draw.connect(_draw_slot.bind(b, i))
		var number := UiKit.dynamic_label("Number")
		number.text = str((i + 1) % 10)
		number.modulate = UiTheme.color("gold")
		UiKit.inked(number)
		number.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		number.mouse_filter = Control.MOUSE_FILTER_IGNORE
		add_child(b)
		_fill_with_icon(b)  # now that it has the theme
		b.add_child(number)
		number.position = Vector2(0, -NUMBER_HEIGHT)
		number.size = Vector2(SLOT_SIZE, NUMBER_HEIGHT)


## The icon keeps its own size, whatever margins the buttons with text need.
func _fill_with_icon(b: Button) -> void:
	for state in ["normal", "hover", "pressed", "disabled"]:
		var style: StyleBoxFlat = b.get_theme_stylebox(state).duplicate()
		style.set_content_margin_all(MARGIN)
		style.set_corner_radius_all(CORNER)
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
			var path := IconStore.path_of(info.get("icon", ""))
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
	var area := Rect2(Vector2.ZERO, b.size)
	var id := _ids[index]
	var closed := lid_closed(id)
	if closed > 0.0:
		Ink.eyelids(b, area.grow(-1.0), closed, CORNER)
	# The outline again, over the eyelids.
	b.draw_style_box(Ink.style(Color.TRANSPARENT, CORNER, UiTheme.size("ink")), area)
	if b.is_hovered():
		b.draw_style_box(_hover_style(b.button_pressed), area.grow(-1.0))
	var left := spells.own_cooldown_left(id)
	if left > 0.0:
		Ink.text(b, font, b.size / 2.0, str(ceili(left)), UiTheme.size("font_title"))


## 0 (awake) to 1 (sound asleep).
func lid_closed(spell_id: int) -> float:
	if spells.own_cooldown_left(spell_id) > 0.0:
		return Ink.lid_closed(spells.own_cooldown_ratio(spell_id))
	return spells.gcd_ratio() * BLINK


static func _hover_style(pressed: bool) -> StyleBoxFlat:
	var s: StyleBoxFlat = Ink.style(Color.TRANSPARENT, CORNER - 1.0, 1).duplicate()
	s.border_color = UiTheme.color("gold" if pressed else "vellum")
	return s
