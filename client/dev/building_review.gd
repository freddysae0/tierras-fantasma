extends Node2D
## Every building of every race, to judge them: a page for each race, another
## for each kind of building with the eight races, and one at night. Saves a picture of
## each page and leaves:
## res://dev/building_review.tscn -- --mute --shots=folder
##
## TF_PAGES=human,night draws only those pages.

const RACES := ["human", "dwarf", "elf", "gnome", "orc", "troll", "goblin", "undead"]
const ROWS := [["house_small", "house_large", "inn", "workshop"], ["shop", "hall", "tower", "temple"]]
const GAP := 26.0
const PAGE := Vector2(960, 540)

var _camera := Camera2D.new()
var _page: Node2D
var _shadows: CanvasGroup
var _standing: Node2D
var _widths := {}


func _ready() -> void:
	RenderingServer.set_default_clear_color(Color("8ccf58"))
	add_child(_camera)
	WorldTilt.look_from(Vector2.ZERO)
	for object: Dictionary in JSON.parse_string(FileAccess.get_file_as_string("res://data/world_objects.json"))["objects"]:
		if object.has("footprint"):
			_widths[object["art"]] = object["footprint"][0] * 32.0
	for race: String in RACES:
		await _shoot(race, _race_page.bind(race))
	for kind: String in ROWS[0] + ROWS[1]:
		await _shoot(kind, _kind_page.bind(kind))
	await _shoot("night", _night_page)
	get_tree().quit()


func _shoot(page: String, fill: Callable) -> void:
	var only := OS.get_environment("TF_PAGES").split(",", false)
	if not only.is_empty() and page not in only:
		return
	if _page != null:
		_page.free()
	_camera.zoom = Vector2.ONE
	_page = Node2D.new()
	_shadows = CanvasGroup.new()
	_shadows.self_modulate.a = 0.3
	_standing = Node2D.new()
	_standing.y_sort_enabled = true
	add_child(_page)
	_page.add_child(_shadows)
	_page.add_child(_standing)
	fill.call()
	for i in 4:
		await get_tree().process_frame
	await RenderingServer.frame_post_draw
	get_viewport().get_texture().get_image().save_png(Game.args.shots_directory.path_join("building_%s.png" % page))


func _race_page(race: String) -> void:
	for row in ROWS.size():
		_line_up(ROWS[row].map(func(kind: String) -> String: return "building.%s@%s" % [race, kind]), -10.0 + row * 262.0, RACES.find(race) + 1)


func _kind_page(kind: String) -> void:
	for row in 2:
		_line_up(RACES.slice(row * 4, row * 4 + 4).map(func(race: String) -> String: return "building.%s@%s" % [race, kind]), -10.0 + row * 262.0, 1)


## The lights of the doors are those of WorldObjectDirector, more or less.
func _night_page() -> void:
	var dark := CanvasModulate.new()
	dark.color = Color("5a5f9a")
	_page.add_child(dark)
	var ground := Polygon2D.new()
	ground.color = Color("8ccf58")
	ground.polygon = PackedVector2Array([-PAGE, Vector2(PAGE.x, -PAGE.y), PAGE, Vector2(-PAGE.x, PAGE.y)])
	ground.z_index = -1
	_page.add_child(ground)
	_line_up(["building.human@inn", "building.elf@temple", "building.orc@workshop"], -10.0, 1, true)
	_line_up(["building.undead@house_large", "building.gnome@shop", "building.troll@inn", "building.dwarf@tower"], 252.0, 2, true)


## [param y]: where they stand, in pixels of the screen from the middle.
func _line_up(arts: Array, y: float, person: int, lit := false) -> void:
	var total := -GAP
	for art: String in arts:
		total += _widths[art] + GAP
	var zoom := minf(_camera.zoom.x, PAGE.x / (total + GAP * 2))  # the widest ones do not fit
	_camera.zoom = Vector2(zoom, zoom * WorldTilt.GROUND)
	var x := -total / 2.0
	for art: String in arts:
		var wide: float = _widths[art]
		var puppet := BuildingPuppet.new()
		puppet.setup(art)
		var holder := _stand(puppet, Vector2(x + wide / 2, y / WorldTilt.GROUND))
		if lit:
			_light(holder.position - Vector2(0, puppet.light_height()) * WorldTilt.UPRIGHT, Color("7dffb0") if "undead" in art else Color("ffb35c"))
		x += wide + GAP
	var someone := CharacterPuppet.new()
	someone.setup(person, {"class_id": 1})
	_stand(someone, Vector2(-total / 2.0 + _widths[arts[0]] + GAP * 0.7, (y + 12) / WorldTilt.GROUND))


func _stand(puppet: Puppet, at: Vector2) -> Node2D:
	var holder := Node2D.new()
	holder.position = at
	holder.scale = WorldTilt.UPRIGHT
	holder.add_child(puppet)
	_standing.add_child(holder)
	puppet.cast_shadow_in(_shadows, holder)
	return holder


func _light(at: Vector2, color: Color) -> void:
	var light := PointLight2D.new()
	var glow := GradientTexture2D.new()
	glow.width = 128
	glow.height = 128
	glow.gradient = Gradient.new()
	glow.gradient.set_color(0, Color.WHITE)
	glow.gradient.set_color(1, Color.BLACK)
	glow.fill = GradientTexture2D.FILL_RADIAL
	glow.fill_from = Vector2(0.5, 0.5)
	glow.fill_to = Vector2(1.0, 0.5)
	light.texture = glow
	light.texture_scale = 3.0
	light.color = color
	light.position = at
	_page.add_child(light)
