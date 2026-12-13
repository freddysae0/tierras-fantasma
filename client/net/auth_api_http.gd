class_name AuthApiHttp
extends AuthApi
## Real authserver client over HTTP(S) with Godot's HTTPRequest. In
## development the server listens on http://127.0.0.1:7400 (loopback only);
## in production it is https:// and the certificate is checked.

const TIMEOUT_SECONDS := 10.0

var base_url := "http://127.0.0.1:7400"
## Callback for log events: func(event: String, fields: Dictionary).
var log_event: Callable = func(_event: String, _fields: Dictionary) -> void: pass


func _init(url: String = "") -> void:
	if url != "":
		base_url = url.trim_suffix("/")


func register(username: String, password: String, terms_accepted: Dictionary) -> Dictionary:
	var body := {"username": username, "password": password, "client_version": Opcodes.PROTOCOL_VERSION}
	body.merge(terms_accepted)
	return await _request(HTTPClient.METHOD_POST, "/v1/register", body)


func terms() -> Dictionary:
	return await _request(HTTPClient.METHOD_GET, "/v1/terms", {})


func logon(username: String, password: String) -> Dictionary:
	var reply := await _request(HTTPClient.METHOD_POST, "/v1/logon",
		{"username": username, "password": password, "client_version": Opcodes.PROTOCOL_VERSION})
	if reply["body"].get("result", "") == "LOGON_OK":
		session_token = reply["body"].get("session_token", "")
	return reply


func realms() -> Dictionary:
	return await _request(HTTPClient.METHOD_GET, "/v1/realms", {})


func realm_ticket(realm_id: int) -> Dictionary:
	return await _request(HTTPClient.METHOD_POST, "/v1/realm-ticket", {"realm_id": realm_id})


func _request(method: int, path: String, body: Dictionary) -> Dictionary:
	var http := HTTPRequest.new()
	http.timeout = TIMEOUT_SECONDS
	add_child(http)
	var headers := PackedStringArray(["Content-Type: application/json", "Accept: application/json"])
	if session_token != "":
		headers.append("Authorization: Bearer " + session_token)
	var data := "" if method == HTTPClient.METHOD_GET else JSON.stringify(body)
	var start := Time.get_ticks_msec()
	var err := http.request(base_url + path, headers, method, data)
	if err != OK:
		http.queue_free()
		return {"status": 0, "body": {}}
	var response: Array = await http.request_completed  # [result, code, headers, body]
	http.queue_free()
	var status: int = response[1] if response[0] == HTTPRequest.RESULT_SUCCESS else 0
	var raw := (response[3] as PackedByteArray).get_string_from_utf8()
	var parsed: Variant = JSON.parse_string(raw) if not raw.is_empty() else null
	var reply_body: Dictionary = parsed if typeof(parsed) == TYPE_DICTIONARY else {}
	log_event.call("auth.http", {"path": path, "status": status, "ms": Time.get_ticks_msec() - start,
		"result": reply_body.get("result", "")})  # never the body: it can hold the token
	if status == 401:
		session_token = ""
	return {"status": status, "body": reply_body}
