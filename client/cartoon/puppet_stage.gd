class_name PuppetStage
extends RefCounted
## Shares out the work of drawing a crowd. A pose costs around 0.3 ms: with a
## hundred puppets walking there is no time to work them all out in every frame.
##
## Each puppet asks for its turn when its pose is old. At the end of the frame
## the most urgent ones are worked out, on all the cores at once and only as
## many as fit in the time there is; the others keep their place for the next
## frame. In a crowd everybody moves at fewer frames a second, like the drawings
## of a cartoon, and the game stays smooth.

## Milliseconds of each frame for the poses.
const BUDGET_MS := 3.0
## With fewer than this, telling the other cores costs more than it saves.
const WORTH_SHARING := 4
const AT_LEAST := 4
## Who is hitting or falling goes before who only walks.
const BUSY_FIRST := 4.0

## How long each pose has taken lately, counting that several go at once.
static var pose_ms := 0.3
static var _waiting: Array[Puppet] = []
static var _batch: Array[Puppet] = []


## [param puppet] needs a new pose. It may have to wait for some frames.
## Twice in the same frame is once: two threads must not draw the same one.
static func ask(puppet: Puppet) -> void:
	if puppet.waiting:
		return
	puppet.waiting = true
	if _waiting.is_empty():
		_draw_the_urgent.call_deferred()  # once everybody has asked
	_waiting.append(puppet)


static func _draw_the_urgent() -> void:
	var start := Time.get_ticks_usec()
	_batch.assign(_waiting.filter(func(p: Variant) -> bool: return is_instance_valid(p)))
	for puppet in _batch:
		puppet.waiting = false
	_waiting.clear()
	var fit := maxi(AT_LEAST, int(BUDGET_MS / pose_ms))
	if _batch.size() > fit:
		_batch.sort_custom(func(a: Puppet, b: Puppet) -> bool: return a.urgency() > b.urgency())
		_batch.resize(fit)
	if _batch.is_empty():
		return
	if _batch.size() < WORTH_SHARING:
		for puppet in _batch:
			puppet.pose()
	else:
		var task := WorkerThreadPool.add_group_task(_pose_one, _batch.size(), -1, true, "Poses")
		WorkerThreadPool.wait_for_group_task_completion(task)
	for puppet in _batch:
		puppet.put_pose_on()
	var spent := Time.get_ticks_usec() - start
	pose_ms = lerpf(pose_ms, clampf(spent / 1000.0 / _batch.size(), 0.02, 2.0), 0.1)
	Puppet.drawn += _batch.size()
	Puppet.spent_usec += spent
	_batch.clear()


## In another thread: it only touches the numbers of its own puppet.
static func _pose_one(i: int) -> void:
	_batch[i].pose()
