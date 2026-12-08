extends GutTest
## S8: login logic against the simulated server.

const TransportMock := preload("res://dev/transport_mock.gd")

var transport: Transport
var controller: LoginController
var statuses: Array = []
var events: Array = []
var logged_in := false


func before_each() -> void:
	statuses = []
	events = []
	logged_in = false
	transport = TransportMock.new()
	controller = LoginController.new(transport, "127.0.0.1", 7400)
	controller.log_event = func(event: String, fields: Dictionary) -> void: events.append([event, fields])
	controller.status_changed.connect(func(key: String, is_error: bool) -> void: statuses.append([key, is_error]))
	controller.logged_in.connect(func() -> void: logged_in = true)


func test_success() -> void:
	_login("prueba", "prueba")
	assert_true(logged_in)
	assert_eq(controller.step, LoginController.Step.DONE)
	assert_eq(statuses, [["LOGIN_CONNECTING", false], ["LOGIN_OK", false]])
	assert_eq(events.back(), ["auth.login_result", {"ok": true, "result": "LOGON_OK", "wait_seconds": 0}])


func test_wrong_password_does_not_say_which_field() -> void:
	_login("prueba", "mal")
	assert_false(logged_in)
	assert_eq(statuses.back(), ["LOGIN_INVALID_CREDENTIALS", true])
	assert_eq(controller.step, LoginController.Step.IDLE)
	assert_false(transport.is_open(), "the connection is closed after a failure")


func test_too_many_attempts() -> void:
	# The simulated server counts failures per instance: keep the same one.
	var server = transport.server
	for i in 5:
		_login("prueba", "mal")
	_login("prueba", "prueba")
	assert_eq(statuses.back(), ["LOGIN_RATE_LIMITED", true])
	assert_eq(events.back()[1]["wait_seconds"], server.RATE_LIMIT_SECONDS)


func test_suspended_and_banned() -> void:
	_login("suspendida", "prueba")
	assert_eq(statuses.back(), ["LOGIN_SUSPENDED", true])
	_login("bloqueada", "prueba")
	assert_eq(statuses.back(), ["LOGIN_BANNED", true])


func test_empty_fields_never_connect() -> void:
	controller.submit("  ", "x")
	controller.submit("prueba", "")
	transport.poll()
	assert_eq(statuses, [["LOGIN_EMPTY_FIELDS", true], ["LOGIN_EMPTY_FIELDS", true]])
	assert_false(transport.is_open())


func test_losing_the_connection_while_waiting() -> void:
	transport.server.overrides[Opcodes.CMSG_AUTH_LOGON] = func(_fields: Dictionary, _conn: Dictionary) -> Array: return []
	controller.submit("prueba", "prueba")
	transport.poll()
	assert_eq(controller.step, LoginController.Step.WAITING)
	transport.server_disconnect("server_shutdown")
	transport.poll()
	assert_eq(statuses.back(), ["LOGIN_DISCONNECTED", true])
	assert_eq(events.back()[1]["reason"], "server_shutdown")


func test_the_password_is_not_kept_after_sending() -> void:
	controller.submit("prueba", "prueba")
	transport.poll()
	for property in controller.get_property_list():
		var value: Variant = controller.get(property["name"])
		if value is PackedByteArray:
			assert_eq(value.size(), 0, "%s still holds bytes" % property["name"])


func test_log_events_never_carry_the_password() -> void:
	_login("prueba", "contraseña-secreta")
	for event in events:
		assert_false(JSON.stringify(event).contains("contraseña-secreta"))


func _login(account: String, password: String) -> void:
	controller.submit(account, password)
	transport.poll()  # connect + send
	transport.poll()  # receive the reply


func test_closing_the_connection_ourselves_is_not_a_failure() -> void:
	_login("prueba", "prueba")
	var before := statuses.size()
	transport.close()
	assert_eq(statuses.size(), before, "no error message")
	assert_eq(events.back()[1]["ok"], true, "no extra auth.login_result")
