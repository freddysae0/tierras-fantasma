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


func _overlaps() -> Array:
	return UiAuditScript.audit(get_tree().root).filter(func(f: Dictionary) -> bool: return f["kind"] == "overlap").map(func(f: Dictionary) -> String: return f["text"]) \
		.filter(func(t: String) -> bool: return t.begins_with("12 <> ") or t.ends_with(" <> 12"))  # not those of GUT


func test_what_a_list_has_scrolled_away_covers_nothing() -> void:
	var scroll := ScrollContainer.new()
	scroll.size = Vector2(200, 60)
	var rows := VBoxContainer.new()
	scroll.add_child(rows)
	for i in 12:
		rows.add_child(_label("Fila %d" % i))
	add_child_autofree(scroll)
	var under := _label("Debajo")
	under.position = Vector2(0, 64)
	add_child_autofree(under)
	await wait_process_frames(2)
	var covers := func() -> bool: return UiAuditScript.audit(get_tree().root).any(func(f: Dictionary) -> bool: return f["kind"] == "overlap" and f["text"].ends_with(" <> Debajo"))
	assert_false(covers.call(), "the rows under the edge are not seen")
	under.position = Vector2(0, 5)
	assert_true(covers.call(), "those in sight do count")


## S66: the box of a floating text is taller than its letters.
func test_floating_texts_overlap_only_if_their_letters_do() -> void:
	var world := Node2D.new()
	add_child_autofree(world)
	var lower := FloatingText.spawn(world, Vector2(300, 300), "12", Color.WHITE)
	var upper := FloatingText.spawn(world, Vector2(300, 300), "7", Color.WHITE)
	for text: FloatingText in [lower, upper]:
		text.set_process(false)
	upper.position.y = lower.position.y - 16.5 * lower.scale.y  # they stand up (WorldTilt)
	assert_gt(lower.size.y, 16.5, "its box does touch the other")
	assert_eq(_overlaps(), [])
	upper.position.y = lower.position.y - 9.0 * lower.scale.y
	assert_eq(_overlaps(), ["12 <> 7"])


## S61 and S66: the messages are over the world, which has its own coordinates.
func test_a_message_over_a_floating_text_is_seen() -> void:
	var world := Node2D.new()
	world.position = Vector2(-9000, -9000)  # where the camera is
	add_child_autofree(world)
	var text := FloatingText.spawn(world, Vector2(9300, 9300), "12", Color.WHITE)
	text.set_process(false)
	var errors := ErrorText.new()
	add_child_autofree(errors)
	errors.show_message("Aviso")
	await wait_process_frames(2)
	errors.global_position = Vector2(300, 200)
	assert_eq(_overlaps(), [])
	errors.global_position = Vector2(300, 300) - errors.size / 2.0
	assert_eq(_overlaps().size(), 1)


func test_the_auto_player_loads() -> void:
	var script: GDScript = load("res://dev/auto_player.gd")
	assert_true(script != null and script.can_instantiate(), "--play would leave the game waiting at the login")
