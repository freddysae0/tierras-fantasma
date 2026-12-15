extends GutTest
## S48: a hit shows, and the clothes still look like clothes
## (calidad-del-juego.md).


func _flash() -> Color:
	var action := LpcAction.new()
	action.hurt()
	return action.tint()


func test_the_hit_shows_and_ends() -> void:
	var action := LpcAction.new()
	assert_eq(action.tint(), Color.WHITE)
	action.hurt()
	assert_gt(absf(action.tint().get_luminance() - 1.0), 0.25, "it shows")
	for i in 20:
		action.advance(0.05)
	assert_eq(action.tint(), Color.WHITE)


## No colour of the clothes comes nearer to the skin, for every starting
## clothes, race and skin tone.
func test_the_clothes_do_not_turn_into_skin() -> void:
	var flash := _flash()
	var checked := 0
	for race in range(1, 9):
		for tone in 4:
			var look := {"body_type": tone % 2, "skin_tone": tone}
			for layer in LpcCharacter.layers_for(race, look):
				if layer["slot"] not in LpcCharacter.OUTFIT_LAYERS:
					continue
				var image := (load(LpcCharacter.ART_DIR.path_join(layer["file"])) as Texture2D).get_image()
				for y in range(10 * 64, 11 * 64, 3):
					for x in range(0, 64, 3):
						var cloth := image.get_pixel(x, y)
						if cloth.a < 0.5:
							continue
						var seen := (cloth * flash).clamp()
						checked += 1
						if seen.s > cloth.s + 0.02:
							fail_test("%s of race %d turns %s into %s" % [layer["file"], race, cloth, seen])
							return
	assert_gt(checked, 1000)
