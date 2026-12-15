extends Node
## Measures, frame by frame, how smooth the movement on screen is (Q5 of
## docs/proceso/criterio-de-calidad.md). Used by AutoPlayer. Never exported.
##
## It looks at what is drawn (the views' positions), not at what the game
## believes, so it would also notice a bad interpolation or a bad camera.

const HITCH_MS := 50.0  # a frame this long is a visible stop
const JUMP_FACTOR := 2.5  # times the distance expected in that frame
const JUMP_MIN_PIXELS := 6.0
const TELEPORT_TILES := 5.0  # further than this is a teleport, not a jerk

var frames := 0
var hitches := []  # [ms, what the player was doing]
var doing := ""  # set by AutoPlayer
var walking_frames := 0
## Frames in which we walk but our character is drawn in the same place.
var still_frames := 0
var backward_frames := 0
var own_jumps := 0
var others_jumps := 0
var _previous := {}  # guid -> pixels
var _last_usec := 0
var _last_corrections := 0
var corrections := 0


## After a pause that is not the game's (saving a capture, changing screen).
func forget() -> void:
	_previous.clear()
	_last_usec = 0


func sample(world: Node) -> void:
	var now := Time.get_ticks_usec()
	var positions := {}
	for guid in world.view.views:
		positions[guid] = world.view.views[guid].position
	if world.player.corrections > _last_corrections:
		corrections += world.player.corrections - _last_corrections
	_last_corrections = world.player.corrections
	if _last_usec > 0:
		var frame_ms := (now - _last_usec) / 1000.0
		frames += 1
		if frame_ms > HITCH_MS:
			hitches.append([snappedf(frame_ms, 0.1), doing])
		for guid in positions:
			if _previous.has(guid):
				_compare(world, guid, positions[guid] - _previous[guid], frame_ms / 1000.0)
	_previous = positions
	_last_usec = now


func _compare(world: Node, guid: int, moved: Vector2, seconds: float) -> void:
	var tile := float(TerrainData.TILE_PIXELS)
	if moved.length() > TELEPORT_TILES * tile:
		return
	var mine: bool = guid == world.my_guid
	var speed: float = world.player.speed * Movement.RUN_FACTOR if mine else float(world.view.views[guid].fields.get("speed", 4.0)) * 2.0
	var jumped := moved.length() > maxf(JUMP_MIN_PIXELS, speed * tile * seconds * JUMP_FACTOR)
	if not mine:
		others_jumps += int(jumped)
		return
	own_jumps += int(jumped)
	var wanted := Input.get_vector("move_left", "move_right", "move_up", "move_down")
	if wanted == Vector2.ZERO:
		return
	walking_frames += 1
	still_frames += int(moved == Vector2.ZERO)
	backward_frames += int(moved.dot(wanted) < -0.5)


func summary() -> Dictionary:
	hitches.sort_custom(func(a: Array, b: Array) -> bool: return a[0] > b[0])
	return {"frames": frames, "hitches_over_50ms": hitches.size(), "worst_hitches_ms": hitches.slice(0, 10),
		"walking_frames": walking_frames, "still_frames_while_walking": still_frames,
		"backward_frames": backward_frames, "own_jumps": own_jumps, "others_jumps": others_jumps,
		"server_corrections": corrections}
