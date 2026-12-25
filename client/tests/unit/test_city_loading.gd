extends GutTest
## A whole city must come on screen without stopping the game
## (juego-completo, S6). Without a window there is no graphics card, so this
## measures what the processor does: composing, creating nodes, looking around.

const BUILDINGS := ["house_small", "house_large", "inn", "workshop", "shop", "hall", "tower", "temple"]
const STREET := ["torch", "lamp_post", "barrel", "bench", "crate_a", "tree_oak", "stall_red", "fountain", "campfire", "bush"]
const FRAME_MS := 1000.0 / 60.0
const WALKING_FRAMES := 300


## 64 × 64: walls all around, cobbled streets every 16 tiles and, in each
## block, buildings and things: 16 of the first and 160 of the others.
func _city(cx: int, cy: int) -> Dictionary:
	var ids := {}
	for id in TerrainData.ids():
		ids[TerrainData.code(id)] = id
	var kinds := {}
	for data in JSON.parse_string(FileAccess.get_file_as_string(WorldObjectView.OBJECTS_PATH))["objects"]:
		kinds[data["code"]] = data
	var size := TerrainData.CORNERS
	var corners := PackedByteArray()
	corners.resize(size * size)
	for y in size:
		for x in size:
			var street := x % 16 < 4 or y % 16 < 4
			var wall := x == 1 or y == 1 or x == size - 2 or y == size - 2
			corners[y * size + x] = ids["wall_stone"] if wall else ids["cobble"] if street else ids["grass"]
	var races := ["human", "dwarf", "elf", "gnome", "orc", "troll", "goblin", "undead"]
	var objects := []
	for i in 16:
		var data: Dictionary = kinds["build_%s_%s" % [races[(i + cx * 3 + cy) % 8], BUILDINGS[i % 8]]]
		var foot: Array = data["footprint"]
		var at := Vector2(i % 4 * 16 + 10 + (0.5 if int(foot[0]) % 2 else 0.0), i / 4 * 16 + 11)
		for y in range(at.y - foot[1] + 1, at.y):
			for x in range(int(at.x - foot[0] / 2.0) + 1, int(at.x + foot[0] / 2.0)):
				corners[y * size + x] = ids["foundation"]
		objects.append({"kind": int(data["id"]), "x": cx * 64 + at.x, "y": cy * 64 + at.y})
	for i in 160:
		objects.append({"kind": int(kinds[STREET[i % STREET.size()]]["id"]), "x": cx * 64 + 2.5 + i % 20 * 3, "y": cy * 64 + 3.5 + i / 20 * 7.5})
	return {"map_id": 0, "cx": cx, "cy": cy, "version": 1, "corners": corners, "objects": objects, "decal_seed": 7}


func _percentile(values: Array, part: float) -> float:
	values.sort()
	return values[int((values.size() - 1) * part)]


func test_a_city_loads_without_stopping_a_frame() -> void:
	# The computer can be busy with something else: the best of three, each new.
	var best := {}
	for attempt in 3:
		var measured: Dictionary = await _load_and_walk()
		for key in measured:
			best[key] = minf(best.get(key, INF), measured[key])
	gut.p("CITY 4 chunks, %d objects: ready in %.1f s; a frame while loading: median %.2f ms, 99%% %.2f ms, worst %.2f ms; animating, fading and lighting, per frame: median %.2f ms, worst %.2f ms" % [
		4 * 176, best["ready_s"], best["median"], best["p99"], best["worst"], best["walk_median"], best["walk_worst"]])
	assert_lt(best["p99"], FRAME_MS / 2)
	assert_lt(best["worst"], FRAME_MS)
	assert_lt(best["walk_worst"], FRAME_MS / 4)


## Four chunks of city arrive at once, and then the player walks at night.
func _load_and_walk() -> Dictionary:
	var world := WorldView.new()
	world.set_in_background(true)
	add_child(world)
	var player := Node2D.new()
	player.position = Vector2(32, 34) * 32
	world.entities.add_child(player)
	player.add_child(world.camera)
	var night := CanvasModulate.new()
	night.color = Color(0.3, 0.32, 0.5)
	world.add_child(night)
	world.set_process(false)
	world._entered = true  # the budget of someone already playing, the strict one
	var chunks: Array = []
	for i in 4:
		chunks.append(_city(i % 2, i / 2))

	var start := Time.get_ticks_msec()
	for chunk in chunks:
		world.add_chunk(chunk)
	var building: Array = []
	while not world._build_queue.is_empty() and Time.get_ticks_msec() - start < 60000:
		var frame := Time.get_ticks_usec()
		world._process(0.016)
		building.append((Time.get_ticks_usec() - frame) / 1000.0)
		await get_tree().process_frame
	var took := (Time.get_ticks_msec() - start) / 1000.0
	assert_true(world._build_queue.is_empty(), "the four chunks are complete")
	assert_eq(world.entities.get_child_count(), 1 + 4 * 176)

	var director: WorldObjectDirector = world.get_node("ObjectDirector")
	director.set_process(false)
	var walking: Array = []
	for i in WALKING_FRAMES:
		player.position += Vector2(3, 0) if i % 100 < 50 else Vector2(-3, 0)
		var frame := Time.get_ticks_usec()
		director._process(0.016)
		walking.append((Time.get_ticks_usec() - frame) / 1000.0)
	assert_between(director.lights_on(), 1, WorldObjectDirector.MAX_LIGHTS)
	world.free()
	return {"ready_s": took, "median": _percentile(building, 0.5), "p99": _percentile(building, 0.99), "worst": building.max(),
		"walk_median": _percentile(walking, 0.5), "walk_worst": walking.max()}
