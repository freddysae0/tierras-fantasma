extends RefCounted
## Simulated world generator for --mock. The real generator (spec 22) runs in
## the server from the world seed; this one only needs to look like a world:
## sea, beaches, meadows with paths, rocky hills, trees and rocks.
## Deterministic: same seed and chunk, same data.

const CHUNK := TerrainData.CHUNK_SIZE
const CORNERS := TerrainData.CORNERS
const VERSION := 2  # bump when the mock world changes, so caches refresh
## Object kinds (ids of shared/data/world_objects.json).
const KIND_OAK := 1
const KIND_PINE := 2
const KIND_BIRCH := 4
const KIND_BUSH := 5
const KIND_ROCK_SMALL := 6
const KIND_ROCK_LARGE := 7
const KIND_REEDS := 8
const SAFE_RADIUS := 7.0  # tiles of meadow around each start position

var seed_value: int
var safe_spots: Array[Vector2] = []
var _height := FastNoiseLite.new()
var _paths := FastNoiseLite.new()
var _ids := {}
## Generated chunks, shared by every mock world with the same seed and spawn
## points (the tests create many): "seed:map:cx:cy" -> fields.
static var _chunks := {}


func _init(world_seed: int = 1347, spawn_points: Array[Vector2] = [Vector2(32.5, 32.5)]) -> void:
	seed_value = world_seed
	safe_spots = spawn_points
	_height.seed = world_seed
	_height.frequency = 0.012
	_height.fractal_octaves = 4
	_paths.seed = world_seed + 1
	_paths.frequency = 0.02
	for id in TerrainData.ids():
		_ids[TerrainData.code(id)] = id


## SMSG_CHUNK_DATA fields of a chunk.
func chunk(map_id: int, cx: int, cy: int) -> Dictionary:
	var key := "%d:%s:%d:%d:%d" % [seed_value, str(safe_spots), map_id, cx, cy]
	if _chunks.has(key):
		return _chunks[key]
	var corners := PackedByteArray()
	corners.resize(CORNERS * CORNERS)
	for y in CORNERS:
		for x in CORNERS:
			corners[y * CORNERS + x] = _terrain_at(map_id, cx * CHUNK + x, cy * CHUNK + y)
	var rng := RandomNumberGenerator.new()
	rng.seed = hash(key) ^ seed_value
	var objects := []
	for i in 140:
		var tx := rng.randi_range(0, CHUNK - 1)
		var ty := rng.randi_range(0, CHUNK - 1)
		var here := corners[ty * CORNERS + tx]
		var world := Vector2(cx * CHUNK + tx + 0.5, cy * CHUNK + ty + 0.5)
		if _near_safe_spot(world, 3.0):
			continue
		var jitter := Vector2(rng.randf_range(-0.3, 0.3), rng.randf_range(-0.2, 0.2))
		if here == _ids["grass"] and rng.randf() < 0.55:
			var kinds := [KIND_OAK, KIND_OAK, KIND_PINE, KIND_BIRCH, KIND_BUSH, KIND_BUSH, KIND_ROCK_SMALL]
			objects.append({"kind": kinds[rng.randi() % kinds.size()], "x": world.x + jitter.x, "y": world.y + jitter.y})
		elif here == _ids["rock"] and rng.randf() < 0.4:
			objects.append({"kind": KIND_ROCK_LARGE if rng.randf() < 0.5 else KIND_ROCK_SMALL, "x": world.x, "y": world.y})
		elif here == _ids["sand"] and rng.randf() < 0.15:
			objects.append({"kind": KIND_REEDS, "x": world.x + jitter.x, "y": world.y + jitter.y})
		if objects.size() >= 255:
			break
	var fields := {"map_id": map_id, "cx": cx, "cy": cy, "version": VERSION, "decal_seed": rng.randi(),
		"corners": corners, "objects": objects}
	_chunks[key] = fields
	return fields


## Whether a tile can be walked on (all four corners walkable).
func is_walkable(map_id: int, tx: int, ty: int) -> bool:
	var cx := floori(float(tx) / CHUNK)
	var cy := floori(float(ty) / CHUNK)
	var data := chunk(map_id, cx, cy)
	return TerrainData.tile_walkable(data["corners"], tx - cx * CHUNK, ty - cy * CHUNK)


## Whether a tile is swimmable water (all four corners swim), movement v2.
func is_water(map_id: int, tx: int, ty: int) -> bool:
	var cx := floori(float(tx) / CHUNK)
	var cy := floori(float(ty) / CHUNK)
	var corners: PackedByteArray = chunk(map_id, cx, cy)["corners"]
	var lx := tx - cx * CHUNK
	var ly := ty - cy * CHUNK
	for c in [TerrainData.corner(corners, lx, ly), TerrainData.corner(corners, lx + 1, ly),
			TerrainData.corner(corners, lx, ly + 1), TerrainData.corner(corners, lx + 1, ly + 1)]:
		if not TerrainData.is_swim(c):
			return false
	return true


func _terrain_at(map_id: int, x: int, y: int) -> int:
	var h := _height.get_noise_2d(x + map_id * 10000, y)
	var spot := _distance_to_safe_spot(Vector2(x, y))
	if spot < SAFE_RADIUS:
		h = maxf(h, 0.05)  # meadow around the start
		if spot > SAFE_RADIUS - 2.0:
			h = lerpf(0.05, h, (spot - (SAFE_RADIUS - 2.0)) / 2.0)
	if h < -0.22:
		return _ids["water_deep"]
	if h < -0.1:
		return _ids["water_shallow"]
	if h < -0.04:
		return _ids["sand"]
	if h < 0.38:
		if absf(_paths.get_noise_2d(x, y + map_id * 10000)) < 0.035:
			return _ids["dirt"]
		return _ids["grass"]
	return _ids["rock"]


func _distance_to_safe_spot(p: Vector2) -> float:
	var best := INF
	for s in safe_spots:
		best = minf(best, p.distance_to(s))
	return best


func _near_safe_spot(p: Vector2, radius: float) -> bool:
	return _distance_to_safe_spot(p) < radius
