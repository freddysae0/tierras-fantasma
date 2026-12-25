extends GutTest
## S65: the decimals the player sees go with a comma (calidad-del-juego.md).

const WorldSession := preload("res://tests/support/world_session.gd")


func test_the_helper() -> void:
	assert_eq(UiKit.decimal(10.0, 1), "10,0")
	assert_eq(UiKit.decimal(-3.14159, 2), "-3,14")


func test_the_windows_and_the_f3_panel() -> void:
	var point := RegEx.create_from_string("\\d\\.\\d")
	var session: RefCounted = WorldSession.new(self)
	var screen: Node = await session.start()
	var hud: Hud = screen.hud
	hud.character_window.open()
	hud.character_window.state.stats = {"stats": [], "max_health": 100, "attack_power": 12, "spell_power": 0, "armor": 5, "crit_melee": 10.0, "dodge": 4.25}
	hud.character_window._refresh()
	var seen := []
	for label: Label in hud.character_window.find_children("*", "Label", true, false):
		seen.append(label.text)
	assert_has(seen, "10,0 %")
	var weapon: Dictionary = Game.mock_server._item_template(0)
	weapon.merge({"name": "Hacha", "armor": 0, "damage_min": 3, "damage_max": 5, "weapon_speed_ms": 2600, "stats": [],
		"required_level": 1, "description": ""}, true)
	var slot := InventorySlotView.new()
	slot._template = weapon
	seen.append(InventorySlotView.describe(slot._template))
	assert_string_contains(InventorySlotView.describe(slot._template), "2,6")
	slot.free()
	screen._update_status()
	for key in Game.debug_info:
		seen.append(str(Game.debug_info[key]))
	assert_eq(seen.filter(func(t: String) -> bool: return point.search(t) != null), [])
	session.stop()


## A new text with a decimal point would not be in the windows above.
func test_nobody_writes_a_decimal_without_the_helper() -> void:
	var format := RegEx.create_from_string("%[0-9+]*\\.[1-9]f")
	var found := []
	for dir in ["res://ui", "res://ui/hud", "res://ui/windows", "res://screens/world", "res://world"]:
		for file in DirAccess.get_files_at(dir):
			if file.ends_with(".gd") and format.search(FileAccess.get_file_as_string(dir.path_join(file))) != null:
				found.append(file)
	assert_eq(found, [])
