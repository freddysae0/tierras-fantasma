extends GutTest
## S38: the icons fill their slots at a whole scale, so they can be
## recognised (calidad-del-juego.md).

const WorldSession := preload("res://tests/support/world_session.gd")

var session: RefCounted
var screen: Node
var hud: Hud


func before_each() -> void:
	session = WorldSession.new(self)
	screen = await session.start()
	hud = screen.hud
	for i in 3:
		await get_tree().process_frame


func after_each() -> void:
	session.stop()


## [param space]: where the icon is drawn. 16, 32 or 64 px icons: ×2, ×1 or ×0.5.
func _assert_fills(texture: Texture2D, space: Vector2, what: String) -> void:
	assert_not_null(texture, what)
	assert_eq(space, Vector2(32, 32), what)
	if texture != null:
		assert_true(texture.get_size() in [Vector2(16, 16), Vector2(32, 32), Vector2(64, 64)], what)


func test_the_action_bar() -> void:
	var with_icon := 0
	for button: Button in hud.action_bar.get_children():
		if button.icon == null:
			continue
		with_icon += 1
		for state in ["normal", "hover", "pressed", "disabled"]:
			_assert_fills(button.icon, button.size - button.get_theme_stylebox(state).get_minimum_size(), state)
	assert_gt(with_icon, 0)


func test_the_wider_bar_has_its_panel_and_covers_nobody() -> void:
	var bar := hud.action_bar.get_global_rect()
	var panel: Rect2 = (hud.action_bar.get_parent().get_child(0) as Panel).get_global_rect()
	assert_true(panel.encloses(bar), "%s in %s" % [bar, panel])
	assert_false(panel.intersects(hud.xp_bar.get_global_rect()), "the road of the snail goes under it")
	assert_false(hud.xp_bar.get_global_rect().intersects(hud.chat_frame.get_global_rect()), "chat")
	assert_false(panel.intersects(hud.chat_frame.get_global_rect()), "chat")
	assert_false(panel.intersects(hud.cast_bar.get_global_rect()), "cast bar")


func test_bags_and_equipment() -> void:
	hud.bags_window.open()
	hud.character_window.open()
	await get_tree().process_frame
	var with_icon := 0
	for view: InventorySlotView in hud.bags_window._slot_views.values() + hud.character_window._slot_views.values():
		if view._icon != null:
			with_icon += 1
			_assert_fills(view._icon, view.icon_rect().size, str(view.address))
			assert_true(Rect2(Vector2.ZERO, view.size).encloses(view.icon_rect()))
	assert_gt(with_icon, 0)


func test_the_spellbook() -> void:
	hud.spellbook_window.open()
	await get_tree().process_frame
	var icons := hud.spellbook_window._list.find_children("*", "TextureRect", true, false)
	assert_gt(icons.size(), 0)
	for icon: TextureRect in icons:
		_assert_fills(icon.texture, icon.size, "spellbook")


func test_empty_slots_keep_their_frame() -> void:
	for button: Button in hud.action_bar.get_children():
		var style := button.get_theme_stylebox("normal") as StyleBoxFlat
		assert_eq(style.border_color, UiTheme.color("panel_border"))
		assert_eq(style.bg_color, UiTheme.color("button"))


func test_loot_icons_keep_their_size_and_colours() -> void:
	screen.inventory.templates[102] = {"found": 1, "name": "Jubón", "quality": 2, "icon_key": "icon.armor_leather@jerkin_apprentice"}
	screen.loot.loot = {"target_guid": 0, "loot_id": 1, "money": 0, "items": [{"entry": 102, "count": 1, "loot_slot": 0}]}
	hud.loot_window._rebuild()
	var button: Button = hud.loot_window._list.get_child(hud.loot_window._list.get_child_count() - 1)
	assert_not_null(button.icon)
	assert_false(button.expand_icon, "at its own size")
	assert_eq(button.icon.get_size(), Vector2(32, 32))
	assert_eq(button.modulate, Color.WHITE, "the quality colours the name, not the icon")
	assert_eq(button.get_theme_color("font_color"), BagsWindow.quality_color(2))
