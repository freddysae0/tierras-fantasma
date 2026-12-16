extends GutTest
## S62: coming back to life does not move our character: the server says where
## it was before the inputs it still has waiting (calidad-del-juego.md).

const WorldSession := preload("res://tests/support/world_session.gd")
const FRAME := 1.0 / 60.0
const EAST := 3

var session: RefCounted
var screen: Node
var _server := Vector2.ZERO
var _queue: Array = []  # inputs the server has not applied yet
var _answers: Array = []  # on their way to us


func before_each() -> void:
	session = WorldSession.new(self)
	screen = await session.start()
	screen.set_process(false)  # the frames are ours
	_server = screen.player.position
	_queue.clear()
	_answers.clear()
	screen.player.send = func(_op: int, f: Dictionary, _ch: int) -> void: _queue.append(f)


func after_each() -> void:
	session.stop()


func _become_a_ghost() -> void:
	session.receive(Opcodes.SMSG_DEATH_RELEASE_LOC, {"map_id": screen.view.map_id, "x": _server.x, "y": _server.y})


## What the server does in a tick (s21_movement): applies one input and answers.
func _server_tick() -> void:
	for f in _answers:
		screen.player.acknowledge(f[0], f[1], f[2])
	_answers.clear()
	if not _queue.is_empty():
		var f: Dictionary = _queue.pop_front()
		_server = Movement.step(_server, f["direction"], 4.0, screen.view.is_walkable)
		_answers.append([f["sequence"], _server, 4.0])


## Frames with [param direction] pressed; returns how much each one moved us, in pixels.
func _frames(count: int, direction: int) -> Array[Vector2]:
	var moved: Array[Vector2] = []
	for i in count:
		if i % 3 == 2:
			_server_tick()
		var before: Vector2 = screen.player.drawn_position()
		screen.player.advance(FRAME, func() -> int: return direction)
		moved.append((screen.player.drawn_position() - before) * 32.0)
	return moved


## DeathService::revive: where the server has us now, with the queue untouched.
func _come_back(at: Vector2) -> void:
	for f in _answers:  # they left before this message
		screen.player.acknowledge(f[0], f[1], f[2])
	_answers.clear()
	session.receive(Opcodes.SMSG_RESURRECTED, {"map_id": screen.view.map_id, "x": at.x, "y": at.y, "health": 50, "power": 0,
		"source": Opcodes.ResurrectSource.RESURRECT_CORPSE})


func _worst(moved: Array[Vector2]) -> float:
	return moved.map(func(m: Vector2) -> float: return m.length()).max()


func test_reclaiming_the_corpse_while_walking_or_just_stopped_is_not_a_jump() -> void:
	var normal := 4.0 * 32.0 * FRAME
	for still_walking in [true, false]:
		_become_a_ghost()
		_frames(20, EAST)
		assert_gt(_queue.size(), 0, "there are inputs waiting in the server")
		assert_gt(screen.player.position.x, _server.x, "so the server is behind us")
		var before: Vector2 = screen.player.drawn_position()
		_come_back(_server)
		assert_almost_eq((screen.player.drawn_position() - before).length() * 32.0, 0.0, 0.1, "drawn in the same place")
		var after := _frames(30, EAST if still_walking else 0)
		assert_lt(_worst(after), normal * 1.5, "walking: %s" % still_walking)
		for m in after:
			assert_gte(m.x, -0.01, "never backwards")
		_frames(12, 0)
		assert_almost_eq(screen.player.position.distance_to(_server), 0.0, 0.001, "the server is the one that decides")


func test_the_server_position_wins_without_a_visible_jump() -> void:
	_become_a_ghost()
	_frames(12, 0)
	var at := _server + Vector2(0.4, 0.0)
	var before: Vector2 = screen.player.drawn_position()
	_server = at
	_come_back(at)
	assert_eq(screen.player.position, at)
	assert_lt((screen.player.drawn_position() - before).length() * 32.0, 0.1)
	assert_lt(_worst(_frames(60, 0)), 4.0)
	assert_lt(screen.player.drawn_position().distance_to(at) * 32.0, 0.1)


func test_a_far_resurrection_is_shown_at_once() -> void:
	_become_a_ghost()
	_frames(12, 0)
	_come_back(_server + Vector2(20, 5))
	assert_eq(screen.player.position, _server + Vector2(20, 5))
	assert_eq(screen.player.drawn_position(), screen.player.position)


## A corpse does not move: what was pressed then was refused and nobody will
## answer it (resurrected by another player, without releasing the spirit).
func test_what_was_pressed_while_dead_does_not_count() -> void:
	_frames(20, EAST)
	while _answers.size() > 0:
		var last: Array = _answers.pop_back()
		_answers.clear()
		screen.player.acknowledge(last[0], last[1], last[2])
	_queue.clear()  # it died before: refused
	session.receive(Opcodes.SMSG_PLAYER_DIED, {"killer_guid": 0, "killer_type": 0, "durability_lost_pct": 0, "auto_release_in_ms": 360000})
	assert_gt(screen.player.pending.size(), 0)
	_come_back(_server)
	assert_eq(screen.player.position, _server)
	assert_eq(screen.player.pending.size(), 0)
