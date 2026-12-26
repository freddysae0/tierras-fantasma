class_name ShipView
extends Node2D
## A ship between continents (17), seen from its side: the drawing of the login
## harbour (tools/art/gen_harbour.py) rocking on the water, with its wake. Its
## position is the middle of the deck, where the passengers stand.

const DRAWING := "res://assets/ui/menu/ship.svg"
const SPRITE_KEY := "vehicle/ship"
## Of the drawing, in its own pixels: the middle of the deck and the water line.
const DECK := Vector2(206, 292)
const WATER_LINE := 334.0
const ZOOM := 0.72
const TURN_SECONDS := 0.6
## What stands closer than this to the deck is on board, not in the water (tiles).
const ON_BOARD := Vector2(3.2, 0.9)

var facing := 2:  # as every unit: 1 west, 2 east
	set(value):
		if value == 1 or value == 2:
			facing = value
var moving := false
var _hull := Sprite2D.new()
var _turn := 1.0  # 1 looks east, -1 west
var _time := 0.0


func _ready() -> void:
	var drawing: Texture2D = load(DRAWING)
	_hull.texture = drawing
	_hull.centered = false
	_hull.region_enabled = true  # below the water line nothing is seen
	_hull.region_rect = Rect2(0, 0, drawing.get_width(), WATER_LINE)
	_hull.offset = -DECK
	_hull.scale = Vector2.ONE * ZOOM
	add_child(_hull)


func _process(delta: float) -> void:
	_time += delta
	_turn = move_toward(_turn, 1.0 if facing == 2 else -1.0, delta * 2.0 / TURN_SECONDS)
	_hull.scale.x = ZOOM * (_turn if absf(_turn) > 0.05 else 0.05)
	_hull.rotation = sin(_time * 1.1) * 0.012
	_hull.position.y = sin(_time * 1.7) * 1.2
	queue_redraw()


## Foam along the hull, and a wake behind it while it sails.
func _draw() -> void:
	var water := (WATER_LINE - DECK.y) * ZOOM
	var foam := Color(0.92, 0.97, 1.0, 0.55) * EntityView.light
	for i in 9:
		var x := lerpf(-108.0, 100.0, i / 8.0) * _turn
		var wide := 11.0 + 4.0 * sin(_time * 2.0 + i * 1.7)
		draw_line(Vector2(x - wide, water + sin(_time * 1.6 + i) * 1.5), Vector2(x + wide, water + sin(_time * 1.6 + i) * 1.5), foam, 2.0)
	if not moving:
		return
	for i in 6:
		var far := fmod(_time * 0.7 + i / 6.0, 1.0)
		var at := Vector2(-(112.0 + far * 90.0) * _turn, water + (1.0 if i % 2 == 0 else -1.0) * far * 12.0)
		draw_line(at - Vector2(12, 0), at + Vector2(12, 0), Color(foam, foam.a * (1.0 - far)), 2.0)


## Whether somebody at [param tiles] is on the deck of the ship at [param ship].
static func carries(ship: Vector2, tiles: Vector2) -> bool:
	var apart := (tiles - ship).abs()
	return apart.x <= ON_BOARD.x and apart.y <= ON_BOARD.y
