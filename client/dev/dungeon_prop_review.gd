extends Node2D
## The furniture of the dungeons, each on the floor of its own, by daylight and
## in the dark. Saves a picture of each page and leaves:
## res://dev/dungeon_prop_review.tscn -- --mute --shots=folder

const ROOM := Vector2i(20, 8)  # tiles, with the row of wall at the back
const DARK := Color("3a3a5c")
const LIGHT_ENERGY := 1.1  # as WorldObjectDirector
## Floor, wall and what stands in it: [art, x, y] in tiles of the room.
const ROOMS := [
	["deck", "wall_ship", [["ship_mast", 3, 7], ["capstan", 7, 6], ["hammock", 10.6, 4.6], ["rope_coil", 13, 6.6], ["ship_lantern", 15, 4.4], ["ship_lantern", 17.5, 6]]],
	["cave", "wall_cave", [["mine_frame", 3.2, 5], ["mine_cart", 7.6, 6], ["canary_cage", 10.4, 5], ["gas_vent", 13, 6.4], ["cobweb", 15, 2.4], ["gas_vent", 17, 4.4]]],
	["parchment", "wall_stone", [["bookshelf", 2.6, 4.6], ["lectern", 5.6, 6], ["candelabra", 7.4, 5], ["ink_cauldron", 10, 6.4], ["map_table", 14, 6.2], ["candelabra", 17.6, 4.6]]],
	["flesh", "wall_flesh", [["whale_rib", 2.6, 5.4], ["whale_rib", 6, 6.6], ["acid_pustule", 10, 5], ["bone_pile", 12.6, 6.4], ["acid_pustule", 15.4, 6.6], ["bone_pile", 17.4, 4.4]]],
	["flagstone", "wall_stone", [["sarcophagus", 2.6, 6.4], ["skull_pile", 5.4, 6], ["ghost_brazier", 7.4, 5], ["bone_column", 10, 6], ["chains", 12.8, 3.2], ["skull_pile", 14.6, 4.6], ["ghost_brazier", 17, 6]]],
	["brass", "wall_brass", [["great_gear", 3, 6], ["pendulum", 7, 6], ["brass_column", 11, 6], ["bronze_bell", 15, 6], ["brass_column", 18, 5]]],
	["marble", "wall_marble", [["pew", 2.8, 6.4], ["high_altar", 6.8, 5.4], ["candle_rack", 10.4, 6], ["marble_column", 13.4, 6], ["bishop_statue", 17, 6]]],
	["otherworld", "wall_basalt", [["veil_crystal", 2.4, 6], ["veil_heart", 6.4, 6], ["veil_mirror", 10, 6], ["column_broken", 13, 6], ["dungeon_exit", 17, 6]]],
]
## Name -> [middle in tiles, zoom, dark].
const PAGES := {
	"1_ship_mine": [Vector2(10, 7), 1.4, false], "1_ship_mine_dark": [Vector2(10, 7), 1.4, true],
	"2_books_whale": [Vector2(10, 23), 1.4, false], "2_books_whale_dark": [Vector2(10, 23), 1.4, true],
	"3_crypt_clock": [Vector2(10, 39), 1.4, false], "3_crypt_clock_dark": [Vector2(10, 39), 1.4, true],
	"4_church_veil": [Vector2(10, 55), 1.4, false], "4_church_veil_dark": [Vector2(10, 55), 1.4, true],
	"5_far_dark": [Vector2(14, 52), 0.8, true],
}
## Those that move, for the page with their loops.
const LOOPS := ["great_gear", "pendulum", "veil_heart", "veil_mirror", "ghost_brazier", "gas_vent", "dungeon_exit"]
const LOOPS_AT := Vector2(100, 10)

var _camera := Camera2D.new()
var _art := TerrainArt.new()
var _shadows := CanvasGroup.new()
var _standing := Node2D.new()
var _dark := CanvasModulate.new()
var _lamps: Array[PointLight2D] = []
var _data := {}  # art -> its object in world_objects.json


func _ready() -> void:
	_art.in_background = false
	_shadows.self_modulate.a = 0.3
	_shadows.z_index = 1
	_standing.y_sort_enabled = true
	_standing.z_index = 2
	for layer: Node in [_shadows, _standing, _camera, _dark]:
		add_child(layer)
	for object: Dictionary in JSON.parse_string(FileAccess.get_file_as_string("res://data/world_objects.json"))["objects"]:
		_data[object.get("art", "")] = object
	for place: Vector2i in [Vector2i(0, 0), Vector2i(1, 0)]:
		_add_chunk(place)
	var start := Time.get_ticks_usec()
	var moments := 0
	for art: String in DungeonPropPuppet.cards():
		var prop := DungeonPropPuppet.new()
		prop.setup(art)
		for moment in prop.loop_length():
			prop.show_moment(moment)
		moments += prop.loop_length()
		prop.free()
	print("%d moments drawn, %.2f ms each" % [moments, (Time.get_ticks_usec() - start) / 1000.0 / moments])
	for i in ROOMS.size():
		_furnish(i)
	_show_loops()
	for page: String in PAGES:
		await _shoot(page, PAGES[page][0], PAGES[page][1], PAGES[page][2])
	await _shoot("6_loops", LOOPS_AT + Vector2(0, 2), 0.9, false)
	_art.finish()
	get_tree().quit()


func _shoot(page: String, middle: Vector2, zoom: float, dark: bool) -> void:
	var only := OS.get_environment("TF_PAGES").split(",", false)
	if not only.is_empty() and page not in only:
		return
	_camera.position = middle * TerrainData.TILE_PIXELS
	_camera.zoom = Vector2(zoom, zoom * WorldTilt.GROUND)
	WorldTilt.look_from(_camera.position)
	_dark.color = DARK if dark else Color.WHITE
	for lamp in _lamps:
		lamp.enabled = dark and lamp.position.distance_to(_camera.position) < 700.0
	for i in 6:
		await get_tree().process_frame
	await RenderingServer.frame_post_draw
	get_viewport().get_texture().get_image().save_png(Game.args.shots_directory.path_join("dungeon_%s.png" % page))


func _furnish(room: int) -> void:
	var origin := Vector2(0, room * ROOM.y)
	for item: Array in ROOMS[room][2]:
		_stand("prop." + item[0], origin + Vector2(item[1], item[2]))
	var person := CharacterPuppet.new()
	person.setup(1 + room % 8, {"class_id": 1 + room})
	_hold(person, origin + Vector2(9.0 if room != 2 else 8.6, 7.3))
	person.cast_shadow_in(_shadows, person.get_parent())


func _stand(art: String, tile: Vector2) -> DungeonPropPuppet:
	var prop := DungeonPropPuppet.new()
	prop.setup(art, tile * TerrainData.TILE_PIXELS)
	_hold(prop, tile)
	prop.cast_shadow_in(_shadows, prop.get_parent())
	prop.shadow.still = true
	if _data[art].has("light"):
		_light(prop, tile, _data[art]["light"])
	return prop


func _hold(puppet: Puppet, tile: Vector2) -> void:
	var holder := Node2D.new()
	holder.position = tile * TerrainData.TILE_PIXELS
	holder.scale = WorldTilt.UPRIGHT
	holder.add_child(puppet)
	_standing.add_child(holder)


func _light(prop: DungeonPropPuppet, tile: Vector2, light: Dictionary) -> void:
	var lamp := PointLight2D.new()
	var glow := GradientTexture2D.new()
	glow.width = 128
	glow.height = 128
	glow.fill = GradientTexture2D.FILL_RADIAL
	glow.fill_from = Vector2(0.5, 0.5)
	glow.fill_to = Vector2(1.0, 0.5)
	glow.gradient = Gradient.new()
	glow.gradient.offsets = PackedFloat32Array([0.0, 0.25, 0.5, 0.75, 1.0])
	glow.gradient.colors = PackedColorArray([Color(1, 1, 1), Color(0.84, 0.84, 0.84), Color(0.5, 0.5, 0.5), Color(0.16, 0.16, 0.16), Color(0, 0, 0)])
	lamp.texture = glow
	lamp.texture_scale = light["radius"] * TerrainData.TILE_PIXELS * 2.0 / 128.0
	lamp.color = Color(light["color"])
	lamp.energy = LIGHT_ENERGY * (1.0 - DARK.get_luminance())
	lamp.position = tile * TerrainData.TILE_PIXELS + WorldTilt.up(prop.light_height())
	lamp.enabled = false
	add_child(lamp)
	_lamps.append(lamp)


## Four moments of each loop, in a row, stopped.
func _show_loops() -> void:
	for i in LOOPS.size():
		for n in 4:
			var prop := DungeonPropPuppet.new()
			prop.setup("prop." + LOOPS[i], Vector2.ZERO)
			prop.show_moment(roundi((n + 0.1) * prop.loop_length() / 4.0))
			_hold(prop, LOOPS_AT + Vector2(-13 + i / 4 * 15 + n * 3.8, -4 + i % 4 * 5.6))
			prop.process_mode = Node.PROCESS_MODE_DISABLED


func _add_chunk(place: Vector2i) -> void:
	var corners := PackedByteArray()
	for y in TerrainData.CORNERS:
		for x in TerrainData.CORNERS:
			corners.append(_id(_terrain_at(place * TerrainData.CHUNK_SIZE + Vector2i(x, y))))
	var chunk := ChunkView.new()
	chunk.setup({"map_id": 1, "cx": place.x, "cy": place.y, "version": 1, "decal_seed": 7, "corners": corners,
		"objects": []}, _art, _standing, _shadows)
	add_child(chunk)
	while not chunk.build_step():
		pass


func _terrain_at(at: Vector2i) -> String:
	if at.x >= 64:
		return "flagstone"
	var room := at.y / ROOM.y
	if at.x < 0 or at.x > ROOM.x or room >= ROOMS.size():
		return "void"
	return ROOMS[room][1] if at.y % ROOM.y < 2 else ROOMS[room][0]


static func _id(code: String) -> int:
	for id: int in TerrainData.ids():
		if TerrainData.code(id) == code:
			return id
	return 0
