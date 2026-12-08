extends GutTest
## S8: login and registration logic against the simulated authserver
## (HTTP + JSON, same results as the real one).

const MockServer := preload("res://dev/mock_server.gd")
const AuthApiMock := preload("res://dev/auth_api_mock.gd")

var server: RefCounted
var api: AuthApi
var controller: LoginController
var statuses: Array = []
var events: Array = []
var logged_in := false


func before_each() -> void:
	statuses = []
	events = []
	logged_in = false
	server = MockServer.new()
	api = AuthApiMock.new(server)
	add_child_autofree(api)
	controller = LoginController.new(api)
	controller.log_event = func(event: String, fields: Dictionary) -> void: events.append([event, fields])
	controller.status_changed.connect(func(key: String, is_error: bool) -> void: statuses.append([key, is_error]))
	controller.logged_in.connect(func() -> void: logged_in = true)


func test_success_keeps_the_session_token() -> void:
	await controller.submit("prueba", "prueba")
	assert_true(logged_in)
	assert_eq(controller.step, LoginController.Step.DONE)
	assert_eq(statuses, [["LOGIN_CONNECTING", false], ["LOGIN_OK", false]])
	assert_ne(api.session_token, "")
	assert_eq(events.back()[1]["result"], "LOGON_OK")


func test_wrong_password_does_not_say_which_field() -> void:
	await controller.submit("prueba", "mal")
	assert_false(logged_in)
	assert_eq(statuses.back(), ["LOGIN_INVALID_CREDENTIALS", true])
	await controller.submit("nadie", "prueba")
	assert_eq(statuses.back(), ["LOGIN_INVALID_CREDENTIALS", true])
	assert_eq(controller.step, LoginController.Step.IDLE)


func test_too_many_attempts() -> void:
	for i in 5:
		await controller.submit("prueba", "mal")
	await controller.submit("prueba", "prueba")
	assert_eq(statuses.back(), ["LOGIN_RATE_LIMITED", true])
	assert_eq(events.back()[1]["wait_seconds"], MockServer.RATE_LIMIT_SECONDS)


func test_suspended_and_banned() -> void:
	await controller.submit("suspendida", "prueba")
	assert_eq(statuses.back(), ["LOGIN_SUSPENDED", true])
	await controller.submit("bloqueada", "prueba")
	assert_eq(statuses.back(), ["LOGIN_BANNED", true])


func test_empty_fields_never_reach_the_server() -> void:
	await controller.submit("  ", "x")
	await controller.submit("prueba", "")
	assert_eq(statuses, [["LOGIN_EMPTY_FIELDS", true], ["LOGIN_EMPTY_FIELDS", true]])
	assert_eq(server.failed_logons, 0)


func test_register_then_log_in() -> void:
	await controller.register("nuevo_jugador", "unaclavelarga", "otra")
	assert_eq(statuses.back(), ["REGISTER_PASSWORDS_DIFFER", true])
	await controller.register("nuevo_jugador", "corta", "corta")
	assert_eq(statuses.back(), ["REGISTER_WEAK_PASSWORD", true])
	await controller.register("nuevo_jugador", "unaclavelarga", "unaclavelarga")
	assert_eq(statuses.back(), ["REGISTER_OK", false])
	await controller.register("nuevo_jugador", "unaclavelarga", "unaclavelarga")
	assert_eq(statuses.back(), ["REGISTER_USERNAME_TAKEN", true])
	await controller.submit("nuevo_jugador", "unaclavelarga")
	assert_true(logged_in)


func test_log_events_never_carry_the_password() -> void:
	await controller.submit("prueba", "contraseña-secreta")
	for event in events:
		assert_false(JSON.stringify(event).contains("contraseña-secreta"))
