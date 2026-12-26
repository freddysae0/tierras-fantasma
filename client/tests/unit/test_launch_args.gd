extends GutTest
## S7: launch options.


func test_defaults() -> void:
	var args := LaunchArgs.parse(PackedStringArray())
	assert_false(args.use_mock)
	assert_eq(args.auth_url, LaunchArgs.DEFAULT_AUTH_URL)
	assert_eq(args.errors, [] as Array[String])


func test_all_options() -> void:
	var args := LaunchArgs.parse(PackedStringArray([
		"--mock", "--mute", "--auth=https://juego.local:7500/", "--autologin=prueba", "--autochar=Ana",
		"--shots=C:/capturas", "--quit-after=3.5", "--window-position=-1920,40",
	]), "clave")
	assert_true(args.use_mock)
	assert_true(args.mute)
	assert_eq(args.auth_url, "https://juego.local:7500")
	assert_eq(args.autologin_account, "prueba")
	assert_eq(args.autologin_password, "clave")
	assert_eq(args.autochar, "Ana")
	assert_eq(args.shots_directory, "C:/capturas")
	assert_eq(args.quit_after_seconds, 3.5)
	assert_eq(args.window_position, Vector2i(-1920, 40))
	assert_eq(args.errors.size(), 0)


func test_password_only_comes_from_the_environment() -> void:
	var args := LaunchArgs.parse(PackedStringArray(["--autologin=prueba", "--password=x"]))
	assert_eq(args.autologin_password, "")
	assert_eq(args.errors.size(), 2, "unknown --password and missing TF_PASSWORD")


func test_bad_values_are_reported() -> void:
	var args := LaunchArgs.parse(PackedStringArray([
		"--auth=juego.local", "--quit-after=-1", "--window-position=1", "--autochar=", "--nada",
	]))
	assert_eq(args.errors.size(), 5)
	assert_eq(args.auth_url, LaunchArgs.DEFAULT_AUTH_URL, "a bad --auth keeps the default")


func test_play_options() -> void:
	var args := LaunchArgs.parse(PackedStringArray(["--play=600", "--play-out=C:/partida", "--play-account=jugador",
		"--play-character=Ana:1:2", "--play-mode=zone"]), "clave")
	assert_eq(args.errors, [] as Array[String])
	assert_eq(args.play_seconds, 600.0)
	assert_eq(args.play_directory, "C:/partida")
	assert_eq(args.play_character, {"name": "Ana", "race_id": 1, "class_id": 2})
	assert_eq(args.play_mode, "zone")


func test_play_without_what_it_needs_does_not_play() -> void:
	var args := LaunchArgs.parse(PackedStringArray(["--play=600"]), "clave")
	assert_eq(args.play_seconds, 0.0)
	assert_eq(args.errors.size(), 1)


func test_group_play_options() -> void:
	var common := ["--play=600", "--play-out=C:/partida", "--play-account=jugador", "--play-character=Ana:1:2", "--play-mode=group"]
	var args := LaunchArgs.parse(PackedStringArray(common + ["--play-role=B", "--play-sync=C:/partida/sync", "--play-attack=protocol"]), "clave")
	assert_eq(args.errors, [] as Array[String])
	assert_eq([args.play_mode, args.play_role, args.play_sync, args.play_attack], ["group", "B", "C:/partida/sync", "protocol"])
	assert_eq(LaunchArgs.parse(PackedStringArray()).play_attack, "click", "as a player")
	for missing in [["--play-role=B"], ["--play-sync=C:/partida/sync"]]:
		args = LaunchArgs.parse(PackedStringArray(common + missing), "clave")
		assert_eq([args.errors.size(), args.play_seconds], [1, 0.0], "a client alone would wait for nobody")


func test_the_game_about_loot_is_also_with_others() -> void:
	var common := ["--play=600", "--play-out=C:/partida", "--play-account=jugador", "--play-character=Ana:1:2", "--play-mode=loot"]
	assert_eq(LaunchArgs.parse(PackedStringArray(common), "clave").errors.size(), 1)
	assert_true(LaunchArgs.parse(PackedStringArray(common + ["--play-role=B", "--play-sync=C:/partida/sync"]), "clave").plays_with_others())
func test_social_play_also_needs_the_other() -> void:
	var common := ["--play=600", "--play-out=C:/partida", "--play-account=jugador", "--play-character=Ana:1:2", "--play-mode=social"]
	assert_eq(LaunchArgs.parse(PackedStringArray(common), "clave").play_seconds, 0.0)
	var args := LaunchArgs.parse(PackedStringArray(common + ["--play-role=A", "--play-sync=C:/partida/sync"]), "clave")
	assert_eq([args.play_mode, args.play_seconds], ["social", 600.0])


func test_bad_group_options_are_reported() -> void:
	assert_eq(LaunchArgs.parse(PackedStringArray(["--play-role=D", "--play-attack=magia", "--play-sync="])).errors.size(), 3)
