class_name CreatureCache
extends RefCounted
## Creature templates (08): name, subname, rank and the art (sprite_key),
## asked once per template_id with CMSG_CREATURE_QUERY and kept. found = 0
## is kept too, so it is never asked again.

signal arrived(entry: int)

## rank (08): 0 normal, 1 elite, 2 rare elite, 3 boss, 4 rare.
const RANK_KEYS := {1: "CREATURE_RANK_ELITE", 2: "CREATURE_RANK_RARE_ELITE", 3: "CREATURE_RANK_BOSS", 4: "CREATURE_RANK_RARE"}

var world: Transport
var templates := {}
var _queries := QueryQueue.new(_ask_server)
var _dispatcher := PacketDispatcher.new()


func _init(world_connection: Transport) -> void:
	world = world_connection
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.register(Opcodes.SMSG_CREATURE_QUERY_RESPONSE, func(f: Dictionary) -> void:
		templates[f["entry"]] = f
		_queries.answered(f["entry"])
		arrived.emit(f["entry"]))
	_dispatcher.listen(world)


## Leaving the world: stops listening to the server.
func close() -> void:
	_dispatcher.close()


## The template, asking for it the first time; {} until it arrives (or if it does not exist).
func get_template(entry: int) -> Dictionary:
	if entry == 0:
		return {}
	if not templates.has(entry):
		_queries.want(entry)
	var t: Dictionary = templates.get(entry, {})
	return t if int(t.get("found", 0)) == 1 else {}


func _ask_server(entry: int) -> void:
	world.send_fields(Opcodes.CMSG_CREATURE_QUERY, {"entry": entry})


## Whether we already know what there is to know about a template: it has
## arrived (even if it does not exist), or the unit has none (0).
func is_answered(entry: int) -> bool:
	return entry == 0 or templates.has(entry)


## Every frame: asks for the templates that had to wait their turn.
func poll() -> void:
	_queries.poll()
