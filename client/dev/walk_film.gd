extends Node
## Films of the puppets to judge what goes in front of what, frame by frame. It
## draws off screen and leaves: res://dev/walk_film.tscn -- --mute --shots=folder
## TF_FILM picks the sheets ("walk_7,hair_front"); empty, all of them.
##   walk_<class>  8 directions x every frame of a cycle of the legs at 30 a second
##   turn          every class, turning round
##   hair_<beard>  every hair style with that beard, turning round
##   idle_<view>_<class>  every gesture at rest x moments of it (front, side, back)

const CELL := Vector2i(150, 150)
const FRAMES := 11
const ZOOM := 1.9
const MOMENTS := 12  # of a gesture
const VIEWS := {"front": 0, "side": 2, "back": 3}  # facing
const PACE := 128.0  # pixels per second
const LOOKS := [  # one for each class: race, hair, colour, beard
	[1, 0, 1, 0], [1, 0, 1, 1], [2, 2, 4, 3], [3, 2, 3, 0], [7, 4, 0, 0], [1, 5, 3, 0],
	[5, 4, 0, 2], [4, 1, 5, 3], [8, 0, 0, 0], [6, 2, 2, 1], [1, 3, 0, 2]]


func _ready() -> void:
	var only := OS.get_environment("TF_FILM").split(",", false)
	var sheets := {"turn": _turn}
	for id in range(1, 11):
		sheets["walk_%d" % id] = _walk.bind(id)
	for beard in 4:
		sheets["hair_%d" % beard] = _hair.bind(beard)
	for view: String in VIEWS:
		for id in range(1, 11):
			sheets["idle_%s_%d" % [view, id]] = _idle.bind(id, VIEWS[view])
	for title: String in sheets:
		if only.is_empty() or title in only:
			await _film(title, sheets[title].call())
	get_tree().quit()


## Rows of puppets, already in their pose, in one picture.
func _film(title: String, rows: Array) -> void:
	var view := SubViewport.new()
	view.size = Vector2i(rows[0].size(), rows.size()) * CELL
	view.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	add_child(view)
	var ground := ColorRect.new()
	ground.color = Color("8fcf5a")
	ground.size = view.size
	view.add_child(ground)
	for row in rows.size():
		for column in rows[row].size():
			var puppet: Puppet = rows[row][column]
			puppet.position = Vector2(column + 0.5, row + 0.88) * Vector2(CELL)
			puppet.scale = Vector2.ONE * ZOOM
			puppet.process_mode = Node.PROCESS_MODE_DISABLED
			view.add_child(puppet)
			puppet.show_pose()
	for i in 3:
		await get_tree().process_frame
	await RenderingServer.frame_post_draw
	view.get_texture().get_image().save_png(Game.args.shots_directory.path_join(title + ".png"))
	view.queue_free()


func _person(look: Array, class_id: int, yaw: float) -> CharacterPuppet:
	var puppet := CharacterPuppet.new()
	puppet.setup(look[0], {"hair_style": look[1], "hair_color": look[2], "beard": look[3], "class_id": class_id})
	puppet._yaw = yaw
	puppet._seed = 1.0
	puppet._gesture._random.seed = 1
	return puppet


func _walk(class_id: int) -> Array:
	var rows := []
	for direction in 8:
		var row := []
		for frame in FRAMES:
			var puppet := _person(LOOKS[class_id], class_id, direction * PI / 4)
			puppet.moving = true
			puppet.walked = frame / float(FRAMES) * CharacterPuppet.STRIDE
			puppet._speed = PACE
			row.append(puppet)
		rows.append(row)
	return rows


func _turn() -> Array:
	var rows := []
	for class_id in range(1, 11):
		var row := []
		for i in 12:
			row.append(_person(LOOKS[class_id], class_id, i * TAU / 12))
		rows.append(row)
	return rows


func _hair(beard: int) -> Array:
	var rows := []
	for style in 6:
		var row := []
		for i in 12:
			row.append(_person([[1, 2, 3, 5, 8, 1][style], style, [1, 4, 3, 2, 5, 3][style], beard], 10 if style == 5 else 0, i * TAU / 12))
		rows.append(row)
	return rows


func _idle(class_id: int, facing: int) -> Array:
	var rows := []
	for what: String in _person(LOOKS[class_id], class_id, 0.0).gestures():
		var row := []
		for i in MOMENTS:
			var puppet := _person(LOOKS[class_id], class_id, Puppet.yaw_of(facing))
			puppet.facing = facing
			puppet.do_gesture(what)
			puppet._gesture.advance(IdleGesture.SECONDS[what] * (i + 0.5) / MOMENTS, true, puppet._yaw)
			row.append(puppet)
		rows.append(row)
	return rows
