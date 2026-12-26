extends Node
## A place to try the bosses: the real world screen with the simulated server,
## one boss that follows us and hits, and keys to change it, its phase, our race
## and the hour. Its life goes down with our blows and it changes phase by
## itself. Nothing here is the balance of the game: that is the server's.
##   res://dev/boss_sandbox.tscn -- --mock      (with --shots=folder: pictures, and leaves)

const MockServer := preload("res://dev/mock_server.gd")
const WORLD := "res://screens/world/world_screen.tscn"
const TEXTS := "res://dev/boss_sandbox.json"
const TEMPLATES := "res://../server/data/s08_creatures/creature_templates"
const ME := 1
const FIRST_GUID := 800000
const REACH := 2.6  # tiles from which a blow arrives
const NEAR := 1.7
const SPEED := 1.8
const HITS_EVERY := 2.0
const OUR_BLOW_EVERY := 0.45
const HEALTH := 1200
const TICK := 0.1

var _screen: Node
var _texts: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(TEXTS))
var _names := {}  # entry -> template of the server
var _entries: Array[int] = []
var _which := 0
var _phases: Array[int] = []  # the ones that change its drawing
var _phase := 0  # index in _phases
var _guid := FIRST_GUID
var _at := Vector2.ZERO
var _health := HEALTH
var _awake := true
var _night := false
var _dark_yet := false
var _until_tick := 0.0
var _until_hit := HITS_EVERY
var _until_our_blow := 0.0
var _tick := 1000
var _title := Label.new()
var _help := Label.new()
var _ready_to_play := false


func _ready() -> void:
	var folder := Game.args.shots_directory
	Game.args.shots_directory = ""  # or the world takes its own ones and leaves
	_read_bosses()
	Game.args.use_mock = true
	Game.mock_server = MockServer.new()
	Game.open_world().connect_to("127.0.0.1", 7410)
	Game.world.poll()
	Game.world.conn["account"] = "prueba"
	Game.world.conn["state"] = Opcodes.STATE_AUTHENTICATED
	Game.session = {"character": {"guid": ME, "name": "Peña", "race_id": 1, "class_id": 1}}
	Game.start_world_backlog()
	Game.world.send_fields(Opcodes.CMSG_PLAYER_LOGIN, {"guid": ME})
	Game.world.poll()
	_screen = load(WORLD).instantiate()
	add_child(_screen)
	_write_help()
	while _screen.hud.loading.active or not _screen.view.chunk_built_at(_screen.player.position):
		await get_tree().process_frame
	_ready_to_play = true
	_new_boss()
	if folder != "":
		await _take_pictures(folder)
		get_tree().quit()


func _read_bosses() -> void:
	var folder := ProjectSettings.globalize_path(TEMPLATES).simplify_path()
	for file in DirAccess.get_files_at(folder):
		if file.begins_with("mazmorra_"):
			var data: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(folder.path_join(file)))
			for list: Variant in data.values():
				if list is Array:
					for template: Dictionary in list:
						_names[int(template["entry"])] = template
	for entry: String in CreaturePuppet.bosses():
		_entries.append(int(entry))
	_entries.sort()


func _write_help() -> void:
	var layer := CanvasLayer.new()
	layer.layer = 50
	add_child(layer)
	for label: Label in [_title, _help]:
		label.theme = get_tree().root.theme
		label.add_theme_constant_override("outline_size", 6)
		label.add_theme_color_override("font_outline_color", PuppetPen.INK)
		label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		label.set_anchors_and_offsets_preset(Control.PRESET_TOP_WIDE)
		label.mouse_filter = Control.MOUSE_FILTER_IGNORE
		layer.add_child(label)
	_title.position.y = 6
	_help.position.y = 32
	_help.text = _texts["help"]
	_help.add_theme_font_size_override("font_size", UiTheme.size("font_small"))


func _new_boss() -> void:
	_receive(Opcodes.SMSG_OBJECT_DESTROY, {"guid": _guid})
	_encounter(Opcodes.EncounterState.ENCOUNTER_RESET)
	_guid += 1
	var entry := _entries[_which]
	var template: Dictionary = _names.get(entry, {})
	_phases = [1]
	for phase: String in CreaturePuppet.bosses()[str(entry)].get("phases", {}):
		if CreaturePuppet.boss_card(entry, int(phase)) != CreaturePuppet.boss_card(entry, _phases[-1]):
			_phases.append(int(phase))
	_phase = 0
	_health = HEALTH
	_at = _screen.player.position + Vector2(3.0, 0.4)
	_until_hit = HITS_EVERY
	_screen.creatures.templates[entry] = {"entry": entry, "found": 1, "name": template.get("name", str(entry)), "subname": template.get("subname", ""),
		"creature_type": 1, "family": "", "rank": 3, "sprite_key": template.get("sprite_key", ""), "combat_radius": 0.8, "npc_flags": 0, "disposition": 0}
	_receive(Opcodes.SMSG_OBJECT_CREATE, {"guid": _guid, "type": Opcodes.ObjectType.OBJECT_CREATURE, "template_id": entry, "name": "", "level": 12,
		"faction": 0, "race_id": 0, "class_id": 0, "body_type": 0, "skin_tone": 0, "head": 0, "hair_style": 0, "hair_color": 0, "beard": 0,
		"x": _at.x, "y": _at.y, "facing": 1, "speed": SPEED, "is_ghost": 0})
	_say_health(_guid, _health, HEALTH)
	_encounter(Opcodes.EncounterState.ENCOUNTER_START)
	_screen._set_target(_guid)
	_write_title()


func _write_title() -> void:
	var entry := _entries[_which]
	_title.text = _texts["title"] % [_names.get(entry, {}).get("name", str(entry)), _which + 1, _entries.size(), _phase + 1, _phases.size()]


func _input(event: InputEvent) -> void:
	var key := event as InputEventKey
	if key == null or not key.pressed or not _ready_to_play or get_viewport().gui_get_focus_owner() is LineEdit:
		return
	match key.keycode:
		KEY_SPACE:
			_hit_it()
		KEY_F5, KEY_F6:
			_which = posmod(_which + (1 if key.keycode == KEY_F6 else -1), _entries.size())
			_new_boss()
		KEY_F7:
			_change_phase((_phase + 1) % _phases.size())
		KEY_F8:
			if _health > 0:
				_wound(_health)
			else:
				_new_boss()
		KEY_F9:
			_change_me("race_id", 8)
		KEY_F10:
			_change_me("class_id", 10)
		KEY_F11:
			_night = not _night
		KEY_F12:
			_awake = not _awake
		_:
			return
	get_viewport().set_input_as_handled()


func _hit_it() -> void:
	if _until_our_blow > 0.0 or _screen.player == null:
		return
	_until_our_blow = OUR_BLOW_EVERY
	if _health > 0 and _screen.player.position.distance_to(_at) < REACH:
		_wound(randi_range(45, 75))
	else:
		_screen.view.views[ME].show_combat_pose(true)  # to the air


func _wound(amount: int) -> void:
	_health = maxi(0, _health - amount)
	_damage(ME, _guid, amount)
	_say_health(_guid, _health, HEALTH)
	if _health == 0:
		_encounter(Opcodes.EncounterState.ENCOUNTER_WON)
		return
	var reached := int((1.0 - float(_health) / HEALTH) * _phases.size())
	if reached > _phase:
		_change_phase(reached)


func _change_phase(to: int) -> void:
	if _health > 0:
		_phase = to
		_encounter(Opcodes.EncounterState.ENCOUNTER_PHASE)
		_write_title()


## Our body with another race or class; the server knows nothing.
func _change_me(field: String, count: int) -> void:
	var me: EntityView = _screen.view.views[ME]
	me.fields[field] = int(me.fields[field]) % count + 1
	me.put_art_on()


func _process(delta: float) -> void:
	if not _ready_to_play or Game.world == null:  # not in the world yet, or leaving
		return
	for ambience: WorldAmbience in _screen.find_children("*", "WorldAmbience", true, false) if _night or _dark_yet else []:
		_dark_yet = _night
		ambience.set_process(not _night)
		ambience.day_night.hour = 1.0
	_until_our_blow -= delta
	_until_tick -= delta
	if _until_tick <= 0.0:
		_until_tick = TICK
		_tick += 2
		_live()


## It comes to us and, when near, hits.
func _live() -> void:
	if _health == 0:
		return
	var way: Vector2 = _screen.player.position - _at
	var walks := _awake and way.length() > NEAR
	if walks:
		_at += way.normalized() * SPEED * TICK
	var facing := (1 if way.x < 0.0 else 2) if absf(way.x) > absf(way.y) else (3 if way.y < 0.0 else 0)
	_receive(Opcodes.SMSG_MOVE_UPDATE, {"guid": _guid, "x": _at.x, "y": _at.y, "facing": facing, "moving": int(walks), "server_tick": _tick})
	_until_hit -= TICK
	if _awake and not walks and _until_hit <= 0.0:
		_until_hit = HITS_EVERY
		_damage(_guid, ME, randi_range(6, 14))  # it does not take life from us: here nobody dies


func _damage(who: int, whom: int, amount: int) -> void:
	_receive(Opcodes.SMSG_DAMAGE_LOG, {"attacker_guid": who, "victim_guid": whom, "spell_id": 0, "amount": amount, "school": 0,
		"hit_result": 0, "critical": int(randf() < 0.15), "blocked": 0, "overkill": 0})


func _say_health(guid: int, health: int, most: int) -> void:
	_receive(Opcodes.SMSG_UNIT_HEALTH, {"guid": guid, "health": health, "max_health": most, "power_type": 0, "power": 0, "max_power": 0, "secondary_power": 0})


func _encounter(state: Opcodes.EncounterState) -> void:
	_receive(Opcodes.SMSG_ENCOUNTER, {"boss_guid": _guid, "template_id": _entries[_which], "state": state, "phase": _phases[_phase] if not _phases.is_empty() else 1, "elapsed_ms": 0})


func _receive(opcode: int, fields: Dictionary) -> void:
	Game.world.packet_received.emit(opcode, PacketCodec.write_fields(opcode, fields))


func _take_pictures(folder: String) -> void:
	for entry: int in [3101, 3302, 3502, 3803]:
		_which = _entries.find(entry)
		_new_boss()
		await get_tree().create_timer(3.0).timeout
		_hit_it()
		await _picture(folder, "%d_fight" % entry)
		_change_phase(_phases.size() - 1)
		await _picture(folder, "%d_last_phase" % entry)
	_night = true
	_change_me("race_id", 8)
	await get_tree().create_timer(2.5).timeout
	await _picture(folder, "night")
	_wound(_health)
	await _picture(folder, "dead")


func _picture(folder: String, file: String) -> void:
	await get_tree().create_timer(0.8).timeout
	await RenderingServer.frame_post_draw
	get_viewport().get_texture().get_image().save_png(folder.path_join("sandbox_%s.png" % file))
