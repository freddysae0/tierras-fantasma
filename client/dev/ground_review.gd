extends Node2D
## A made-up piece of the world to judge the ground: every terrain, how they
## meet, nature and what is gathered. Saves a picture of each page and leaves:
## res://dev/ground_review.tscn -- --mute --shots=folder

const NODES := ["node.ore_copper", "node.ore_tin", "node.ore_iron", "node.ore_silver", "node.ore_coal", "node.stone",
	"node.gem_cluster", "node.mushroom_ring", "node.cotton", "node.herb_rue", "node.herb_sage", "node.herb_marigold",
	"node.herb_yarrow", "node.herb_belladonna", "node.herb_henbane", "node.herb_mandrake", "node.herb_vervain", "node.herb_wormwood"]
## Name -> [centre in tiles, zoom].
const PAGES := {"landscape": [Vector2(15, 11), 1.0], "coast": [Vector2(8, 8), 2.0], "seam": [Vector2(0, 6), 1.5],
	"terrains": [Vector2(16, 83), 1.0], "terrains_2": [Vector2(16, 100), 1.0], "night": [Vector2(22, 10), 1.5], "walls": [Vector2(42, 12), 2.0], "scenery": [Vector2(78, 10), 1.5], "nodes": [Vector2(78, 24), 1.5]}

var _camera := Camera2D.new()
var _art := TerrainArt.new()
var _shadows := CanvasGroup.new()
var _standing := Node2D.new()
var _night: Array[Node] = []


func _ready() -> void:
	_art.in_background = false
	RenderingServer.viewport_set_measure_render_time(get_viewport().get_viewport_rid(), true)
	_shadows.self_modulate.a = 0.3
	_shadows.z_index = 1
	_standing.y_sort_enabled = true
	_standing.z_index = 2
	for layer: Node in [_shadows, _standing, _camera]:
		add_child(layer)
	for place: Vector2i in [Vector2i(-1, 0), Vector2i(0, 0), Vector2i(1, 0), Vector2i(0, 1)]:
		_add_chunk(place)
	_stand_scenery()
	await _shoot_pages()
	_art.finish()
	get_tree().quit()


func _shoot_pages() -> void:
	var only := OS.get_environment("TF_PAGES").split(",", false)
	for page: String in PAGES:
		if not only.is_empty() and page not in only:
			continue
		var zoom: float = PAGES[page][1]
		_camera.position = PAGES[page][0] * TerrainData.TILE_PIXELS
		_camera.zoom = Vector2(zoom, zoom * WorldTilt.GROUND)
		WorldTilt.look_from(_camera.position)
		_set_night(page == "night")
		for i in 6:
			await get_tree().process_frame
		await RenderingServer.frame_post_draw
		print("%s: %.2f ms of the graphics card per frame" % [page, RenderingServer.viewport_get_measured_render_time_gpu(get_viewport().get_viewport_rid())])
		get_viewport().get_texture().get_image().save_png(Game.args.shots_directory.path_join("ground_%s.png" % page))


## Dark, with a fire on the lava: the ground has to take the light like the rest.
func _set_night(on: bool) -> void:
	for node in _night:
		node.queue_free()
	_night.clear()
	if not on:
		return
	var dark := CanvasModulate.new()
	dark.color = Color("5a5f9a")
	var fire := PointLight2D.new()
	var glow := GradientTexture2D.new()
	glow.gradient = Gradient.new()
	glow.gradient.set_color(0, Color.WHITE)
	glow.gradient.set_color(1, Color.BLACK)
	glow.fill = GradientTexture2D.FILL_RADIAL
	glow.fill_from = Vector2(0.5, 0.5)
	glow.fill_to = Vector2(1.0, 0.5)
	fire.texture = glow
	fire.texture_scale = 6.0
	fire.color = Color("ffb35c")
	fire.position = Vector2(24, 5) * TerrainData.TILE_PIXELS
	for node: Node in [dark, fire]:
		add_child(node)
		_night.append(node)


func _add_chunk(place: Vector2i) -> void:
	var size := TerrainData.CHUNK_SIZE
	var corners := PackedByteArray()
	corners.resize(TerrainData.CORNERS * TerrainData.CORNERS)
	for y in TerrainData.CORNERS:
		for x in TerrainData.CORNERS:
			corners[y * TerrainData.CORNERS + x] = _id(_terrain_at(place * size + Vector2i(x, y)))
	var objects := _forest() if place == Vector2i.ZERO else []
	var chunk := ChunkView.new()
	chunk.setup({"map_id": 1, "cx": place.x, "cy": place.y, "version": 1, "decal_seed": place.x + 7, "corners": corners,
		"objects": objects}, _art, _standing, _shadows)
	add_child(chunk)
	var slowest := 0
	var done := false
	while not done:
		var start := Time.get_ticks_usec()
		done = chunk.build_step()
		slowest = maxi(slowest, Time.get_ticks_usec() - start)
	print("chunk %s: slowest step %.2f ms" % [place, slowest / 1000.0])


static func _id(code: String) -> int:
	for id: int in TerrainData.ids():
		if TerrainData.code(id) == code:
			return id
	return 0


func _terrain_at(at: Vector2i) -> String:
	if at.y >= 64:
		return _patchwork(at - Vector2i(0, 74))
	if at.x >= 64:
		return "grass"
	if at.x >= 32:
		return _rooms(at - Vector2i(32, 0))
	return _landscape(Vector2(at))


## Two rows of every terrain, side by side, over one of grass and one of water.
func _patchwork(at: Vector2i) -> String:
	var codes: Array = CartoonGround.cards()["terrains"].keys().filter(func(code: String) -> bool: return not code.begins_with("wall_"))
	var place := Vector2i(floori(at.x / 4.0), floori(at.y / 7.0))
	var n := place.x + place.y * 8
	if at.x < 0 or at.x >= 32 or at.y < 0 or n >= codes.size():
		return "grass"
	return codes[n] if posmod(at.y, 7) < 5 else ["dirt", "sand", "water_shallow", "snow"][place.y % 4]


func _landscape(at: Vector2) -> String:
	var sway := sin(at.x * 0.5) * 1.3 + sin(at.y * 0.37) * 1.1
	var shore := at.distance_to(Vector2(2, 14)) + sway
	if shore < 5.0:
		return "water_deep"
	if shore < 8.5:
		return "water_shallow"
	if shore < 11.0:
		return "sand"
	if at.distance_to(Vector2(24, 4)) + sway * 0.5 < 2.6:
		return "lava"
	if at.distance_to(Vector2(24, 4)) + sway * 0.6 < 5.0:
		return "basalt"
	if at.distance_to(Vector2(27, 17)) + sway * 0.6 < 4.2:
		return "breach_ground"
	if at.distance_to(Vector2(9, 1)) + sway < 4.5:
		return "snow"
	if at.distance_to(Vector2(16, 1)) + sway < 3.5:
		return "rock"
	if absf(at.y - 11.0 - sin(at.x * 0.35) * 2.0) < 1.1 or absf(at.x - 19.0 - sin(at.y * 0.4)) < 1.0:
		return "dirt"
	if at.distance_to(Vector2(15, 19)) + sway < 3.4:
		return "moss"
	return "grass"


## Walls of every material around a floor, and a pillar.
func _rooms(at: Vector2i) -> String:
	var floors := ["flagstone", "floor_wood", "cave", "deck", "flesh", "carpet", "marble", "basalt", "brass"]
	var walls := ["wall_stone", "wall_wood", "wall_cave", "wall_ship", "wall_flesh", "wall_brick", "wall_marble", "wall_basalt", "wall_brass"]
	var place := Vector2i(floori((at.x - 1) / 7.0), floori((at.y - 1) / 7.0))
	var n := place.x + place.y * 3
	var x := posmod(at.x - 1, 7)
	var y := posmod(at.y - 1, 7)
	if at.x < 1 or at.y < 1 or place.x > 2 or n > 8 or x == 6 or y == 6:
		return "grass"
	var on_wall := x == 0 or y == 0 or x == 5 or (y == 5 and x != 2 and x != 3)
	return walls[n] if on_wall or (n == 0 and x == 2 and y == 2) else floors[n]


func _forest() -> Array:
	var rng := RandomNumberGenerator.new()
	rng.seed = 4
	var objects := []
	for i in 90:
		var at := Vector2(rng.randf_range(0, 31), rng.randf_range(0, 24))
		match _landscape(at.round()):
			"grass", "moss":
				objects.append({"kind": [1, 1, 2, 4, 5, 5, 6][rng.randi() % 7], "x": at.x, "y": at.y})
			"rock", "snow":
				objects.append({"kind": [7, 2, 6][rng.randi() % 3], "x": at.x, "y": at.y})
			"sand":
				objects.append({"kind": 8, "x": at.x, "y": at.y})
			"basalt", "breach_ground":
				objects.append({"kind": 3, "x": at.x, "y": at.y})
	return objects


## Each kind of object several times, and each node twice.
func _stand_scenery() -> void:
	for kind in range(1, 10):
		for n in 5:
			var object := WorldObjectView.new()
			var at := Vector2(69.5 + (kind - 1) % 5 * 4.0 + (n % 3) * 1.4, 5.0 + (kind - 1) / 5 * 7.5 + (n / 3) * 2.2 + (n % 3) * 0.4)
			object.setup({"kind": kind, "x": at.x, "y": at.y})
			_standing.add_child(object)
			object.cast_shadow_in(_shadows)
	for i in NODES.size() * 2:
		var node := SceneryPuppet.new()
		var holder := Node2D.new()
		holder.position = Vector2(69.5 + (i % 12) * 1.55, 20.5 + i / 12 * 3.0) * TerrainData.TILE_PIXELS
		holder.scale = WorldTilt.UPRIGHT
		node.setup(NODES[i / 2], holder.position)
		holder.add_child(node)
		_standing.add_child(holder)
		node.cast_shadow_in(_shadows, holder)
