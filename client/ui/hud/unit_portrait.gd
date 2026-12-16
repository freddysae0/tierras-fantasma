class_name UnitPortrait
extends Control
## The round picture of a creature or an NPC in its frame: its own drawing,
## facing us and close to the face. Children are cut to the circle.

const DIAMETER := 36.0
## Where the hair starts in the LPC cell, per race; the dwarf's body is shorter.
const HEAD_TOP := {2: 21}
const HEAD_TOP_USUAL := 15
const MAX_ZOOM := 3
static var _used := {}  # texture path -> Rect2i of the standing front cell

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


## Places the drawing so the face is in the middle, at a whole scale.
func _frame_face() -> void:
	var face := Rect2()  # in the drawing's pixels
	if drawing is LpcCharacter:
		var top: int = HEAD_TOP.get((drawing as LpcCharacter).race_id, HEAD_TOP_USUAL)
		face = Rect2(-DIAMETER / 2, 4 - LpcCharacter.CELL + top - 4, DIAMETER, DIAMETER)
	else:
		if drawing is MobSprite:
			drawing._process(0.0)  # standing, facing us
		var sprite: Sprite2D = drawing.get_child(0)
		var used := _used_rect(sprite)
		face = Rect2(Vector2(used.position) + sprite.position, used.size)
		# Something big: from the top of the head down.
		face = Rect2(face.get_center().x - DIAMETER / 2, face.position.y - 3, DIAMETER, DIAMETER) if used.size.y > DIAMETER - 6 else face
	var zoom := clampi(floori((DIAMETER - 4) / maxf(face.size.x, face.size.y)), 1, MAX_ZOOM)
	drawing.scale = Vector2(zoom, zoom)
	drawing.position = (size / 2 - face.get_center() * zoom).round()


## The drawn part of the cell a sprite shows; read once per sheet.
static func _used_rect(sprite: Sprite2D) -> Rect2i:
	var path := sprite.texture.resource_path
	if not _used.has(path):
		var cell := Vector2i(sprite.texture.get_size()) / Vector2i(sprite.hframes, sprite.vframes)
		_used[path] = sprite.texture.get_image().get_region(Rect2i(sprite.frame_coords * cell, cell)).get_used_rect()
	return _used[path]
