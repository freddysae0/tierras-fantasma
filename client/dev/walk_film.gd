extends Node
## Films of the puppets to judge what goes in front of what, frame by frame. It
## draws off screen and leaves: res://dev/walk_film.tscn -- --mute --shots=folder
## TF_FILM picks the sheets ("walk_7,hair_front"); empty, all of them.
##   walk_<class>  8 directions x every frame of a cycle of the legs at 30 a second
##   turn          every class, turning round
##   faces         the head of each race, very big; faces_beard, with one
##   looks         each eyes, brows and mouth to choose; moods, each mood
##   hair_<beard>  every hair style with that beard, turning round
##   idle_<view>_<class>  every gesture at rest x moments of it (front, side, back)

const CELL := Vector2i(150, 150)
const FRAMES := 11
const ZOOM := 1.9
const FACE_ZOOM := 3.4
const MOMENTS := 12  # of a gesture
const VIEWS := {"front": 0, "side": 2, "back": 3}  # facing
const PACE := 128.0  # pixels per second
const LOOKS := [  # one for each class: race, hair, colour, beard
	[1, 0, 1, 0], [1, 0, 1, 1], [2, 2, 4, 3], [3, 2, 3, 0], [7, 4, 0, 0], [1, 5, 3, 0],
	[5, 4, 0, 2], [4, 1, 5, 3], [8, 0, 0, 0], [6, 2, 2, 1], [1, 3, 0, 2]]


func _ready() -> void:
	var only := OS.get_environment("TF_FILM").split(",", false)
	var sheets := {"turn": _turn, "faces": _faces.bind(0), "faces_beard": _faces.bind(2), "looks": _looks, "moods": _moods, "hoods": _hoods, "faces_walk": _faces_walk, "short": _short, "blink": _blink}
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
			var zoom := FACE_ZOOM if title.trim_suffix("_beard") in ["faces", "looks", "moods", "hoods", "faces_walk", "blink"] else ZOOM
			puppet.position = Vector2(column + 0.5, row + 0.88) * Vector2(CELL)
			if title.trim_suffix("_beard") in ["faces", "looks", "moods", "hoods", "faces_walk", "blink"]:  # each head in its own window
				puppet.position.y = (row + 0.5) * CELL.y - puppet.face_area().get_center().y * zoom
			puppet.scale = Vector2.ONE * zoom
			puppet.process_mode = Node.PROCESS_MODE_DISABLED
			if title.trim_suffix("_beard") in ["faces", "looks", "moods", "hoods", "faces_walk", "blink"]:
				var pane := Control.new()
				pane.clip_contents = true
				pane.position = Vector2(column, row) * Vector2(CELL)
				pane.size = CELL
				view.add_child(pane)
				pane.add_child(puppet)
				puppet.position -= pane.position
			else:
				view.add_child(puppet)
			puppet.show_pose()
	for i in 3:
		await get_tree().process_frame
	await RenderingServer.frame_post_draw
	view.get_texture().get_image().save_png(Game.args.shots_directory.path_join(title + ".png"))
	view.queue_free()


func _person(look: Array, class_id: int, yaw: float, more := {}) -> CharacterPuppet:
	var puppet := CharacterPuppet.new()
	puppet.setup(look[0], {"hair_style": look[1], "hair_color": look[2], "beard": look[3], "class_id": class_id}.merged(more))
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


func _faces(beard: int) -> Array:
	var rows := []
	for race in range(1, 9):
		var row := []
		for i in 8:
			row.append(_person([race, [0, 1, 2, 4, 3, 4, 0, 5][race - 1], race % 6, beard], 0, i * PI / 4))
		rows.append(row)
	return rows


## A row for the eyes, another for the brows and another for the mouths; the
## first ones, from the front, and then from one side.
func _looks() -> Array:
	var rows := []
	for yaw: float in [0.0, PI / 4]:
		for slot: String in ["eyes", "brows", "mouth"]:
			var row := []
			for option in 6:
				row.append(_person([1 + option % 3, 0, option, 0], 0, yaw, {slot: option}))
			rows.append(row)
	return rows


## Faces with a beard walking on the four diagonals and to both sides.
func _faces_walk() -> Array:
	var rows := []
	for yaw: float in [PI / 4, -PI / 4, PI / 2, -PI / 2]:
		for race: int in [1, 2]:
			var row := []
			for frame in FRAMES:
				var puppet := _person([race, 0, 1, 2], 1, yaw, {"mouth": 1})
				puppet.moving = true
				puppet.walked = frame / float(FRAMES) * CharacterPuppet.STRIDE
				puppet._speed = PACE
				row.append(puppet)
			rows.append(row)
	return rows


## The short ones walking and running, whole and big.
func _short() -> Array:
	var rows := []
	for who: Array in [[4, 1], [7, 4]]:
		for pace: float in [128.0, 210.0]:
			for yaw: float in [0.0, PI / 4, PI / 2, PI]:
				var row := []
				for frame in FRAMES:
					var puppet := _person([who[0], 0, 1, 0], who[1], yaw)
					puppet.moving = true
					puppet.walked = frame / float(FRAMES) * CharacterPuppet.STRIDE
					puppet._speed = pace
					row.append(puppet)
				rows.append(row)
	return rows


## A blink, from open to shut.
func _blink() -> Array:
	var rows := []
	for look: Array in [[1, 0, 1, 0, 0], [3, 2, 3, 0, 1], [8, 5, 2, 0, 0], [7, 4, 0, 0, 1]]:
		for yaw: float in [0.0, PI / 4]:
			var row := []
			for i in 8:
				var puppet := _person(look, 0, yaw, {"body_type": look[4]})
				puppet.set_process(false)
				puppet.gaze.open = 1.0 - i / 7.0
				row.append(puppet)
			rows.append(row)
	return rows


## Who wears a hood or a helmet, all the way round.
func _hoods() -> Array:
	var rows := []
	for look: Array in [[8, 0, 0, 0, 8], [1, 2, 1, 2, 8], [2, 0, 4, 3, 8], [7, 4, 0, 0, 8], [6, 0, 3, 0, 8], [3, 2, 3, 0, 8]]:
		var row := []
		for i in 12:
			row.append(_person(look, look[4], i * TAU / 12, {"mouth": 1, "brows": 1}))
		rows.append(row)
	return rows


func _moods() -> Array:
	var rows := []
	for race in range(1, 9):
		var row := []
		for mood: int in CharacterFace.Mood.values():
			var who := _person([race, 0, race % 6, 0], 0, 0.0, {"eyes": race % 6, "brows": race % 6, "mouth": race % 6})
			who.mood = mood
			row.append(who)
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
