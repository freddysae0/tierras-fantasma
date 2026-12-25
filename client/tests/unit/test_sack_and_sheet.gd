extends GutTest
## The backpack is a sack and what we wear is in the character sheet.

const WorldSession := preload("res://tests/support/world_session.gd")

var session: RefCounted
var hud: Hud


func before_each() -> void:
	session = WorldSession.new(self)
	hud = (await session.start()).hud
	GameWindow._positions.clear()
	hud.bags_window.open()
	hud.character_window.open()
	await wait_process_frames(3)


func after_each() -> void:
	session.stop()


func test_the_sack_and_the_sheet_fit_side_by_side_over_the_action_bar() -> void:
	var sack := hud.bags_window.get_global_rect()
	var sheet := hud.character_window.get_global_rect()
	assert_false(sack.intersects(sheet))
	for window in [sack, sheet]:
		assert_between(window.position.x, 0.0, 960.0 - window.size.x)
		assert_lt(window.size.y, 540 - GameWindow.BOTTOM_HUD)


func test_the_sheet_shows_us() -> void:
	assert_not_null(hud.character_window._hero)
	assert_eq((hud.character_window._bar.get_node("Title") as Label).text, Game.session["character"]["name"])


func test_an_item_goes_from_the_sack_to_the_body() -> void:
	var worn: InventorySlotView = hud.character_window._slot_views[Vector2i(0, 14)]
	assert_eq(worn.window, hud.bags_window)
	assert_true(worn._can_drop_data(Vector2.ZERO, {"from": Vector2i(0, InventoryState.BACKPACK_START)}))


func test_the_label_of_an_item_starts_with_its_name() -> void:
	var view: InventorySlotView = hud.bags_window._slot_views.values().filter(func(v: InventorySlotView) -> bool: return not v._template.is_empty())[0]
	var tag: Control = autofree(view._make_custom_tooltip(view.tooltip_text))
	assert_eq((tag.get_node("ItemName") as Label).text, view._template["name"])


func test_each_slot_of_the_body_is_in_the_sheet_once() -> void:
	var slots := CharacterWindow.LEFT + CharacterWindow.RIGHT + CharacterWindow.BELOW
	slots.sort()
	assert_eq(slots, range(InventorySlotView.SHAPES.size()))


func test_every_empty_slot_has_its_drawing() -> void:
	for shape: String in InventorySlotView.SHAPES:
		assert_not_null(Ink.art("slot_" + shape), shape)


func test_the_names_of_the_items_are_read_on_vellum() -> void:
	for quality in BagsWindow.QUALITY_TOKENS.size():
		var dark := BagsWindow.quality_color(quality, true).srgb_to_linear().get_luminance() + 0.05
		assert_gt((UiTheme.color("vellum").srgb_to_linear().get_luminance() + 0.05) / dark, 4.5, "quality %d" % quality)


func test_every_text_of_the_windows_is_read_on_vellum() -> void:
	var paper := UiTheme.color("vellum").srgb_to_linear().get_luminance() + 0.05
	for token in ["text", "text_dim", "error", "success", "gold", "title", "neutral", "faction_seal", "faction_veil",
			"difficulty_red", "difficulty_orange", "difficulty_yellow", "difficulty_green", "difficulty_grey"]:
		var ink := UiTheme.on_paper(token).srgb_to_linear().get_luminance() + 0.05
		assert_gt(paper / ink, 4.5, token)
