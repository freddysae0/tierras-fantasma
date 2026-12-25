class_name MusicDirector
extends Node
## The music: one piece at a time, with a crossfade between two and some
## minutes of silence now and then, so it does not get tiring. It is told what
## fits the moment with want(); how many times each piece plays and how long
## the silence is are in data/ambience.json ("pieces").

signal piece_changed(piece: String)

const BUS := &"Music"
const SILENT_DB := -60.0

## The piece that sounds, "" in the silences.
var current := ""
## Seconds of silence left.
var silence := 0.0
## Waits for the file instead of asking for it to another thread (tests).
var wait_for_files := false

var _wanted: Array = []
var _urgent := false
var _settling := 0.0  # how long we have wanted something else
var _turn := 0  # which of the wanted pieces comes next
var _once := ""  # a piece that interrupts and is not repeated
var _next := ""  # chosen, its file is being read
var _left := 0.0  # seconds of the current piece until it goes; INF, no end
var _players: Array[AudioStreamPlayer] = [AudioStreamPlayer.new(), AudioStreamPlayer.new()]
var _levels := [0.0, 0.0]  # 0 to 1
var _active := 0
var _fade := 3.0


func _init() -> void:
	name = "MusicDirector"
	for p in _players:
		p.bus = BUS
		p.volume_db = SILENT_DB
		add_child(p)


static func rules(piece: String) -> Dictionary:
	var pieces: Dictionary = AmbienceData.data()["pieces"]
	var found: Dictionary = pieces["default"].duplicate()
	found.merge(pieces.get(piece, {}), true)
	return found


## What fits now: pieces that take turns; none, silence. Changing waits a few
## seconds, in case we are walking along a border; [param urgent], it does not.
func want(pieces: Array, urgent: bool = false) -> void:
	if pieces == _wanted:
		_urgent = _urgent or urgent
		return
	_wanted = pieces.duplicate()
	_urgent = urgent
	if urgent:
		_once = ""  # another boss does not wait for the victory to end
	_settling = 0.0
	_turn = 0


## A piece for a moment (a victory): now and only once. Then, what fits.
func play_once(piece: String) -> void:
	_once = piece
	_start(piece)


func stop_now() -> void:
	_wanted = []
	_once = ""
	_next = ""
	current = ""
	for i in 2:
		_levels[i] = 0.0
		_players[i].stop()


## 0 to 1, of the piece that sounds now.
func level() -> float:
	return _levels[_active]


func _process(delta: float) -> void:
	if _next != "":
		_start(_next)
	_fade_players(delta)
	if _once != "":
		_left -= delta
		if _left <= _fade:
			_once = ""
			_rest()
		return
	if current != "" and not _wanted.has(current) or current == "" and _next == "" and _urgent:
		_settling += delta
		if _urgent or _settling >= float(AmbienceData.data()["settle_seconds"]):
			_urgent = false
			_settling = 0.0
			if _wanted.is_empty():
				_go_silent()
			else:
				_play_next()
		return
	_settling = 0.0
	if current == "":
		silence -= delta
		if silence <= 0.0 and _next == "" and not _wanted.is_empty():
			_play_next()
	else:
		_left -= delta
		if _left <= _fade:
			_rest()


func _play_next() -> void:
	var piece: String = _wanted[_turn % _wanted.size()]
	_turn += 1
	_start(piece)


## Lets the piece end and rests for a while.
func _rest() -> void:
	var gap: Array = rules(current)["gap"]
	_go_silent()
	silence = randf_range(gap[0], gap[1])


func _go_silent() -> void:
	current = ""
	_next = ""
	silence = 0.0
	piece_changed.emit("")


func _start(piece: String) -> void:
	var stream := SoundBank.stream("music/" + piece, wait_for_files)
	if stream == null:
		_next = piece if not SoundBank.missing.has("music/" + piece) else ""
		return
	_next = ""
	var how := rules(piece)
	current = piece
	silence = 0.0
	_fade = how["fade"]
	_left = INF if int(how["plays"]) == 0 else SoundBank.seconds("music/" + piece) * int(how["plays"])
	_active = 1 - _active
	_levels[_active] = 0.0
	_players[_active].stream = stream
	_players[_active].set_meta("volume_db", float(how["volume_db"]))
	_players[_active].volume_db = SILENT_DB
	_players[_active].play()
	piece_changed.emit(piece)


## One goes up while the other goes down; the ear hears the same loudness.
func _fade_players(delta: float) -> void:
	for i in 2:
		var goal := 1.0 if i == _active and current != "" else 0.0
		_levels[i] = move_toward(_levels[i], goal, delta / maxf(_fade, 0.01))
		if not _players[i].playing:
			continue
		if _levels[i] <= 0.0 and goal == 0.0:
			_players[i].stop()
		else:
			_players[i].volume_db = maxf(SILENT_DB, linear_to_db(sin(_levels[i] * PI / 2.0)) + _players[i].get_meta("volume_db", 0.0))
