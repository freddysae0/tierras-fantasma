extends GutTest
## The screen to create a character: races of both sides, look, classes that
## the race cannot be, and the buttons that the rest of the game looks for.

const TransportMock := preload("res://dev/transport_mock.gd")
const MockServer := preload("res://dev/mock_server.gd")
const Audit := preload("res://dev/ui_audit.gd")

var _before: Transport
var _screen: Control


func before_each() -> void:
	_before = Game.world
	Game.world = TransportMock.new(MockServer.new())
	_screen = load("res://screens/character_create/character_create.tscn").instantiate()
	_screen.theme = UiTheme.build()
	add_child_autofree(_screen)
	await wait_process_frames(2)


func after_each() -> void:
	Game.world = _before


func _node(node_name: String) -> Node:
	return _screen.find_child(node_name, true, false)


func test_each_side_has_its_races() -> void:
	for side in [["SealRaces", GameData.FACTION_SEAL], ["VeilRaces", GameData.FACTION_VEIL]]:
		assert_eq(_node(side[0]).find_children("*", "BaseButton", true, false).size(), GameData.races_of_faction(side[1]).size(), side[0])


func test_the_buttons_keep_their_names() -> void:
	for node_name in ["Random", "Submit", "Back"]:
		assert_true(_node(node_name) is BaseButton, node_name)
	assert_true(_node("Name") is LineEdit)
	assert_true(_node("Status") is Label)


func test_pressing_a_race_changes_the_sign_and_the_side_of_the_tear() -> void:
	_node("RaceOrc").pressed.emit()
	assert_eq(_screen.controller.race_id, 5)
	assert_eq(_node("RaceName").text, "Orcos")
	assert_eq(_node("Lore").text, tr("CREATE_LORE_ORC"))
	assert_eq(_node("Sky").faction, GameData.FACTION_VEIL)
	assert_true(_node("RaceOrc").button_pressed)
	assert_false(_node("RaceHuman").button_pressed)


func test_a_class_that_the_race_cannot_be_is_shut_and_says_why() -> void:
	_screen.controller.set_race(5)
	var paladin: BaseButton = _node("ClassPaladin")
	assert_true(paladin.disabled)
	assert_eq(paladin.tooltip_text, "Los Orcos no pueden ser Paladín.")
	_screen.controller.set_race(1)
	assert_false(paladin.disabled)


func test_every_class_has_its_picture() -> void:
	for entry in GameData.classes():
		assert_not_null(Ink.art("class_" + entry["code"]), entry["code"])


func test_the_arrows_change_the_look() -> void:
	var beard: LookPicker = _node("Beard")
	assert_eq(beard.value.text, "sin barba")
	beard.get_node("Next").pressed.emit()
	assert_eq(int(_screen.controller.appearance["beard"]), 1)
	assert_eq(beard.value.text, "2 / 4")
	beard.get_node("Previous").pressed.emit()
	assert_eq(beard.value.text, "sin barba")


func test_with_a_single_option_there_are_no_arrows() -> void:
	_screen.controller.set_race(8)  # the undead only have one skin
	assert_false(_node("SkinTone").get_node("Next").visible)
	assert_true(_node("HairStyle").get_node("Next").visible)


func test_all_the_looks_can_be_chosen() -> void:
	assert_eq(_node("Appearance").get_child_count(), GameData.APPEARANCE_SLOTS.size())


## In a bigger window the sheet stays in the middle.
func test_the_sheet_is_centred() -> void:
	_screen.size = Vector2(1280, 720)
	await wait_process_frames(2)
	assert_eq(_screen._sheet.position, Vector2(160, 90))


func test_no_text_is_cut_or_over_another_one_for_any_race() -> void:
	for race in GameData.races():
		_screen.controller.set_race(int(race["race_id"]))
		await wait_process_frames(2)
		var texts := []
		Audit._collect(_screen, texts)
		for i in texts.size():
			assert_false(Audit.is_cut(texts[i][0], texts[i][1]), "%s: %s" % [race["code"], texts[i][1]])
			for j in range(i + 1, texts.size()):
				assert_false((texts[i][2] as Rect2).grow(-1.0).intersects((texts[j][2] as Rect2).grow(-1.0)),
					"%s: %s <> %s" % [race["code"], texts[i][1], texts[j][1]])
