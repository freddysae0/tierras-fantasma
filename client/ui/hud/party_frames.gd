class_name PartyFrames
extends VBoxContainer
## Our companions, under our own frame: name, level and class, and the health
## of the ones in sight (the server does not send it from further away). A
## click selects them; a right click opens the group window.

signal selected(guid: int)
signal window_requested

const WIDTH := 130
const HEALTH_HEIGHT := 6

var social: SocialController
var units: UnitState


func _init() -> void:
	name = "PartyFrames"
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_theme_constant_override("separation", 2)


func setup(controller: SocialController, unit_state: UnitState) -> void:
	social = controller
	units = unit_state
	controller.group_changed.connect(_rebuild)
	units.unit_changed.connect(func(guid: int) -> void:
		var frame := get_node_or_null("Member_%d" % guid)
		if frame != null:
			(frame.find_child("Health", true, false) as Control).queue_redraw())
	_rebuild()


func _rebuild() -> void:
	for child in get_children():
		child.free()
	for m in social.companions():
		add_child(_frame(m))


func _frame(m: Dictionary) -> Control:
	var frame := PanelContainer.new()
	frame.name = "Member_%d" % m["guid"]
	frame.custom_minimum_size.x = WIDTH
	frame.add_theme_stylebox_override("panel", UiTheme.panel_style())
	frame.gui_input.connect(func(event: InputEvent) -> void:
		if event is InputEventMouseButton and event.pressed:
			if event.button_index == MOUSE_BUTTON_LEFT:
				selected.emit(m["guid"])
			elif event.button_index == MOUSE_BUTTON_RIGHT:
				window_requested.emit()
			frame.accept_event())
	var box := UiKit.vbox(1)
	box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	frame.add_child(box)
	var text := UiKit.dynamic_label("Name")
	text.text = "%s%s %d" % ["> " if social.is_leader(m["guid"]) else "", m["name"], m["level"]]
	text.tooltip_text = GameData.klass(m["class_id"]).get("name", "")
	text.modulate = UiTheme.color("text" if m["online"] == 1 else "text_disabled")
	box.add_child(text)
	var bar := Control.new()
	bar.name = "Health"
	bar.custom_minimum_size = Vector2(WIDTH - 10, HEALTH_HEIGHT)
	bar.mouse_filter = Control.MOUSE_FILTER_IGNORE
	bar.draw.connect(func() -> void:
		var area := Rect2(Vector2.ZERO, bar.size)
		var ratio := health_of(m["guid"])
		bar.draw_rect(area, UiTheme.color("health_bg" if ratio >= 0.0 else "power_bg"))
		if ratio > 0.0:
			bar.draw_rect(Rect2(Vector2.ZERO, Vector2(area.size.x * ratio, area.size.y)), UiTheme.color("health"))
		bar.draw_rect(area, UiTheme.color("panel_border"), false, 1.0))
	box.add_child(bar)
	return frame


## 0 to 1; -1 if it is too far to know.
func health_of(guid: int) -> float:
	var u := units.unit(guid)
	return -1.0 if u.is_empty() else clampf(float(u["health"]) / maxi(1, u["health_max"]), 0.0, 1.0)
