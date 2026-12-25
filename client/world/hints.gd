class_name Hints
extends RefCounted
## Short hints for who has just arrived: how to move, attack, talk and loot.
## Each one comes out the first time it is of use, goes away as soon as the
## player does it, and never comes back. They can be turned off.

signal changed

## In order: if two are of use, the first one goes first.
const ALL: Array[String] = ["move", "talk", "attack", "loot"]
const MOVED_TILES := 2.0

## The one on screen, "" if none.
var current := ""
var _useful := {}
var _started_at := Vector2.INF


static func enabled() -> bool:
	return Settings.get_value("ui", "hints")


static func seen() -> PackedStringArray:
	return String(Settings.get_value("ui", "hints_seen")).split(",", false)


## Something the hint is about is possible now, or no longer.
func offer(hint: String, on: bool) -> void:
	if _useful.get(hint, false) != on:
		_useful[hint] = on
		_choose()


## The player has done it: it does not have to be told any more.
func done(hint: String) -> void:
	if hint in seen():
		return
	var all := seen()
	all.append(hint)
	Settings.set_value("ui", "hints_seen", ",".join(all))
	_save()
	Log.info("hint.done", {"hint": hint})
	_choose()


func turn_off() -> void:
	Settings.set_value("ui", "hints", false)
	_save()
	_choose()


## Where our character is, every frame: walking a little is knowing how to.
func at(position: Vector2) -> void:
	if _started_at == Vector2.INF:
		_started_at = position
		offer("move", true)
	elif current == "move" and position.distance_to(_started_at) >= MOVED_TILES:
		done("move")


func refresh() -> void:
	_choose()


func _choose() -> void:
	var next := ""
	if enabled():
		for hint in ALL:
			if _useful.get(hint, false) and not hint in seen():
				next = hint
				break
	if next != current:
		current = next
		changed.emit()


## The simulated server is for tests: it does not touch the player's options.
static func _save() -> void:
	if not Game.args.use_mock:
		Settings.save()
