class_name WorldObjectView
extends Node2D
## A fixed object from a chunk (tree, rock…). Provisional shapes until the
## nature sprites are exported; kind ids come from the server data.

const KIND_TREE := 1
const KIND_ROCK := 2

var kind := 0


func setup(object_fields: Dictionary) -> void:
	kind = object_fields["kind"]
	position = (Vector2(object_fields["x"], object_fields["y"]) * TerrainData.TILE_PIXELS).round()


func _draw() -> void:
	var shadow := Color(0.196, 0.129, 0.145, 0.6)  # LPC cast shadow #322125 at 60 %
	match kind:
		KIND_TREE:
			draw_rect(Rect2(-12, -3, 24, 6), shadow)
			draw_rect(Rect2(-3, -14, 6, 14), Color("5b3d24"))
			draw_circle(Vector2(0, -26), 15, Color("2f5a2a"))
			draw_circle(Vector2(-4, -30), 9, Color("3f7536"))
		KIND_ROCK:
			draw_rect(Rect2(-9, -2, 18, 4), shadow)
			draw_rect(Rect2(-8, -10, 16, 10), Color("6c6a66"))
			draw_rect(Rect2(-6, -12, 10, 3), Color("8a8782"))
		_:
			draw_rect(Rect2(-4, -8, 8, 8), Color.MAGENTA)
