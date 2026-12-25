extends GutTest
## Money is drawn with coins, and the reward of a quest is always in sight.

const WorldSession := preload("res://tests/support/world_session.gd")
const COINS := {0xE000: "gold", 0xE001: "silver", 0xE002: "copper"}
const LONG_STORY := "Los jabalíes han vuelto a destrozar los sembrados de la abadía. "

var session: RefCounted
var screen: Node
var window: QuestWindow


func before_each() -> void:
	get_tree().root.size = Vector2i(960, 540)
	session = WorldSession.new(self)
	screen = await session.start()
	window = screen.hud.quest_window


func after_each() -> void:
	session.stop()


func _fields(items: Array, extra: Dictionary = {}) -> Dictionary:
	var f := {"npc_guid": 5, "quest_id": 501, "quest_level": 2, "title": "Jabalíes", "details": LONG_STORY.repeat(12), "objectives_text": "Mata 3.",
		"completion_text": "Gracias.", "objectives": [], "reward_xp": 250, "reward_money": 150, "reward_items": items, "reward_reputation": []}
	f.merge(extra, true)
	return f


func _complete() -> Button:
	return window._buttons.find_child("Complete", true, false)


func _frames() -> void:
	for i in 3:
		await get_tree().process_frame


func test_both_fonts_have_the_three_coins() -> void:
	for font: Font in [UiTheme.build().default_font, UiTheme.title_font()]:
		var coins: Font = font.fallbacks[0]
		for code: int in COINS:
			assert_true(coins.has_char(code), COINS[code])
			assert_gt(font.get_string_size(String.chr(code), HORIZONTAL_ALIGNMENT_LEFT, -1, 12).x, 8.0)


func test_the_coins_do_not_make_the_lines_taller() -> void:
	var font := UiTheme.build().default_font
	assert_eq(font.get_string_size("12\ue000", HORIZONTAL_ALIGNMENT_LEFT, -1, 12).y, font.get_string_size("12", HORIZONTAL_ALIGNMENT_LEFT, -1, 12).y)


func test_nothing_paints_over_the_coins_of_the_bags() -> void:
	var money: Label = screen.hud.bags_window._money
	assert_eq(money.modulate, Color.WHITE)
	assert_eq(money.get_theme_color("font_color"), UiTheme.color("gold"))


func test_a_long_story_scrolls_and_the_reward_stays_in_sight() -> void:
	screen.quests.details_opened.emit(_fields([{"choice": 0, "item_id": 105, "count": 1}]))
	await _frames()
	assert_gt(window._text.size.y, window._scroll.size.y, "the story does not fit")
	var on_screen := Rect2(Vector2.ZERO, Vector2(960, 540))
	assert_true(on_screen.encloses(window._rewards.get_global_rect()))
	assert_true(on_screen.encloses(window._buttons.get_global_rect()))
	assert_gte(window._rewards.global_position.y, window._scroll.get_global_rect().end.y)
	assert_eq(window._rewards._money.text, "1\ue001 50\ue002")
	assert_false(window._text.text.contains("\ue001"), "not twice")


func test_the_reward_is_picked_before_completing() -> void:
	var sent := []
	Game.mock_server.overrides[Opcodes.CMSG_QUESTGIVER_CHOOSE_REWARD] = func(f: Dictionary, _c: Dictionary) -> Array:
		sent.append(f["choice_index"])
		return []
	screen.quests.reward_offered.emit(_fields([{"choice": 1, "item_id": 102, "count": 1}, {"choice": 1, "item_id": 103, "count": 5}]))
	assert_true(_complete().disabled)
	window._rewards.pick(1)
	var tiles := window._rewards.find_children("*", "GridContainer", true, false)[0].get_children()
	assert_eq(tiles[1].get_theme_stylebox("normal").border_color, UiTheme.color("gold"), "the picked one stands out")
	assert_eq(tiles[0].get_theme_stylebox("normal").border_color, UiTheme.color("ink"))
	assert_false(_complete().disabled)
	_complete().pressed.emit()
	Game.world.poll()
	assert_eq(sent, [1])
	assert_false(window.visible)


func test_without_a_choice_it_can_be_completed_at_once() -> void:
	screen.quests.reward_offered.emit(_fields([]))
	assert_false(_complete().disabled)


func test_the_list_of_quests_has_no_reward_yet() -> void:
	screen.quests.details_opened.emit(_fields([]))
	screen.quests.list_opened.emit({"npc_guid": 5, "greeting": "Hola.", "quests": []})
	assert_false(window.footer.visible)


func test_a_quest_that_gives_nothing_shows_no_reward() -> void:
	screen.quests.details_opened.emit(_fields([], {"reward_xp": 0, "reward_money": 0}))
	assert_false(window._rewards.visible)
