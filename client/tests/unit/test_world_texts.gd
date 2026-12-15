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
