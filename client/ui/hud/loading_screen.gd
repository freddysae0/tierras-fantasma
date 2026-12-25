class_name LoadingScreen
extends ColorRect
## Covers the world while the land of a new map arrives: the name of the place,
## a sentence of this world and how much there is of it. The Esc menu stays
## over it, so nobody is ever trapped.

## Sentences of the world: LOADING_LORE_1 to this number, in the texts.
const SENTENCES := 10
## From here on, it says that the server is the one taking long.
const SLOW_SECONDS := 8.0
## At least this long, so the name can be read and it does not blink.
static var min_seconds := 0.6

signal finished

var active := false
## 0 to 1: how much of the land around is ready.
var progress := 0.0
var _seconds := 0.0
var _place := UiKit.dynamic_label("Place")
var _sentence := UiKit.dynamic_label("Sentence")
var _state := UiKit.label("WORLD_LOADING", "State")
var _bar := Control.new()


func _init() -> void:
	name = "LoadingScreen"
	color = UiTheme.color("window")
	visible = false
	set_anchors_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_STOP
	var centre := CenterContainer.new()
	centre.set_anchors_preset(Control.PRESET_FULL_RECT)
	centre.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(centre)
	var box := UiKit.vbox(12)
	centre.add_child(box)
	UiTheme.style_title(_place)
	_place.modulate = UiTheme.color("gold")
	_sentence.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_sentence.custom_minimum_size.x = 420
	_state.modulate = UiTheme.color("text_dim")
	_bar.custom_minimum_size = Vector2(420, 8)
	_bar.draw.connect(_draw_bar)
	for l: Label in [_place, _sentence, _state]:
		l.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	for node: Control in [_place, _sentence, _bar, _state]:
		box.add_child(node)


## Shows it. [param place]: where we are going, "" if we do not know yet.
func begin(place: String) -> void:
	active = true
	visible = true
	_seconds = 0.0
	progress = 0.0
	set_place(place)
	_sentence.text = tr("LOADING_LORE_%d" % (randi() % SENTENCES + 1))


func set_place(place: String) -> void:
	_place.text = place
	_place.visible = place != ""


func place() -> String:
	return _place.text


## Every frame, with whether the land under our feet is ready.
func update(ready_now: bool, part: float, delta: float) -> void:
	if not active:
		return
	_seconds += delta
	progress = maxf(progress, part)
	_state.text = "LOADING_WAITING" if _seconds >= SLOW_SECONDS else "WORLD_LOADING"
	_bar.queue_redraw()
	if ready_now and _seconds >= min_seconds:
		active = false
		visible = false
		finished.emit()


func _draw_bar() -> void:
	_bar.draw_rect(Rect2(Vector2.ZERO, _bar.size), UiTheme.color("power_bg"))
	_bar.draw_rect(Rect2(Vector2.ZERO, Vector2(_bar.size.x * progress, _bar.size.y)), UiTheme.color("gold").darkened(0.2))
	_bar.draw_rect(Rect2(Vector2.ZERO, _bar.size), UiTheme.color("panel_border"), false, 1.0)
