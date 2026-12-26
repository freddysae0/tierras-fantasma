extends Node
## Plays the game alone (--play=SECONDS) so the quality loop can look at it
## later: docs/proceso/bucle-de-calidad.md. It presses the real buttons and
## keys: registers, creates a character, enters, opens every window, talks,
## fights, dies, swims, explores, leaves and comes back.
##
## Output in --play-out: numbered captures and report.json, with what each
## capture's texts look like (UiAudit), every entity seen (level, art) and how
## smooth the movement was (MotionProbe). Never exported (dev/).

const UiAuditScript := preload("res://dev/ui_audit.gd")
const MotionProbeScript := preload("res://dev/motion_probe.gd")
const SCREENS := {"login": "login_screen", "realms": "realm_list", "select": "character_select",
	"create": "character_create", "world": "world_screen"}
const WINDOW_KEYS := {"character": "open_character", "battle": "open_battle", "bags": "open_bags",
	"map": "open_map", "spellbook": "open_spellbook", "quest_log": "open_quest_log"}
const ATTACK_RANGE := 1.2  # tiles: close enough for melee
const TALK_RANGE := 2.0
const ENTER_TIMEOUT := 30.0

var seconds := 600.0
var out_directory := ""
var account := ""
var password := ""
var character := {}  # {name, race_id, class_id}
## "full" plays everything; "zone" only enters and walks around (a quick look
## at the creatures of another race's starting zone); "voyage" logs in with a
## character that waits at a pier and takes the first ship (tools/jugar.ps1 -Viaje).
var mode := "full"

var report := {"shots": [], "ui_problems": [], "entities": {}, "steps": [], "problems": [], "motion": {}}
var probe: Node
var _shot_number := 0
var _world_since := 0
var _known_problems := {}


func _ready() -> void:
	DirAccess.make_dir_recursive_absolute(out_directory)
	probe = MotionProbeScript.new()
	probe.world_now = func() -> Node: return _world() if _in_world() else null
	add_child(probe)
	_run()


func _run() -> void:
	if mode == "voyage":
		await _voyage()
		return
	if not await _register_and_log_in():
		await _finish("login_failed")
		return
	if not await _create_and_enter():
		await _finish("enter_failed")
		return
	_world_since = Time.get_ticks_msec()
	await _wait(2.0)
	await shot("world_start")
	if mode == "zone":
		await _walk_around()
		await _finish("done")
		return
	await _tour_windows()
	await _chat()
	await _tour_npcs()
	await _walk_in_every_direction()
	await _swim()
	var round_number := 0
	while _in_world() and _left() > 45.0:
		round_number += 1
		# It may also have died while looting or exploring.
		if _world().death.state != DeathController.State.ALIVE:
			await _die()
			continue
		await _fight()
		await _loot_and_bags()
		await _explore()
		await shot("round_%d" % round_number)
	await _leave_and_come_back()
	await _finish("done")


# --- Screens -----------------------------------------------------------------

func _register_and_log_in() -> bool:
	if not await _wait_screen("login"):
		return false
	await _wait(0.5)
	await shot("login")
	await press("Register")
	await _wait(1.0)
	await shot("register")
	await press("ReadTerms")
	await _wait(0.5)
	await shot("terms")
	_close_dialogs()
	await press("Credits")
	await _wait(0.5)
	await shot("credits")
	_close_dialogs()
	_type("Account", account)
	_type("Password", password)
	_type("Repeat", password)
	await press("Submit")  # without accepting the terms: must explain why not
	await _wait(0.5)
	await shot("register_without_terms")
	await press("AcceptTerms")
	_type("Password", password)
	_type("Repeat", password)
	await press("Submit")
	await _wait(2.5)
	await shot("registered")
	_type("Account", account)
	_type("Password", password + "x")
	await press("Submit")
	await _wait(2.0)
	await shot("wrong_password")
	_type("Password", password)
	await press("Submit")
	return await _wait_screen("realms")


func _create_and_enter() -> bool:
	await _wait(1.0)
	await shot("realms")
	if _is_screen("realms"):
		await press("Realm1")
	if not await _wait_screen("select"):
		return false
	await _wait(1.0)
	await shot("select_empty")
	await press("Create")
	if not await _wait_screen("create"):
		return false
	var scene := get_tree().current_scene
	for race in GameData.races_of_faction(GameData.FACTION_SEAL) + GameData.races_of_faction(GameData.FACTION_VEIL):
		scene.controller.set_race(int(race["race_id"]))
		await _wait(0.2)
		if mode == "full":
			await shot("create_race_%s" % race["code"])
	scene.controller.set_race(character["race_id"])
	scene.controller.set_class(character["class_id"])
	_type("Name", character["name"])
	await press("Submit")
	if not await _wait_screen("select"):
		await shot("create_failed")
		return false
	await _wait(1.0)
	await shot("select")
	await press("Enter")
	if not await _wait_screen("world"):
		await shot("enter_failed")
		return false
	return await _wait_for(func() -> bool: return _in_world() and _world()._ready_logged)


func _leave_and_come_back() -> void:
	if not _in_world():
		return
	await key(KEY_ESCAPE)
	if not _world().hud.menu.visible:
		await key(KEY_ESCAPE)
	await _wait(0.3)
	await shot("menu")
	await press("Logout")
	await _wait(1.0)
	await shot("logout_wait")
	if not await _wait_screen("select", 40.0):
		problem("logout_did_not_return", {})
		return
	await _wait(1.0)
	await shot("select_after_logout")
	await press("Enter")
	if await _wait_screen("world"):
		await _wait(4.0)
		await shot("world_again")
	else:
		problem("could_not_enter_again", {})


# --- A trip by ship (17) -------------------------------------------------------

const CAPTAIN := 133


func _voyage() -> void:
	if not await _enter_again():
		await _finish("enter_failed")
		return
	_world_since = Time.get_ticks_msec()
	await _wait(2.0)
	await shot("port")
	await _finish("done" if await _take_the_first_ship() else "voyage_failed")


func _enter_again() -> bool:
	if not await _wait_screen("login"):
		return false
	await _wait(0.5)
	_type("Account", account)
	_type("Password", password)
	await press("Submit")
	if not await _wait_screen("realms"):
		return false
	await _wait(1.0)
	if _is_screen("realms"):
		await press("Realm1")
	if not await _wait_screen("select"):
		return false
	await _wait(1.0)
	await press("Enter")
	if not await _wait_screen("world"):
		return false
	return await _wait_for(func() -> bool: return _in_world() and _world()._ready_logged)


func _take_the_first_ship() -> bool:
	var captain := _nearest(func(e: Node) -> bool: return e.fields.get("template_id", 0) == CAPTAIN)
	if captain == 0 or not await _go_to(func() -> Vector2: return _tile_of(captain), TALK_RANGE, 25.0):
		problem("captain_not_reachable", {})
		return false
	_right_click(captain)
	await _wait(1.0)
	await shot("captain")
	var hud: Node = _world().hud
	var window := hud.find_child("ShipWindow", true, false) as ShipWindow
	if not window.visible and hud.gossip_window.visible:
		await click(hud.gossip_window._options.get_child(0))
		await _wait(1.0)
	if not window.visible or window._rows.is_empty():
		problem("no_ships", {})
		return false
	await shot("ship_window")
	step("ship_chosen", {"ship": window._rows[0]["button"].text})
	await click(window._rows[0]["button"])
	if not await _wait_for(func() -> bool: return _world()._travelling, 75.0):
		problem("ship_did_not_leave", {})
		return false
	var from: Vector2 = _world().player.position
	step("on_board", {"at_tile": from, "deck": _world().view.views[_world().my_guid].on_board})
	var next := 0
	var until := Time.get_ticks_msec() + 120_000
	while _in_world() and _world()._travelling and Time.get_ticks_msec() < until:
		if Time.get_ticks_msec() >= next:
			next = Time.get_ticks_msec() + 4000
			step("sailing", {"at_tile": _world().player.position, "deck": _world().view.views[_world().my_guid].on_board})
			await shot("sailing")
		await get_tree().process_frame
	if not _in_world() or _world()._travelling:
		problem("ship_did_not_arrive", {})
		return false
	await _wait(3.0)
	await shot("arrived")
	var to: Vector2 = _world().player.position
	step("arrived", {"at_tile": to, "tiles_from_home": roundi(to.distance_to(from))})
	# On its own feet again: the server and the client agree about where it is.
	var moved := to
	for key_code in [KEY_S, KEY_A, KEY_D, KEY_W]:
		hold(key_code, true)
		await _wait(0.7)
		hold(key_code, false)
		moved = _world().player.position
		if moved.distance_to(to) > 1.0:
			break
	if moved.distance_to(to) <= 1.0:
		problem("cannot_walk_after_landing", {"at_tile": moved})
		return false
	return true


# --- In the world --------------------------------------------------------------

func _tour_windows() -> void:
	for window in WINDOW_KEYS:
		await key(Settings.get_value("keys", WINDOW_KEYS[window]))
		await _wait(0.6)
		if not _world().hud.any_window_open():
			problem("window_did_not_open", {"window": window})
		await shot("window_%s" % window)
		await key(KEY_ESCAPE)
		await _wait(0.2)
	await key(KEY_ESCAPE)
	await _wait(0.3)
	await shot("window_menu")
	await press("Options")
	await _wait(0.3)
	await shot("window_options")
	await key(KEY_ESCAPE)
	await key(KEY_ESCAPE)
	await press("Help")
	await _wait(0.3)
	await shot("window_help")
	await key(KEY_ESCAPE)
	await key(KEY_F3)
	await _wait(1.5)
	await shot("f3")
	await key(KEY_F3)
	_close_windows()


func _chat() -> void:
	await key(KEY_ENTER)
	await _wait(0.2)
	if not _world().hud.chat_frame.is_typing():
		problem("chat_did_not_open", {})
		return
	_world().hud.chat_frame.input.text = "¿Alguien para ir a la Brecha? Busco grupo en la zona inicial"
	await shot("chat_typing")
	await key(KEY_ENTER)
	await _wait(1.0)
	await shot("chat_sent")


func _tour_npcs() -> void:
	var done := {}
	while _in_world() and _left() > 60.0:
		var guid := _nearest(func(e: Node) -> bool:
			return e.fields["type"] == Opcodes.ObjectType.OBJECT_NPC and not done.has(e._base_name))
		if guid == 0:
			return
		var e: Node = _world().view.views[guid]
		done[e._base_name] = true
		if not await _go_to(func() -> Vector2: return _tile_of(guid), TALK_RANGE, 25.0):
			problem("npc_not_reachable", {"npc": e._base_name})
			continue
		_right_click(guid)
		await _wait(1.0)
		var slug: String = String(e._base_name).to_snake_case().validate_filename().replace(" ", "_")
		if not _world().hud.any_window_open():
			problem("npc_says_nothing", {"npc": e._base_name})
		await shot("npc_%s" % slug)
		var count: int = _world().hud.gossip_window._options.get_child_count() if _world().hud.gossip_window.visible else 0
		for i in count:
			_close_windows()
			_right_click(guid)
			await _wait(0.8)
			var options: Node = _world().hud.gossip_window._options
			if i >= options.get_child_count():
				break
			await click(options.get_child(i))
			await _wait(1.0)
			await shot("npc_%s_option_%d" % [slug, i + 1])
		_close_windows()


## Two seconds per direction, walking and running: what MotionProbe measures.
func _walk_in_every_direction() -> void:
	var directions := [[KEY_D], [KEY_A], [KEY_S], [KEY_W], [KEY_D, KEY_S], [KEY_A, KEY_W], [KEY_D, KEY_W], [KEY_A, KEY_S]]
	for run in [false, true]:
		for keys in directions:
			if not _in_world():
				return
			if run:
				hold(KEY_SHIFT, true)
			for k in keys:
				hold(k, true)
			await _wait(2.0)
			for k in keys:
				hold(k, false)
			hold(KEY_SHIFT, false)
			await _wait(0.1)
		await shot("after_running" if run else "after_walking")


func _walk_around() -> void:
	var angle := 0.0
	while _in_world() and _left() > 2.0:
		var target: Vector2 = _world().player.position + Vector2.from_angle(angle) * 18.0
		angle += TAU / 5.0
		await _go_to(func() -> Vector2: return target, 2.0, 12.0)
		await shot("zone")


func _swim() -> void:
	var target := _find_tile(func(x: int, y: int) -> bool: return _world().view.is_water(x, y), 45)
	probe.forget()  # the search is ours, not the game's
	if target == Vector2.INF:
		step("no_water_nearby")
		return
	if await _go_to(func() -> Vector2: return target, 1.0, 30.0):
		await shot("swimming")
		hold(KEY_D, true)
		await _wait(2.0)
		hold(KEY_D, false)
		await shot("swimming_moving")


func _fight() -> void:
	var guid := _nearest(func(e: Node) -> bool:
		return e.fields["type"] == Opcodes.ObjectType.OBJECT_CREATURE and not e.dead)
	if guid == 0:
		step("no_creatures_nearby")
		return
	var name_of: String = _world().view.views[guid]._base_name
	if not await _go_to(func() -> Vector2: return _tile_of(guid), ATTACK_RANGE, 30.0):
		return
	step("fight", {"creature": name_of, "level": _world().units.unit(guid).get("level", 0)})
	_right_click(guid)
	var until := Time.get_ticks_msec() + 45000
	var captured := false
	while _in_world() and Time.get_ticks_msec() < until:
		if _world().death.state != DeathController.State.ALIVE:
			await _die()
			return
		var e: Node = _world().view.views.get(guid)
		if e == null:
			return
		if e.dead:
			step("killed", {"creature": name_of})
			await shot("killed")
			return
		if _distance(guid) > ATTACK_RANGE:
			hold(KEY_SHIFT, true)  # the prey runs faster than we walk
			await _go_to(func() -> Vector2: return _tile_of(guid), ATTACK_RANGE, 2.0)
			hold(KEY_SHIFT, false)
			_right_click(guid)
		await key(KEY_1)
		await _wait(0.7)
		if not captured:
			captured = true
			await shot("fighting")
	problem("fight_never_ended", {"creature": name_of})


func _die() -> void:
	step("died")
	await _wait(1.0)
	await shot("dead")
	await press("Release")
	await _wait(2.5)
	await shot("ghost")
	var corpse: Dictionary = _world().death.corpse
	if not corpse.is_empty():
		await _go_to(func() -> Vector2: return Vector2(corpse["x"], corpse["y"]), 2.0, 60.0)
	var back := await _wait_for(func() -> bool: return _world().death.can_reclaim(_world().player.position), 60.0)
	await shot("at_corpse")
	if back:
		await press("Reclaim")
		await _wait(1.5)
	if _in_world() and _world().death.state != DeathController.State.ALIVE:
		problem("could_not_come_back_to_life", {})
	await shot("alive_again")


func _loot_and_bags() -> void:
	var guid := _nearest(func(e: Node) -> bool: return e.dead and e.lootable)
	if guid == 0 or not await _go_to(func() -> Vector2: return _tile_of(guid), 1.5, 10.0):
		return
	_right_click(guid)
	await _wait(1.0)
	await shot("loot")
	if _in_world() and _world().loot.is_open():
		_world().loot.take_all()
		await _wait(0.8)
	await key(Settings.get_value("keys", "open_bags"))
	await _wait(0.5)
	await shot("bags_after_loot")
	_close_windows()


func _explore() -> void:
	if not _in_world():
		return
	var from: Vector2 = _world().player.position
	var target := from + Vector2.from_angle(randf() * TAU) * randf_range(15.0, 30.0)
	hold(KEY_SHIFT, true)
	await _go_to(func() -> Vector2: return target, 1.5, 12.0)
	hold(KEY_SHIFT, false)


# --- Senses --------------------------------------------------------------------

func _process(_delta: float) -> void:
	if not _in_world():
		return
	var w := _world()
	for guid in w.view.views:
		var e: Node = w.view.views[guid]
		var id := "%d:%s" % [int(e.fields["type"]), e._base_name]
		var level := int(w.units.unit(guid).get("level", 0))
		if not report["entities"].has(id):
			report["entities"][id] = {"name": e._base_name, "type": int(e.fields["type"]),
				"template_id": int(e.fields["template_id"]), "min_level": level, "max_level": level, "without_art": false}
		var seen: Dictionary = report["entities"][id]
		seen["min_level"] = mini(seen["min_level"], level)
		seen["max_level"] = maxi(seen["max_level"], level)
		if _is_provisional(e):
			seen["without_art"] = true


## Drawn with the provisional figure instead of its art.
static func _is_provisional(e: EntityView) -> bool:
	return e.art_version > 0 and not e.has_art()  # 0: still waiting for it, nothing is drawn


func _world() -> Node:
	return get_tree().current_scene


func _in_world() -> bool:
	return _is_screen("world") and _world().player != null


func _is_screen(which: String) -> bool:
	var scene := get_tree().current_scene
	return scene != null and scene.scene_file_path.get_file().get_basename() == SCREENS[which]


func _left() -> float:
	return seconds - (Time.get_ticks_msec() - _world_since) / 1000.0


func _tile_of(guid: int) -> Vector2:
	var e: Node = _world().view.views.get(guid) if _in_world() else null
	return e.tile_position() if e != null else Vector2.INF


func _distance(guid: int) -> float:
	return _world().player.position.distance_to(_tile_of(guid))


func _nearest(wanted: Callable) -> int:
	if not _in_world():
		return 0
	var best := 0
	var best_distance := INF
	for guid in _world().view.views:
		var e: Node = _world().view.views[guid]
		if not e.is_local and wanted.call(e) and _distance(guid) < best_distance:
			best = guid
			best_distance = _distance(guid)
	return best


func _find_tile(wanted: Callable, radius: int) -> Vector2:
	var center: Vector2 = _world().player.position
	for r in range(1, radius):
		for i in range(-r, r + 1):
			for offset in [Vector2i(i, -r), Vector2i(i, r), Vector2i(-r, i), Vector2i(r, i)]:
				var x := floori(center.x) + int(offset.x)
				var y := floori(center.y) + int(offset.y)
				if wanted.call(x, y):
					return Vector2(x + 0.5, y + 0.5)
	return Vector2.INF


# --- Hands ---------------------------------------------------------------------

## Walks with the game's own click-to-move route until it is close enough.
func _go_to(where: Callable, close_enough: float, timeout: float) -> bool:
	var until := Time.get_ticks_msec() + int(timeout * 1000)
	var next_route := 0
	while _in_world() and Time.get_ticks_msec() < until:
		var target: Vector2 = where.call()
		if target == Vector2.INF:
			return false
		if _world().player.position.distance_to(target) <= close_enough:
			_world()._route.clear()
			return true
		if Time.get_ticks_msec() >= next_route:
			next_route = Time.get_ticks_msec() + 1000
			_world()._route = Pathfinder.find_path(_world().player.position, target, _world().view.is_walkable)
			if _world()._route.is_empty():
				return false
		await get_tree().process_frame
	if _in_world():
		_world()._route.clear()
	return false


func _right_click(guid: int) -> void:
	if _in_world() and _world().view.views.has(guid):
		_world()._right_click(_tile_of(guid) + Vector2(0, -0.5))


## Clicks the visible button with that node name, where it is on screen: if
## something covers it, the click does not arrive and it is reported.
func press(node_name: String) -> void:
	var found: Control = null
	for node in get_tree().root.find_children(node_name, "BaseButton", true, false):
		if node.is_visible_in_tree():
			found = node
	if found == null:
		problem("button_not_found", {"button": node_name})
		return
	await click(found)


## False if the click did not arrive.
func click(button: BaseButton) -> bool:
	var reached := [false]
	var mark := func() -> void: reached[0] = true
	button.pressed.connect(mark, CONNECT_ONE_SHOT)
	var down := [false]
	button.button_down.connect(func() -> void: down[0] = true, CONNECT_ONE_SHOT)
	var label: String = button.name
	var at := button.get_global_rect().get_center()
	var motion := InputEventMouseMotion.new()
	motion.position = at
	motion.global_position = at
	get_viewport().push_input(motion, true)
	var under := get_viewport().gui_get_hovered_control()
	for pressed in [true, false]:
		var event := InputEventMouseButton.new()
		event.button_index = MOUSE_BUTTON_LEFT
		event.pressed = pressed
		event.position = at
		event.global_position = at
		get_viewport().push_input(event, true)
		await get_tree().process_frame
	if not reached[0]:
		problem("click_did_not_reach", {"button": label, "at": at, "under": str(under.get_path()) if under else "", "down": down[0], "frames": Engine.get_frames_per_second(),
			"windows": get_viewport().get_embedded_subwindows().map(func(w: Window) -> String: return w.name if w.visible else "")})
	return reached[0]


func key(code: int) -> void:
	hold(code, true)
	await get_tree().process_frame
	hold(code, false)
	await get_tree().process_frame


func hold(code: int, pressed: bool) -> void:
	var event := InputEventKey.new()
	event.keycode = code as Key
	event.physical_keycode = code as Key
	event.pressed = pressed
	Input.parse_input_event(event)


func _type(node_name: String, text: String) -> void:
	for node in get_tree().current_scene.find_children(node_name, "LineEdit", true, false):
		node.text = text


func _close_dialogs() -> void:
	for node in get_tree().root.find_children("*", "AcceptDialog", true, false):
		node.hide()


func _close_windows() -> void:
	if not _in_world():
		return
	_close_dialogs()
	for node in _world().hud.get_children():
		if node is GameWindow and node.visible:
			node.close()
	_world().hud.menu.visible = false


# --- Notes ---------------------------------------------------------------------

func shot(label: String) -> void:
	_shot_number += 1
	var file := "%03d_%s.png" % [_shot_number, label]
	for found in UiAuditScript.audit(get_tree().root):
		found["shot"] = file
		var id := "%s|%s|%s" % [found["kind"], found["where"], found["text"]]
		if not _known_problems.has(id):  # the first capture where it shows
			_known_problems[id] = true
			report["ui_problems"].append(found)
	probe.forget()  # reading every text takes time too
	probe.doing = label
	if DisplayServer.get_name() != "headless":
		await RenderingServer.frame_post_draw
		get_viewport().get_texture().get_image().save_png(out_directory.path_join(file))
		probe.forget()  # saving the capture stalls a frame: that one is ours
	report["shots"].append(file)


func step(what: String, fields: Dictionary = {}) -> void:
	probe.doing = what
	report["steps"].append(fields.merged({"at": _clock(), "step": what}))
	Log.info("play.step", fields.merged({"step": what}))


func problem(what: String, fields: Dictionary) -> void:
	report["problems"].append(fields.merged({"at": _clock(), "problem": what, "shot": _shot_number}))
	Log.warn("play.problem", fields.merged({"problem": what}))


func _clock() -> float:
	return snappedf(Time.get_ticks_msec() / 1000.0, 0.1)


func _finish(result: String) -> void:
	await shot("end")
	report["result"] = result
	report["seconds_in_world"] = snappedf((Time.get_ticks_msec() - _world_since) / 1000.0, 0.1) if _world_since > 0 else 0.0
	report["motion"] = probe.summary()
	var file := FileAccess.open(out_directory.path_join("report.json"), FileAccess.WRITE)
	file.store_string(JSON.stringify(report, "  "))
	file.close()
	Game.quit(0 if result == "done" else 1, "play_" + result)


# --- Waiting -------------------------------------------------------------------

func _wait(time: float) -> void:
	await get_tree().create_timer(time).timeout


func _wait_screen(which: String, timeout: float = ENTER_TIMEOUT) -> bool:
	if await _wait_for(func() -> bool: return _is_screen(which), timeout):
		return true
	problem("screen_did_not_open", {"screen": which})
	return false


func _wait_for(condition: Callable, timeout: float = ENTER_TIMEOUT) -> bool:
	var until := Time.get_ticks_msec() + int(timeout * 1000)
	while Time.get_ticks_msec() < until:
		if condition.call():
			return true
		await get_tree().process_frame
	return false
