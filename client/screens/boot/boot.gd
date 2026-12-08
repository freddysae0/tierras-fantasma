extends Node
## First scene: everything is ready (autoloads, texts, options), so go to the
## login screen. Later it will also check for updates.

const LOGIN_SCREEN := "res://screens/login/login_screen.tscn"


func _ready() -> void:
	Game.change_screen(LOGIN_SCREEN)
