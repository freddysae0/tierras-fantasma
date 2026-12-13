class_name LoginController
extends RefCounted
## Logic of the login screen, apart from its nodes so it can be tested with
## the simulated server. The screen shows what this class reports.
##
## The authserver is HTTPS + JSON (01-cuentas-y-acceso.md): POST /v1/logon with
## the account, the password and the protocol version; the answer is a result
## by name and, on LOGON_OK, a session token kept in memory by the AuthApi.
## The password only lives in the request being sent.

enum Step { IDLE, WAITING, DONE }

## [param text_key]: key of i18n/es.json. [param is_error]: show it in red.
signal status_changed(text_key: String, is_error: bool)
signal logged_in
signal registered
## GET /v1/terms answered: the age to show in the registration box.
signal terms_loaded(minimum_age: int)

## Message for each result of the authserver.
const RESULT_TEXT := {
	"LOGON_OK": "LOGIN_OK",
	"LOGON_INVALID_CREDENTIALS": "LOGIN_INVALID_CREDENTIALS",
	"LOGON_BANNED": "LOGIN_BANNED",
	"LOGON_SUSPENDED": "LOGIN_SUSPENDED",
	"LOGON_RATE_LIMITED": "LOGIN_RATE_LIMITED",
	"LOGON_VERSION_INVALID": "LOGIN_VERSION_INVALID",
	"LOGON_SERVER_BUSY": "LOGIN_SERVER_BUSY",
	"REGISTER_OK": "REGISTER_OK",
	"REGISTER_USERNAME_TAKEN": "REGISTER_USERNAME_TAKEN",
	"REGISTER_INVALID_USERNAME": "REGISTER_INVALID_USERNAME",
	"REGISTER_WEAK_PASSWORD": "REGISTER_WEAK_PASSWORD",
	"REGISTER_INVALID_EMAIL": "REGISTER_INVALID_EMAIL",
	"REGISTER_TERMS_REQUIRED": "REGISTER_TERMS_REQUIRED",
	"REGISTER_RATE_LIMITED": "LOGIN_RATE_LIMITED",
	"REGISTER_VERSION_INVALID": "LOGIN_VERSION_INVALID",
}

var step := Step.IDLE
var api: AuthApi
## Last answer of GET /v1/terms: {minimum_age, privacy_version, rules_version}.
var terms := {}
## Callback for log events: func(event: String, fields: Dictionary).
var log_event: Callable = func(_event: String, _fields: Dictionary) -> void: pass


func _init(auth_api: AuthApi) -> void:
	api = auth_api


func submit(account: String, password: String) -> void:
	if step == Step.WAITING:
		return
	if account.strip_edges().is_empty() or password.is_empty():
		status_changed.emit("LOGIN_EMPTY_FIELDS", true)
		return
	step = Step.WAITING
	status_changed.emit("LOGIN_CONNECTING", false)
	var reply := await api.logon(account.strip_edges(), password)
	var result: String = reply["body"].get("result", "")
	var ok := result == "LOGON_OK"
	log_event.call("auth.login_result", {"ok": ok, "result": result if result != "" else "CONNECTION",
		"status": reply["status"], "wait_seconds": reply["body"].get("wait_seconds", 0)})
	if ok:
		step = Step.DONE
		status_changed.emit("LOGIN_OK", false)
		logged_in.emit()
		return
	step = Step.IDLE
	status_changed.emit(RESULT_TEXT.get(result, "LOGIN_CONNECTION_FAILED"), true)


## Asks the authserver for the minimum age and the current versions of the
## privacy policy and the rules (GET /v1/terms). Returns false if it could
## not be reached. The screen shows the age in the box to tick.
func load_terms() -> bool:
	var reply := await api.terms()
	var body: Dictionary = reply["body"]
	if reply["status"] != 200 or not body.has("privacy_version") or not body.has("rules_version"):
		return false
	terms = body
	terms_loaded.emit(int(body.get("minimum_age", 0)))
	return true


## Creates an account (POST /v1/register). The repeated password and the
## box are checked here only to help the player; the server applies the
## real rules. [param accepted_terms]: the player ticked "I am old enough and
## I accept the rules and the privacy policy" (R4).
func register(account: String, password: String, repeated: String, accepted_terms: bool) -> void:
	if step == Step.WAITING:
		return
	if account.strip_edges().is_empty() or password.is_empty():
		status_changed.emit("LOGIN_EMPTY_FIELDS", true)
		return
	if password != repeated:
		status_changed.emit("REGISTER_PASSWORDS_DIFFER", true)
		return
	if not accepted_terms:
		status_changed.emit("REGISTER_TERMS_REQUIRED", true)
		return
	step = Step.WAITING
	status_changed.emit("LOGIN_CONNECTING", false)
	if terms.is_empty() and not await load_terms():
		step = Step.IDLE
		status_changed.emit("LOGIN_CONNECTION_FAILED", true)
		return
	# Only the versions the player saw: the server stores them with the date.
	var accepted := {"age_confirmed": true, "privacy_version": terms["privacy_version"],
		"rules_version": terms["rules_version"]}
	var reply := await api.register(account.strip_edges(), password, accepted)
	step = Step.IDLE
	var result: String = reply["body"].get("result", "")
	log_event.call("auth.register_result", {"ok": result == "REGISTER_OK", "result": result if result != "" else "CONNECTION"})
	status_changed.emit(RESULT_TEXT.get(result, "LOGIN_CONNECTION_FAILED"), result != "REGISTER_OK")
	if result == "REGISTER_OK":
		registered.emit()
