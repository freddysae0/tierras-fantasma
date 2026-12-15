class_name QueryQueue
extends RefCounted
## Questions to the server about templates (items, creatures), each entry
## once. The server answers at most 20 per second of each kind and says
## nothing about the rest, so the questions are spread out, and one without
## an answer is asked again.

const PER_SECOND := 15
const RETRY_MSEC := 3000

## func(entry: int): sends the question.
var ask: Callable
var _waiting: Array[int] = []
var _asked_at := {}  # entry -> msec
var _sent: Array[int] = []  # msec of the questions of the last second


func _init(ask_server: Callable) -> void:
	ask = ask_server


func want(entry: int) -> void:
	if _asked_at.has(entry) or _waiting.has(entry):
		return
	_waiting.append(entry)
	poll()


func answered(entry: int) -> void:
	_asked_at.erase(entry)
	_waiting.erase(entry)


## Every frame: sends what can go out now.
func poll() -> void:
	var now := Time.get_ticks_msec()
	while not _sent.is_empty() and now - _sent[0] >= 1000:
		_sent.pop_front()
	for entry in _asked_at.keys():
		if now - _asked_at[entry] >= RETRY_MSEC:
			_asked_at.erase(entry)
			_waiting.append(entry)
	while not _waiting.is_empty() and _sent.size() < PER_SECOND:
		var entry: int = _waiting.pop_front()
		_asked_at[entry] = now
		_sent.append(now)
		ask.call(entry)
