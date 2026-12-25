class_name UnitCastBar
extends Control
## What a unit is casting (our target, a boss): the name of the spell over a
## bar that fills. Hidden while it casts nothing.

var spells: SpellState
var guid := 0
var _label := UiKit.dynamic_label("Spell")


func _init(wide: float = 120.0) -> void:
	name = "UnitCastBar"
	visible = false
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	custom_minimum_size = Vector2(wide, 14)
	size = custom_minimum_size
	_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_label.position = Vector2(0, -1)
	_label.size = Vector2(wide, 14)
	_label.clip_text = true
	UiKit.inked(_label)
	add_child(_label)


func follow(state: SpellState, unit_guid: int) -> void:
	spells = state
	guid = unit_guid
	refresh()


## Called every frame by whoever has it: hidden controls do not process.
func refresh() -> void:
	var cast := spells.cast_of(guid) if spells != null and guid != 0 else {}
	visible = not cast.is_empty()
	if visible:
		var spell_name: String = SpellState.info(cast["spell_id"]).get("name", "")
		_label.text = UiKit.shortened(spell_name if spell_name != "" else tr("CAST_UNKNOWN"), get_theme_default_font(), size.x - 4)
		queue_redraw()


func _draw() -> void:
	CastBar.draw_bar(self, SpellState.progress_of(spells.cast_of(guid)), "error")
