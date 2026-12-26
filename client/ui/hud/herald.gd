class_name Herald
extends Control
## The rabbit that brings the messages: it drops in behind the first sign when
## there is something to say and goes back up when there is not.

const SIZE := Vector2(54, 49)
const HIDDEN_Y := -110.0
const SECONDS := 0.22
## It stands to the right of the middle: the target's frame is on the left.
const MIN_X := 24.0

var errors: ErrorText
var angry := false
var _rabbit := TextureRect.new()
## They hold the sign: whoever adds us puts them over it.
var paws := Control.new()
var _out := false
var _tween: Tween


func setup(messages: ErrorText) -> void:
	errors = messages
	errors.shown.connect(_on_shown)


func _init() -> void:
	name = "Herald"
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	_rabbit.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_rabbit.texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS
	_rabbit.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	_rabbit.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	_rabbit.size = SIZE
	paws.mouse_filter = Control.MOUSE_FILTER_IGNORE
	paws.draw.connect(func() -> void:
		for x: float in [6.0, SIZE.x - 18.0]:
			Ink.box(paws, Rect2(x, SIZE.y - 10.0, 12, 11), UiTheme.color("rabbit"), 5, 0.0))


func _ready() -> void:
	add_child(_rabbit)
	_rabbit.position.y = HIDDEN_Y


func is_out() -> bool:
	return _out


func _on_shown(token: String, width: float) -> void:
	angry = token == "error"
	_rabbit.texture = Ink.art("rabbit_mad" if angry else "rabbit_glad")
	_rabbit.position.x = maxf(MIN_X, width / 2.0 - SIZE.x - 6.0)
	_move(true)


func _process(_delta: float) -> void:
	paws.position = position + _rabbit.position
	if _out and errors.get_child_count() == 0:
		_move(false)


func _move(out: bool) -> void:
	if out == _out:
		return
	_out = out
	if _tween != null:
		_tween.kill()
	_tween = create_tween()
	_tween.set_trans(Tween.TRANS_BACK).set_ease(Tween.EASE_OUT if out else Tween.EASE_IN)
	_tween.tween_property(_rabbit, "position:y", 0.0 if out else HIDDEN_Y, SECONDS)
