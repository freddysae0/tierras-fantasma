class_name TerrainArt
extends RefCounted
## Prepares the chunks in other threads (plan_chunk) and has what all of them
## share: the ground (CartoonGround) and the pictures of their objects. Those
## threads ask the main one for the textures (fetch), see TextureQueue.

## Work in other threads (false: everything at once, for the tests).
var in_background := DisplayServer.get_name() != "headless"
var ground := CartoonGround.new()

var _plans: Array[ChunkPlan] = []
var _requests_lock := Mutex.new()
var _requests := {}  # path -> Request
var _queue: Array[Request] = []  # not served yet


## A picture that a thread needs and the main one has to load.
class Request extends RefCounted:
	var path := ""
	var texture: Texture2D
	var done := Semaphore.new()


## The world is made while the loading message shows: what takes long only the
## first time is done here.
func _init() -> void:
	CartoonGround.prepare()
	SceneryPuppet.prepare()
	WorldObjectView.prepare()


## Starts preparing a chunk in another thread; collect() says when it is ready.
func plan_chunk(fields: Dictionary) -> ChunkPlan:
	var plan := ChunkPlan.new(fields, self)
	if in_background:
		# A thread of its own: it spends time waiting for the main one, and
		# would keep a place of WorkerThreadPool taken.
		plan.thread = Thread.new()
		plan.thread.start(plan.run)
		_plans.append(plan)
	else:
		plan.run()
		plan.ready = true
	return plan


## Every frame: loads pictures for the threads until [param until]
## (Time.get_ticks_usec), at least one, and marks the finished plans as ready.
func collect(until: int = 0) -> void:
	while _serve() and Time.get_ticks_usec() < until:
		pass
	for plan in _plans.duplicate():
		if not plan.thread.is_alive():
			plan.thread.wait_to_finish()
			plan.ready = true
			_plans.erase(plan)
			if _plans.is_empty():
				_requests.clear()  # what is used is in the plans and the objects


## Stops the plans under way (leaving the world).
func finish() -> void:
	for plan in _plans:
		plan.cancelled = true
	for plan in _plans:
		while plan.thread.is_alive():
			if not _serve():
				OS.delay_usec(200)
		plan.thread.wait_to_finish()
	_plans.clear()


## Loads the next picture a thread has asked for. Only in the main thread.
func _serve() -> bool:
	_requests_lock.lock()
	var request: Request = _queue.pop_front()
	_requests_lock.unlock()
	if request == null:
		return false
	request.texture = load(request.path)
	request.done.post()
	return true


## Asks for textures that fetch() is going to need, without waiting.
func ask(paths: Array) -> void:
	if OS.get_thread_caller_id() == OS.get_main_thread_id():
		return
	_requests_lock.lock()
	var missing := paths.filter(func(path: String) -> bool: return not _requests.has(path))
	_requests_lock.unlock()
	TextureQueue.read_files(missing)
	_requests_lock.lock()
	for path in missing:
		if not _requests.has(path):
			var request := Request.new()
			request.path = path
			_requests[path] = request
			_queue.append(request)
	_requests_lock.unlock()


## A texture of the game, from any thread.
func fetch(path: String) -> Texture2D:
	if OS.get_thread_caller_id() == OS.get_main_thread_id():
		return load(path)
	ask([path])
	_requests_lock.lock()
	var request: Request = _requests[path]
	_requests_lock.unlock()
	request.done.wait()
	request.done.post()  # for the next one who needs it
	return request.texture
