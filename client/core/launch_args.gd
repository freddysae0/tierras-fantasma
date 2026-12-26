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
## --autocreate=Name:race_id:class_id creates that character if it is missing
## (with --autochar=Name it then enters with it).
var autocreate := {}
## --autowalk=N walks east for N seconds once in the world (movement tests).
var autowalk_seconds := 0.0
## --autorun makes --autowalk run, as if Shift were held.
var autorun := false
var shots_directory := ""
## --play=N plays alone for N seconds (dev/auto_player.gd, the quality loop);
## the password of the new account is TF_PASSWORD.
var play_seconds := 0.0
var play_directory := ""
var play_account := ""
var play_character := {}
## "full", "zone" to only look around the starting zone, or, to play with the
## other clients, "group" (dev/group_player.gd), "loot" (dev/loot_player.gd) or
## "social", the guild and the rest of the social life (dev/social_player.gd).
var play_mode := "full"
## With group, loot or social: who we are (A, B or C) and the folder where the
## clients wait for each other.
var play_role := ""
var play_sync := ""
## "click", as a player, or "protocol" to also ask the server directly (to
## rehearse a game whose clicks do not attack yet).
var play_attack := "click"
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
	if result.play_seconds > 0.0 and (result.play_directory.is_empty() or result.play_account.is_empty()
			or result.play_character.is_empty() or env_password.is_empty()):
		result.errors.append("--play needs --play-out, --play-account, --play-character and %s" % PASSWORD_ENV)
		result.play_seconds = 0.0
	if result.play_seconds > 0.0 and result.plays_with_others() and (result.play_role.is_empty() or result.play_sync.is_empty()):
		result.errors.append("--play-mode=%s needs --play-role and --play-sync" % result.play_mode)
		result.play_seconds = 0.0
	return result


## Reads the real command line and environment.
static func from_os() -> LaunchArgs:
	return parse(OS.get_cmdline_user_args(), OS.get_environment(PASSWORD_ENV))


func plays_with_others() -> bool:
	return play_mode in ["group", "loot", "social"]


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
		"--autocreate":
			autocreate = _character(name, value)
		"--play":
			if value.is_valid_float() and value.to_float() > 0.0:
				play_seconds = value.to_float()
			else:
				errors.append("--play needs a positive number of seconds")
		"--play-out":
			play_directory = _required(name, value)
		"--play-account":
			play_account = _required(name, value)
		"--play-character":
			play_character = _character(name, value)
		"--play-mode":
			if value in ["full", "zone", "voyage", "group", "loot", "social"]:
				play_mode = value
			else:
				errors.append("--play-mode needs full, zone, voyage, group, loot or social")
		"--play-role":
			if value in ["A", "B", "C"]:
				play_role = value
			else:
				errors.append("--play-role needs A, B or C")
		"--play-sync":
			play_sync = _required(name, value)
		"--play-attack":
			if value in ["click", "protocol"]:
				play_attack = value
			else:
				errors.append("--play-attack needs click or protocol")
		"--autowalk":
			if value.is_valid_float() and value.to_float() > 0.0:
				autowalk_seconds = value.to_float()
			else:
				errors.append("--autowalk needs a positive number of seconds")
		"--autorun":
			autorun = true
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


## Name:race_id:class_id
func _character(name: String, value: String) -> Dictionary:
	var parts := value.split(":")
	if parts.size() == 3 and parts[1].is_valid_int() and parts[2].is_valid_int():
		return {"name": parts[0], "race_id": parts[1].to_int(), "class_id": parts[2].to_int()}
	errors.append("%s needs Name:race_id:class_id" % name)
	return {}


func _required(name: String, value: String) -> String:
	if value.is_empty():
		errors.append("%s needs a value" % name)
	return value
