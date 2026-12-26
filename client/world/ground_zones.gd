class_name GroundZones
extends Node2D
## The warned areas on the ground (08): between the terrain and whoever stands
## on it. The server decides who gets hurt; here they are only drawn.

signal appeared(fields: Dictionary)

var zones := {}  # zone_id -> GroundZoneView
var _dispatcher := PacketDispatcher.new()


func setup(world: Transport) -> void:
	name = "GroundZones"
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.register(Opcodes.SMSG_GROUND_ZONE, func(f: Dictionary) -> void:
		remove(f["zone_id"])
		if f["shape"] == Opcodes.GroundShape.GROUND_TILES and f["tiles"].is_empty():
			return
		var zone := GroundZoneView.new()
		zone.setup(f)
		zones[f["zone_id"]] = zone
		zone.tree_exited.connect(_forget.bind(f["zone_id"], zone))
		add_child(zone)
		appeared.emit(f))
	_dispatcher.register(Opcodes.SMSG_GROUND_ZONE_REMOVED, func(f: Dictionary) -> void: remove(f["zone_id"]))
	_dispatcher.listen(world)


## Leaving the world: stops listening to the server.
func close() -> void:
	_dispatcher.close()


func remove(zone_id: int) -> void:
	if zones.has(zone_id):
		zones[zone_id].queue_free()
		zones.erase(zone_id)


## Another map.
func clear() -> void:
	for zone_id in zones.keys():
		remove(zone_id)


func _forget(zone_id: int, zone: GroundZoneView) -> void:
	if zones.get(zone_id) == zone:
		zones.erase(zone_id)
