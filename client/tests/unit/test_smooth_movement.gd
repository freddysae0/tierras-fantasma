extends GutTest
## Q5: what is drawn moves smoothly (calidad-del-juego.md, S12 to S14).

const WorldSession := preload("res://tests/support/world_session.gd")
const MockWorld := preload("res://dev/mock_world.gd")
const PIXELS := float(TerrainData.TILE_PIXELS)
const STEP_LIMIT_MS := 8.0
## Tries of each step, and what _yardstick() lasts in the reference computer
## with nothing else running.
const TRIES := 6
const YARDSTICK_MS := 11.2

var session: RefCounted


func before_each() -> void:
	session = WorldSession.new(self)


func after_each() -> void:
	Input.action_release("move_right")
	session.stop()


# --- S12: our own character ---------------------------------------------------

## Walks east at [param fps] for a second; returns the pixels moved per frame.
func _walk(screen: Node, fps: float) -> Array[float]:
	var server_position: Vector2 = screen.player.position
	var inputs: Array = []
	screen.player.send = func(_op: int, f: Dictionary, _ch: int) -> void: inputs.append(f)
	var moved: Array[float] = []
	Input.action_press("move_right")
	for i in int(fps):
		while not inputs.is_empty():  # the server agrees with every input
			var f: Dictionary = inputs.pop_front()
			server_position = Movement.step(server_position, f["direction"], screen.player.speed, screen.view.is_walkable)
			screen.player.acknowledge(f["sequence"], server_position, screen.player.speed)
		var before: float = screen.player_view.position.x
		screen._process(1.0 / fps)
		moved.append(screen.player_view.position.x - before)
	Input.action_release("move_right")
	return moved


func test_our_character_advances_in_every_frame_at_a_constant_speed() -> void:
	var screen: Node = await session.start()
	for fps in [60.0, 86.0, 144.0]:
		var moved := _walk(screen, fps)
		var expected: float = screen.player.speed * PIXELS / fps
		# The first tick starts up to 50 ms after the key.
		for i in range(ceili(fps * Movement.TICK_SECONDS) + 1, moved.size()):
			if absf(moved[i] - expected) > 0.1:
				fail_test("%d fps, frame %d: %.2f px instead of %.2f" % [fps, i, moved[i], expected])
				return
		for i in 20:
			screen._process(1.0 / fps)  # stops before the next one
	pass_test("the same distance in every frame")


func test_drawing_between_ticks_does_not_change_what_is_sent() -> void:
	var p := LocalPlayer.new(Vector2(10, 10), 4.0)
	var sent: Array = []
	p.send = func(_op: int, f: Dictionary, _ch: int) -> void: sent.append([f["sequence"], f["direction"]])
	for i in 6:
		p.advance(0.025, func() -> int: return 3)
	assert_eq(sent, [[1, 3], [2, 3], [3, 3]], "one input per 50 ms tick")
	assert_almost_eq(p.position.x, 10.6, 0.0001, "the predicted position is the tick's")
	assert_almost_eq(p.drawn_position().x, 10.4, 0.0001, "drawn one tick behind")
	p.advance(0.025, func() -> int: return 3)
	assert_almost_eq(p.drawn_position().x, 10.5, 0.0001, "and half way in the middle of the tick")


func test_a_small_correction_is_smoothed_and_a_teleport_is_not() -> void:
	var p := LocalPlayer.new(Vector2(10, 10), 4.0)
	p.advance(0.05, func() -> int: return 3)
	var before: Vector2 = p.drawn_position()
	p.acknowledge(1, Vector2(10.2, 10.3), 4.0)
	assert_eq(p.position, Vector2(10.2, 10.3), "the game uses the server's position at once")
	assert_almost_eq(p.drawn_position().distance_to(before), 0.0, 0.0001, "the drawing does not jump")
	for i in 30:
		p.advance(1.0 / 60.0, func() -> int: return 0)
	assert_almost_eq(p.drawn_position().distance_to(p.position), 0.0, 0.01, "and it gets there")
	p.teleport(Vector2(200, 300), 0)
	assert_eq(p.drawn_position(), Vector2(200, 300))


## The push of a boss: 20 times a second, a bit further, with the sequence of
## the last input, because we send none.
func _push(p: LocalPlayer, sequence: int) -> void:
	var from := p.position
	var drawn := p.drawn_position().x
	var widest := 0.0
	for i in 60:  # one second
		if i % 3 == 0:
			p.acknowledge(sequence, p.position + Vector2(0.15, 0), 4.0)
		p.advance(1.0 / 60.0, func() -> int: return 0)
		assert_gte(p.drawn_position().x, drawn - 0.0001, "never backwards")
		widest = maxf(widest, p.drawn_position().x - drawn)
		drawn = p.drawn_position().x
	assert_almost_eq(p.position.x, from.x + 3.0, 0.001, "it is where the server says")
	assert_lt(widest, 0.075, "in small steps, not in one of 0.15 every three frames")


func test_a_push_moves_who_stands_still_and_smoothly() -> void:
	var p := LocalPlayer.new(Vector2(10, 10), 4.0)
	_push(p, 0)  # we have just come in: nothing sent yet
	p.tick(3)
	for i in 30:  # it stops: that is an input too
		p.advance(1.0 / 60.0, func() -> int: return 0)
	p.acknowledge(2, p.position, 4.0)
	_push(p, 2)
	assert_eq(p.speed, 4.0)


func test_a_push_after_a_teleport_is_told_from_an_ack_from_before() -> void:
	var p := LocalPlayer.new(Vector2(10, 10), 4.0)
	p.tick(3)
	p.teleport(Vector2(200, 300), 0)
	p.acknowledge(1, Vector2(10.2, 10), 4.0)
	assert_eq(p.position, Vector2(200, 300), "from where we were")
	p.acknowledge(1, Vector2(200.15, 300), 4.0)
	assert_eq(p.position, Vector2(200.15, 300))


# --- S13: stalls and bursts -----------------------------------------------------

## A chunk with every terrain mixed (the worst case to draw) and many objects.
func _busy_chunk(cx: int, seed_value: int) -> Dictionary:
	var rng := RandomNumberGenerator.new()
	rng.seed = seed_value
	var ids := TerrainData.ids()
	var corners := PackedByteArray()
	corners.resize(TerrainData.CORNERS * TerrainData.CORNERS)
	var patches := {}
	for y in TerrainData.CORNERS:
		for x in TerrainData.CORNERS:
			var patch := Vector2i(x / 9, y / 9)
			if not patches.has(patch):
				patches[patch] = ids[rng.randi() % ids.size()]
			corners[y * TerrainData.CORNERS + x] = patches[patch]
	var objects := []
	for i in 200:
		objects.append({"kind": 1 + i % 8, "x": cx * 64.0 + rng.randf() * 64.0, "y": rng.randf() * 64.0})
	return {"map_id": 1, "cx": cx, "cy": 0, "version": 1, "decal_seed": seed_value, "corners": corners, "objects": objects}


## The slowest step of [param work]. The computer can be busy with something
## else, so it is the best of three tries, each with everything new to load.
func _slowest_step(work: Callable) -> float:
	var best := INF
	for attempt in 3:
		best = minf(best, await work.call(attempt))
	return best


func test_pictures_read_in_another_thread_are_the_same() -> void:
	for path in ["res://assets/terrain/terrain.water_deep#0.png", "res://assets/terrain/terrain.dirt.png", "res://assets/nature/nature.oak.png"]:
		var read := TextureQueue.read_image(path)
		assert_not_null(read, path)
		var shown: Image = load(path).get_image()
		if read != null:
			read.convert(shown.get_format())
			assert_eq(read.get_size(), shown.get_size())
			assert_true(read.get_data() == shown.get_data(), path)
	assert_null(TextureQueue.read_image("res://no_such_picture.png"))


func test_no_step_of_loading_a_chunk_takes_more_than_8_ms() -> void:
	var slowest := await _slowest_step(func(attempt: int) -> float:
		var view := WorldView.new()
		view.set_in_background(true)
		add_child(view)
		var start := Time.get_ticks_usec()
		view.add_chunk(_busy_chunk(0, 100 + attempt))
		var worst := (Time.get_ticks_usec() - start) / 1000.0
		var until := Time.get_ticks_msec() + 20000
		while view.pending_chunks() > 0 and Time.get_ticks_msec() < until:
			await get_tree().process_frame
			worst = maxf(worst, view.last_build_ms)
		assert_eq(view.pending_chunks(), 0, "the chunk gets finished")
		assert_true(view.chunk_built_at(Vector2(5, 5)))
		view.free()
		return worst)
	assert_lt(slowest, STEP_LIMIT_MS)


func test_reading_chunks_from_the_disk_does_not_stop_the_game() -> void:
	var cache := ChunkCache.new("user://test_chunk_cache_smooth")
	cache.clear()
	var announced := []
	for i in 9:
		cache.save_chunk(_busy_chunk(i, 50 + i))
		announced.append({"cx": i, "cy": 0, "version": 1})
	await session.start()
	var controller := WorldController.new(Game.world, cache)
	controller.in_background = true
	var arrived := []
	controller.chunk_ready.connect(func(f: Dictionary) -> void: arrived.append(f["cx"]))
	var slowest := await _slowest_step(func(_attempt: int) -> float:
		arrived.clear()
		var start := Time.get_ticks_usec()
		controller._on_available({"map_id": 1, "chunks": announced})
		var worst := (Time.get_ticks_usec() - start) / 1000.0
		var until := Time.get_ticks_msec() + 5000
		while arrived.size() < 9 and Time.get_ticks_msec() < until:
			await get_tree().process_frame
			start = Time.get_ticks_usec()
			controller.poll()
			worst = maxf(worst, (Time.get_ticks_usec() - start) / 1000.0)
		assert_eq(arrived.size(), 9)
		return worst)
	assert_lt(slowest, STEP_LIMIT_MS)
	# The player moved on while they were being read: the far ones are dropped.
	arrived.clear()
	controller._on_available({"map_id": 1, "chunks": announced.slice(0, 5)})
	controller._on_available({"map_id": 1, "chunks": announced.slice(4, 5)})
	controller.close()
	controller.poll()
	assert_does_not_have(arrived, 0)
	cache.clear()


## A group of players that comes into sight, waiting for their art.
func _group() -> WorldView:
	var view := WorldView.new()
	view.set_in_background(true)
	view.set_process(false)  # each step is ours
	add_child(view)
	for i in 12:
		var fields := WorldSession.creature(100 + i, 0, 5.0 + i, 5.0)
		fields.merge({"type": Opcodes.ObjectType.OBJECT_PLAYER, "race_id": 1 + i % 8, "head": i % 2, "hair_style": i % 5, "body_type": i % 2}, true)
		view.create_entity(fields, false)
	return view


## Always the same work, of the kind that showing somebody takes: what it lasts
## now says how busy the computer is.
func _yardstick() -> void:
	var picture := Image.create(512, 512, false, Image.FORMAT_RGBA8)
	for i in 64:
		picture.fill_rect(Rect2i(i * 7, i * 5, 60, 90), Color.from_hsv(i / 64.0, 0.7, 0.8))
	picture.load_png_from_buffer(picture.save_png_to_buffer())


## Milliseconds that each step of [param attempt] would last with the computer
## free. It is given func(step: Callable), to run each one with. Of each step,
## the fastest try counts: the others were interrupted.
func _costs(attempt: Callable) -> Array[float]:
	var fastest: Array[float] = []
	var yardstick := [INF]  # an array: a lambda cannot change the number
	for i in TRIES:
		var steps: Array[float] = []
		var time := func(step: Callable) -> void:
			var start := Time.get_ticks_usec()
			step.call()
			steps.append((Time.get_ticks_usec() - start) / 1000.0)
			start = Time.get_ticks_usec()
			_yardstick()
			yardstick[0] = minf(yardstick[0], (Time.get_ticks_usec() - start) / 1000.0)
		await attempt.call(time)
		for j in steps.size():
			if j < fastest.size():
				fastest[j] = minf(fastest[j], steps[j])
			else:
				fastest.append(steps[j])
	for j in fastest.size():
		fastest[j] *= YARDSTICK_MS / yardstick[0]
	return fastest


## A frame creates one texture, or puts art on until the budget is spent, which
## can end with one more person (the next test): that is the longest one.
func test_no_step_of_showing_entities_takes_more_than_8_ms() -> void:
	var textures := {}  # number of step -> true
	var costs: Array[float] = await _costs(func(time: Callable) -> void:
		var view := _group()
		var step := 0
		for e: EntityView in view.views.values():
			while not view._textures.prepare(e.art_paths()):
				while view._textures._task != -1 and not WorkerThreadPool.is_task_completed(view._textures._task):
					await get_tree().process_frame  # another thread is reading the files
				time.call(view._textures.collect)
				textures[step] = true
				step += 1
			time.call(e.put_art_on)
			step += 1
		time.call(view.create_entity.bind(WorldSession.creature(500, 0, 5.0, 5.0), false))
		assert_eq(view.pending_entities(), 1, "everybody gets drawn but the last one")
		view.free())
	assert_gt(textures.size(), 12)
	var texture := 0.0
	var other := 0.0
	for i in costs.size():
		if textures.has(i):
			texture = maxf(texture, costs[i])
		else:
			other = maxf(other, costs[i])
	gut.p("a texture %.1f ms, a person %.1f ms" % [texture, other])
	assert_lt(maxf(texture, WorldView.BUILD_BUDGET_MS) + other, STEP_LIMIT_MS)


func test_a_frame_creates_one_texture_and_nothing_once_the_budget_is_spent() -> void:
	var view := _group()
	var until := Time.get_ticks_msec() + 20000
	while view.pending_entities() > 0 and Time.get_ticks_msec() < until:
		await get_tree().process_frame
		var waiting := view.pending_entities()
		var created: int = view._textures._loaded.size()
		view._put_art_on(Time.get_ticks_usec() - 1)
		assert_eq(view.pending_entities(), waiting, "nothing without time left")
		view._process(0.0)
		assert_lte(view._textures._loaded.size(), created + 1, "one texture")
	for e: EntityView in view.views.values():
		assert_gt(e._preview._layers.size(), 0, "everybody gets drawn")
	view.free()


## If a frame created three textures, the test above would fail.
func test_the_measure_notices_when_the_work_grows() -> void:
	var paths := LpcCharacter.texture_paths(1, {}).slice(0, 3)
	var costs: Array[float] = await _costs(func(time: Callable) -> void:
		time.call(func() -> void:
			for path in paths:
				ResourceLoader.load(path, "", ResourceLoader.CACHE_MODE_IGNORE)))
	assert_gt(costs[0], STEP_LIMIT_MS)


## Most inputs that reach the server in any second if it stops reading for
## [param stall] seconds and then finds all the waiting ones together. Its
## limit is 30 (Movement.MaxInputsPerSecond): it drops the others.
func _most_per_second(stall: float) -> int:
	const FRAME := 1.0 / 60.0
	var p := LocalPlayer.new(Vector2(10, 10), 4.0)
	var sent: Array = []  # [sequence] not read by the server yet
	var arrivals: Array = []
	p.send = func(_op: int, f: Dictionary, _ch: int) -> void: sent.append(f["sequence"])
	var now := 0.0
	while now < 1.0 + stall + 3.0:
		now += FRAME
		p.advance(FRAME, func() -> int: return 3)
		if now > 1.0 and now < 1.0 + stall:
			continue
		for i in sent.size():
			arrivals.append(now)
		if not sent.is_empty():
			p.acknowledge(sent.back(), p.position, 4.0)
			sent.clear()
	var most := 0
	for from in arrivals:
		most = maxi(most, arrivals.filter(func(at: float) -> bool: return at >= from and at < from + 1.0).size())
	var last_second := arrivals.filter(func(at: float) -> bool: return at > now - 1.0).size()
	assert_between(last_second, 19, 21, "walking normally in the end (stall of %.1f s)" % stall)
	return most


func test_never_more_than_30_inputs_per_second_after_a_stall() -> void:
	for stall in [0.0, 0.2, 0.5, 0.9, 1.5, 3.7, 10.0]:
		assert_lte(_most_per_second(stall), 30, "after %.1f s" % stall)


func test_a_long_frame_does_not_send_a_burst() -> void:
	var p := LocalPlayer.new(Vector2(10, 10), 4.0)
	var sent: Array = []
	p.send = func(_op: int, f: Dictionary, _ch: int) -> void: sent.append(f["sequence"])
	p.advance(3.5, func() -> int: return 3)
	assert_lte(sent.size(), 3)


func test_inputs_go_out_again_even_if_the_last_answer_was_lost() -> void:
	var p := LocalPlayer.new(Vector2(10, 10), 4.0)
	var sent: Array = []
	p.send = func(_op: int, f: Dictionary, _ch: int) -> void: sent.append(f["sequence"])
	for i in 60:
		p.advance(1.0 / 60.0, func() -> int: return 3)
	var before := sent.size()
	for i in 60:
		p.advance(1.0 / 60.0, func() -> int: return 3)
	assert_gt(sent.size(), before, "asks again now and then, so it can never get stuck")


# --- S14: the others --------------------------------------------------------------

## Feeds [param updates] ([msec, x, server_tick]) in real time to a view and
## returns the worst movement in a frame, in pixels over what its speed allows.
func _worst_excess(updates: Array, speed: float) -> float:
	var view := WorldView.new()
	add_child_autofree(view)
	var e := view.create_entity(WorldSession.creature(7, 0, 10.0, 10.0, speed), false)
	await get_tree().process_frame
	var start := Time.get_ticks_usec()
	var last_delta := 0.0
	var last_x: float = e.position.x
	var worst := 0.0
	var until: float = updates.back()[0] + 400.0
	while (Time.get_ticks_usec() - start) / 1000.0 < until:
		var elapsed := (Time.get_ticks_usec() - start) / 1000.0
		while not updates.is_empty() and updates[0][0] <= elapsed:
			var u: Array = updates.pop_front()
			view.move_entity({"guid": 7, "x": u[1], "y": 10.0, "facing": 2, "moving": 1, "server_tick": u[2]})
		await get_tree().process_frame
		# The engine's own frame time, of this frame or of the one just drawn.
		var delta := view.get_process_delta_time()
		worst = maxf(worst, absf(e.position.x - last_x) - speed * PIXELS * 3.0 * maxf(delta, last_delta))
		last_delta = delta
		last_x = e.position.x
	assert_almost_eq(e.position.x, 10.0 * PIXELS + updates_distance * PIXELS, 1.0, "it ends where the server says")
	return worst

var updates_distance := 0.0


func test_the_others_start_walking_without_a_jump() -> void:
	var updates := []
	for i in 12:  # half a second standing still and then it walks
		updates.append([500.0 + i * 50.0, 10.0 + (i + 1) * 0.2, 100 + i])
	updates_distance = 2.4
	assert_lt(await _worst_excess(updates, 4.0), 2.0, "pixels over its speed in one frame")


func test_the_others_do_not_jump_when_positions_arrive_together() -> void:
	var updates := []
	for i in 24:  # the network gives them three by three
		updates.append([100.0 + (i / 3) * 150.0, 10.0 + (i + 1) * 0.2, 100 + i])
	updates_distance = 4.8
	assert_lt(await _worst_excess(updates, 4.0), 2.0, "pixels over its speed in one frame")


func test_a_teleported_creature_does_not_cross_the_map() -> void:
	var view := WorldView.new()
	add_child_autofree(view)
	var e := view.create_entity(WorldSession.creature(7, 0, 10.0, 10.0), false)
	view.move_entity({"guid": 7, "x": 40.0, "y": 10.0, "facing": 2, "moving": 0, "server_tick": 5})
	var until := Time.get_ticks_msec() + 300
	while Time.get_ticks_msec() < until:
		await get_tree().process_frame
		assert_true(e.position.x < 11.0 * PIXELS or e.position.x > 39.0 * PIXELS, "never in between")
	assert_eq(e.position.x, 40.0 * PIXELS)
