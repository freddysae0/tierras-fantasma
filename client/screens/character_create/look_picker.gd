class_name LookPicker
extends Control
## One thing of the look of a character (its hair, its beard…): what it is,
## which one of how many, and a gold arrow at each side.

const SIZE := Vector2(100, 42)
const RADIUS := 11.0


## A round arrow; [param way]: -1 the previous one, 1 the next one.
class Arrow:
	extends BaseButton

	var way := 1

	func _init(to: int, on_pressed: Callable) -> void:
		way = to
		focus_mode = Control.FOCUS_NONE
		size = Vector2.ONE * RADIUS * 2.0
		pressed.connect(on_pressed)
		for change in [mouse_entered, mouse_exited, button_down, button_up]:
			change.connect(queue_redraw)

	func _draw() -> void:
		var center := size / 2.0 + Vector2(0, 1 if get_draw_mode() == DRAW_PRESSED else 0)
		draw_circle(center, RADIUS, UiTheme.color("ink"), true, -1.0, true)
		draw_circle(center, RADIUS - 2.5, UiTheme.color("gold").lightened(0.35 if is_hovered() else 0.0), true, -1.0, true)
		draw_polyline([center + Vector2(-2 * way, -4.5), center + Vector2(2.5 * way, 0), center + Vector2(-2 * way, 4.5)], UiTheme.color("ink"), 3.0, true)


var slot := ""
var value: Label


func _init(slot_name: String, step: Callable) -> void:
	slot = slot_name
	name = slot_name.to_pascal_case()
	size = SIZE
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	var title := UiKit.label("CREATE_SLOT_" + slot_name.to_upper(), "Title")
	title.add_theme_color_override("font_color", UiTheme.on_paper("text_dim"))
	value = UiKit.dynamic_label("Value")
	value.add_theme_font_size_override("font_size", UiTheme.size("font_sign"))
	value.add_theme_color_override("font_color", UiTheme.color("ink"))
	for line: Label in [title, value]:
		line.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		line.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
		line.position = Vector2(RADIUS, 3 if line == title else 17)
		add_child(line)
	for way: int in [-1, 1]:
		var arrow := Arrow.new(way, step.bind(slot_name, way))
		arrow.name = "Next" if way > 0 else "Previous"
		arrow.position = Vector2(SIZE.x if way > 0 else 0.0, (SIZE.y - 4.0) / 2.0) - Vector2.ONE * RADIUS
		add_child(arrow)


## Until they have their font, the labels can be wider than their place.
func _ready() -> void:
	for line in find_children("*", "Label", false, false):
		line.size = Vector2(SIZE.x - RADIUS * 2.0, 17)


## Shows the option [param option] (from 0) of [param count].
func show_option(option: int, count: int) -> void:
	value.text = tr("CREATE_NO_BEARD") if slot == "beard" and option == 0 else "%d / %d" % [option + 1, count]
	for arrow: Arrow in find_children("*", "BaseButton", false, false):
		arrow.visible = count > 1  # nothing else to choose


func _draw() -> void:
	Ink.box(self, Rect2(0, 0, SIZE.x, SIZE.y - 4.0), UiTheme.color("vellum"), 10, 3.0)
