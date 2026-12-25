class_name UiSounds
extends Node
## The sounds of the interface: any button and any window of the game, without
## each one having to know about it.

## Windows made of paper or leather sound like it; the others, like wood.
const WINDOWS := {"BagsWindow": "bag", "QuestWindow": "page", "QuestLogWindow": "page", "SpellbookWindow": "page", "WorldMapWindow": "page"}

var _sfx: SfxPlayer


func _init(sfx: SfxPlayer) -> void:
	name = "UiSounds"
	_sfx = sfx


func _enter_tree() -> void:
	get_tree().node_added.connect(_on_node_added)


func _exit_tree() -> void:
	get_tree().node_added.disconnect(_on_node_added)


func _on_node_added(node: Node) -> void:
	if node is BaseButton:
		if not node.pressed.is_connected(_click):
			node.pressed.connect(_click)
	elif node is GameWindow:
		var toggled := _on_window.bind(node)
		if not node.visibility_changed.is_connected(toggled):
			node.visibility_changed.connect(toggled)


func _click() -> void:
	_sfx.play("ui_click")


func _on_window(window: GameWindow) -> void:
	if not window.is_inside_tree():
		return
	var paper: String = WINDOWS.get(String(window.get_script().get_global_name()), "")
	if paper != "":
		_sfx.play(paper)
	else:
		_sfx.play("ui_open" if window.visible else "ui_close")
