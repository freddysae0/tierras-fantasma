extends RefCounted
## Simulated server for development and tests (--mock). Never exported:
## export_presets.cfg excludes res://dev/. It answers just enough of the
## protocol to walk through the screens without a real server.
##
## It is NOT a second implementation of the game rules: the real decisions
## live in server/. Keep it small.

const MAX_FAILED_LOGONS := 5
const RATE_LIMIT_SECONDS := 300

## Test accounts: account -> password. "suspendida" and "bloqueada" exist to
## show those screens. These are fake, local-only values.
var accounts := {
	"prueba": "prueba",
	"suspendida": "prueba",
	"bloqueada": "prueba",
}
var failed_logons := 0
## Extra responders for tests: opcode -> func(fields) -> Array of [opcode, fields].
var overrides := {}


## Handles one packet from the client and returns the replies as
## an Array of [opcode, fields: Dictionary].
func handle(opcode: int, fields: Dictionary) -> Array:
	if overrides.has(opcode):
		return overrides[opcode].call(fields)
	match opcode:
		Opcodes.CMSG_PING:
			return [[Opcodes.SMSG_PONG, {"sequence": fields["sequence"]}]]
		Opcodes.CMSG_AUTH_LOGON:
			return [[Opcodes.SMSG_AUTH_LOGON_RESULT, _logon(fields)]]
	return []


func _logon(fields: Dictionary) -> Dictionary:
	var reply := {"result": Opcodes.LogonResult.LOGON_OK, "wait_seconds": 0,
		"suspended_until": 0, "reason": "", "deletion_cancelled": 0}
	var account: String = fields["username"].to_lower()
	if fields["client_version"] != Opcodes.PROTOCOL_VERSION:
		reply["result"] = Opcodes.LogonResult.LOGON_VERSION_INVALID
	elif failed_logons >= MAX_FAILED_LOGONS:
		reply["result"] = Opcodes.LogonResult.LOGON_RATE_LIMITED
		reply["wait_seconds"] = RATE_LIMIT_SECONDS
	elif accounts.get(account, null) != fields["password"]:
		failed_logons += 1
		reply["result"] = Opcodes.LogonResult.LOGON_INVALID_CREDENTIALS
	elif account == "suspendida":
		reply["result"] = Opcodes.LogonResult.LOGON_SUSPENDED
		reply["suspended_until"] = int(Time.get_unix_time_from_system()) + 3 * 24 * 3600
		reply["reason"] = "Cuenta de prueba suspendida"
	elif account == "bloqueada":
		reply["result"] = Opcodes.LogonResult.LOGON_BANNED
	else:
		failed_logons = 0
	return reply
