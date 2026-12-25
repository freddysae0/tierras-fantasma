extends Node2D
## Sheets of puppets to judge the drawing: every race, class and creature in
## several directions, and the blow frame by frame. Saves a picture of each
## page and leaves: res://dev/cartoon_review.tscn -- --mute --shots=folder

const GROUND := Color("8fcf5a")
const DIRECTIONS := [0.0, PI / 4, PI / 2, PI * 0.75, PI, -PI / 2]

var _puppets: Array[Puppet] = []
var _shadows := CanvasGroup.new()


func _ready() -> void:
	RenderingServer.set_default_clear_color(GROUND)
	_shadows.self_modulate.a = 0.3
	add_child(_shadows)
	var folder := Game.args.shots_directory
	var only := OS.get_environment("TF_PAGES").split(",", false)
	for page: String in ["races", "classes", "blow", "cast", "walk", "fall", "creatures", "creature_moves"]:
		if not only.is_empty() and page not in only:
			continue
		call("_page_" + page)
		for i in 3:
			await get_tree().process_frame
		await RenderingServer.frame_post_draw
		get_viewport().get_texture().get_image().save_png(folder.path_join("cartoon_%s.png" % page))
		_clear()
	get_tree().quit()


func _clear() -> void:
	for p in _puppets:
		p.queue_free()
	_puppets.clear()


## Puts a puppet in its place, stopped in the pose it has.
func _place(p: Puppet, at: Vector2, yaw: float, zoom := 1.0) -> void:
	p.process_mode = Node.PROCESS_MODE_DISABLED
	p.position = at
	p.scale = Vector2.ONE * zoom
	p._seed = 1.0
	p._yaw = yaw
	var shadow := PuppetShadow.new()
	shadow.owner_node = p
	shadow.scale = p.scale
	_shadows.add_child(shadow)
	p.shadow = shadow
	add_child(p)
	p.show_pose()
	_puppets.append(p)


func _person(race: int, look: Dictionary) -> CharacterPuppet:
	var p := CharacterPuppet.new()
	p.setup(race, look)
	return p


func _page_races() -> void:
	for race in 8:
		for i in DIRECTIONS.size():
			var look := {"hair_style": race % 6, "hair_color": (race + i) % 6, "beard": [0, 3, 0, 1, 0, 0, 0, 2][race] if i % 2 == 0 else 0,
				"skin_tone": i % 5, "body_type": i % 2, "class_id": 0}
			_place(_person(race + 1, look), Vector2(60 + i * 72 + (race % 2) * 460, 100 + race / 2 * 125), DIRECTIONS[i], 1.5)


func _page_classes() -> void:
	var outfits: Array = CharacterPuppet.data()["outfits"].keys()
	for n in 21:
		for i in 3:
			var look := {"hair_style": n % 6, "hair_color": n % 6, "skin_tone": n % 5}
			look["class_id" if n < 10 else "outfit"] = n + 1 if n < 10 else outfits[n - 10]
			_place(_person(1 + n % 8, look), Vector2(45 + (n % 7) * 135 + i * 40, 120 + n / 7 * 165), [0.0, PI / 2 - 0.3, PI][i], 1.35)


func _page_blow() -> void:
	for row in 4:
		for i in 11:
			var p := _person([1, 5, 1, 3][row], {"class_id": [1, 2, 1, 3][row], "hair_color": 4})
			p.action.attack()
			p.action._time = i / 11.0 * UnitAction.ATTACK_SECONDS
			_place(p, Vector2(50 + i * 86, 110 + row * 130), [0.0, PI / 2, PI, PI / 2][row], 1.35)


func _page_cast() -> void:
	for i in 11:
		var p := _person(3, {"class_id": 7, "hair_style": 2, "hair_color": 3})
		p.action.cast(2.0)
		p.action.advance(i * 0.03)
		_place(p, Vector2(50 + i * 86, 160), 0.3, 1.35)
		var q := _person(6, {"class_id": 6})
		q.action.hurt()
		q.action.advance(i * 0.025)
		_place(q, Vector2(50 + i * 86, 320), 0.3, 1.35)


func _page_walk() -> void:
	for row in 4:
		for i in 11:
			var p := _person([1, 2, 7, 4][row], {"class_id": [4, 2, 1, 7][row], "beard": 2 if row == 1 else 0})
			p.moving = true
			p.walked = i / 11.0 * CharacterPuppet.STRIDE
			p._speed = [90.0, 128.0, 190.0, 128.0][row]
			_place(p, Vector2(50 + i * 86, 110 + row * 130), [0.0, PI / 2, -PI / 2, PI][row], 1.35)


func _page_fall() -> void:
	for row in 3:
		for i in 8:
			var p := _person([1, 5, 8][row], {"class_id": [1, 6, 5][row]})
			p.action.die()
			p.action._time = i / 7.0 * UnitAction.FALL_SECONDS
			_place(p, Vector2(90 + i * 115, 130 + row * 150), [0.0, PI / 2, PI][row], 1.35)


func _creature(key: String) -> CreaturePuppet:
	var p := CreaturePuppet.new()
	p.setup_creature(0, key)
	return p


func _all_creatures() -> Array:
	var keys := []
	for key: String in CreaturePuppet.cards():
		keys.append(key)
		for variant: String in CreaturePuppet.cards()[key].get("variants", {}):
			keys.append(key + "@" + variant)
	return keys


func _page_creatures() -> void:
	var keys := _all_creatures()
	for n in keys.size():
		for i in 3:
			var p := _creature(keys[n])
			var zoom := minf(1.0, 62.0 / maxf(p.body_size.x, p.body_size.y))
			_place(p, Vector2(24 + (n % 7) * 136 + i * 45, 78 + n / 7 * 78), [0.0, PI / 2 - 0.25, PI][i], zoom)


## Walking, hitting and dead, seen from one side.
func _page_creature_moves() -> void:
	var keys := CreaturePuppet.cards().keys()
	for n in keys.size():
		for i in 4:
			var p := _creature(keys[n])
			if i == 0:
				p.moving = true
				p.walked = p.stride() * 0.2
				p._speed = 120.0
			elif i < 3:
				p.action.attack()
				p.action._time = [0.0, 0.13, 0.23][i]
			else:
				p.action.die(true)
			var zoom := minf(0.8, 40.0 / maxf(p.body_size.x, p.body_size.y))
			_place(p, Vector2(26 + (n % 5) * 192 + i * 47, 62 + n / 5 * 76), PI / 2 - 0.25 if n % 2 == 0 else 0.2, zoom)
