class_name ClassSlot
extends BaseButton
## A class to choose: its picture and its name. The chosen one stands out of
## the bar, in gold; one that the race cannot be sleeps with its eye shut.

const SIZE := Vector2(58, 62)
const BOX := Rect2(8, 8, 42, 38)
const RISE := 7.0
const CORNER := 11.0
const PICTURE := 27.0
## More than closed: the lower eyelid stays under the upper one, with a single line.
const ASLEEP := 1.36

var _picture: Texture2D
var _label := Label.new()


func _init(entry: Dictionary, on_pressed: Callable) -> void:
	name = "Class" + String(entry["code"]).capitalize()
	toggle_mode = true
	focus_mode = Control.FOCUS_NONE
	custom_minimum_size = SIZE
	texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS
	_picture = Ink.art("class_" + entry["code"])
	pressed.connect(on_pressed)
	_label.auto_translate_mode = Node.AUTO_TRANSLATE_MODE_DISABLED
	_label.text = entry["name"]
	_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_label.position = Vector2(0, 47)
	add_child(UiKit.inked(_label))
	for change in [mouse_entered, mouse_exited, button_down, button_up]:
		change.connect(queue_redraw)


## Until it has its font, a label can be wider than its place.
func _ready() -> void:
	_label.size = Vector2(SIZE.x, 14)


func _draw() -> void:
	var box := BOX.grow_side(SIDE_TOP, RISE if button_pressed else 3.0 if is_hovered() and not disabled else 0.0)
	UiKit.color_text(_label, UiTheme.color("text_dim" if disabled else "gold" if button_pressed else "text"))
	Ink.box(self, box, UiTheme.color("gold" if button_pressed else "paper_field"), CORNER, 0.0)
	if disabled:
		Ink.eyelids(self, box.grow(-1.0), ASLEEP, CORNER - 1.0)
		draw_style_box(Ink.style(Color.TRANSPARENT, CORNER, UiTheme.size("ink")), box)
	elif _picture != null:
		draw_texture_rect(_picture, Rect2(box.get_center() - Vector2.ONE * PICTURE / 2.0, Vector2.ONE * PICTURE), false)
