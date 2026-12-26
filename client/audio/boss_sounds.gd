class_name BossSounds
extends RefCounted
## The fights with a script, in sounds: the boss starts, changes, falls, and
## the zones on the ground that warn before they strike. Every boss has its own
## sounds (data/spell_sounds.json, "bosses"), but the warning of danger always
## sounds: it is what saves us. The zones of a boss come without a spell, so we
## know them by who puts them and what they look like.

const TOGETHER := 0.1  # seconds: the zones of one single blow
## A line or a ring that comes again this soon is the same one, that moves (the
## hand of a clock): it warns once.
const MOVING := 1.0

## A boss with a script: starts, changes phase, falls, starts over.
signal encounter(state: int)

var view: WorldView
var sfx: SfxPlayer

var _dispatcher := PacketDispatcher.new()
var _ready := false
var _bosses := {}  # guid -> template_id: one can strike from out of sight
var _new: Array = []  # the zones that have come since the last frame
var _zones := {}  # zone_id -> the zone, until it strikes
var _last := {}  # key of a zone -> [second, whether it was one that moves]


func _init(world: Transport, world_view: WorldView, player: SfxPlayer) -> void:
	view = world_view
	sfx = player
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.register(Opcodes.SMSG_ENCOUNTER, _on_encounter)
	_dispatcher.register(Opcodes.SMSG_GROUND_ZONE, _on_zone)
	_dispatcher.register(Opcodes.SMSG_GROUND_ZONE_REMOVED, func(f: Dictionary) -> void: _zones.erase(f["zone_id"]))
	_dispatcher.register(Opcodes.SMSG_TELEPORT, func(_f: Dictionary) -> void:
		_zones.clear()
		_new.clear())
	_dispatcher.listen(world)


func close() -> void:
	_dispatcher.close()


func set_ready() -> void:
	_ready = true


## Every frame: the zones that have come and those that strike now. Several of
## the same blow are one sound, that of the nearest.
func poll() -> void:
	for zone: Dictionary in _one_of_each(_new):
		_warn(zone)
	_new.clear()
	var struck := _zones.values().filter(func(z: Dictionary) -> bool: return z["strikes"] <= sfx.now.call())
	for zone: Dictionary in struck:
		_zones.erase(zone["id"])
	for zone: Dictionary in _one_of_each(struck):
		if not zone["moves"]:  # the blows of one that does not stop would not either
			_at(zone["own"].get("zone_hit", "" if zone["safe"] else "danger_hit"), zone["at"])


func _warn(zone: Dictionary) -> void:
	if zone["moves"]:
		_at(zone["own"].get("step", ""), zone["at"])
		return
	_at("danger_safe" if zone["safe"] else "danger", zone["at"])
	_at(zone["own"].get("zone", ""), zone["at"])


func _on_encounter(f: Dictionary) -> void:
	var state: String = Opcodes.EncounterState.find_key(f["state"])
	_bosses[f["boss_guid"]] = f["template_id"]
	var usual: String = SoundBank.rules()["encounter"].get(state, "")
	if f["state"] == Opcodes.EncounterState.ENCOUNTER_PHASE:
		usual = _boss(f["boss_guid"]).get("phases", {}).get(str(int(f["phase"])), usual)
	if _ready and usual != "":
		sfx.play(usual)
	encounter.emit(f["state"])


func _on_zone(f: Dictionary) -> void:
	var now: float = sfx.now.call()
	var key := "%d:%d:%d" % [f["caster_guid"], f["style"], f["shape"]]
	if f["shape"] == Opcodes.GroundShape.GROUND_LINE:
		key += ":%.1f" % f["size_b"]  # another width is another blow
	var last: Array = _last.get(key, [-INF, false])
	if now - last[0] > TOGETHER:
		last = [now, now - last[0] < MOVING and f["shape"] in [Opcodes.GroundShape.GROUND_LINE, Opcodes.GroundShape.GROUND_RING]]
		_last[key] = last
	var zone := {"id": f["zone_id"], "key": key, "at": Vector2(f["x"], f["y"]) * TerrainData.TILE_PIXELS, "strikes": now + f["warn_ms"] / 1000.0,
		"safe": f["style"] == Opcodes.GroundStyle.GROUND_SAFE, "moves": last[1], "own": _own(f)}
	_new.append(zone)
	if f["warn_ms"] > 0:  # without it, it was already striking when we came
		_zones[zone["id"]] = zone


## The sounds of a zone {zone, zone_hit, step}: those of its spell or, if it has
## none, the first of its boss that looks like it.
func _own(f: Dictionary) -> Dictionary:
	if f["spell_id"] != 0:
		return SpellSounds.of(f["spell_id"])
	var style: String = Opcodes.GroundStyle.find_key(f["style"])
	var shape: String = Opcodes.GroundShape.find_key(f["shape"])
	for rule: Dictionary in _boss(f["caster_guid"]).get("zones", []):
		if rule.get("style", style) == style and rule.get("shape", shape) == shape and is_equal_approx(rule.get("width", f["size_b"]), f["size_b"]):
			return rule
	return {}


func _boss(guid: int) -> Dictionary:
	var e: EntityView = view.views.get(guid)
	var entry: int = e.fields["template_id"] if e != null else _bosses.get(guid, 0)
	return SpellSounds.data()["bosses"].get(str(entry), {})


func _one_of_each(zones: Array) -> Array:
	var nearest := {}
	for zone: Dictionary in zones:
		var other: Dictionary = nearest.get(zone["key"], {})
		if other.is_empty() or zone["at"].distance_to(sfx.listener) < other["at"].distance_to(sfx.listener):
			nearest[zone["key"]] = zone
	return nearest.values()


func _at(sound: String, position: Vector2) -> void:
	if _ready and sound != "":
		sfx.play(sound, position)
