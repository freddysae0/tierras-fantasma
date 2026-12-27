class_name Attention
extends RefCounted
## Tells everybody in the world what is worth looking at near them: who speaks,
## who comes closer, who moves by; and our own character, its target. It only
## moves eyes: nothing of this comes from the server nor goes to it.
##
## In a crowd nobody is compared with everybody: those worth looking at are
## sorted into squares, each one looks for them in the squares around it, and a
## whole round is shared out among many frames.

## Tiles from where something is noticed.
const REACH := 6.0
## How long a round takes, in seconds. What was seen is kept a bit longer: who
## has just stopped is still looked at.
const ROUND := 0.3
const KEPT := 1.6
const SPEAKING := 4.0  # seconds that who has spoken is looked at
const MOST_IN_A_SQUARE := 6
## Speaking and coming closer count as being so many tiles nearer.
const SPEAKS := 20.0
const COMES := 3.0

## How many have been compared in this frame, to watch over what it costs.
var compared := 0
var _clock := INF
var _queue: Array = []  # guids that have not looked yet in this round
var _per_second := 0.0
var _due := 0.0
var _squares := {}  # Vector2i -> guids worth looking at, first those who speak
var _speaking := {}  # guid -> seconds left


## Somebody has said something out loud.
func speaks(guid: int) -> void:
	_speaking[guid] = SPEAKING


## [param views]: guid -> EntityView. [param target_guid]: our target, or 0.
func advance(delta: float, views: Dictionary, target_guid: int) -> void:
	compared = 0
	for guid: int in _speaking.keys():
		_speaking[guid] -= delta
		if _speaking[guid] <= 0.0:
			_speaking.erase(guid)
	_clock += delta
	if _queue.is_empty() and _clock >= ROUND:
		_start_round(views)
	_due += _per_second * delta
	while _due >= 1.0 and not _queue.is_empty():
		_due -= 1.0
		var viewer: EntityView = views.get(_queue.pop_back())
		if viewer != null and viewer.has_face():
			_look_around(viewer, views, target_guid)


func _start_round(views: Dictionary) -> void:
	_clock = 0.0
	_due = 0.0
	_queue = views.keys()
	_per_second = _queue.size() / ROUND
	_squares.clear()
	for guid: int in views:
		var view: EntityView = views[guid]
		if not view.has_face() or not (_speaking.has(guid) or view.puppet().moving):
			continue
		var others: Array = _squares.get_or_add(_square(view.tile_position()), [])
		if _speaking.has(guid):
			others.push_front(guid)
			if others.size() > MOST_IN_A_SQUARE:
				others.pop_back()
		elif others.size() < MOST_IN_A_SQUARE:
			others.append(guid)


static func _square(tiles: Vector2) -> Vector2i:
	return Vector2i((tiles / REACH).floor())


func _look_around(viewer: EntityView, views: Dictionary, target_guid: int) -> void:
	var best: EntityView = views.get(target_guid) if viewer.is_local else null
	if best == null or best == viewer:
		best = _most_striking(viewer, views)
	if best != null:
		_watch(viewer, best)


func _most_striking(viewer: EntityView, views: Dictionary) -> EntityView:
	var here := viewer.tile_position()
	var middle := _square(here)
	var best: EntityView = null
	var least := INF
	for i in 9:
		for guid: int in _squares.get(middle + Vector2i(i % 3 - 1, i / 3 - 1), []):
			var other: EntityView = views.get(guid)
			if other == null or other == viewer:
				continue
			compared += 1
			var way := other.tile_position() - here
			var far := way.length()
			if far > REACH:
				continue
			if _speaking.has(guid):
				far -= SPEAKS
			elif other.puppet().travel.dot(way) < 0.0:
				far -= COMES
			if far < least:
				least = far
				best = other
	return best


## Up at who is taller, down at who is shorter.
static func _watch(viewer: EntityView, other: EntityView) -> void:
	var way := (other.tile_position() - viewer.tile_position()) * TerrainData.TILE_PIXELS
	var higher := other.puppet().body_size.y - viewer.puppet().body_size.y
	viewer.puppet().gaze.watch(way, higher / maxf(way.length(), 1.0), KEPT)
