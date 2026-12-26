class_name CrowdView
extends Panel
## How many of ours will go, told with faces and not with a number: the server
## only says few, plenty or many (18-brechas-y-jcj.md, R12).

const FACES := {Opcodes.BattleEstimate.BATTLE_ESTIMATE_NONE: 0, Opcodes.BattleEstimate.BATTLE_ESTIMATE_FEW: 2,
	Opcodes.BattleEstimate.BATTLE_ESTIMATE_PLENTY: 4, Opcodes.BattleEstimate.BATTLE_ESTIMATE_MANY: 7}
const TALL := 128.0  # of each portrait, of which only the head and the shoulders are seen

var _faces: Array[Sprite2D] = []
var _frame := Panel.new()


func _init() -> void:
	name = "Crowd"
	custom_minimum_size = Vector2(0, 68)
	clip_children = CanvasItem.CLIP_CHILDREN_AND_DRAW
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	_frame.add_theme_stylebox_override("panel", Ink.style(Color.TRANSPARENT, UiTheme.size("radius"), UiTheme.size("ink")))
	_frame.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(UiKit.full_rect(_frame))
	resized.connect(_place)


func show_crowd(estimate: int, faction: int) -> void:
	add_theme_stylebox_override("panel", Ink.style(UiTheme.color("land_seal" if faction == GameData.FACTION_SEAL else "land_veil"), UiTheme.size("radius")))
	for face in _faces:
		face.queue_free()
	_faces.clear()
	var races := GameData.races_of_faction(faction)
	for i in int(FACES.get(estimate, 0)):
		var race := int(races[i % races.size()]["race_id"])
		var look := PortraitArt.signature(race).duplicate()
		if i >= races.size():  # the second of its people is somebody else
			look = {"hair_style": i, "hair_color": i * 2 + 1, "skin_tone": i % 3, "body_type": 1}
		var face := PortraitArt.figure(race, look, TALL)
		add_child(face)
		_faces.append(face)
	_frame.move_to_front()
	_place()


func _place() -> void:
	var step := size.x / 7.0
	var start := (size.x - step * (_faces.size() - 1)) / 2.0
	for i in _faces.size():
		_faces[i].position = Vector2(start + step * i, size.y * (0.56 if i % 2 == 0 else 0.64))
