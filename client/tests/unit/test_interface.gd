extends GutTest
## Q2: the interface is readable (calidad-del-juego.md, S7 to S11).

const WorldSession := preload("res://tests/support/world_session.gd")
const UiAudit := preload("res://dev/ui_audit.gd")
const MockServer := preload("res://dev/mock_server.gd")
const SCREEN := Rect2(0, 0, 960, 540)
const LONG_NAME := "Gonzalo el de las Postas"

var session: RefCounted
var screen: Node
var hud: Hud


func before_each() -> void:
	get_tree().root.size = Vector2i(SCREEN.size)  # without a window it is square
	session = WorldSession.new(self)
	screen = await session.start()
	hud = screen.hud


func after_each() -> void:
	Game.debug_overlay.visible = false
	session.stop()


func _frames(count: int = 3) -> void:
	for i in count:
		await get_tree().process_frame


func _server_json(file: String) -> Dictionary:
	var path := ProjectSettings.globalize_path("res://").path_join("../server/data/s08_creatures").path_join(file).simplify_path()
	return JSON.parse_string(FileAccess.get_file_as_string(path))


## Global rectangle of the text of a label, not of its whole box.
func _text_rect(label: Label) -> Rect2:
	return UiAudit._text_rect(label, label.text)


# --- S7: one theme ---------------------------------------------------------------

func test_the_hud_and_its_windows_use_the_game_theme() -> void:
	var theme := get_tree().root.theme
	var dialog := AcceptDialog.new()  # the questions appear later
	hud.add_child(dialog)
	var checked := 0
	for node in hud.find_children("*", "Label", true, false) + hud.find_children("*", "Button", true, false):
		if node.has_theme_font_override("font"):
			continue
		checked += 1
		if node.get_theme_font("font") != theme.default_font:
			fail_test("%s does not have the font of the game" % node.get_path())
			return
	assert_gt(checked, 50)
	assert_eq(hud.options_window.get_theme_stylebox("panel").border_color, UiTheme.color("ink"))
	for node in Game.debug_overlay.find_children("*", "Label", true, false):
		assert_eq(node.get_theme_font("font"), theme.default_font, "F3")


# --- S8: windows -------------------------------------------------------------------

func test_every_window_fits_on_the_screen_even_full_of_text() -> void:
	for window in hud.get_children().filter(func(n: Node) -> bool: return n is GameWindow):
		window.open()
		for i in 60:
			window.body.add_child(UiKit.dynamic_button("Una mercancía con un nombre largo · 12\ue001 40\ue002", Callable(self, "_frames")))
		await _frames()
		assert_true(SCREEN.encloses(window.get_global_rect()), "%s: %s" % [window.name, window.get_global_rect()])
		var home: float = window._home_x(960.0) + window.size.x / 2.0  # the sack and the sheet leave room for each other
		assert_almost_eq(window.get_global_rect().get_center().x, home, 1.0, "%s is in its place" % window.name)
		if window != hud.bags_window:  # a drawing
			assert_eq(window.get_theme_stylebox("panel").bg_color.a, 1.0, "%s hides what is under it" % window.name)
		window.visible = false


func test_a_window_with_little_text_does_not_need_to_scroll() -> void:
	hud.options_window.open()
	hud.gossip_window._show({"npc_guid": 5, "text_key": "gossip.greeting.default", "options": []})
	await _frames()
	for window in [hud.options_window, hud.gossip_window]:
		assert_true(SCREEN.encloses(window.get_global_rect()), "%s: %s" % [window.name, window.get_global_rect()])
	var text: Label = hud.gossip_window._text
	assert_true(hud.gossip_window.get_global_rect().encloses(text.get_global_rect()), "all the text shows")


## The bar took room from the text, the text grew, the bar went away… and the
## game closed without drawing another frame.
func test_a_text_that_wraps_does_not_make_the_window_dance() -> void:
	var window := GameWindow.new("DUNGEON_TITLE", Vector2(330, 120))
	hud.add_child(window)
	for lines in range(1, 40):
		var text := UiKit.dynamic_label()
		text.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		text.text = "Bajo la abadía hay una cripta que el mar llena cada noche. ".repeat(lines % 5 + 1)
		window.body.add_child(text)
	window.open()
	var sizes := {}
	for i in 10:
		await get_tree().process_frame
		if i >= 5:
			sizes[window.size] = true
	assert_eq(sizes.size(), 1)
	window.queue_free()


func test_a_dragged_window_stays_on_the_screen() -> void:
	hud.bags_window.open()
	await _frames()
	var press := InputEventMouseButton.new()
	press.button_index = MOUSE_BUTTON_LEFT
	press.pressed = true
	hud.bags_window._on_bar_input(press)
	var move := InputEventMouseMotion.new()
	move.relative = Vector2(3000, 3000)
	hud.bags_window._on_bar_input(move)
	assert_true(SCREEN.encloses(hud.bags_window.get_global_rect()))
	GameWindow._positions.clear()


func test_the_menu_is_centred() -> void:
	hud.menu.visible = true
	await _frames()
	assert_almost_eq(hud.menu.get_global_rect().get_center().distance_to(SCREEN.get_center()), 0.0, 1.0)
	assert_eq(hud.menu.get_theme_stylebox("panel").bg_color.a, 1.0)


func test_choosing_an_option_closes_the_conversation() -> void:
	for action in [Opcodes.GossipAction.GOSSIP_ACTION_OPEN_VENDOR, Opcodes.GossipAction.GOSSIP_ACTION_OPEN_TRAINER,
			Opcodes.GossipAction.GOSSIP_ACTION_OPEN_FLIGHT_MASTER]:
		session.receive(Opcodes.SMSG_GOSSIP_MENU, {"npc_guid": 5, "text_key": "gossip.greeting.default",
			"options": [{"index": 0, "action": action, "text_key": "gossip.option.vendor"}]})
		assert_true(hud.gossip_window.visible)
		hud.gossip_window._options.get_children().back().pressed.emit()
		assert_false(hud.gossip_window.visible)


# --- S9: nothing over anything else ---------------------------------------------------

func _add_unit(guid: int, unit_name: String) -> void:
	var fields := WorldSession.creature(guid, 0, 10.0, 10.0)
	fields["name"] = unit_name
	screen.units.add_unit(fields)


func test_names_fit_in_their_frame_and_do_not_touch_the_health() -> void:
	_add_unit(1, LONG_NAME)
	_add_unit(50, LONG_NAME)
	hud.set_target(50)
	hud.set_in_combat(true)
	await _frames()
	for frame in [hud.player_frame, hud.target_frame]:
		var title := _text_rect(frame._name)
		var health := _text_rect(frame._health_text)
		assert_true(frame.get_global_rect().encloses(title), "%s: %s in %s" % [frame.name, title, frame.get_global_rect()])
		assert_true(frame.get_global_rect().encloses(health))
		assert_false(title.intersects(health), "%s: %s and %s" % [frame.name, title, health])
	assert_false(hud.player_frame.get_global_rect().intersects(hud.target_frame.get_global_rect()))
	var combat := _text_rect(hud._combat)
	assert_false(combat.intersects(hud.player_frame.get_global_rect()), "En combate")
	for row in [hud.player_auras, hud.target_auras]:
		assert_false(combat.intersects(Rect2(row.global_position, Vector2(100, AuraRow.ICON))))


func test_combat_texts_of_several_hits_do_not_overlap() -> void:
	var parent := Node2D.new()
	add_child_autofree(parent)
	var labels: Array[FloatingText] = []
	for i in 5:
		labels.append(FloatingText.spawn(parent, Vector2(300 + i * 6, 300), ["Esquiva", "12", "11!"][i % 3], Color.WHITE, i % 3 == 2))
		await _frames(2)
	for i in labels.size():
		for j in i:
			assert_false(_text_rect(labels[i]).intersects(_text_rect(labels[j])), "%d and %d" % [i, j])


func test_the_bottom_bars_do_not_touch() -> void:
	screen.units._on_xp_state({"level": 1, "xp": 0, "xp_to_next": 400, "rest_xp": 0})
	await _frames()
	var experience := _text_rect(hud.xp_bar._label)
	assert_true(hud.xp_bar.get_global_rect().encloses(experience), "the text fits on the road")
	for button in hud.action_bar.get_children():
		assert_false(experience.intersects(button.get_global_rect()))
		var number: Label = button.get_node("Number")
		assert_false(_text_rect(number).intersects(button.get_global_rect()), "the key is not on the icon")


func test_messages_do_not_cover_the_death_window() -> void:
	screen.death._change_state(DeathController.State.DEAD)
	for key in ["COMBAT_OUT_OF_RANGE", "WORLD_NO_PATH", "LOOT_TOO_FAR"]:
		hud.errors.show_message(key)
	await _frames()
	var panel: Control = hud.get_node("DeathPanel")
	assert_true(panel.visible)
	assert_false(hud.errors.get_global_rect().intersects(panel.get_global_rect()))
	assert_almost_eq(panel.get_global_rect().get_center().x, 480.0, 1.0)


func test_the_debug_panel_is_in_spanish_and_does_not_cover_the_frames() -> void:
	Game.debug_overlay.visible = true
	Game.debug_overlay._elapsed = 10.0
	_add_unit(50, LONG_NAME)
	hud.set_target(50)
	await _frames()
	var label: Label = Game.debug_overlay.find_children("*", "Label", true, false)[0]
	var panel: Control = label.get_parent()
	for other in [hud.player_frame, hud.target_frame, hud.chat_frame, hud.errors, hud.minimap]:
		assert_false(panel.get_global_rect().intersects(other.get_global_rect()), str(other.name))
	for word in ["pos ", "chunk", "entities", "corrections", "build_ms", "DEBUG_"]:
		assert_false(label.text.contains(word), "%s in %s" % [word, label.text])


func test_the_audit_finds_nothing_on_the_screen() -> void:
	_add_unit(50, LONG_NAME)
	hud.set_target(50)
	hud.set_in_combat(true)
	for window in [null, hud.options_window, hud.bags_window, hud.character_window, hud.spellbook_window, hud.help_window, hud.quest_log_window]:
		if window != null:
			window.open()
		await _frames()
		var found := UiAudit.audit(get_tree().root).filter(func(p: Dictionary) -> bool: return p["where"].contains("/Hud/"))
		assert_eq(found, [], "with %s" % (window.name if window != null else "no window"))
		if window != null:
			window.close()


# --- S10: in Spanish and readable ------------------------------------------------------

func test_every_gossip_text_is_the_one_of_the_server() -> void:
	var official: Dictionary = _server_json("gossip_texts.es-ES.json")
	var keys := {}
	_collect_text_keys(_server_json("gossip_menus.json"), keys)
	assert_gt(keys.size(), 5)
	var texts: Dictionary = official.get("texts", official)
	for key in keys:
		assert_eq(GossipWindow.text_of(key), texts[key], key)


func _collect_text_keys(value: Variant, keys: Dictionary) -> void:
	if value is Dictionary:
		for k in value:
			if k == "text_key":
				keys[value[k]] = true
			_collect_text_keys(value[k], keys)
	elif value is Array:
		for v in value:
			_collect_text_keys(v, keys)


func test_spell_levels_have_no_decimals() -> void:
	SpellState.info(0)  # reads the data
	screen.spells.known.assign(SpellState._data.keys().slice(0, 5).map(func(id: String) -> int: return int(id)))
	hud.spellbook_window.open()
	var texts: Array = hud.spellbook_window._list.find_children("*", "Label", true, false).map(func(l: Label) -> String: return l.text)
	assert_gt(texts.size(), 0)
	for text in texts:
		assert_null(RegEx.create_from_string("\\d\\.\\d\\)").search(text), text)


func test_credits_are_plain_text_in_spanish() -> void:
	var text := Credits.read()
	for mark in ["](", "`", "**", "\n#", "\n- "]:
		assert_false(text.contains(mark), "Markdown %s" % mark)
	assert_true(text.contains("https://github.com/LiberatedPixelCup/Universal-LPC-Spritesheet-Character-Generator"), "the addresses stay")
	assert_true(text.contains("Benjamin K. Smith (BenCreating)"), "and the authors")
	var english := RegEx.create_from_string("(?i)\\b(original by|edited|see details|based on|adapted|reduced|recolou?rs?)\\b")
	var found := english.search(text)
	assert_null(found, found.get_string() if found != null else "")


func test_the_names_of_the_keys_are_in_spanish() -> void:
	for pair in [[KEY_SPACE, "Espacio"], [KEY_SHIFT, "Mayús"], [KEY_UP, "Flecha arriba"], [KEY_W, "W"], [KEY_F3, "F3"]]:
		assert_eq(UiKit.key_name(pair[0]), pair[1])


func test_the_questions_have_their_buttons_in_spanish() -> void:
	for ask in [func() -> void: hud._offer_resurrection(2, "Ana", 60000), func() -> void: screen.support.summoned.emit("Ana", 60)]:
		ask.call()
		var dialog: ConfirmationDialog = hud.find_children("*", "ConfirmationDialog", true, false).back()
		for text in [dialog.title, dialog.ok_button_text, dialog.cancel_button_text]:
			var shown := tr(text)
			assert_false(shown in ["OK", "Cancel", "Please Confirm...", "Alert!", ""], shown)
		dialog.hide()
		await _frames()


## Once answered it is gone: when it would have expired, there is nothing to close.
func test_an_answered_resurrection_does_not_expire_later() -> void:
	hud._offer_resurrection(2, "Ana", 100)
	hud.find_children("*", "ConfirmationDialog", true, false).back().hide()
	await wait_seconds(0.3)
	assert_engine_error_count(0)
	hud._offer_resurrection(2, "Ana", 100)
	await wait_seconds(0.3)
	assert_eq(hud.find_children("*", "ConfirmationDialog", true, false).filter(func(d: Node) -> bool: return d.visible), [], "unanswered, it closes")


## The server answers at most 20 questions per second and says nothing about
## the rest: a vendor with more goods showed "…" for ever.
func test_the_names_of_a_vendor_with_many_goods_arrive() -> void:
	screen.inventory.world = StrictServer.new(func(entry: int) -> void:
		session.receive.call_deferred(Opcodes.SMSG_ITEM_QUERY_RESPONSE, _item(entry)))
	var items := []
	for i in 45:
		items.append({"item_entry": 5000 + i, "price": 10, "stock": -1, "batch": 1})
	session.receive(Opcodes.SMSG_LIST_INVENTORY, {"vendor_guid": 5, "can_repair": 1, "items": items})
	var buttons := func() -> Array: return hud.vendor_window._list.get_children().filter(
		func(b: Node) -> bool: return not b.is_queued_for_deletion() and b.text.contains("…"))
	var until := Time.get_ticks_msec() + 8000
	while buttons.call().size() > 0 and Time.get_ticks_msec() < until:
		await get_tree().process_frame
	assert_eq(buttons.call().size(), 0, "goods without a name")


## As the real one (s09_items, Items.QueryRateLimit).
class StrictServer extends Transport:
	var answer: Callable
	var _start := -1000
	var _count := 0

	func _init(on_question: Callable) -> void:
		answer = on_question

	func send(opcode: int, payload: PackedByteArray, _channel: int = CHANNEL_RELIABLE) -> void:
		if opcode != Opcodes.CMSG_ITEM_QUERY:
			return
		if Time.get_ticks_msec() - _start >= 1000:
			_start = Time.get_ticks_msec()
			_count = 0
		_count += 1
		if _count <= 20:
			answer.call(payload.decode_u32(0))


func _item(entry: int) -> Dictionary:
	var t: Dictionary = MockServer.new()._item_template(103)
	t["entry"] = entry
	t["found"] = 1
	t["name"] = "Mercancía %d" % entry
	return t


# --- S11: every character can be drawn -----------------------------------------------------

func test_every_character_of_the_game_can_be_drawn() -> void:
	var characters := {}
	var texts: Array = JSON.parse_string(FileAccess.get_file_as_string("res://i18n/es.json")).values()
	texts.append(Credits.read())
	texts.append_array(_server_json("gossip_texts.es-ES.json").values().map(func(v: Variant) -> String: return str(v)))
	for path in _scripts("res://"):  # the separators are written in the code
		for line in FileAccess.get_file_as_string(path).split("\n"):
			for found in RegEx.create_from_string("\"[^\"]*\"").search_all(line.get_slice("##", 0)):
				texts.append(found.get_string())
	for text in texts:
		for c in String(text):
			characters[c] = true
	assert_true(characters.has("·") and characters.has("ö") and characters.has("×"))
	for font in [get_tree().root.theme.default_font, UiTheme.title_font()]:
		var missing := characters.keys().filter(func(c: String) -> bool: return c.unicode_at(0) > 32 and not font.has_char(c.unicode_at(0)))
		assert_eq(missing, [])


func _scripts(directory: String) -> Array[String]:
	var result: Array[String] = []
	for file in DirAccess.get_files_at(directory):
		if file.ends_with(".gd"):
			result.append(directory.path_join(file))
	for sub in DirAccess.get_directories_at(directory):
		if not (sub in ["addons", "tests", "dev", "assets", "build"] or sub.begins_with(".")):
			result.append_array(_scripts(directory.path_join(sub)))
	return result
