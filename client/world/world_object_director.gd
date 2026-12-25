class_name WorldObjectDirector
extends Node2D
## Brings the fixed objects around the player to life: moves the ones with
## frames, lets the player be seen behind houses and trees, and lights the
## torches and windows when it is dark.
##
## The darkness is not decided here: whoever wants night puts a CanvasModulate
## beside this node or beside any of its ancestors, and the lights shine as
## much as it darkens. Without one, or by day, there are none.

const FPS := 6.0
## Looking for the objects around is done a few times per second, not every frame.
const LOOK_EVERY := 0.12
## The Compatibility renderer puts at most 16 lights on each thing it draws: the
## other 4 are for the units (UnitLights).
const MAX_LIGHTS := 12
const LIGHT_PIXELS := 128.0  # side of the picture of a light
const LIGHT_ENERGY := 1.1
const LIGHT_SPEED := 4.0  # how fast one goes on or off, per second
const MIN_DARKNESS := 0.12
const FARTHEST_LIGHT := 9 * 32.0
const HIDDEN_ALPHA := 0.35
const FADE_SPEED := 4.0
## Only what is this tall is seen through: a bush does not hide anybody.
const TALL := 96.0
const TALLEST := 420.0
const BODY := Rect2(-10, -44, 20, 40)  # the player, from the feet
const EDGE := 16.0  # empty border around the pictures of the buildings

## () -> Node2D or null, and () -> Rect2 in pixels of the world.
var player := Callable()
var screen := Callable()
var night: CanvasModulate

var _time := 0.0
var _look_in := 0.0
var _moving: Array[WorldObjectView] = []
var _alphas := {}  # what is or was in front of the player -> [alpha, wanted]
var _lamps: Array[Lamp] = []


## One of the lights, and whose it is now.
class Lamp extends RefCounted:
	var node := PointLight2D.new()
	var object: WorldObjectView
	var wanted := false
	var strength := 0.0


func _ready() -> void:
	var texture := GradientTexture2D.new()
	texture.width = int(LIGHT_PIXELS)
	texture.height = int(LIGHT_PIXELS)
	texture.fill = GradientTexture2D.FILL_RADIAL
	texture.fill_from = Vector2(0.5, 0.5)
	texture.fill_to = Vector2(1.0, 0.5)
	texture.gradient = Gradient.new()
	texture.gradient.offsets = PackedFloat32Array([0.0, 0.25, 0.5, 0.75, 1.0])
	texture.gradient.colors = PackedColorArray([Color(1, 1, 1), Color(0.84, 0.84, 0.84), Color(0.5, 0.5, 0.5), Color(0.16, 0.16, 0.16), Color(0, 0, 0)])
	for i in MAX_LIGHTS:
		var lamp := Lamp.new()
		lamp.node.texture = texture
		lamp.node.enabled = false
		add_child(lamp.node)
		_lamps.append(lamp)


func _process(delta: float) -> void:
	_time += delta
	_look_in -= delta
	if _look_in <= 0.0:
		_look_in = LOOK_EVERY
		look()
	_move()
	fade(delta)
	shine(delta)


## Finds what has to move, what hides the player and which lights are seen.
func look() -> void:
	find_night()
	var seen: Rect2 = screen.call()
	_moving.clear()
	var lit: Array[WorldObjectView] = []
	var dark := darkness() > 0.0
	for object in WorldObjectView.near(seen.grow(FARTHEST_LIGHT)):
		if object.frames.size() > 1 and seen.intersects(object.covered()):
			_moving.append(object)
		if dark and not object.light().is_empty():
			var radius: float = object.light()["radius"] * TerrainData.TILE_PIXELS
			if seen.grow(radius).has_point(object.light_point()):
				lit.append(object)
	_choose_lights(lit, seen.get_center())
	_choose_hidden()


func _choose_hidden() -> void:
	for object in _alphas:
		_alphas[object][1] = 1.0
	var who: Node2D = player.call()
	if who == null:
		return
	var body := Rect2(who.position + BODY.position, BODY.size)
	for object in WorldObjectView.near(Rect2(who.position - Vector2(TALLEST / 2, 0), Vector2(TALLEST, TALLEST))):
		var covered := object.covered()
		if object.position.y > who.position.y and covered.size.y >= TALL and covered.grow(-EDGE).intersects(body):
			if not _alphas.has(object):
				_alphas[object] = [1.0, 1.0]
			_alphas[object][1] = HIDDEN_ALPHA


## The nearest ones; those already lit win a tie, so they do not blink.
func _choose_lights(lit: Array[WorldObjectView], centre: Vector2) -> void:
	var has_lamp := {}
	for lamp in _lamps:
		if lamp.object != null and is_instance_valid(lamp.object):
			has_lamp[lamp.object] = lamp
	if lit.size() > MAX_LIGHTS:
		var far := {}
		for object in lit:
			far[object] = object.position.distance_to(centre) - (48.0 if has_lamp.has(object) else 0.0)
		lit.sort_custom(func(a: WorldObjectView, b: WorldObjectView) -> bool: return far[a] < far[b])
		lit.resize(MAX_LIGHTS)
	for lamp in _lamps:
		lamp.wanted = false
	for object in lit:
		if has_lamp.has(object):
			has_lamp[object].wanted = true
	for object in lit:
		if has_lamp.has(object):
			continue
		var free := _lamps.filter(func(lamp: Lamp) -> bool: return lamp.object == null)
		if free.is_empty():
			return  # one is still going out
		_give(free[0], object)


func _give(lamp: Lamp, object: WorldObjectView) -> void:
	lamp.object = object
	lamp.wanted = true
	lamp.strength = 0.0
	lamp.node.position = object.light_point()
	lamp.node.color = Color(object.light()["color"])
	lamp.node.texture_scale = object.light()["radius"] * TerrainData.TILE_PIXELS * 2.0 / LIGHT_PIXELS


func _move() -> void:
	for object in _moving:
		if is_instance_valid(object):
			# Each one at its own moment: a row of torches does not move at once.
			object.show_frame(int(_time * FPS + absf(object.position.x + object.position.y) / 32.0))


## Brings each object closer to how much of it has to be seen.
func fade(delta: float) -> void:
	for object in _alphas.keys():
		if not is_instance_valid(object):
			_alphas.erase(object)
			continue
		var alpha: Array = _alphas[object]
		alpha[0] = move_toward(alpha[0], alpha[1], delta * FADE_SPEED)
		object.set_opacity(alpha[0])
		if alpha[0] == 1.0 and alpha[1] == 1.0:
			_alphas.erase(object)


## The lights go on and off little by little and tremble like a flame.
func shine(delta: float) -> void:
	var dark := darkness()
	for i in _lamps.size():
		var lamp := _lamps[i]
		if lamp.object == null:
			continue
		var wanted := lamp.wanted and dark > 0.0 and is_instance_valid(lamp.object)
		lamp.strength = move_toward(lamp.strength, 1.0 if wanted else 0.0, delta * LIGHT_SPEED)
		if lamp.strength == 0.0 and not wanted:
			lamp.object = null
		var flicker := 1.0 + 0.05 * sin(_time * 9.0 + i * 2.1) + 0.04 * sin(_time * 23.0 + i * 5.3)
		lamp.node.energy = LIGHT_ENERGY * dark * lamp.strength * flicker
		lamp.node.enabled = lamp.strength > 0.0


## 0 by day, near 1 in a cave.
func darkness() -> float:
	var dark := 1.0 - world_light().get_luminance()
	return dark if dark > MIN_DARKNESS else 0.0


## What the light of the hour leaves of each colour.
func world_light() -> Color:
	if night == null or not is_instance_valid(night) or not night.is_visible_in_tree():
		return Color.WHITE
	return night.color


## The CanvasModulate of the world, beside this node or beside an ancestor.
func find_night() -> void:
	if night != null and is_instance_valid(night) and night.is_inside_tree():
		return
	night = null
	var parent := get_parent()
	while parent != null:
		for child in parent.get_children():
			if child is CanvasModulate:
				night = child
				return
		parent = parent.get_parent()


func lights_on() -> int:
	return _lamps.filter(func(lamp: Lamp) -> bool: return lamp.node.enabled).size()


func light_of(i: int) -> PointLight2D:
	return _lamps.filter(func(lamp: Lamp) -> bool: return lamp.node.enabled)[i].node
