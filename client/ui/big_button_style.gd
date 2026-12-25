class_name BigButtonStyle
extends StyleBox
## The box of a BigButton: a thick outline, a darker lower lip and the hard
## shadow it drops. Pressed, it goes down over its shadow.

const RADIUS := 15.0
const BORDER := 2.5
const LIP := 5.0
const DROP := 4.0

var _ink: StyleBoxFlat
var _lip: StyleBoxFlat
var _face: StyleBoxFlat
var _sunk := 0.0
var _drop := DROP


## [param sunk]: from 0 (up) to 1 (all the way down). [param flat]: with
## neither lip nor shadow, as something that cannot be pressed.
func _init(fill: Color, outline: Color, sunk := 0.0, flat := false) -> void:
	_ink = Ink.style(outline, RADIUS)
	_lip = Ink.style(fill if flat else fill.lerp(UiTheme.color("ink"), 0.3), RADIUS - BORDER)
	_face = Ink.style(fill, RADIUS - BORDER)
	_sunk = sunk
	_drop = 0.0 if flat else DROP
	content_margin_left = 12
	content_margin_right = 12
	content_margin_top = 2.0 + sunk * DROP
	content_margin_bottom = 2.0 + LIP + (1.0 - sunk) * DROP


## The shadow is inside the button, so it never falls on its neighbour.
func _draw(canvas: RID, rect: Rect2) -> void:
	var face := Rect2(rect.position + Vector2(0, _sunk * _drop), rect.size - Vector2(0, DROP))
	if _drop > 0.0:
		Ink.style(UiTheme.color("ink"), RADIUS).draw(canvas, Rect2(rect.position + Vector2(0, DROP), face.size))
	_ink.draw(canvas, face)
	_lip.draw(canvas, face.grow(-BORDER))
	_face.draw(canvas, face.grow(-BORDER).grow_side(SIDE_BOTTOM, -LIP if _drop > 0.0 else 0.0))
