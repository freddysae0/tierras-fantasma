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
