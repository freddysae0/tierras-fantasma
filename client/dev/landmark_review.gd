extends Node2D
## Sheets of landmarks to judge the drawing, each one with a person beside it.
## The world is squeezed as in the game. Saves a picture of each page and leaves:
## res://dev/landmark_review.tscn -- --mute --shots=folder
## TF_PAGES=doors,night draws only those pages.

const GROUND := Color("8fcf5a")
const NIGHT := Color("5a5f9a")
const DOORS := ["ship", "mine", "scriptorium", "whale", "ossuary", "clock", "cathedral", "rift"]
## Name -> [zoom, [[art, x, y], …]], in pixels of the page.
const PAGES := {
	"castles": [1.0, [["build.watchtower", 80, 230], ["build.keep@seal", 250, 230], ["build.keep@veil", 460, 230], ["building.tower_round", 650, 230],
		["building.tower_square", 800, 230], ["build.gate_stone@open", 70, 480], ["building.tent@seal", 215, 480], ["building.tent@veil", 385, 480],
		["building.ruin@house", 565, 480], ["building.ruin@tower", 725, 480], ["building.ruin@arch", 870, 480]]],
	"castles_close": [2.0, [["build.watchtower", 60, 240], ["build.keep@seal", 210, 240], ["build.gate_stone@open", 390, 240]]],
	"towers_close": [2.0, [["building.tower_round", 70, 250], ["building.tower_square", 200, 250], ["building.tent@veil", 370, 250]]],
	"ruins_close": [2.0, [["building.ruin@house", 100, 230], ["building.ruin@tower", 260, 230], ["building.ruin@arch", 400, 230]]],
	"doors": [1.0, []],
	"doors_1": [2.0, [["building.entrance@ship", 110, 240], ["building.entrance@mine", 340, 240]]],
	"doors_2": [2.0, [["building.entrance@scriptorium", 110, 240], ["building.entrance@whale", 340, 240]]],
	"doors_3": [2.0, [["building.entrance@ossuary", 110, 240], ["building.entrance@clock", 340, 240]]],
	"doors_4": [2.0, [["building.entrance@cathedral", 110, 240], ["building.entrance@rift", 340, 240]]],
	"night": [1.0, []],
}

var _shown: Array[Node] = []


func _ready() -> void:
	RenderingServer.set_default_clear_color(GROUND)
	var only := OS.get_environment("TF_PAGES").split(",", false)
	for page: String in PAGES:
		if only.is_empty() or page in only:
			await _shoot(page)
	print("%.0f microseconds to work out each drawing" % (Puppet.spent_usec / float(maxi(Puppet.drawn, 1))))
	get_tree().quit()


func _shoot(page: String) -> void:
	var world := Node2D.new()
	world.scale = Vector2(1.0, WorldTilt.GROUND) * float(PAGES[page][0])
	add_child(world)
	_shown.append(world)
	var shadows := CanvasGroup.new()
	shadows.self_modulate.a = 0.3
	world.add_child(shadows)
	var standing := Node2D.new()
	standing.y_sort_enabled = true
	world.add_child(standing)
	var places: Array = PAGES[page][1].duplicate()
	if places.is_empty():  # the eight doors
		for i in DOORS.size():
			places.append(["building.entrance@" + DOORS[i], 125 + i % 4 * 235, 235 + i / 4 * 260])
	for place: Array in places:
		_stand(place[0], Vector2(place[1], place[2] / WorldTilt.GROUND), standing, shadows)
	if page == "night":
		_fall_night(standing)
	for i in 6:
		await get_tree().process_frame
	await RenderingServer.frame_post_draw
	get_viewport().get_texture().get_image().save_png(Game.args.shots_directory.path_join("landmark_%s.png" % page))
	for node in _shown:
		node.free()
	_shown.clear()


func _stand(art: String, at: Vector2, standing: Node2D, shadows: Node) -> void:
	var body := Node2D.new()
	body.position = at
	body.scale = WorldTilt.UPRIGHT
	standing.add_child(body)
	var landmark := LandmarkPuppet.new()
	landmark.setup(art, at)
	body.add_child(landmark)
	landmark.cast_shadow_in(shadows, body)
	# Under the arches somebody walks through; at the doors they are about to.
	var person := CharacterPuppet.new()
	person.setup(1 + absi(hash(art)) % 8, {"class_id": 1 + absi(hash(art)) % 10})
	var through := art.contains("gate") or art.contains("arch")
	person.position = at + (Vector2(0, -6) if through else Vector2(landmark.body_size.x * 0.36, 26))
	person.scale = WorldTilt.UPRIGHT
	person.facing = 0 if through else 3
	person.settle()
	standing.add_child(person)
	person.cast_shadow_in(shadows)
	for puppet: Puppet in [landmark, person]:  # there is no camera to lean away from
		puppet.material.set_shader_parameter("in_world", false)


## Dark, with the light that each object has in the game.
func _fall_night(standing: Node2D) -> void:
	var dark := CanvasModulate.new()
	dark.color = NIGHT
	var ground := Polygon2D.new()  # what is behind everything does not get dark by itself
	ground.color = GROUND
	ground.polygon = PackedVector2Array([Vector2.ZERO, Vector2(960, 0), Vector2(960, 540), Vector2(0, 540)])
	ground.z_index = -1
	add_child(ground)
	_shown.append(ground)
	add_child(dark)
	_shown.append(dark)
	var spot := GradientTexture2D.new()
	spot.width = 128
	spot.height = 128
	spot.gradient = Gradient.new()
	spot.gradient.set_color(0, Color.WHITE)
	spot.gradient.set_color(1, Color.BLACK)
	spot.fill = GradientTexture2D.FILL_RADIAL
	spot.fill_from = Vector2(0.5, 0.5)
	spot.fill_to = Vector2(1.0, 0.5)
	var lights := {}
	for object: Dictionary in JSON.parse_string(FileAccess.get_file_as_string("res://data/world_objects.json"))["objects"]:
		if object.has("light") and object.has("art"):
			lights[object["art"]] = object["light"]
	for i in DOORS.size():
		var landmark: LandmarkPuppet = standing.get_child(i * 2).get_child(0)
		var light: Dictionary = lights["building.entrance@" + DOORS[i]]
		var lamp := PointLight2D.new()
		lamp.texture = spot
		lamp.texture_scale = light["radius"] * 0.5
		lamp.color = Color(light["color"])
		lamp.energy = 0.9
		lamp.position = Vector2(0, -landmark.light_height())
		standing.get_child(i * 2).add_child(lamp)
