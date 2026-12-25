extends GutTest
## C2: realm list, ticket, worldserver session, character list, creation,
## deletion and entering the world, against the simulated server.

const TransportMock := preload("res://dev/transport_mock.gd")
const MockServer := preload("res://dev/mock_server.gd")
const AuthApiMock := preload("res://dev/auth_api_mock.gd")

var server: RefCounted
var api: AuthApi
var world: Transport
var statuses: Array = []


func before_each() -> void:
	statuses = []
	server = MockServer.new()
	api = AuthApiMock.new(server)
	add_child_autofree(api)
	world = null
	await api.logon("prueba", "prueba")


func _open_world() -> Transport:
	world = TransportMock.new(server)
	return world


func _pump() -> void:
	for i in 4:
		if world != null:
			world.poll()


func _join_realm() -> RealmListController:
	var realms := RealmListController.new(api, _open_world)
	realms.status_changed.connect(func(key: String, is_error: bool) -> void: statuses.append([key, is_error]))
	await realms.refresh()
	await realms.choose(realms.realms[0])
	_pump()
	return realms


func test_realm_list_arrives_with_character_counts() -> void:
	var realms := RealmListController.new(api, _open_world)
	watch_signals(realms)
	await realms.refresh()
	assert_signal_emitted(realms, "realms_received")
	assert_eq(realms.realms.size(), 2)
	assert_eq(realms.realms[0]["name"], "Brumaria")
	assert_eq(realms.realms[0]["characters"], 2)


func test_choosing_a_realm_opens_an_authenticated_world_session() -> void:
	var realms := RealmListController.new(api, _open_world)
	watch_signals(realms)
	await realms.refresh()
	await realms.choose(realms.realms[0])
	_pump()
	assert_signal_emitted(realms, "entered_realm")
	assert_true(world.is_open())
	assert_eq(world.conn["state"], Opcodes.STATE_AUTHENTICATED)
	assert_eq(server.tickets.size(), 0, "the ticket is used once")


func test_offline_realm_is_refused() -> void:
	var realms := RealmListController.new(api, _open_world)
	realms.status_changed.connect(func(key: String, is_error: bool) -> void: statuses.append([key, is_error]))
	await realms.refresh()
	await realms.choose(realms.realms[1])
	assert_eq(statuses.back(), ["REALM_OFFLINE", true])
	assert_null(world)


func test_reused_ticket_is_rejected() -> void:
	var stolen := PackedByteArray()
	server.overrides[Opcodes.CMSG_AUTH_SESSION] = func(fields: Dictionary, conn: Dictionary) -> Array:
		stolen = fields["ticket"]
		server.overrides.erase(Opcodes.CMSG_AUTH_SESSION)
		return server.handle(Opcodes.CMSG_AUTH_SESSION, fields, conn)
	await _join_realm()
	var other := TransportMock.new(server)
	var replies: Array = []
	other.packet_received.connect(func(op: int, payload: PackedByteArray) -> void: replies.append(PacketCodec.read_fields(op, payload)))
	other.connect_to("127.0.0.1", 7401)
	other.poll()
	other.send_fields(Opcodes.CMSG_AUTH_SESSION, {"ticket": stolen, "client_version": Opcodes.PROTOCOL_VERSION})
	other.poll()
	assert_eq(replies[0]["result"], Opcodes.AuthResult.AUTH_INVALID_TICKET)


func test_character_list_preselects_the_last_used() -> void:
	await _join_realm()
	var select := CharacterSelectController.new(world)
	var got: Array = []
	select.characters_received.connect(func(list: Array, last: int) -> void: got.append([list, last]))
	server.last_guid["prueba"] = 2
	await select.refresh()
	_pump()
	assert_eq(got[0][0].size(), 2)
	assert_eq(got[0][0][0]["name"], "Peña")
	assert_eq(got[0][1], 2)


func test_create_character_and_see_it_in_the_list() -> void:
	await _join_realm()
	var create := CharacterCreateController.new(world)
	var created: Array = []
	create.created.connect(func(guid: int) -> void: created.append(guid))
	create.set_race(3)  # elf
	create.set_class(9)  # druid
	var wanted := posmod(int(create.appearance["hair_style"]) + 1, GameData.appearance_options(3, "hair_style"))
	create.step_appearance("hair_style", 1)
	create.create("aIRe")
	_pump()
	assert_eq(created.size(), 1)
	var mine: Array = server.characters["prueba"]
	assert_eq(mine.back()["name"], "Aire", "the server normalises the name")
	assert_eq(mine.back()["race_id"], 3)
	assert_eq(mine.back()["hair_style"], wanted)


func test_create_reports_name_errors_from_the_server() -> void:
	await _join_realm()
	var create := CharacterCreateController.new(world)
	create.status_changed.connect(func(key: String, is_error: bool) -> void: statuses.append([key, is_error]))
	for case in [["Aaaron", "CHAR_NAME_THREE_CONSECUTIVE"], ["Pe1ña", "CHAR_NAME_INVALID_CHARACTERS"],
			["Admin", "CHAR_NAME_RESERVED"], ["peña", "CHAR_CREATE_NAME_IN_USE"]]:
		create.create(case[0])
		_pump()
		assert_eq(statuses.back(), [case[1], true], case[0])


func test_client_only_checks_the_length_before_sending() -> void:
	await _join_realm()
	var create := CharacterCreateController.new(world)
	create.status_changed.connect(func(key: String, is_error: bool) -> void: statuses.append([key, is_error]))
	var sent_before: int = world.packets_sent
	create.create("A")
	assert_eq(statuses.back(), ["CHAR_NAME_INVALID_LENGTH", true])
	assert_eq(world.packets_sent, sent_before)


func test_class_follows_the_race_rules() -> void:
	await _join_realm()
	var create := CharacterCreateController.new(world)
	create.set_race(5)  # orc
	create.set_class(2)  # paladin: not allowed for orcs
	assert_ne(create.class_id, 2)
	assert_true(GameData.is_allowed(5, create.class_id))
	create.set_race(8)  # undead
	create.set_class(2)
	assert_eq(create.class_id, 2, "undead can be paladins")


func test_delete_needs_the_word() -> void:
	await _join_realm()
	var select := CharacterSelectController.new(world)
	select.status_changed.connect(func(key: String, is_error: bool) -> void: statuses.append([key, is_error]))
	await select.refresh()
	_pump()
	var sent_before: int = world.packets_sent
	select.delete(select.characters[0], "borrar")
	assert_eq(statuses.back(), ["CHAR_DELETE_TYPE_WORD", true])
	assert_eq(world.packets_sent, sent_before, "nothing reaches the server")


func test_delete_high_level_is_restorable_low_level_is_gone() -> void:
	await _join_realm()
	var select := CharacterSelectController.new(world)
	select.status_changed.connect(func(key: String, is_error: bool) -> void: statuses.append([key, is_error]))
	await select.refresh()
	_pump()
	select.delete(select.characters[0], "BORRAR")  # Peña, level 12
	_pump()
	await wait_seconds(2.3)
	_pump()
	assert_eq(statuses.back(), ["CHAR_DELETED_RESTORABLE", false])
	assert_gt(select.characters[0]["purge_at"], 0)
	assert_false(select.playable(select.characters[0]))
	select.delete(select.characters[1], "BORRAR")  # Gorza, level 3
	_pump()
	await wait_seconds(2.3)
	_pump()
	assert_eq(statuses.back(), ["CHAR_DELETED", false])
	assert_eq(select.characters.size(), 1)


func test_enter_world_and_log_out() -> void:
	await _join_realm()
	var select := CharacterSelectController.new(world)
	var entered: Array = []
	select.entered_world.connect(func(c: Dictionary, pos: Dictionary) -> void: entered.append([c, pos]))
	await select.refresh()
	_pump()
	select.enter(select.characters[1])
	_pump()
	assert_eq(entered.size(), 1)
	assert_eq(entered[0][0]["name"], "Gorza")
	assert_eq(entered[0][1]["map_id"], 2)
	assert_almost_eq(entered[0][1]["x"], 32.5, 0.001)
	assert_eq(world.conn["state"], Opcodes.STATE_IN_WORLD)


func test_first_login_sends_the_intro() -> void:
	await _join_realm()
	var create := CharacterCreateController.new(world)
	var guid := [0]
	create.created.connect(func(g: int) -> void: guid[0] = g)
	create.create("Nueva")
	_pump()
	var select := CharacterSelectController.new(world)
	var intros: Array = []
	select.first_login_intro.connect(func(race: int, text: int) -> void: intros.append(race))
	await select.refresh()
	_pump()
	for c in select.characters:
		if c["guid"] == guid[0]:
			select.enter(c)
	_pump()
	assert_eq(intros, [1])


func test_expired_session_sends_back_to_login() -> void:
	api.session_token = "caducado"
	var realms := RealmListController.new(api, _open_world)
	watch_signals(realms)
	await realms.refresh()
	assert_signal_emitted(realms, "session_expired")


# --- S50: the list always arrives in the end ------------------------------------------

## Answers from the simulated server for [param seconds], as in the game.
func _pump_for(seconds: float) -> void:
	var until := Time.get_ticks_msec() + int(seconds * 1000)
	while Time.get_ticks_msec() < until:
		world.poll()
		await get_tree().process_frame


## Counts the requests for the list; [param answer] gets the number of each one
## and says how many times the server answers it.
func _count_requests(answer: Callable) -> Array:
	var asked: Array = []
	server.overrides[Opcodes.CMSG_CHAR_ENUM] = func(_fields: Dictionary, conn: Dictionary) -> Array:
		asked.append(Time.get_ticks_msec())
		var replies: Array = []
		for i in answer.call(asked.size()):
			replies.append([Opcodes.SMSG_CHAR_ENUM, server._char_enum(conn)])
		return replies
	return asked


func test_a_dropped_list_request_is_repeated_until_it_arrives() -> void:
	await _join_realm()
	var asked := _count_requests(func(n: int) -> int: return 1 if n == 3 else 0)
	var select := CharacterSelectController.new(world)
	await select.refresh()
	await _pump_for(7.0)
	assert_eq(select.characters.size(), 2)
	assert_eq(asked.size(), 3, "repeated until it arrives, and no more")
	for i in range(1, asked.size()):
		assert_gt(asked[i] - asked[i - 1], 2000, "the limit of the server (02) is respected")


## After a stall the next frame is so long that a timer just started runs out early.
func test_a_stall_neither_stops_the_requests_nor_brings_them_together() -> void:
	await _join_realm()
	var asked := _count_requests(func(n: int) -> int: return 1 if n == 3 else 0)
	var first := CharacterSelectController.new(world)
	await first.refresh()
	first = null
	await get_tree().process_frame
	var select := CharacterSelectController.new(world)  # as when coming back to the screen
	OS.delay_msec(900)
	select.refresh()
	OS.delay_msec(900)
	await _pump_for(2.0)
	assert_eq(asked.size(), 2)
	await get_tree().process_frame
	OS.delay_msec(2300)
	await _pump_for(3.0)
	assert_eq(select.characters.size(), 2)
	for i in range(1, asked.size()):
		assert_gt(asked[i] - asked[i - 1], 2000, "request %d" % i)


func test_a_stall_before_the_request_does_not_stop_the_next_ones() -> void:
	await _join_realm()
	_count_requests(func(n: int) -> int: return 1 if n == 2 else 0)
	var select := CharacterSelectController.new(world)
	OS.delay_msec(2300)
	await select.refresh()
	await _pump_for(3.0)
	assert_eq(select.characters.size(), 2)


func test_a_second_answer_does_not_change_the_list_again() -> void:
	await _join_realm()
	_count_requests(func(_n: int) -> int: return 2)
	var select := CharacterSelectController.new(world)
	var got: Array = []
	select.characters_received.connect(func(list: Array, _last: int) -> void: got.append(list))
	await select.refresh()
	_pump()
	assert_eq(got.size(), 1, "it would undo the selection of the player")


func test_the_list_is_not_asked_for_once_the_screen_is_gone() -> void:
	await _join_realm()
	var asked := _count_requests(func(_n: int) -> int: return 0)
	var select := CharacterSelectController.new(world)
	await select.refresh()
	select = null
	await _pump_for(2.5)
	assert_eq(asked.size(), 1)


func test_enter_without_a_list_does_nothing() -> void:
	await _join_realm()
	var select := CharacterSelectController.new(world)
	var sent_before: int = world.packets_sent
	select.enter({})
	assert_false(select.busy)
	assert_eq(world.packets_sent, sent_before)


func test_the_enter_button_waits_for_the_list() -> void:
	await _join_realm()
	_count_requests(func(_n: int) -> int: return 0)
	var before: Transport = Game.world
	Game.world = world
	var screen: Node = load("res://screens/character_select/character_select.tscn").instantiate()
	add_child(screen)
	assert_true(screen._enter.disabled)
	screen.free()
	Game.world = before
