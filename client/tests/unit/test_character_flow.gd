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
	create.step_appearance("hair_style", 1)
	create.create("aIRe")
	_pump()
	assert_eq(created.size(), 1)
	var mine: Array = server.characters["prueba"]
	assert_eq(mine.back()["name"], "Aire", "the server normalises the name")
	assert_eq(mine.back()["race_id"], 3)
	assert_eq(mine.back()["hair_style"], 1)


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
