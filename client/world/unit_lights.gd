class_name UnitLights
extends Node2D
## The light that comes out of the units: a spell in the hands, the gem of a
## staff, a will-o'-the-wisp. A few lamps are shared among those that shine the
## most on the screen, because each one is paid for by everything it touches.
## By day they are only a hint; the darker the world, the more they shine.

## With the 12 of WorldObjectDirector, the 16 that the renderer admits.
const LAMPS := 4
const PIXELS := 128  # side of the picture of a light
const ENERGY_BY_DAY := 0.25
const ENERGY_BY_NIGHT := 1.3
## How dark the world is (WorldObjectDirector.darkness()) in the middle of the night.
const NIGHT := 0.6

static var _texture: GradientTexture2D

var _lamps: Array[PointLight2D] = []


func _init() -> void:
	name = "UnitLights"
	for i in LAMPS:
		var lamp := PointLight2D.new()
		lamp.texture = picture()
		lamp.enabled = false
		add_child(lamp)
		_lamps.append(lamp)


## Round and fading to nothing before the edge.
static func picture() -> Texture2D:
	if _texture == null:
		_texture = GradientTexture2D.new()
		_texture.width = PIXELS
		_texture.height = PIXELS
		_texture.fill = GradientTexture2D.FILL_RADIAL
		_texture.fill_from = Vector2(0.5, 0.5)
		_texture.fill_to = Vector2(1.0, 0.5)
		_texture.gradient = Gradient.new()
		_texture.gradient.offsets = PackedFloat32Array([0.0, 0.35, 0.7, 1.0])
		_texture.gradient.colors = PackedColorArray([Color.WHITE, Color(0.62, 0.62, 0.62), Color(0.18, 0.18, 0.18), Color.BLACK])
	return _texture


## [param views]: guid -> EntityView. [param screen]: what the camera sees.
## [param darkness]: 0 by day, 1 in complete darkness.
func shine(views: Dictionary, screen: Rect2, darkness := 0.0) -> void:
	var energy := lerpf(ENERGY_BY_DAY, ENERGY_BY_NIGHT, minf(darkness / NIGHT, 1.0))
	var bright := []  # [strength, puppet, view]
	for guid in views:
		var view: EntityView = views[guid]
		var puppet := view.puppet()
		if puppet == null or not view.visible:
			continue
		var strength := puppet.light().a
		if strength > 0.02 and screen.grow(puppet.light_radius()).has_point(view.position):
			bright.append([strength, puppet, view])
	if bright.size() > LAMPS:
		bright.sort_custom(func(a: Array, b: Array) -> bool: return a[0] > b[0])
	for i in LAMPS:
		var lamp := _lamps[i]
		lamp.enabled = i < bright.size()
		if lamp.enabled:
			var puppet: Puppet = bright[i][1]
			lamp.position = bright[i][2].position + WorldTilt.up(puppet.light_height())
			lamp.color = Color(puppet.light(), 1.0)
			lamp.energy = energy * bright[i][0]
			lamp.texture_scale = puppet.light_radius() * 2.0 / PIXELS


func lit() -> int:
	return _lamps.filter(func(lamp: PointLight2D) -> bool: return lamp.enabled).size()
