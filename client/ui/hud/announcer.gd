class_name Announcer
extends PanelContainer
## The big texts at the top centre, under the messages: the name of the zone
## we enter, a place discovered, a new level and what a boss says. One at a
## time, so none covers another; what a boss says goes first.

const WIDTH := 400
const TOP := 156  # under the messages (ErrorText)
const FADE_SECONDS := 0.4
const MAX_WAITING := 6
const BOSS_PANEL_ALPHA := 0.45  # there is a fight behind it: it must be seen through

## Nothing comes out while the loading screen covers the world.
var paused := false
var _waiting: Array[Dictionary] = []
var _now := {}  # the one on screen
var _age := 0.0
var _head := UiKit.dynamic_label("Head")
var _title := UiKit.dynamic_label("Title")
var _lines := UiKit.dynamic_label("Lines")


func _init() -> void:
	name = "Announcer"
	visible = false
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	set_anchors_preset(Control.PRESET_CENTER_TOP)
	grow_horizontal = Control.GROW_DIRECTION_BOTH
	offset_top = TOP
	add_theme_stylebox_override("panel", UiTheme.window_style())
	var box := UiKit.vbox(2)
	add_child(box)
	for l: Label in [_head, _title, _lines]:
		l.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		l.mouse_filter = Control.MOUSE_FILTER_IGNORE
		box.add_child(l)
	UiTheme.style_title(_title)


## [param what]: {kind, title, token, and optionally head, lines (Array of
## texts) and seconds}. One waiting of the same kind is replaced: only the last
## zone matters. [param urgent]: at once, ahead of the rest.
func announce(what: Dictionary, urgent: bool = false) -> void:
	_waiting = _waiting.filter(func(w: Dictionary) -> bool: return w["kind"] != what["kind"] or urgent)
	if urgent:
		if not _now.is_empty() and not _now.get("urgent", false):
			_waiting.push_front(_now)  # it comes back later
		what["urgent"] = true
		_show(what)
	else:
		_waiting.append(what)
		if _waiting.size() > MAX_WAITING:
			_waiting.pop_front()


## What it is showing now: {} if nothing.
func current() -> Dictionary:
	return _now


func _show(what: Dictionary) -> void:
	_now = what
	_age = 0.0
	_put(_head, what.get("head", ""))
	_put(_title, what["title"])
	_put(_lines, "\n".join(what.get("lines", [])))
	_title.modulate = UiTheme.color(what["token"])
	self_modulate.a = BOSS_PANEL_ALPHA if what["kind"] == "boss" else 1.0
	visible = true
	modulate.a = 0.0


## As wide as its text, up to WIDTH: from there on it takes more lines.
func _put(label: Label, text: String) -> void:
	label.visible = text != ""
	label.text = text
	var wide := label.get_theme_font("font").get_multiline_string_size(text, HORIZONTAL_ALIGNMENT_LEFT, -1, label.get_theme_font_size("font_size")).x
	label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART if wide > WIDTH else TextServer.AUTOWRAP_OFF
	label.custom_minimum_size.x = WIDTH if wide > WIDTH else 0.0


func _process(delta: float) -> void:
	if _now.is_empty():
		if not paused and not _waiting.is_empty():
			_show(_waiting.pop_front())
		return
	if paused:
		return
	_age += delta
	var seconds: float = _now.get("seconds", 3.5)
	modulate.a = clampf(minf(_age, seconds - _age) / FADE_SECONDS, 0.0, 1.0)
	if _age >= seconds:
		_now = {}
		visible = false
