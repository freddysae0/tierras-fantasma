extends GutTest
## S3: structured logs (format, redaction, rotation).

const DIR := "user://test_logs"


func before_each() -> void:
	_clear_dir()


func after_all() -> void:
	_clear_dir()


func test_line_has_fixed_keys_first_and_fields_after() -> void:
	var line := JsonLogger.format_line("2026-12-08T07:00:00.000Z", "info", "client", "net.connected", {"host": "127.0.0.1", "port": 7400})
	assert_eq(line, '{"ts":"2026-12-08T07:00:00.000Z","level":"info","service":"client","event":"net.connected","host":"127.0.0.1","port":7400}')


func test_strings_are_escaped() -> void:
	var line := JsonLogger.format_line("t", "warn", "client", "x", {"text": "comillas \" y\nsalto"})
	var parsed: Dictionary = JSON.parse_string(line)
	assert_eq(parsed["text"], "comillas \" y\nsalto")
	assert_false(line.contains("\n"), "one event = one line")


func test_sensitive_fields_are_always_redacted() -> void:
	var fields := {"password": "secreto", "Token": "abc", "ticket": "t", "chat_text": "hola", "account_id": 7}
	var parsed: Dictionary = JSON.parse_string(JsonLogger.format_line("t", "info", "client", "x", fields))
	for key in ["password", "Token", "ticket", "chat_text"]:
		assert_eq(parsed[key], JsonLogger.REDACTED, key)
	assert_eq(parsed["account_id"], 7.0)


func test_fields_cannot_overwrite_fixed_keys() -> void:
	var parsed: Dictionary = JSON.parse_string(JsonLogger.format_line("t", "info", "client", "real", {"event": "fake", "level": "debug"}))
	assert_eq(parsed["event"], "real")
	assert_eq(parsed["level"], "info")


func test_writes_lines_to_its_file_and_respects_min_level() -> void:
	var logger := JsonLogger.new(DIR, "client", 5)
	logger.echo_to_stdout = false
	assert_eq(logger.open(), OK)
	logger.debug("hidden")
	logger.info("shown", {"n": 1})
	logger.close()
	var lines := FileAccess.get_file_as_string(logger.current_path()).strip_edges().split("\n")
	assert_eq(lines.size(), 1)
	assert_eq(JSON.parse_string(lines[0])["event"], "shown")


func test_keeps_only_the_newest_files() -> void:
	var paths: Array[String] = []
	for i in 7:
		var logger := JsonLogger.new(DIR, "client", 5)
		logger.echo_to_stdout = false
		logger.open()
		paths.append(logger.current_path().get_file())
		logger.close()
	var files := JsonLogger.list_log_files(DIR)
	assert_eq(files.size(), 5)
	assert_eq(files, paths.slice(2), "the two oldest are deleted")


func _clear_dir() -> void:
	if DirAccess.dir_exists_absolute(DIR):
		for name in DirAccess.get_files_at(DIR):
			DirAccess.remove_absolute(DIR.path_join(name))
