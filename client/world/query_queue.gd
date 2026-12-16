class_name QueryQueue
extends RefCounted
## Questions to the server about templates (items, creatures), each entry
## once. The server answers at most 20 of each kind per second and says
## nothing about the rest, so the others wait here for their turn, and one
## without an answer is asked again.
##
## Its second starts with a question, when it reads it, and not when we send
## it: two groups a second apart can fall in the same one. Its answer proves
## that it has been read, so each question takes a place until a second after
## its answer. That way there are never more than 20 in any of its seconds.

const PER_SECOND := 20  # Items.QueryRateLimit
## A second, and a tick of the server: its clock only moves once per tick.
const PLACE_MSEC := 1050
const RETRY_MSEC := 1500

## func(entry: int): sends the question.
var ask: Callable
## func() -> int: msec, so the tests do not have to wait.
var clock: Callable = Time.get_ticks_msec
var _waiting: Array[int] = []
var _asked_at := {}  # entry -> msec
var _answered_at: Array[int] = []  # msec of the last answers


func _init(ask_server: Callable) -> void:
	ask = ask_server


func want(entry: int) -> void:
	if _asked_at.has(entry) or _waiting.has(entry):
		return
	_waiting.append(entry)
	poll()


func answered(entry: int) -> void:
	if _asked_at.erase(entry):
		_answered_at.append(clock.call())
	_waiting.erase(entry)


## Every frame: sends what can go out now.
func poll() -> void:
	var now: int = clock.call()
	while not _answered_at.is_empty() and now - _answered_at[0] >= PLACE_MSEC:
		_answered_at.pop_front()
	for entry in _asked_at.keys():
		if now - _asked_at[entry] >= RETRY_MSEC:
			_asked_at.erase(entry)
			_waiting.append(entry)
	while not _waiting.is_empty() and _asked_at.size() + _answered_at.size() < PER_SECOND:
		var entry: int = _waiting.pop_front()
		_asked_at[entry] = now
		ask.call(entry)
