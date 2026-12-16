extends GutTest
## S72: which of the three colours of S68 a name or a dot has
## (dev/name_tone.gd), looking only at the colour that is drawn.

const NameTone := preload("res://dev/name_tone.gd")


func test_tones_of_the_names() -> void:
	for pair in [["ff6a5a", "red"], ["ff0000", "red"], ["c8392f", "red"], ["f2d36b", "yellow"], ["ffff00", "yellow"],
			["8fd16a", "green"], ["00ff00", "green"], ["3fae49", "green"]]:
		assert_eq(NameTone.of(Color(pair[0])), pair[1], pair[0])


func test_any_other_colour_is_none_of_the_three() -> void:
	for code in ["8cc0ff", "f1e6d2", "ffffff", "808080", "101010", "ff80ff", "ff8000"]:
		assert_eq(NameTone.of(Color(code)), "other", code)


func _label(theme_color: Color, modulate_color: Color) -> Label:
	var l := Label.new()
	l.add_theme_color_override("font_color", theme_color)
	l.modulate = modulate_color
	add_child_autofree(l)
	return l


## A name can get its colour from the theme or from modulate.
func test_the_colour_drawn_counts_wherever_it_comes_from() -> void:
	assert_eq(NameTone.of(NameTone.drawn(_label(Color.WHITE, Color("8fd16a")))), "green")
	assert_eq(NameTone.of(NameTone.drawn(_label(Color("8fd16a"), Color.WHITE))), "green")
	var parent := Node2D.new()
	parent.modulate = Color("ff6a5a")
	add_child_autofree(parent)
	var child := Label.new()
	child.add_theme_color_override("font_color", Color.WHITE)
	parent.add_child(child)
	assert_eq(NameTone.of(NameTone.drawn(child)), "red")


func _picture(dots: Array) -> Image:
	var image := Image.create(60, 20, false, Image.FORMAT_RGBA8)
	image.fill(Color("4f7a3a"))
	for d in dots:  # [x, radius, colour]
		for y in 20:
			for x in 60:
				if Vector2(x - d[0], y - 10).length() <= d[1]:
					image.set_pixel(x, y, d[2])
	return image


func test_a_dot_is_read_from_the_picture() -> void:
	var dot: Dictionary = NameTone.dot(_picture([[10, 2.0, Color("ff6a5a")]]), Vector2(10.4, 10.2))
	assert_eq([dot["tone"], dot["pixels"]], ["red", 13])


## Two dots of the same colour close to each other are still two.
func test_a_dot_does_not_count_the_one_beside_it() -> void:
	var image := _picture([[10, 2.0, Color("ff6a5a")], [15, 2.0, Color("ff6a5a")]])
	image.set_pixel(13, 10, Color("4f7a3a"))
	assert_eq(NameTone.dot(image, Vector2(10, 10))["pixels"], 13)


func test_no_dot_out_of_the_picture() -> void:
	assert_eq(NameTone.dot(_picture([]), Vector2(90, 10)), {})


func test_two_dots_are_told_apart_by_colour_or_by_size() -> void:
	var image := _picture([[10, 2.0, Color("ff6a5a")], [25, 2.0, Color("ff6a5a")], [40, 3.0, Color("ff6a5a")], [52, 2.0, Color("f2d36b")]])
	var at := func(x: int) -> Dictionary: return NameTone.dot(image, Vector2(x, 10))
	assert_false(NameTone.are_distinct(at.call(10), at.call(25)))
	assert_true(NameTone.are_distinct(at.call(10), at.call(40)))
	assert_true(NameTone.are_distinct(at.call(10), at.call(52)))


## Two dots that touch are one for dot(), and as big as that of a player. Those
## of another colour, or a little further, do not matter.
func test_only_dots_that_join_no_other_are_compared() -> void:
	var red := Color("ff5548")
	var player := {"guid": 1, "at": Vector2(20, 20), "color": red, "player": true}
	var dots := [player, {"guid": 2, "at": Vector2(26, 20), "color": red, "player": false}]
	assert_false(NameTone.is_alone(1, dots))
	assert_false(NameTone.is_alone(2, dots))
	dots[1]["color"] = Color("f2d36b")
	assert_true(NameTone.is_alone(1, dots), "another colour")
	dots[1].merge({"color": red, "at": Vector2(28, 20)}, true)
	assert_true(NameTone.is_alone(1, dots), "there is a gap")
	dots.append({"guid": 3, "at": Vector2(32, 20), "color": red, "player": false})
	assert_true(NameTone.is_alone(1, dots))
	assert_false(NameTone.is_alone(2, dots), "two creatures look like a player")
