extends GutTest
## S68 and S69: the colour of a unit says what it is to us, and the right click
## attacks the enemies, players too (calidad-del-juego.md).

const WorldSession := preload("res://tests/support/world_session.gd")
const MockServer := preload("res://dev/mock_server.gd")
const PLAYER := Opcodes.ObjectType.OBJECT_PLAYER
const NPC := Opcodes.ObjectType.OBJECT_NPC
const CREATURE := Opcodes.ObjectType.OBJECT_CREATURE
const NODE := Opcodes.ObjectType.OBJECT_GAMEOBJECT
const SEAL := 1  # ours: Peña, human, level 12
const VEIL := 2
const ORC := 5
const UNKNOWN := 77  # a template the simulated server does not know
## The "SWING_CANT_ATTACK" of an enemy player.
const PVP_NOTICE := "COMBAT_CANT_ATTACK_PLAYER"

var session: RefCounted
var screen: Node
var server: MockServer


func before_each() -> void:
	session = WorldSession.new(self)
	screen = await session.start()
	server = Game.mock_server
	for guid in screen.view.views.keys():
		if guid != 1:
			session.receive(Opcodes.SMSG_OBJECT_DESTROY, {"guid": guid})
	server.npcs.clear()
	# The templates arrive when the test says.
	server.overrides[Opcodes.CMSG_CREATURE_QUERY] = func(_f: Dictionary, _conn: Dictionary) -> Array: return []


func after_each() -> void:
	session.stop()


## Someone comes into sight, and the simulated server knows about them too.
func _appears(guid: int, type: int, faction: int, template_id: int = 0, level: int = 12, tiles := Vector2(1, 0)) -> EntityView:
	var at: Vector2 = screen.player.position + tiles
	var f := WorldSession.creature(guid, template_id, at.x, at.y)
	f.merge({"type": type, "faction": faction, "race_id": {0: 0, SEAL: 1, VEIL: ORC}[faction], "level": level}, true)
	var npc := f.duplicate()
	npc.merge({"map_id": screen.view.map_id, "home": at, "direction": 0, "fixed": true})
	server.npcs.append(npc)
	Game.world.conn["visible"][guid] = true
	session.receive(Opcodes.SMSG_OBJECT_CREATE, f)
	return screen.view.views[guid]


func _template(entry: int, disposition: int) -> void:
	var t: Dictionary = server._creature_template(entry)
	t.merge({"found": 1, "name": "Ciervo", "sprite_key": "mob.wolf", "disposition": disposition}, true)
	session.receive(Opcodes.SMSG_CREATURE_QUERY_RESPONSE, t)


func _click(e: EntityView) -> void:
	screen._right_click(e.tile_position() + Vector2(0, -0.5))
	Game.world.poll()


## "rojo", "amarillo", "verde" or "": what the player would call it.
func _colour(c: Color) -> String:
	if c.s < 0.6:
		return ""
	if c.h < 0.05 or c.h > 0.95:
		return "rojo"
	if c.h > 0.1 and c.h < 0.18:
		return "amarillo"
	return "verde" if c.h > 0.22 and c.h < 0.45 else ""


## The colour in the world, in the frame and in both maps; they have to agree.
func _colour_of(e: EntityView) -> String:
	screen.hud.set_target(e.guid)
	screen.hud.minimap.player_position = screen.player.position
	screen.hud.map_window.player_position = screen.player.position
	var seen := [_colour(e._name_label.modulate), _colour(screen.hud.target_frame._name.modulate)]
	for map in [screen.hud.minimap, screen.hud.map_window]:
		for dot in map.dots():
			if dot["guid"] == e.guid:
				seen.append(_colour(dot["color"]))
	assert_eq(seen, [seen[0], seen[0], seen[0], seen[0]], "name, frame, minimap and map")
	return seen[0]


# --- S68: colours -------------------------------------------------------------------

func test_players_by_faction() -> void:
	assert_eq(_colour_of(_appears(900, PLAYER, VEIL)), "rojo")
	assert_eq(_colour_of(_appears(901, PLAYER, SEAL)), "verde")


func test_an_enemy_player_is_red_where_it_cannot_be_attacked() -> void:
	server.contested = false
	assert_eq(_colour_of(_appears(900, PLAYER, VEIL, 0, 1)), "rojo")


func test_npcs_by_faction_and_without_one_they_are_friends() -> void:
	_template(UNKNOWN, Opcodes.CreatureDisposition.CREATURE_DEFENSIVE)
	assert_eq(_colour_of(_appears(900, NPC, VEIL, UNKNOWN)), "rojo")
	assert_eq(_colour_of(_appears(901, NPC, SEAL, UNKNOWN)), "verde")
	assert_eq(_colour_of(_appears(902, NPC, 0, UNKNOWN)), "verde")


func test_our_guard_is_a_friend_although_it_attacks_first() -> void:
	_template(UNKNOWN, Opcodes.CreatureDisposition.CREATURE_AGGRESSIVE)
	assert_eq(_colour_of(_appears(900, NPC, SEAL, UNKNOWN)), "verde")


func test_creatures_by_what_the_server_says() -> void:
	for expected in [[70, Opcodes.CreatureDisposition.CREATURE_AGGRESSIVE, "rojo"], [71, Opcodes.CreatureDisposition.CREATURE_DEFENSIVE, "amarillo"],
			[72, Opcodes.CreatureDisposition.CREATURE_PASSIVE, "amarillo"]]:
		_template(expected[0], expected[1])
		assert_eq(_colour_of(_appears(900 + expected[0], CREATURE, 0, expected[0])), expected[2])


func test_a_creature_is_neutral_until_its_template_arrives_and_changes_once() -> void:
	var e := _appears(900, CREATURE, 0, UNKNOWN)
	assert_eq(_colour_of(e), "amarillo")
	_template(UNKNOWN, Opcodes.CreatureDisposition.CREATURE_AGGRESSIVE)
	assert_eq(_colour_of(e), "rojo")
	for i in 5:
		await get_tree().process_frame
		assert_eq(_colour_of(e), "rojo")
	assert_eq(_colour_of(_appears(901, CREATURE, 0, UNKNOWN)), "rojo", "the next one, from the start")


func test_objects_have_none_of_the_three() -> void:
	var e := _appears(900, NODE, 0, 1)
	assert_eq(_colour_of(e), "")
	assert_eq(e._name_label.modulate, UiTheme.color("text"))


func test_the_names_read_over_their_outline() -> void:
	for type_and_faction in [[PLAYER, VEIL], [PLAYER, SEAL], [CREATURE, 0]]:
		var e := _appears(900, type_and_faction[0], type_and_faction[1], UNKNOWN)
		var name_label := e._name_label
		var edge := name_label.get_theme_color("font_outline_color") * name_label.modulate
		var contrast := (_light(name_label.modulate) + 0.05) / (_light(edge) + 0.05)
		assert_gt(contrast, 4.5, _colour(name_label.modulate))
		assert_gt(name_label.get_theme_constant("outline_size"), 0)


func _light(c: Color) -> float:
	var l := c.srgb_to_linear()
	return 0.2126 * l.r + 0.7152 * l.g + 0.0722 * l.b


func test_our_own_frame_keeps_the_colour_of_our_faction() -> void:
	assert_eq(screen.hud.player_frame._name.modulate, UiTheme.color("faction_seal"))


func test_players_and_creatures_are_told_apart_without_the_colour() -> void:
	_template(UNKNOWN, Opcodes.CreatureDisposition.CREATURE_AGGRESSIVE)
	_appears(900, PLAYER, VEIL, 0, 12, Vector2(2, 0))
	_appears(901, CREATURE, 0, UNKNOWN, 12, Vector2(-2, 0))
	await get_tree().process_frame
	for map in [screen.hud.minimap, screen.hud.map_window]:
		var dots: Array = map.dots()
		assert_eq(dots.map(func(d: Dictionary) -> int: return d["guid"]), [901, 900], "players on top, and not us")
		assert_eq(dots.map(func(d: Dictionary) -> bool: return d["player"]), [false, true])
		assert_eq(dots[0]["color"], dots[1]["color"], "both are enemies")


func test_the_simulated_server_says_who_is_aggressive() -> void:
	assert_eq(server._creature_template(1)["disposition"], Opcodes.CreatureDisposition.CREATURE_DEFENSIVE, "boar")
	assert_eq(server._creature_template(2)["disposition"], Opcodes.CreatureDisposition.CREATURE_AGGRESSIVE, "wolf")


# --- S69: right click -----------------------------------------------------------------

func test_right_click_attacks_an_enemy_player() -> void:
	var enemy := _appears(900, PLAYER, VEIL)
	_click(enemy)
	assert_eq(screen.hud.target_frame.guid, 900)
	assert_eq(screen.combat.attacking, 900)
	assert_eq(screen.hud.errors.get_child_count(), 0)


func test_right_click_attacks_an_enemy_npc_and_does_not_talk() -> void:
	var asked: Array = []
	server.overrides[Opcodes.CMSG_GOSSIP_HELLO] = func(f: Dictionary, _conn: Dictionary) -> Array:
		asked.append(f["npc_guid"])
		return []
	_click(_appears(900, NPC, VEIL, UNKNOWN))
	assert_eq(screen.combat.attacking, 900)
	assert_eq(asked, [])


func test_right_click_still_attacks_creatures() -> void:
	for disposition in [Opcodes.CreatureDisposition.CREATURE_AGGRESSIVE, Opcodes.CreatureDisposition.CREATURE_PASSIVE]:
		_template(70 + disposition, disposition)
		_click(_appears(900 + disposition, CREATURE, 0, 70 + disposition, 3, Vector2(1 + disposition, 0)))
		assert_eq(screen.combat.attacking, 900 + disposition)


func test_right_click_only_selects_a_friendly_player() -> void:
	_click(_appears(900, PLAYER, SEAL))
	assert_eq(screen.hud.target_frame.guid, 900)
	assert_eq(screen.combat.attacking, 0)
	assert_eq(screen.hud.errors.get_child_count(), 0, "it has not even asked")


func test_right_click_still_talks_to_our_npcs() -> void:
	var asked: Array = []
	server.overrides[Opcodes.CMSG_GOSSIP_HELLO] = func(f: Dictionary, _conn: Dictionary) -> Array:
		asked.append(f["npc_guid"])
		return []
	for faction in [SEAL, 0]:
		_click(_appears(900 + faction, NPC, faction, UNKNOWN, 12, Vector2(1 + 2 * faction, 0)))
	assert_eq(asked, [901, 900])
	assert_eq(screen.combat.attacking, 0)


func test_the_dead_and_the_spirits_are_not_attacked() -> void:
	var asked: Array = []
	server.overrides[Opcodes.CMSG_ATTACK_START] = func(f: Dictionary, _conn: Dictionary) -> Array:
		asked.append(f["target_guid"])
		return []
	var enemy := _appears(900, PLAYER, VEIL)
	enemy.set_dead(true)
	_click(enemy)
	enemy.set_dead(false)
	enemy.set_ghost(true)
	_click(enemy)
	enemy.set_ghost(false)
	screen.death._change_state(DeathController.State.GHOST)
	_click(enemy)
	assert_eq(asked, [], "nor do we attack as a spirit")
	assert_eq(screen.hud.target_frame.guid, 900, "only selected")


func _notices() -> Array:
	return screen.hud.errors.get_children().map(func(l: Label) -> String: return l.text)


func test_a_refused_attack_on_a_player_says_why() -> void:
	server.contested = false
	_click(_appears(900, PLAYER, VEIL))
	assert_eq(screen.combat.attacking, 0)
	assert_eq(_notices(), [PVP_NOTICE])
	assert_eq(tr(PVP_NOTICE), "Solo podéis luchar en una zona en disputa y con nivel 10 o más.")


func test_a_novice_is_refused_too() -> void:
	_click(_appears(900, PLAYER, VEIL, 0, 9))
	assert_eq(_notices(), [PVP_NOTICE])


func test_other_refusals_keep_their_notice() -> void:
	_template(UNKNOWN, Opcodes.CreatureDisposition.CREATURE_AGGRESSIVE)
	var creature := _appears(900, CREATURE, 0, UNKNOWN)
	server.overrides[Opcodes.CMSG_ATTACK_START] = func(_f: Dictionary, _conn: Dictionary) -> Array:
		return [[Opcodes.SMSG_ATTACK_SWING_ERROR, {"reason": Opcodes.AttackSwingError.SWING_CANT_ATTACK}]]
	_click(creature)
	assert_eq(_notices(), ["SWING_CANT_ATTACK"])


func _enemy_spell() -> int:
	return screen.spells.castable().filter(func(id: int) -> bool: return SpellState.info(id)["target_type"] == "ENEMY")[0]


func test_spells_hurt_an_enemy_player() -> void:
	var enemy := _appears(900, PLAYER, VEIL)
	screen.hud.set_target(900)
	var hits: Array = []
	screen.combat.damage.connect(func(f: Dictionary) -> void: hits.append([f["attacker_guid"], f["victim_guid"]]))
	screen.hud.action_bar.cast_on_target.call(_enemy_spell())
	Game.world.poll()
	assert_eq(hits, [[1, 900]])
	assert_eq(_notices(), [])
	assert_false(enemy.dead)


func test_a_refused_spell_on_a_player_says_why() -> void:
	server.contested = false
	_appears(900, PLAYER, VEIL)
	screen.hud.set_target(900)
	screen.hud.action_bar.cast_on_target.call(_enemy_spell())
	Game.world.poll()
	assert_eq(_notices(), [PVP_NOTICE])


func test_a_spell_refused_by_anyone_else_keeps_its_notice() -> void:
	_appears(900, PLAYER, SEAL)
	screen.hud.set_target(900)
	screen.hud.action_bar.cast_on_target.call(_enemy_spell())
	Game.world.poll()
	assert_eq(_notices(), ["SPELL_FAILED_BAD_TARGET"])
