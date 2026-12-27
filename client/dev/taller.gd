extends Node2D
## The live workshop: every race, creature and boss on screen while its drawing
## and its movement are being changed (tools/client.ps1 taller). Development only.
##
## - A change in one of the cards (CARDS) shows at once.
## - A change in the code of the puppets is tried first in a game without a
##   window. If it has no errors, this one closes with RESTART_CODE and
##   tools/client.ps1 opens it again as it was; if it has, it says so and stays.
## - The agent drives it with client/build/taller/orden.json: any key of
##   [member view], plus "shot" (where to save a picture) and "wait" (seconds
##   before it). estado.json says what is on screen.

const DIR := "res://build/taller"
const TRIAL := "TF_TALLER_TRIAL"  # set in the game without a window
## The engine itself ends the trial: with broken code nobody else would.
const TRIAL_FRAMES := 200
const POLL_SECONDS := 0.25
const RESTART_CODE := 75
const CARDS: Array[String] = [CharacterPuppet.DATA_PATH, CreaturePuppet.CARDS_PATH, CreaturePuppet.BOSSES_PATH]
const CODE_FOLDERS: Array[String] = ["res://cartoon", "res://cartoon/bosses"]
const OTHER_CODE: Array[String] = ["res://world/movement.gd", "res://dev/taller.gd"]

const PAGES := {"players": "JUGADORES", "creatures": "CRIATURAS", "bosses": "JEFES"}
const ANIMATIONS := {"idle": "quieto", "walk": "andar", "run": "correr", "attack": "atacar", "cast": "lanzar",
	"hurt": "daño", "death": "morir"}
const DIRECTION_NAMES := ["", "espalda", "espalda-dcha.", "derecha", "frente-dcha.", "frente", "frente-izda.", "izquierda", "espalda-izda."]
## Movement directions, turning on itself.
const AROUND := [5, 4, 3, 2, 1, 8, 7, 6]
## How it turns alone: how many eighths of a turn each time.
const TURNS := {"no": 0, "octavos": 1, "cuartos": 2, "media vuelta": 4}
const TURN_SECONDS := 1.3
const REPLAY_SECONDS := 1.5
const CAST_SECONDS := 0.7
## Key -> [field of the look, how many options].
const LOOK_KEYS := {KEY_K: ["class_id", 11], KEY_H: ["hair_style", 6], KEY_C: ["hair_color", 6], KEY_B: ["beard", 4], KEY_P: ["skin_tone", 5],
	KEY_O: ["eyes", 6], KEY_J: ["brows", 6], KEY_M: ["mouth", 6], KEY_E: ["mood", 9]}
const MOODS := ["tranquilo", "furioso", "concentrado", "dolor", "cansado", "contento", "sorpresa", "sueño", "muerto"]
const WALK_SPEED := 4.0  # tiles per second, as in the world
const GROUND := Color("8fcf5a")
## Where the chosen one walks, at the size of the game.
const ARENA := Rect2(400, 340, 550, 170)

var view := {"page": "players", "focus": "", "animation": "walk", "direction": 5, "turn": "octavos", "speed": 1.0,
	"paused": false, "look": {"class_id": 1}, "window": []}
var _actors: Array[Dictionary] = []  # {puppet, fixed (direction or 0), key, hit}
var _walker: Puppet
var _walker_tiles := Vector2.ZERO
var _labels: Array[Label] = []
var _shadows := CanvasGroup.new()
var _status := Label.new()
var _help := Label.new()
var _notice := ""
var _times := {}  # path -> modified time
var _poll := POLL_SECONDS
var _replay := 0.0
var _turn := 0.0
var _gesture := -1
var _trial: Thread
var _in_trial := OS.has_environment(TRIAL)
var _trial_frames := 0


func _ready() -> void:
	RenderingServer.set_default_clear_color(GROUND)
	RenderingServer.global_shader_parameter_set(WorldTilt.LEAN_GLOBAL, 0.0)
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(DIR))
	_shadows.self_modulate.a = 0.3
	add_child(_shadows)
	for label: Label in [_status, _help]:
		_style(label)
		label.z_index = 10
		add_child(label)
	_status.position = Vector2(8, 4)
	_help.position = Vector2(8, 504)
	var saved: Variant = _read_json(DIR.path_join("estado.json"))
	if saved is Dictionary:
		_merge(saved)
	if view.window.size() == 2 and DisplayServer.get_name() != "headless":
		DisplayServer.window_set_position(Vector2i(int(view.window[0]), int(view.window[1])))
	for path in _watched():
		_times[path] = FileAccess.get_modified_time(path)
	_rebuild()


func _exit_tree() -> void:
	if _trial != null:
		_trial.wait_to_finish()


func _draw() -> void:
	if view.focus != "":
		draw_rect(ARENA, Color(1, 1, 1, 0.35), false, 1.0)


# ---------------------------------------------------------------- what is shown

func _rebuild() -> void:
	for actor in _actors:
		actor.puppet.queue_free()
	for label in _labels:
		label.queue_free()
	_actors.clear()
	_labels.clear()
	_walker = null
	if view.focus != "":
		_build_one()
	elif view.page == "players":
		for i in 8:
			for body in 2:
				var at := Vector2(62 + 119 * i, 210 + 230 * body)
				_add("%d:%d" % [i + 1, body], at, 2.0)
				_text(GameData.race(i + 1)["name"], at + Vector2(0, 14))
	else:
		_build_grid(_keys())
	_replay = REPLAY_SECONDS
	_turn = 0.0
	_refresh_text()
	queue_redraw()


func _build_grid(keys: Array[String]) -> void:
	var columns := 9 if keys.size() > 28 else 7
	var rows := ceili(keys.size() / float(columns))
	var cell := Vector2(944.0 / columns, 484.0 / rows)
	for i in keys.size():
		var at := Vector2(8 + cell.x * (i % columns + 0.5), 28 + cell.y * (i / columns + 1) - 18)
		_add(keys[i], at, 1.0, 0, cell * Vector2(0.8, 0.72))
		_text(_name_of(keys[i]), at + Vector2(0, 3))


func _build_one() -> void:
	_add(view.focus, Vector2(200, 430), 5.0, 0, Vector2(330, 330))
	for i in 8:
		var at := Vector2(465 + 138 * (i % 4), 150 + 150 * (i / 4))
		_add(view.focus, at, 1.9, AROUND[i], Vector2(120, 96))
		_text(DIRECTION_NAMES[AROUND[i]], at + Vector2(0, 8))
	_walker_tiles = _to_tiles(ARENA.get_center())
	_walker = _add(view.focus, ARENA.get_center(), 1.0)
	_walker.every_frame = true
	_text("Tamaño del juego: muévelo con WASD (Mayús: correr)", Vector2(ARENA.get_center().x, ARENA.end.y - 18))


## [param room]: it is made smaller if it does not fit in it.
func _add(key: String, at: Vector2, zoom: float, fixed := 0, room := Vector2.INF) -> Puppet:
	var puppet: Puppet
	if key.contains(":"):
		var look: Dictionary = view.look.duplicate()
		look["body_type"] = int(key.get_slice(":", 1))
		puppet = CharacterPuppet.new()
		(puppet as CharacterPuppet).setup(int(key.get_slice(":", 0)), look)
		(puppet as CharacterPuppet).mood = int(look.get("mood", 0)) as CharacterFace.Mood
	else:
		puppet = CreaturePuppet.new()
		if key.is_valid_int():
			(puppet as CreaturePuppet).setup_creature(int(key))
		else:
			(puppet as CreaturePuppet).setup_creature(0, key)
	zoom = minf(zoom, minf(room.x / puppet.body_size.x, room.y / puppet.body_size.y))
	puppet.position = at
	puppet.scale = Vector2(zoom, zoom)
	_aim(puppet, fixed if fixed != 0 else int(view.direction))
	puppet.settle()
	add_child(puppet)
	var shadow := PuppetShadow.new()
	shadow.owner_node = puppet
	shadow.scale = puppet.scale
	_shadows.add_child(shadow)
	puppet.shadow = shadow
	var body := puppet.body_size * zoom
	_actors.append({"puppet": puppet, "fixed": fixed, "key": key,
		"hit": Rect2(at - Vector2(body.x / 2.0, body.y), body).grow(8)})
	return puppet


## As the world does it: the four directions of the server and the real way.
func _aim(puppet: Puppet, direction: int) -> void:
	puppet.facing = Movement.facing_for(direction, puppet.facing)
	puppet.travel = Movement.DIRECTIONS[direction]


func _keys() -> Array[String]:
	var keys: Array[String] = []
	if view.page == "bosses":
		keys.assign(CreaturePuppet.bosses().keys())
		return keys
	for key: String in CreaturePuppet.cards():
		keys.append(key)
		for variant: String in CreaturePuppet.cards()[key].get("variants", {}):
			keys.append(key + "@" + variant)
	return keys


func _name_of(key: String) -> String:
	if key.contains(":"):
		return "%s %s" % [GameData.race(int(key.get_slice(":", 0)))["name"], ["(hombre)", "(mujer)"][int(key.get_slice(":", 1))]]
	if key.is_valid_int():
		var card := CreaturePuppet.boss_card(int(key))
		return "%s %s" % [key, String(card.get("shape", card.get("like", ""))).left(11)]
	return key.trim_prefix("mob.")


func _text(text: String, at: Vector2) -> void:
	var label := Label.new()
	_style(label)
	label.text = text
	label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	label.size = Vector2(300, 16)
	label.position = at - Vector2(150, 0)
	add_child(label)
	_labels.append(label)


func _style(label: Label) -> void:
	label.auto_translate_mode = Node.AUTO_TRANSLATE_MODE_DISABLED
	label.add_theme_font_size_override("font_size", 11)
	label.add_theme_constant_override("outline_size", 4)
	label.add_theme_color_override("font_color", Color.WHITE)
	label.add_theme_color_override("font_outline_color", Color("2a2036"))


func _refresh_text() -> void:
	var title: String = PAGES[view.page] if view.focus == "" else _name_of(view.focus)
	var clothes := ""
	if view.page == "players":
		var klass := GameData.klass(int(view.look.get("class_id", 0)))
		clothes = "  |  " + (String(klass["name"]) if not klass.is_empty() else "sin clase")
		clothes += "  |  " + MOODS[int(view.look.get("mood", 0))]
	_status.text = "%s%s  |  %s  |  %s  |  giro: %s  |  x%.2f%s   %s" % [title, clothes, ANIMATIONS[view.animation],
		DIRECTION_NAMES[int(view.direction)], view.turn, view.speed, "  PAUSA" if view.paused else "", _notice]
	_help.text = "Clic: ampliar  Esc: volver  Tab: página  1-7: animación  WASD: girar  R: giro solo  +/-: velocidad  Espacio: pausa  .: fotograma" + (
		"\nK: clase  H C B P: pelo, color, barba, piel  O: ojos  J: cejas  M: boca  E: expresión  G: gesto" if view.page == "players" else "")


# ---------------------------------------------------------------- every frame

func _process(_delta: float) -> void:
	if _in_trial:
		_go_through_everything()
		return
	# The puppets live in the time of the workshop; the files, in the real one.
	Engine.time_scale = 0.0 if view.paused else float(view.speed)
	var now := Time.get_ticks_msec() / 1000.0
	if now >= _poll:
		_poll = now + POLL_SECONDS
		_check_files()
		_check_order()
	_advance(_delta)


func _advance(delta: float) -> void:
	var pressed := Movement.direction_from_vector(Input.get_vector("move_left", "move_right", "move_up", "move_down"))
	if pressed != 0:
		if view.turn != "no" or pressed != int(view.direction):
			view.turn = "no"
			view.direction = pressed
			_refresh_text()
	elif view.turn != "no":
		_turn += delta
		if _turn >= TURN_SECONDS:
			_turn = 0.0
			view.direction = AROUND[(AROUND.find(int(view.direction)) + TURNS[view.turn]) % 8]
			_refresh_text()
	_replay += delta
	var again: bool = _replay >= REPLAY_SECONDS and view.animation in ["attack", "cast", "hurt", "death"]
	if again:
		_replay = 0.0
	var pace := WALK_SPEED * TerrainData.TILE_PIXELS
	for actor in _actors:
		var puppet: Puppet = actor.puppet
		if actor.fixed == 0:
			_aim(puppet, int(view.direction))
		if puppet != _walker:
			puppet.moving = view.animation in ["walk", "run"]
			puppet.walked += pace * delta * (Movement.RUN_FACTOR if view.animation == "run" else 1.0)
		if again:
			_play(puppet)
	if _walker != null:
		var flags := Movement.FLAG_RUN if Input.is_key_pressed(KEY_SHIFT) else 0
		var next: Vector2 = Movement.step(_walker_tiles, pressed, WALK_SPEED, func(_x: int, _y: int) -> bool: return true, delta, flags)
		var inside := ARENA.grow_individual(-20, -50, -20, -24)
		_walker.moving = pressed != 0
		_walker.walked += (next - _walker_tiles).length() * TerrainData.TILE_PIXELS
		_walker_tiles = next.clamp(_to_tiles(inside.position), _to_tiles(inside.end))
		_walker.position = _walker_tiles * TerrainData.TILE_PIXELS * Vector2(1.0, WorldTilt.GROUND)


func _to_tiles(on_screen: Vector2) -> Vector2:
	return on_screen / TerrainData.TILE_PIXELS / Vector2(1.0, WorldTilt.GROUND)


func _play(puppet: Puppet) -> void:
	puppet.action.stop()
	match view.animation:
		"attack": puppet.action.attack()
		"cast": puppet.action.cast(CAST_SECONDS)
		"hurt": puppet.action.hurt()
		"death": puppet.action.die()


func _unhandled_input(event: InputEvent) -> void:
	if event is InputEventMouseButton and event.pressed and event.button_index == MOUSE_BUTTON_LEFT and view.focus == "":
		for actor in _actors:
			if (actor.hit as Rect2).has_point(get_global_mouse_position()):
				view.focus = actor.key
				_changed()
				return
	if not (event is InputEventKey and event.pressed) or event.echo:
		return
	var key: int = event.physical_keycode
	var number := key - KEY_1
	if number >= 0 and number < ANIMATIONS.size():
		view.animation = ANIMATIONS.keys()[number]
	elif LOOK_KEYS.has(key) and view.page == "players":
		var field: String = LOOK_KEYS[key][0]
		view.look[field] = (int(view.look.get(field, 0)) + 1) % int(LOOK_KEYS[key][1])
	elif key == KEY_G and view.page == "players":
		_next_gesture()
		return
	elif key == KEY_ESCAPE:
		view.focus = ""
	elif key == KEY_TAB:
		view.focus = ""
		view.page = PAGES.keys()[(PAGES.keys().find(view.page) + 1) % PAGES.size()]
	elif key == KEY_R:
		view.turn = TURNS.keys()[(TURNS.keys().find(view.turn) + 1) % TURNS.size()]
	elif key == KEY_SPACE:
		view.paused = not view.paused
	elif event.unicode == 43:  # +
		view.speed = minf(view.speed * 2.0, 4.0)
	elif event.unicode == 45:  # -
		view.speed = maxf(view.speed / 2.0, 0.125)
	elif event.unicode == 46:  # .
		view.paused = true
		_advance(1.0 / Puppet.WALK_FPS)
		for actor in _actors:
			actor.puppet._process(1.0 / Puppet.WALK_FPS)
		_refresh_text()
		return
	else:
		return
	get_viewport().set_input_as_handled()
	if key in [KEY_R, KEY_SPACE] or event.unicode in [43, 45]:
		_refresh_text()  # without starting the movement again
		_save_view()
	else:
		_changed()


## Every player does the next gesture of the ones that do them while they stand.
func _next_gesture() -> void:
	if view.animation != "idle" or view.turn != "no":
		view.animation = "idle"
		view.turn = "no"
		_changed()
	_gesture = (_gesture + 1) % IdleGesture.SECONDS.size()
	var what: String = IdleGesture.SECONDS.keys()[_gesture]
	for actor in _actors:
		(actor.puppet as CharacterPuppet).do_gesture(what)
	_notice = "gesto: " + what
	_refresh_text()


func _changed() -> void:
	_rebuild()
	_save_view()


# ---------------------------------------------------------------- live reload

func _watched() -> Array[String]:
	var paths := CARDS + OTHER_CODE
	for folder in CODE_FOLDERS:
		for file in DirAccess.get_files_at(folder):
			if file.get_extension() in ["gd", "gdshader", "gdshaderinc"]:
				paths.append(folder.path_join(file))
	return paths


func _check_files() -> void:
	if _trial != null:
		if not _trial.is_alive():
			_end_trial()
		return
	var cards := ""
	var code := ""
	for path in _watched():
		var time := FileAccess.get_modified_time(path)
		if time == _times.get(path, -1):
			continue
		_times[path] = time
		if path in CARDS:
			cards = path
		else:
			code = path
	if code != "":
		_say("probando %s…" % code.get_file())
		_trial = Thread.new()
		_trial.start(_try_the_code)
	elif cards != "":
		if _read_json(cards) is Dictionary:
			CharacterPuppet._data = {}
			CreaturePuppet._cards = {}
			CreaturePuppet._bosses = {}
			_say("actualizado %s" % cards.get_file())
			_rebuild()
		else:
			_say("ERROR en %s" % cards.get_file())


## In another thread: the workshop in a game without a window. Returns its errors.
func _try_the_code() -> String:
	OS.set_environment(TRIAL, "1")
	var output := []
	OS.execute(OS.get_executable_path(), ["--headless", "--quit-after", str(TRIAL_FRAMES), "--path", ProjectSettings.globalize_path("res://"),
		"res://dev/taller.tscn", "--", "--mute"], output, true)
	OS.unset_environment(TRIAL)
	var text := "".join(output)
	var at := text.find("SCRIPT ERROR")
	if at == -1:
		at = text.find("SHADER ERROR")
	return text.substr(at, 400) if at != -1 else ""


func _end_trial() -> void:
	var problem: String = _trial.wait_to_finish()
	_trial = null
	var file := FileAccess.open(DIR.path_join("error.txt"), FileAccess.WRITE)
	file.store_string(problem)
	file.close()
	if problem != "":
		_say("ERROR: " + problem.get_slice("\n", 0).left(90))
		return
	_save_view()
	Game.quit(RESTART_CODE, "code_changed")


## What the game without a window does: a while of each page and animation.
func _go_through_everything() -> void:
	var step := _trial_frames / 3
	if _trial_frames % 3 == 0:
		if step >= PAGES.size() * ANIMATIONS.size():
			get_tree().quit()
			return
		view.page = PAGES.keys()[step / ANIMATIONS.size()]
		view.animation = ANIMATIONS.keys()[step % ANIMATIONS.size()]
		view.focus = ""
		_rebuild()
	_trial_frames += 1
	_advance(0.05)


func _say(notice: String) -> void:
	_notice = "%s  %s" % [Time.get_time_string_from_system(), notice]
	_refresh_text()


# ---------------------------------------------------------------- the agent

func _check_order() -> void:
	var path := DIR.path_join("orden.json")
	var order: Variant = _read_json(path)
	if not order is Dictionary:
		return
	DirAccess.remove_absolute(ProjectSettings.globalize_path(path))
	_merge(order)
	_changed()
	if order.has("shot"):
		await get_tree().create_timer(float(order.get("wait", 0.3)), true, false, true).timeout
		await RenderingServer.frame_post_draw
		get_viewport().get_texture().get_image().save_png(order["shot"])


## Only what makes sense: a wrong order must not leave the workshop without a view.
func _merge(values: Dictionary) -> void:
	for key: String in view:
		if values.has(key) and (typeof(values[key]) == typeof(view[key]) or (values[key] is float and view[key] is int)):
			view[key] = int(values[key]) if view[key] is int else values[key]
	if not PAGES.has(view.page):
		view.page = "players"
	if not ANIMATIONS.has(view.animation):
		view.animation = "walk"
	if not TURNS.has(view.turn):
		view.turn = "no"
	view.direction = clampi(view.direction, 1, 8)


func _save_view() -> void:
	if _in_trial:
		return
	if DisplayServer.get_name() != "headless":
		var at := DisplayServer.window_get_position()
		view.window = [at.x, at.y]
	var file := FileAccess.open(DIR.path_join("estado.json"), FileAccess.WRITE)
	if file != null:
		file.store_string(JSON.stringify(view, " "))


func _read_json(path: String) -> Variant:
	if not FileAccess.file_exists(path):
		return null
	return JSON.parse_string(FileAccess.get_file_as_string(path))
