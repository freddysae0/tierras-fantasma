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


func _init() -> void:
	tile_set.tile_size = Vector2i(TerrainData.TILE_PIXELS, TerrainData.TILE_PIXELS)


## Source id for a resolved tile ({"terrain"} or {"pair", "mask"}).
func source_for(resolved: Dictionary) -> int:
	if resolved.has("terrain"):
		return _terrain_source(resolved["terrain"])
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
	return _add_source(key, images)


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
