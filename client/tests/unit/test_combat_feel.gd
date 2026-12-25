extends GutTest
## T5, point 4: blows and spells have their effect, their number and their
## flash, and what the enemy casts can be seen (juego-completo.md, S7).

const WorldSession := preload("res://tests/support/world_session.gd")
const WOLF := 2000001

var session: RefCounted
var screen: Node
var fx: CombatFx


func before_each() -> void:
	get_tree().root.size = Vector2i(960, 540)
	session = WorldSession.new(self)
	screen = await session.start()
	fx = screen.systems.fx
	var wolf: Dictionary = WorldSession.creature(WOLF, 2, 34.5, 32.5)
	session.receive(Opcodes.SMSG_OBJECT_CREATE, wolf)
	session.receive(Opcodes.SMSG_UNIT_HEALTH, {"guid": 1, "health": 100, "max_health": 100, "power_type": 0, "power": 0, "max_power": 0, "secondary_power": 0})


func after_each() -> void:
	Settings.set_value("video", "screen_shake", true)
	session.stop()


func _hit(attacker: int, victim: int, amount: int, school: int = 0, spell: int = 0, critical: int = 0) -> void:
	session.receive(Opcodes.SMSG_DAMAGE_LOG, {"attacker_guid": attacker, "victim_guid": victim, "spell_id": spell, "amount": amount,
		"school": school, "hit_result": Opcodes.AttackHitResult.HIT_NORMAL, "critical": critical, "blocked": 0, "overkill": 0})


func _effects() -> Array:
	return screen.view.entities.find_children("*", "FxSprite", true, false).map(func(n: FxSprite) -> String: return n.fx_id)


func test_every_effect_of_the_data_has_its_art() -> void:
	var ids := {}
	for entry in CombatFx.data()["damage_schools"].values():
		ids[entry["impact"]] = true
	for id in CombatFx.data()["weapons"].values():
		ids[id] = true
	for entry in CombatFx.data()["spell_schools"].values() + CombatFx.data()["spells"].values():
		ids[entry.get("flight", "")] = true
		ids[entry.get("on_target", "")] = true
	ids.erase("")
	ids.erase("fx.arrow")  # one for each direction
	for heading in CombatFx.HEADINGS:
		ids["fx.arrow@" + heading] = true
	for id: String in ids:
		assert_false(FxSprite.frames_of(id).is_empty(), id)


func test_a_blow_shows_the_effect_of_its_school() -> void:
	watch_signals(fx)
	_hit(1, WOLF, 9)
	assert_has(_effects(), CombatFx.impact(0, 1), "the weapon of a warrior")
	_hit(1, WOLF, 9, 2)
	assert_has(_effects(), CombatFx.impact(2, 1), "fire")
	assert_ne(CombatFx.impact(0, 1), CombatFx.impact(2, 1))
	assert_signal_emit_count(fx, "landed", 2)


func test_a_miss_has_no_effect_but_has_its_text() -> void:
	session.receive(Opcodes.SMSG_DAMAGE_LOG, {"attacker_guid": 1, "victim_guid": WOLF, "spell_id": 0, "amount": 0, "school": 0,
		"hit_result": Opcodes.AttackHitResult.HIT_MISS, "critical": 0, "blocked": 0, "overkill": 0})
	assert_eq(_effects(), [])
	assert_eq(screen.view.entities.find_children("*", "FloatingText", true, false).size(), 1)


func test_the_numbers_are_told_apart() -> void:
	var hit := {"attacker_guid": 1, "victim_guid": WOLF, "critical": 0, "hit_result": Opcodes.AttackHitResult.HIT_NORMAL, "school": 2}
	assert_eq(CombatFx.number_token(hit, 1), "school_fire")
	hit["critical"] = 1
	assert_eq(CombatFx.number_token(hit, 1), "gold")
	hit["victim_guid"] = 1
	assert_eq(CombatFx.number_token(hit, 1), "error", "what we receive")


func test_only_a_big_blow_shakes_the_camera_and_it_can_be_turned_off() -> void:
	watch_signals(fx)
	_hit(WOLF, 1, 5)
	fx._process(0.01)
	assert_eq(fx._shake, 0.0, "a scratch")
	_hit(WOLF, 1, 30)
	assert_gt(fx._shake, 0.0)
	fx._process(1.0)
	assert_eq(screen.view.camera.offset, Vector2.ZERO, "it ends where it was")
	Settings.set_value("video", "screen_shake", false)
	_hit(WOLF, 1, 30)
	assert_eq(fx._shake, 0.0)
	assert_signal_emit_count(fx, "big_blow", 2, "the sound does not depend on the shake")


func test_the_damage_of_a_spell_waits_for_it_to_arrive() -> void:
	var fire := 0
	for id in SpellState._data:
		if SpellState.info(int(id))["target_type"] == "ENEMY" and CombatFx.spell_effect(int(id))["flight"] != "":
			fire = int(id)
			break
	assert_ne(fire, 0)
	session.receive(Opcodes.SMSG_OBJECT_CREATE, WorldSession.creature(WOLF + 1, 2, 44.5, 32.5))
	session.receive(Opcodes.SMSG_SPELL_GO, {"caster_guid": 1, "cast_id": 1, "spell_id": fire, "targets": [{"guid": WOLF + 1}]})
	_hit(1, WOLF + 1, 9, 2, fire)
	assert_eq(screen.view.entities.find_children("*", "FloatingText", true, false).size(), 0, "still flying")
	fx._pending[0][0] = 0
	fx._process(0.01)
	assert_eq(screen.view.entities.find_children("*", "FloatingText", true, false).size(), 1)


func test_a_creature_flashes_when_hit() -> void:
	var wolf: EntityView = screen.view.views[WOLF]
	_hit(1, WOLF, 9)
	var action := wolf.puppet().action  # the puppet tints itself
	await wait_seconds(0.05)
	assert_gt(action.tint().a, 0.0)
	await wait_seconds(1.0)
	assert_eq(action.tint().a, 0.0, "and it goes")


func test_the_numbers_follow_the_size_of_the_body() -> void:
	var wolf: EntityView = screen.view.views[WOLF]
	wolf.scale = Vector2(2, 2)
	_hit(1, WOLF, 9)
	var number: FloatingText = screen.view.entities.find_children("*", "FloatingText", true, false)[0]
	assert_almost_eq(number.position.y, wolf.position.y - OverFeet.DAMAGE * 2, FloatingText.RISE)


func test_the_target_shows_what_it_casts() -> void:
	screen._set_target(WOLF)
	var bar: UnitCastBar = screen.hud.extras.target_cast
	screen.hud.extras.update()
	assert_false(bar.visible)
	session.receive(Opcodes.SMSG_SPELL_START, {"caster_guid": WOLF, "cast_id": 4, "spell_id": 1001, "target_guid": 1, "cast_time_ms": 2000})
	screen.hud.extras.update()
	assert_true(bar.visible)
	assert_eq(bar._label.text, SpellState.info(1001)["name"])
	session.receive(Opcodes.SMSG_SPELL_FAILED, {"caster_guid": WOLF, "cast_id": 4, "spell_id": 1001, "reason": Opcodes.SpellFailReason.SPELL_FAILED_INTERRUPTED})
	screen.hud.extras.update()
	assert_false(bar.visible)
