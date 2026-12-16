class_name CombatController
extends RefCounted
## Melee and ranged auto-attack (05-combat): select a unit, start or stop
## attacking it, and turn the server's results into events for the screen
## (damage numbers, swing errors, entering and leaving combat). The client
## never decides a hit: it only asks and shows.

signal damage(fields: Dictionary)
signal swing_error(text_key: String)
signal combat_changed(in_combat: bool)
signal attack_changed(attacker_guid: int, victim_guid: int, attacking: bool)

var world: Transport
var selection := 0
var attacking := 0  # guid we are auto-attacking, 0 if none
var in_combat := false
var my_guid := 0
var _dispatcher := PacketDispatcher.new()


func _init(world_connection: Transport, own_guid: int) -> void:
	world = world_connection
	my_guid = own_guid
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.register(Opcodes.SMSG_DAMAGE_LOG, func(f: Dictionary) -> void: damage.emit(f))
	_dispatcher.register(Opcodes.SMSG_ATTACK_SWING_ERROR, func(f: Dictionary) -> void:
		swing_error.emit(Opcodes.AttackSwingError.find_key(f["reason"])))
	_dispatcher.register(Opcodes.SMSG_COMBAT_STATE, func(f: Dictionary) -> void:
		in_combat = f["in_combat"] == 1
		combat_changed.emit(in_combat))
	_dispatcher.register(Opcodes.SMSG_ATTACK_START, func(f: Dictionary) -> void:
		if f["attacker_guid"] == my_guid:
			attacking = f["victim_guid"]
		attack_changed.emit(f["attacker_guid"], f["victim_guid"], true))
	_dispatcher.register(Opcodes.SMSG_ATTACK_STOP, func(f: Dictionary) -> void:
		if f["attacker_guid"] == my_guid:
			attacking = 0
		attack_changed.emit(f["attacker_guid"], f["victim_guid"], false))
	_dispatcher.listen(world)


## Leaving the world: stops listening to the server.
func close() -> void:
	_dispatcher.close()


## Selecting only selects (as in WoW): no attack.
func select(guid: int) -> void:
	if guid == selection:
		return
	selection = guid
	world.send_fields(Opcodes.CMSG_SET_SELECTION, {"target_guid": guid})
	if guid == 0 and attacking != 0:
		stop()


## Right click on an enemy: select it and start the auto-attack.
func attack(guid: int, ranged: bool = false) -> void:
	select(guid)
	world.send_fields(Opcodes.CMSG_ATTACK_START, {"target_guid": guid, "ranged": int(ranged)})


func stop() -> void:
	world.send_fields(Opcodes.CMSG_ATTACK_STOP, {})


## What a damage line looks like over the victim: the amount, or the word
## for a miss, dodge or parry; crits bigger.
static func damage_text(f: Dictionary) -> String:
	match f["hit_result"]:
		Opcodes.AttackHitResult.HIT_MISS: return TranslationServer.translate("COMBAT_MISS")
		Opcodes.AttackHitResult.HIT_DODGE: return TranslationServer.translate("COMBAT_DODGE")
		Opcodes.AttackHitResult.HIT_PARRY: return TranslationServer.translate("COMBAT_PARRY")
	return str(f["amount"]) + ("!" if f["critical"] == 1 or f["hit_result"] == Opcodes.AttackHitResult.HIT_CRIT else "")
