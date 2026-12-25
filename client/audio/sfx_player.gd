class_name SfxPlayer
extends Node
## Plays the short sounds. In the world they have a place: they get quieter
## with the distance and go to the left or to the right. There is a limited
## number of voices; when all are taken, the least important one is cut off.
## What each sound is like is in data/sounds.json (SoundBank.definition).

const NOWHERE := Vector2(INF, INF)
const BUS := &"SFX"

## The middle of what we hear, in pixels of the world (the camera).
var listener := Vector2.ZERO
var world_voices: Array[Voice] = []
var interface_voices: Array[Voice] = []
## A clock of its own, so the tests do not have to wait.
var now: Callable = func() -> float: return Time.get_ticks_msec() / 1000.0
## Waits for a sound that has not been read yet, instead of skipping it.
var wait_for_files := false

var _last_time := {}  # name -> second it was last played
var _last_take := {}
var _next_id := 1


class Voice extends RefCounted:
	var node: Node  # AudioStreamPlayer or AudioStreamPlayer2D: same properties
	var sound := ""
	var id := 0
	var priority := 0
	var started := 0.0
	var ends_at := 0.0

	func is_free(time: float) -> bool:
		return time >= ends_at


func _init() -> void:
	name = "SfxPlayer"
	for i in int(SoundBank.rules()["world_voices"]):
		var node := AudioStreamPlayer2D.new()
		node.panning_strength = 0.7
		world_voices.append(_voice(node))
	for i in int(SoundBank.rules()["interface_voices"]):
		interface_voices.append(_voice(AudioStreamPlayer.new()))


func _voice(node: Node) -> Voice:
	node.bus = BUS
	add_child(node)
	var v := Voice.new()
	v.node = node
	return v


## Plays a sound; at a point of the world (pixels) or, without it, as part of
## the interface. Returns a number for stop(), or 0 if it is not going to be heard.
func play(sound: String, at: Vector2 = NOWHERE, extra_db: float = 0.0, pitch: float = 1.0, extra_priority: int = 0) -> int:
	var takes := SoundBank.takes(sound)
	if takes.is_empty():
		return 0
	var how := SoundBank.definition(sound)
	var time: float = now.call()
	var in_world := at != NOWHERE
	var reach: float = how["range"] * TerrainData.TILE_PIXELS
	if in_world and at.distance_to(listener) >= reach:
		return 0
	if time - _last_time.get(sound, -INF) < how["every_ms"] / 1000.0:
		return 0
	var pool := world_voices if in_world else interface_voices
	if pool.filter(func(v: Voice) -> bool: return v.sound == sound and not v.is_free(time)).size() >= int(how["max"]):
		return 0
	var priority := int(how["priority"]) + extra_priority
	var voice := _choose_voice(pool, priority, time)
	if voice == null:
		return 0
	var take := _choose_take(sound, takes)
	var stream := SoundBank.stream(take, wait_for_files)
	if stream == null:
		return 0
	_last_time[sound] = time
	voice.sound = sound
	voice.id = _next_id
	voice.priority = priority
	voice.started = time
	_next_id += 1
	var real_pitch := pitch * (1.0 + randf_range(-1.0, 1.0) * float(how["pitch"]))
	voice.ends_at = time + SoundBank.seconds(take) / real_pitch
	voice.node.stream = stream
	voice.node.pitch_scale = real_pitch
	voice.node.volume_db = how["volume_db"] + extra_db
	if in_world:
		var node := voice.node as AudioStreamPlayer2D
		node.global_position = at
		node.max_distance = reach
		node.attenuation = 1.6
	voice.node.play()
	return voice.id


## Cuts a sound short (a spell that is interrupted).
func stop(id: int) -> void:
	for v in world_voices + interface_voices:
		if v.id == id and id != 0:
			_silence(v)


func stop_all() -> void:
	for v in world_voices + interface_voices:
		_silence(v)


func _silence(v: Voice) -> void:
	v.node.stop()
	v.ends_at = 0.0
	v.id = 0


func playing(sound: String = "") -> int:
	var time: float = now.call()
	return (world_voices + interface_voices).filter(func(v: Voice) -> bool:
		return not v.is_free(time) and (sound == "" or v.sound == sound)).size()


## A free voice or, if there is none, the least important one and, of those,
## the oldest. Null if all of them matter more.
func _choose_voice(pool: Array[Voice], priority: int, time: float) -> Voice:
	var worst: Voice = null
	for v in pool:
		if v.is_free(time):
			return v
		if worst == null or v.priority < worst.priority or (v.priority == worst.priority and v.started < worst.started):
			worst = v
	return worst if worst != null and worst.priority <= priority else null


## Any take but the last one.
func _choose_take(sound: String, takes: Array) -> String:
	var i := randi() % takes.size()
	if takes.size() > 1 and i == _last_take.get(sound, -1):
		i = (i + 1) % takes.size()
	_last_take[sound] = i
	return takes[i]
