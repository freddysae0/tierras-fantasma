extends GutTest
## Slows, sprints and roots: the client predicts with the speed the server says
## in SMSG_MOVE_ACK (21), so they do not jerk (05 and 06 change it).

const FAST := 6.0
const EAST := 3

var player: LocalPlayer
var server_position := Vector2(10, 10)
var server_speed := 4.0


func before_each() -> void:
	server_position = Vector2(10, 10)
	server_speed = 4.0
	player = LocalPlayer.new(server_position, server_speed)


## One tick of both: the client predicts, the server applies the input and answers.
func _tick() -> void:
	player.tick(EAST)
	server_position = Movement.step(server_position, EAST, server_speed, player.is_walkable)
	player.acknowledge(player.sequence, server_position, server_speed)


func _ticks(count: int) -> void:
	for i in count:
		_tick()


func test_after_the_first_answer_a_new_speed_needs_no_corrections() -> void:
	for speed in [2.0, FAST, 0.4, 4.0]:  # slowed, sprinting, almost stopped, back to normal
		server_speed = speed
		_tick()  # this one was predicted with the old speed
		var before := player.corrections
		_ticks(10)
		assert_eq(player.corrections, before, "speed %.1f" % speed)
		assert_almost_eq(player.speed, speed, 0.0001)


func test_a_root_stops_the_prediction_and_it_starts_again_after() -> void:
	_ticks(3)
	server_speed = 0.0
	_tick()
	var before := player.corrections
	_ticks(10)
	assert_eq(player.corrections, before, "it does not push against the root")
	assert_almost_eq(player.position.x, server_position.x, 0.0001)
	server_speed = 4.0
	_tick()
	before = player.corrections
	_ticks(10)
	assert_eq(player.corrections, before)
	assert_almost_eq(player.position.x, server_position.x, 0.0001)
