class_name AuthApi
extends Node
## The authserver, which speaks HTTPS + JSON (01-cuentas-y-acceso.md,
## "Transporte"): register, logon, realm list and realm ticket. Every call is
## asynchronous (use await) and returns {"status": HTTP code, "body": Dictionary};
## status 0 means the server could not be reached.
##
## Implementations: AuthApiHttp (the real one) and dev/auth_api_mock.gd (--mock).

## Bearer token of the current session (memory only, never on disk or in logs).
var session_token := ""


## [param terms]: {age_confirmed, privacy_version, rules_version} (R4).
func register(_username: String, _password: String, _terms: Dictionary) -> Dictionary:
	return {"status": 0, "body": {}}


## Minimum age and current versions of the privacy policy and the rules.
func terms() -> Dictionary:
	return {"status": 0, "body": {}}


## On LOGON_OK keeps the session token for the next calls.
func logon(_username: String, _password: String) -> Dictionary:
	return {"status": 0, "body": {}}


func realms() -> Dictionary:
	return {"status": 0, "body": {}}


## When each pass to a realm was asked for (msec): the server gives 3 per minute.
var tickets_asked_at: Array[int] = []


func realm_ticket(_realm_id: int) -> Dictionary:
	return {"status": 0, "body": {}}


func forget_session() -> void:
	session_token = ""
