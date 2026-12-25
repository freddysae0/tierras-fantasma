class_name WhaleIsland
extends Node2D
## San Borondón as the legend tells it: the island was a whale asleep, with
## its trees and its houses on its back. The origin is the middle of its
## waterline; the sea in front of it is drawn by whoever has it.

const BACK: PackedVector2Array = [Vector2(-158, 30), Vector2(-150, -4), Vector2(-122, -36), Vector2(-70, -60), Vector2(0, -70),
	Vector2(66, -64), Vector2(118, -46), Vector2(150, -20), Vector2(160, 8), Vector2(158, 30)]
const MEADOW: PackedVector2Array = [Vector2(-126, -34), Vector2(-112, -45), Vector2(-70, -62), Vector2(0, -73), Vector2(56, -67), Vector2(74, -58),
	Vector2(60, -46), Vector2(44, -54), Vector2(26, -44), Vector2(4, -55), Vector2(-20, -44), Vector2(-44, -52), Vector2(-68, -38), Vector2(-90, -44), Vector2(-108, -30)]
const TAIL: PackedVector2Array = [Vector2(0, 26), Vector2(-5, -8), Vector2(-28, -18), Vector2(-40, -38), Vector2(-18, -36), Vector2(-2, -24),
	Vector2(12, -38), Vector2(34, -42), Vector2(24, -20), Vector2(9, -8), Vector2(12, 26)]
const HOUSES: PackedVector2Array = [Vector2(28, -67), Vector2(-52, -62), Vector2(-84, -52), Vector2(50, -63)]
const TREES: PackedVector2Array = [Vector2(-104, -43), Vector2(-34, -67)]
const EYE := Vector2(116, -20)
const EYE_RADIUS := 10.0
const SPOUT := Vector2(92, -56)
const SPOUT_SECONDS := 1.6
const SPOUT_EVERY := 11.0
const CASTLE := Vector2(40, 44)

## How many houses it has, besides its castle.
var houses := 3
var asleep := false
## Where it looks, in the coordinates of the screen; INF: straight ahead.
var look_at_point := Vector2.INF
var _shut := 0.0
var _dive := 0.0
var _spout := 0.0
var _time := 0.0
var _castle := Ink.art("castle")


func _init() -> void:
	name = "Whale"
	texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS


func _ready() -> void:
	_shut = 1.0 if asleep else 0.0


## It goes under for a moment, as when something scares it.
func dive() -> void:
	var tween := create_tween().set_trans(Tween.TRANS_SINE)
	tween.tween_property(self, "_dive", 34.0, 0.22).set_ease(Tween.EASE_OUT)
	tween.tween_property(self, "_dive", 0.0, 0.9).set_ease(Tween.EASE_IN_OUT)


func spout() -> void:
	_spout = SPOUT_SECONDS


func _process(delta: float) -> void:
	var before := _time
	_time += delta
	_shut = move_toward(_shut, 1.0 if asleep else 0.0, delta * 6.0)
	_spout = maxf(_spout - delta, 0.0)
	if not asleep and fmod(_time, SPOUT_EVERY) < fmod(before, SPOUT_EVERY):
		spout()
	queue_redraw()


func _draw() -> void:
	var breath := sin(_time * (0.8 if asleep else 1.3)) * 2.5
	draw_set_transform(Vector2(-186, _dive * 0.5 + 6.0), sin(_time * 1.1) * 0.1)
	Ink.shape(self, TAIL, UiTheme.color("whale"), 3.0)
	draw_set_transform(Vector2(0, _dive - breath))
	_draw_spout()
	var back := _smooth(BACK)
	Ink.shape(self, back, UiTheme.color("whale"), 3.0)
	for i in 3:  # the folds of its throat
		draw_arc(Vector2(150, -30), 34.0 + i * 9.0, PI * 0.56, PI * 0.76, 12, Color(UiTheme.color("ink"), 0.35), 2.0, true)
	_draw_town()
	_draw_face()
	draw_set_transform(Vector2.ZERO)


func _draw_town() -> void:
	var ink := UiTheme.color("ink")
	for at in TREES:
		draw_line(at + Vector2(0, 4), at + Vector2(0, -12), ink, 5.0, true)
		draw_circle(at + Vector2(0, -20), 13.0, ink, true, -1.0, true)
		draw_circle(at + Vector2(0, -20), 10.5, UiTheme.color("create_grass_edge"), true, -1.0, true)
	if _castle != null:
		draw_texture_rect(_castle, Rect2(Vector2(-12, -109), CASTLE), false)
	for i in mini(houses, HOUSES.size()):
		var at := HOUSES[i]
		Ink.shape(self, [at + Vector2(-9, 4), at + Vector2(-9, -13), at + Vector2(9, -13), at + Vector2(9, 4)], UiTheme.color("vellum"))
		Ink.shape(self, [at + Vector2(-13, -12), at + Vector2(0, -26), at + Vector2(13, -12)], UiTheme.color("seal_wax" if i % 2 == 0 else "xp"))
		draw_rect(Rect2(at + Vector2(-3, -8), Vector2(6, 7)), ink if asleep else UiTheme.color("gold"))
	Ink.shape(self, MEADOW, UiTheme.color("create_grass"), 3.0)


func _draw_face() -> void:
	var ink := UiTheme.color("ink")
	draw_circle(EYE + Vector2(-16, 14), 6.0, Color(UiTheme.color("seal_wax"), 0.45), true, -1.0, true)
	draw_arc(Vector2(138, -12), 17.0, PI * 0.2, PI * 0.85, 14, ink, 3.0, true)
	if _shut > 0.85:
		draw_arc(EYE + Vector2(0, -4), EYE_RADIUS, PI * 0.12, PI * 0.88, 14, ink, 3.0, true)
		return
	var open := 1.0 - _shut
	var blink := 0.12 if fmod(_time, 4.3) < 0.13 else 1.0
	draw_set_transform_matrix(get_draw_offset() * Transform2D(0.0, Vector2(1, maxf(open * blink, 0.1)), 0.0, EYE))
	draw_circle(Vector2.ZERO, EYE_RADIUS + 2.5, ink, true, -1.0, true)
	draw_circle(Vector2.ZERO, EYE_RADIUS, Color.WHITE, true, -1.0, true)
	var gaze := Vector2(3, 0) if look_at_point == Vector2.INF else (to_local(look_at_point) - EYE).limit_length(4.5)
	draw_circle(gaze, 4.6, ink, true, -1.0, true)
	draw_circle(gaze + Vector2(-1.5, -1.5), 1.4, Color.WHITE, true, -1.0, true)


## The place where the body is being drawn: it breathes and it dives.
func get_draw_offset() -> Transform2D:
	return Transform2D(0.0, Vector2(0, _dive - sin(_time * (0.8 if asleep else 1.3)) * 2.5))


func _draw_spout() -> void:
	if _spout <= 0.0:
		return
	var done := 1.0 - _spout / SPOUT_SECONDS
	for i in 9:
		var part := done * 1.5 - i * 0.05
		if part <= 0.0 or part >= 1.0:
			continue
		var way := (i % 3 - 1) * 26.0
		var at := SPOUT + Vector2(way * part, -170.0 * part * (1.0 - part) * 1.5)
		draw_circle(at, 6.5 - i % 2, UiTheme.color("ink"), true, -1.0, true)
		draw_circle(at, 4.5 - i % 2, UiTheme.color("sea_foam"), true, -1.0, true)


static func _smooth(points: PackedVector2Array) -> PackedVector2Array:
	var out := PackedVector2Array([points[0]])
	for i in points.size() - 1:
		var before := points[maxi(i - 1, 0)]
		var after := points[mini(i + 2, points.size() - 1)]
		for step in range(1, 7):
			out.append(points[i].cubic_interpolate(points[i + 1], before, after, step / 6.0))
	return out
