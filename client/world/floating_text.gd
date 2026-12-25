class_name FloatingText
extends Label
## Combat text that rises and fades over a unit (damage, misses).

const SECONDS := 1.2
const RISE := 24.0

const GROUP := "combat_texts"

## How far from its way the messages of the interface have pushed it, in
## pixels (NamePlacer). Below them it waits: it does not rise into them again.
var pushed := 0.0

var _age := 0.0


static func spawn(parent: Node, at: Vector2, text: String, color: Color, big: bool = false) -> FloatingText:
	var label := FloatingText.new()
	# The theme of the root does not go through a Node2D. Before the size is set:
	# the height of the text depends on its font.
	label.theme = parent.get_tree().root.theme
	label.auto_translate_mode = Node.AUTO_TRANSLATE_MODE_DISABLED
	label.text = text
	label.modulate = color
	label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	label.size = Vector2(80, 16)
	label.scale = WorldTilt.UPRIGHT
	label.position = at - Vector2(40, 0)
	label.z_index = 100
	label.material = DayNight.unlit()  # as readable by night as by day
	if big:
		var font := UiTheme.title_font()
		if font != null:
			label.add_theme_font_override("font", font)
		label.add_theme_font_size_override("font_size", UiTheme.size("font_title"))
	label.add_to_group(GROUP)
	parent.add_child(label)
	label._make_room()
	return label


## Several hits in a row: the previous texts move up, so each one can be read.
## They all rise at the same speed, so they stay apart.
func _make_room() -> void:
	var others: Array = get_parent().get_children().filter(func(n: Node) -> bool: return n is FloatingText and n != self)
	others.sort_custom(func(a: FloatingText, b: FloatingText) -> bool: return a.position.y > b.position.y)
	var placed: Array[FloatingText] = [self]
	for other: FloatingText in others:
		if other.pushed > 0.0:
			continue  # under the messages it cannot go up: NamePlacer puts it aside
		for below in placed:
			if other._box().intersects(below._box()):
				other.position.y = below.position.y - other._box().size.y - 1.0  # just touching, rounding makes them overlap
		placed.append(other)


func _box() -> Rect2:
	return Rect2(position, size * scale)


## What the text takes up, in the world: its box is wider.
func text_rect() -> Rect2:
	var wide := get_minimum_size()
	return Rect2(position + Vector2((size.x - wide.x) / 2.0, 0.0), wide * scale)


func _process(delta: float) -> void:
	_age += delta
	if pushed <= 0.0:
		position.y -= RISE * delta / SECONDS
	modulate.a = clampf(1.0 - _age / SECONDS, 0.0, 1.0)
	if _age >= SECONDS:
		queue_free()
