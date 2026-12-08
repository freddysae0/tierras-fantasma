class_name FloatingText
extends Label
## Combat text that rises and fades over a unit (damage, misses).

const SECONDS := 1.2
const RISE := 24.0

var _age := 0.0


static func spawn(parent: Node, at: Vector2, text: String, color: Color, big: bool = false) -> FloatingText:
	var label := FloatingText.new()
	label.auto_translate_mode = Node.AUTO_TRANSLATE_MODE_DISABLED
	label.text = text
	label.modulate = color
	label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	label.size = Vector2(80, 16)
	label.position = at - Vector2(40, 0)
	label.z_index = 100
	if big:
		var font := UiTheme.title_font()
		if font != null:
			label.add_theme_font_override("font", font)
		label.add_theme_font_size_override("font_size", UiTheme.size("font_title"))
	parent.add_child(label)
	return label


func _process(delta: float) -> void:
	_age += delta
	position.y -= RISE * delta / SECONDS
	modulate.a = clampf(1.0 - _age / SECONDS, 0.0, 1.0)
	if _age >= SECONDS:
		queue_free()
