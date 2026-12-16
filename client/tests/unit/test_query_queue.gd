extends GutTest
## S63: the server never drops a question about a template, and the names are
## all there in two seconds (calidad-del-juego.md).

const LIMIT := 20  # Items.QueryRateLimit: in a window that starts with a question
const TICK := 50  # msec between the ticks of the server

var queue: QueryQueue
var _now := 0
var _on_the_way: Array = []
var _answers: Array = []  # [msec when it arrives, entry]
var _window_start := -100000
var _window_count := 0
var _dropped := 0
var _known := {}  # entry -> msec


func before_each() -> void:
	queue = QueryQueue.new(func(entry: int) -> void: _on_the_way.append(entry))
	queue.clock = func() -> int: return _now
	_now = 100000
	_on_the_way.clear()
	_answers.clear()
	_window_start = -100000
	_window_count = 0
	_dropped = 0
	_known.clear()


## What ItemsSystem::handle_query does.
func _server_tick(answer_delay: int) -> void:
	for entry in _on_the_way:
		if _now - _window_start >= 1000 or _window_count == 0:
			_window_start = _now
			_window_count = 0
		_window_count += 1
		if _window_count > LIMIT:
			_dropped += 1
		else:
			_answers.append([_now + answer_delay, entry])
	_on_the_way.clear()


func _run(msec: int, tick_phase: int = 0, answer_delay: int = 1) -> void:
	var until := _now + msec
	while _now < until:
		_now += 7  # a frame
		for answer in _answers.duplicate():
			if answer[0] <= _now:
				_answers.erase(answer)
				_known[answer[1]] = _now
				queue.answered(answer[1])
		queue.poll()
		if (_now + tick_phase) % TICK < 7:
			_server_tick(answer_delay)


func test_31_unknown_items_are_known_in_2_seconds_and_none_is_dropped() -> void:
	for phase in range(0, TICK, 5):
		for before in [0, 4, 9]:  # asked a moment earlier (what we wear, the quest)
			for pause in [100, 600, 950]:
				before_each()
				for i in before:
					queue.want(1 + i)
				_run(pause, phase)
				var start := _now
				for i in 31:
					queue.want(100 + i)
				_run(2000, phase)
				assert_eq(_dropped, 0, "phase %d, %d asked %d ms before" % [phase, before, pause])
				assert_eq(_known.size(), before + 31, "phase %d, %d asked %d ms before: all in 2 s" % [phase, before, pause])
				assert_lt(_known.values().max() - start, 2000)


func test_a_slow_server_drops_none_either() -> void:
	for delay in [1, 200, 700]:
		before_each()
		for i in 70:
			queue.want(100 + i)
		_run(12000, 0, delay)
		assert_eq(_dropped, 0, "answers after %d ms" % delay)
		assert_eq(_known.size(), 70)


func test_a_lost_question_is_asked_again_soon() -> void:
	queue.want(5)
	_on_the_way.clear()  # nobody will answer it
	_run(2000)
	assert_has(_known, 5)


func test_each_entry_is_asked_once() -> void:
	for i in 3:
		queue.want(5)
	assert_eq(_on_the_way, [5])
