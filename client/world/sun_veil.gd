class_name SunVeil
extends CanvasLayer
## A very soft light over the whole view of the world (sun_veil.gdshader),
## under the interface.


func _init() -> void:
	name = "SunVeil"
	layer = 0  # over the world, which is in the same one; under the Hud (1)
	var rect := ColorRect.new()
	rect.set_anchors_preset(Control.PRESET_FULL_RECT)
	rect.mouse_filter = Control.MOUSE_FILTER_IGNORE
	rect.material = ShaderMaterial.new()
	(rect.material as ShaderMaterial).shader = preload("res://world/sun_veil.gdshader")
	add_child(rect)
