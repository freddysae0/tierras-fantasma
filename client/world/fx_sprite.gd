class_name FxSprite
extends Sprite2D
## One effect of client/assets/fx in the world: plays its pictures once and
## goes. The ones that fly go towards their target, which may move.

const DIR := "res://assets/fx"
const FPS := 12.0
## Drawn over the bodies, under the names (z 50).
const OVER_BODIES := 40

static var _frames := {}  # fx id -> Array of Texture2D

var fx_id := ""
## Whether it points where it flies; the arrows have their own picture for that.
var turns := true
var _pictures: Array = []
var _age := 0.0
var _target: Node2D
var _speed := 0.0  # pixels per second; 0 stays
var _aim := Vector2.ZERO


## The paths of the pictures of an effect; [] if there is no such art.
static func paths(id: String) -> Array[String]:
	var list: Array[String] = []
	var info: Variant = WorldObjectView.assets_manifest().get(id)
	if info == null:
		return list
	var count := int(info["frames"])
	for i in count:
		list.append(DIR.path_join(id + ("#%d" % i if count > 1 else "") + ".png"))
	return list


static func frames_of(id: String) -> Array:
	if not _frames.has(id):
		_frames[id] = paths(id).filter(ResourceLoader.exists).map(func(path: String) -> Texture2D: return load(path))
	return _frames[id]


static func forget() -> void:
	_frames.clear()


## Over a point of the world, in pixels. The tall ones (level up, heal) stand
## on it; the others are centred on it.
static func spawn(parent: Node, id: String, at: Vector2, standing: bool = false) -> FxSprite:
	var pictures := frames_of(id)
	if pictures.is_empty():
		return null
	var fx := FxSprite.new()
	fx.fx_id = id
	fx._pictures = pictures
	fx.texture = pictures[0]
	fx.position = at
	fx.z_index = OVER_BODIES
	if standing:
		fx.offset.y = -pictures[0].get_height() / 2.0
	parent.add_child(fx)
	return fx


## Flies from a point to the chest of somebody, turned towards them (the art
## looks to the east). [param speed] in pixels per second.
static func fly(parent: Node, id: String, from: Vector2, target: Node2D, aim: Vector2, speed: float) -> FxSprite:
	var fx := spawn(parent, id, from)
	if fx != null:
		fx._target = target
		fx._aim = aim
		fx._speed = speed
		fx.rotation = (target.position + aim - from).angle()
	return fx


func _process(delta: float) -> void:
	_age += delta
	var picture := int(_age * FPS)
	if _speed > 0.0:
		if not is_instance_valid(_target):
			queue_free()
			return
		texture = _pictures[picture % _pictures.size()]
		var goal := _target.position + _aim
		if turns:
			rotation = (goal - position).angle()
		position = position.move_toward(goal, _speed * delta)
		if position == goal:
			queue_free()
	elif picture >= _pictures.size():
		queue_free()
	else:
		texture = _pictures[picture]
