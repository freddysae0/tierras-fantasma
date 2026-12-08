extends GutTest
## C6: LPC layers, sheet rows and palette ramps.


func test_sheet_rows_follow_the_lpc_order() -> void:
	# LPC rows: back, left, front, right. Protocol facing: 0 down, 1 left, 2 right, 3 up.
	assert_eq(LpcCharacter.sheet_row("walk", 3), 8, "up = back row")
	assert_eq(LpcCharacter.sheet_row("walk", 1), 9)
	assert_eq(LpcCharacter.sheet_row("walk", 0), 10, "down = front row")
	assert_eq(LpcCharacter.sheet_row("walk", 2), 11)
	assert_eq(LpcCharacter.sheet_row("slash", 0), 14)


func test_ramp_texture_has_the_colours_in_order() -> void:
	var tex := LpcCharacter.ramp_texture(["#000000", "#808080", "#ffffff"])
	var img := tex.get_image()
	assert_eq(img.get_width(), 3)
	assert_almost_eq(img.get_pixel(1, 0).r, 0.5, 0.01)


func test_without_art_it_falls_back_to_the_provisional_character() -> void:
	if LpcCharacter.has_art():
		pending("the LPC art is exported: this checks the fallback only")
		return
	var c := LpcCharacter.new()
	add_child_autofree(c)
	c.setup(1, {"skin_tone": 2})
	assert_eq(c.get_child_count(), 1)
	assert_true(c.get_child(0) is CharacterPreview)


func test_skin_uses_an_exact_swap_and_hair_a_ramp() -> void:
	var m := {"palettes": {"skin_swap": {"from": ["#111111", "#222222"], "5": [["#003300", "#006600"], ["#004400", "#008800"]]},
		"hair": [["#000000", "#ffffff"]]}}
	var skin: Dictionary = LpcCharacter._recolour_for(m, "skin", 5, {"skin_tone": 1})
	assert_eq(skin["swap_to"], ["#004400", "#008800"])
	assert_eq(LpcCharacter._recolour_for(m, "skin", 1, {}), {}, "humans keep the LPC skin")
	assert_eq(LpcCharacter._recolour_for(m, "hair", 1, {"hair_color": 3})["ramp"], ["#000000", "#ffffff"])
	var material := LpcCharacter.recolour_material(skin)
	assert_eq(material.get_shader_parameter("mode"), 1)
	assert_eq(material.get_shader_parameter("swap_count"), 2)
