class_name DayNight
extends CanvasModulate
## The light of the world: the hour, the weather, and in the dungeons that of
## the map. It only touches the canvas of the world: the interface is in
## another one, and names and combat texts are drawn "unshaded" (unlit()), so
## they read the same at any time.
##
## Lights: every PointLight2D that hangs from an object of the world (torches,
## windows) goes on when it gets dark. Its own energy is that of the night.
## Those somewhere else only have to join the group.

const LIGHT_GROUP := &"night_lights"
const FADE_SECONDS := 1.5
## Under this much light nothing is seen: no data can take it lower.
const DARKEST := 0.5
## How much a flash of lightning brightens everything.
const FLASH_LIGHT := 0.45

static var _unlit: CanvasItemMaterial

var hour := 12.0
var weather := {"kind": "clear", "strength": 0.0}
var flash := 0.0
## The light of a map without sky; without one (alpha 0), that of the hour.
var indoors := Color(0, 0, 0, 0)

var _base := Color.WHITE  # the light without the flash
var _lit := 0.0  # darkness the lights are set for


func _init() -> void:
	name = "DayNight"


## A material for what the light does not touch.
static func unlit() -> CanvasItemMaterial:
	if _unlit == null:
		_unlit = CanvasItemMaterial.new()
		_unlit.light_mode = CanvasItemMaterial.LIGHT_MODE_UNSHADED
	return _unlit


## The light of an hour of the day (0-24), under a clear sky.
static func sky(at_hour: float) -> Color:
	var keys: Array = AmbienceData.data()["day"]["keys"]
	for i in range(1, keys.size()):
		if at_hour <= keys[i]["hour"]:
			var from: Dictionary = keys[i - 1]
			var t := inverse_lerp(from["hour"], keys[i]["hour"], at_hour)
			return Color(String(from["light"])).lerp(Color(String(keys[i]["light"])), smoothstep(0.0, 1.0, t))
	return Color(String(keys.back()["light"]))


static func is_night(at_hour: float) -> bool:
	var day: Dictionary = AmbienceData.data()["day"]
	return at_hour >= day["night_from"] or at_hour < day["night_to"]


## The light there should be now.
func wanted() -> Color:
	var light := indoors
	if indoors.a == 0.0:
		light = sky(hour)
		var tint := Color(String(Weather.rules(weather["kind"]).get("tint", "ffffff")))
		light *= Color.WHITE.lerp(tint, weather["strength"])
	var brightness := light.get_luminance()
	if brightness < DARKEST:
		light = Color(light.r, light.g, light.b) * (DARKEST / maxf(brightness, 0.01))
	light.a = 1.0
	return light


## 0 in full daylight, 1 at night and in the dungeons: how much the torches shine.
static func darkness(light: Color) -> float:
	return clampf(inverse_lerp(0.9, 0.63, light.get_luminance()), 0.0, 1.0)


## Straight to the light of now (entering the world, changing map).
func jump() -> void:
	_base = wanted()


func _process(delta: float) -> void:
	var goal := wanted()
	var step := delta / FADE_SECONDS
	_base = Color(move_toward(_base.r, goal.r, step), move_toward(_base.g, goal.g, step), move_toward(_base.b, goal.b, step))
	color = _base.lerp(Color.WHITE, flash * FLASH_LIGHT)
	var dark := darkness(_base)  # without the flash: the torches do not blink with it
	if absf(dark - _lit) > 0.004 or (dark != _lit and (dark == 0.0 or dark == 1.0)):
		_lit = dark
		for light in get_tree().get_nodes_in_group(LIGHT_GROUP):
			_set_light(light)


## An object has come into the world: its lights are ours to turn on and off.
func adopt(object: Node) -> void:
	for child in object.get_children():
		if child is PointLight2D and not child.is_in_group(LIGHT_GROUP):
			child.add_to_group(LIGHT_GROUP)
			_set_light(child)


func _set_light(light: Node) -> void:
	if not light is Light2D:
		return
	if not light.has_meta("night_energy"):
		light.set_meta("night_energy", light.energy)
	light.energy = float(light.get_meta("night_energy")) * _lit
	light.enabled = light.energy > 0.01
