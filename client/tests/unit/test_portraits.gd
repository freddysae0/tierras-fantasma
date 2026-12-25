extends GutTest
## The portraits of the characters: that every look can be drawn and is seen.

const SIDE := 95


func _bytes(race: int, look: Dictionary, asleep := false) -> PackedByteArray:
	return PortraitArt.picture(race, look, SIDE, asleep).get_image().get_data()


func test_every_race_has_a_portrait_with_nothing_left_to_fill_in() -> void:
	for race in GameData.races():
		var id := int(race["race_id"])
		var drawing := PortraitArt.drawing(id, PortraitArt.signature(id))
		assert_false(drawing.contains("{"), race["code"])
		var image := PortraitArt.picture(id, PortraitArt.signature(id), SIDE).get_image()
		assert_eq(image.get_height(), SIDE)
		assert_gt(image.get_used_rect().size.y, SIDE / 2, race["code"])


## All that can be chosen changes the picture, for each race.
func test_each_option_of_the_look_is_seen() -> void:
	for race in GameData.races():
		var id := int(race["race_id"])
		var signature := PortraitArt.signature(id)
		for slot in GameData.APPEARANCE_SLOTS:
			var seen := {}
			var options := GameData.appearance_options(id, slot)
			for option in options:
				var look := signature.duplicate()
				look[slot] = option
				seen[_bytes(id, look)] = true
			assert_eq(seen.size(), options, "%s: %s" % [race["code"], slot])


func test_it_can_shut_its_eyes() -> void:
	for race in GameData.races():
		assert_ne(_bytes(int(race["race_id"]), {}), _bytes(int(race["race_id"]), {}, true), race["code"])


func test_the_pictures_kept_have_a_limit() -> void:
	for height in range(20, 24 + PortraitArt.KEEP):
		PortraitArt.picture(1, {}, height)
	assert_lte(PortraitArt._pictures.size(), PortraitArt.KEEP)


func test_a_new_race_starts_with_its_own_look() -> void:
	var controller := CharacterCreateController.new(preload("res://dev/transport_mock.gd").new(preload("res://dev/mock_server.gd").new()))
	for race in GameData.races():
		controller.set_race(int(race["race_id"]))
		for slot in GameData.APPEARANCE_SLOTS:
			assert_between(int(controller.appearance[slot]), 0, GameData.appearance_options(controller.race_id, slot) - 1, "%s: %s" % [race["code"], slot])
