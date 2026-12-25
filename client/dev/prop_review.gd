extends Node2D
## All the props of a village and of the Breaches (PropPuppet), with a person
## next to them for the scale. Saves a picture of each page and leaves:
## res://dev/prop_review.tscn -- --mute --shots=folder
## TF_PAGES=forge,night in the environment: only those pages.

const TILE := 32.0
const GRASS := Color("8fce5c")
const NIGHT := Color("4a4f8c")
## Name -> [zoom, first id, last id, tiles between them], or a scene of its own.
const PAGES := {"stores": [2.0, 300, 307, 2.6], "lights": [2.0, 308, 314, 2.2], "home": [2.0, 315, 320, 2.6],
	"trades": [1.5, 321, 330, 3.0], "market": [2.0, 331, 335, 3.7], "graves": [1.7, 336, 344, 3.8],
	"faith": [1.6, 345, 353, 3.0], "breach": [1.7, 354, 361, 3.2], "village": [1.0], "flags": [2.3, 347, 353, 2.6],
	"flags_later": [2.3, 347, 353, 2.6], "night": [1.0]}
## For the village: kind, x, y in tiles from the middle.
const VILLAGE := [[306, 0, 0], [331, -5, -2.5], [332, -1, -4], [333, 3.5, -3.4], [300, -7.4, -2.4], [301, -7.2, -1.2], [302, -8.2, -1.8], [303, 5.8, -3],
	[304, 6.8, -2.6], [305, 9, -1], [307, 5, 0.5], [308, -3, 0.6], [310, 2.6, 1.2], [311, -11, 1], [312, -6, 1], [313, -8.4, 1.2], [314, 2.4, 2.6],
	[309, 9.5, 3], [330, 11.8, 2.6], [321, -12, -4], [320, -10, -3.8], [323, 10, -4.5], [329, 13, -4.2], [334, -13, 4], [335, -10.5, 4.2], [343, -7.5, 4], [344, -5, 4.4],
	[359, -3.5, 5.5], [359, -2.5, 5.5], [359, -1.5, 5.5], [359, -0.5, 5.5], [360, 0.5, 5.1], [360, 0.5, 6.1], [347, 6, 5.6], [348, 8, 5.6], [350, 10, 5.6], [345, 13, 6], [354, 13.4, 0.6]]

var _camera := Camera2D.new()
var _stage: Node2D


func _ready() -> void:
	add_child(_camera)
	var only := OS.get_environment("TF_PAGES").split(",", false)
	for page: String in PAGES:
		if only.is_empty() or page in only:
			await _shoot(page)
	get_tree().quit()


func _shoot(page: String) -> void:
	_stage = Node2D.new()
	add_child(_stage)
	var grass := ColorRect.new()  # it takes the light, unlike the background
	grass.color = GRASS
	grass.size = Vector2(1600, 1200)
	grass.position = -grass.size / 2.0
	_stage.add_child(grass)
	var shadows := CanvasGroup.new()
	shadows.self_modulate.a = 0.3
	var standing := Node2D.new()
	standing.y_sort_enabled = true
	_stage.add_child(shadows)
	_stage.add_child(standing)
	var plan: Array = PAGES[page]
	var zoom: float = plan[0]
	_camera.zoom = Vector2(zoom, zoom * WorldTilt.GROUND)
	WorldTilt.look_from(Vector2.ZERO)
	if plan.size() == 1:
		for placed: Array in VILLAGE:
			_stand(placed[0], Vector2(placed[1], placed[2]) * TILE, standing, shadows, page == "night")
		_person(1, Vector2(-1.2, 1.6) * TILE, standing, shadows)
		_person(4, Vector2(7.2, 2.2) * TILE, standing, shadows)
	else:
		_in_rows(plan, zoom, standing, shadows)
	if page == "night":
		var dark := CanvasModulate.new()
		dark.color = NIGHT
		_stage.add_child(dark)
	if page == "flags_later":
		await get_tree().create_timer(0.45).timeout
	for i in 8:
		await get_tree().process_frame
	await RenderingServer.frame_post_draw
	get_viewport().get_texture().get_image().save_png(Game.args.shots_directory.path_join("prop_%s.png" % page))
	_stage.free()


func _in_rows(plan: Array, zoom: float, standing: Node2D, shadows: Node) -> void:
	var gap: float = plan[3] * TILE
	var room := get_viewport_rect().size / _camera.zoom
	var each_row := int((room.x - gap * 0.4) / gap)
	var rows := ceili((plan[2] - plan[1] + 2) / float(each_row))
	for n in plan[2] - plan[1] + 2:
		var at := Vector2((n % each_row - (each_row - 1) / 2.0) * gap, room.y * ((n / each_row + 0.8) / rows - 0.5))
		if n == 0:
			_person(1, at, standing, shadows)
		else:
			_stand(plan[1] + n - 1, at, standing, shadows, false)


func _stand(kind: int, at: Vector2, standing: Node2D, shadows: Node, lit: bool) -> void:
	var object := WorldObjectView.object_data(kind)
	var holder := _holder(at, standing)
	var prop := PropPuppet.new()
	prop.setup(object["art"], at)
	holder.add_child(prop)
	prop.cast_shadow_in(shadows, holder)
	if lit and object.has("light"):
		var lamp := PointLight2D.new()
		lamp.texture = _glow()
		lamp.energy = 0.7
		lamp.color = Color(object["light"]["color"])
		lamp.texture_scale = object["light"]["radius"] * TILE * 2.0 / 128.0
		lamp.position = at + WorldTilt.up(prop.light_height())
		_stage.add_child(lamp)


func _person(race: int, at: Vector2, standing: Node2D, shadows: Node) -> void:
	var holder := _holder(at, standing)
	var person := CharacterPuppet.new()
	person.setup(race, {"class_id": race})
	holder.add_child(person)
	person.cast_shadow_in(shadows, holder)


func _holder(at: Vector2, standing: Node2D) -> Node2D:
	var holder := Node2D.new()
	holder.position = at
	holder.scale = WorldTilt.UPRIGHT
	standing.add_child(holder)
	return holder


func _glow() -> GradientTexture2D:
	var glow := GradientTexture2D.new()
	glow.width = 128
	glow.height = 128
	glow.fill = GradientTexture2D.FILL_RADIAL
	glow.fill_from = Vector2(0.5, 0.5)
	glow.fill_to = Vector2(1.0, 0.5)
	glow.gradient = Gradient.new()
	glow.gradient.offsets = PackedFloat32Array([0.0, 0.5, 1.0])
	glow.gradient.colors = PackedColorArray([Color.WHITE, Color(0.45, 0.45, 0.45), Color.BLACK])
	return glow
