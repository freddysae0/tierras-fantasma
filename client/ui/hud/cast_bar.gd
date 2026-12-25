class_name CastBar
extends Control
## Our casting bar: fills while a spell with a cast time is being cast.

var spells: SpellState
var _label := UiKit.dynamic_label("Spell")


func setup(state: SpellState) -> void:
	spells = state
	state.cast_started.connect(func(spell_id: int, _ms: int) -> void:
		_label.text = SpellState.info(spell_id).get("name", "")
		visible = true)
	state.cast_ended.connect(func(_id: int, _ok: bool) -> void: visible = false)


func _ready() -> void:
	visible = false
	custom_minimum_size = Vector2(200, 16)
	_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_label.size = Vector2(200, 16)
	_label.position = Vector2.ZERO
	UiKit.inked(_label)
	add_child(_label)


func _process(_delta: float) -> void:
	if visible:
		queue_redraw()


func _draw() -> void:
	if spells == null:
		return
	draw_bar(self, spells.cast_progress())


## The same bar for anyone who casts.
static func draw_bar(bar: Control, progress: float, token: String = "gold") -> void:
	Ink.bar(bar, Rect2(Vector2.ZERO, bar.size), progress, UiTheme.color(token), UiTheme.color("bar_back"))
