extends Node2D
## A sheet per boss to judge its drawing: from the front, the side and behind,
## its blow in four moments, hit, dead, and each phase that changes it, next to
## a player. Saves a picture of each one and leaves:
##   res://dev/boss_review.tscn -- --mute --shots=folder   (TF_BOSS=3101,3202: only those)

const GROUND := Color("6f6a86")
const TURNS := [0.0, PI / 4, PI / 2, PI, -PI / 2]
const CELL := Vector2(230, 260)

var _shadows := CanvasGroup.new()
var _placed: Array[Node] = []


func _ready() -> void:
	get_window().content_scale_mode = Window.CONTENT_SCALE_MODE_DISABLED  # a pixel is a pixel
	get_window().size = Vector2i(1280, 800)
	RenderingServer.set_default_clear_color(GROUND)
	_shadows.self_modulate.a = 0.3
	add_child(_shadows)
	var only := OS.get_environment("TF_BOSS").split(",", false)
	for entry: String in CreaturePuppet.bosses():
		if not only.is_empty() and entry not in only:
			continue
		_sheet(int(entry))
		for i in 3:
			await get_tree().process_frame
		await RenderingServer.frame_post_draw
		get_viewport().get_texture().get_image().save_png(Game.args.shots_directory.path_join("boss_%s.png" % entry))
		for node in _placed:
			node.queue_free()
		_placed.clear()
	get_tree().quit()


func _sheet(entry: int) -> void:
	var person := CharacterPuppet.new()
	person.setup(1, {"class_id": 1})
	_place(person, Vector2(50, 230), 0.0)
	for i in TURNS.size():
		_place(_boss(entry), _cell(0, i), TURNS[i])
	for i in 4:
		var hitting := _boss(entry)
		hitting.action.attack()
		hitting.action.advance([0.08, 0.17, 0.24, 0.38][i])
		_place(hitting, _cell(1, i), PI / 4)
	var dead := _boss(entry)
	dead.action.die()
	dead.action.advance(10.0)
	_place(dead, _cell(1, 4), PI / 4)
	var seen := [CreaturePuppet.boss_card(entry)]
	for phase: String in CreaturePuppet.bosses()[str(entry)].get("phases", {}):
		var card := CreaturePuppet.boss_card(entry, int(phase))
		if card not in seen:
			_place(_boss(entry, int(phase)), _cell(2, seen.size() - 1), PI / 6)
			seen.append(card)


func _cell(row: int, column: int) -> Vector2:
	return Vector2(100 + (column + 0.5) * CELL.x, (row + 1) * CELL.y - 30)


func _boss(entry: int, phase := 0) -> CreaturePuppet:
	var boss := CreaturePuppet.new()
	boss.phase = phase
	boss.setup_creature(entry)
	return boss


## Stopped in the pose it has.
func _place(p: Puppet, at: Vector2, yaw: float) -> void:
	p.process_mode = Node.PROCESS_MODE_DISABLED
	p.position = at
	p._seed = 1.0
	p._yaw = yaw
	var shadow := PuppetShadow.new()
	shadow.owner_node = p
	_shadows.add_child(shadow)
	p.shadow = shadow
	add_child(p)
	p.show_pose()
	_placed.append_array([p, shadow])
