class_name LaunchArgs
extends RefCounted
## Command line options for tests, recordings and screenshots.
## They go after "--":  godot --path client -- --mock --autologin=prueba
## See docs/arquitectura/cliente.md, "Modos de prueba".

const DEFAULT_HOST := "127.0.0.1"
const DEFAULT_PORT := 7400  # authserver; the worldserver port comes in the realm ticket
const PASSWORD_ENV := "TF_PASSWORD"

var use_mock := false
var server_host := DEFAULT_HOST
var server_port := DEFAULT_PORT
var autologin_account := ""
## Read from the TF_PASSWORD environment variable, never from the command line
## (command lines end up in shell history and process lists).
var autologin_password := ""
var autochar := ""
var shots_directory := ""
var quit_after_seconds := 0.0
var mute := false
var has_window_position := false
var window_position := Vector2i.ZERO
## Human-readable problems found while parsing (unknown option, bad value…).
var errors: Array[String] = []


## Parses the user arguments. [param env_password] is the value of TF_PASSWORD.
static func parse(args: PackedStringArray, env_password: String = "") -> LaunchArgs:
	var result := LaunchArgs.new()
	for arg in args:
		result._parse_one(arg)
	if not result.autologin_account.is_empty():
		result.autologin_password = env_password
		if env_password.is_empty():
			result.errors.append("--autologin needs the %s environment variable" % PASSWORD_ENV)
	return result


## Reads the real command line and environment.
static func from_os() -> LaunchArgs:
	return parse(OS.get_cmdline_user_args(), OS.get_environment(PASSWORD_ENV))


func _parse_one(arg: String) -> void:
	var name := arg
	var value := ""
	var eq := arg.find("=")
	if eq != -1:
		name = arg.substr(0, eq)
		value = arg.substr(eq + 1)
	match name:
		"--mock":
			use_mock = true
		"--mute":
			mute = true
		"--server":
			_parse_server(value)
		"--autologin":
			autologin_account = _required(name, value)
		"--autochar":
			autochar = _required(name, value)
		"--shots":
			shots_directory = _required(name, value)
		"--quit-after":
			if value.is_valid_float() and value.to_float() > 0.0:
				quit_after_seconds = value.to_float()
			else:
				errors.append("--quit-after needs a positive number of seconds")
		"--window-position":
			var parts := value.split(",")
			if parts.size() == 2 and parts[0].is_valid_int() and parts[1].is_valid_int():
				has_window_position = true
				window_position = Vector2i(parts[0].to_int(), parts[1].to_int())
			else:
				errors.append("--window-position needs x,y")
		_:
			errors.append("Unknown option %s" % name)


func _parse_server(value: String) -> void:
	var colon := value.rfind(":")
	if colon <= 0:
		errors.append("--server needs host:port")
		return
	var port_text := value.substr(colon + 1)
	if not port_text.is_valid_int() or port_text.to_int() < 1 or port_text.to_int() > 65535:
		errors.append("--server needs a port between 1 and 65535")
		return
	server_host = value.substr(0, colon)
	server_port = port_text.to_int()


func _required(name: String, value: String) -> String:
	if value.is_empty():
		errors.append("%s needs a value" % name)
	return value
