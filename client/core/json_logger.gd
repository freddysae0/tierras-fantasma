class_name JsonLogger
extends RefCounted
## Structured logger: one JSON object per line, same shape as the servers'
## logs ({"ts", "level", "service", "event", ...fields}).
##
## Each run writes its own file in [member directory] and only the newest
## [member max_files] files are kept. Sensitive fields (passwords, tokens,
## chat text) are always redacted, whatever the caller passes.

const LEVELS: Array[String] = ["debug", "info", "warn", "error"]
const SENSITIVE_KEYS: Array[String] = [
	"password", "token", "ticket", "session_key", "reconnect_ticket", "chat_text",
]
const REDACTED := "[redacted]"
const FILE_PREFIX := "client-"
const FILE_SUFFIX := ".log"

var service: String
var directory: String
var max_files: int
var min_level: String = "info"
## Also print each line to stdout (useful in headless runs and the editor).
var echo_to_stdout: bool = true

var _file: FileAccess
var _path: String = ""


func _init(log_directory: String, service_name: String = "client", keep_files: int = 5) -> void:
	directory = log_directory
	service = service_name
	max_files = keep_files


## Opens a new log file for this run and deletes the oldest ones.
func open() -> Error:
	var err := DirAccess.make_dir_recursive_absolute(directory)
	if err != OK:
		return err
	_path = _unique_path(timestamp_now().replace(":", "").replace("-", "").replace(".", "").trim_suffix("Z"))
	_file = FileAccess.open(_path, FileAccess.WRITE)
	if _file == null:
		return FileAccess.get_open_error()
	prune_old_files(directory, max_files)
	return OK


func close() -> void:
	if _file != null:
		_file.close()
		_file = null


func current_path() -> String:
	return _path


func debug(event: String, fields: Dictionary = {}) -> void:
	write("debug", event, fields)


func info(event: String, fields: Dictionary = {}) -> void:
	write("info", event, fields)


func warn(event: String, fields: Dictionary = {}) -> void:
	write("warn", event, fields)


func error(event: String, fields: Dictionary = {}) -> void:
	write("error", event, fields)


func write(level: String, event: String, fields: Dictionary = {}) -> void:
	if LEVELS.find(level) < LEVELS.find(min_level):
		return
	var line := format_line(timestamp_now(), level, service, event, fields)
	if _file != null:
		_file.store_line(line)
		_file.flush()
	if echo_to_stdout:
		print(line)


## Builds one log line. Keys keep their order: ts, level, service, event, fields.
static func format_line(ts: String, level: String, service_name: String, event: String, fields: Dictionary) -> String:
	var record := {"ts": ts, "level": level, "service": service_name, "event": event}
	for key in fields:
		if record.has(key):
			continue  # the fixed keys cannot be overwritten by a field
		record[key] = REDACTED if is_sensitive(str(key)) else fields[key]
	return JSON.stringify(record, "", false)


static func is_sensitive(key: String) -> bool:
	return SENSITIVE_KEYS.has(key.to_lower())


## UTC time with milliseconds, e.g. 2026-12-08T07:41:03.120Z.
static func timestamp_now() -> String:
	var unix := Time.get_unix_time_from_system()
	var millis := int(fmod(unix, 1.0) * 1000.0)
	return "%s.%03dZ" % [Time.get_datetime_string_from_unix_time(int(unix)), millis]


## Keeps only the newest [param keep] log files in [param dir].
static func prune_old_files(dir: String, keep: int) -> void:
	var files := list_log_files(dir)
	while files.size() > keep:
		DirAccess.remove_absolute(dir.path_join(files.pop_front()))


## Log file names in [param dir], oldest first (names sort by date).
static func list_log_files(dir: String) -> Array[String]:
	var result: Array[String] = []
	for name in DirAccess.get_files_at(dir):
		if name.begins_with(FILE_PREFIX) and name.ends_with(FILE_SUFFIX):
			result.append(name)
	result.sort()
	return result


func _unique_path(stamp: String) -> String:
	# client-<UTC date and time with ms>-<NNN>.log: names sort by creation order.
	var n := 0
	var path := ""
	while true:
		path = directory.path_join("%s%s-%03d%s" % [FILE_PREFIX, stamp, n, FILE_SUFFIX])
		if not FileAccess.file_exists(path):
			break
		n += 1
	return path
