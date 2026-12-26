class_name IconStore
extends RefCounted
## The icons of the windows, read from the disk without stopping the game:
## with a cold disk each one takes about 12 ms, and some more than 100. Another
## thread reads the files and the main thread creates the textures (see
## TextureQueue), a few per frame. An icon is read once per stay in the world.

const PATH := "res://assets/icons/%s.png"
## The ones already redrawn in the style of the world; they go first.
const CARTOON_PATH := "res://assets/ui/skills/%s.svg"
const BUDGET_USEC := 2000

## false: whoever asks for an icon gets it at once (tests).
static var in_background := DisplayServer.get_name() != "headless"

static var _icons := {}  # path -> Texture2D, or null if there is no such icon
static var _waiting := {}  # path -> Array of functions that want it
static var _reading: Array = []
static var _task := -1


static func path_of(icon_key: String) -> String:
	var cartoon := CARTOON_PATH % icon_key
	return cartoon if icon_key != "" and ResourceLoader.exists(cartoon) else PATH % icon_key


## Calls [param use] with the icon (null if there is none): now if it is
## already here, or in a few frames.
static func give(icon_key: String, use: Callable) -> void:
	var path := path_of(icon_key)
	if not in_background and not _icons.has(path):
		_icons[path] = _load(path)
	if _icons.has(path):
		use.call(_icons[path])
		return
	_waiting.get_or_add(path, []).append(use)
	var tree := Engine.get_main_loop() as SceneTree
	if not tree.process_frame.is_connected(_work):
		tree.process_frame.connect(_work)


## Icons still on their way.
static func pending() -> int:
	return _waiting.size()


## Leaving the world: nothing may be left loading.
static func finish() -> void:
	if _task != -1:
		WorkerThreadPool.wait_for_task_completion(_task)
		_task = -1
	_reading.clear()
	_waiting.clear()
	_icons.clear()


static func _work() -> void:
	if _reading.is_empty():
		if _waiting.is_empty():
			(Engine.get_main_loop() as SceneTree).process_frame.disconnect(_work)
			return
		_reading = _waiting.keys()
		_task = WorkerThreadPool.add_task(TextureQueue.read_files.bind(_reading.duplicate()), false, "read icons")
	if _task != -1:
		if not WorkerThreadPool.is_task_completed(_task):
			return
		WorkerThreadPool.wait_for_task_completion(_task)
		_task = -1
	var until := Time.get_ticks_usec() + BUDGET_USEC
	while not _reading.is_empty() and Time.get_ticks_usec() < until:
		var path: String = _reading.pop_front()
		_icons[path] = _load(path)
		var uses: Array = _waiting[path]
		_waiting.erase(path)
		for use: Callable in uses:
			if use.is_valid():
				use.call(_icons[path])


static func _load(path: String) -> Texture2D:
	return load(path) if ResourceLoader.exists(path) else null
