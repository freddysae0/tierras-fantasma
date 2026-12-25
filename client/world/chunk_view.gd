class_name ChunkView
extends Node2D
## One 64 × 64 chunk on screen: its ground (a single rectangle, painted by
## ground.gdshader), the small things lying on it and its fixed objects.
## ChunkPlan works everything out in a worker thread and build_step() puts it
## on screen a little per frame, so loading never stalls one. The objects
## (trees, rocks) go to the entity layer so they sort with the characters; this
## node keeps them to remove them together.

const OBJECTS_PER_STEP := 4
## A step that already took this long leaves the other objects for the next one:
## the first tree of its kind has to be drawn.
const STEP_USEC := 700

var map_id := 0
var cx := 0
var cy := 0
var version := 0
var corners := PackedByteArray()
var objects: Array[Node2D] = []
## The terrain is complete (the objects may still be coming).
var built := false

var _plan: ChunkPlan
var _object_layer: Node2D
var _shadow_layer: Node
var _ground: CartoonGround
var _on_map := false  # its corners are where the shader reads them
var _next_band := 0


## [param object_layer]: where its trees and rocks go.
## [param shadow_layer]: where they cast their shadows, if anywhere.
func setup(fields: Dictionary, art: TerrainArt, object_layer: Node2D, shadow_layer: Node = null) -> void:
	map_id = fields["map_id"]
	cx = fields["cx"]
	cy = fields["cy"]
	version = fields["version"]
	corners = fields["corners"]
	_object_layer = object_layer
	_shadow_layer = shadow_layer
	_ground = art.ground
	material = _ground.material
	_plan = art.plan_chunk(fields)
	name = "Chunk_%d_%d" % [cx, cy]
	position = Vector2(cx, cy) * TerrainData.CHUNK_SIZE * TerrainData.TILE_PIXELS


## Whether build_step() has something to do (the plan is ready).
func can_build() -> bool:
	return _plan != null and _plan.ready


## Does the next bit of work; returns true when the chunk is complete.
func build_step() -> bool:
	if not _on_map:
		_ground.put(cx, cy, _plan.ground)
		_on_map = true
		queue_redraw()
	elif _next_band < _plan.details.size():
		var details := _plan.details[_next_band]
		if not details.is_empty():
			var band := DetailBand.new()
			band.mesh = details.mesh()
			band.material = _ground.detail_material
			add_child(band)
		_next_band += 1
		built = _next_band >= _plan.details.size()
	elif objects.size() < _plan.objects.size():
		var start := Time.get_ticks_usec()
		for i in mini(OBJECTS_PER_STEP, _plan.objects.size() - objects.size()):
			var object := WorldObjectView.new()
			object.setup(_plan.objects[objects.size()])
			_object_layer.add_child(object)
			if _shadow_layer != null:
				object.cast_shadow_in(_shadow_layer)
			objects.append(object)
			if Time.get_ticks_usec() - start > STEP_USEC:
				break
	else:
		_plan = null
		return true
	return false


func _draw() -> void:
	if _on_map:
		draw_rect(Rect2(Vector2.ZERO, Vector2.ONE * TerrainData.CHUNK_SIZE * TerrainData.TILE_PIXELS), Color.WHITE)


## Also stops the plan if it was still being worked out.
func free_with_objects() -> void:
	if _plan != null:
		_plan.cancelled = true
	for o in objects:
		if is_instance_valid(o):
			o.queue_free()
	queue_free()


func is_walkable_local(tx: int, ty: int) -> bool:
	return TerrainData.tile_walkable(corners, tx, ty)


## The small things on some rows of the chunk.
class DetailBand extends Node2D:
	var mesh: ArrayMesh

	func _draw() -> void:
		draw_mesh(mesh, null)
