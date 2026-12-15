class_name WorldController
extends RefCounted
## World messages from the worldserver: which chunks are near (asking only for
## those not cached), chunk data, entities entering, moving and leaving the
## view, and the acknowledgements of our own movement.

signal chunks_announced(map_id: int, wanted: Array)
signal chunk_ready(fields: Dictionary)
signal object_created(fields: Dictionary)
signal object_destroyed(guid: int)
signal object_moved(fields: Dictionary)
signal move_acknowledged(fields: Dictionary)

## func(cx, cy, version) -> bool: whether the screen already has that chunk,
## so announced chunks on screen are not even read from disk again.
var is_loaded: Callable = func(_cx: int, _cy: int, _version: int) -> bool: return false

## Read and write the disk in other threads (a chunk takes up to 10 ms): the
## chunks then arrive through poll(), which has to be called every frame.
var in_background := false

var world: Transport
var cache: ChunkCache
var log_event: Callable = func(_event: String, _fields: Dictionary) -> void: pass
var chunks_from_cache := 0
var chunks_downloaded := 0

var _dispatcher := PacketDispatcher.new()
var _requested_at := {}  # "cx:cy" -> msec
var _wanted := {}  # "cx:cy" of the last announcement
var _wanted_map := 0
var _jobs: Array[DiskJob] = []


func _init(world_connection: Transport, chunk_cache: ChunkCache = null) -> void:
	world = world_connection
	cache = chunk_cache if chunk_cache != null else ChunkCache.new()
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.register(Opcodes.SMSG_CHUNK_AVAILABLE, _on_available)
	_dispatcher.register(Opcodes.SMSG_CHUNK_DATA, _on_chunk)
	_dispatcher.register(Opcodes.SMSG_OBJECT_CREATE, func(f: Dictionary) -> void: object_created.emit(f))
	_dispatcher.register(Opcodes.SMSG_OBJECT_DESTROY, func(f: Dictionary) -> void: object_destroyed.emit(f["guid"]))
	_dispatcher.register(Opcodes.SMSG_MOVE_UPDATE, func(f: Dictionary) -> void: object_moved.emit(f))
	_dispatcher.register(Opcodes.SMSG_MOVE_ACK, func(f: Dictionary) -> void: move_acknowledged.emit(f))
	world.packet_received.connect(_on_packet)


## Every frame: hands over the chunks already read from the disk.
func poll() -> void:
	for job in _jobs.duplicate():
		if WorkerThreadPool.is_task_completed(job.task):
			WorkerThreadPool.wait_for_task_completion(job.task)
			_jobs.erase(job)
			_finish(job)


## Leaving the world: stops listening and waits for the disk.
func close() -> void:
	if world.packet_received.is_connected(_on_packet):
		world.packet_received.disconnect(_on_packet)
	_dispatcher.close()
	for job in _jobs:
		WorkerThreadPool.wait_for_task_completion(job.task)
	_jobs.clear()


## Packets that arrived before this controller existed (right after
## SMSG_LOGIN_VERIFY_WORLD) can be replayed here.
func replay(packets: Array) -> void:
	for p in packets:
		_on_packet(p[0], p[1])


func _on_packet(opcode: int, payload: PackedByteArray) -> void:
	_dispatcher.log_event = log_event
	_dispatcher.dispatch(opcode, payload)


func _on_available(fields: Dictionary) -> void:
	var map_id: int = fields["map_id"]
	chunks_announced.emit(map_id, fields["chunks"])
	var job := DiskJob.new()
	job.cache = cache
	job.map_id = map_id
	_wanted_map = map_id
	_wanted.clear()
	for c in fields["chunks"]:
		_wanted["%d:%d" % [c["cx"], c["cy"]]] = true
		if not is_loaded.call(c["cx"], c["cy"], c["version"]):
			job.to_read.append(c)
	_start(job)


func _start(job: DiskJob) -> void:
	if in_background:
		job.task = WorkerThreadPool.add_task(job.run, false, "chunk cache")
		_jobs.append(job)
	else:
		job.run()
		_finish(job)


## The chunks of [param job] are read: shows them and asks for the missing ones.
func _finish(job: DiskJob) -> void:
	var map_id := job.map_id
	var missing := []
	for i in job.to_read.size():
		var c: Dictionary = job.to_read[i]
		if map_id != _wanted_map or not _wanted.has("%d:%d" % [c["cx"], c["cy"]]):
			continue  # the player has moved on since then
		var cached: Variant = job.chunks[i]
		if cached != null:
			chunks_from_cache += 1
			log_event.call("world.chunk_loaded", {"cx": c["cx"], "cy": c["cy"], "cached": true})
			chunk_ready.emit(cached)
		else:
			missing.append({"cx": c["cx"], "cy": c["cy"]})
			_requested_at["%d:%d" % [c["cx"], c["cy"]]] = Time.get_ticks_msec()
	if not missing.is_empty():
		world.send_fields(Opcodes.CMSG_CHUNK_REQUEST, {"map_id": map_id, "chunks": missing})


func _on_chunk(fields: Dictionary) -> void:
	if fields["corners"].size() != TerrainData.CORNERS * TerrainData.CORNERS:
		log_event.call("client.error", {"what": "bad_chunk", "cx": fields["cx"], "cy": fields["cy"]})
		return
	chunks_downloaded += 1
	var job := DiskJob.new()
	job.cache = cache
	job.to_write = fields
	_start(job)
	var key := "%d:%d" % [fields["cx"], fields["cy"]]
	log_event.call("world.chunk_loaded", {"cx": fields["cx"], "cy": fields["cy"], "cached": false,
		"wait_ms": Time.get_ticks_msec() - _requested_at.get(key, Time.get_ticks_msec())})
	_requested_at.erase(key)
	chunk_ready.emit(fields)


## Something to do with the disk cache, run in another thread.
class DiskJob extends RefCounted:
	var cache: ChunkCache
	var map_id := 0
	var to_read: Array = []  # {cx, cy, version}
	var chunks: Array = []  # what was read: its fields, or null if it is not there
	var to_write := {}
	var task := -1

	func run() -> void:
		for c in to_read:
			chunks.append(cache.load_chunk(map_id, c["cx"], c["cy"], c["version"]))
		if not to_write.is_empty():
			cache.save_chunk(to_write)
