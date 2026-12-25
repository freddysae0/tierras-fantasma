class_name BellView
extends Control
## The bell of the Breaches: it sleeps while there is a long time to go, opens
## an eye at half an hour, wakes up at five minutes and shouts when it rings.

enum Mood { SLEEP, PEEK, AWAKE, RING }

const PEEK_SECONDS := 30 * 60
const AWAKE_SECONDS := 5 * 60
const ART: Array[String] = ["bell_sleep", "bell_peek", "bell_awake", "bell_ring"]
## How far (radians) and how fast it swings in each mood.
const SWING: Array[float] = [0.05, 0.05, 0.09, 0.22]
const SPEED: Array[float] = [2.0, 2.0, 5.0, 16.0]

var mood := Mood.SLEEP:
	set(value):
		mood = value
		_picture.texture = Ink.art(ART[mood])
var _picture := TextureRect.new()
var _time := 0.0


static func mood_for(seconds: int, ringing: bool) -> Mood:
	if ringing:
		return Mood.RING
	if seconds <= AWAKE_SECONDS:
		return Mood.AWAKE
	return Mood.PEEK if seconds <= PEEK_SECONDS else Mood.SLEEP


func _init() -> void:
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	_picture.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_picture.texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS
	_picture.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	_picture.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	mood = Mood.SLEEP


func _ready() -> void:
	_picture.size = size
	_picture.pivot_offset = Vector2(size.x / 2.0, 6.0)  # it hangs
	add_child(_picture)


func _process(delta: float) -> void:
	_time += delta * SPEED[mood]
	_picture.rotation = sin(_time) * SWING[mood]
