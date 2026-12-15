extends GutTest
## S27: being a spirit looks like being in the afterlife (calidad-del-juego.md).

const WorldSession := preload("res://tests/support/world_session.gd")

var session: RefCounted
var screen: Node
var veil: GhostVeil


func before_each() -> void:
	session = WorldSession.new(self)
	screen = await session.start()
	veil = screen.ghost_veil


func after_each() -> void:
	session.stop()


func _die() -> void:
	session.receive(Opcodes.SMSG_PLAYER_DIED, {"killer_guid": 0, "killer_type": 0, "durability_lost_pct": 0, "auto_release_in_ms": 60000})


func _release() -> void:
	session.receive(Opcodes.SMSG_DEATH_RELEASE_LOC, {"map_id": screen.view.map_id, "x": 40.0, "y": 20.0})


func _resurrect(source: int) -> void:
	session.receive(Opcodes.SMSG_RESURRECTED, {"map_id": screen.view.map_id, "x": 40.0, "y": 20.0, "health": 50, "power": 0, "source": source})


func _advance(seconds: float) -> void:
	for i in int(seconds * 60):
		veil._process(1.0 / 60.0)
		screen.player_view._process(1.0 / 60.0)


func test_it_starts_when_the_spirit_is_released_not_when_dying() -> void:
	_advance(1.0)
	assert_false(veil.is_shown(), "alive")
	_die()
	_advance(2.0)
	assert_false(veil.is_shown(), "dead, but still in the body")
	_release()
	_advance(0.1)
	assert_true(veil.is_shown())
	assert_between(veil.strength, 0.01, 0.5, "little by little")
	_advance(GhostVeil.FADE_SECONDS)
	assert_eq(veil.strength, 1.0)


func test_it_goes_away_completely_in_every_way_of_coming_back() -> void:
	for source in Opcodes.ResurrectSource.values():
		_die()
		_release()
		_advance(2.0)
		_resurrect(source)
		_advance(0.1)
		assert_between(veil.strength, 0.5, 0.99, "little by little")
		_advance(GhostVeil.FADE_SECONDS)
		assert_false(veil.is_shown(), "nothing left to draw")
		assert_almost_eq(_opacity(), 1.0, 0.001, "and our character is solid")


func test_entering_the_world_as_a_spirit_shows_it() -> void:
	session.leave()
	Game.start_world_backlog()
	Game.world.send_fields(Opcodes.CMSG_PLAYER_LOGIN, {"guid": 1})
	Game.world.poll()
	session.receive(Opcodes.SMSG_CORPSE_LOCATION, {"map_id": 1, "x": 60.0, "y": 60.0, "reclaim_in_ms": 0})
	screen = load(WorldSession.WORLD).instantiate()
	session.screen = screen
	add_child(screen)
	veil = screen.ghost_veil
	_advance(2.0)
	assert_eq(veil.strength, 1.0)


func test_the_smoke_is_under_the_interface_and_the_grey_over_it() -> void:
	assert_lt(veil.smoke_layer.layer, screen.hud.layer, "the smoke never covers a text")
	assert_gt(veil.grey_layer.layer, screen.hud.layer, "the whole screen loses its colour")
	for layer in [veil.smoke_layer, veil.grey_layer]:
		assert_eq(layer.get_child(0).mouse_filter, Control.MOUSE_FILTER_IGNORE, "clicks go through")


## How solid our character is drawn.
func _opacity() -> float:
	var view: EntityView = screen.player_view
	return view._preview.modulate.a * view._preview.self_modulate.a


func test_our_spirit_is_translucent_all_the_time() -> void:
	_die()
	_release()
	for i in 180:
		screen.player_view._process(1.0 / 60.0)
		if i > 60:
			assert_between(_opacity(), 0.25, 0.75)
