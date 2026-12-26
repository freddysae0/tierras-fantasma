extends GutTest
## S35: the dead can be recognised and are not mistaken for the living
## (calidad-del-juego.md).

const WorldSession := preload("res://tests/support/world_session.gd")
var session: RefCounted
var screen: Node


func before_each() -> void:
	session = WorldSession.new(self)
	screen = await session.start()


func after_each() -> void:
	session.stop()


## The dead have another shape (lying) and are darker, but not a black stain.
func test_the_dead_are_recognised_and_not_mistaken_for_the_living() -> void:
	for art in ["creature/boar", "creature/wolf", "creature/hare", "creature/rat", "creature/bandit"]:
		for facing in 4:
			var f := WorldSession.creature(900, 0, 33.0, 33.0)
			f["facing"] = facing
			var view := EntityView.new()
			view.setup(f, false)
			view.apply_creature_template({"name": "Criatura", "sprite_key": art, "subname": "Mercader"})
			screen.view.entities.add_child(view)
			var puppet: Puppet = view._preview
			var standing := puppet._whole_body()
			view.set_dead(true, true)
			var lying := puppet._whole_body()
			var what := "%s %d" % [art, facing]
			assert_gt(absf(lying.get_rotation() - standing.get_rotation()), 1.0, "%s: lying" % what)
			assert_between(view._preview.modulate.get_luminance(), 0.5, 0.85, what)
			view.free()


func test_dead_players_and_our_own_body_look_alike() -> void:
	screen.player_view.set_dead(true, true)
	var f := WorldSession.creature(902, 0, 33.0, 33.0)
	f.merge({"type": Opcodes.ObjectType.OBJECT_PLAYER, "race_id": 1}, true)
	session.receive(Opcodes.SMSG_OBJECT_CREATE, f)
	var other: EntityView = screen.view.views[902]
	other.set_dead(true, true)
	session.receive(Opcodes.SMSG_CORPSE_LOCATION, {"map_id": screen.view.map_id, "x": 33.0, "y": 34.0, "reclaim_in_ms": 0})
	var ours: EntityView = screen.own_corpse._body
	assert_eq(ours._preview.modulate, other._preview.modulate)
	assert_between(ours._preview.modulate.get_luminance(), 0.6, 0.85)
	assert_eq(ours._preview.modulate.a, 1.0)
