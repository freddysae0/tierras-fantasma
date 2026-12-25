extends GutTest
## The HUD of interfaz-viva.md: each wink says something true.

const WorldSession := preload("res://tests/support/world_session.gd")
const UiAudit := preload("res://dev/ui_audit.gd")
const FOE := 60
const SPELL := 1001

var session: RefCounted
var hud: Hud


func before_each() -> void:
	get_tree().root.size = Vector2i(960, 540)
	session = WorldSession.new(self)
	hud = (await session.start()).hud


func after_each() -> void:
	session.stop()


func _frames(count: int = 2) -> void:
	for i in count:
		await get_tree().process_frame


func _foe(relation: UnitRelation.Kind = UnitRelation.Kind.HOSTILE) -> void:
	session.screen.units.add_unit(WorldSession.creature(FOE, 0, 10.0, 10.0))
	hud.state.unit(FOE)["relation"] = relation
	hud.set_target(FOE)


func _health(guid: int, health: int) -> void:
	session.receive(Opcodes.SMSG_UNIT_HEALTH, {"guid": guid, "health": health, "max_health": 100, "power_type": 0, "power": 0, "max_power": 0, "secondary_power": 0})


func test_a_creature_says_how_it_is_taking_it() -> void:
	_foe()
	for step: Array in [[100, "Tranquilo"], [50, "Mosqueado"], [10, "Se arrepiente de todo"], [0, "Criando malvas"]]:
		_health(FOE, step[0])
		assert_eq(hud.target_frame._mood.text, step[1])
		assert_true(hud.target_frame._mood.visible)


func test_our_friends_have_no_mood() -> void:
	_foe(UnitRelation.Kind.ALLY)
	_health(FOE, 10)
	assert_false(hud.target_frame._mood.visible)
	assert_eq(UnitFrame.mood_key(hud.state.unit(1)), "", "nor we")


func test_the_eyelids_open_as_the_cooldown_ends() -> void:
	hud.spells.known.assign([SPELL])
	session.receive(Opcodes.SMSG_COOLDOWN, {"spell_id": SPELL, "duration_ms": 1000, "category_id": 0, "gcd_ms": 0})
	var asleep: float = hud.action_bar.lid_closed(SPELL)
	assert_gt(asleep, 0.9)
	await wait_seconds(0.5)
	assert_lt(hud.action_bar.lid_closed(SPELL), asleep)
	assert_gt(hud.action_bar.lid_closed(SPELL), 0.0)
	await wait_seconds(0.7)
	assert_eq(hud.action_bar.lid_closed(SPELL), 0.0, "awake")


func test_the_global_cooldown_is_only_a_blink() -> void:
	session.receive(Opcodes.SMSG_COOLDOWN, {"spell_id": SPELL, "duration_ms": 0, "category_id": 0, "gcd_ms": 1500})
	assert_between(hud.action_bar.lid_closed(SPELL), 0.1, ActionBar.BLINK)
	assert_eq(hud.spells.own_cooldown_left(SPELL), 0.0, "without a number")


func test_the_bell_wakes_up_little_by_little() -> void:
	assert_eq(BellView.mood_for(7200, false), BellView.Mood.SLEEP)
	assert_eq(BellView.mood_for(1800, false), BellView.Mood.PEEK)
	assert_eq(BellView.mood_for(300, false), BellView.Mood.AWAKE)
	assert_eq(BellView.mood_for(0, true), BellView.Mood.RING)
	await wait_seconds(0.4)
	assert_true(hud.bell.visible)
	assert_eq(hud.bell.mood, BellView.Mood.SLEEP, "two hours to go")


func test_the_snail_walks_to_the_end_of_the_experience() -> void:
	var state := {"level": 5, "max_level": 60, "xp": 0, "xp_to_next": 1000, "rest_xp": 0, "rest_state": 0}
	session.receive(Opcodes.SMSG_XP_STATE, state)
	await _frames()
	var start: float = hud.xp_bar.snail_rect().position.x
	state["xp"] = 1000
	session.receive(Opcodes.SMSG_XP_STATE, state)
	await wait_seconds(4.0)
	assert_gt(hud.xp_bar.snail_rect().position.x, start + 300.0)
	assert_lte(hud.xp_bar.snail_rect().end.x, hud.xp_bar.size.x + 1.0, "it does not leave the road")


func test_the_rabbit_brings_the_messages() -> void:
	assert_false(hud.herald.is_out())
	hud.errors.show_message("LOOT_TOO_FAR")
	assert_true(hud.herald.is_out())
	assert_true(hud.herald.angry)
	hud.errors.show_message("WORLD_LOGOUT_WAIT", "gold")
	assert_false(hud.herald.angry, "that one is good news")
	for line in hud.errors.get_children():
		line.free()
	await _frames()
	assert_false(hud.herald.is_out())


func test_the_things_say_the_key_of_the_player() -> void:
	var sack: ObjectButton = hud.find_child("BagsButton", true, false)
	assert_eq(sack.key_text(), "I")
	sack.pressed.emit()
	assert_true(hud.bags_window.visible)


func test_the_pieces_of_the_corner_do_not_touch() -> void:
	hud.set_zone("Una comarca con un nombre larguísimo")
	await wait_seconds(0.4)
	var map: Rect2 = hud.minimap.get_global_rect()
	var sign_rect: Rect2 = hud._zone.get_global_rect()
	var time := UiAudit._text_rect(hud._bell, hud._bell.text)
	assert_false(sign_rect.intersects(map))
	assert_false(sign_rect.intersects(time))
	assert_false(sign_rect.intersects(hud.bell.get_global_rect()))
	assert_lte(sign_rect.end.x, 960.0)
	assert_lte(UiAudit._text_rect(hud._bell_note, hud._bell_note.text).end.x, 960.0)


func test_the_credits_name_the_authors_of_the_fonts() -> void:
	var text := Credits.read()
	for words in ["Baloo 2", "Grenze Gotisch", "OFL 1.1", "Ek Type", "Omnibus-Type"]:
		assert_true(text.contains(words), words)
