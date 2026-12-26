class_name PlacesState
extends RefCounted
## Where we are and the places we know (17): the zone, the regions discovered
## and the named places of the continent (SMSG_MAP_PLACES), for the big map and
## the zone banner. The names and levels of the zones are game data.

signal zone_changed(zone: Dictionary)
signal discovered(name: String)
signal places_changed
## We walk into a town (or its like) from outside it.
signal place_entered(place: Dictionary)

## The kinds of SMSG_MAP_PLACES (PoiKind of the server).
enum Kind { NONE, START, CAPITAL, GRAVEYARD, BREACH, TOWN, HAMLET, CAMP, DUNGEON, LANDMARK, PORT }

## How far from its centre one is in each kind of place with a banner, in
## tiles. Dungeons say it themselves (SMSG_DUNGEON_STATE).
const ENTER_RADIUS := {Kind.CAPITAL: 32.0, Kind.TOWN: 20.0, Kind.HAMLET: 12.0, Kind.PORT: 20.0}
## Out only from this much further, so walking its edge does not repeat it.
const LEAVE_FACTOR := 1.5

const DATA_PATH := "res://data/zones.json"
static var _data := {}

## The last SMSG_ZONE_CHANGED; {} until the first one.
var zone := {}
## poi_id -> {poi_id, kind, zone_id, name, x, y}
var places := {}
var _inside := 0  # poi_id of the town we are in; 0 none
var _dispatcher := PacketDispatcher.new()


func _init(world: Transport) -> void:
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.register(Opcodes.SMSG_ZONE_CHANGED, func(f: Dictionary) -> void:
		zone = f
		Log.info("zone.changed", {"zone_id": f["zone_id"]})
		zone_changed.emit(f))
	_dispatcher.register(Opcodes.SMSG_EXPLORATION, func(f: Dictionary) -> void:
		Log.info("zone.explored", {"region_id": f["region_id"], "zone_id": f["zone_id"]})
		discovered.emit(f["name"]))
	_dispatcher.register(Opcodes.SMSG_MAP_PLACES, func(f: Dictionary) -> void:
		for p in f["places"]:
			places[p["poi_id"]] = p
		places_changed.emit())
	_dispatcher.listen(world)


## Leaving the world: stops listening to the server.
func close() -> void:
	_dispatcher.close()


## Every frame, with our position: tells when we get into a town.
func at(tiles: Vector2, map_id: int) -> void:
	if _inside != 0 and _is_in(places[_inside], tiles, map_id, LEAVE_FACTOR):
		return
	_inside = 0
	for poi_id: int in places:
		if _is_in(places[poi_id], tiles, map_id, 1.0):
			_inside = poi_id
			place_entered.emit(places[poi_id])
			return


static func _is_in(place: Dictionary, tiles: Vector2, map_id: int, factor: float) -> bool:
	return tiles.distance_to(Vector2(place["x"], place["y"])) <= ENTER_RADIUS.get(place["kind"], -1.0) * factor and is_on_map(place, map_id)


## {name, min_level, max_level} of a zone; {} if this client does not know it.
static func zone_info(zone_id: int) -> Dictionary:
	if _data.is_empty():
		_data = JSON.parse_string(FileAccess.get_file_as_string(DATA_PATH))["zones"]
	return _data.get(str(zone_id), {})


## Whether a place is on a map. The message does not say it: its zone does.
static func is_on_map(place: Dictionary, map_id: int) -> bool:
	return int(zone_info(place["zone_id"]).get("map_id", map_id)) == map_id


## The zones we know something of on a map, each with the centre of its places:
## [{zone_id, name, min_level, max_level, at}].
func known_zones(map_id: int) -> Array[Dictionary]:
	var by_zone := {}
	for poi_id in places:
		var p: Dictionary = places[poi_id]
		if not is_on_map(p, map_id):
			continue
		by_zone.get_or_add(p["zone_id"], []).append(Vector2(p["x"], p["y"]))
	var list: Array[Dictionary] = []
	for zone_id: int in by_zone:
		var info: Dictionary = zone if zone.get("zone_id", 0) == zone_id else zone_info(zone_id)
		if info.is_empty():
			continue
		var centre := Vector2.ZERO
		for at: Vector2 in by_zone[zone_id]:
			centre += at
		list.append({"zone_id": zone_id, "name": info["name"], "min_level": int(info["min_level"]), "max_level": int(info["max_level"]),
			"at": centre / by_zone[zone_id].size()})
	return list


## "1-10", or "60" when it is a single level.
static func level_range(min_level: int, max_level: int) -> String:
	return str(min_level) if max_level <= min_level else "%d-%d" % [min_level, max_level]


## The colour of a range of levels for ours, as WoW does with its quests: red
## (too dangerous), orange, yellow (for us), green (easy) and grey (nothing to gain).
static func level_token(level: int, min_level: int, max_level: int) -> String:
	if level < min_level - 5:
		return "difficulty_red"
	if level < min_level - 2:
		return "difficulty_orange"
	if level <= max_level:
		return "difficulty_yellow"
	return "difficulty_green" if level <= max_level + 8 else "difficulty_grey"
