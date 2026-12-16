class_name WorldMapWindow
extends GameWindow
## Big map (M) drawn from the chunks the client already has: the ones loaded
## and the ones in the disk cache (places visited before). It never asks the
## server for unseen land, so the fog of war is real (17-mundo-zonas-y-viaje.md,
## R11). One pixel per tile; the player is the white dot.

const MAP_SIZE := Vector2(420, 260)
## Pictures of chunks turned into textures per frame.
const TEXTURES_PER_FRAME := 8
const EVERYWHERE := Rect2i(-(1 << 20), -(1 << 20), 1 << 21, 1 << 21)

var view: WorldView
var cache: ChunkCache
var player_position := Vector2.ZERO
var _canvas := Control.new()
## One picture per chunk, only of the land that fits in the window: reading
## and painting it takes a while (1 s for 120 chunks), so another thread does it.
var _tiles := {}  # Vector2i -> ImageTexture
var _map := -1  # the one of _tiles
var _area := Rect2i()  # chunks asked for
var _task := -1
var _painted := {}  # Vector2i -> Image, from the thread
var _colors := PackedInt32Array()  # terrain id -> pixel


func _init() -> void:
	super("MAP_TITLE", MAP_SIZE + Vector2(16, 40))
	name = "WorldMapWindow"


func _ready() -> void:
	super()
	_canvas.custom_minimum_size = MAP_SIZE
	_canvas.clip_contents = true
	_canvas.draw.connect(_draw_map)
	body.add_child(_canvas)


func _on_open() -> void:
	_area = Rect2i()  # ask again: there may be new land
	_update_tiles()
	_canvas.queue_redraw()


func _process(_delta: float) -> void:
	if visible:
		_update_tiles()
		_canvas.queue_redraw()


func _exit_tree() -> void:
	if _task != -1:
		WorkerThreadPool.wait_for_task_completion(_task)
		_task = -1


## Chunks that fit in the window, with the player in the centre.
func visible_area() -> Rect2i:
	var low := ((player_position - MAP_SIZE / 2) / TerrainData.CHUNK_SIZE).floor()
	var high := ((player_position + MAP_SIZE / 2) / TerrainData.CHUNK_SIZE).floor()
	return Rect2i(Vector2i(low), Vector2i(high - low) + Vector2i.ONE)


func has_tile(chunk: Vector2i) -> bool:
	return _tiles.has(chunk)


## Known chunks of the window that are not drawn yet.
func missing_tiles() -> int:
	return known_chunks(visible_area()).keys().filter(func(at: Vector2i) -> bool: return not has_tile(at)).size()


## The chunks we know of on this map: loaded ones plus cached ones.
func known_chunks(area: Rect2i = EVERYWHERE, loaded: Dictionary = _loaded_chunks()) -> Dictionary:
	var result := {}  # Vector2i -> corners
	if cache != null and view != null:
		var dir := cache.root.path_join(str(view.map_id))
		if DirAccess.dir_exists_absolute(dir):
			for file in DirAccess.get_files_at(dir):
				var parts := file.get_basename().split("_")
				if parts.size() != 2:
					continue
				var at := Vector2i(int(parts[0]), int(parts[1]))
				if not area.has_point(at) or loaded.has(at):
					continue
				var fields: Variant = PacketCodec.read_fields(Opcodes.SMSG_CHUNK_DATA, FileAccess.get_file_as_bytes(dir.path_join(file)))
				if fields != null:
					result[at] = fields["corners"]
	for at: Vector2i in loaded:
		if area.has_point(at):
			result[at] = loaded[at]
	return result


func _loaded_chunks() -> Dictionary:
	var result := {}
	if view != null:
		for key in view.chunks:
			var c: ChunkView = view.chunks[key]
			result[Vector2i(c.cx, c.cy)] = c.corners
	return result


func _update_tiles() -> void:
	if view == null:
		return
	if _task != -1 and WorkerThreadPool.is_task_completed(_task):
		WorkerThreadPool.wait_for_task_completion(_task)
		_task = -1
	if _task != -1:
		return
	for at: Vector2i in _painted.keys().slice(0, TEXTURES_PER_FRAME):
		_tiles[at] = ImageTexture.create_from_image(_painted[at])
		_painted.erase(at)
	if _painted.is_empty() and (_area != visible_area() or _map != view.map_id):
		if _map != view.map_id:
			_tiles.clear()
		_map = view.map_id
		_area = visible_area()
		for at: Vector2i in _tiles.keys():
			if not _area.has_point(at):
				_tiles.erase(at)
		if _colors.is_empty():
			for id in 256:
				_colors.append(TerrainData.color(id).to_abgr32())
		_task = WorkerThreadPool.add_task(_paint.bind(_area, _loaded_chunks()), false, "world map")


## In another thread: the pictures of the chunks of an area, a pixel per tile.
func _paint(area: Rect2i, loaded: Dictionary) -> void:
	var size := TerrainData.CHUNK_SIZE
	var chunks := known_chunks(area, loaded)
	for at: Vector2i in chunks:
		var corners: PackedByteArray = chunks[at]
		var pixels := PackedInt32Array()
		pixels.resize(size * size)
		for y in size:
			for x in size:
				pixels[y * size + x] = _colors[corners[y * TerrainData.CORNERS + x]]
		_painted[at] = Image.create_from_data(size, size, false, Image.FORMAT_RGBA8, pixels.to_byte_array())


## The units in sight, with the place of each one in the map ("at").
func dots() -> Array[Dictionary]:
	var found: Array[Dictionary] = UnitDots.of(view) if view != null else ([] as Array[Dictionary])
	for dot in found:
		dot["at"] = (MAP_SIZE / 2 - player_position).round() + dot["tiles"]
	return found


func _draw_map() -> void:
	_canvas.draw_rect(Rect2(Vector2.ZERO, MAP_SIZE), Color(0, 0, 0, 0.6))
	# Centre the map on the player.
	var offset := (MAP_SIZE / 2 - player_position).round()
	for at: Vector2i in _tiles:
		_canvas.draw_texture(_tiles[at], offset + Vector2(at * TerrainData.CHUNK_SIZE))
	for dot in dots():
		UnitDots.draw(_canvas, dot["at"], dot)
	_canvas.draw_circle(MAP_SIZE / 2, 3, Color.WHITE)
	_canvas.draw_string(get_theme_default_font(), Vector2(MAP_SIZE.x / 2 - 3, 12), "N", HORIZONTAL_ALIGNMENT_LEFT, -1, UiTheme.size("font"), UiTheme.color("gold"))
