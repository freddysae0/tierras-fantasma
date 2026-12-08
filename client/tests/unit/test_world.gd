extends GutTest
## C3 and C4: terrain rule, movement, prediction and reconciliation, chunk
## cache and the world messages, against the simulated server.

const MockWorld := preload("res://dev/mock_world.gd")
const MockServer := preload("res://dev/mock_server.gd")
const TransportMock := preload("res://dev/transport_mock.gd")
const CASES := "../shared/protocol/movement_cases.json"

var grass: int
var dirt: int
var water: int


func before_all() -> void:
	for id in TerrainData.ids():
		match TerrainData.code(id):
			"grass": grass = id
			"dirt": dirt = id
			"water_deep": water = id


# --- Terrain ------------------------------------------------------------------

func test_four_equal_corners_use_the_texture() -> void:
	assert_eq(TerrainData.resolve(grass, grass, grass, grass), {"terrain": grass})


func test_two_terrains_with_a_pair_use_the_corner_mask() -> void:
	# grass over dirt: TL and BR are grass -> 1 + 8 = 9.
	var r := TerrainData.resolve(grass, dirt, dirt, grass)
	assert_eq(r["mask"], 9)
	assert_eq(TerrainData.pair(r["pair"])["art"], "grass_dirt")
	# The same tile seen from the other terrain gives the complementary mask.
	assert_eq(TerrainData.resolve(dirt, grass, grass, dirt)["mask"], 6)


func test_pairs_without_art_are_blended_by_layers_not_a_whole_tile() -> void:
	# grass next to deep water has no drawn transition: no stair steps.
	assert_eq(TerrainData.resolve(grass, water, water, water), {"blend": [grass, water, water, water]})
	var tiles := TerrainTileSet.new()
	var a := tiles.source_for(TerrainData.resolve(grass, water, water, water))
	assert_eq(a, tiles.source_for(TerrainData.resolve(grass, water, water, water)), "cached")
	assert_ne(a, tiles.source_for({"terrain": water}))


func test_blend_layers_go_from_water_up() -> void:
	var tiles := TerrainTileSet.new()
	assert_eq(tiles.layers_for([grass, water, dirt, water]), [water, dirt, grass])
	# The mask of a layer covers its corners and those of every layer above it.
	assert_eq(TerrainTileSet.layer_mask([grass, water, dirt, water], [water, dirt, grass], 1), 1 + 4)


func test_atlas_cell_continues_the_texture_across_tiles() -> void:
	assert_eq(TerrainTileSet.atlas_cell(5, 2), Vector2i(1, 2))
	assert_eq(TerrainTileSet.atlas_cell(-1, -5), Vector2i(3, 3))


func test_tileset_creates_sources_on_demand_and_reuses_them() -> void:
	var tiles := TerrainTileSet.new()
	var a := tiles.source_for({"terrain": grass})
	var b := tiles.source_for({"terrain": grass})
	var c := tiles.source_for(TerrainData.resolve(grass, dirt, dirt, dirt))
	assert_eq(a, b)
	assert_ne(a, c)
	assert_eq(tiles.source_count(), 2)


# --- Movement (shared cases) -------------------------------------------------

func test_shared_movement_cases() -> void:
	var path := ProjectSettings.globalize_path("res://").path_join(CASES).simplify_path()
	var data: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(path))
	assert_eq(data["tick_seconds"], Movement.TICK_SECONDS)
	var rows: Array = data["map"]
	var walkable := func(tx: int, ty: int) -> bool:
		return ty >= 0 and ty < rows.size() and tx >= 0 and tx < rows[ty].length() and rows[ty][tx] == "."
	for case in data["cases"]:
		var pos := Vector2(case["start"][0], case["start"][1])
		for direction in case["inputs"]:
			pos = Movement.step(pos, int(direction), case["speed"], walkable)
		assert_almost_eq(pos.x, float(case["expected"][0]), 0.0001, case["name"] + " x")
		assert_almost_eq(pos.y, float(case["expected"][1]), 0.0001, case["name"] + " y")


func test_direction_from_vector() -> void:
	assert_eq(Movement.direction_from_vector(Vector2(0, -1)), 1)
	assert_eq(Movement.direction_from_vector(Vector2(1, 0)), 3)
	assert_eq(Movement.direction_from_vector(Vector2(1, 1)), 4)
	assert_eq(Movement.direction_from_vector(Vector2(-1, -1)), 8)
	assert_eq(Movement.direction_from_vector(Vector2.ZERO), 0)


# --- Prediction and reconciliation ------------------------------------------

func test_prediction_moves_at_once_and_sends_inputs() -> void:
	var sent: Array = []
	var p := LocalPlayer.new(Vector2(10, 10), 4.0)
	p.send = func(op: int, f: Dictionary, ch: int) -> void: sent.append([op, f, ch])
	p.tick(3)
	p.tick(3)
	assert_almost_eq(p.position.x, 10.4, 0.0001)
	assert_eq(sent.size(), 2)
	var expected := {"sequence": 2, "direction": 3}
	if Movement.rules_v2():
		expected["flags"] = 0
	assert_eq(sent[1][1], expected)
	assert_eq(sent[1][2], Transport.CHANNEL_RELIABLE, "inputs go reliable (21): unreliable ones get dropped under congestion")


func test_standing_still_sends_one_stop_then_nothing() -> void:
	var sent: Array = []
	var p := LocalPlayer.new(Vector2(10, 10), 4.0)
	p.send = func(op: int, f: Dictionary, ch: int) -> void: sent.append(f)
	p.tick(3)
	p.tick(0)
	p.tick(0)
	p.tick(0)
	assert_eq(sent.size(), 2, "the stop is sent once")


func test_reconciliation_replays_unacknowledged_inputs() -> void:
	var p := LocalPlayer.new(Vector2(10, 10), 4.0)
	for i in 5:
		p.tick(3)  # predicted x = 11.0
	# The server processed only the first 2 inputs and agrees with them.
	p.acknowledge(2, Vector2(10.4, 10), 4.0)
	assert_almost_eq(p.position.x, 11.0, 0.0001)
	assert_eq(p.pending.size(), 3)
	assert_eq(p.corrections, 0)


func test_reconciliation_corrects_a_wrong_prediction() -> void:
	var p := LocalPlayer.new(Vector2(10, 10), 4.0)
	for i in 3:
		p.tick(3)
	# The server says we were blocked at 10.2 after input 3.
	p.acknowledge(3, Vector2(10.2, 10), 4.0)
	assert_almost_eq(p.position.x, 10.2, 0.0001)
	assert_eq(p.corrections, 1)
	assert_eq(p.pending.size(), 0)


# --- Chunks -------------------------------------------------------------------

func test_mock_world_is_deterministic_and_the_start_is_walkable() -> void:
	var a := MockWorld.new(1347, [Vector2(32.5, 32.5)])
	var b := MockWorld.new(1347, [Vector2(32.5, 32.5)])
	assert_eq(a.chunk(1, 0, 0)["corners"], b.chunk(1, 0, 0)["corners"])
	assert_eq(a.chunk(1, 0, 0)["corners"].size(), 65 * 65)
	assert_true(a.is_walkable(1, 32, 32))


func test_chunk_cache_round_trip_and_version() -> void:
	var cache := ChunkCache.new("user://test_chunk_cache")
	cache.clear()
	var fields := MockWorld.new().chunk(1, 2, -1)
	cache.save_chunk(fields)
	assert_eq(cache.load_chunk(1, 2, -1, fields["version"])["corners"], fields["corners"])
	assert_null(cache.load_chunk(1, 2, -1, fields["version"] + 1), "another version is not reused")
	assert_null(cache.load_chunk(1, 9, 9, 1))
	cache.clear()


func test_world_messages_against_the_mock() -> void:
	var server := MockServer.new()
	var world := TransportMock.new(server)
	world.connect_to("127.0.0.1", 7410)
	world.poll()
	# Skip the auth steps: the mock trusts conn state set here.
	world.conn["account"] = "prueba"
	world.conn["state"] = Opcodes.STATE_AUTHENTICATED
	var cache := ChunkCache.new("user://test_chunk_cache")
	cache.clear()
	var controller := WorldController.new(world, cache)
	var chunks: Array = []
	var created: Array = []
	controller.chunk_ready.connect(func(f: Dictionary) -> void: chunks.append(f))
	controller.object_created.connect(func(f: Dictionary) -> void: created.append(f))
	world.send_fields(Opcodes.CMSG_PLAYER_LOGIN, {"guid": 1})
	for i in 3:
		world.poll()
	assert_eq(chunks.size(), 9, "3 × 3 chunks around the player")
	assert_eq(controller.chunks_downloaded, 9)
	assert_eq(created[0]["guid"], 1, "our character is created first")
	assert_gt(created.size(), 1, "and the entities around")
	# Second login: everything comes from the cache.
	world.send_fields(Opcodes.CMSG_LOGOUT_REQUEST, {})
	world.poll()
	chunks.clear()
	world.send_fields(Opcodes.CMSG_PLAYER_LOGIN, {"guid": 1})
	for i in 3:
		world.poll()
	assert_eq(chunks.size(), 9)
	assert_eq(controller.chunks_from_cache, 9)
	cache.clear()


func test_server_moves_us_with_the_same_rule() -> void:
	var server := MockServer.new()
	var conn := {"account": "prueba", "state": Opcodes.STATE_AUTHENTICATED}
	server.handle(Opcodes.CMSG_PLAYER_LOGIN, {"guid": 1}, conn)
	var start := Vector2(conn["character"]["x"], conn["character"]["y"])
	var p := LocalPlayer.new(start, MockServer.PLAYER_SPEED)
	p.is_walkable = func(tx: int, ty: int) -> bool: return server.world.is_walkable(1, tx, ty)
	p.send = func(op: int, f: Dictionary, _ch: int) -> void: server.handle(op, f, conn)
	for i in 6:
		p.tick(3)
	var acks: Array = []
	var now := 0
	server.update(conn, now)
	for i in 6:
		now += 50
		for reply in server.update(conn, now):
			if reply[0] == Opcodes.SMSG_MOVE_ACK:
				acks.append(reply[1])
	assert_eq(acks.size(), 6)
	p.acknowledge(acks.back()["sequence"], Vector2(acks.back()["x"], acks.back()["y"]), acks.back()["speed"])
	assert_eq(p.corrections, 0, "prediction and server agree")


# --- Click-to-move routes -----------------------------------------------------

func test_route_goes_around_a_wall() -> void:
	# A wall at x = 5 from far above down to y = 8: the only way is below.
	var walkable := func(tx: int, ty: int) -> bool: return not (tx == 5 and ty <= 8)
	var route := Pathfinder.find_path(Vector2(2.5, 2.5), Vector2(8.5, 2.5), walkable)
	assert_false(route.is_empty())
	assert_eq(route.back(), Vector2(8.5, 2.5), "ends where the player clicked")
	for p in route:
		assert_true(walkable.call(floori(p.x), floori(p.y)), "every waypoint is walkable")
	assert_true(route.any(func(p: Vector2) -> bool: return p.y > 8.0), "it goes below the wall")


func test_no_route_to_an_unwalkable_tile() -> void:
	var walkable := func(tx: int, ty: int) -> bool: return tx != 9
	assert_true(Pathfinder.find_path(Vector2(1.5, 1.5), Vector2(9.5, 1.5), walkable).is_empty())


func test_same_tile_goes_straight_to_the_point() -> void:
	var route := Pathfinder.find_path(Vector2(1.2, 1.2), Vector2(1.8, 1.7), func(_x: int, _y: int) -> bool: return true)
	assert_eq(route, [Vector2(1.8, 1.7)] as Array[Vector2])


func test_world_map_knows_cached_chunks_only() -> void:
	var cache := ChunkCache.new("user://test_chunk_cache_map")
	cache.clear()
	cache.save_chunk(MockWorld.new().chunk(1, 3, 4))
	var view := WorldView.new()
	add_child_autofree(view)
	view.map_id = 1
	var map := WorldMapWindow.new()
	map.view = view
	map.cache = cache
	var known := map.known_chunks()
	assert_eq(known.keys(), [Vector2i(3, 4)])
	cache.clear()


func test_old_acks_are_ignored() -> void:
	var p := LocalPlayer.new(Vector2(10, 10), 4.0)
	for i in 4:
		p.tick(3)
	p.acknowledge(3, Vector2(10.6, 10), 4.0)
	var after := p.position
	p.acknowledge(2, Vector2(0, 0), 4.0)  # late, unreliable channel
	assert_eq(p.position, after, "an older ACK changes nothing")


func test_teleport_resets_the_prediction() -> void:
	var p := LocalPlayer.new(Vector2(10, 10), 4.0)
	for i in 3:
		p.tick(3)
	p.teleport(Vector2(200, 300), 0)
	assert_eq(p.position, Vector2(200, 300))
	assert_eq(p.pending.size(), 0)
	p.acknowledge(3, Vector2(10.6, 10), 4.0)  # an ACK from before the teleport
	assert_eq(p.position, Vector2(200, 300), "ignored")
	p.tick(3)
	p.acknowledge(4, Vector2(200.2, 300), 4.0)
	assert_almost_eq(p.position.x, 200.2, 0.0001)
	assert_eq(p.corrections, 0)


# --- Rules v2 (proposed): run and swim ------------------------------------------

func test_proposed_run_and_swim_cases() -> void:
	var path := ProjectSettings.globalize_path("res://").path_join(CASES).simplify_path()
	var data: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(path))["proposed_v2"]
	assert_eq(data["run_factor"], Movement.RUN_FACTOR)
	assert_eq(data["swim_factor"], Movement.SWIM_FACTOR)
	var rows: Array = data["map"]
	var cell := func(tx: int, ty: int) -> String:
		return rows[ty][tx] if ty >= 0 and ty < rows.size() and tx >= 0 and tx < rows[ty].length() else "#"
	var walkable := func(tx: int, ty: int) -> bool: return cell.call(tx, ty) != "#"
	var water := func(tx: int, ty: int) -> bool: return cell.call(tx, ty) == "~"
	for case in data["cases"]:
		var pos := Vector2(case["start"][0], case["start"][1])
		for input in case["inputs"]:
			pos = Movement.step(pos, int(input[0]), case["speed"], walkable, Movement.TICK_SECONDS, int(input[1]), water)
		assert_almost_eq(pos.x, float(case["expected"][0]), 0.0001, case["name"] + " x")
		assert_almost_eq(pos.y, float(case["expected"][1]), 0.0001, case["name"] + " y")


func test_v1_protocol_sends_no_flags_and_does_not_run() -> void:
	if Movement.rules_v2():
		pending("the protocol already has rules v2")
		return
	var sent: Array = []
	var p := LocalPlayer.new(Vector2(10, 10), 4.0)
	p.running = true
	p.is_water = func(_x: int, _y: int) -> bool: return true
	p.send = func(_op: int, f: Dictionary, _ch: int) -> void: sent.append(f)
	p.tick(3)
	assert_false(sent[0].has("flags"), "no field the server does not know")
	assert_almost_eq(p.position.x, 10.2, 0.0001, "same speed as the server: no running, no swimming slowdown yet")


func test_water_tiles_are_swim_terrain() -> void:
	assert_true(TerrainData.is_swim(water))
	assert_false(TerrainData.is_swim(grass))


func test_running_ack_with_effective_speed_is_not_a_correction() -> void:
	if not Movement.rules_v2():
		pending("needs movement v2 in the protocol")
		return
	var p := LocalPlayer.new(Vector2(10, 10), 4.0)
	p.send = func(_op: int, _f: Dictionary, _ch: int) -> void: pass
	p.running = true
	p.tick(3)
	p.tick(3)
	# The server answers the first input with the speed it used: base × run.
	var effective := 4.0 * Movement.RUN_FACTOR
	p.acknowledge(1, Vector2(10 + effective * Movement.TICK_SECONDS, 10), effective)
	assert_almost_eq(p.speed, 4.0, 0.0001, "the base speed stays the base")
	assert_eq(p.corrections, 0)
	p.tick(3)
	assert_almost_eq(p.position.x, 10 + 3 * effective * Movement.TICK_SECONDS, 0.0001)


# --- Names over the units -----------------------------------------------------

func _npc_fields(guid: int, entity_name: String, x: float, type: int = Opcodes.ObjectType.OBJECT_NPC) -> Dictionary:
	return {"guid": guid, "type": type, "template_id": 1, "name": entity_name, "level": 5, "faction": 0,
		"race_id": 1, "class_id": 1, "body_type": 0, "skin_tone": 0, "head": 0, "hair_style": 0,
		"hair_color": 0, "beard": 0, "x": x, "y": 10.0, "facing": 0, "speed": 4.0}


func test_overlapping_names_show_only_one_and_hover_shows_the_title() -> void:
	var view := WorldView.new()
	add_child_autofree(view)
	var a := EntityView.new()
	var b := EntityView.new()
	var node := EntityView.new()
	for pair in [[a, _npc_fields(1, "Ragnhild Cuentaplata", 10.0)], [b, _npc_fields(2, "Martín el Herrero", 10.3)],
			[node, _npc_fields(3, "Veta de estaño", 20.0, Opcodes.ObjectType.OBJECT_GAMEOBJECT)]]:
		pair[0].setup(pair[1], false)
		view.entities.add_child(pair[0])
		view.views[pair[1]["guid"]] = pair[0]
	a.apply_creature_template({"name": "Ragnhild Cuentaplata", "subname": "Banquera", "sprite_key": "npc/banker"})
	view._place_names()
	assert_ne(a._name_label.visible, b._name_label.visible, "two names in the same place: one shows")
	assert_false(node._name_label.visible, "a gathering node has no name until hovered")
	assert_false(a._name_label.text.contains("Banquera"), "the title only on hover or target")
	view.hovered_guid = 1
	view.target_guid = 3
	view._place_names()
	assert_true(a._name_label.visible)
	assert_true(a._name_label.text.contains("<Banquera>"))
	assert_true(node._name_label.visible)
