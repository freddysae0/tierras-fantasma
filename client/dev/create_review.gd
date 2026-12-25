extends Node
## Pictures of the creation of a character: three races, a look with its beard
## and an error. It uses the simulated server and leaves:
## res://dev/create_review.tscn -- --mock --mute --shots=folder

const MockServer := preload("res://dev/mock_server.gd")
const SCREEN := "res://screens/character_create/character_create.tscn"

var _screen: Node
var _folder := ""


func _ready() -> void:
	_folder = Game.args.shots_directory
	Game.args.shots_directory = ""  # or the screen takes its own one and leaves
	Game.args.use_mock = true
	Game.mock_server = MockServer.new()
	Game.open_world().connect_to("127.0.0.1", 7410)
	Game.world.poll()
	_screen = load(SCREEN).instantiate()
	_screen.theme = get_tree().root.theme  # it does not go through a Node
	add_child(_screen)
	await _shot("human", 1, 1)
	_screen.find_child("Name", true, false).text = "Peña"
	_screen.controller.step_appearance("beard", 1)
	await _shot("troll", 6, 6)
	_screen.controller.status_changed.emit("CHAR_NAME_INVALID_LENGTH", true)
	await _shot("undead", 8, 2)
	await _shot("gnome", 4, 7)
	get_tree().quit()


func _shot(shot_name: String, race: int, klass: int) -> void:
	_screen.controller.set_race(race)
	_screen.controller.set_class(klass)
	_screen._preview._time = -0.5  # almost facing us
	await get_tree().create_timer(0.9).timeout
	await RenderingServer.frame_post_draw
	get_viewport().get_texture().get_image().save_png(_folder.path_join("create_%s.png" % shot_name))
