class_name UnitPortrait
extends Control
## The round picture of a unit in its frame: the portrait of a player, or the
## drawing of anybody else, facing us and close to the face. The body is cut to the circle, but the head comes out of
## it at the top.

const DIAMETER := 52.0
## How far over the circle the head can go.
const OUT := 27.0
const MAX_ZOOM := 3.0
## Size of the face and its height, in parts of the diameter.
const FACE := 0.86
const CREATURE_FACE := 0.68  # they have ears and horns
const FACE_UP := 0.16
const PLAYER_TALL := 2.25  # its whole portrait
const PLAYER_DOWN := 0.05  # so that what it wears on its head fits

## Who it shows, its drawing (null while its art has not arrived) and whether
## it has no art and the frame has to draw the provisional figure.
var entity: EntityView
var drawing: Node2D
var provisional := false
var _version := -1
var _asleep := false


func _init() -> void:
	custom_minimum_size = Vector2(DIAMETER, DIAMETER + OUT)
	size = custom_minimum_size
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	clip_children = CanvasItem.CLIP_CHILDREN_ONLY


func _draw() -> void:
	# The shape of the cut: the circle, open at the top.
	draw_circle(middle(), DIAMETER / 2, Color.WHITE)
	draw_rect(Rect2(0, 0, DIAMETER, OUT + DIAMETER / 2), Color.WHITE)


## The centre of the circle.
func middle() -> Vector2:
	return Vector2(DIAMETER / 2, OUT + DIAMETER / 2)


## Shows [param e] (null: nobody). Returns whether something has changed.
func follow(e: EntityView) -> bool:
	var version := e.art_version if e != null else 0
	var asleep := e != null and e.is_player() and (e.dead or e.ghost)
	if e == entity and version == _version and asleep == _asleep:
		return false
	entity = e
	_version = version
	_asleep = asleep
	if drawing != null:
		drawing.queue_free()
	drawing = null
	if version > 0:
		drawing = e.player_portrait(DIAMETER * PLAYER_TALL) if e.is_player() else e.portrait()
	provisional = version > 0 and drawing == null
	visible = drawing != null
	if drawing != null:
		drawing.process_mode = Node.PROCESS_MODE_DISABLED
		add_child(drawing)
		_frame_face()
	return true


## Places the drawing so the face is in the middle.
func _frame_face() -> void:
	if entity.is_player():
		drawing.position = middle() + Vector2(0, DIAMETER * PLAYER_DOWN)
		return
	var puppet := (drawing.puppet if drawing is NodeSprite else drawing) as Puppet
	puppet.show_pose()  # standing, facing us
	var face := puppet.face_area()
	var zoom := minf(DIAMETER * (CREATURE_FACE if puppet is CreaturePuppet else FACE) / maxf(face.size.x, face.size.y), MAX_ZOOM)
	drawing.scale = Vector2(zoom, zoom)
	drawing.position = middle() - Vector2(0, DIAMETER * FACE_UP) - face.get_center() * zoom
