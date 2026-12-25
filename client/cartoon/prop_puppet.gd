class_name PropPuppet
extends SceneryPuppet
## The things of a village: barrels, tables, stalls, flags, graves, the pieces
## of a Breach… Its card (client/data/props_cartoon.json) says which shapes it
## is made of and where they go; PropShapes knows how to draw each shape.
##
## All the equal ones share their drawing. What moves (flames, water, cloth) has
## a few drawings, each at its own moment, so a row of torches does not burn at
## once; a drawing is worked out again only while somebody can see it.

const PROP_CARDS := "res://data/props_cartoon.json"
const MOMENTS := 3

static var _prop_cards := {}
static var _paint := {}  # name of a colour -> Color
static var _prop_drawings := {}  # "art:moment" -> Drawing
static var _drawn_at := {}  # the same -> when it was worked out, in milliseconds

var _shapes := PropShapes.new()
var _name := ""
var _moment := 0


static func prop_cards() -> Dictionary:
	if _prop_cards.is_empty():
		var read: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(PROP_CARDS))
		_paint = painted(read["paint"])
		_prop_cards = read["props"]
	return _prop_cards


static func has_card(art: String) -> bool:
	return prop_cards().has(art)


## [param art]: the field of that name in world_objects.json. [param place]:
## where it stands, in pixels of the world.
func setup(art: String, place := Vector2.ZERO) -> void:
	_card = prop_cards()[art]
	body_size = Vector2(_card["size"][0], _card["size"][1])
	_moment = posmod(hash(Vector2i(place.round())), MOMENTS) if moves() else 0
	_name = "%s:%d" % [art, _moment]
	if not _prop_drawings.has(_name):
		_prop_drawings[_name] = _draw_variant()
		_drawn_at[_name] = Time.get_ticks_msec()
	_drawing = _prop_drawings[_name]
	material = _drawing.plain
	_mesh = _drawing.mesh
	RenderingServer.canvas_item_set_custom_rect(get_canvas_item(), true, reach())
	queue_redraw()
	set_process(moves())


func _ready() -> void:
	set_process(moves())  # Godot turns it on by itself just before


func moves() -> bool:
	return _card.get("moves", false)


## Whoever sees it first when it is time draws it for all the equal ones.
func _process(_delta: float) -> void:
	if Time.get_ticks_msec() - _drawn_at[_name] >= 1000.0 / IDLE_FPS and _in_sight():
		refresh()


## Works out again how it is now.
func refresh() -> void:
	_drawn_at[_name] = Time.get_ticks_msec()
	pose()
	for shared: ShaderMaterial in [_drawing.plain, _drawing.in_world, _drawing.shadow]:
		_pen.show_on(shared)


## A bed or a fence that goes away from us has its near end below its position:
## its shadow starts there ("foot").
func _draw_variant() -> Drawing:
	var made := super()
	made.shadow.set_shader_parameter("body_at", Vector2(0, _foot()))
	return made


func cast_shadow_in(layer: Node, body: Node2D = self) -> void:
	super(layer, body)
	shadow.still = true
	shadow.position -= Vector2(0, _foot()) * body.scale


func _foot() -> float:
	return _card.get("foot", 0.0)


func build(pen: PuppetPen) -> void:
	var clock := Time.get_ticks_msec() / 1000.0 + _moment * 1.7
	if _card.has("contact"):
		var spot: Array = _card["contact"]
		pen.contact(Vector2(0, spot[2] if spot.size() > 2 else 0), Vector2(spot[0], spot[1]))
	_shapes.draw(pen, _card["parts"], _paint, clock)


## How high the flame, the lamp or the crystal is, in pixels.
func light_height() -> float:
	return _card.get("light_height", body_size.y * 0.6)
