class_name ChunkPlan
extends RefCounted
## Everything a chunk needs before it can be put on screen, worked out in
## another thread so it never stops a frame: which tile shape goes in each cell
## (with its sheet composed), where the ground decals go and the pictures of
## its objects. ChunkView then builds the nodes from it, a little per frame.

const DECALS_PER_TILE := 0.35
## The decals are drawn in bands of rows, so no frame draws all of them.
const DECAL_BANDS := 8
## Terrain code -> decal art (terrain.decal_<name>@<n>.png, 16 × 16).
const DECAL_ART := {"grass": "grass", "dirt": "dirt", "sand": "sand", "rock": "rock", "breach_ground": "breach",
	"snow": "snow", "ash": "ash", "mud": "swamp", "moss": "grass", "grass_dry": "grass"}

var cx := 0
var cy := 0
var corners := PackedByteArray()
var objects: Array = []
var decal_seed := 0
## Shapes used: [key, sheet]; and for each cell (row by row), which one.
var shapes: Array = []
var cells := PackedInt32Array()
## One array per band: [position in pixels, texture or null, terrain id, variant].
var decals: Array = []

var thread: Thread
var ready := false  # set by TerrainArt.collect() in the main thread
var cancelled := false
var _art: TerrainArt
var _object_textures: Array = []  # only to keep them loaded


func _init(fields: Dictionary, art: TerrainArt) -> void:
	cx = fields["cx"]
	cy = fields["cy"]
	corners = fields["corners"]
	objects = fields["objects"]
	decal_seed = fields["decal_seed"]
	_art = art
	TerrainData.data()  # read here: the worker only looks at it
	TerrainWalls.prepare()


func run() -> void:
	_plan_cells()
	_plan_decals()
	var paths := {}
	for o in objects:
		for path in WorldObjectView.texture_paths(o["kind"]):
			paths[path] = true
	if not cancelled:
		_art.ask(paths.keys())
	for path in paths:
		if not cancelled:
			_object_textures.append(_art.fetch(path))


func _plan_cells() -> void:
	var size := TerrainData.CHUNK_SIZE
	cells.resize(size * size)
	var ground := TerrainWalls.ground_of(corners)
	var index_of := {}  # corner terrains packed in an int -> index in shapes
	var index_of_key := {}
	var tiles: Array = []  # for each shape
	for y in size:
		for x in size:
			var tl := TerrainData.corner(corners, x, y)
			var tr := TerrainData.corner(corners, x + 1, y)
			var bl := TerrainData.corner(corners, x, y + 1)
			var br := TerrainData.corner(corners, x + 1, y + 1)
			var under := [TerrainData.corner(ground, x, y), TerrainData.corner(ground, x + 1, y),
				TerrainData.corner(ground, x, y + 1), TerrainData.corner(ground, x + 1, y + 1)]
			var packed: int = tl | tr << 8 | bl << 16 | br << 24 | (under[0] | under[1] << 8 | under[2] << 16 | under[3] << 24) << 32
			if not index_of.has(packed):
				if cancelled:
					return
				var resolved := TerrainWalls.resolve(under, [tl, tr, bl, br])
				var key := TerrainArt.key_of(resolved)
				if not index_of_key.has(key):
					index_of_key[key] = shapes.size()
					shapes.append([key, null])
					tiles.append(resolved)
				index_of[packed] = index_of_key[key]
			cells[y * size + x] = index_of[packed]
	_art.ask_sheets(tiles)
	for i in shapes.size():
		if cancelled:
			return
		shapes[i][1] = _art.sheet_for(tiles[i])


## Ground details scattered off the grid with the chunk's seed, only on the
## terrain they belong to (catalogue: terrain.decal_*). Provisional shapes
## until the decal sprites are exported.
func _plan_decals() -> void:
	for band in DECAL_BANDS:
		decals.append([])
	var rng := RandomNumberGenerator.new()
	rng.seed = decal_seed
	var size := TerrainData.CHUNK_SIZE
	for i in int(size * size * DECALS_PER_TILE):
		if cancelled:
			return
		var p := Vector2(rng.randf() * size, rng.randf() * size)
		var t := TerrainData.corner(corners, int(p.x + 0.5), int(p.y + 0.5))
		var art: String = DECAL_ART.get(TerrainData.code(t), "")
		if art == "" or _is_walled(int(p.x), int(p.y)):
			continue
		var variant := rng.randi_range(0, 63)
		var textures := _art.decal_textures(art)
		var texture: Texture2D = textures[variant % textures.size()] if not textures.is_empty() else null
		decals[mini(int(p.y * DECAL_BANDS / size), DECAL_BANDS - 1)].append([p * TerrainData.TILE_PIXELS, texture, t, variant])


## Whether part of a wall is drawn in the tile: nothing grows on it.
func _is_walled(tx: int, ty: int) -> bool:
	return TerrainWalls.is_wall(TerrainData.corner(corners, tx, ty)) or TerrainWalls.is_wall(TerrainData.corner(corners, tx + 1, ty)) \
		or TerrainWalls.is_wall(TerrainData.corner(corners, tx, ty + 1)) or TerrainWalls.is_wall(TerrainData.corner(corners, tx + 1, ty + 1))
