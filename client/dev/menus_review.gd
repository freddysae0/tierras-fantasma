extends Node
## Pictures of the screens before the world, with the simulated server:
## res://dev/menus_review.tscn -- --mock --mute --shots=folder

const MockServer := preload("res://dev/mock_server.gd")
const CROWD := [["Peña", 1, 1, 12], ["Grumela", 6, 6, 34], ["Brasa", 3, 7, 60], ["Tilo", 2, 2, 1], ["Osamenta", 8, 9, 22], ["Chispa", 4, 3, 7], ["Roque", 5, 1, 41]]

var _screen: Node
var _folder := ""


func _ready() -> void:
	_folder = Game.args.shots_directory
	Game.args.shots_directory = ""  # or the screens take their own ones and leave
	Game.args.use_mock = true
	Game.mock_server = MockServer.new()
	await _login()
	await _realms()
	await _characters()
	get_tree().quit()


func _login() -> void:
	_open("login/login_screen")
	_screen._account.text = "prueba"
	await _shot("login")
	_screen._password.text = "prueba"
	_screen._password.grab_focus()
	await _shot("login_asleep")
	_screen._password.text = ""
	_screen.controller.status_changed.emit("LOGIN_INVALID_CREDENTIALS", true)
	await _shot("login_error", 0.25)
	_screen._set_registering(true)
	await _shot("register", 1.4)
	_screen._show_credits()
	await _shot("credits", 0.4)


func _realms() -> void:
	await Game.auth_api().logon("prueba", "prueba")  # or the list sends us back
	_open("realm_list/realm_list")
	_screen._auto_enter = false
	await get_tree().create_timer(0.5).timeout  # the answer of the simulated server
	_screen._on_realms([_realm(1, "Brumaria", 3, 1, 3), _realm(2, "Trapisonda", 2, 3, 0), _realm(3, "Velo Gris (pruebas)", 1, 0, 1), _realm(4, "Antilia", 0, 2, 1)])
	await _shot("realms")


func _realm(id: int, realm_name: String, status: int, population: int, characters: int) -> Dictionary:
	return {"id": id, "name": realm_name, "status": status, "population": population, "characters": characters}


func _characters() -> void:
	Game.open_world().connect_to("127.0.0.1", 7410)
	Game.world.poll()
	_open("character_select/character_select")
	_screen._on_characters([], 0)
	await _shot("select_nobody")
	var list := []
	for i in CROWD.size():
		var c: Array = CROWD[i]
		list.append({"guid": i + 1, "name": c[0], "race_id": c[1], "class_id": c[2], "level": c[3], "zone_id": 1, "body_type": 0, "skin_tone": 0,
			"head": 0, "hair_style": i % 4, "hair_color": i, "beard": 0, "at_login": 0, "banned": 0, "purge_at": 1 if i == 3 else 0})
	_screen._on_characters(list, 1)
	await _shot("select_seal")
	_screen._select(list[1])
	await _shot("select_veil", 1.6)
	_screen._ask_delete()
	await _shot("select_delete", 0.4)


func _open(path: String) -> void:
	if _screen != null:
		_screen.free()
	_screen = load("res://screens/%s.tscn" % path).instantiate()
	_screen.theme = get_tree().root.theme  # it does not go through a Node
	add_child(_screen)


func _shot(shot_name: String, wait := 1.1) -> void:
	await get_tree().create_timer(wait).timeout
	await RenderingServer.frame_post_draw
	get_viewport().get_texture().get_image().save_png(_folder.path_join("hud_%s.png" % shot_name))
