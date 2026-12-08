extends Node
## Autoload "Log": the client's structured log (see JsonLogger).
##   Log.info("world.entered", {"map": 1})
## Files live in user://logs/ (the newest 5 are kept).

const LOG_DIRECTORY := "user://logs"

var logger := JsonLogger.new(LOG_DIRECTORY, "client", 5)


func _enter_tree() -> void:
	var err := logger.open()
	if err != OK:
		push_warning("Could not open the log file in %s (error %d)" % [LOG_DIRECTORY, err])


func _exit_tree() -> void:
	logger.close()


func debug(event: String, fields: Dictionary = {}) -> void:
	logger.debug(event, fields)


func info(event: String, fields: Dictionary = {}) -> void:
	logger.info(event, fields)


func warn(event: String, fields: Dictionary = {}) -> void:
	logger.warn(event, fields)


func error(event: String, fields: Dictionary = {}) -> void:
	logger.error(event, fields)
