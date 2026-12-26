class_name WorldMapWindow
extends GameWindow
## Big map (M) drawn from the chunks the client already has: the ones loaded
## and the ones in the disk cache (places visited before). It never asks the
## server for unseen land, so the fog of war is real (17-mundo-zonas-y-viaje.md,
## R11). One pixel per tile at first; the wheel shows more land and dragging
## moves it. On it: the zones we know with their levels, the places, where to
## go for our quests and us. From afar it is the chart of the whole world
## (tools/world/chart.py): the coast of every continent, in colour only where
## we have been, with the zones, their levels and the routes of the ships.

const MAP_SIZE := Vector2(620, 380)
## Tiles per pixel of each step of the wheel.
const STEPS: Array[int] = [1, 2, 4, 8, 16, 32]
## From this step on, the land comes from the chart and not chunk by chunk.
const CHART_STEP := 8
## Kinds of places that are marked on the chart.
const ON_THE_CHART: Array[int] = [PlacesState.Kind.CAPITAL, PlacesState.Kind.PORT, PlacesState.Kind.TOWN]
## Pictures of chunks turned into textures per frame.
const TEXTURES_PER_FRAME := 8
const EVERYWHERE := Rect2i(-(1 << 20), -(1 << 20), 1 << 21, 1 << 21)

var view: WorldView
var cache: ChunkCache
var player_position := Vector2.ZERO
var marks: MapMarks
var places: PlacesState
## func() -> int: our level, for the colour of each zone.
var level: Callable = func() -> int: return 1
var step := 1  # tiles per pixel
var pan := Vector2.ZERO  # tiles from us to the centre of the map
var _canvas := MapCanvas.new()
var _where := UiKit.dynamic_label("Where")
var _labels := []  # [Rect2, text] of the names drawn, for each frame
## One picture per chunk, only of the land that fits in the window: reading
## and painting it takes a while (1 s for 120 chunks), so another thread does it.
var _tiles := {}  # Vector2i -> ImageTexture
var _map := -1  # the one of _tiles
var _area := Rect2i()  # chunks asked for
var _task := -1
var _painted := {}  # Vector2i -> Image, waiting to be a texture
var _painting := {}  # the same, while the thread works on it
var _painting_step := 1
var _colors := PackedInt32Array()  # terrain id -> pixel
var _chart := WorldChart.new()


func _init() -> void:
	super("MAP_TITLE", Vector2(MAP_SIZE.x + 16, 40))
	name = "WorldMapWindow"


func _ready() -> void:
	super()
	_canvas.custom_minimum_size = MAP_SIZE
	_canvas.clip_contents = true
	_canvas.draw.connect(_draw_map)
	_canvas.gui_input.connect(_on_map_input)
	_canvas.text_at = _place_name_at
	body.add_child(_canvas)
	var foot := UiKit.hbox()
	_where.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	foot.add_child(_where)
	foot.add_child(UiKit.label("MAP_HINT"))
	body.add_child(foot)


func _on_open() -> void:
	pan = Vector2.ZERO
	_area = Rect2i()  # ask again: there may be new land
	_chart.forget()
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


## Shows more land ([param out]) or less, with the same centre.
func zoom(out: bool) -> void:
	var at := clampi(STEPS.find(step) + (1 if out else -1), 0, STEPS.size() - 1)
	if STEPS[at] != step:
		step = STEPS[at]
		_tiles.clear()
		_painted.clear()
		_area = Rect2i()


## The point of the map, in pixels, of some place of the world, in tiles.
func to_map(tiles: Vector2) -> Vector2:
	return (MAP_SIZE / 2 - (player_position + pan) / step).round() + tiles / step


func _on_map_input(event: InputEvent) -> void:
	if event is InputEventMouseButton and event.pressed and event.button_index in [MOUSE_BUTTON_WHEEL_UP, MOUSE_BUTTON_WHEEL_DOWN]:
		zoom(event.button_index == MOUSE_BUTTON_WHEEL_DOWN)
		_canvas.accept_event()
	elif event is InputEventMouseMotion and event.button_mask & MOUSE_BUTTON_MASK_LEFT:
		pan -= event.relative * step
		_canvas.accept_event()


## Chunks that fit in the window.
func visible_area() -> Rect2i:
	var centre := player_position + pan
	var low := ((centre - MAP_SIZE * step / 2) / TerrainData.CHUNK_SIZE).floor()
	var high := ((centre + MAP_SIZE * step / 2) / TerrainData.CHUNK_SIZE).floor()
	return Rect2i(Vector2i(low), Vector2i(high - low) + Vector2i.ONE)


func has_tile(chunk: Vector2i) -> bool:
	return _tiles.has(chunk)


## Seen from this far, and on the continent: the dungeons have no chart.
func uses_chart() -> bool:
	return step >= CHART_STEP and view != null and view.map_id == WorldChart.map_id()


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


## Where the chunks we know of are, without reading them.
func known_places() -> Array[Vector2i]:
	var list: Array[Vector2i] = []
	list.assign(_loaded_chunks().keys())
	if cache != null:
		var dir := cache.root.path_join(str(view.map_id))
		if DirAccess.dir_exists_absolute(dir):
			for file in DirAccess.get_files_at(dir):
				var parts := file.get_basename().split("_")
				if parts.size() == 2:
					list.append(Vector2i(int(parts[0]), int(parts[1])))
	return list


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
	if uses_chart():
		_chart.reveal(known_places)
		return
	if _task != -1 and WorkerThreadPool.is_task_completed(_task):
		WorkerThreadPool.wait_for_task_completion(_task)
		_task = -1
		if _painting_step == step and _map == view.map_id:
			_painted = _painting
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
		_painting = {}
		_painting_step = step
		_task = WorkerThreadPool.add_task(_paint.bind(_area, _loaded_chunks(), step, _painting), false, "world map")


## In another thread: the pictures of the chunks of an area, a pixel for
## every [param tiles] tiles.
func _paint(area: Rect2i, loaded: Dictionary, tiles: int, painted: Dictionary) -> void:
	var size := TerrainData.CHUNK_SIZE / tiles
	var chunks := known_chunks(area, loaded)
	for at: Vector2i in chunks:
		var corners: PackedByteArray = chunks[at]
		var pixels := PackedInt32Array()
		pixels.resize(size * size)
		for y in size:
			for x in size:
				pixels[y * size + x] = _colors[corners[(y * TerrainData.CORNERS + x) * tiles]]
		painted[at] = Image.create_from_data(size, size, false, Image.FORMAT_RGBA8, pixels.to_byte_array())


## The units in sight, with the place of each one in the map ("at").
func dots() -> Array[Dictionary]:
	var found: Array[Dictionary] = UnitDots.of(view) if view != null else ([] as Array[Dictionary])
	for dot in found:
		dot["at"] = to_map(dot["tiles"])
	return found


## The names of the zones we know, each in the colour of its levels for us:
## [{at, text, color}]. The one with no known place yet has no name on it.
func zone_labels() -> Array[Dictionary]:
	var list: Array[Dictionary] = []
	if places == null or view == null:
		return list
	for z in (WorldChart.zones() if uses_chart() else places.known_zones(view.map_id)):
		list.append({"at": to_map(z["at"]), "text": "%s (%s)" % [z["name"], PlacesState.level_range(z["min_level"], z["max_level"])],
			"color": UiTheme.color(PlacesState.level_token(level.call(), z["min_level"], z["max_level"]))})
	return list


## The places we know that fit in the map: [{at, kind, name}].
func place_marks() -> Array[Dictionary]:
	var list: Array[Dictionary] = []
	if places == null or view == null:
		return list
	for poi_id in places.places:
		var p: Dictionary = places.places[poi_id]
		var at := to_map(Vector2(p["x"], p["y"]))
		if uses_chart() and not p["kind"] in ON_THE_CHART:
			continue
		if PlacesState.is_on_map(p, view.map_id) and Rect2(Vector2.ZERO, MAP_SIZE).has_point(at):
			list.append({"at": at, "kind": p["kind"], "name": p["name"]})
	return list


func _place_name_at(at: Vector2) -> String:
	for p in place_marks():
		if at.distance_to(p["at"]) <= MapMarks.ICON_SIZE / 2.0:
			return p["name"]
	return zone_under(at)


## On the chart, the zone closest to a point: its name does not always fit.
func zone_under(at: Vector2) -> String:
	var best := ""
	var closest := 700.0 / step
	for z in (zone_labels() if uses_chart() else ([] as Array[Dictionary])):
		if at.distance_to(z["at"]) < closest:
			closest = at.distance_to(z["at"])
			best = z["text"]
	return best


func _draw_map() -> void:
	_canvas.draw_rect(Rect2(Vector2.ZERO, MAP_SIZE), UiTheme.color("vellum_dark"))
	var offset := to_map(Vector2.ZERO)
	var side := Vector2.ONE * TerrainData.CHUNK_SIZE / step
	if uses_chart():
		_chart.draw(_canvas, offset, float(step))
	for at: Vector2i in ({} if uses_chart() else _tiles):
		_canvas.draw_texture_rect(_tiles[at], Rect2(offset + Vector2(at) * side, side), false)
	_labels.clear()
	if marks != null:
		for goal in marks.goals():
			MapMarks.draw_goal(_canvas, to_map(goal["at"]), goal["radius"] / step, goal["turn_in"])
	var on_map := place_marks()
	for p in on_map:
		MapMarks.draw_place(_canvas, p["at"], p["kind"])
		_labels.append([Rect2(p["at"] - Vector2.ONE * 7.0, Vector2.ONE * 14.0), ""])
	if uses_chart():
		for c in WorldChart.continents():
			_draw_name(to_map(c["at"]) - Vector2(0, 14), c["name"].to_upper(), UiTheme.color("gold"), UiTheme.title_font(), UiTheme.size("font_title"), false)
		for z in zone_labels():
			_draw_name(z["at"], z["text"], z["color"], null, UiTheme.size("font_small"), false)
	else:
		for z in zone_labels():
			_draw_name(z["at"], z["text"], z["color"], UiTheme.title_font(), UiTheme.size("font_title"), true)
	for p in on_map:  # those with no room show it under the mouse
		_draw_name(p["at"] + Vector2(0, 15), p["name"], UiTheme.color("text"), null, UiTheme.size("font_small"), false)
	for dot in dots():
		UnitDots.draw(_canvas, dot["at"], dot)
	if marks != null:
		for giver in marks.givers():
			MapMarks.draw_sign(_canvas, to_map(giver["tiles"]), giver["sign"], giver["color"])
	_canvas.draw_circle(to_map(player_position), 4.5, UiTheme.color("window"))
	_canvas.draw_circle(to_map(player_position), 3, Color.WHITE)
	_canvas.draw_string(get_theme_default_font(), Vector2(MAP_SIZE.x / 2 - 3, 12), "N", HORIZONTAL_ALIGNMENT_LEFT, -1, UiTheme.size("font"), UiTheme.on_paper("title"))
	_show_where()


## A name centred on a point, if it does not cover another; [param always]
## moves it down until there is room.
func _draw_name(at: Vector2, text: String, color: Color, font: Font, font_size: int, always: bool) -> void:
	if font == null:
		font = get_theme_default_font()
	var wide := font.get_string_size(text, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size)
	var rect := Rect2((at - wide / 2.0).round(), wide)
	var other := _name_touching(rect)
	while always and other >= 0:
		rect.position.y = (_labels[other][0] as Rect2).end.y + 1.0
		other = _name_touching(rect)
	if other >= 0 or not Rect2(Vector2.ZERO, MAP_SIZE).encloses(rect):
		return
	_labels.append([rect, text])
	var base := rect.position + Vector2(0, font.get_ascent(font_size))
	_canvas.draw_string_outline(font, base, text, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size, 4, UiTheme.color("window"))
	_canvas.draw_string(font, base, text, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size, color)


func _name_touching(rect: Rect2) -> int:
	for i in _labels.size():
		if rect.intersects(_labels[i][0]):
			return i
	return -1


## Under the map: the zone where we are, with its levels.
func _show_where() -> void:
	var zone: Dictionary = places.zone if places != null else {}
	_where.text = "" if zone.is_empty() else "%s (%s)" % [zone["name"], PlacesState.level_range(zone["min_level"], zone["max_level"])]
	if not zone.is_empty():
		UiKit.color_text(_where, UiTheme.on_paper(PlacesState.level_token(level.call(), zone["min_level"], zone["max_level"])))


## The map itself: its tooltip depends on the point.
class MapCanvas extends Control:
	var text_at: Callable

	func _get_tooltip(at_position: Vector2) -> String:
		return text_at.call(at_position) if text_at.is_valid() else ""
