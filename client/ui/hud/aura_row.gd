class_name AuraRow
extends HBoxContainer
## Aura icons of a unit (under its frame): buffs, then debuffs with a red
## border; right click cancels one of ours if it can be cancelled (flag 2).

const ICON := 20

var spells: SpellState
var guid := 0


func setup(state: SpellState, unit_guid: int) -> void:
	spells = state
	guid = unit_guid
	if not state.auras_changed.is_connected(_on_changed):
		state.auras_changed.connect(_on_changed)
	_rebuild()


func _on_changed(unit_guid: int) -> void:
	if unit_guid == guid:
		_rebuild()


func _rebuild() -> void:
	for child in get_children():
		child.queue_free()
	if spells == null or guid == 0:
		return
	var list := spells.auras_of(guid)
	list.sort_custom(func(a: Dictionary, b: Dictionary) -> bool: return (a["flags"] & 1) < (b["flags"] & 1))
	for a in list:
		var info := SpellState.info(a["spell_id"])
		var icon := TextureRect.new()
		icon.custom_minimum_size = Vector2(ICON, ICON)
		icon.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
		icon.texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS
		icon.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
		var path := IconStore.path_of(info.get("icon", ""))
		if ResourceLoader.exists(path):
			icon.texture = load(path)
		icon.tooltip_text = "%s\n%s" % [info.get("name", str(a["spell_id"])), info.get("description", "")]
		icon.modulate = Color(1, 0.6, 0.6) if a["flags"] & 1 else Color.WHITE
		var spell_id: int = a["spell_id"]
		var cancellable: bool = a["flags"] & 2 != 0 and guid == spells.my_guid
		icon.gui_input.connect(func(e: InputEvent) -> void:
			if cancellable and e is InputEventMouseButton and e.pressed and e.button_index == MOUSE_BUTTON_RIGHT:
				spells.cancel_aura(spell_id))
		add_child(icon)
