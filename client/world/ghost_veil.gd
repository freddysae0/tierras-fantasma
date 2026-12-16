class_name GhostVeil
extends Node
## What the world looks like while we are a spirit (07): the whole screen in
## half black and white, and smoke drifting between the world and the
## interface, so every text can still be read. It comes and goes little by
## little, and draws nothing at all while we are alive.

const FADE_SECONDS := 0.9
const SMOKE := preload("res://world/ghost_smoke.gdshader")
const GREY := preload("res://world/ghost_grey.gdshader")

var camera: Camera2D
var smoke_layer := CanvasLayer.new()
var grey_layer := CanvasLayer.new()
## 0 alive, 1 spirit.
var strength := 0.0
var _on := false
## The first frames are drawn without any effect: the graphics card prepares
## the shaders while the world is loading, not at the moment of dying.
var _warm_up := 2
var _smoke := _cover(SMOKE)
var _grey := _cover(GREY)


func _init() -> void:
	name = "GhostVeil"
	smoke_layer.layer = 0  # over the world, which is in the same one; under the Hud (1)
	grey_layer.layer = 50  # over the Hud, under the F3 panel (100)
	smoke_layer.add_child(_smoke)
	grey_layer.add_child(_grey)
	add_child(smoke_layer)
	add_child(grey_layer)


static func _cover(shader: Shader) -> ColorRect:
	var rect := ColorRect.new()
	rect.set_anchors_preset(Control.PRESET_FULL_RECT)
	rect.mouse_filter = Control.MOUSE_FILTER_IGNORE
	rect.material = ShaderMaterial.new()
	(rect.material as ShaderMaterial).shader = shader
	return rect


func set_on(on: bool) -> void:
	_on = on


## Whether it changes anything on the screen.
func is_shown() -> bool:
	return strength > 0.0


func _process(delta: float) -> void:
	strength = move_toward(strength, 1.0 if _on else 0.0, delta / FADE_SECONDS)
	var needed := is_shown() or _warm_up > 0
	_warm_up = maxi(0, _warm_up - 1)
	smoke_layer.visible = needed
	grey_layer.visible = needed
	if not needed:
		return
	var eased := smoothstep(0.0, 1.0, strength)
	(_grey.material as ShaderMaterial).set_shader_parameter("strength", eased)
	var smoke := _smoke.material as ShaderMaterial
	smoke.set_shader_parameter("strength", eased)
	smoke.set_shader_parameter("screen", _smoke.size)
	if camera != null and camera.is_inside_tree():
		smoke.set_shader_parameter("camera", camera.get_screen_center_position().round())
