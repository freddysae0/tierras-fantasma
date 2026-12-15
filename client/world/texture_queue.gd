class_name TextureQueue
extends RefCounted
## Loads textures in the background, one at a time: the character sheets take
## several milliseconds each to read and to send to the graphics card, so
## loading the ones of a whole character in a frame would stop the game.

## Not without a window: the renderer that draws nothing (--headless) cannot
## receive textures from several threads.
var in_background := DisplayServer.get_name() != "headless"

## Keeps the textures until whoever asked for them uses them.
var _loaded := {}  # path -> Texture2D (null if it could not be read)
var _loading := ""


## Asks for the textures (keep calling it every frame); true once all are ready.
func prepare(paths: Array) -> bool:
	if not in_background:
		return true  # whoever uses them loads them
	for path in paths:
		if not _loaded.has(path):
			if _loading == "":
				_loading = path
				ResourceLoader.load_threaded_request(path)
			return false
	return true


## Every frame: picks up the one that was loading.
func collect() -> void:
	if _loading == "" or ResourceLoader.load_threaded_get_status(_loading) == ResourceLoader.THREAD_LOAD_IN_PROGRESS:
		return
	_loaded[_loading] = ResourceLoader.load_threaded_get(_loading)
	_loading = ""


## Forgets the textures already used (the sprites that show them keep them).
func release() -> void:
	_loaded.clear()


## Leaving the world: nothing may be left loading.
func finish() -> void:
	if _loading != "":
		ResourceLoader.load_threaded_get(_loading)
	_loading = ""
	_loaded.clear()
