extends RefCounted
## Looks at every text on screen and says which ones break Q2 of
## docs/proceso/criterio-de-calidad.md: cut, off screen, overlapping, in
## English or showing their key. Used by AutoPlayer. Never exported.
## It helps to look at the captures; it does not replace looking at them.

const KEY_PATTERN := "\\b[A-Z][A-Z0-9]*(_[A-Z0-9]+)+\\b|\\b[a-z]+(\\.[a-z_]+){2,}\\b"  # LOGIN_SUBMIT, gossip.option.vendor
const PLACEHOLDER_PATTERN := "\\{[a-z_]+\\}"
## Words that give away an English text (and Godot's names for the keys).
const ENGLISH_PATTERN := "(?i)\\b(the|you|your|with|not found|cancel|close|accept|please|confirm|escape|space|shift|enter|up|down|left|right|unknown|level|quest|health|attack|error:)\\b"


## [{kind, text, where}] for the visible texts under [param root].
static func audit(root: Window) -> Array:
	var found := []
	var texts := []  # [control, text, rect, group]
	_collect(root, texts)
	var screen := root.get_visible_rect()
	var regexes := {"raw_key": RegEx.create_from_string(KEY_PATTERN),
		"placeholder": RegEx.create_from_string(PLACEHOLDER_PATTERN), "english": RegEx.create_from_string(ENGLISH_PATTERN)}
	for entry in texts:
		var control: Control = entry[0]
		var text: String = entry[1]
		var rect: Rect2 = entry[2]
		for kind in regexes:
			if regexes[kind].search(text) != null:
				found.append(_problem(kind, control, text))
		if has_missing_glyph(control, text):
			found.append(_problem("no_glyph", control, text))
		if is_cut(control, text):
			found.append(_problem("cut", control, text))
		if control.get_viewport() == root and not control is FloatingText and not screen.grow(1.0).encloses(rect) and not _scrolls(control):
			found.append(_problem("off_screen", control, text))
		var panel := _panel_of(control)
		if panel != null and not panel.get_global_rect().grow(1.0).encloses(rect) and not _scrolls(control):
			found.append(_problem("out_of_its_panel", control, text))
	var seen := texts.map(func(entry: Array) -> Rect2: return _in_sight(entry[0], entry[2]).grow(-1.0))
	for i in texts.size():
		for j in range(i + 1, texts.size()):
			if _can_overlap(texts[i], texts[j]) and seen[i].size.x > 0.0 and seen[i].size.y > 0.0 and seen[j].size.x > 0.0 and seen[j].size.y > 0.0 \
					and seen[i].intersects(seen[j]):
				found.append(_problem("overlap", texts[i][0], "%s <> %s" % [texts[i][1], texts[j][1]]))
	return found


## The part that a list with a scroll bar lets us see: what has gone past its
## edge covers nothing.
static func _in_sight(control: Control, rect: Rect2) -> Rect2:
	var node := control.get_parent()
	while node is Control:
		if node is ScrollContainer:
			rect = rect.intersection(node.get_global_transform_with_canvas() * Rect2(Vector2.ZERO, node.size))
		node = node.get_parent()
	return rect


## Those of the same place, or a message and a text of the world under it.
static func _can_overlap(one: Array, other: Array) -> bool:
	if one[0] is FloatingText != (other[0] is FloatingText):
		return one[0].get_parent() is ErrorText or other[0].get_parent() is ErrorText
	return one[3] == other[3]


## A character that no font of the control can draw: a box on screen.
static func has_missing_glyph(control: Control, text: String) -> bool:
	var font := control.get_theme_font("normal_font" if control is RichTextLabel else "font")
	for i in text.length():
		var code := text.unicode_at(i)
		if code > 32 and not font.has_char(code):
			return true
	return false


## The text does not fit in its control.
static func is_cut(control: Control, text: String) -> bool:
	if control is Label:
		if control.get_visible_line_count() < control.get_line_count():
			return true
		return (control.clip_text or control.text_overrun_behavior != TextServer.OVERRUN_NO_TRIMMING) \
			and control.autowrap_mode == TextServer.AUTOWRAP_OFF and _text_size(control, text).x > control.size.x + 1.0
	if control is Button:
		return _text_size(control, text).x > control.size.x + 1.0 and control.autowrap_mode == TextServer.AUTOWRAP_OFF
	if control is LineEdit and control.text.is_empty():  # its placeholder
		return _text_size(control, text).x > control.size.x
	return false


static func _collect(node: Node, texts: Array) -> void:
	if node is CanvasItem and not node.is_visible_in_tree():
		return
	if node is Window and not node.visible:
		return
	if node is CanvasItem and node.modulate.a < 0.1:
		return
	if node is Control and not (node.name == "DebugOverlay"):
		var text := _shown_text(node)
		if text.strip_edges() != "" and not _is_world_name(node):
			texts.append([node, text, _text_rect(node, text), _group_of(node)])
	for child in node.get_children():
		_collect(child, texts)


## What the player reads (already translated).
static func _shown_text(control: Control) -> String:
	var text := ""
	if control is Label or control is Button:
		text = control.text
	elif control is RichTextLabel:
		return control.get_parsed_text()
	elif control is LineEdit:
		text = control.placeholder_text if control.text.is_empty() else ""  # what the player types is theirs
	return control.atr(text) if text != "" else ""


static func _text_size(control: Control, text: String) -> Vector2:
	var font := control.get_theme_font("font")
	return font.get_multiline_string_size(text, HORIZONTAL_ALIGNMENT_LEFT, -1, control.get_theme_font_size("font_size"))


## Where its letters are, on screen: the box of a control can be bigger, and
## the world has its own coordinates.
static func _text_rect(control: Control, text: String) -> Rect2:
	var rect := Rect2(Vector2.ZERO, control.size)
	if control is Label and control.autowrap_mode == TextServer.AUTOWRAP_OFF:
		var size := _text_size(control, text)
		match control.horizontal_alignment:
			HORIZONTAL_ALIGNMENT_CENTER: rect.position.x += (rect.size.x - size.x) / 2.0
			HORIZONTAL_ALIGNMENT_RIGHT: rect.position.x += rect.size.x - size.x
		rect.size.x = size.x
		var spare := rect.size.y - control.get_minimum_size().y
		match control.vertical_alignment:
			VERTICAL_ALIGNMENT_CENTER: rect.position.y += spare / 2.0
			VERTICAL_ALIGNMENT_BOTTOM: rect.position.y += spare
		rect.size.y -= spare
	return control.get_global_transform_with_canvas() * rect


## Texts only overlap with those of their own window (a window covers the HUD).
static func _group_of(control: Control) -> Node:
	var node: Node = control
	while node != null:
		if node is GameWindow or node is Window or node.name == "Menu" or node.name == "DeathPanel":
			return node
		node = node.get_parent()
	return null


static func _panel_of(control: Control) -> Control:
	var node := control.get_parent()
	while node is Control:
		if node is PanelContainer:
			return node
		node = node.get_parent()
	return null


static func _scrolls(control: Control) -> bool:
	var node := control.get_parent()
	while node != null:
		if node is ScrollContainer:
			return true
		node = node.get_parent()
	return control is RichTextLabel


## Names over the characters: they move, and the world already avoids overlaps.
static func _is_world_name(control: Control) -> bool:
	var parent := control.get_parent()
	return parent is EntityView or (parent != null and parent.get_parent() is EntityView)


static func _problem(kind: String, control: Control, text: String) -> Dictionary:
	return {"kind": kind, "text": text.left(160), "where": str(control.get_path())}
