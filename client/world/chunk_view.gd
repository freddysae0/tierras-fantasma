class_name ChunkView
extends Node2D
## One 64 × 64 chunk on screen: its terrain (TileMapLayer filled from the
## corners, a few rows per frame so loading never stalls a frame) and the
## ground decals. Fixed objects (trees, rocks) go to the entity layer so they
## sort with the characters; this node keeps them to remove them together.

const ROWS_PER_STEP := 8
const DECALS_PER_TILE := 0.35

var map_id := 0
var cx := 0
var cy := 0
var version := 0
var corners := PackedByteArray()
var objects: Array[Node2D] = []
var built := false

var _layer := TileMapLayer.new()
var _tileset: TerrainTileSet
var _next_row := 0
var _decals: Array = []  # [position, terrain id, variant]


func setup(fields: Dictionary, tileset: TerrainTileSet) -> void:
	map_id = fields["map_id"]
	cx = fields["cx"]
	cy = fields["cy"]
	version = fields["version"]
	corners = fields["corners"]
	_tileset = tileset
	name = "Chunk_%d_%d" % [cx, cy]
	position = Vector2(cx, cy) * TerrainData.CHUNK_SIZE * TerrainData.TILE_PIXELS
	_layer.tile_set = tileset.tile_set
	_layer.name = "Terrain"
	add_child(_layer)
	_plan_decals(fields["decal_seed"])


## Fills the next rows; returns true when the chunk is complete.
func build_step(rows: int = ROWS_PER_STEP) -> bool:
	var size := TerrainData.CHUNK_SIZE
	var end := mini(_next_row + rows, size)
	for y in range(_next_row, end):
		for x in size:
			var resolved := TerrainData.resolve(TerrainData.corner(corners, x, y), TerrainData.corner(corners, x + 1, y),
				TerrainData.corner(corners, x, y + 1), TerrainData.corner(corners, x + 1, y + 1))
			_layer.set_cell(Vector2i(x, y), _tileset.source_for(resolved),
				TerrainTileSet.atlas_cell(cx * size + x, cy * size + y))
	_next_row = end
	built = _next_row >= size
	if built:
		queue_redraw()
	return built


func is_walkable_local(tx: int, ty: int) -> bool:
	return TerrainData.tile_walkable(corners, tx, ty)


func free_with_objects() -> void:
	for o in objects:
		if is_instance_valid(o):
			o.queue_free()
	queue_free()


## Ground details scattered off the grid with the chunk's seed, only on the
## terrain they belong to (catalogue: terrain.decal_*). Provisional shapes
## until the decal sprites are exported.
func _plan_decals(decal_seed: int) -> void:
	var rng := RandomNumberGenerator.new()
	rng.seed = decal_seed
	var size := TerrainData.CHUNK_SIZE
	var count := int(size * size * DECALS_PER_TILE)
	for i in count:
		var p := Vector2(rng.randf() * size, rng.randf() * size)
		var t := TerrainData.corner(corners, int(p.x + 0.5), int(p.y + 0.5))
		var code := TerrainData.code(t)
		var art: String = DECAL_ART.get(code, "")
		if art != "":
			_decals.append([p * TerrainData.TILE_PIXELS, t, rng.randi_range(0, 63), art])


## Terrain code -> decal art (terrain.decal_<name>@<n>.png, 16 × 16).
const DECAL_ART := {"grass": "grass", "dirt": "dirt", "sand": "sand", "rock": "rock", "breach_ground": "breach",
	"snow": "snow", "ash": "ash", "mud": "swamp", "moss": "grass", "grass_dry": "grass"}
static var _decal_textures := {}  # art -> Array[Texture2D] (empty if not exported)


static func decal_textures(art: String) -> Array:
	if not _decal_textures.has(art):
		var list := []
		for n in 32:
			var path := "res://assets/terrain/terrain.decal_%s@%d.png" % [art, n]
			if not ResourceLoader.exists(path):
				break
			list.append(load(path))
		_decal_textures[art] = list
	return _decal_textures[art]


func _draw() -> void:
	if not built:
		return
	for d in _decals:
		var textures := decal_textures(d[3])
		if not textures.is_empty():
			draw_texture(textures[d[2] % textures.size()], (d[0] as Vector2).round() - Vector2(8, 8))
			continue
		var base := TerrainData.color(d[1])
		var color := base.lightened(0.25) if d[2] % 3 == 0 else base.darkened(0.2)
		if TerrainData.code(d[1]) == "grass" and d[2] == 7:
			color = Color("e8d36a")  # a flower now and then
		var p: Vector2 = d[0]
		draw_rect(Rect2(p.round(), Vector2(2, 1)), color)
		if d[2] % 2 == 0:
			draw_rect(Rect2(p.round() + Vector2(1, -1), Vector2(1, 1)), color)
