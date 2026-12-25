extends RefCounted
## Opens the real world screen against the simulated server, for the tests
## that check what the player sees. Use start() and, at the end, stop().

const WORLD := "res://screens/world/world_screen.tscn"
const MockServer := preload("res://dev/mock_server.gd")
## The time of the simulated server in the tests: two hours before a bell.
const NOW := 1797328800  # 2026-12-15 10:00 UTC

var test: GutTest
var screen: Node
var _had_mock := false


func _init(owner_test: GutTest) -> void:
	test = owner_test


## The world screen with our character (guid 1, "Peña") and what surrounds it.
func start() -> Node:
	_had_mock = Game.args.use_mock
	Game.args.use_mock = true
	Game.mock_server = MockServer.new()  # a fresh world for each test
	Game.mock_server.clock = func() -> int: return NOW
	Game.open_world().connect_to("127.0.0.1", 7410)
	Game.world.poll()
	Game.world.conn["account"] = "prueba"
	Game.world.conn["state"] = Opcodes.STATE_AUTHENTICATED
	return await enter()


## Enters with the character again, keeping the same server.
func enter() -> Node:
	Game.session = {"character": {"guid": 1, "name": "Peña", "race_id": 1, "class_id": 1}}
	Game.start_world_backlog()
	Game.world.send_fields(Opcodes.CMSG_PLAYER_LOGIN, {"guid": 1})
	Game.world.poll()
	screen = load(WORLD).instantiate()
	test.add_child(screen)
	LoadingScreen.min_seconds = 0.0  # nobody has to read it
	# The terrain under our feet comes from other threads.
	var until := Time.get_ticks_msec() + 20000
	while Time.get_ticks_msec() < until and (not screen.view.chunk_built_at(screen.player.position) or screen.hud.loading.active):
		await test.get_tree().process_frame
	return screen


## A packet as if the server had sent it.
func receive(opcode: int, fields: Dictionary) -> void:
	Game.world.packet_received.emit(opcode, PacketCodec.write_fields(opcode, fields))


func leave() -> void:
	if is_instance_valid(screen):
		screen.free()


func stop() -> void:
	leave()
	Game.close_world()
	Game.mock_server = null
	Game.session = {}
	Game.args.use_mock = _had_mock


static func creature(guid: int, template_id: int, x: float, y: float, speed: float = 2.0) -> Dictionary:
	return {"guid": guid, "type": Opcodes.ObjectType.OBJECT_CREATURE, "template_id": template_id, "name": "Ciervo", "level": 3,
		"faction": 0, "race_id": 0, "class_id": 0, "body_type": 0, "skin_tone": 0, "head": 0, "hair_style": 0,
		"hair_color": 0, "beard": 0, "x": x, "y": y, "facing": 0, "speed": speed, "is_ghost": 0}
