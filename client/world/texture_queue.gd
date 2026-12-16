class_name TextureQueue
extends RefCounted
## Loads textures without stopping the game: another thread reads the files
## (the slow part, if they are not in the memory of the system yet) and the
## main thread creates the textures, one per frame.
##
## Textures are only created in the main thread: with the Compatibility
## renderer, creating them from others gave "uninitialized RID" errors.

## false: whoever uses the textures loads them at once (tests).
var in_background := DisplayServer.get_name() != "headless"

## Keeps the textures until whoever asked for them uses them.
var _loaded := {}  # path -> Texture2D (null if it could not be read)
var _wanted: Array = []  # paths being read by _task
var _task := -1


## Asks for the textures (keep calling it every frame); true once all are ready.
func prepare(paths: Array) -> bool:
	if not in_background:
		return true  # whoever uses them loads them
	var missing := paths.filter(func(path: String) -> bool: return not _loaded.has(path))
	if not missing.is_empty() and _wanted.is_empty():
		_wanted = missing
		_task = WorkerThreadPool.add_task(read_files.bind(missing.duplicate()), false, "read textures")
	return missing.is_empty()


## Every frame: creates the next one, if its file has been read.
func collect() -> void:
	if _wanted.is_empty():
		return
	if _task != -1:
		if not WorkerThreadPool.is_task_completed(_task):
			return
		WorkerThreadPool.wait_for_task_completion(_task)
		_task = -1
	var path: String = _wanted.pop_front()
	_loaded[path] = load(path)


## Forgets the textures already used (the sprites that show them keep them).
func release() -> void:
	_loaded.clear()


## Leaving the world: nothing may be left loading.
func finish() -> void:
	if _task != -1:
		WorkerThreadPool.wait_for_task_completion(_task)
		_task = -1
	_wanted.clear()
	_loaded.clear()


## Reads the imported files of some textures, so the system has them in memory
## when the main thread loads them. From any thread.
static func read_files(paths: Array) -> void:
	for path in paths:
		_read_file(path)


static func _read_file(path: String) -> PackedByteArray:
	var import := ConfigFile.new()
	if import.load(path + ".import") != OK:
		return PackedByteArray()
	return FileAccess.get_file_as_bytes(import.get_value("remap", "path", ""))


## The pixels of an imported picture, without creating a texture: asking the
## graphics card for them stops the game up to 8 ms. From any thread. null if
## it is not a lossless CompressedTexture2D (header of 36 bytes, its format,
## size and mipmaps, and a PNG or WebP preceded by its length; Godot 4.7).
static func read_image(path: String) -> Image:
	var bytes := _read_file(path)
	if bytes.size() < 56 or bytes.slice(0, 4).get_string_from_ascii() != "GST2":
		return null
	var length := bytes.decode_u32(52)
	if bytes.size() < 56 + length:
		return null
	var data := bytes.slice(56, 56 + length)
	var image := Image.new()
	var error := ERR_FILE_UNRECOGNIZED
	match bytes.decode_u32(36):  # CompressedTexture2D.DataFormat
		1: error = image.load_png_from_buffer(data)
		2: error = image.load_webp_from_buffer(data)
	return image if error == OK else null
