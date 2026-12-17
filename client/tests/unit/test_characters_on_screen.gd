extends GutTest
## Q3, A1 to A5: how characters and creatures look in the world
## (calidad-del-juego.md, S22 to S26).

const WorldSession := preload("res://tests/support/world_session.gd")
const PLAYER := Opcodes.ObjectType.OBJECT_PLAYER
const NPC := Opcodes.ObjectType.OBJECT_NPC
const ME := 1

var session: RefCounted
var screen: Node


func _enter_world() -> void:
	session = WorldSession.new(self)
	screen = await session.start()


func after_each() -> void:
	if session != null:
		session.stop()
		session = null


func _fields(guid: int, type: int, race: int = 1, body: int = 0) -> Dictionary:
	var f := WorldSession.creature(guid, 0, 33.0, 33.0)
	f.merge({"type": type, "race_id": race, "body_type": body, "name": "Alguien"}, true)
	return f


func _view(fields: Dictionary) -> EntityView:
	var view := EntityView.new()
	add_child_autofree(view)
	view.setup(fields, false)
	return view


func _frames(count: int = 3) -> void:
	for i in count:
		await get_tree().process_frame


# --- S22: nothing is cut off out of the water ----------------------------------------

## What the water box lets through, in the body's own pixels.
func _visible_area(view: EntityView) -> Rect2:
	if not view._clip.clip_contents:
		return Rect2(-10000, -10000, 20000, 20000)
	return Rect2(-view._preview.position, view._clip.size)


## The drawn pixels of every cell of a sheet put together, in the body's pixels.
func _drawn_area(sprite: Sprite2D) -> Rect2:
	var image := sprite.texture.get_image()
	var cell := Vector2i(image.get_size()) / Vector2i(sprite.hframes, sprite.vframes)
	var all := Rect2i()
	for y in sprite.vframes:
		for x in sprite.hframes:
			var used := image.get_region(Rect2i(Vector2i(x, y) * cell, cell)).get_used_rect()
			if used.has_area():
				all = used if not all.has_area() else all.merge(used)
	return Rect2(Vector2(all.position) + sprite.position, all.size)


func test_creatures_are_drawn_whole_on_land() -> void:
	for file in DirAccess.get_files_at(MobSprite.MOBS_DIR):
		if file.ends_with(".png"):
			var view := _view(_fields(5, Opcodes.ObjectType.OBJECT_CREATURE))
			view.apply_creature_template({"name": "", "sprite_key": file.get_basename()})
			var drawn := _drawn_area((view._preview as MobSprite)._sprite)
			assert_true(_visible_area(view).encloses(drawn), "%s is cut: %s" % [file, drawn])


func test_characters_are_drawn_whole_on_land() -> void:
	for race in [1, 2, 6]:
		var view := _view(_fields(5, PLAYER, race))
		for layer in (view._preview as LpcCharacter)._layers:
			var drawn := _drawn_area(layer)
			assert_true(_visible_area(view).encloses(drawn), "race %d is cut: %s" % [race, drawn])


func test_the_water_still_hides_the_legs_and_gives_them_back() -> void:
	var view := _view(_fields(5, PLAYER))
	view.set_swimming(true)
	assert_almost_eq(_visible_area(view).end.y, -float(EntityView.SUBMERGE_PX), 0.01)
	view.set_swimming(false)
	assert_gt(_visible_area(view).end.y, 4.0, "the soles are 4 pixels under the position")


# --- S23: fighting and dying ------------------------------------------------------------

func _cell(guid: int) -> Vector2i:
	return (screen.view.views[guid]._preview as LpcCharacter)._layers[0].frame_coords


## The rows and columns drawn during [param seconds], without repeating.
func _cells_during(guid: int, seconds: float) -> Array:
	var cells := []
	for i in int(seconds * 60):
		(screen.view.views[guid]._preview as LpcCharacter)._process(1.0 / 60.0)
		if cells.is_empty() or cells.back() != _cell(guid):
			cells.append(_cell(guid))
	return cells


func _see(guid: int, type: int = PLAYER) -> void:
	session.receive(Opcodes.SMSG_OBJECT_CREATE, _fields(guid, type))
	_health(guid, 100)
	await _frames()
	while screen.view.views[guid].needs_art():
		await get_tree().process_frame


func _health(guid: int, health: int) -> void:
	session.receive(Opcodes.SMSG_UNIT_HEALTH, {"guid": guid, "health": health, "max_health": 100, "power_type": 0, "power": 0, "max_power": 0, "secondary_power": 0})


func _hit(attacker: int, victim: int, amount: int) -> void:
	session.receive(Opcodes.SMSG_DAMAGE_LOG, {"attacker_guid": attacker, "victim_guid": victim, "spell_id": 0, "amount": amount,
		"school": 0, "hit_result": 0, "critical": 0, "blocked": 0, "overkill": 0})


func test_a_character_swings_when_it_attacks_and_stands_again() -> void:
	await _enter_world()
	for type in [PLAYER, NPC]:
		await _see(800 + type, type)
		_hit(800 + type, 1, 0)
		var cells := _cells_during(800 + type, 1.0)
		for column in 6:
			assert_has(cells, Vector2i(column, 14), "the swing, facing us (type %d)" % type)
		assert_eq(cells.back(), Vector2i(0, 10), "standing")


func test_a_hit_shows_on_who_takes_it() -> void:
	await _enter_world()
	await _see(800)
	_hit(1, 800, 5)
	var body: Sprite2D = screen.view.views[800]._preview._layers[0]
	var cells := _cells_during(800, 0.1)
	assert_does_not_have(cells, Vector2i(0, 10), "it bends")
	assert_lt(body.self_modulate.g, 1.0, "with a flash")
	assert_eq(_cells_during(800, 1.0).back(), Vector2i(0, 10))
	assert_eq(body.self_modulate, Color.WHITE)
	_hit(1, 800, 0)
	assert_eq(_cells_during(800, 0.3), [Vector2i(0, 10)], "a miss does not hurt")


func test_a_hit_does_not_cut_our_swing() -> void:
	await _enter_world()
	_hit(ME, 800, 0)
	_hit(800, ME, 3)
	var row := LpcCharacter.sheet_row("slash", screen.player.facing)
	assert_has(_cells_during(ME, 1.0), Vector2i(5, row))


func test_a_long_spell_keeps_the_arms_up_until_it_goes() -> void:
	await _enter_world()
	await _see(800)
	session.receive(Opcodes.SMSG_SPELL_START, {"caster_guid": 800, "cast_id": 1, "spell_id": 999999, "target_guid": 1, "cast_time_ms": 3000})
	_cells_during(800, 1.0)
	for cell in _cells_during(800, 1.5):
		assert_eq(cell.y, 2, "casting row")
		assert_between(cell.x, 4, 5, "arms up")
	session.receive(Opcodes.SMSG_SPELL_GO, {"caster_guid": 800, "cast_id": 1, "spell_id": 999999, "targets": []})
	var cells := _cells_during(800, 1.0)
	assert_has(cells, Vector2i(6, 2), "arms down")
	assert_eq(cells.back(), Vector2i(0, 10))


func test_an_interrupted_spell_lowers_the_arms_and_a_lost_one_too() -> void:
	await _enter_world()
	await _see(800)
	var start := {"caster_guid": 800, "cast_id": 1, "spell_id": 999999, "target_guid": 1, "cast_time_ms": 2000}
	session.receive(Opcodes.SMSG_SPELL_START, start)
	_cells_during(800, 0.8)
	session.receive(Opcodes.SMSG_SPELL_FAILED, {"caster_guid": 800, "cast_id": 1, "spell_id": 999999, "reason": 0})
	assert_eq(_cells_during(800, 0.1), [Vector2i(0, 10)])
	session.receive(Opcodes.SMSG_SPELL_START, start)
	assert_eq(_cells_during(800, 4.0).back(), Vector2i(0, 10), "even if the end never arrives")


func test_instant_spells_raise_the_arms_and_weapon_skills_swing() -> void:
	await _enter_world()
	await _see(800)
	session.receive(Opcodes.SMSG_SPELL_GO, {"caster_guid": 800, "cast_id": 1, "spell_id": 999999, "targets": []})
	assert_has(_cells_during(800, 1.0), Vector2i(5, 2))
	session.receive(Opcodes.SMSG_SPELL_GO, {"caster_guid": 800, "cast_id": 1, "spell_id": 1001, "targets": [{"guid": 1}]})
	assert_has(_cells_during(800, 1.0), Vector2i(5, 14), "Tajo is a blow")


func test_the_dead_fall_stay_down_and_stand_up_when_they_come_back() -> void:
	await _enter_world()
	await _see(800)
	_health(800, 0)
	session.receive(Opcodes.SMSG_UNIT_DIED, {"guid": 800, "killer_guid": 1})
	assert_eq(_cells_during(800, 1.5), range(6).map(func(c: int) -> Vector2i: return Vector2i(c, 20)), "falls once")
	_hit(1, 800, 5)
	assert_eq(_cells_during(800, 1.0), [Vector2i(5, 20)], "and stays down")
	_health(800, 50)
	assert_eq(_cells_during(800, 0.2), [Vector2i(0, 10)], "alive: standing")
	assert_eq(screen.view.views[800]._preview.modulate, Color.WHITE)


func test_our_own_character_falls_and_stands_up_as_a_spirit_and_alive() -> void:
	await _enter_world()
	screen.death._change_state(DeathController.State.DEAD)
	assert_eq(_cells_during(ME, 1.5).back(), Vector2i(5, 20))
	screen.death._change_state(DeathController.State.GHOST)
	assert_ne(_cells_during(ME, 0.2).back().y, 20, "a spirit stands")
	screen.death._change_state(DeathController.State.DEAD)
	_cells_during(ME, 1.5)
	screen.death._change_state(DeathController.State.ALIVE)
	assert_ne(_cells_during(ME, 0.2).back().y, 20)


func test_who_was_already_dead_is_seen_lying_at_once() -> void:
	await _enter_world()
	session.receive(Opcodes.SMSG_OBJECT_CREATE, _fields(800, PLAYER))
	_health(800, 0)
	await _frames()
	while screen.view.views[800].needs_art():
		await get_tree().process_frame
	assert_eq(_cells_during(800, 0.1), [Vector2i(5, 20)])


## The server only tells the death of a creature with its health.
func test_a_creature_without_health_is_dead() -> void:
	await _enter_world()
	session.receive(Opcodes.SMSG_OBJECT_CREATE, WorldSession.creature(801, 1, 33.0, 33.0))
	_health(801, 40)
	_health(801, 0)
	assert_true(screen.view.views[801].dead)


func test_another_player_that_walks_after_dying_is_a_spirit() -> void:
	await _enter_world()
	await _see(800)
	_health(800, 0)
	session.receive(Opcodes.SMSG_MOVE_UPDATE, {"guid": 800, "x": 33.1, "y": 33.0, "facing": 2, "moving": 1, "server_tick": 90000})
	assert_true(screen.view.views[800].dead, "the last step before dying, arriving late")
	session.receive(Opcodes.SMSG_MOVE_UPDATE, {"guid": 800, "x": 50.0, "y": 33.0, "facing": 2, "moving": 1, "server_tick": 90001})
	assert_false(screen.view.views[800].dead)
	assert_true(screen.view.views[800].ghost)
	_health(800, 50)
	assert_false(screen.view.views[800].ghost)


## Only ghosts see ghosts (07). One that stands still must not look like a body.
func test_a_ghost_that_stands_still_is_not_a_corpse() -> void:
	await _enter_world()
	session.receive(Opcodes.SMSG_OBJECT_CREATE, _fields(800, PLAYER).merged({"is_ghost": 1}, true))
	_health(800, 0)
	for i in 3:
		await wait_process_frames(1)
	var ghost: EntityView = screen.view.views[800]
	assert_eq([ghost.ghost, ghost.dead], [true, false])
	_health(800, 50)
	assert_eq([ghost.ghost, ghost.dead], [false, false])


# --- S24: the target's portrait ------------------------------------------------------------

func _portrait_of(guid: int) -> Node2D:
	screen.hud.set_target(guid)
	await _frames()
	return screen.hud.target_frame.portrait.drawing


func test_the_target_frame_shows_the_creature_itself() -> void:
	await _enter_world()
	session.receive(Opcodes.SMSG_OBJECT_CREATE, WorldSession.creature(801, 2, 33.0, 33.0))
	var drawing: Node2D = await _portrait_of(801)
	while screen.view.views[801].needs_art():
		await get_tree().process_frame
	await _frames()
	drawing = screen.hud.target_frame.portrait.drawing
	assert_true(drawing is MobSprite)
	assert_eq((drawing as MobSprite)._sprite.texture, screen.view.views[801]._preview._sprite.texture)
	assert_false(screen.hud.target_frame.portrait.provisional)


func test_the_target_frame_shows_the_npc_with_its_clothes() -> void:
	await _enter_world()
	session.receive(Opcodes.SMSG_OBJECT_CREATE, _fields(802, NPC).merged({"template_id": 4}, true))
	await _frames(10)
	await _portrait_of(802)
	await _frames(10)
	var shown: Array = screen.hud.target_frame.portrait.drawing._layers.map(func(l: Sprite2D) -> Texture2D: return l.texture)
	assert_eq(shown, screen.view.views[802]._preview._layers.map(func(l: Sprite2D) -> Texture2D: return l.texture))


func test_the_provisional_portrait_is_only_for_those_without_art() -> void:
	await _enter_world()
	session.receive(Opcodes.SMSG_OBJECT_CREATE, WorldSession.creature(803, 77, 33.0, 33.0))
	await _portrait_of(803)
	await _frames(10)
	assert_true(screen.hud.target_frame.portrait.provisional)
	screen.hud.set_target(0)
	await _frames()
	assert_null(screen.hud.target_frame.portrait.drawing, "nobody selected")


# --- S25: icons keep their shape --------------------------------------------------------------

func _squashed(node: Node, found: Array) -> Array:
	if node is TextureRect and node.texture != null and node.stretch_mode == TextureRect.STRETCH_SCALE:
		var t: Vector2 = node.texture.get_size()
		if absf(node.size.x * t.y - node.size.y * t.x) > 1.0 * t.x:
			found.append("%s %s in %s" % [node.get_path(), t, node.size])
	elif node is InventorySlotView and absf(node.size.x - node.size.y) > 1.0:
		found.append("%s %s" % [node.get_path(), node.size])
	for child in node.get_children():
		_squashed(child, found)
	return found


func test_icons_keep_their_proportions_in_every_window() -> void:
	await _enter_world()
	screen.spells.known.assign(SpellState._data.keys().slice(0, 12).map(func(id: String) -> int: return int(id)))
	screen.hud.spellbook_window.open()
	screen.hud.bags_window.open()
	screen.hud.character_window.open()
	screen.spells.auras[ME] = {0: {"unit_guid": ME, "slot": 0, "spell_id": 1001, "flags": 2, "ends_at": 0}}
	screen.spells.auras_changed.emit(ME)
	await _frames(5)
	assert_eq(_squashed(screen.hud, []), [])


# --- S26: the feet do not slide --------------------------------------------------------------

## Walks [param tiles] at [param speed] tiles/s; returns the walk cycles done.
func _cycles(view: EntityView, speed: float, tiles: float, columns: int) -> float:
	var changes := 0
	var at := view.tile_position()
	var last := -1
	var seconds := tiles / speed
	for i in int(seconds * 60.0):
		at.x += speed / 60.0
		view.set_local_position(at, 2)
		view._preview._process(1.0 / 60.0)
		var sprite: Sprite2D = view._preview._sprite if view._preview is MobSprite else view._preview._layers[0]
		if sprite.frame_coords.x != last:
			changes += 1
		last = sprite.frame_coords.x
	return changes / float(columns)


func test_a_character_takes_the_same_steps_per_tile_at_any_speed() -> void:
	for speed in [2.0, 4.0, 5.0, 6.4]:
		var view := _view(_fields(5, PLAYER))
		var pixels := 20.0 * TerrainData.TILE_PIXELS / _cycles(view, speed, 20.0, 8)
		assert_between(pixels, 40.0, 56.0, "pixels per cycle at %.1f tiles/s: two steps of 25" % speed)


func test_creatures_move_their_legs_as_fast_as_they_go() -> void:
	for art in ["mob.wolf", "mob.boar", "mob.plague_rat", "mob.giant"]:
		var cycles: Array[float] = []
		for speed in [1.5, 3.6]:
			var view := _view(_fields(5, Opcodes.ObjectType.OBJECT_CREATURE))
			view.apply_creature_template({"name": "", "sprite_key": art})
			cycles.append(_cycles(view, speed, 20.0, 4))
		assert_almost_eq(cycles[0], cycles[1], 1.0, "%s: the same steps walking and chasing" % art)
		assert_almost_eq(20.0 * TerrainData.TILE_PIXELS / cycles[0], WalkCycle.pixels_for(art, 64), 4.0)


func test_every_creature_has_its_stride() -> void:
	for file in DirAccess.get_files_at(MobSprite.MOBS_DIR):
		if file.ends_with(".png"):
			assert_true(WalkCycle.knows(file.get_basename()), file)


func test_standing_still_stops_the_legs() -> void:
	var view := _view(_fields(5, PLAYER))
	_cycles(view, 4.0, 2.0, 8)
	view._preview.moving = false
	view._preview._process(0.1)
	assert_eq(view._preview._layers[0].frame_coords, Vector2i(0, 11))
