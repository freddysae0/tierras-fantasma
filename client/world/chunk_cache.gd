class_name ChunkCache
extends RefCounted
## Disk cache of the chunks the server has sent: the raw SMSG_CHUNK_DATA
## payload in user://cache/chunks/<map>/<cx>_<cy>.bin. A chunk is reused only
## if its version matches the one the server announces.

var root: String


func _init(directory: String = "user://cache/chunks") -> void:
	root = directory


## Fields of the cached chunk if it exists with that version, or null.
func load_chunk(map_id: int, cx: int, cy: int, version: int) -> Variant:
	var path := _path(map_id, cx, cy)
	if not FileAccess.file_exists(path):
		return null
	var fields: Variant = PacketCodec.read_fields(Opcodes.SMSG_CHUNK_DATA, FileAccess.get_file_as_bytes(path))
	if fields == null or fields["version"] != version:
		return null
	return fields


func save_chunk(fields: Dictionary) -> void:
	var path := _path(fields["map_id"], fields["cx"], fields["cy"])
	DirAccess.make_dir_recursive_absolute(path.get_base_dir())
	var file := FileAccess.open(path, FileAccess.WRITE)
	if file != null:
		file.store_buffer(PacketCodec.write_fields(Opcodes.SMSG_CHUNK_DATA, fields))


func clear() -> void:
	_remove_tree(root)


func _path(map_id: int, cx: int, cy: int) -> String:
	return root.path_join(str(map_id)).path_join("%d_%d.bin" % [cx, cy])


func _remove_tree(dir: String) -> void:
	if not DirAccess.dir_exists_absolute(dir):
		return
	for sub in DirAccess.get_directories_at(dir):
		_remove_tree(dir.path_join(sub))
	for file in DirAccess.get_files_at(dir):
		DirAccess.remove_absolute(dir.path_join(file))
	DirAccess.remove_absolute(dir)
