class_name ErrorText
extends VBoxContainer
## Red messages at the top centre for what the server refuses ("Estás
## demasiado lejos"), as WoW's error frame: they fade after a few seconds and
## the same message is not stacked twice.

const SECONDS := 3.0
const MAX_LINES := 3


func show_message(text_key: String, color_token: String = "error") -> void:
	for child in get_children():
		if child is Label and child.text == text_key:
			child.set_meta("age", 0.0)
			return
	var l := Label.new()
	l.text = text_key
	l.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	l.modulate = UiTheme.color(color_token)
	l.set_meta("age", 0.0)
	l.size_flags_horizontal = Control.SIZE_SHRINK_CENTER
	add_child(UiKit.backed(l))
	while get_child_count() > MAX_LINES:
		get_child(0).free()


func _process(delta: float) -> void:
	for child in get_children():
		var age: float = child.get_meta("age") + delta
		child.set_meta("age", age)
		child.modulate.a = clampf((SECONDS - age) / 0.5, 0.0, 1.0)
		if age >= SECONDS:
			child.queue_free()
