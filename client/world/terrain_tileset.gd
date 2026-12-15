class_name TerrainTileSet
extends RefCounted
## Builds the TileSet for the terrain, one 4 × 4 atlas source per terrain
## texture and per transition shape, created on first use.
##
## Uses the exported art if it exists (client/assets/terrain/terrain.<code>.png,
## terrain.<code>#<frame>.png, terrain.t.<art>@<mask>.png). Until the
## art arrives it paints provisional textures from the terrain colours, so the
## code never waits for the art.

const ART_DIR := "res://assets/terrain"
const SHEET := 128  # 4 × 4 tiles of 32 px
const CELLS := 4

var tile_set := TileSet.new()
var _sources := {}  # key -> source id
var _masks: Array[Image] = []
var _base_images := {}  # terrain id -> Image (provisional)
var _frames := {}  # terrain id -> Array[Image] (art or provisional)
var _dark_frames := {}  # terrain id -> Array[Image], for the rim of an edge
var _edge_masks := {}  # "terrain:mask" -> [fill Image, rim Image]

## Draw order of the terrains when a tile is composed by layers (no drawn
## transition): water at the bottom, grass and snow on top. It agrees with
## every drawn pair in terrain.json (its top is always higher here).
const LAYER_ORDER := ["water_deep", "water_shallow", "water_swamp", "lava", "ice", "otherworld",
	"planks_ship", "floor_wood", "floor_stone", "cobble", "flagstone", "white_stone", "basalt", "rock",
	"cave", "mud", "sand", "desert", "ash", "dirt", "farmland", "breach_ground", "moss", "grass_dry",
	"grass", "snow"]
## How far the noise moves an edge away from the plain corner blend (0.5 = all).
const EDGE_NOISE := 0.16


func _init() -> void:
	tile_set.tile_size = Vector2i(TerrainData.TILE_PIXELS, TerrainData.TILE_PIXELS)


## Source id for a resolved tile ({"terrain"} or {"pair", "mask"}).
func source_for(resolved: Dictionary) -> int:
	if resolved.has("terrain"):
		return _terrain_source(resolved["terrain"])
	if resolved.has("blend"):
		return _blend_source(resolved["blend"])
	return _pair_source(resolved["pair"], resolved["mask"])


## Atlas cell of world tile (x, y): the texture continues across tiles.
static func atlas_cell(world_x: int, world_y: int) -> Vector2i:
	return Vector2i(posmod(world_x, CELLS), posmod(world_y, CELLS))


func source_count() -> int:
	return _sources.size()


func _terrain_source(id: int) -> int:
	var key := "t%d" % id
	if _sources.has(key):
		return _sources[key]
	return _add_source(key, _terrain_frames(id))


## The texture of a terrain: its animation frames, its art or a provisional one.
func _terrain_frames(id: int) -> Array[Image]:
	if _frames.has(id):
		return _frames[id]
	var code := TerrainData.code(id)
	var frames := int(TerrainData.terrain(id).get("frames", 1))
	var images: Array[Image] = []
	if frames > 1:
		for f in frames:
			var frame := _load_art("terrain.%s#%d" % [code, f])
			if frame == null:
				images.clear()
				break
			images.append(frame)
	else:
		var single := _load_art("terrain.%s" % code)
		if single != null:
			images.append(single)
	if images.is_empty():
		images.append(_base_image(id))
	_frames[id] = images
	return images


func _pair_source(index: int, mask: int) -> int:
	var key := "p%d@%d" % [index, mask]
	if _sources.has(key):
		return _sources[key]
	var pair := TerrainData.pair(index)
	var name := "terrain.t.%s@%d" % [pair["art"], mask]
	var frames: Array[Image] = []
	var single := _load_art(name)
	if single != null:
		frames.append(single)
	else:
		for f in 4:  # animated water edges: @mask#0..3
			var frame := _load_art("%s#%d" % [name, f])
			if frame == null:
				break
			frames.append(frame)
	if frames.is_empty():
		frames.append(_provisional_transition(_id_of(pair["top"]), _id_of(pair["bottom"]), mask))
	return _add_source(key, frames)


## A tile with no drawn transition, composed by layers: the lowest terrain
## whole, and each higher one over it with a ragged edge and a dark rim,
## in the style of the drawn transitions.
func _blend_source(corners: Array) -> int:
	var key := "b%d,%d,%d,%d" % corners
	if _sources.has(key):
		return _sources[key]
	var layers := layers_for(corners)
	var frame_count := 1
	for id in layers:
		frame_count = maxi(frame_count, _terrain_frames(id).size())
	var frames: Array[Image] = []
	for f in frame_count:
		var image := _frame_of(layers[0], f).duplicate()
		for i in range(1, layers.size()):
			var top: int = layers[i]
			var masks: Array = _edge_mask(top, layer_mask(corners, layers, i))
			var whole := Rect2i(0, 0, SHEET, SHEET)
			image.blend_rect_mask(_frame_of(top, f), masks[0], whole, Vector2i.ZERO)
			image.blend_rect_mask(_dark_frame_of(top, f), masks[1], whole, Vector2i.ZERO)
		frames.append(image)
	return _add_source(key, frames)


## The different terrains of a tile, from the lowest layer to the highest.
func layers_for(corners: Array) -> Array:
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


func _layer_rank(id: int) -> int:
	var rank := LAYER_ORDER.find(TerrainData.code(id))
	return rank if rank != -1 else LAYER_ORDER.find("dirt")


func _frame_of(id: int, f: int) -> Image:
	var frames := _terrain_frames(id)
	return frames[f % frames.size()]


func _dark_frame_of(id: int, f: int) -> Image:
	if not _dark_frames.has(id):
		var shade := Image.create(SHEET, SHEET, false, Image.FORMAT_RGBA8)
		shade.fill(Color(0, 0, 0, 0.38))
		var dark: Array[Image] = []
		for frame in _terrain_frames(id):
			var copy := frame.duplicate()
			copy.blend_rect(shade, Rect2i(0, 0, SHEET, SHEET), Vector2i.ZERO)
			dark.append(copy)
		_dark_frames[id] = dark
	var frames: Array = _dark_frames[id]
	return frames[f % frames.size()]


## Fill and rim masks of one terrain over a corner shape, for the whole 4 × 4
## sheet. The noise depends only on the sheet pixel and the terrain, and
## repeats every sheet, so neighbouring tiles meet without seams.
func _edge_mask(id: int, mask: int) -> Array:
	var key := "%d:%d" % [id, mask]
	if _edge_masks.has(key):
		return _edge_masks[key]
	var noise := _noise_field(id)
	var inside := PackedByteArray()
	inside.resize(SHEET * SHEET)
	for y in SHEET:
		var v := (posmod(y, 32) + 0.5) / 32.0
		for x in SHEET:
			var u := (posmod(x, 32) + 0.5) / 32.0
			var w := (1 - u) * (1 - v) * float(mask & 1) + u * (1 - v) * float((mask >> 1) & 1) 				+ (1 - u) * v * float((mask >> 2) & 1) + u * v * float((mask >> 3) & 1)
			# No noise where the blend is flat: a full corner stays full.
			var n := (noise[y * SHEET + x] - 0.5) * 2.0 * EDGE_NOISE * (1.0 - absf(w - 0.5) * 2.0)
			inside[y * SHEET + x] = 1 if w + n >= 0.5 else 0
	var fill_data := PackedByteArray()
	fill_data.resize(SHEET * SHEET * 4)
	var rim_data := PackedByteArray()
	rim_data.resize(SHEET * SHEET * 4)
	for y in SHEET:
		for x in SHEET:
			var i := y * SHEET + x
			if inside[i] == 0:
				continue
			_set_white(fill_data, i)
			# Rim: a top pixel touching the terrain below inside its own tile
			# (each 32 px tile of the sheet is drawn on its own).
			var lx := x % 32
			var ly := y % 32
			if (lx < 31 and inside[i + 1] == 0) or (lx > 0 and inside[i - 1] == 0) 					or (ly < 31 and inside[i + SHEET] == 0) or (ly > 0 and inside[i - SHEET] == 0):
				_set_white(rim_data, i)
	var fill := Image.create_from_data(SHEET, SHEET, false, Image.FORMAT_RGBA8, fill_data)
	var rim := Image.create_from_data(SHEET, SHEET, false, Image.FORMAT_RGBA8, rim_data)
	_edge_masks[key] = [fill, rim]
	return _edge_masks[key]


static func _set_white(data: PackedByteArray, i: int) -> void:
	data[i * 4] = 255
	data[i * 4 + 1] = 255
	data[i * 4 + 2] = 255
	data[i * 4 + 3] = 255


var _noise_fields := {}  # terrain id -> PackedFloat32Array (SHEET × SHEET)


func _noise_field(id: int) -> PackedFloat32Array:
	if not _noise_fields.has(id):
		var field := PackedFloat32Array()
		field.resize(SHEET * SHEET)
		for y in SHEET:
			for x in SHEET:
				field[y * SHEET + x] = _noise(x, y, id)
		_noise_fields[id] = field
	return _noise_fields[id]


## Smooth value noise in [0, 1], periodic every sheet, two octaves (8 and 4 px).
static func _noise(x: int, y: int, seed_id: int) -> float:
	return 0.65 * _value_noise(x, y, 8, seed_id) + 0.35 * _value_noise(x, y, 4, seed_id + 97)


static func _value_noise(x: int, y: int, cell: int, seed_id: int) -> float:
	var period := SHEET / cell
	var gx := floori(float(x) / cell)
	var gy := floori(float(y) / cell)
	var fx := float(x - gx * cell) / cell
	var fy := float(y - gy * cell) / cell
	fx = fx * fx * (3.0 - 2.0 * fx)
	fy = fy * fy * (3.0 - 2.0 * fy)
	var a := _hash(posmod(gx, period), posmod(gy, period), seed_id)
	var b := _hash(posmod(gx + 1, period), posmod(gy, period), seed_id)
	var c := _hash(posmod(gx, period), posmod(gy + 1, period), seed_id)
	var d := _hash(posmod(gx + 1, period), posmod(gy + 1, period), seed_id)
	return lerpf(lerpf(a, b, fx), lerpf(c, d, fx), fy)


static func _hash(x: int, y: int, seed_id: int) -> float:
	var h := (x * 374761393 + y * 668265263 + seed_id * 2147483647) & 0x7fffffff
	h = ((h ^ (h >> 13)) * 1274126177) & 0x7fffffff
	return float(h & 0xffff) / 65535.0


func _add_source(key: String, frames: Array[Image]) -> int:
	var sheet := frames[0]
	if frames.size() > 1:
		# Frames side by side: tile (x, y) frame i is at (x + i·4, y).
		sheet = Image.create(SHEET * frames.size(), SHEET, false, Image.FORMAT_RGBA8)
		for i in frames.size():
			sheet.blit_rect(frames[i], Rect2i(0, 0, SHEET, SHEET), Vector2i(i * SHEET, 0))
	var source := TileSetAtlasSource.new()
	source.texture = ImageTexture.create_from_image(sheet)
	source.texture_region_size = Vector2i(TerrainData.TILE_PIXELS, TerrainData.TILE_PIXELS)
	for y in CELLS:
		for x in CELLS:
			var cell := Vector2i(x, y)
			source.create_tile(cell)
			if frames.size() > 1:
				source.set_tile_animation_separation(cell, Vector2i(CELLS - 1, 0))
				source.set_tile_animation_frames_count(cell, frames.size())
				for f in frames.size():
					source.set_tile_animation_frame_duration(cell, f, 0.25)
	var id := tile_set.add_source(source)
	_sources[key] = id
	return id


func _load_art(art_name: String) -> Image:
	var path := ART_DIR.path_join(art_name + ".png")
	if not ResourceLoader.exists(path):
		return null
	var texture: Texture2D = load(path)
	var image := texture.get_image()
	if image.get_size() != Vector2i(SHEET, SHEET):
		push_warning("%s is not %dx%d" % [path, SHEET, SHEET])
		return null
	image.convert(Image.FORMAT_RGBA8)
	return image


func _id_of(code: String) -> int:
	for id in TerrainData.ids():
		if TerrainData.code(id) == code:
			return id
	return 0


## Provisional texture: flat colour with a few darker and lighter specks,
## always the same for a terrain (fixed seed).
func _base_image(id: int) -> Image:
	if _base_images.has(id):
		return _base_images[id]
	var base := TerrainData.color(id)
	var image := Image.create(SHEET, SHEET, false, Image.FORMAT_RGBA8)
	image.fill(base)
	var rng := RandomNumberGenerator.new()
	rng.seed = 1000 + id
	for i in 260:
		var p := Vector2i(rng.randi_range(0, SHEET - 2), rng.randi_range(0, SHEET - 2))
		var shade := base.darkened(0.12) if rng.randf() < 0.6 else base.lightened(0.1)
		image.fill_rect(Rect2i(p, Vector2i(rng.randi_range(1, 2), 1)), shade)
	_base_images[id] = image
	return image


## Bottom texture with the top texture painted where the mask says, with a
## rounded boundary between corners.
func _provisional_transition(top: int, bottom: int, mask: int) -> Image:
	var image := _base_image(bottom).duplicate()
	image.blend_rect_mask(_base_image(top), _mask_image(mask), Rect2i(0, 0, SHEET, SHEET), Vector2i.ZERO)
	return image


## Mask for one corner shape, the same for each of the 4 × 4 tiles: a pixel
## belongs to the top terrain if the nearest-weighted corners say so.
func _mask_image(mask: int) -> Image:
	if _masks.is_empty():
		for m in 16:
			var tile := Image.create(32, 32, false, Image.FORMAT_RGBA8)
			for y in 32:
				for x in 32:
					var u := (x + 0.5) / 32.0
					var v := (y + 0.5) / 32.0
					var w := (1 - u) * (1 - v) * float(m & 1) + u * (1 - v) * float((m >> 1) & 1) \
						+ (1 - u) * v * float((m >> 2) & 1) + u * v * float((m >> 3) & 1)
					tile.set_pixel(x, y, Color(1, 1, 1, 1.0 if w >= 0.5 else 0.0))
			var sheet := Image.create(SHEET, SHEET, false, Image.FORMAT_RGBA8)
			for ty in CELLS:
				for tx in CELLS:
					sheet.blit_rect(tile, Rect2i(0, 0, 32, 32), Vector2i(tx * 32, ty * 32))
			_masks.append(sheet)
	return _masks[mask]
