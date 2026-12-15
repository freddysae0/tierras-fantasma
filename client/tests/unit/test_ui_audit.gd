extends GutTest
## The text checks of the quality loop (dev/ui_audit.gd, Q2).

const UiAuditScript := preload("res://dev/ui_audit.gd")


func _kinds_for(control: Control) -> Array:
	add_child_autofree(control)
	await wait_process_frames(2)
	var kinds := []
	for found in UiAuditScript.audit(get_tree().root):
		if found["where"] == str(control.get_path()):
			kinds.append(found["kind"])
	return kinds


func _label(text: String) -> Label:
	var l := Label.new()
	l.auto_translate_mode = Node.AUTO_TRANSLATE_MODE_DISABLED
	l.text = text
	l.position = Vector2(300, 480)
	return l


func test_a_good_text_has_no_problems() -> void:
	assert_eq(await _kinds_for(_label("Entrar al mundo")), [])


func test_a_key_without_translation() -> void:
	assert_has(await _kinds_for(_label("LOGIN_SUBMIT")), "raw_key")


func test_a_dotted_key_without_translation() -> void:
	assert_has(await _kinds_for(_label("gossip.greeting.default")), "raw_key")
	assert_does_not_have(await _kinds_for(_label("Fin... y sigue.")), "raw_key")


func test_a_character_the_font_cannot_draw() -> void:
	var l := _label("Nivel 1 \u0001")
	l.add_theme_font_override("font", FontFile.new())
	assert_has(await _kinds_for(l), "no_glyph")


func test_an_unfilled_placeholder() -> void:
	assert_has(await _kinds_for(_label("Hola, {name}")), "placeholder")


func test_an_english_text() -> void:
	assert_has(await _kinds_for(_label("Please confirm")), "english")


func test_a_text_out_of_the_screen() -> void:
	var l := _label("Se sale por la derecha")
	l.position = Vector2(get_tree().root.get_visible_rect().size.x - 20, 480)
	assert_has(await _kinds_for(l), "off_screen")


func test_a_cut_text() -> void:
	var l := _label("Un texto que no cabe en tan poco sitio")
	l.clip_text = true
	add_child_autofree(l)
	l.size = Vector2(40, 16)  # once in the tree: before, the size grows to fit the text
	assert_true(UiAuditScript.is_cut(l, l.text))


func test_two_texts_on_top_of_each_other() -> void:
	var under := _label("Debajo")
	add_child_autofree(_label("Encima"))  # the first of the two is the one reported
	add_child_autofree(under)
	await wait_process_frames(2)
	var overlaps := UiAuditScript.audit(get_tree().root).filter(func(f: Dictionary) -> bool: return f["text"] == "Encima <> Debajo")
	assert_eq(overlaps.size(), 1)


func test_the_auto_player_loads() -> void:
	var script: GDScript = load("res://dev/auto_player.gd")
	assert_true(script != null and script.can_instantiate(), "--play would leave the game waiting at the login")
