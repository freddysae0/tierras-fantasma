extends GutTest
## The big buttons of colour: their text, their states and their colours.

var pressed := 0


func _button() -> BigButton:
	pressed = 0
	var b := BigButton.new("COMMON_BACK", "seal_wax", func() -> void: pressed += 1, "Go")
	add_child_autofree(b)
	return b


func test_it_is_a_button_with_its_name_and_its_text() -> void:
	var b := _button()
	assert_eq(b.name, &"Go")
	assert_eq(b.text, "COMMON_BACK")
	b.pressed.emit()
	assert_eq(pressed, 1)


func test_the_letters_have_an_outline_only_when_it_can_be_pressed() -> void:
	var b := _button()
	assert_eq(b.get_theme_constant("outline_size"), UiTheme.size("text_outline"))
	b.disabled = true
	await wait_process_frames(3)
	assert_eq(b.get_theme_constant("outline_size"), 0)
	b.disabled = false
	await wait_process_frames(3)
	assert_eq(b.get_theme_constant("outline_size"), UiTheme.size("text_outline"))


func test_pressing_it_does_not_change_its_size() -> void:
	var b := _button()
	for state in ["hover", "pressed", "disabled"]:
		assert_almost_eq(b.get_theme_stylebox(state).get_minimum_size().y, b.get_theme_stylebox("normal").get_minimum_size().y, 0.01, state)


func test_as_a_choice_it_stays_down_with_another_box() -> void:
	var b := _button().as_choice()
	assert_true(b.toggle_mode)
	b.button_pressed = true
	assert_ne(b.get_theme_stylebox("pressed"), b.get_theme_stylebox("normal"))
	assert_eq(b.get_theme_stylebox("hover_pressed"), b.get_theme_stylebox("pressed"))
