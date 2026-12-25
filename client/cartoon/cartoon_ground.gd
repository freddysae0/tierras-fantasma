class_name CartoonGround
extends RefCounted
## What ground.gdshader needs to paint the ground: the terrain of the corners
## around us and how each terrain looks (client/data/terrain_cartoon.json over
## terrain.json). There is one for the whole world, shared by its chunks.
##
## The corners of all the loaded chunks are in one picture that repeats every
## MAP_CHUNKS chunks: each chunk writes over one that is far away by now. With
## a picture per chunk, an edge or a shadow would stop at its border.

## How a terrain is painted; ground.gdshader has the same list.
enum Kind { GROUND, WATER, WALL, LIQUID, VOID, PLANKS, TILES, FURROWS, SPIRIT, ICE, COBBLE }
## What the front of a wall is made of ("face" in its card).
const FACES := {"plain": 0.0, "boards": 0.5, "bricks": 1.0}

const CARDS := "res://data/terrain_cartoon.json"
const SHADER := preload("res://cartoon/ground.gdshader")
const DETAIL_SHADER := preload("res://cartoon/ground_detail.gdshader")
## Two more than the widest square of chunks the server offers (radius 2).
const MAP_CHUNKS := 6
const MAP_SIDE := MAP_CHUNKS * TerrainData.CHUNK_SIZE
## The shore is where water is half of the mix of the corners
## (WorldView.water_at), and what is drawn never goes further than this from it:
## the feet of who stands there have to agree with the drawing.
const SHORE_MARGIN := 0.16
## What moves it: the waves of the edge and its rounded corners.
const EDGE_WOBBLE := 0.1
const SHORE_ROUNDING := 0.4
const PALETTE_ROWS := 3
const GLOWS := 0.4  # in the palette, for a liquid with its own light
const SOLID := 0xff << 24  # the last byte of a texel: it takes the light from what is next to it

static var _cards := {}
static var _palette: Image
static var _corner_texels := PackedByteArray()  # 4 bytes per terrain id
static var _foundation := -1
static var _void := -1

var material := ShaderMaterial.new()
var detail_material := ShaderMaterial.new()
var _map := Image.create(MAP_SIDE, MAP_SIDE, false, Image.FORMAT_RGBA8)
var _map_texture: ImageTexture


func _init() -> void:
	_map_texture = ImageTexture.create_from_image(_map)
	material.shader = SHADER
	material.set_shader_parameter("corners", _map_texture)
	material.set_shader_parameter("masses", _map_texture)
	material.set_shader_parameter("palette", ImageTexture.create_from_image(palette()))
	material.set_shader_parameter("map_side", float(MAP_SIDE))
	material.set_shader_parameter("wobble", EDGE_WOBBLE)
	material.set_shader_parameter("shore_rounding", SHORE_ROUNDING)
	detail_material.shader = DETAIL_SHADER


## Everything of terrain_cartoon.json. Read first from the main thread.
static func cards() -> Dictionary:
	if _cards.is_empty():
		_cards = JSON.parse_string(FileAccess.get_file_as_string(CARDS))
	return _cards


## How a terrain looks: kind, color, spot, edge and rank (the higher one covers
## the lower one). What its card does not say comes from its colour.
static func look(id: int) -> Dictionary:
	var code := TerrainData.code(id)
	var listed: Dictionary = cards()["terrains"]
	var card: Dictionary = listed.get(code, {})
	var color := Color(String(card.get("color", TerrainData.color(id).to_html(false))))
	return {
		"kind": Kind.get(String(card.get("kind", "ground")).to_upper(), Kind.GROUND),
		"color": color,
		"spot": Color(String(card["spot"])) if card.has("spot") else color.lightened(0.1),
		"edge": Color(String(card["edge"])) if card.has("edge") else color.lerp(PuppetPen.INK, 0.45),
		"straight": bool(card.get("straight", false)),
		"face": String(card.get("face", "bricks")),
		"glows": bool(card.get("glows", false)),
		"rank": listed.keys().find(code) + 1,
		"details": card.get("details", {}),
	}


## One column per terrain id; rows: colour and kind, spots and rank, edge and
## whether it is straight (of a wall, what it is made of; of the lava, that it glows).
static func palette() -> Image:
	if _palette == null:
		_palette = Image.create(256, PALETTE_ROWS, false, Image.FORMAT_RGBA8)
		for id: int in TerrainData.ids():
			var card := look(id)
			var last: float = FACES[card["face"]] if card["kind"] == Kind.WALL else GLOWS if card["glows"] else float(card["straight"])
			_palette.set_pixel(id, 0, Color(card["color"], card["kind"] / 255.0))
			_palette.set_pixel(id, 1, Color(card["spot"], card["rank"] / 255.0))
			_palette.set_pixel(id, 2, Color(card["edge"], last))
	return _palette


## What the shader reads of each terrain: its id, whether it is a wall, whether
## it is water and whether it takes the light from the ground next to it.
static func _texels() -> PackedByteArray:
	if _corner_texels.is_empty():
		var texels := PackedByteArray()
		texels.resize(256 * 4)
		for id: int in TerrainData.ids():
			var kind: int = look(id)["kind"]
			if TerrainData.code(id) == "foundation":
				_foundation = id
			elif kind == Kind.VOID:
				_void = id
			texels[id * 4] = id
			texels[id * 4 + 1] = 255 if kind == Kind.WALL else 0
			texels[id * 4 + 2] = 255 if kind == Kind.WATER else 0
			texels[id * 4 + 3] = 255 if kind == Kind.WALL or id == _foundation else 0
		_corner_texels = texels
	return _corner_texels


## Reads every file now, so the threads only have to look.
static func prepare() -> void:
	palette()
	_texels()


## The picture of the corners of a chunk (65 × 65), from any thread.
static func corners_image(corners: PackedByteArray) -> Image:
	var texels := _texels().to_int32_array()
	var ground := ground_of(corners)
	var pixels := PackedInt32Array()
	pixels.resize(corners.size())
	for i in corners.size():
		pixels[i] = texels[ground[i]] | (texels[corners[i]] & SOLID)
	return Image.create_from_data(TerrainData.CORNERS, TerrainData.CORNERS, false, Image.FORMAT_RGBA8, pixels.to_byte_array())


## The corners of a chunk with the ground that there is under its buildings:
## the nearest one (the void, only if there is no other). "foundation" is only
## what the server puts there so that nobody walks: no border around a house.
## The same array if there are none, which is nearly always.
static func ground_of(corners: PackedByteArray) -> PackedByteArray:
	var texels := _texels()
	var pending := {}
	var at := corners.find(_foundation)
	while at != -1:
		pending[at] = true
		at = corners.find(_foundation, at + 1)
	if pending.is_empty():
		return corners
	var ground := corners.duplicate()
	var queue: Array[int] = []  # it spreads from its edge
	var from_void: Array[int] = []
	for i: int in pending:
		for n in _neighbours(i):
			if not pending.has(n) and texels[ground[n] * 4 + 1] == 0:  # a wall is no ground
				(from_void if ground[n] == _void else queue).append(n)
	var next := 0
	while next < queue.size() or not from_void.is_empty():
		if next == queue.size():
			queue.append_array(from_void)
			from_void.clear()
		var i := queue[next]
		next += 1
		for n in _neighbours(i):
			if pending.erase(n):
				ground[n] = ground[i]
				queue.append(n)
	return ground


static func _neighbours(i: int) -> Array[int]:
	var side := TerrainData.CORNERS
	var found: Array[int] = []
	if i + side < side * side:
		found.append(i + side)
	if i % side > 0:
		found.append(i - 1)
	if i % side < side - 1:
		found.append(i + 1)
	if i >= side:
		found.append(i - side)
	return found


## Puts a chunk in the picture of the world. Its last row and column are the
## first ones of its neighbours, which may not have arrived yet.
func put(cx: int, cy: int, image: Image) -> void:
	var size := TerrainData.CHUNK_SIZE
	var at := Vector2i(posmod(cx, MAP_CHUNKS), posmod(cy, MAP_CHUNKS)) * size
	var whole := Rect2i(Vector2i.ZERO, image.get_size())
	for way: Vector2i in [Vector2i.ZERO, Vector2i(MAP_SIDE, 0), Vector2i(0, MAP_SIDE), Vector2i(MAP_SIDE, MAP_SIDE)]:
		_map.blit_rect(image, whole, at - way)  # what goes out on one side comes in on the other
	_map_texture.update(_map)


## The light that the world has now (CanvasModulate): the lava does not lose its own.
func set_light(light: Color) -> void:
	material.set_shader_parameter("night", Vector3(light.r, light.g, light.b))


## What the picture has for a corner of the world.
func texel(x: int, y: int) -> Color:
	return _map.get_pixel(posmod(x, MAP_SIDE), posmod(y, MAP_SIDE))
