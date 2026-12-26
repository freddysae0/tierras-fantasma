class_name PacedRequest
extends RefCounted
## A request that the server only takes every so often (the guild roster, a
## leaderboard, the privacy…). It goes out at once if it can; if not, the last
## one asked for goes out as soon as the server will listen.

## The clock of the server and ours are not the same, and the network shakes.
const MARGIN_MS := 300

var _interval_ms := 0
var _sent_at := -1
var _next := Callable()


func _init(interval_ms: int) -> void:
	_interval_ms = interval_ms


## [param send] sends the message.
func ask(send: Callable) -> void:
	var wait := wait_ms()
	if wait <= 0:
		_sent_at = Time.get_ticks_msec()
		send.call()
		return
	var already_waiting := waiting()
	_next = send
	if not already_waiting:
		(Engine.get_main_loop() as SceneTree).create_timer(wait / 1000.0, true, false, true).timeout.connect(_on_time)


## Something asked for has not gone out yet.
func waiting() -> bool:
	return _next.is_valid()


func wait_ms() -> int:
	return 0 if _sent_at < 0 else maxi(0, _sent_at + _interval_ms + MARGIN_MS - Time.get_ticks_msec())


## The server has counted one that we did not ask for.
func restart() -> void:
	_sent_at = Time.get_ticks_msec()


## Calls back when another one can go out. The timers of the engine count
## frames and can ring a little early: then it waits for what is left.
func when_free(call_back: Callable) -> void:
	(Engine.get_main_loop() as SceneTree).create_timer(wait_ms() / 1000.0, true, false, true).timeout.connect(func() -> void:
		if not call_back.is_valid():
			return
		if wait_ms() > 0:
			when_free(call_back)
		else:
			call_back.call())


func cancel() -> void:
	_next = Callable()


func _on_time() -> void:
	if not waiting():
		return
	var send := _next
	_next = Callable()
	ask(send)
