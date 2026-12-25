class_name WorldAmbience
extends Node
## What makes the world feel inhabited, in one node that the world screen
## hangs from itself: the light of the hour, the weather, the small life, the
## background of each place, the music and the sound of what happens. It looks
## at where we are and tells each part; what each place has is in
## data/ambience.json. Nothing here changes the game.

const LOOK_SECONDS := 0.5  # how often we look around for water, inns and fires
const DUNGEON_MAPS := 1000  # the maps from this one on are dungeons (juego-completo.md)
const WATER_TILES := 12  # how far away the sea is heard
const BREACH_HOURS := 6  # the bells of the Breaches: 0, 6, 12 and 18
const BREACH_STROKES := 4
const STROKE_SECONDS := 2.6
## The result of a battle may come a moment before our clock gives the hour.
const BATTLE_WAIT := 2.0
## How the people of a city take the result.
const CROWD := {"battle_won": "crowd_cheer", "battle_lost": "crowd_gasp"}

var view: WorldView
var battle: BattleController
var death: DeathController
var my_guid := 0

var clock := WorldClock.new()
var day_night := DayNight.new()
var weather_view := WeatherView.new()
var life := SmallLife.new()
var sounds: WorldSounds
var events: EventSounds
var footsteps: Footsteps
var stray := StraySounds.new(Audio.sfx)

var zone_id := 0
var dungeon_id := 0
var in_boss_fight := false
var weather := {"kind": "clear", "strength": 0.0}
var near_inn := false
var _arrived := false  # false until we have looked around after entering or being moved
var water := 0.0  # how much water there is around, 0 to 1

var _dispatcher := PacketDispatcher.new()
## What the chunks have that sounds: "cx:cy" -> [[what, position in pixels]…].
var _heard_objects := {}
var _map_id := -1
var _until_look := 0.0
var _last_hour := -1
var _was_night := false
var _strokes: Array = []  # [seconds left, sound]
var _last_turn := 0  # of the lightning
var _thunder: Array = []  # [seconds left, how far, 0 to 1]


func _init(world: Transport, world_view: WorldView, controller: WorldController, creatures: CreatureCache, items: InventoryState,
		battle_controller: BattleController, death_controller: DeathController, own_guid: int) -> void:
	name = "WorldAmbience"
	view = world_view
	battle = battle_controller
	death = death_controller
	my_guid = own_guid
	sounds = WorldSounds.new(world, view, creatures, Audio.sfx, my_guid)
	events = EventSounds.new(world, view, items, Audio.sfx, my_guid)
	sounds.encounter.connect(_on_encounter)
	events.battle_told.connect(_after_the_bell)
	events.victory.connect(_after_the_bell.bind("victory"))
	footsteps = Footsteps.new(view, creatures, Audio.sfx, life)
	battle.state_changed.connect(func() -> void: clock.hear_server(battle.state))
	controller.chunk_ready.connect(_on_chunk)
	controller.chunks_announced.connect(_on_chunks_announced)
	view.entities.child_entered_tree.connect(day_night.adopt)
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.register(Opcodes.SMSG_ZONE_CHANGED, func(f: Dictionary) -> void:
		zone_id = f["zone_id"]
		_until_look = 0.0)
	_dispatcher.register(Opcodes.SMSG_DUNGEON_STATE, func(f: Dictionary) -> void:
		dungeon_id = f["dungeon_id"]
		_until_look = 0.0)
	_dispatcher.register(Opcodes.SMSG_TELEPORT, func(_f: Dictionary) -> void: _arrived = false)
	_dispatcher.listen(world)
	add_child(day_night)
	add_child(weather_view)
	add_child(footsteps)
	weather_view.camera = view.camera
	view.add_child(life)


func _exit_tree() -> void:
	_dispatcher.close()
	sounds.close()
	events.close()
	Audio.sfx.stop_all()
	Audio.menu()


## Whether we are on a map without sky.
func is_indoors() -> bool:
	return dungeon_id != 0 or _map_id >= DUNGEON_MAPS


func _process(delta: float) -> void:
	var me: EntityView = view.views.get(my_guid)
	if me == null:
		return
	if view.map_id != _map_id:
		_on_map_changed()
	var eye := view.camera.get_screen_center_position() if view.camera.is_inside_tree() else me.position
	Audio.sfx.listener = eye
	_update_weather(delta)
	_update_light()
	_update_life(eye)
	_ring_bells(delta)
	_greet_the_sun()
	if events.is_ready():
		stray.poll(delta, _now(), eye)
	_until_look -= delta
	if _until_look <= 0.0:
		_until_look = LOOK_SECONDS
		_look_around(me)
		if view.chunk_built_at(me.tile_position()):
			sounds.set_ready()
			events.set_ready()
	sounds.poll()


func _on_map_changed() -> void:
	if _map_id >= 0:
		in_boss_fight = false
	_map_id = view.map_id
	stray.rest()
	_until_look = 0.0
	_update_light()
	day_night.jump()


func _update_weather(delta: float) -> void:
	var utc := clock.utc()
	var before: String = weather["kind"]
	weather = Weather.at(zone_id, utc)
	if is_indoors() or not Settings.get_value("video", "weather"):
		weather = {"kind": "clear", "strength": 0.0}
	if weather["kind"] != before:
		Log.info("weather.changed", {"zone_id": zone_id, "kind": weather["kind"]})
	weather_view.weather = weather
	var storm: bool = Weather.rules(weather["kind"]).get("thunder", false)
	day_night.flash = Weather.lightning(zone_id, utc) * float(weather["strength"]) if storm else 0.0
	var turn := floori(utc / Weather.LIGHTNING_EVERY)
	if turn != _last_turn:
		_last_turn = turn
		var strikes := Weather.lightning_time(zone_id, turn)
		if storm and is_finite(strikes):
			var away := Weather.thunder_delay(zone_id, turn)
			_thunder.append([strikes - utc + away, away / 3.4])
	for clap in _thunder.duplicate():
		clap[0] -= delta
		if clap[0] <= 0.0:
			_thunder.erase(clap)
			if storm:
				Audio.sfx.play("thunder", SfxPlayer.NOWHERE, -10.0 * float(clap[1]))


func _update_light() -> void:
	day_night.hour = clock.hour()
	day_night.weather = weather
	day_night.indoors = Color(String(AmbienceData.dungeon(dungeon_id)["light"])) if is_indoors() else Color(0, 0, 0, 0)
	weather_view.light = day_night.color
	EntityView.light = day_night.color


func _update_life(eye: Vector2) -> void:
	var zone := AmbienceData.zone(zone_id)
	var calm: bool = weather["kind"] in ["clear", "leaves"] or weather["strength"] < 0.4
	var night := DayNight.is_night(clock.hour())
	life.eye = eye
	life.screen = view.get_viewport_rect().size
	life.light = day_night.color
	life.fireflies = float(zone.get("fireflies", 0.0)) if night and calm and not is_indoors() else 0.0
	life.birds = zone.get("birds", "") if not night and calm and not is_indoors() else ""


## What is around: from here, the background and the music.
func _look_around(me: EntityView) -> void:
	water = water_around(view, me.tile_position())
	var inn_range: float = AmbienceData.data()["inn"]["range"] * TerrainData.TILE_PIXELS
	var places := []
	var inn := false
	for chunk in _heard_objects.values():
		for object in chunk:
			var distance: float = me.position.distance_to(object[1])
			if object[0] == "inn":
				# Leaving takes a bit more than entering, or the door would not stop.
				inn = inn or distance < inn_range * (1.25 if near_inn else 1.0)
			elif distance < LoopLayers.PLACE_TILES * TerrainData.TILE_PIXELS:
				places.append([object[0], object[1], distance])
	places.sort_custom(func(a: Array, b: Array) -> bool: return a[2] < b[2])
	if inn != near_inn:
		near_inn = inn
		if _arrived:  # appearing next to an inn is not going through its door
			Audio.play("door_open" if inn else "door_close")
	_arrived = view.chunk_built_at(me.tile_position())
	var chosen := choose(_now())
	Audio.music.want(chosen["music"], chosen["urgent"])
	Audio.layers.want(chosen["ambience"])
	Audio.layers.want_places(places)


## Where we are and how things are there.
func _now() -> Dictionary:
	return {"zone_id": zone_id, "dungeon_id": dungeon_id, "indoors": is_indoors(), "ghost": death.state == DeathController.State.GHOST,
		"night": DayNight.is_night(clock.hour()), "near_inn": near_inn, "water": water, "weather": weather, "boss": in_boss_fight}


## What music and which background fit: {music, urgent, ambience}. A boss
## before anything else; then death, the dungeon, the inn and, last, the zone.
static func choose(now: Dictionary) -> Dictionary:
	var data := AmbienceData.data()
	var zone := AmbienceData.zone(now["zone_id"])
	var found := {"music": zone["music"], "urgent": false, "ambience": {}}
	if now["indoors"]:
		var dungeon := AmbienceData.dungeon(now["dungeon_id"])
		found["music"] = dungeon["music"]
		found["ambience"] = dungeon["ambience"].duplicate()
	else:
		var ambience: Dictionary = zone["night" if now["night"] else "day"].duplicate()
		var sea: float = float(zone.get("near_water", 0.0)) * now["water"]
		if sea > 0.05:
			ambience["sea"] = maxf(ambience.get("sea", 0.0), sea)
		if now["near_inn"]:
			found["music"] = data["inn"]["music"]
			ambience.merge(data["inn"]["ambience"], true)
		var added: Dictionary = Weather.rules(now["weather"]["kind"]).get("sound", {})
		for layer in added:
			ambience[layer] = maxf(ambience.get(layer, 0.0), added[layer] * now["weather"]["strength"])
		found["ambience"] = ambience
	if now["ghost"]:
		found["music"] = data["ghost"]["music"]
		found["ambience"] = data["ghost"]["ambience"].duplicate()
	if now["boss"]:
		found["music"] = data["boss"]["music"]
		found["urgent"] = true
	return found


## How much water there is within hearing: 1 on the shore or at sea.
static func water_around(world: WorldView, tiles: Vector2) -> float:
	var wet := 0
	var seen := 0
	for y in range(-WATER_TILES, WATER_TILES + 1, 3):
		for x in range(-WATER_TILES, WATER_TILES + 1, 3):
			var ground := Footsteps.ground_at(world, tiles + Vector2(x, y))
			if ground < 0:
				continue
			seen += 1
			if TerrainData.code(ground) in ["water_deep", "water_shallow"]:
				wet += 1
	return clampf(2.5 * wet / maxi(seen, 1), 0.0, 1.0)


func _on_encounter(state: int) -> void:
	in_boss_fight = state in [Opcodes.EncounterState.ENCOUNTER_START, Opcodes.EncounterState.ENCOUNTER_PHASE]
	if state == Opcodes.EncounterState.ENCOUNTER_WON:
		Audio.music.play_once("victory")
	_until_look = 0.0


## The hours of Madrid, heard by everybody at once: those of the Breaches in
## all the world, the others only in the cities.
func _ring_bells(delta: float) -> void:
	var hour := floori(clock.hour())
	if hour != _last_hour:
		if _last_hour >= 0 and not is_indoors():
			if hour % BREACH_HOURS == 0:
				_ring_breaches()
			elif AmbienceData.zone(zone_id).get("bells", false):
				_strokes.append([0.0, "bell_small"])
		_last_hour = hour
	for stroke in _strokes.duplicate():
		stroke[0] -= delta
		if stroke[0] <= 0.0:
			if stroke[1] == "victory":
				Audio.music.play_once("victory")
			else:
				Audio.play(stroke[1])
			_strokes.erase(stroke)


## The battles begin: the bell and, under it, the Veil that tears. What was
## waiting to be told waits for the last stroke.
func _ring_breaches() -> void:
	for waiting in _strokes:
		waiting[0] += BREACH_STROKES * STROKE_SECONDS
	for i in BREACH_STROKES:
		_strokes.append([i * STROKE_SECONDS, "bell_big"])
	_strokes.append([STROKE_SECONDS / 2.0, "breach_open"])


## How a battle went, one thing after another and none over the bell.
func _after_the_bell(sound: String) -> void:
	var start := BATTLE_WAIT
	for stroke in _strokes:
		var takes := SoundBank.takes(stroke[1])
		start = maxf(start, stroke[0] + (0.0 if takes.is_empty() else SoundBank.seconds(takes[0])))
	_strokes.append([start, sound])
	if CROWD.has(sound) and AmbienceData.zone(zone_id).get("bells", false) and not is_indoors():
		_after_the_bell(CROWD[sound])


## Dawn and dusk, for who sees them.
func _greet_the_sun() -> void:
	var night := DayNight.is_night(clock.hour())
	if night != _was_night and events.is_ready() and not is_indoors():
		Audio.play("night_fall" if night else "day_break")
	_was_night = night


func _on_chunks_announced(_map: int, wanted: Array) -> void:
	var keep := {}
	for c in wanted:
		keep["%d:%d" % [c["cx"], c["cy"]]] = true
	for key in _heard_objects.keys():
		if not keep.has(key):
			_heard_objects.erase(key)


func _on_chunk(fields: Dictionary) -> void:
	var found := []
	for object in fields["objects"]:
		var sound := object_sound(object["kind"])
		if sound != "":
			found.append([sound, Vector2(object["x"], object["y"]) * TerrainData.TILE_PIXELS])
	_heard_objects["%d:%d" % [fields["cx"], fields["cy"]]] = found


## What a fixed object sounds like: its "sound" in world_objects.json or, if it
## has none, that of its code in ambience.json; "inn" for the inns; "", nothing.
static func object_sound(kind: int) -> String:
	var data := WorldObjectView.object_data(kind)
	var code: String = data.get("code", "")
	if code.ends_with("_inn"):
		return "inn"
	return data.get("sound", AmbienceData.data()["object_sounds"].get(code, ""))
