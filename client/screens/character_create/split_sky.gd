class_name SplitSky
extends Control
## Behind the characters: the sky of the Seal, the night of the Veil and the
## tear between them. The side that is chosen gains some ground.

const MIDDLE := Vector2(480, 270)  # of the drawing, which is in pixels of the base
const TEAR: PackedVector2Array = [Vector2(480, -5), Vector2(465, 45), Vector2(492, 85), Vector2(462, 140), Vector2(487, 190),
	Vector2(467, 235), Vector2(495, 290), Vector2(470, 345), Vector2(492, 400), Vector2(472, 450), Vector2(490, 500), Vector2(477, 545)]
const GULLS: PackedVector2Array = [Vector2(278, 72), Vector2(395, 122), Vector2(268, 372), Vector2(410, 60), Vector2(20, 400), Vector2(120, 440)]
const SHARDS: PackedVector2Array = [Vector2(545, 110), Vector2(684, 78), Vector2(560, 372), Vector2(690, 366), Vector2(840, 420), Vector2(930, 392)]
const GAIN := 18.0  # pixels that the chosen side pushes the tear

var faction := GameData.FACTION_SEAL
## How far the tear goes to each side.
var pushes := {GameData.FACTION_SEAL: GAIN, GameData.FACTION_VEIL: -GAIN}
var _push := NAN
var _time := 0.0


func _init() -> void:
	name = "Sky"
	mouse_filter = Control.MOUSE_FILTER_IGNORE


func _process(delta: float) -> void:
	_time += delta
	_push = pushes[faction] if is_nan(_push) else lerpf(_push, pushes[faction], 1.0 - exp(-7.0 * delta))
	queue_redraw()


func _draw() -> void:
	if is_nan(_push):
		_push = pushes[faction]
	draw_rect(Rect2(Vector2.ZERO, size), UiTheme.color("create_sky"))
	draw_set_transform((size / 2.0 - MIDDLE).round())
	var far := size + MIDDLE  # out of sight, whatever the size of the window
	var tear := Transform2D(0, Vector2(_push, 0)) * TEAR
	tear.insert(0, Vector2(tear[0].x, -far.y))
	tear.append(Vector2(tear[-1].x, far.y))
	var night := tear.duplicate()
	night.append_array([Vector2(far.x, far.y), Vector2(far.x, -far.y)])
	draw_colored_polygon(night, UiTheme.color("create_night"))
	for i in GULLS.size():
		if GULLS[i].x + 40.0 < MIDDLE.x + _push:  # each thing, only on its side
			_gull(GULLS[i] + Vector2(sin(_time * 0.35 + i * 1.7) * 9.0, sin(_time * 0.8 + i) * 3.0), 1.0 + 0.3 * sin(_time * 2.4 + i * 2.0))
	for i in SHARDS.size():
		if SHARDS[i].x - 20.0 < MIDDLE.x + _push:
			continue
		var at := SHARDS[i] + Vector2(0, sin(_time * 1.1 + i * 1.3) * 4.0)
		Ink.shape(self, [at + Vector2(-4, 0), at + Vector2(0, -9), at + Vector2(4, 0), at + Vector2(0, 9)], UiTheme.color("create_shard"))
	draw_polyline(tear, UiTheme.color("ink"), 13.0, true)
	draw_polyline(tear, UiTheme.color("create_tear"), 5.0, true)
	draw_set_transform(Vector2.ZERO)


## A bird far away: two arcs that open and close.
func _gull(at: Vector2, flap: float) -> void:
	var wings := PackedVector2Array()
	for i in 13:
		wings.append(at + Vector2(i * 28.0 / 12.0, -absf(sin(i * TAU / 12.0)) * 4.0 * flap))
	draw_polyline(wings, UiTheme.color("create_gull"), 3.0, true)
