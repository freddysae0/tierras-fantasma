extends Node
## A crowd in the real world screen: people and animals walking around us, with
## the interface, the sound and the weather going on. Says how long a frame
## takes with 0, 50 and 100 units, saves a picture of each and leaves:
##   res://dev/crowd_review.tscn -- --mock --mute --shots=folder
## With TF_CROWD=hud, only 100 units and the interface piece by piece.

const MockServer := preload("res://dev/mock_server.gd")
const WORLD := "res://screens/world/world_screen.tscn"
const CREATURES := ["mob.wolf", "mob.boar", "mob.deer", "mob.bear", "mob.crow", "mob.draugr", "mob.kobold", "mob.giant_spider"]
const CROWDS := [0, 50, 100]
const FIRST_GUID := 700000
const FIRST_TEMPLATE := 90000
const MEASURED_SECONDS := 6.0
const UPDATE_EVERY := 0.1  # what the server does

var _screen: Node
var _units: Array[Dictionary] = []
var _until_update := 0.0
var _tick := 1000
var _stages := {}  # stage -> microseconds
var _stage_since := 0
var _news_ms := 0.0  # what the last ones took to read, without writing them


func _ready() -> void:
	var folder := Game.args.shots_directory
	Game.args.shots_directory = ""  # or the world takes its own ones and leaves
	Game.args.use_mock = true
	Game.mock_server = MockServer.new()
	Game.open_world().connect_to("127.0.0.1", 7410)
	Game.world.poll()
	Game.world.conn["account"] = "prueba"
	Game.world.conn["state"] = Opcodes.STATE_AUTHENTICATED
	Game.session = {"character": {"guid": 1, "name": "Peña", "race_id": 1, "class_id": 1}}
	Game.start_world_backlog()
	Game.world.send_fields(Opcodes.CMSG_PLAYER_LOGIN, {"guid": 1})
	Game.world.poll()
	_screen = load(WORLD).instantiate()
	add_child(_screen)
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	Engine.max_fps = 0
	while _screen.hud.loading.active or not _screen.view.chunk_built_at(_screen.player.position):
		await get_tree().process_frame
	await get_tree().create_timer(6.0).timeout
	_watch_stages()
	var hud_only := OS.get_environment("TF_CROWD") == "hud"
	for crowd: int in [100] if hud_only else CROWDS:
		while _units.size() < crowd:
			_add_unit(_units.size())
		await get_tree().create_timer(2.0).timeout
		await _measure(crowd)
		if DisplayServer.get_name() == "headless":
			continue
		await RenderingServer.frame_post_draw
		get_viewport().get_texture().get_image().save_png(folder.path_join("crowd_%d.png" % crowd))
	if hud_only:
		await _without(_parts_of_the_interface())
	else:
		await _without_each_part()
	get_tree().quit()


## Where the time of a frame goes: the scripts, what they leave for the end
## (poses, drawings of the interface), the drawing, and the wait for the screen.
func _watch_stages() -> void:
	var last_of_all := Node.new()
	last_of_all.set_script(preload("res://dev/crowd_clock.gd"))
	last_of_all.process_priority = 1 << 20
	last_of_all.reached.connect(func() -> void:
		_stage("scripts")
		(func() -> void: _stage("what they left")).call_deferred())
	add_child(last_of_all)
	get_tree().process_frame.connect(func() -> void: _stage("wait and input"))
	RenderingServer.frame_pre_draw.connect(func() -> void: _stage("before drawing"))
	RenderingServer.frame_post_draw.connect(func() -> void: _stage("drawing"))


func _stage(what: String) -> void:
	var now := Time.get_ticks_usec()
	_stages[what] = _stages.get(what, 0) + now - _stage_since
	_stage_since = now


func _stages_of(frames: int) -> String:
	return ", ".join(_stages.keys().map(func(what: String) -> String: return "%s %.1f" % [what, _stages[what] / 1000.0 / frames]))


## The same crowd without some part each time: what is missed is what it takes.
func _without_each_part() -> void:
	var view: WorldView = _screen.view
	var entities: Array = view.views.values().filter(func(e: EntityView) -> bool: return not e.is_local)
	var shadows := _screen.find_children("*", "PuppetShadow", true, false)
	var names := entities.map(func(e: EntityView) -> Node: return e._name_label).filter(func(l: Variant) -> bool: return l != null)
	var show := func(nodes: Array, on: bool) -> void:
		for node: CanvasItem in nodes:
			node.visible = on
	var switches := {
		"nothing": func(_on: bool) -> void: pass,
		"the interface": func(on: bool) -> void: _screen.hud.visible = on,
		"the units": func(on: bool) -> void: show.call(entities, on),
		"their shadows": func(on: bool) -> void:
			show.call(shadows, on)
			for shadow: Node in shadows:
				shadow.set_process(on),
		"their names": func(on: bool) -> void:
			for label: CanvasItem in names:
				label.modulate.a = 1.0 if on else 0.0,
		"their walk": func(on: bool) -> void:
			for e: Node in entities:
				e.set_process(on),
		"the news of them": set_process,
		"their poses": func(on: bool) -> void:
			for e: EntityView in entities:
				if e.puppet() != null:
					e.puppet().set_process(on),
		"the map in the corner": func(on: bool) -> void: show.call(_screen.find_children("*", "Minimap", true, false), on),
		"what is under the mouse": func(on: bool) -> void: get_viewport().gui_disable_input = not on,
		"the day": func(on: bool) -> void:
			for ambience: WorldAmbience in _screen.find_children("*", "WorldAmbience", true, false):
				ambience.set_process(on)
				ambience.day_night.hour = 12.0 if on else 1.0
				ambience.day_night.jump(),
		"nothing, again": func(_on: bool) -> void: pass,
		"lamps": func(on: bool) -> void: show.call(_screen.find_children("*", "PointLight2D", true, false), on),
	}
	await _without(switches)


## The interface, piece by piece (TF_CROWD=hud): each one that is on screen.
func _parts_of_the_interface() -> Dictionary:
	var switches := {
		"nothing": func(_on: bool) -> void: pass,
		"the interface": func(on: bool) -> void: _screen.hud.visible = on,
	}
	for piece: Node in _screen.hud.get_children():
		if piece is CanvasItem and piece.is_visible_in_tree():
			var inside := ", ".join(piece.get_children().slice(0, 3).map(func(n: Node) -> String: return n.name))
			switches["%s (%s)" % [piece.name, inside]] = func(on: bool) -> void: piece.visible = on
	var controls := _screen.hud.find_children("*", "Control", true, false)
	var filters := controls.map(func(c: Control) -> int: return c.mouse_filter)
	switches["the interface under the mouse"] = func(on: bool) -> void:
		for i in controls.size():
			if is_instance_valid(controls[i]):
				controls[i].mouse_filter = filters[i] if on else Control.MOUSE_FILTER_IGNORE
	switches["the scripts of the interface"] = func(on: bool) -> void:
		_screen.hud.process_mode = Node.PROCESS_MODE_INHERIT if on else Node.PROCESS_MODE_DISABLED
	switches["the redraw of the action bar"] = func(on: bool) -> void: _screen.hud.action_bar.set_process(on)
	switches["nothing, again"] = func(_on: bool) -> void: pass
	return switches


## Measures the crowd with each of [param switches] off, one at a time.
func _without(switches: Dictionary) -> void:
	for part: String in switches:
		switches[part].call(false)
		await get_tree().create_timer(0.5).timeout
		_stages.clear()
		var frames: Array[float] = []
		var last := Time.get_ticks_usec()
		var end := last + 2500000
		while last < end:
			await get_tree().process_frame
			var now := Time.get_ticks_usec()
			frames.append((now - last) / 1000.0)
			last = now
		frames.sort()
		print("crowd without %s: median %.1f ms; %s" % [part, frames[frames.size() / 2], _stages_of(frames.size())])
		switches[part].call(true)


func _measure(crowd: int) -> void:
	var frames: Array[float] = []
	_stages.clear()
	Puppet.drawn = 0
	Puppet.spent_usec = 0
	var viewport := get_viewport().get_viewport_rid()
	RenderingServer.viewport_set_measure_render_time(viewport, true)
	var drawing := 0.0
	var graphics := 0.0
	var start := Time.get_ticks_usec()
	var last := start
	while last - start < MEASURED_SECONDS * 1000000.0:
		await get_tree().process_frame
		var now := Time.get_ticks_usec()
		frames.append((now - last) / 1000.0)
		last = now
		drawing += RenderingServer.viewport_get_measured_render_time_cpu(viewport) + RenderingServer.get_frame_setup_time_cpu()
		graphics += RenderingServer.viewport_get_measured_render_time_gpu(viewport)
	var count := frames.size()
	print("crowd_%d scripts of a frame (engine): %.1f ms" % [crowd, Performance.get_monitor(Performance.TIME_PROCESS) * 1000.0])
	print("crowd_%d stages of a frame: %s" % [crowd, _stages_of(frames.size())])
	print("crowd_%d in each frame: poses %.1f ms (%.0f of them), drawing %.1f ms, graphics card %.1f ms" % [crowd,
		Puppet.spent_usec / 1000.0 / count, float(Puppet.drawn) / count, drawing / count, graphics / count])
	_cost_of_each_part(crowd)
	frames.sort()
	print("crowd_%d: %.0f FPS on average; a frame: median %.1f ms, 99%% %.1f ms, worst %.1f ms; %d draw calls" % [crowd,
		frames.size() / MEASURED_SECONDS, frames[frames.size() / 2], frames[int(frames.size() * 0.99)], frames[-1],
		Performance.get_monitor(Performance.RENDER_TOTAL_DRAW_CALLS_IN_FRAME)])


## What each script takes in a frame, the ten slowest, and the parts of the world.
func _cost_of_each_part(crowd: int) -> void:
	var view: WorldView = _screen.view
	var parts := {
		"- names": view._place_names,
		"- lights": func() -> void: view.lights.shine(view.views, view._seen(), 0.0),
		"- water": view._put_in_water,
		"- news of all of them": _send_news,
	}
	var by_script := {}  # path -> nodes
	for node: Node in _screen.find_children("*", "", true, false) + [_screen]:
		if node.is_processing() and node.get_script() != null and node.has_method("_process"):
			by_script.get_or_add((node.get_script() as Script).resource_path.get_file(), []).append(node)
	for file: String in by_script:
		parts["%s x%d" % [file, by_script[file].size()]] = func() -> void:
			for node: Node in by_script[file]:
				node._process(0.0001)
	var costs := []
	for part: String in parts:
		var start := Time.get_ticks_usec()
		for i in 5:
			parts[part].call()
		costs.append([(Time.get_ticks_usec() - start) / 5000.0, part])
	costs.sort_custom(func(a: Array, b: Array) -> bool: return a[0] > b[0])
	print("crowd_%d   %5.2f ms - reading the news" % [crowd, _news_ms])
	for cost: Array in costs.slice(0, 12):
		print("crowd_%d   %5.2f ms %s" % [crowd, cost[0], cost[1]])


## Half of them people, half animals, each one going round its own circle.
func _add_unit(i: int) -> void:
	var person := i % 2 == 0
	var unit := {"guid": FIRST_GUID + i, "angle": i * 2.4, "radius": 1.5 + i * 0.07, "way": 1.0 if i % 3 else -1.0, "centre": _screen.player.position}
	_units.append(unit)
	var template := FIRST_TEMPLATE + i / 2 % CREATURES.size()
	if not person:
		_screen.creatures.templates[template] = {"entry": template, "found": 1, "name": "Vecino", "subname": "", "creature_type": 1, "family": "",
			"rank": 0, "sprite_key": CREATURES[template - FIRST_TEMPLATE], "combat_radius": 0.5, "npc_flags": 0, "disposition": 0}
	var at := _place(unit)
	_receive(Opcodes.SMSG_OBJECT_CREATE, {"guid": unit["guid"], "type": Opcodes.ObjectType.OBJECT_PLAYER if person else Opcodes.ObjectType.OBJECT_CREATURE,
		"template_id": 0 if person else template, "name": "Vecino %d" % i if person else "", "level": 10, "faction": 0,
		"race_id": 1 + i % 8 if person else 0, "class_id": 1 + i % 10 if person else 0, "body_type": i % 2, "skin_tone": i % 5, "head": 0,
		"hair_style": i % 6, "hair_color": i / 2 % 6, "beard": i % 4, "x": at.x, "y": at.y, "facing": 0, "speed": 2.0, "is_ghost": 0})


func _place(unit: Dictionary) -> Vector2:
	return unit["centre"] + Vector2.from_angle(unit["angle"]) * Vector2(unit["radius"] * 1.6, unit["radius"])


func _process(delta: float) -> void:
	_until_update -= delta
	if _until_update > 0.0:
		return
	_until_update = UPDATE_EVERY
	_send_news()


func _send_news() -> void:
	_tick += 2
	var news: Array[PackedByteArray] = []
	for unit in _units:
		var before := _place(unit)
		unit["angle"] += unit["way"] * 2.0 * UPDATE_EVERY / unit["radius"] / 1.3
		var at := _place(unit)
		var way := at - before
		var facing := (1 if way.x < 0.0 else 2) if absf(way.x) > absf(way.y) else (3 if way.y < 0.0 else 0)
		news.append(PacketCodec.write_fields(Opcodes.SMSG_MOVE_UPDATE, {"guid": unit["guid"], "x": at.x, "y": at.y, "facing": facing, "moving": 1, "server_tick": _tick}))
	var start := Time.get_ticks_usec()
	for one in news:
		Game.world.packet_received.emit(Opcodes.SMSG_MOVE_UPDATE, one)
	_news_ms = (Time.get_ticks_usec() - start) / 1000.0


func _receive(opcode: int, fields: Dictionary) -> void:
	Game.world.packet_received.emit(opcode, PacketCodec.write_fields(opcode, fields))
