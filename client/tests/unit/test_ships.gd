extends GutTest
## The ships between continents (17): the captain's list, the voyage without
## moving ourselves, and the passengers standing on the deck.

const WorldSession := preload("res://tests/support/world_session.gd")
const SHIP := 132
const GUID := 900

var session: RefCounted
var screen: Node


func before_each() -> void:
	session = WorldSession.new(self)
	screen = await session.start()
	for guid in screen.view.views.keys():
		if guid != 1:
			session.receive(Opcodes.SMSG_OBJECT_DESTROY, {"guid": guid})
	Game.mock_server.overrides[Opcodes.CMSG_CREATURE_QUERY] = func(_f: Dictionary, _conn: Dictionary) -> Array: return []


func after_each() -> void:
	session.stop()


func _ship(away: Vector2) -> EntityView:
	var at: Vector2 = screen.player.position + away
	var f := WorldSession.creature(GUID, SHIP, at.x, at.y)
	session.receive(Opcodes.SMSG_OBJECT_CREATE, f)
	session.receive(Opcodes.SMSG_CREATURE_QUERY_RESPONSE, {"entry": SHIP, "found": 1, "name": "La Paciencia", "subname": "Barco de línea",
		"creature_type": 1, "family": "", "rank": 0, "sprite_key": ShipView.SPRITE_KEY, "combat_radius": 0.35,
		"npc_flags": 0, "disposition": Opcodes.CreatureDisposition.CREATURE_PASSIVE})
	return screen.view.views[GUID]


func _teleport(cause: int, to: Vector2) -> void:
	session.receive(Opcodes.SMSG_TELEPORT, {"map_id": screen.view.map_id, "x": to.x, "y": to.y, "facing": 0, "cause": cause})


func test_the_captain_says_where_the_ships_go() -> void:
	session.receive(Opcodes.SMSG_SHIP_ROUTES, {"routes": [
		{"route_id": 3, "name": "Puerto Franco", "zone": "Costa Franca", "min_level": 22, "max_level": 31, "departs_in_s": 40, "duration_s": 25}]})
	var window: ShipWindow = screen.hud.ship_window
	assert_true(window.visible)
	var text: String = window._rows[0]["button"].text
	for part in ["Puerto Franco", "Costa Franca", "22-31", "40 s"]:
		assert_string_contains(text, part)
	window._rows[0]["button"].pressed.emit()
	assert_false(window.visible)


func test_on_board_until_the_arrival() -> void:
	session.receive(Opcodes.SMSG_SHIP_RESULT, {"result": Opcodes.ShipResult.SHIP_PASSAGE, "route_id": 3, "seconds": 40})
	assert_false(screen._travelling)
	session.receive(Opcodes.SMSG_SHIP_RESULT, {"result": Opcodes.ShipResult.SHIP_DEPARTED, "route_id": 3, "seconds": 25})
	assert_true(screen._travelling)
	_teleport(Opcodes.TeleportCause.TELEPORT_SHIP_CROSSING, screen.player.position + Vector2(400, 0))
	assert_true(screen._travelling)
	assert_true(screen.hud.loading.active)
	_teleport(Opcodes.TeleportCause.TELEPORT_SHIP_ARRIVAL, screen.player.position + Vector2(5, 0))
	assert_false(screen._travelling)


func test_a_ship_is_drawn_and_its_passengers_stand_on_it() -> void:
	var ship := _ship(Vector2(0.4, -0.2))
	for i in 12:
		await get_tree().process_frame
	assert_not_null(ship.ship)
	assert_not_null(ship.ship._hull.texture)
	assert_false(ship.swimming)
	var me: EntityView = screen.view.views[1]
	assert_true(me.on_board)
	assert_false(me.swimming)
	ship.push_snapshot(ship.tile_position().x + 40.0, ship.tile_position().y, 1)
	for i in 30:
		await get_tree().process_frame
	assert_false(me.on_board)
	assert_eq(ship.ship.facing, 1)
