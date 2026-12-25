class_name TerrainTileSet
extends RefCounted
## The TileSet of one chunk: an atlas source per tile shape that the chunk
## uses, added when needed. The pictures come from TerrainArt, which all the
## chunks share.
##
## Each chunk has its own because adding a source to a TileSet makes every
## TileMapLayer that uses it draw all its cells again: with one for the whole
## world, a new tile shape stopped the game for a moment.

## Draw order of the terrains when a tile is composed by layers (no drawn
## transition): water at the bottom, grass and snow on top. It agrees with
## every drawn pair in terrain.json (its top is always higher here).
const LAYER_ORDER := ["void", "water_deep", "water_shallow", "water_swamp", "lava", "acid", "ink", "ice", "otherworld",
	"deck", "planks_ship", "floor_wood", "floor_stone", "cobble", "flagstone", "white_stone", "marble", "basalt", "brass", "rock",
	"cave", "flesh", "bone", "parchment", "mud", "sand", "desert", "ash", "dirt", "farmland", "breach_ground", "moss", "grass_dry",
	"grass", "snow", "carpet"]

var tile_set := TileSet.new()
var art: TerrainArt
var _sources := {}  # key -> source id


func _init(terrain_art: TerrainArt = null) -> void:
	art = terrain_art if terrain_art != null else TerrainArt.new()
	tile_set.tile_size = Vector2i(TerrainData.TILE_PIXELS, TerrainData.TILE_PIXELS)


## Source id for a resolved tile (see TerrainData.resolve).
func source_for(resolved: Dictionary) -> int:
	var key := TerrainArt.key_of(resolved)
	return _sources[key] if _sources.has(key) else add_source(key, art.sheet_for(resolved))


## Atlas cell of world tile (x, y): the texture continues across tiles.
static func atlas_cell(world_x: int, world_y: int) -> Vector2i:
	return Vector2i(posmod(world_x, TerrainArt.CELLS), posmod(world_y, TerrainArt.CELLS))


func source_count() -> int:
	return _sources.size()


## The different terrains of a tile, from the lowest layer to the highest.
static func layers_for(corners: Array) -> Array:
	var layers := []
	for id in corners:
		if not layers.has(id):
			layers.append(id)
	layers.sort_custom(func(a: int, b: int) -> bool: return _layer_rank(a) < _layer_rank(b))
	return layers


## Corner mask (TL + 2·TR + 4·BL + 8·BR) of layer i: its corners and those of
## every higher layer, so each layer covers what is under it.
static func layer_mask(corners: Array, layers: Array, i: int) -> int:
	var mask := 0
	for c in 4:
		if layers.find(corners[c]) >= i:
			mask |= 1 << c
	return mask


static func _layer_rank(id: int) -> int:
	var rank := LAYER_ORDER.find(TerrainData.code(id))
	return rank if rank != -1 else LAYER_ORDER.find("dirt")


## Adds the source of a sheet already composed ([picture, number of frames]).
func add_source(key: String, sheet: Array) -> int:
	var frames: int = sheet[1]
	var source := TileSetAtlasSource.new()
	source.texture = art.texture_for(key, sheet)
	source.texture_region_size = Vector2i(TerrainData.TILE_PIXELS, TerrainData.TILE_PIXELS)
	for y in TerrainArt.CELLS:
		for x in TerrainArt.CELLS:
			var cell := Vector2i(x, y)
			source.create_tile(cell)
			if frames > 1:
				source.set_tile_animation_separation(cell, Vector2i(TerrainArt.CELLS - 1, 0))
				source.set_tile_animation_frames_count(cell, frames)
				for f in frames:
					source.set_tile_animation_frame_duration(cell, f, 0.25)
	var id := tile_set.add_source(source)
	_sources[key] = id
	return id
