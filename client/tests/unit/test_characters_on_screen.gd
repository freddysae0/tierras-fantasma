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

func test_nobody_is_cut_on_land() -> void:
	for art: String in CreaturePuppet.cards():
		var view := _view(_fields(5, Opcodes.ObjectType.OBJECT_CREATURE))
		view.apply_creature_template({"name": "", "sprite_key": art})
		assert_false(view._clip.clip_contents, art)
	for race in range(1, 9):
		assert_false(_view(_fields(5, PLAYER, race))._clip.clip_contents, "race %d" % race)


## In the water only the bottom edge of the box cuts: the others stay far away.
func test_the_water_box_is_bigger_than_any_body() -> void:
	for art: String in CreaturePuppet.cards():
		var view := _view(_fields(5, Opcodes.ObjectType.OBJECT_CREATURE))
		view.apply_creature_template({"name": "", "sprite_key": art})
		var body: Vector2 = view._preview.body_size
		assert_lt(body.x / 2.0 + 40.0, EntityView.CLIP.x / 2.0, art)
		assert_lt(body.y + 40.0, EntityView.CLIP.y, art)


func test_the_water_still_hides_the_legs_and_gives_them_back() -> void:
	var view := _view(_fields(5, PLAYER))
	view.set_swimming(true)
	assert_true(view._clip.clip_contents)
	assert_almost_eq(view._clip.size.y, EntityView.CLIP.y - EntityView.SUBMERGE_PX, 0.01)
	view.set_swimming(false)
	assert_false(view._clip.clip_contents, "the soles are under the position")


# --- S23: fighting and dying ------------------------------------------------------------

const NONE := UnitAction.Kind.NONE
const ATTACK := UnitAction.Kind.ATTACK
const CAST := UnitAction.Kind.CAST
const HURT := UnitAction.Kind.HURT
const DEATH := UnitAction.Kind.DEATH


func _puppet(guid: int) -> Puppet:
	return screen.view.views[guid]._preview


## What it does during [param seconds], without repeating.
func _deeds_during(guid: int, seconds: float) -> Array:
	var deeds := []
	for i in int(seconds * 60):
		_puppet(guid)._process(1.0 / 60.0)
		if deeds.is_empty() or deeds.back() != _puppet(guid).action.kind:
			deeds.append(_puppet(guid).action.kind)
	return deeds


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


func test_everybody_strikes_when_it_attacks_and_stands_again() -> void:
	await _enter_world()
	for type in [PLAYER, NPC, Opcodes.ObjectType.OBJECT_CREATURE]:
		await _see(800 + type, type)
		_hit(800 + type, 1, 0)
		assert_eq(_deeds_during(800 + type, 1.0), [ATTACK, NONE], "type %d" % type)


func test_a_hit_shows_on_who_takes_it() -> void:
	await _enter_world()
	await _see(800)
	_hit(1, 800, 5)
	assert_eq(_deeds_during(800, 0.1), [HURT], "it is squashed")
	assert_gt(_puppet(800).action.tint().a, 0.1, "with a flash")
	assert_eq(_deeds_during(800, 1.0).back(), NONE)
	assert_eq(_puppet(800).action.tint().a, 0.0)
	_hit(1, 800, 0)
	assert_eq(_deeds_during(800, 0.3), [NONE], "a miss does not hurt")


func test_a_hit_does_not_cut_our_swing() -> void:
	await _enter_world()
	_hit(ME, 800, 0)
	_hit(800, ME, 3)
	assert_eq(_deeds_during(ME, 1.0), [ATTACK, NONE])


func test_a_long_spell_keeps_the_arms_up_until_it_goes() -> void:
	await _enter_world()
	await _see(800)
	session.receive(Opcodes.SMSG_SPELL_START, {"caster_guid": 800, "cast_id": 1, "spell_id": 999999, "target_guid": 1, "cast_time_ms": 3000})
	_deeds_during(800, 1.0)
	for i in 15:
		_deeds_during(800, 0.1)
		assert_eq(_puppet(800).action.cast_lift(), 1.0, "arms up")
	session.receive(Opcodes.SMSG_SPELL_GO, {"caster_guid": 800, "cast_id": 1, "spell_id": 999999, "targets": []})
	_deeds_during(800, 0.2)
	assert_between(_puppet(800).action.cast_lift(), 0.05, 0.95, "arms going down")
	assert_eq(_deeds_during(800, 1.0).back(), NONE)


func test_an_interrupted_spell_lowers_the_arms_and_a_lost_one_too() -> void:
	await _enter_world()
	await _see(800)
	var start := {"caster_guid": 800, "cast_id": 1, "spell_id": 999999, "target_guid": 1, "cast_time_ms": 2000}
	session.receive(Opcodes.SMSG_SPELL_START, start)
	_deeds_during(800, 0.8)
	session.receive(Opcodes.SMSG_SPELL_FAILED, {"caster_guid": 800, "cast_id": 1, "spell_id": 999999, "reason": 0})
	assert_eq(_deeds_during(800, 0.1), [NONE])
	session.receive(Opcodes.SMSG_SPELL_START, start)
	assert_eq(_deeds_during(800, 4.0), [CAST, NONE], "even if the end never arrives")


func test_instant_spells_raise_the_arms_and_weapon_skills_swing() -> void:
	await _enter_world()
	await _see(800)
	session.receive(Opcodes.SMSG_SPELL_GO, {"caster_guid": 800, "cast_id": 1, "spell_id": 999999, "targets": []})
	assert_eq(_deeds_during(800, 1.0), [CAST, NONE])
	session.receive(Opcodes.SMSG_SPELL_GO, {"caster_guid": 800, "cast_id": 1, "spell_id": 1001, "targets": [{"guid": 1}]})
	assert_eq(_deeds_during(800, 1.0), [ATTACK, NONE], "Tajo is a blow")


func test_the_dead_fall_stay_down_and_stand_up_when_they_come_back() -> void:
	await _enter_world()
	await _see(800)
	_health(800, 0)
	session.receive(Opcodes.SMSG_UNIT_DIED, {"guid": 800, "killer_guid": 1})
	_deeds_during(800, 0.2)
	assert_between(_puppet(800).action.progress(DEATH), 0.1, 0.9, "falling")
	assert_eq(_deeds_during(800, 1.5), [DEATH])
	_hit(1, 800, 5)
	assert_eq(_deeds_during(800, 1.0), [DEATH], "and stays down")
	assert_eq(_puppet(800).action.progress(DEATH), 1.0, "it does not fall twice")
	_health(800, 50)
	assert_eq(_deeds_during(800, 0.2), [NONE], "alive: standing")
	assert_eq(_puppet(800).modulate, Color.WHITE)


func test_our_own_character_falls_and_stands_up_as_a_spirit_and_alive() -> void:
	await _enter_world()
	screen.death._change_state(DeathController.State.DEAD)
	assert_eq(_deeds_during(ME, 1.5).back(), DEATH)
	screen.death._change_state(DeathController.State.GHOST)
	assert_eq(_deeds_during(ME, 0.2).back(), NONE, "a spirit stands")
	screen.death._change_state(DeathController.State.DEAD)
	_deeds_during(ME, 1.5)
	screen.death._change_state(DeathController.State.ALIVE)
	assert_eq(_deeds_during(ME, 0.2).back(), NONE)


func test_who_was_already_dead_is_seen_lying_at_once() -> void:
	await _enter_world()
	session.receive(Opcodes.SMSG_OBJECT_CREATE, _fields(800, PLAYER))
	_health(800, 0)
	await _frames()
	while screen.view.views[800].needs_art():
		await get_tree().process_frame
	assert_eq(_puppet(800).action.progress(DEATH), 1.0)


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
	assert_true(drawing is CreaturePuppet)
	assert_eq((drawing as CreaturePuppet).key, (_puppet(801) as CreaturePuppet).key)
	assert_false(screen.hud.target_frame.portrait.provisional)


func test_the_target_frame_shows_the_npc_with_its_clothes() -> void:
	await _enter_world()
	session.receive(Opcodes.SMSG_OBJECT_CREATE, _fields(802, NPC).merged({"template_id": 4}, true))
	await _frames(10)
	await _portrait_of(802)
	await _frames(10)
	var shown: CharacterPuppet = screen.hud.target_frame.portrait.drawing
	assert_true(shown.appearance.has("outfit"), "an NPC wears its trade")
	assert_eq(shown._wear, (_puppet(802) as CharacterPuppet)._wear)


## A player has the portrait of the creation of characters; its puppet is only
## for the world.
func test_the_frame_of_a_player_shows_its_portrait() -> void:
	await _enter_world()
	session.receive(Opcodes.SMSG_OBJECT_CREATE, _fields(804, PLAYER, 5).merged({"hair_style": 3, "hair_color": 2}, true))
	await _portrait_of(804)
	await _frames(10)
	var portrait: UnitPortrait = screen.hud.target_frame.portrait
	assert_true(portrait.drawing is Sprite2D)
	var tall := roundi(UnitPortrait.DIAMETER * UnitPortrait.PLAYER_TALL * PortraitArt.FIGURE_DETAIL)
	var look := {"hair_style": 3, "hair_color": 2}
	assert_eq((portrait.drawing as Sprite2D).texture, PortraitArt.picture(5, look, tall))
	assert_true(_puppet(804) is CharacterPuppet)
	_health(804, 0)
	await _frames(10)
	assert_eq((portrait.drawing as Sprite2D).texture, PortraitArt.picture(5, look, tall, true), "the dead have their eyes shut")
	assert_true(screen.hud.player_frame.portrait.drawing is Sprite2D, "and ours too")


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

## Walks [param tiles] at [param speed] tiles/s; returns the pixels it says it has walked.
func _walk(view: EntityView, speed: float, tiles: float) -> float:
	var at := view.tile_position()
	for i in int(tiles / speed * 60.0):
		at.x += speed / 60.0
		view.set_local_position(at, 2)
		view._preview._process(1.0 / 60.0)
	return view._preview.walked


## The legs go by the pixels walked, not by the time: so they never slide.
func test_the_legs_follow_the_ground_at_any_speed() -> void:
	for speed in [1.5, 4.0, 6.4]:
		assert_almost_eq(_walk(_view(_fields(5, PLAYER)), speed, 10.0), 10.0 * TerrainData.TILE_PIXELS, 6.0, "at %.1f tiles/s" % speed)


func test_every_creature_has_a_stride_of_its_size() -> void:
	for art: String in CreaturePuppet.cards():
		var puppet := CreaturePuppet.new()
		add_child_autofree(puppet)
		puppet.setup_creature(0, art)
		assert_between(puppet.stride(), 6.0, 160.0, art)


func test_standing_still_stops_the_legs() -> void:
	var view := _view(_fields(5, PLAYER))
	_walk(view, 4.0, 2.0)
	view._preview.moving = false
	view._preview._process(0.1)
	assert_eq(view._preview.walked, 0.0)


## It turns to where it really goes, also in diagonal, and little by little.
func test_it_looks_where_it_goes() -> void:
	var view := _view(_fields(5, PLAYER))
	var at := view.tile_position()
	for i in 60:
		at += Vector2(1, 1).normalized() * 4.0 / 60.0
		view.set_local_position(at, 2)
		view._preview._process(1.0 / 60.0)
	assert_almost_eq(view._preview._yaw, PI / 4, 0.1)
