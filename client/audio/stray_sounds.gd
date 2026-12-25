class_name StraySounds
extends RefCounted
## The loose life of a place: now and then a gull, an owl or a drop, around
## us and never on top. What each place has, by day and by night, and how
## often, is in data/ambience.json ("stray"); the number is its share.

var _sfx: SfxPlayer
var _wait := 0.0  # seconds until the next one


func _init(sfx: SfxPlayer) -> void:
	_sfx = sfx
	rest()


## Starts the wait again: nothing sounds as soon as we get to a place.
func rest() -> void:
	var every: Array = _rules()["every"]
	_wait = randf_range(every[0], every[1])


## now: what WorldAmbience.choose() receives.
func poll(delta: float, now: Dictionary, ear: Vector2) -> void:
	_wait -= delta
	if _wait > 0.0:
		return
	rest()
	var sound := pick(sounds_of(now))
	if sound != "":
		var distance: Array = _rules()["tiles"]
		_sfx.play(sound, ear + Vector2.from_angle(randf() * TAU) * randf_range(distance[0], distance[1]) * TerrainData.TILE_PIXELS)


## What can be heard there now: {sound: share}. Nothing in the middle of a
## boss, of a downpour or of death.
static func sounds_of(now: Dictionary) -> Dictionary:
	if now["boss"] or now["ghost"]:
		return {}
	if now["indoors"]:
		return AmbienceData.dungeon(now["dungeon_id"]).get("stray", {})
	var wet: bool = Weather.rules(now["weather"]["kind"]).get("splash", false)
	if wet and now["weather"]["strength"] > _rules()["rain_up_to"]:
		return {}
	return AmbienceData.zone(now["zone_id"]).get("stray", {}).get("night" if now["night"] else "day", {})


## One of them, at random; those with a bigger share, more often.
static func pick(shares: Dictionary) -> String:
	var left: float = randf() * shares.values().reduce(func(sum: float, share: float) -> float: return sum + share, 0.0)
	for sound: String in shares:
		left -= shares[sound]
		if left <= 0.0:
			return sound
	return ""


static func _rules() -> Dictionary:
	return AmbienceData.data()["stray"]
