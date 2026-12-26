class_name LoopLayers
extends Node
## The background of a place: several loops at once (wind, rain, a city), each
## with its volume. They come and go little by little. Also the things that
## sound where they are: fires, forges, fountains.

const BUS := &"Ambience"
const MAX_PLACES := 5
const PLACE_TILES := 9.0  # how far away they are heard

var wait_for_files := false
var _wanted := {}  # name -> 0 to 1
var _layers := {}  # name -> AudioStreamPlayer, with its level in a meta
var _places := {}  # Vector2 -> AudioStreamPlayer2D


func _init() -> void:
	name = "LoopLayers"


func want(levels: Dictionary) -> void:
	_wanted = levels


## What sounds, and how much.
func levels() -> Dictionary:
	var heard := {}
	for layer in _layers:
		heard[layer] = _layers[layer].get_meta("level")
	return heard


## [param places]: [[sound, position in pixels]…], the nearest first.
func want_places(places: Array) -> void:
	var keep := {}
	for place in places.slice(0, MAX_PLACES):
		keep[place[1]] = true
		if _places.has(place[1]):
			continue
		var stream := SoundBank.stream("place/" + place[0], wait_for_files)
		if stream == null:
			continue
		var node := AudioStreamPlayer2D.new()
		node.bus = BUS
		node.stream = stream
		node.max_distance = PLACE_TILES * TerrainData.TILE_PIXELS
		node.attenuation = 1.8
		node.volume_db = -4.0
		add_child(node)
		node.global_position = place[1]
		node.play(randf() * stream.get_length())  # two fires do not crackle together
		_places[place[1]] = node
	for at in _places.keys():
		if not keep.has(at):
			_places[at].queue_free()
			_places.erase(at)


func place_count() -> int:
	return _places.size()


func stop_now() -> void:
	_wanted = {}
	want_places([])
	for layer in _layers:
		_layers[layer].queue_free()
	_layers.clear()


func _process(delta: float) -> void:
	for layer in _wanted:
		if _wanted[layer] > 0.0 and not _layers.has(layer):
			_add(layer)
	var step := delta / float(AmbienceData.data()["ambience_fade"])
	for layer in _layers.keys():
		var node: AudioStreamPlayer = _layers[layer]
		var level := move_toward(node.get_meta("level"), _wanted.get(layer, 0.0), step)
		node.set_meta("level", level)
		node.volume_db = linear_to_db(maxf(level, 0.001)) + float(AmbienceData.data()["ambience_db"])
		if level <= 0.0 and _wanted.get(layer, 0.0) <= 0.0:
			node.queue_free()
			_layers.erase(layer)


func _add(layer: String) -> void:
	var stream := SoundBank.stream("ambience/" + layer, wait_for_files)
	if stream == null:
		return
	var node := AudioStreamPlayer.new()
	node.bus = BUS
	node.stream = stream
	node.volume_db = -60.0
	node.set_meta("level", 0.0)
	add_child(node)
	node.play(randf() * stream.get_length())
	_layers[layer] = node
