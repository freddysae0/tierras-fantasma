class_name ChunkView
extends Node2D
## One 64 × 64 chunk on screen: its terrain (TileMapLayer), the ground decals
## and its fixed objects. ChunkPlan works everything out in a worker thread
## and build_step() puts it on screen a little per frame, so loading never
## stalls one. The objects (trees, rocks) go to the entity layer so they sort
## with the characters; this node keeps them to remove them together.

const ROWS_PER_STEP := 4
const SOURCES_PER_STEP := 2
const OBJECTS_PER_STEP := 4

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
var _layer := TileMapLayer.new()
var _tileset: TerrainTileSet
var _source_ids := PackedInt32Array()  # for each shape of the plan
var _next_row := 0
var _next_band := 0


## [param object_layer]: where its trees and rocks go.
func setup(fields: Dictionary, art: TerrainArt, object_layer: Node2D) -> void:
	map_id = fields["map_id"]
	cx = fields["cx"]
	cy = fields["cy"]
	version = fields["version"]
	corners = fields["corners"]
	_object_layer = object_layer
	_tileset = TerrainTileSet.new(art)
	_plan = art.plan_chunk(fields)
	name = "Chunk_%d_%d" % [cx, cy]
	position = Vector2(cx, cy) * TerrainData.CHUNK_SIZE * TerrainData.TILE_PIXELS
	_layer.name = "Terrain"
	add_child(_layer)


## Whether build_step() has something to do (the plan is ready).
func can_build() -> bool:
	return _plan != null and _plan.ready


## Does the next bit of work; returns true when the chunk is complete.
func build_step() -> bool:
	if _source_ids.size() < _plan.shapes.size():
		_add_sources()
	elif _next_row < TerrainData.CHUNK_SIZE:
		_fill_rows()
	elif _next_band < _plan.decals.size():
		var band := DecalBand.new()
		band.decals = _plan.decals[_next_band]
		add_child(band)
		_next_band += 1
		built = _next_band >= _plan.decals.size()
	elif objects.size() < _plan.objects.size():
		for i in mini(OBJECTS_PER_STEP, _plan.objects.size() - objects.size()):
			var object := WorldObjectView.new()
			object.setup(_plan.objects[objects.size()])
			_object_layer.add_child(object)
			objects.append(object)
	else:
		_plan = null
		return true
	return false


func _add_sources() -> void:
	for i in mini(SOURCES_PER_STEP, _plan.shapes.size() - _source_ids.size()):
		var shape: Array = _plan.shapes[_source_ids.size()]
		_source_ids.append(_tileset.add_source(shape[0], shape[1]))
	if _source_ids.size() == _plan.shapes.size():
		_layer.tile_set = _tileset.tile_set  # once complete: each change redraws the layer


func _fill_rows() -> void:
	var size := TerrainData.CHUNK_SIZE
	var end := mini(_next_row + ROWS_PER_STEP, size)
	for y in range(_next_row, end):
		for x in size:
			_layer.set_cell(Vector2i(x, y), _source_ids[_plan.cells[y * size + x]],
				TerrainTileSet.atlas_cell(cx * size + x, cy * size + y))
	_next_row = end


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


## The decals of some rows of the chunk.
class DecalBand extends Node2D:
	var decals: Array = []

	func _draw() -> void:
		for d in decals:
			var p: Vector2 = d[0].round()
			if d[1] != null:
				draw_texture(d[1], p - Vector2(8, 8))
				continue
			var base := TerrainData.color(d[2])
			var color := base.lightened(0.25) if d[3] % 3 == 0 else base.darkened(0.2)
			if TerrainData.code(d[2]) == "grass" and d[3] == 7:
				color = Color("e8d36a")  # a flower now and then
			draw_rect(Rect2(p, Vector2(2, 1)), color)
			if d[3] % 2 == 0:
				draw_rect(Rect2(p + Vector2(1, -1), Vector2(1, 1)), color)
