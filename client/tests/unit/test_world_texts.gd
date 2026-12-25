extends GutTest
## S34: the texts inside the world use our bitmap fonts (calidad-del-juego.md).

const WorldSession := preload("res://tests/support/world_session.gd")
const FRONT := 0

var session: RefCounted
var screen: Node


func before_each() -> void:
	session = WorldSession.new(self)
	screen = await session.start()


func after_each() -> void:
	session.stop()


func _add(guid: int, sprite_key: String, facing: int) -> EntityView:
	var f := WorldSession.creature(guid, 0, 33.0, 33.0)
	f["facing"] = facing
	var view := EntityView.new()
	view.setup(f, false)
	view.apply_creature_template({"name": "Criatura", "sprite_key": sprite_key, "subname": "Mercader"})
	screen.view.entities.add_child(view)
	return view


func _assert_is_our_font(label: Label, title: bool) -> void:
	var ours: Font = UiTheme.title_font() if title else get_tree().root.theme.default_font
	assert_not_null(ours)
	assert_eq(label.get_theme_font("font"), ours, label.text)
	assert_eq(label.get_theme_font_size("font_size"), UiTheme.size("font_title" if title else "font_small"), label.text)


func test_names_use_our_font() -> void:
	var view := _add(900, "creature/wolf", FRONT)
	view.highlighted = true  # with its title under the name
	_assert_is_our_font(view._name_label, false)
	for other: EntityView in screen.view.views.values():
		_assert_is_our_font(other._name_label, false)


func test_combat_texts_use_our_fonts() -> void:
	_assert_is_our_font(FloatingText.spawn(screen.view.entities, Vector2(10, 10), "12", Color.WHITE), false)
	_assert_is_our_font(FloatingText.spawn(screen.view.entities, Vector2(10, 10), "¡Crítico!", Color.WHITE, true), true)


func test_no_text_in_the_world_is_left_with_the_engines_font() -> void:
	FloatingText.spawn(screen.view.entities, Vector2(10, 10), "12", Color.WHITE)
	var labels := (screen.view as Node).find_children("*", "Label", true, false)
	assert_gt(labels.size(), 1)
	for label: Label in labels:
		assert_ne(label.get_theme_font("font"), ThemeDB.fallback_font, label.text)


## Two misses in a row, of two wolves side by side: "Fallo" "Fallo" read "FalloFallo".
func test_two_texts_side_by_side_do_not_read_as_one() -> void:
	var parent: Node = screen.view.entities
	for gap: float in [-1.0, 0.0, 3.0, 20.0]:
		var one := FloatingText.spawn(parent, Vector2(200, 200), "Fallo", Color.WHITE)
		var other := FloatingText.spawn(parent, Vector2(200, 200), "Fallo", Color.WHITE)
		one.position = Vector2(200, 200)
		other.position = Vector2(200 + one.text_rect().size.x + gap, 198)
		NamePlacer.place({}, 0, 0, Rect2(0, 0, 960, 540), [one, other])
		var a := one.text_rect()
		var b := other.text_rect()
		var same_row := a.position.y < b.end.y and b.position.y < a.end.y
		assert_eq(same_row, gap == 20.0, "with %s pixels between them" % gap)
		one.free()
		other.free()


func test_the_faction_joins_its_article() -> void:
	assert_eq(GameData.of_faction(GameData.FACTION_SEAL), "del Sello")
	assert_eq(GameData.of_faction(GameData.FACTION_VEIL), "del Velo")
