extends GutTest
## S46: the dead float: nothing of them is cut off in the water
## (calidad-del-juego.md).

const WorldSession := preload("res://tests/support/world_session.gd")


func _view(type: int, art: String = "") -> EntityView:
	var f := WorldSession.creature(900, 0, 5.0, 5.0)
	f.merge({"type": type, "race_id": 1 if type == Opcodes.ObjectType.OBJECT_PLAYER else 0}, true)
	var view := EntityView.new()
	add_child_autofree(view)
	view.setup(f, false)
	if art != "":
		view.apply_creature_template({"name": "", "sprite_key": art})
	return view


func _is_cut(view: EntityView) -> bool:
	return view._clip.clip_contents


func test_who_dies_swimming_floats_whole() -> void:
	for art in ["", "mob.wolf", "mob.boar", "mob.plague_rat"]:
		var view := _view(Opcodes.ObjectType.OBJECT_PLAYER if art == "" else Opcodes.ObjectType.OBJECT_CREATURE, art)
		view.set_swimming(true)
		assert_true(_is_cut(view), "%s: alive, its legs are under the water" % art)
		view.set_dead(true)
		assert_false(_is_cut(view), art)
		view.set_dead(false)
		assert_true(_is_cut(view), "%s: alive again" % art)


func test_a_body_seen_already_dead_in_the_water() -> void:
	var view := _view(Opcodes.ObjectType.OBJECT_PLAYER)
	view.set_dead(true, true)
	view.set_swimming(true)  # our own corpse: the water comes after the body
	assert_false(_is_cut(view))
	assert_true(view.swimming, "still in the water: it has ripples")


func test_a_spirit_swims_as_the_living() -> void:
	var view := _view(Opcodes.ObjectType.OBJECT_PLAYER)
	view.set_swimming(true)
	view.set_dead(true)
	view.set_dead(false)
	view.set_ghost(true)
	assert_true(_is_cut(view))
