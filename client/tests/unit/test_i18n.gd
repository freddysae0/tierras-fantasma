extends GutTest
## S4: player texts live in i18n/es.json; scenes only hold keys.

const SCENE_DIRS: Array[String] = ["res://screens", "res://ui"]
const KEY_PATTERN := "^[A-Z][A-Z0-9_]*$"

var texts: Dictionary


func before_all() -> void:
	texts = JSON.parse_string(FileAccess.get_file_as_string("res://i18n/es.json"))
	# Screens expect open connections: use the simulated server.
	Game.args.use_mock = true
	Game.open_world().connect_to("127.0.0.1", 7401)
	Game.world.poll()
	Game.session = {"character": {"name": "Peña"}, "position": {"map_id": 1, "x": 1.0, "y": 2.0}}


func after_all() -> void:
	Game.close_world()
	if Game.auth != null:
		Game.auth.queue_free()
		Game.auth = null
	Game.session = {}
	Game.args.use_mock = false


func test_translation_is_installed() -> void:
	assert_eq(TranslationServer.get_locale(), "es")
	assert_eq(tr("LOGIN_SUBMIT"), "Entrar")


func test_every_key_is_well_formed() -> void:
	var regex := RegEx.create_from_string(KEY_PATTERN)
	for key in texts:
		assert_not_null(regex.search(key), "bad key %s" % key)


func test_scenes_only_use_existing_keys() -> void:
	var regex := RegEx.create_from_string(KEY_PATTERN)
	var checked := 0
	for path in _scene_paths():
		if path.ends_with("boot.tscn"):
			continue  # boot changes screen as soon as it is ready
		var scene: Node = load(path).instantiate()
		add_child_autofree(scene)
		for node in _all_nodes(scene):
			for text in _texts_of(node):
				if text.is_empty():
					continue
				checked += 1
				assert_not_null(regex.search(text), "%s: \"%s\" is not a key" % [path, text])
				assert_true(texts.has(text), "%s: key %s is missing from es.json" % [path, text])
	assert_gt(checked, 0, "found texts to check")


func _texts_of(node: Node) -> Array[String]:
	var result: Array[String] = []
	if node.auto_translate_mode == Node.AUTO_TRANSLATE_MODE_DISABLED:
		return result
	if node is Label or node is Button:
		result.append(node.text)
	if node is LineEdit:
		result.append(node.placeholder_text)  # its text is what the player types (or a remembered account)
	return result


func _all_nodes(root: Node) -> Array[Node]:
	var result: Array[Node] = [root]
	for child in root.get_children():
		result.append_array(_all_nodes(child))
	return result


func _scene_paths() -> Array[String]:
	var result: Array[String] = []
	for dir in SCENE_DIRS:
		_collect(dir, result)
	return result


func _collect(dir: String, result: Array[String]) -> void:
	for name in DirAccess.get_files_at(dir):
		if name.ends_with(".tscn"):
			result.append(dir.path_join(name))
	for sub in DirAccess.get_directories_at(dir):
		_collect(dir.path_join(sub), result)
