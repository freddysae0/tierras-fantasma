extends GutTest
## The face tells how each one is doing (S8, S10; personajes-vivos.md).

const WorldSession := preload("res://tests/support/world_session.gd")
const ME := 1

var session: RefCounted
var screen: Node
var me: CharacterPuppet


func before_each() -> void:
	session = WorldSession.new(self)
	screen = await session.start()
	me = (screen.view.views[ME] as EntityView).puppet()


func after_each() -> void:
	session.stop()


func _health(health: int) -> void:
	session.receive(Opcodes.SMSG_UNIT_HEALTH, {"guid": ME, "health": health, "max_health": 100,
			"power_type": 0, "power": 0, "max_power": 0, "secondary_power": 0})
	await get_tree().process_frame


func test_with_little_life_it_looks_worn_out_until_it_heals() -> void:
	await _health(20)
	assert_eq(me._mood(-1.0, 0.0), CharacterFace.Mood.TIRED)
	await _health(80)
	assert_eq(me._mood(-1.0, 0.0), CharacterFace.Mood.CALM)


func test_on_levelling_up_it_smiles_for_a_while() -> void:
	session.receive(Opcodes.SMSG_LEVELUP_VISUAL, {"guid": ME, "new_level": 2})
	await get_tree().process_frame
	assert_eq(me._mood(-1.0, 0.0), CharacterFace.Mood.HAPPY)
	me._time += 5.0
	assert_eq(me._mood(-1.0, 0.0), CharacterFace.Mood.CALM)
