class_name UnitPortrait
extends Control
## The round picture of a creature or an NPC in its frame: its own drawing,
## facing us and close to the face. Children are cut to the circle.

const DIAMETER := 36.0
const MAX_ZOOM := 3.0

## Who it shows, its drawing (null while its art has not arrived) and whether
## it has no art and the frame has to draw the provisional figure.
var entity: EntityView
var drawing: Node2D
var provisional := false
var _version := -1


func _init() -> void:
	custom_minimum_size = Vector2(DIAMETER, DIAMETER)
	size = custom_minimum_size
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	clip_children = CanvasItem.CLIP_CHILDREN_ONLY


func _draw() -> void:
	draw_circle(size / 2, DIAMETER / 2, Color.WHITE)  # the shape of the cut


## Shows [param e] (null: nobody). Returns whether something has changed.
func follow(e: EntityView) -> bool:
	var version := e.art_version if e != null else 0
	if e == entity and version == _version:
		return false
	entity = e
	_version = version
	if drawing != null:
		drawing.queue_free()
	drawing = e.portrait() if version > 0 else null
	provisional = version > 0 and drawing == null
	visible = drawing != null
	if drawing != null:
		drawing.process_mode = Node.PROCESS_MODE_DISABLED
		add_child(drawing)
		_frame_face()
	return true


## Places the drawing so the face is in the middle.
func _frame_face() -> void:
	var puppet := (drawing.puppet if drawing is NodeSprite else drawing) as Puppet
	puppet.show_pose()  # standing, facing us
	var face := puppet.face_area()
	var zoom := minf((DIAMETER - 2) / maxf(face.size.x, face.size.y), MAX_ZOOM)
	drawing.scale = Vector2(zoom, zoom)
	drawing.position = size / 2 - face.get_center() * zoom
