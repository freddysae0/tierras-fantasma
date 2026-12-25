extends GutTest
## S48: a hit shows, and the clothes still look like clothes
## (calidad-del-juego.md).


func test_the_hit_shows_and_ends() -> void:
	var action := UnitAction.new()
	assert_eq(action.tint().a, 0.0)
	action.hurt()
	assert_gt(action.tint().a, 0.4, "it shows")
	for i in 20:
		action.advance(0.05)
	assert_eq(action.tint().a, 0.0)


## The flash goes to white: no colour becomes more vivid, so no cloth turns
## into skin.
func test_the_clothes_do_not_turn_into_skin() -> void:
	var action := UnitAction.new()
	action.hurt()
	var flash := action.tint()
	var classes: Dictionary = CharacterPuppet.data()["classes"]
	for id: String in classes:
		for part in ["torso", "legs", "feet"]:
			var cloth := Color(String(classes[id][part]))
			assert_lte(cloth.lerp(Color(flash, 1.0), flash.a).s, cloth.s + 0.05, "%s of class %s" % [part, id])
