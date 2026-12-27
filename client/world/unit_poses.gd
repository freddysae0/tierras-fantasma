class_name UnitPoses
extends RefCounted
## Turns what the server says about the units in sight into poses: casting a
## spell, dying and coming back to life. Our own death goes through
## DeathController. Blows come from the screen, with the damage numbers.

## A spell against an enemy from this close (tiles) is a blow with the weapon.
const MELEE_RANGE := 2.0

var view: WorldView
var my_guid := 0
var _casting := {}  # caster guid -> spell_id
var _dispatcher := PacketDispatcher.new()


func _init(world: Transport, world_view: WorldView, own_guid: int) -> void:
	view = world_view
	my_guid = own_guid
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.register(Opcodes.SMSG_SPELL_START, func(f: Dictionary) -> void:
		var e: EntityView = view.views.get(f["caster_guid"])
		_casting[f["caster_guid"]] = f["spell_id"]
		if e != null:
			e.show_cast(f["cast_time_ms"] / 1000.0))
	_dispatcher.register(Opcodes.SMSG_SPELL_GO, _on_spell_go)
	_dispatcher.register(Opcodes.SMSG_SPELL_FAILED, func(f: Dictionary) -> void:
		var e: EntityView = view.views.get(f["caster_guid"])
		# Another spell can be rejected while this one goes on.
		if e != null and _casting.get(f["caster_guid"], 0) == f["spell_id"]:
			e.interrupt_cast())
	_dispatcher.register(Opcodes.SMSG_UNIT_HEALTH, func(f: Dictionary) -> void:
		var e: EntityView = view.views.get(f["guid"])
		# Something without a maximum (a gathering node) has no life to lose.
		if e != null and f["max_health"] > 0:
			e.set_life_left(float(f["health"]) / f["max_health"])
			if not e.is_local:
				e.set_health(f["health"]))
	_dispatcher.listen(world)


## Leaving the world: stops listening to the server.
func close() -> void:
	_dispatcher.close()


func _on_spell_go(f: Dictionary) -> void:
	var e: EntityView = view.views.get(f["caster_guid"])
	if e == null:
		return
	var info := SpellState.info(f["spell_id"])
	if info.get("target_type", "") == "ENEMY" and float(info.get("range", 99.0)) <= MELEE_RANGE:
		e.show_combat_pose(true)
	else:
		e.release_cast()
