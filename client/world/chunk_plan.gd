class_name ChunkPlan
extends RefCounted
## Everything a chunk needs before it can be put on screen, worked out in
## another thread so it never stops a frame: the picture of its corners, the
## small things on its ground and the pictures of its objects. ChunkView then
## builds the nodes from it, a little per frame.

## The details are drawn in bands of rows: what is out of the screen is not drawn.
const DETAIL_BANDS := 8

var corners := PackedByteArray()
var objects: Array = []
var decal_seed := 0
## For CartoonGround.put().
var ground: Image
var details: Array[GroundDetails] = []  # one per band

var thread: Thread
var ready := false  # set by TerrainArt.collect() in the main thread
var cancelled := false
var _art: TerrainArt
var _object_textures: Array = []  # only to keep them loaded


func _init(fields: Dictionary, art: TerrainArt) -> void:
	corners = fields["corners"]
	objects = fields["objects"]
	decal_seed = fields["decal_seed"]
	_art = art
	CartoonGround.prepare()  # read here: the worker only looks at it


func run() -> void:
	ground = CartoonGround.corners_image(corners)
	_plan_details()
	var paths := {}
	for o in objects:
		var path := WorldObjectView.texture_path(o["kind"])
		if path != "":
			paths[path] = true
	if not cancelled:
		_art.ask(paths.keys())
	for path in paths:
		if not cancelled:
			_object_textures.append(_art.fetch(path))


## Small things scattered off the grid with the chunk's seed, each on the
## terrain it belongs to ("details" in terrain_cartoon.json).
func _plan_details() -> void:
	for band in DETAIL_BANDS:
		details.append(GroundDetails.new())
	var looks := {}  # terrain id -> CartoonGround.look()
	var rng := RandomNumberGenerator.new()
	rng.seed = decal_seed
	var size := TerrainData.CHUNK_SIZE
	for i in int(size * size * float(CartoonGround.cards()["details_per_tile"])):
		if cancelled:
			return
		var p := Vector2(rng.randf() * size, rng.randf() * size)
		var luck := rng.randf()
		var id := _whole_tile(int(p.x), int(p.y))
		if id < 0:
			continue
		if not looks.has(id):
			looks[id] = CartoonGround.look(id)
		var what := _pick(looks[id]["details"], luck)
		if what != "":
			details[int(p.y * DETAIL_BANDS / size)].add(what, p * TerrainData.TILE_PIXELS, looks[id], rng)


## The terrain of a tile, or -1 if several meet there: nothing lies on an edge.
func _whole_tile(x: int, y: int) -> int:
	var id := TerrainData.corner(corners, x, y)
	if TerrainData.corner(corners, x + 1, y) != id or TerrainData.corner(corners, x, y + 1) != id \
			or TerrainData.corner(corners, x + 1, y + 1) != id:
		return -1
	return id


## One of the keys, by its weight. [param luck]: 0 to 1.
static func _pick(weights: Dictionary, luck: float) -> String:
	var total := 0.0
	for key: String in weights:
		total += weights[key]
	var left := luck * total
	for key: String in weights:
		left -= weights[key]
		if left <= 0.0:
			return key
	return ""
