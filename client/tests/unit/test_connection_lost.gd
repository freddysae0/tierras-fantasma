extends GutTest
## S39: if the connection with the realm is lost, the player is told, also
## when it happens between two screens and neither is listening yet.


func after_each() -> void:
	if get_tree().current_scene != null:
		get_tree().current_scene.free()
	Game.close_world()
	Game.mock_server = null
	Game.session = {}
	Game.args.use_mock = false


func test_lost_while_the_world_is_loading() -> void:
	_join_realm()
	Game.start_world_backlog()  # entering: no screen is listening
	Game.world.server_disconnect("no_answer")
	await _assert_login_explains_it()


func test_lost_in_the_creation_screen() -> void:
	_join_realm()
	var screen: Node = load("res://screens/character_create/character_create.tscn").instantiate()
	add_child_autofree(screen)
	Game.world.server_disconnect("no_answer")
	await _assert_login_explains_it()


## Joining the realm is the realm list's business: it shows its own message.
func test_lost_before_joining_the_realm_stays_in_the_list() -> void:
	_join_realm()
	Game.session = {}
	Game.world.server_disconnect("refused")
	await wait_process_frames(3)
	assert_null(get_tree().current_scene)


func _join_realm() -> void:
	Game.args.use_mock = true
	Game.mock_server = null
	Game.open_world().connect_to("127.0.0.1", 7410)
	Game.world.poll()
	Game.session = {"realm": {"id": 1}, "character": {"guid": 1}}


func _assert_login_explains_it() -> void:
	await wait_process_frames(5)
	var scene := get_tree().current_scene
	assert_not_null(scene, "a screen has opened")
	if scene == null:
		return
	assert_eq(String(scene.name), "LoginScreen")
	assert_eq(scene._status.text, "LOGIN_DISCONNECTED")
	assert_null(Game.world)
