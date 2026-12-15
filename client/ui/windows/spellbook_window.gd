class_name SpellbookWindow
extends GameWindow
## Spellbook (P): every known spell with its icon, name, level and
## description; passive ones are marked.

var spells: SpellState
var _list := UiKit.vbox(2)


func _init() -> void:
	super("SPELLBOOK_TITLE", Vector2(300, 260))
	name = "SpellbookWindow"


func setup(state: SpellState) -> void:
	spells = state
	state.spellbook_changed.connect(_rebuild)


func _ready() -> void:
	super()
	var scroll := ScrollContainer.new()
	scroll.custom_minimum_size = Vector2(300, 240)
	scroll.add_child(_list)
	body.add_child(scroll)


func _on_open() -> void:
	_rebuild()


func _rebuild() -> void:
	for child in _list.get_children():
		child.queue_free()
	if spells == null:
		return
	var ids := spells.known.duplicate()
	ids.sort_custom(func(a: int, b: int) -> bool: return SpellState.info(a).get("level", 0) < SpellState.info(b).get("level", 0))
	for id in ids:
		var info := SpellState.info(id)
		var row := UiKit.hbox()
		var icon := TextureRect.new()
		icon.custom_minimum_size = Vector2(32, 32)
		icon.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
		icon.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
		icon.size_flags_vertical = Control.SIZE_SHRINK_BEGIN  # the row is as high as its text
		var path := "res://assets/icons/%s.png" % info.get("icon", "")
		if ResourceLoader.exists(path):
			icon.texture = load(path)
		row.add_child(icon)
		var text := UiKit.dynamic_label()
		text.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		text.custom_minimum_size = Vector2(250, 0)
		text.text = "%s (%s)%s\n%s" % [info.get("name", str(id)), tr("SPELL_LEVEL").format({"level": int(info.get("level", 1))}),
			(" · " + tr("SPELL_PASSIVE")) if info.get("passive", false) else "", info.get("description", "")]
		row.add_child(text)
		_list.add_child(row)
