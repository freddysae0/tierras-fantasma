class_name TerrainArt
extends RefCounted
## The pictures of the terrain tiles: one 4 × 4 sheet per terrain texture and
## per transition shape, composed on first use and shared by every chunk.
##
## Uses the exported art if it exists (client/assets/terrain/terrain.<code>.png,
## terrain.<code>#<frame>.png, terrain.t.<art>@<mask>.png). Until the
## art arrives it paints provisional textures from the terrain colours, so the
## code never waits for the art.
##
## Composing a sheet takes tens of milliseconds, so the game does it in
## another thread (plan_chunk); the lock keeps the caches safe. Those threads
## ask the main one for the textures (fetch), see TextureQueue.

const ART_DIR := "res://assets/terrain"
const SHEET := 128  # 4 × 4 tiles of 32 px
const CELLS := 4
## How far the noise moves an edge away from the plain corner blend (0.5 = all).
const EDGE_NOISE := 0.16
## Thickness seen under the edge of a floor over the void, in pixels.
const VOID_LIP := 7


## Work in other threads (false: everything at once, for the tests).
var in_background := DisplayServer.get_name() != "headless"

var _lock := Mutex.new()
var _sheets := {}  # key -> [Image or Texture2D, number of frames]
var _textures := {}  # key -> Texture2D (main thread only)
var _masks: Array[Image] = []
var _base_images := {}  # terrain id -> Image (provisional)
var _frames := {}  # terrain id -> Array[Image] (art or provisional)
var _dark_frames := {}  # terrain id -> Array[Image], for the rim of an edge
var _edge_masks := {}  # "terrain:mask" -> [fill Image, rim Image]
var _lips := {}  # "terrain:mask" -> Image, its thickness over the void
var _decals := {}  # decal art -> Array[Texture2D] (empty if not exported)
var _plans: Array[ChunkPlan] = []
var _requests_lock := Mutex.new()
var _requests := {}  # path -> Request
var _queue: Array[Request] = []  # not served yet


## A picture that a thread needs and the main one has to load.
class Request extends RefCounted:
	var path := ""
	var texture: Texture2D
	var done := Semaphore.new()


## Starts preparing a chunk in another thread; collect() says when it is ready.
func plan_chunk(fields: Dictionary) -> ChunkPlan:
	var plan := ChunkPlan.new(fields, self)
	if in_background:
		# A thread of its own: it spends time waiting for the main one, and
		# would keep a place of WorkerThreadPool taken.
		plan.thread = Thread.new()
		plan.thread.start(plan.run)
		_plans.append(plan)
	else:
		plan.run()
		plan.ready = true
	return plan


## Every frame: loads pictures for the threads until [param until]
## (Time.get_ticks_usec), at least one, and marks the finished plans as ready.
func collect(until: int = 0) -> void:
	while _serve() and Time.get_ticks_usec() < until:
		pass
	for plan in _plans.duplicate():
		if not plan.thread.is_alive():
			plan.thread.wait_to_finish()
			plan.ready = true
			_plans.erase(plan)
			if _plans.is_empty():
				_requests.clear()  # what is used is in the other caches


## Stops the plans under way (leaving the world).
func finish() -> void:
	for plan in _plans:
		plan.cancelled = true
	for plan in _plans:
		while plan.thread.is_alive():
			if not _serve():
				RenderingServer.force_sync()  # for a get_image() of _load_art
				OS.delay_usec(200)
		plan.thread.wait_to_finish()
	_plans.clear()


## Loads the next picture a thread has asked for. Only in the main thread.
func _serve() -> bool:
	_requests_lock.lock()
	var request: Request = _queue.pop_front()
	_requests_lock.unlock()
	if request == null:
		return false
	request.texture = load(request.path)
	request.done.post()
	return true


## Asks for textures that fetch() is going to need, without waiting.
func ask(paths: Array) -> void:
	if OS.get_thread_caller_id() == OS.get_main_thread_id():
		return
	_requests_lock.lock()
	var missing := paths.filter(func(path: String) -> bool: return not _requests.has(path))
	_requests_lock.unlock()
	TextureQueue.read_files(missing)
	_requests_lock.lock()
	for path in missing:
		if not _requests.has(path):
			var request := Request.new()
			request.path = path
			_requests[path] = request
			_queue.append(request)
	_requests_lock.unlock()


## A texture of the game, from any thread.
func fetch(path: String) -> Texture2D:
	if OS.get_thread_caller_id() == OS.get_main_thread_id():
		return load(path)
	ask([path])
	_requests_lock.lock()
	var request: Request = _requests[path]
	_requests_lock.unlock()
	request.done.wait()
	request.done.post()  # for the next one who needs it
	return request.texture


## The drawn picture of a resolved tile, or "" if it has to be composed.
func _art_path(resolved: Dictionary) -> String:
	var art_name := ""
	if resolved.has("terrain"):
		if int(TerrainData.terrain(resolved["terrain"]).get("frames", 1)) <= 1:
			art_name = "terrain.%s" % TerrainData.code(resolved["terrain"])
	elif resolved.has("pair"):
		art_name = _pair_art(resolved["pair"], resolved["mask"])
	var path := ART_DIR.path_join(art_name + ".png")
	return path if art_name != "" and ResourceLoader.exists(path) else ""


## Asks for what sheet_for() is going to need for these tiles.
func ask_sheets(tiles: Array) -> void:
	ask(tiles.map(_art_path).filter(func(path: String) -> bool: return path != ""))


## Name of the sheet of a resolved tile: {"terrain"}, {"pair", "mask"}, {"blend"}
## or {"wall", "mask", "ground"} (TerrainWalls).
static func key_of(resolved: Dictionary) -> String:
	if resolved.has("terrain"):
		return "t%d" % resolved["terrain"]
	if resolved.has("wall"):
		return "w%d@%d/%s" % [resolved["wall"], resolved["mask"], key_of(resolved["ground"])]
	if resolved.has("blend"):
		return "b%d,%d,%d,%d" % resolved["blend"]
	return "p%d@%d" % [resolved["pair"], resolved["mask"]]


## The sheet of a resolved tile, [picture, number of frames]. From any thread.
func sheet_for(resolved: Dictionary) -> Array:
	var key := key_of(resolved)
	_lock.lock()
	if not _sheets.has(key):
		_sheets[key] = _compose(resolved)
	var sheet: Array = _sheets[key]
	_lock.unlock()
	return sheet


## The sheet as a texture. Only from the main thread.
func texture_for(key: String, sheet: Array) -> Texture2D:
	if not _textures.has(key):
		_textures[key] = ImageTexture.create_from_image(sheet[0]) if sheet[0] is Image else sheet[0]
	return _textures[key]


## Exported decals of a kind (terrain.decal_<name>@<n>.png, 16 × 16). From any thread.
func decal_textures(art: String) -> Array:
	_lock.lock()
	if not _decals.has(art):
		var paths := []
		for n in 32:
			var path := ART_DIR.path_join("terrain.decal_%s@%d.png" % [art, n])
			if not ResourceLoader.exists(path):
				break
			paths.append(path)
		ask(paths)
		_decals[art] = paths.map(func(path: String) -> Texture2D: return fetch(path))
	var textures: Array = _decals[art]
	_lock.unlock()
	return textures


func _compose(resolved: Dictionary) -> Array:
	# One drawn picture: it is used as it is, without copying its pixels.
	var path := _art_path(resolved)
	if path != "":
		var texture: Texture2D = fetch(path)
		if texture.get_size() == Vector2(SHEET, SHEET):
			return [texture, 1]
	var frames := _frames_for(resolved)
	return [_side_by_side(frames), frames.size()]


func _frames_for(resolved: Dictionary) -> Array[Image]:
	if resolved.has("terrain"):
		return _terrain_frames(resolved["terrain"])
	if resolved.has("pair"):
		return _pair_frames(resolved["pair"], resolved["mask"])
	if resolved.has("wall"):
		return _wall_frames(resolved)
	return _blend_frames(resolved["blend"])


## A wall over its ground (which may move: ink, acid).
func _wall_frames(resolved: Dictionary) -> Array[Image]:
	var whole := Rect2i(0, 0, SHEET, SHEET)
	var wall := _load_art("terrain.w.%s@%d" % [TerrainData.code(resolved["wall"]), resolved["mask"]])
	var frames: Array[Image] = []
	for ground in _frames_for(resolved["ground"]):
		var image: Image = ground.duplicate()
		if wall != null:
			image.blend_rect(wall, whole, Vector2i.ZERO)
		else:
			image.blend_rect_mask(_base_image(resolved["wall"]), _mask_image(resolved["mask"]), whole, Vector2i.ZERO)
		frames.append(image)
	return frames


## Frames side by side: tile (x, y) frame i is at (x + i·4, y).
func _side_by_side(frames: Array[Image]) -> Image:
	if frames.size() == 1:
		return frames[0]
	var sheet := Image.create(SHEET * frames.size(), SHEET, false, Image.FORMAT_RGBA8)
	for i in frames.size():
		sheet.blit_rect(frames[i], Rect2i(0, 0, SHEET, SHEET), Vector2i(i * SHEET, 0))
	return sheet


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


static func _pair_art(index: int, mask: int) -> String:
	return "terrain.t.%s@%d" % [TerrainData.pair(index)["art"], mask]


func _pair_frames(index: int, mask: int) -> Array[Image]:
	var pair := TerrainData.pair(index)
	var name := _pair_art(index, mask)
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
	return frames


## A tile with no drawn transition, composed by layers: the lowest terrain
## whole, and each higher one over it with a ragged edge and a dark rim,
## in the style of the drawn transitions.
func _blend_frames(corners: Array) -> Array[Image]:
	var layers := TerrainTileSet.layers_for(corners)
	var frame_count := 1
	for id in layers:
		frame_count = maxi(frame_count, _terrain_frames(id).size())
	var frames: Array[Image] = []
	for f in frame_count:
		var image := _frame_of(layers[0], f).duplicate()
		for i in range(1, layers.size()):
			var top: int = layers[i]
			var mask := TerrainTileSet.layer_mask(corners, layers, i)
			var masks: Array = _edge_mask(top, mask)
			var whole := Rect2i(0, 0, SHEET, SHEET)
			if TerrainData.code(layers[0]) == TerrainWalls.VOID:
				image.blend_rect(_lip_of(top, mask), whole, Vector2i.ZERO)
			image.blend_rect_mask(_frame_of(top, f), masks[0], whole, Vector2i.ZERO)
			image.blend_rect_mask(_dark_frame_of(top, f), masks[1], whole, Vector2i.ZERO)
		frames.append(image)
	return frames


## The dark front of a floor that ends in the void: a few pixels under its edge.
func _lip_of(id: int, mask: int) -> Image:
	var key := "%d:%d" % [id, mask]
	if not _lips.has(key):
		var fill: Image = _edge_mask(id, mask)[0]
		var floor_image := _frame_of(id, 0)
		var lip := Image.create(SHEET, SHEET, false, Image.FORMAT_RGBA8)
		for x in SHEET:
			var left := 0
			for y in SHEET:
				if y % 32 == 0:
					left = 0  # each tile of the sheet is drawn on its own
				if fill.get_pixel(x, y).a > 0.5:
					left = VOID_LIP
				elif left > 0:
					left -= 1
					lip.set_pixel(x, y, floor_image.get_pixel(x, y).darkened(0.6))
		_lips[key] = lip
	return _lips[key]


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
	var amount := 0.0 if TerrainData.terrain(id).get("edge", "") == "straight" else EDGE_NOISE
	var inside := PackedByteArray()
	inside.resize(SHEET * SHEET)
	for y in SHEET:
		var v := (posmod(y, 32) + 0.5) / 32.0
		for x in SHEET:
			var u := (posmod(x, 32) + 0.5) / 32.0
			var w := (1 - u) * (1 - v) * float(mask & 1) + u * (1 - v) * float((mask >> 1) & 1) 				+ (1 - u) * v * float((mask >> 2) & 1) + u * v * float((mask >> 3) & 1)
			# No noise where the blend is flat: a full corner stays full.
			var n := (noise[y * SHEET + x] - 0.5) * 2.0 * amount * (1.0 - absf(w - 0.5) * 2.0)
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


func _load_art(art_name: String) -> Image:
	var path := ART_DIR.path_join(art_name + ".png")
	if not ResourceLoader.exists(path):
		return null
	var image := TextureQueue.read_image(path)
	if image == null:
		image = fetch(path).get_image()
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
