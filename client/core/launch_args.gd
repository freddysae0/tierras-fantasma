class_name LaunchArgs
extends RefCounted
## Command line options for tests, recordings and screenshots.
## They go after "--":  godot --path client -- --mock --autologin=prueba
## See docs/arquitectura/cliente.md, "Modos de prueba".

## The authserver (HTTPS + JSON; plain HTTP only on loopback in development).
## The worldserver address comes in the realm ticket.
const DEFAULT_AUTH_URL := "http://127.0.0.1:7400"
const PASSWORD_ENV := "TF_PASSWORD"

var use_mock := false
var auth_url := DEFAULT_AUTH_URL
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
		"--auth":
			if value.begins_with("http://") or value.begins_with("https://"):
				auth_url = value.trim_suffix("/")
			else:
				errors.append("--auth needs an http:// or https:// address")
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


func _required(name: String, value: String) -> String:
	if value.is_empty():
		errors.append("%s needs a value" % name)
	return value
