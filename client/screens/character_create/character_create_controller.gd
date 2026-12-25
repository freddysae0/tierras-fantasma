class_name CharacterCreateController
extends RefCounted
## Character creation logic (02-personajes.md, R5-R17). Holds the choice
## (race, class, appearance, name) and sends CMSG_CHAR_CREATE. The client only
## checks the obvious (2-12 letters) to warn early; the server decides.

signal changed
signal status_changed(text_key: String, is_error: bool)
signal created(guid: int)

const NAME_MIN := 2
const NAME_MAX := 12

var world: Transport
var race_id := 1
var class_id := 1
var appearance := {}
var busy := false
var log_event: Callable = func(_event: String, _fields: Dictionary) -> void: pass

var _dispatcher := PacketDispatcher.new()


func _init(world_connection: Transport) -> void:
	world = world_connection
	_dispatcher.state = Opcodes.STATE_AUTHENTICATED
	_dispatcher.register(Opcodes.SMSG_CHAR_CREATE, _on_create)
	world.packet_received.connect(_dispatcher.dispatch)
	set_race(1)


## Each race starts with the look that tells it apart (PortraitArt).
func set_race(id: int) -> void:
	race_id = id
	if not GameData.is_allowed(race_id, class_id):
		class_id = first_allowed_class(race_id)
	for slot in GameData.APPEARANCE_SLOTS:
		appearance[slot] = mini(int(PortraitArt.signature(race_id).get(slot, 0)), GameData.appearance_options(race_id, slot) - 1)
	changed.emit()


func set_class(id: int) -> void:
	if GameData.is_allowed(race_id, id):
		class_id = id
		changed.emit()


## Moves an appearance slot to the next (+1) or previous (-1) option, wrapping.
func step_appearance(slot: String, delta: int) -> void:
	var count := GameData.appearance_options(race_id, slot)
	appearance[slot] = posmod(int(appearance[slot]) + delta, count)
	changed.emit()


func randomize_appearance(rng: RandomNumberGenerator = null) -> void:
	if rng == null:
		rng = RandomNumberGenerator.new()
	for slot in GameData.APPEARANCE_SLOTS:
		appearance[slot] = rng.randi_range(0, GameData.appearance_options(race_id, slot) - 1)
	changed.emit()


static func first_allowed_class(race: int) -> int:
	for entry in GameData.classes():
		if GameData.is_allowed(race, int(entry["class_id"])):
			return int(entry["class_id"])
	return 0


func create(name: String) -> void:
	if busy:
		return
	var clean := name.strip_edges()
	if clean.length() < NAME_MIN or clean.length() > NAME_MAX:
		status_changed.emit("CHAR_NAME_INVALID_LENGTH", true)
		return
	busy = true
	_dispatcher.log_event = log_event
	status_changed.emit("CHAR_CREATING", false)
	var fields := {"name": clean, "race_id": race_id, "class_id": class_id}
	fields.merge(appearance)
	world.send_fields(Opcodes.CMSG_CHAR_CREATE, fields)


func _on_create(fields: Dictionary) -> void:
	busy = false
	var result: int = fields["result"]
	var key: String = Opcodes.CharCreateResult.find_key(result)
	log_event.call("character.create_result", {"ok": result == Opcodes.CharCreateResult.CHAR_CREATE_SUCCESS,
		"result": key, "race_id": race_id, "class_id": class_id})
	if result == Opcodes.CharCreateResult.CHAR_CREATE_SUCCESS:
		created.emit(fields["guid"])
	else:
		status_changed.emit(key, true)
