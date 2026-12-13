extends AuthApi
## The authserver of --mock: same calls and same JSON as the real one
## (AuthApiHttp), answered by dev/mock_server.gd after one frame, so screens
## see the same asynchronous behaviour.

var server: RefCounted


func _init(shared_server: RefCounted) -> void:
	server = shared_server


func register(username: String, password: String, terms_accepted: Dictionary) -> Dictionary:
	await get_tree().process_frame
	return {"status": 200, "body": server.http_register(username, password, Opcodes.PROTOCOL_VERSION, terms_accepted)}


func terms() -> Dictionary:
	await get_tree().process_frame
	return {"status": 200, "body": server.http_terms()}


func logon(username: String, password: String) -> Dictionary:
	await get_tree().process_frame
	var body: Dictionary = server.http_logon(username, password, Opcodes.PROTOCOL_VERSION)
	if body.get("result", "") == "LOGON_OK":
		session_token = body["session_token"]
	return {"status": 200, "body": body}


func realms() -> Dictionary:
	await get_tree().process_frame
	return _authorized(server.http_realms(session_token))


func realm_ticket(realm_id: int) -> Dictionary:
	await get_tree().process_frame
	return _authorized(server.http_ticket(session_token, realm_id))


func _authorized(body: Dictionary) -> Dictionary:
	if body.is_empty():
		session_token = ""
		return {"status": 401, "body": {"error": "unauthorized"}}
	return {"status": 200, "body": body}
