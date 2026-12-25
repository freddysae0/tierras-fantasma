extends GutTest
## S32: while we are a spirit, our body lies where we died and the minimap
## says where (calidad-del-juego.md; docs/sistemas/07).

const WorldSession := preload("res://tests/support/world_session.gd")
const ME := 1

var session: RefCounted
var screen: Node
var died_at := Vector2.ZERO


func before_each() -> void:
	session = WorldSession.new(self)
	screen = await session.start()
	died_at = screen.player.position


func after_each() -> void:
	session.stop()


func _frames(count: int = 3) -> void:
	for i in count:
		await get_tree().process_frame


func _die() -> void:
	session.receive(Opcodes.SMSG_PLAYER_DIED, {"killer_guid": 0, "killer_type": 0, "durability_lost_pct": 0, "auto_release_in_ms": 60000})


func _corpse_is_at(at: Vector2, map_id: int) -> void:
	session.receive(Opcodes.SMSG_CORPSE_LOCATION, {"map_id": map_id, "x": at.x, "y": at.y, "reclaim_in_ms": 0})


func _release(graveyard: Vector2) -> void:
	session.receive(Opcodes.SMSG_DEATH_RELEASE_LOC, {"map_id": screen.view.map_id, "x": graveyard.x, "y": graveyard.y})
	_corpse_is_at(died_at, screen.view.map_id)
	await _frames()


## The bodies of characters lying in the world that are nobody in sight.
func _bodies() -> Array:
	return screen.view.entities.get_children().filter(func(n: Node) -> bool:
		return n is EntityView and n.visible and not n.is_queued_for_deletion() and n not in screen.view.views.values())


func test_our_body_stays_where_we_died_with_our_looks() -> void:
	_die()
	await _frames()
	assert_eq(_bodies().size(), 0, "not released yet: we are the body")
	await _release(died_at + Vector2(6, 0))
	assert_eq(_bodies().size(), 1)
	if _bodies().is_empty():
		return
	var body: EntityView = _bodies()[0]
	assert_eq(body.tile_position(), died_at)
	var doll: CharacterPuppet = body.puppet()
	var us: CharacterPuppet = screen.player_view.puppet()
	assert_eq([doll.race_id, doll._wear, doll._skin, doll._hair], [us.race_id, us._wear, us._skin, us._hair])
	assert_eq(doll.action.kind, UnitAction.Kind.DEATH)
	assert_false(doll.action.is_busy(), "lying, without falling again")
	assert_false(body._name_label.visible)
	assert_false(screen.player_view.dead, "and the spirit stands")


func test_it_is_there_when_entering_the_world_as_a_spirit() -> void:
	session.leave()
	Game.start_world_backlog()
	Game.world.send_fields(Opcodes.CMSG_PLAYER_LOGIN, {"guid": ME})
	Game.world.poll()
	_corpse_is_at(Vector2(60, 61), 1)
	screen = load(WorldSession.WORLD).instantiate()
	session.screen = screen
	add_child(screen)
	await _frames()
	assert_eq(_bodies().map(func(b: EntityView) -> Vector2: return b.tile_position()), [Vector2(60, 61)])


func test_it_goes_away_in_every_way_of_coming_back() -> void:
	for source in Opcodes.ResurrectSource.values():
		_die()
		await _release(died_at + Vector2(6, 0))
		assert_eq(_bodies().size(), 1)
		session.receive(Opcodes.SMSG_RESURRECTED, {"map_id": screen.view.map_id, "x": died_at.x, "y": died_at.y, "health": 50, "power": 0, "source": source})
		await _frames()
		assert_eq(_bodies().size(), 0)
		assert_false(screen.hud.minimap.corpse_mark().get("shown", false))


func test_it_moves_if_the_server_says_so_and_there_is_only_one() -> void:
	_die()
	await _release(died_at + Vector2(6, 0))
	_corpse_is_at(died_at + Vector2(2, 2), screen.view.map_id)
	await _frames()
	assert_eq(_bodies().map(func(b: EntityView) -> Vector2: return b.tile_position()), [died_at + Vector2(2, 2)])


func test_it_cannot_be_selected_nor_attacked() -> void:
	_die()
	await _release(died_at + Vector2(6, 0))
	assert_eq(_bodies().size(), 1)
	for guid in screen.view.views.keys():
		if guid != ME:
			session.receive(Opcodes.SMSG_OBJECT_DESTROY, {"guid": guid})
	assert_eq(screen._entity_at(died_at + Vector2(0, -0.5)), 0, "a click goes through")
	screen._right_click(died_at + Vector2(0, -0.5))
	screen._target_next()
	assert_eq(screen.hud.target_frame.guid, 0)


func test_a_body_in_another_map_is_not_shown() -> void:
	_die()
	await _release(died_at + Vector2(6, 0))
	_corpse_is_at(died_at, screen.view.map_id + 1)
	await _frames()
	assert_eq(_bodies().size(), 0)
	assert_false(screen.hud.minimap.corpse_mark().get("shown", false))


func test_the_minimap_points_at_it_near_and_far() -> void:
	var minimap: Minimap = screen.hud.minimap
	assert_false(minimap.corpse_mark().get("shown", false), "alive")
	_die()
	await _release(died_at + Vector2(10, 0))
	var radius := minimap.size.x / 2.0
	var near := minimap.corpse_mark()
	assert_true(near["shown"])
	assert_false(near["outside"])
	assert_almost_eq((near["at"] as Vector2).x, radius - 10.0 * radius / Minimap.TILES_RADIUS, 0.5, "to our left, at its distance")
	_corpse_is_at(died_at + Vector2(10, 500), screen.view.map_id)
	await _frames()
	var far := minimap.corpse_mark()
	assert_true(far["outside"], "out of its reach")
	assert_almost_eq((far["at"] as Vector2).x, radius, 0.5, "straight down")
	assert_between((far["at"] as Vector2).y, radius * 1.7, radius * 2.0, "on the edge, inside the circle")
