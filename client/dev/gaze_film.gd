extends Node
## Sheets of faces, to judge the eyes. It draws off screen and leaves:
##   res://dev/gaze_film.tscn -- --mute --shots=folder
## TF_FILM picks the sheets ("faces,time"); empty, all of them.
##   faces      every race in the 8 directions
##   creatures  every creature, from the front and turned
##   game       every race at the size of the game
##   gaze       where the eyes can look, in rows by where the body looks
##   blink      a blink from the front, turned and from the side
##   lids       the lid told how shut and how slanted it is, in two sizes of eye
##   time       two seconds of three people, a picture every 1 / 15 s

const CELL := Vector2i(150, 130)
const FACE_ZOOM := 4.5
const GAME_ZOOM := 2.0


## Only a head with its eyes, whose lids are told how to be.
class Head extends Puppet:
	var eyes := Vector2(3.0, 4.0)
	var shut := Puppet.LID_AWAKE
	var angry := 0.0

	func _init() -> void:
		super()
		body_size = Vector2(26, 26)

	func build(pen: PuppetPen) -> void:
		var middle := Vector3(0, 13, 0)
		pen.group(middle)
		pen.ball(middle, Vector3(11.5, 10.5, 10.5), Color("f7c7a0"))
		for side: float in [-1.0, 1.0]:
			eye(pen, middle, Vector3(side * 4.8, 1.0, 9.0), eyes, Color.WHITE, PuppetPen.INK, shut, -side * angry)


func _ready() -> void:
	var only := OS.get_environment("TF_FILM").split(",", false)
	var sheets := {"faces": _faces, "game": _faces, "creatures": _creatures, "gaze": _looks, "blink": _blink, "lids": _lids, "time": _time}
	for title: String in sheets:
		if only.is_empty() or title in only:
			await _film(title, sheets[title].call(), GAME_ZOOM if title == "game" else FACE_ZOOM)
	get_tree().quit()


## Rows of puppets, already in their pose, in one picture: their faces, as big
## as [param zoom] says.
func _film(title: String, rows: Array, zoom: float) -> void:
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
			var frame := Control.new()  # what is out of its cell is not drawn
			frame.clip_contents = true
			frame.size = CELL
			frame.position = Vector2i(column, row) * CELL
			view.add_child(frame)
			var puppet: Puppet = rows[row][column]
			var face := puppet.face_area()
			puppet.scale = Vector2.ONE * minf(zoom, CELL.y / face.size.y)
			puppet.position = Vector2(CELL) / 2.0 - face.get_center() * puppet.scale
			puppet.process_mode = Node.PROCESS_MODE_DISABLED
			frame.add_child(puppet)
			puppet.show_pose()
	for i in 3:
		await get_tree().process_frame
	await RenderingServer.frame_post_draw
	view.get_texture().get_image().save_png(Game.args.shots_directory.path_join(title + ".png"))
	view.queue_free()


func _person(race: int, yaw: float) -> CharacterPuppet:
	var puppet := CharacterPuppet.new()
	puppet.setup(race, {"hair_style": race % 5, "hair_color": race % 6, "class_id": 0})
	puppet._yaw = yaw
	puppet._seed = 1.0
	return puppet


func _faces() -> Array:
	var rows := []
	for race in range(1, 9):
		rows.append(range(8).map(func(i: int) -> Puppet: return _person(race, i * PI / 4)))
	return rows


func _creatures() -> Array:
	var rows := []
	var row := []
	for key: String in CreaturePuppet.cards():
		for yaw: float in [0.0, PI / 4]:
			var puppet := CreaturePuppet.new()
			puppet.setup_creature(0, key)
			puppet._yaw = yaw
			puppet._seed = 1.0
			row.append(puppet)
		if row.size() >= 10:
			rows.append(row)
			row = []
	if not row.is_empty():
		rows.append(row)
	return rows


func _looks() -> Array:
	var rows := []
	for direction: int in [0, 1, 2, 7]:
		var row := []
		for look: Vector2 in [Vector2.ZERO, Vector2(-0.6, 0), Vector2(-1.2, 0), Vector2(0.6, 0), Vector2(1.2, 0), Vector2(0, 1), Vector2(0, -1), Vector2(1.2, 0.7)]:
			var puppet := _person(1 + direction % 3, direction * PI / 4)
			puppet.gaze.turn = look.x
			puppet.gaze.lift = look.y
			row.append(puppet)
		rows.append(row)
	return rows


func _blink() -> Array:
	var rows := []
	for direction: int in [0, 1, 2]:
		var row := []
		for open: float in [1.0, 0.75, 0.5, 0.25, 0.13, 0.0]:
			var puppet := _person(1, direction * PI / 4)
			puppet.gaze.open = open
			row.append(puppet)
		rows.append(row)
	return rows


func _time() -> Array:
	var rows := []
	for race: int in [1, 3, 5]:
		for part in 3:
			rows.append([])
		for i in 30:
			var puppet := _person(race, 0.0)  # the same one, a bit later each time
			puppet.gaze.luck.seed = race
			puppet.gaze._until_blink = 0.5
			puppet.gaze._until_dart = 0.2
			for step in i * 4:
				puppet.gaze.advance(1.0 / 60.0, 0.0, false)
			rows[rows.size() - 3 + i / 10].append(puppet)
	return rows


func _lids() -> Array:
	var rows := []
	for eyes: Vector2 in [Vector2(3.0, 4.0), Vector2(4.3, 5.2)]:
		for yaw: float in [0.0, PI / 5]:
			var row := []
			for lid: Vector2 in [Vector2(0, 0), Vector2(0.3, 0), Vector2(Puppet.LID_AWAKE, 0), Vector2(0.8, 0), Vector2(1, 0), Vector2(0.65, 0.5), Vector2(0.65, -0.5), Vector2(0.8, 0.8)]:
				var head := Head.new()
				head.eyes = eyes
				head.shut = lid.x
				head.angry = lid.y
				head._yaw = yaw
				row.append(head)
			rows.append(row)
	return rows
