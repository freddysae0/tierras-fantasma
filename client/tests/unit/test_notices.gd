extends GutTest
## S61: the messages at the top centre cover no name and no text of the fight,
## and nothing shakes when they come and go (calidad-del-juego.md).

const WorldSession := preload("res://tests/support/world_session.gd")
const TARGET := 900
const OTHER := 901

var session: RefCounted
var screen: Node


func before_each() -> void:
	get_tree().root.size = Vector2i(960, 540)  # without a window it is square
	session = WorldSession.new(self)
	screen = await session.start()
	for guid in screen.view.views.keys():
		if guid != 1:
			session.receive(Opcodes.SMSG_OBJECT_DESTROY, {"guid": guid})


func after_each() -> void:
	session.stop()


## [param tiles]: from our character, who is always at the centre, as they are
## seen: the camera squeezes the ground (WorldTilt).
func _creature(guid: int, art: String, tiles: Vector2) -> EntityView:
	var at: Vector2 = screen.player.position + tiles / Vector2(1.0, WorldTilt.GROUND)
	session.receive(Opcodes.SMSG_OBJECT_CREATE, WorldSession.creature(guid, 0, at.x, at.y))
	var view: EntityView = screen.view.views[guid]
	view.apply_creature_template({"name": "Bandido de los caminos", "sprite_key": art, "subname": "", "rank": 0})
	view.put_art_on()
	return view


func _notices(count: int) -> void:
	for text in ["SPELL_FAILED_NO_POWER", "Estás demasiado lejos.", "No puedes hacerlo mientras te mueves."].slice(0, count):
		screen.hud.errors.show_message(text)


func _remove_notices() -> void:
	for line in screen.hud.errors.get_children():
		line.set_meta("age", ErrorText.SECONDS)


## On screen, from something drawn in the world.
func _seen(world_rect: Rect2) -> Rect2:
	return screen.view.entities.get_global_transform_with_canvas() * world_rect


func _texts() -> Array:
	return get_tree().get_nodes_in_group(FloatingText.GROUP).filter(func(t: Node) -> bool: return not t.is_queued_for_deletion())


## The names and texts that a message touches now.
func _covered() -> Array:
	var found := []
	for line: Control in screen.hud.errors.get_children():
		var notice := line.get_global_transform_with_canvas() * Rect2(Vector2.ZERO, line.size)
		for view: EntityView in screen.view.views.values():
			if view._name_label.is_visible_in_tree() and _seen(view.label_rect()).intersects(notice):
				found.append("the name of %d under %s" % [view.guid, line.text])
		for text: FloatingText in _texts():
			if _seen(text.text_rect()).intersects(notice):
				found.append("%s under %s" % [text.text, line.text])
	return found


func test_no_name_is_covered_and_the_target_keeps_its_own() -> void:
	for count in [1, 3]:
		_notices(count)
		for art in ["mob.highwayman", "mob.plague_rat"]:
			var covered := []
			var lost := 0
			for row in range(-22, 0):  # quarters of a tile, over us
				var target := _creature(TARGET, art, Vector2(0.4, row / 4.0))
				_creature(OTHER, art, Vector2(-2.5, row / 4.0))
				screen.hud.set_target(TARGET)
				for line in screen.hud.errors.get_children():
					line.set_meta("age", 0.0)
				for i in 2:
					await get_tree().process_frame
				covered.append_array(_covered())
				lost += int(not target._name_label.is_visible_in_tree())
				# Between its head or its feet and the name there is no place for anybody else.
				var body := target.body_rect()
				var apart := maxf(body.position.y - target.label_rect().end.y, target.label_rect().position.y - body.end.y)
				assert_lt(apart * WorldTilt.GROUND, 45.0, "%s: the name is far from its owner" % art)
			assert_eq(covered, [], "%d messages, %s" % [count, art])
			assert_eq(lost, 0, "the target keeps its name")


func test_names_do_not_move_when_a_message_comes_or_goes() -> void:
	for tiles in [Vector2(0.3, -3.0), Vector2(0.3, -4.0), Vector2(0.3, -1.0)]:
		var target := _creature(TARGET, "mob.highwayman", tiles)
		screen.hud.set_target(TARGET)
		for i in 3:
			await get_tree().process_frame
		var places := {target._name_label.position: true}
		for round_number in 3:
			_notices(3)
			for i in 4:
				await get_tree().process_frame
				places[target._name_label.position] = true
			_remove_notices()
			for i in 4:
				await get_tree().process_frame
				places[target._name_label.position] = true
		assert_eq(places.size(), 1, "%s: %s" % [tiles, places.keys()])


## One message after another, with a moment in between: the name that does not
## fit does not blink.
func test_a_hidden_name_does_not_blink_between_messages() -> void:
	var other := _creature(OTHER, "mob.highwayman", Vector2(0.3, -3.6))
	_notices(1)
	await get_tree().process_frame
	await get_tree().process_frame
	assert_false(other._name_label.visible)
	_remove_notices()
	for i in 3:
		await get_tree().process_frame
		assert_false(other._name_label.visible, "right after it")
	_notices(1)
	await get_tree().process_frame
	assert_false(other._name_label.visible)
	_remove_notices()
	await wait_seconds(ErrorText.LINGER_SECONDS + 0.3)
	assert_true(other._name_label.visible, "it comes back")


func _hit(guid: int, critical: bool) -> void:
	session.receive(Opcodes.SMSG_DAMAGE_LOG, {"attacker_guid": 1, "victim_guid": guid, "spell_id": 0, "amount": 20,
		"school": 0, "hit_result": Opcodes.AttackHitResult.HIT_NORMAL, "critical": int(critical), "blocked": 0, "overkill": 0})


func test_the_texts_of_the_fight_are_never_covered_nor_far_from_their_owner() -> void:
	for tiles in [Vector2(0.2, -0.8), Vector2(0.3, -2.0), Vector2(0.3, -2.8), Vector2(0.3, -3.6)]:
		var victim := _creature(TARGET, "mob.highwayman", tiles)
		screen.hud.set_target(TARGET)
		var covered := []
		var stuck := 0
		var jumps := 0
		var last := {}
		for frame in 100:
			if frame % 25 == 0:
				_hit(TARGET, frame % 50 == 0)
			if frame == 10 or frame == 60:
				_notices(1 if frame == 10 else 3)  # with texts already in the air
			await get_tree().process_frame
			covered.append_array(_covered())
			for text: FloatingText in _texts():
				for other: FloatingText in _texts():
					stuck += int(other != text and text.text_rect().grow_individual(2.0, -2.0, 2.0, -2.0).intersects(other.text_rect()))
				if last.has(text) and absf(text.position.y - last[text]) * WorldTilt.GROUND > 8.0:
					jumps += 1
				last[text] = text.position.y
				assert_lt(absf(text.text_rect().get_center().y - OverFeet.at(victim, 64.0).y) * WorldTilt.GROUND, 100.0, "far from its owner")
		assert_eq(covered, [], "fight at %s" % tiles)
		assert_eq(stuck, 0, "two numbers side by side do not read as one: %s" % tiles)
		assert_lte(jumps, 6, "each text makes room at most a couple of times: %s" % tiles)
		_remove_notices()
		for text in _texts():
			text.free()
		await wait_seconds(ErrorText.LINGER_SECONDS + 0.2)


## The messages stay on screen and the world goes by under them.
func test_walking_does_not_drag_the_texts_along() -> void:
	for way in [Vector2.DOWN, Vector2.UP]:
		var start: Vector2 = screen.player.position
		_notices(1)
		var text := FloatingText.spawn(screen.view.entities, start * 32.0 + Vector2(0, -170.0 - 20.0 * way.y), "12", Color.WHITE)
		var from := text.position.y
		var covered := []
		for frame in 50:
			screen.player.teleport(start + way * frame * 0.1, 0)
			await get_tree().process_frame
			covered.append_array(_covered())
			if is_instance_valid(text):
				assert_lt(absf(text.position.y - from), 70.0, "frame %d" % frame)
		assert_eq(covered, [], "walking %s" % way)
		screen.player.teleport(start, 0)
		if is_instance_valid(text):
			text.free()


func test_the_messages_stay_where_they_are_expected() -> void:
	_notices(3)
	await wait_process_frames(2)
	var lines: Array = screen.hud.errors.get_children()
	assert_eq(lines.size(), ErrorText.MAX_LINES)
	for line: Control in lines:
		var rect := line.get_global_transform_with_canvas() * Rect2(Vector2.ZERO, line.size)
		assert_almost_eq(rect.get_center().x, 480.0, 1.0)
		assert_between(rect.position.y, 91.0, 150.0)
