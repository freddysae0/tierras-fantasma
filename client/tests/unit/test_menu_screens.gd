extends GutTest
## The screens before the world: login, realms and characters. How they look
## and the names of the nodes that the rest of the game looks for.

const TransportMock := preload("res://dev/transport_mock.gd")
const MockServer := preload("res://dev/mock_server.gd")
const Audit := preload("res://dev/ui_audit.gd")

var _before: Transport
var _screen: Control


func before_each() -> void:
	_before = Game.world
	Game.world = TransportMock.new(MockServer.new())


func after_each() -> void:
	Game.world = _before


func _open(path: String) -> void:
	_screen = load("res://screens/%s.tscn" % path).instantiate()
	_screen.theme = UiTheme.build()
	add_child_autofree(_screen)
	await wait_process_frames(2)


func _node(node_name: String) -> Node:
	return _screen.find_child(node_name, true, false)


func _character(guid: int, race: int, purge_at := 0) -> Dictionary:
	return {"guid": guid, "name": "Peña", "race_id": race, "class_id": 1, "level": 12, "zone_id": 1, "body_type": 0, "skin_tone": 0, "head": 0,
		"hair_style": 0, "hair_color": 0, "beard": 0, "at_login": 0, "banned": 0, "purge_at": purge_at}


func _realm(id: int, status: int, population: int, characters: int) -> Dictionary:
	return {"id": id, "name": "Brumaria", "status": status, "population": population, "characters": characters}


func _assert_inside_its_parent(line: Label) -> void:
	assert_true(Rect2(Vector2.ZERO, (line.get_parent() as Control).size).encloses(line.get_rect()), "%s: %s" % [line.name, line.text])


func test_login_keeps_its_names() -> void:
	await _open("login/login_screen")
	for node_name in ["Submit", "Register", "Credits", "Quit", "Remember", "AcceptTerms", "ReadTerms"]:
		assert_true(_node(node_name) is BaseButton, node_name)
	for node_name in ["Account", "Password", "Repeat"]:
		assert_true(_node(node_name) is LineEdit, node_name)


func test_the_eye_does_not_look_at_a_password() -> void:
	await _open("login/login_screen")
	_screen._password.grab_focus()
	await wait_process_frames(2)
	assert_false(_screen._harbour.asleep, "nothing written yet")
	_screen._password.text = "secreta"
	await wait_process_frames(2)
	assert_true(_screen._harbour.asleep)
	_screen._account.grab_focus()
	await wait_process_frames(2)
	assert_false(_screen._harbour.asleep)


func test_an_error_does_not_stay_in_the_other_form() -> void:
	await _open("login/login_screen")
	assert_false(_screen._status.visible, "it takes no place while it says nothing")
	_screen.controller.status_changed.emit("LOGIN_INVALID_CREDENTIALS", true)
	assert_true(_screen._status.visible)
	_node("Register").pressed.emit()
	assert_false(_screen._status.visible)
	assert_true(_screen._repeat.visible)


func test_the_card_to_create_an_account_fits() -> void:
	await _open("login/login_screen")
	_node("Register").pressed.emit()
	_screen.controller.status_changed.emit("REGISTER_TERMS_REQUIRED", true)
	await wait_process_frames(3)
	assert_lt((_node("Card") as Control).size.y, 500.0)


func test_a_closed_realm_is_dark_and_cannot_be_chosen() -> void:
	var chosen := []
	var open := RealmCard.new(_realm(1, Opcodes.RealmStatus.REALM_ONLINE, Opcodes.RealmPopulation.POPULATION_HIGH, 3), chosen.append.bind(1))
	var closed := RealmCard.new(_realm(2, Opcodes.RealmStatus.REALM_OFFLINE, Opcodes.RealmPopulation.POPULATION_LOW, 0), chosen.append.bind(2))
	add_child_autofree(open)
	add_child_autofree(closed)
	assert_eq(String(open.name), "Realm1")
	assert_false(open.disabled)
	assert_true(closed.disabled)
	assert_lt(closed._scene.modulate.get_luminance(), open._scene.modulate.get_luminance())
	open.pressed.emit()
	assert_eq(chosen, [1])


func test_the_card_of_a_realm_counts_well_and_everything_fits() -> void:
	for wanted in [[0, "Aún no has desembarcado"], [1, "1 personaje"], [4, "4 personajes"]]:
		var card := RealmCard.new(_realm(1, Opcodes.RealmStatus.REALM_RECOMMENDED, Opcodes.RealmPopulation.POPULATION_MEDIUM, wanted[0]), func() -> void: pass)
		add_child_autofree(card)
		await wait_process_frames(1)
		assert_eq(card.get_node("Mine").text, wanted[1])
		for line in card.find_children("*", "Label", false, false):
			_assert_inside_its_parent(line)


func test_the_sky_is_the_one_of_the_character() -> void:
	await _open("character_select/character_select")
	_screen._on_characters([_character(1, 1), _character(2, 6), _character(3, 2, 99)], 2)
	assert_eq(_screen._sky.faction, GameData.FACTION_VEIL, "the last one used is chosen")
	assert_true(_node("Char2").button_pressed)
	_node("Char1").pressed.emit()
	assert_eq(_screen._sky.faction, GameData.FACTION_SEAL)
	assert_false(_node("Char2").button_pressed)
	assert_false(_screen._enter.disabled or _screen._delete.disabled)
	_node("Char3").pressed.emit()
	assert_true(_screen._enter.disabled and _screen._delete.disabled, "a deleted one neither enters nor is deleted again")


func test_with_no_characters_it_says_what_to_do() -> void:
	await _open("character_select/character_select")
	assert_false(_node("Nobody").visible, "the list has not arrived")
	_screen._on_characters([], 0)
	assert_true(_node("Nobody").visible)
	assert_false(_node("Sign").visible)
	assert_true(_screen._enter.disabled)
	assert_false(_screen._create.disabled)


func test_refreshing_the_list_keeps_the_names() -> void:
	await _open("character_select/character_select")
	for i in 2:
		_screen._on_characters([_character(1, 1)], 1)
	assert_not_null(_screen._list.get_node_or_null("Char1"))
	assert_eq(_screen._list.get_child_count(), 1)


func test_ten_characters_can_be_reached() -> void:
	await _open("character_select/character_select")
	var ten := range(10).map(func(i: int) -> Dictionary: return _character(i + 1, i % 8 + 1))
	_screen._on_characters(ten, 1)
	await wait_process_frames(2)
	var scroll: ScrollContainer = _screen._list.get_parent()
	assert_gt(scroll.get_v_scroll_bar().max_value, scroll.size.y)
	assert_true(_screen._create.disabled, "ten is the most")


func test_no_text_is_broken() -> void:
	for path in ["login/login_screen", "character_select/character_select"]:
		await _open(path)
		if path.begins_with("character"):
			_screen._on_characters([_character(1, 1)], 1)
			await wait_process_frames(2)
		var broken := Audit.audit(get_tree().root).filter(func(p: Dictionary) -> bool:
			# Only our screen: the window of the test runner is in English.
			return p["where"].contains(str(_screen.name)) and p["kind"] in ["raw_key", "placeholder", "english", "no_glyph", "cut"])
		assert_eq(broken, [], path)
