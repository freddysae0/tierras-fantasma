class_name CombatFx
extends Node
## What makes a fight feel like one: the effects of blows and spells, chosen by
## data (client/data/fx.json: school or spell -> art), the colour of the
## numbers, the soft shake of the camera on a big blow, and what the client
## shows when somebody levels up. Only looks: the server decides every number.

const DATA_PATH := "res://data/fx.json"
## A blow of this part of our health shakes the camera, softly.
const BIG_BLOW := 0.15
const SHAKE_PIXELS := 3.0
const SHAKE_SECONDS := 0.3

const HEADINGS: Array[String] = ["e", "se", "s", "sw", "w", "nw", "n", "ne"]

## For the sounds: a blow that hurt somebody, once it is seen.
signal landed(fields: Dictionary)
signal big_blow

static var _data := {}

var view: WorldView
var units: UnitState
var my_guid := 0
var _pending: Array = []  # [msec when it arrives, what to do], in order
var _flying := {}  # "victim:spell" -> msec when it arrives
var _shake := 0.0
var _textures := TextureQueue.new()
var _to_load: Array = []
var _dispatcher := PacketDispatcher.new()


static func data() -> Dictionary:
	if _data.is_empty():
		_data = JSON.parse_string(FileAccess.get_file_as_string(DATA_PATH))
	return _data


func setup(world: Transport, world_view: WorldView, unit_state: UnitState, own_guid: int) -> void:
	name = "CombatFx"
	view = world_view
	units = unit_state
	my_guid = own_guid
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.register(Opcodes.SMSG_SPELL_GO, _on_spell_go)
	_dispatcher.register(Opcodes.SMSG_LEVELUP_VISUAL, func(f: Dictionary) -> void: level_up(f["guid"]))
	_dispatcher.register(Opcodes.SMSG_GATHER_START, func(f: Dictionary) -> void: _over(f["node_guid"], "fx.gather_sparks@sparks"))
	_dispatcher.register(Opcodes.SMSG_CRAFT_START, func(_f: Dictionary) -> void: _over(my_guid, "fx.craft"))
	_dispatcher.listen(world)
	if _textures.in_background:
		for id: String in _all_ids():
			_to_load.append(id)


## Leaving the world: stops listening to the server.
func close() -> void:
	_dispatcher.close()
	_textures.finish()
	FxSprite.forget()


## The effect of a spell when it goes off: {flight, on_target}, "" if none.
static func spell_effect(spell_id: int) -> Dictionary:
	var info := SpellState.info(spell_id)
	var by_school: Dictionary = data()["spell_schools"].get(info.get("school", ""), {})
	var own: Dictionary = data()["spells"].get(str(spell_id), {})
	return {"flight": own.get("flight", by_school.get("flight", "")), "on_target": own.get("on_target", by_school.get("on_target", ""))}


## The effect over whoever receives a hit.
static func impact(school: int, attacker_class: int) -> String:
	var by_school: Dictionary = data()["damage_schools"].get(str(school), {})
	var id: String = by_school.get("impact", "")
	return id if id != "" else data()["weapons"].get(str(attacker_class), data()["weapons"]["0"])


## The colour token of a number: red for what we receive, the one of its
## school for the rest, gold for a critical blow.
static func number_token(f: Dictionary, own_guid: int) -> String:
	if f["victim_guid"] == own_guid:
		return "error"
	if f["critical"] == 1 or f["hit_result"] == Opcodes.AttackHitResult.HIT_CRIT:
		return "gold"
	return data()["damage_schools"].get(str(f["school"]), {}).get("color", "text")


## Shows a result of the fight: at once or, if its spell is still flying, when
## it arrives. [param then] receives the fields at that moment.
func show_damage(f: Dictionary, then: Callable) -> void:
	var arrives: int = _flying.get("%d:%d" % [f["victim_guid"], f["spell_id"]], 0) if f["spell_id"] != 0 else 0
	if arrives > Time.get_ticks_msec():
		_pending.append([arrives, _land.bind(f, then)])
	else:
		_land(f, then)


func level_up(guid: int) -> void:
	var e: EntityView = view.views.get(guid)
	if e != null:
		FxSprite.spawn(e, "fx.levelup", Vector2(0, 2), true)
		if e.puppet() is CharacterPuppet:
			(e.puppet() as CharacterPuppet).cheer()


func _process(delta: float) -> void:
	var now := Time.get_ticks_msec()
	while not _pending.is_empty() and _pending[0][0] <= now:
		(_pending.pop_front()[1] as Callable).call()
	for key in _flying.keys():
		if _flying[key] <= now:
			_flying.erase(key)
	_shake_camera(delta)
	_load_next()


## Reads the art of the fight little by little, before it is needed.
func _load_next() -> void:
	if _to_load.is_empty():
		return
	_textures.collect()
	if _textures.prepare(FxSprite.paths(_to_load[0])):
		FxSprite.frames_of(_to_load.pop_front())
		_textures.release()


static func _all_ids() -> Array:
	var ids := {"fx.levelup": true, "fx.craft": true, "fx.gather_sparks@sparks": true}
	for school in data()["damage_schools"].values():
		ids[school["impact"]] = true
	for weapon in data()["weapons"].values():
		ids[weapon] = true
	for effect in data()["spell_schools"].values() + data()["spells"].values():
		ids[effect.get("flight", "")] = true
		ids[effect.get("on_target", "")] = true
	for heading in HEADINGS:
		ids["fx.arrow@" + heading] = true
	return ids.keys().filter(func(id: String) -> bool: return not FxSprite.paths(id).is_empty())


func _land(f: Dictionary, then: Callable) -> void:
	if then.is_valid():
		then.call(f)
	var victim: EntityView = view.views.get(f["victim_guid"])
	if victim == null or f["amount"] <= 0:
		return
	var attacker: EntityView = view.views.get(f["attacker_guid"])
	FxSprite.spawn(view.entities, impact(f["school"], attacker.fields["class_id"] if attacker != null else 0), OverFeet.at(victim, OverFeet.CHEST))
	landed.emit(f)
	var ours := units.unit(my_guid)
	if f["victim_guid"] == my_guid and f["amount"] >= int(ours.get("health_max", 1) * BIG_BLOW) and int(ours.get("health_max", 1)) > 1:
		big_blow.emit()
		if Settings.get_value("video", "screen_shake"):
			_shake = SHAKE_SECONDS


func _on_spell_go(f: Dictionary) -> void:
	var caster: EntityView = view.views.get(f["caster_guid"])
	var effect := spell_effect(f["spell_id"])
	var hostile: bool = SpellState.info(f["spell_id"]).get("target_type", "") == "ENEMY"
	for t in f["targets"]:
		var target: EntityView = view.views.get(t["guid"])
		if target == null:
			continue
		if hostile and effect["flight"] != "" and caster != null and caster != target:
			_send_flying(effect["flight"], caster, target, f["spell_id"])
		elif not hostile and effect["on_target"] != "":
			_over(t["guid"], effect["on_target"])


func _send_flying(id: String, caster: EntityView, target: EntityView, spell_id: int) -> void:
	var way := target.position - caster.position
	var tiles := way.length() / TerrainData.TILE_PIXELS
	if tiles < data()["flight_min_tiles"]:
		return
	var speed: float = data()["flight_tiles_per_second"]
	var turns := FxSprite.paths(id).is_empty()  # fx.arrow has a picture for each direction
	if turns:
		id += "@" + HEADINGS[posmod(roundi(way.angle() / (TAU / 8)), 8)]
	var fx := FxSprite.fly(view.entities, id, OverFeet.at(caster, OverFeet.CHEST), target, OverFeet.offset(target, OverFeet.CHEST), speed * TerrainData.TILE_PIXELS)
	if fx != null:
		fx.turns = not turns
		if turns:
			fx.rotation = 0.0
		_flying["%d:%d" % [target.guid, spell_id]] = Time.get_ticks_msec() + int(tiles / speed * 1000.0)


## The tall effects stand on the ground with whoever has them.
func _over(guid: int, id: String) -> void:
	var e: EntityView = view.views.get(guid)
	if e != null:
		FxSprite.spawn(e, id, Vector2(0, 2), true)


func _shake_camera(delta: float) -> void:
	if _shake <= 0.0:
		return
	_shake = maxf(0.0, _shake - delta)
	var strength := SHAKE_PIXELS * _shake / SHAKE_SECONDS
	view.camera.offset = Vector2(randf_range(-strength, strength), randf_range(-strength, strength)).round()
