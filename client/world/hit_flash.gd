class_name HitFlash
## The flash of a creature when a blow lands, the same as the one of the
## characters. It tints what holds the drawing, whatever draws it: the drawing
## has its own tints (dead, ghost).

const COLOR := Color(0.5, 0.5, 0.5)
const SECONDS := 0.3
const META := &"hit_flash"


static func on(body: CanvasItem) -> void:
	if body == null or not body.is_inside_tree():
		return
	if body.has_meta(META):
		(body.get_meta(META) as Tween).kill()
	body.modulate = COLOR
	var tween := body.create_tween()
	tween.tween_property(body, "modulate", Color.WHITE, SECONDS)
	body.set_meta(META, tween)
