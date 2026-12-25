extends GutTest
## C5: chat, Breach cycle, health/power/experience, against the simulated server.

const MockServer := preload("res://dev/mock_server.gd")
const TransportMock := preload("res://dev/transport_mock.gd")
const WorldSession := preload("res://tests/support/world_session.gd")
const BELL := WorldSession.NOW + 2 * 3600

var server: RefCounted
var world: Transport
var server_time := 0  # the time of the simulated server, in Unix seconds


func before_each() -> void:
	_start_server(WorldSession.NOW)


func _start_server(at: int) -> void:
	server_time = at
	server = MockServer.new()
	server.clock = func() -> int: return server_time
	world = TransportMock.new(server)
	world.connect_to("127.0.0.1", 7410)
	world.poll()
	world.conn["account"] = "prueba"
	world.conn["state"] = Opcodes.STATE_AUTHENTICATED


func _login(guid: int = 1) -> void:
	world.send_fields(Opcodes.CMSG_PLAYER_LOGIN, {"guid": guid})
	world.poll()


# --- Chat -------------------------------------------------------------------

func test_chat_commands() -> void:
	var chat := ChatController.new(world)
	assert_eq(chat.parse("hola")["chat_type"], Opcodes.ChatMsgType.CHAT_MSG_SAY)
	assert_eq(chat.parse("/y ¡a la Brecha!")["chat_type"], Opcodes.ChatMsgType.CHAT_MSG_YELL)
	var w := chat.parse("/w Bruma ¿vienes?")
	assert_eq([w["chat_type"], w["target_name"], w["text"]], [Opcodes.ChatMsgType.CHAT_MSG_WHISPER, "Bruma", "¿vienes?"])
	var f := chat.parse("/f reunión en la plaza")
	assert_eq(f["chat_type"], Opcodes.ChatMsgType.CHAT_MSG_FACTION)
	assert_eq(chat.parse("sigo en facción")["chat_type"], Opcodes.ChatMsgType.CHAT_MSG_FACTION, "the last type sticks")
	assert_eq(chat.parse("/nada"), {"error": "CHAT_UNKNOWN_COMMAND"})
	assert_eq(chat.parse("/w Bruma"), {"error": "CHAT_WHISPER_USAGE"})
	assert_eq(chat.parse("/r hola"), {"error": "CHAT_RESTRICTED_NO_REPLY_TARGET"})
	assert_eq(chat.parse("x".repeat(256)), {"error": "CHAT_RESTRICTED_TOO_LONG"})
	assert_eq(chat.parse("   "), {})


func test_say_whisper_and_reply_round_trip() -> void:
	_login()
	var chat := ChatController.new(world)
	var lines: Array = []
	var errors: Array = []
	chat.line_added.connect(func(l: Dictionary) -> void: lines.append(l))
	chat.error.connect(func(k: String) -> void: errors.append(k))
	chat.submit("¿Alguien para la Brecha?")
	world.poll()
	assert_eq(lines.size(), 2, "my line and Bruma's answer")
	assert_true(lines[0]["text"].contains("Peña"))
	chat.submit("/w Bruma ¿vienes?")
	world.poll()
	assert_eq(lines.back()["chat_type"], Opcodes.ChatMsgType.CHAT_MSG_WHISPER)
	assert_eq(chat.last_whisper_from, "Bruma")
	assert_eq(chat.parse("/r vale")["target_name"], "Bruma")
	chat.submit("/w Nadie hola")
	world.poll()
	assert_true(lines.back()["text"].contains("Nadie"))
	chat.submit("qué mierda")
	world.poll()
	assert_eq(errors, ["CHAT_RESTRICTED_FILTERED"])


func test_faction_lines_also_go_to_the_faction_tab() -> void:
	var line := {"chat_type": Opcodes.ChatMsgType.CHAT_MSG_FACTION, "channel_id": 0}
	assert_eq(ChatController.tabs_for(line), ["general", "faction"] as Array[String])
	assert_eq(ChatController.tabs_for({"chat_type": Opcodes.ChatMsgType.CHAT_MSG_SAY, "channel_id": 0}), ["general"] as Array[String])


func test_report_a_message() -> void:
	_login()
	var chat := ChatController.new(world)
	var lines: Array = []
	chat.line_added.connect(func(l: Dictionary) -> void: lines.append(l))
	chat.submit("¿Alguien?")
	world.poll()
	var bruma_line: Dictionary = lines.filter(func(l: Dictionary) -> bool: return l["sender"] == "Bruma")[0]
	chat.report(bruma_line["message_id"])
	world.poll()
	assert_eq(lines.back()["chat_type"], ChatController.SYSTEM)


# --- Breach -----------------------------------------------------------------

func test_battle_state_and_choice() -> void:
	_login()  # Peña, level 12, human (Seal)
	var battle := BattleController.new(world)
	var results: Array = []
	battle.choice_result.connect(func(k: String, e: bool) -> void: results.append([k, e]))
	battle.refresh()
	world.poll()
	assert_eq(battle.state["brechas"].size(), 3)
	assert_gt(battle.seconds_left(), 0)
	assert_true(battle.seconds_left() <= 6 * 3600)
	var veil: Dictionary = battle.state["brechas"][0]  # owned by the Veil
	assert_eq(veil["can_attack"], 1)
	assert_eq(veil["can_defend"], 0)
	assert_false(battle.has_choice())
	battle.choose(veil["brecha_id"], Opcodes.BattleSide.BATTLE_SIDE_DEFENSE)
	world.poll()
	assert_eq(results.back(), ["BATTLE_CHOICE_INVALID_BRECHA", true])
	battle.choose(veil["brecha_id"], Opcodes.BattleSide.BATTLE_SIDE_ATTACK)
	world.poll()
	assert_eq(results.back(), ["BATTLE_CHOICE_SAVED", false])
	assert_true(battle.has_choice())
	battle.cancel()
	world.poll()
	assert_eq(results.back(), ["BATTLE_CHOICE_CANCELLED", false])
	assert_false(battle.has_choice())


func test_low_level_cannot_choose() -> void:
	_login(2)  # Gorza, level 3
	var battle := BattleController.new(world)
	var results: Array = []
	battle.choice_result.connect(func(k: String, e: bool) -> void: results.append(k))
	battle.refresh()
	world.poll()
	battle.choose(battle.state["brechas"][1]["brecha_id"], Opcodes.BattleSide.BATTLE_SIDE_ATTACK)
	world.poll()
	assert_eq(results.back(), "BATTLE_CHOICE_LEVEL_TOO_LOW")


## Around a bell, at midnight in Madrid and when its clocks change.
func test_choosing_at_any_time_of_the_day() -> void:
	var open := {"6 h before": BELL - 6 * 3600, "just before it closes": BELL - 301, "the next one is open": BELL, "1 min after": BELL + 60,
		"1 h after": BELL + 3600, "midnight in Madrid": 1797375600, "1 s before it": 1797375599,
		"into summer time": 1774746000, "out of summer time": 1792890000}
	var closed := {"closes": BELL - 300, "1 s before": BELL - 1}
	for moments: Dictionary in [open, closed]:
		for label: String in moments:
			_start_server(moments[label])
			_login()
			var battle := BattleController.new(world)
			var results: Array = []
			battle.choice_result.connect(func(k: String, _e: bool) -> void: results.append(k))
			battle.refresh()
			world.poll()
			battle.choose(1, Opcodes.BattleSide.BATTLE_SIDE_ATTACK)
			world.poll()
			assert_eq(battle.is_open(), moments == open, label)
			assert_eq(results, ["BATTLE_CHOICE_SAVED" if moments == open else "BATTLE_CHOICE_LOCKED"], label)
			assert_between(battle.seconds_left(), 0, 6 * 3600, label)


func test_the_bell_rings_while_we_play() -> void:
	_start_server(BELL - 600)
	_login()
	var battle := BattleController.new(world)
	var results: Array = []
	battle.choice_result.connect(func(k: String, _e: bool) -> void: results.append(k))
	battle.refresh()
	world.poll()
	battle.choose(1, Opcodes.BattleSide.BATTLE_SIDE_ATTACK)
	world.poll()
	for moment in [BELL - 200, BELL, BELL + 60]:
		server_time = moment
		battle.refresh()
		world.poll()
		assert_false(battle.is_open())
		assert_almost_eq(battle.seconds_left(), maxi(0, BELL - moment), 1)
		battle.choose(3, Opcodes.BattleSide.BATTLE_SIDE_ATTACK)
		world.poll()
		assert_eq(results.back(), "BATTLE_CHOICE_LOCKED")
		assert_eq(battle.state["choice_brecha_id"], 1, "the choice made in time stays")


func test_countdown_format() -> void:
	assert_eq(BattleController.format_countdown(3 * 3600 + 5 * 60 + 9), "3:05:09")


func test_countdown_uses_the_bell_time_not_the_local_clock() -> void:
	var battle := BattleController.new(world)
	# The server says: bell at 10000, 3600 s left -> its clock read 6400.
	battle._on_state({"bell_at_utc": 10000, "seconds_left": 3600, "status": 0, "brechas": [], "choice_brecha_id": 0, "choice_side": 0})
	assert_almost_eq(battle.seconds_left(), 3600, 1)


# --- Combat (05) --------------------------------------------------------------

func test_attacking_a_creature_until_it_dies() -> void:
	_login()
	var combat := CombatController.new(world, 1)
	var units := UnitState.new(world)
	var damage: Array = []
	var combat_states: Array = []
	var xp: Array = []
	combat.damage.connect(func(f: Dictionary) -> void: damage.append(f))
	combat.combat_changed.connect(func(on: bool) -> void: combat_states.append(on))
	units.xp_gained.connect(func(a: int, _s: int) -> void: xp.append(a))
	var boar: Dictionary = server.npcs.filter(func(n: Dictionary) -> bool: return n["type"] == Opcodes.ObjectType.OBJECT_CREATURE)[0]
	var me: Dictionary = world.conn["character"]
	me["x"] = boar["x"] + 1.0  # stand next to it
	me["y"] = boar["y"]
	combat.attack(boar["guid"])
	world.poll()
	assert_eq(combat.attacking, boar["guid"])
	assert_eq(combat_states, [true])
	world.conn["last_tick_msec"] = -1
	var now := 0
	server.update(world.conn, now)
	for i in 4000:  # up to 200 s of game time, driven by hand
		now += 50
		me["x"] = boar["x"] + 1.0
		me["y"] = boar["y"]
		for reply in server.update(world.conn, now):
			var payload := PacketCodec.write_fields(reply[0], reply[1])
			combat._dispatcher.dispatch(reply[0], payload)
			units.dispatch(reply[0], payload)
		if boar.get("dead", false):
			break
	assert_true(boar.get("dead", false), "the boar dies")
	assert_gt(damage.size(), 0)
	assert_true(damage.any(func(f: Dictionary) -> bool: return f["attacker_guid"] == 1))
	assert_eq(combat.attacking, 0, "the attack stops when it dies")
	assert_eq(combat_states.back(), false, "out of combat")
	assert_eq(xp.size(), 1, "experience for the kill")


func test_attacking_out_of_range_says_so() -> void:
	_login()
	var combat := CombatController.new(world, 1)
	var errors: Array = []
	combat.swing_error.connect(func(k: String) -> void: errors.append(k))
	var boar: Dictionary = server.npcs.filter(func(n: Dictionary) -> bool: return n["type"] == Opcodes.ObjectType.OBJECT_CREATURE)[0]
	world.conn["character"]["x"] = boar["x"] + 10.0
	combat.attack(boar["guid"])
	world.poll()
	world.conn["last_tick_msec"] = -1
	server.update(world.conn, 0)
	for reply in server.update(world.conn, 100):
		combat._dispatcher.dispatch(reply[0], PacketCodec.write_fields(reply[0], reply[1]))
	assert_true(errors.has("SWING_NOT_IN_RANGE"))


func test_damage_text() -> void:
	assert_eq(CombatController.damage_text({"hit_result": Opcodes.AttackHitResult.HIT_NORMAL, "amount": 7, "critical": 0}), "7")
	assert_eq(CombatController.damage_text({"hit_result": Opcodes.AttackHitResult.HIT_CRIT, "amount": 14, "critical": 1}), "14!")
	assert_eq(CombatController.damage_text({"hit_result": Opcodes.AttackHitResult.HIT_MISS, "amount": 0, "critical": 0}), "Fallo")


# --- Units and experience ----------------------------------------------------

func test_health_power_xp_and_stats_on_login() -> void:
	var units := UnitState.new(world)
	var world_ctl := WorldController.new(world, ChunkCache.new("user://test_chunk_cache_hud"))
	world_ctl.object_created.connect(units.add_unit)
	_login()
	world.poll()
	var me := units.unit(1)
	assert_eq(me["health"], me["health_max"])
	assert_eq(me["power_type"], 2, "warriors use rage (03: 2 = rage)")
	assert_eq(me["power"], 0, "rage starts empty")
	assert_eq(units.level, 12)
	assert_eq(units.stats["stats"].size(), 5)
	ChunkCache.new("user://test_chunk_cache_hud").clear()


func test_exploring_a_new_chunk_gives_xp_and_can_level_up() -> void:
	var units := UnitState.new(world)
	var gained: Array = []
	var levels: Array = []
	units.xp_gained.connect(func(a: int, s: int) -> void: gained.append([a, s]))
	units.leveled_up.connect(func(l: int) -> void: levels.append(l))
	world.send_fields(Opcodes.CMSG_PLAYER_LOGIN, {"guid": 2})  # Gorza, level 3: 1200 xp to level 4
	world.poll()
	var c: Dictionary = world.conn["character"]
	c["xp"] = 1180
	c["x"] += 64.0  # walk into the next chunk
	world.conn["last_tick_msec"] = -1  # drive the ticks by hand from here
	server.update(world.conn, 0)
	for reply in server.update(world.conn, 100):
		units.dispatch(reply[0], PacketCodec.write_fields(reply[0], reply[1]))
	assert_eq(gained, [[60, Opcodes.XpGainSource.XP_SOURCE_EXPLORATION]])
	assert_eq(levels, [4])
	assert_eq(units.level, 4)
	assert_eq(units.xp, 40)


# --- Loot (12), death (07), creatures (08) ------------------------------------

## Runs the simulated server by hand for up to [param seconds], feeding the
## controllers, until [param done] returns true.
func _drive(seconds: float, controllers: Array, each_tick: Callable, done: Callable) -> void:
	world.conn["last_tick_msec"] = -1
	var now := 0
	server.update(world.conn, now)
	for i in int(seconds * 20):
		if done.call():
			break
		now += 50
		each_tick.call()
		for reply in server.update(world.conn, now):
			var payload := PacketCodec.write_fields(reply[0], reply[1])
			for c in controllers:
				c._dispatcher.dispatch(reply[0], payload)
	# Back to the real clock: the next world.poll() must not catch up on every
	# tick since 0 (with a slow test run that respawned the corpse and its loot).
	world.conn["last_tick_msec"] = Time.get_ticks_msec()


func test_kill_loot_and_take_everything() -> void:
	_login()
	var combat := CombatController.new(world, 1)
	var loot := LootController.new(world)
	var inv := InventoryState.new(world)
	var boar: Dictionary = server.npcs.filter(func(n: Dictionary) -> bool: return n["type"] == Opcodes.ObjectType.OBJECT_CREATURE)[0]
	var me: Dictionary = world.conn["character"]
	var stand := func() -> void:
		me["x"] = boar["x"] + 1.0
		me["y"] = boar["y"]
	stand.call()
	combat.attack(boar["guid"])
	world.poll()
	_drive(200.0, [combat, loot, inv], stand, func() -> bool: return boar.get("dead", false))
	assert_true(boar.get("dead", false))
	assert_true(loot.lootable.has(boar["guid"]), "the corpse sparkles")
	var money: Array = []
	loot.money_received.connect(func(a: int) -> void: money.append(a))
	loot.open(boar["guid"])
	world.poll()
	assert_true(loot.is_open())
	assert_eq(loot.loot["items"][0]["entry"], 104)
	loot.take_all()
	world.poll()
	assert_false(loot.is_open(), "empty loot closes")
	assert_false(loot.lootable.has(boar["guid"]))
	assert_eq(money.size(), 1)
	# (inv was created after login, so it only knows the slots changed since.)
	var looted := inv.slots.values().filter(func(s: Dictionary) -> bool: return s["item_id"] == 104 and s["count"] == 2)
	assert_eq(looted.size(), 1, "the looted ore went to the backpack")


func test_creature_template_is_asked_once() -> void:
	_login()
	var cache := CreatureCache.new(world)
	assert_eq(cache.get_template(1), {})
	world.poll()
	assert_eq(cache.get_template(1)["sprite_key"], "mob.boar")
	var sent: int = world.packets_sent
	cache.get_template(1)
	cache.get_template(999)
	world.poll()
	cache.get_template(999)
	assert_eq(world.packets_sent, sent + 1, "999 asked once, 1 not again")


func test_death_release_and_reclaim() -> void:
	_login()
	var death := DeathController.new(world)
	var me: Dictionary = world.conn["character"]
	var wolf: Dictionary = server.npcs.filter(func(n: Dictionary) -> bool: return n["template_id"] == 2)[0]
	me["health"] = 1
	wolf["fighting"] = me["guid"]
	_drive(10.0, [death], func() -> void:
		me["x"] = wolf["x"] + 1.0
		me["y"] = wolf["y"], func() -> bool: return death.state == DeathController.State.DEAD)
	assert_eq(death.state, DeathController.State.DEAD)
	death.release_spirit()
	world.poll()
	assert_eq(death.state, DeathController.State.GHOST)
	assert_false(death.can_reclaim(Vector2(me["x"], me["y"])), "3 s delay first")
	death.corpse["reclaim_at_msec"] = 0
	assert_true(death.can_reclaim(Vector2(me["x"], me["y"])))
	assert_false(death.can_reclaim(Vector2(me["x"] + 10, me["y"])), "too far")
	death.reclaim_corpse()
	world.poll()
	assert_eq(death.state, DeathController.State.ALIVE)


func test_money_format() -> void:
	assert_eq(LootController.format_money(12345), "1\ue000 23\ue001 45\ue002")
	assert_eq(LootController.format_money(7), "7\ue002")


# --- Spells (06) ----------------------------------------------------------------

func test_spellbook_and_casting_on_a_creature() -> void:
	var spells := SpellState.new(world, 1)
	_login()  # Peña, level 12 warrior
	world.poll()
	assert_gt(spells.known.size(), 3, "warrior spells up to level 12")
	var castable := spells.castable()
	assert_false(castable.is_empty())
	assert_eq(SpellState.info(castable[0])["name"], "Tajo")
	var errors: Array = []
	spells.failed.connect(func(k: String) -> void: errors.append(k))
	spells.cast(castable[0], 0)
	assert_eq(errors, ["SPELL_FAILED_BAD_TARGET"], "an enemy spell needs a target (checked before sending)")
	var boar: Dictionary = server.npcs.filter(func(n: Dictionary) -> bool: return n["type"] == Opcodes.ObjectType.OBJECT_CREATURE)[0]
	world.conn["character"]["x"] = boar["x"] + 1.0
	world.conn["character"]["y"] = boar["y"]
	var ended: Array = []
	spells.cast_ended.connect(func(id: int, ok: bool) -> void: ended.append([id, ok]))
	spells.cast(castable[0], boar["guid"])
	world.poll()
	assert_eq(ended, [[castable[0], true]])
	assert_gt(spells.cooldown_left(castable[0]), 0.0, "GCD running")
	spells.cast(castable[0], boar["guid"])
	world.poll()
	assert_eq(errors.back(), "SPELL_FAILED_GCD_ACTIVE")


# --- Quests (16) and vendors (11) ------------------------------------------------

func test_quest_accept_progress_and_reward() -> void:
	var quests := QuestController.new(world)
	var economy := EconomyController.new(world)
	_login()
	var giver: Dictionary = server.npcs.filter(func(n: Dictionary) -> bool: return n.get("quest_giver", false))[0]
	quests.query_status(giver["guid"])
	world.poll()
	assert_eq(QuestController.marker(quests.giver_status[giver["guid"]]), ["!", "gold"])
	var opened: Array = []
	quests.details_opened.connect(func(f: Dictionary) -> void: opened.append(f))
	quests.list_opened.connect(func(f: Dictionary) -> void: quests.open_quest(giver["guid"], f["quests"][0]))
	quests.hello(giver["guid"])
	world.poll()
	world.poll()
	assert_eq(opened[0]["title"], "Jabalíes en el camino")
	quests.accept(giver["guid"], opened[0]["quest_id"])
	world.poll()
	assert_eq(quests.log_entries.size(), 1)
	assert_eq(QuestController.marker(quests.giver_status[giver["guid"]]), ["?", "text_dim"])
	# Kill 3 boars (by hand on the mock).
	var me: Dictionary = world.conn["character"]
	for i in 3:
		var boar := {"guid": 99000 + i, "template_id": 1, "level": 1, "x": 0.0, "y": 0.0, "type": Opcodes.ObjectType.OBJECT_CREATURE}
		for reply in server._quest_kill(me, boar):
			quests._dispatcher.dispatch(reply[0], PacketCodec.write_fields(reply[0], reply[1]))
	assert_eq(QuestController.marker(quests.giver_status[giver["guid"]]), ["?", "gold"])
	var money_before := economy.money
	var offered: Array = []
	quests.reward_offered.connect(func(f: Dictionary) -> void: offered.append(f))
	quests.open_quest(giver["guid"], {"quest_id": opened[0]["quest_id"], "status": Opcodes.QuestGiverStatus.QUESTGIVER_REWARD_READY})
	world.poll()
	quests.choose_reward(giver["guid"], offered[0]["quest_id"], 1)
	world.poll()
	assert_eq(quests.log_entries.size(), 0)
	assert_eq(economy.money, money_before + 150)


func test_vendor_buy_and_sell() -> void:
	var economy := EconomyController.new(world)
	var gossip := GossipController.new(world)
	_login()
	var vendor: Dictionary = server.npcs.filter(func(n: Dictionary) -> bool: return n.get("vendor", false))[0]
	gossip.hello(vendor["guid"])
	world.poll()
	assert_true(economy.is_vendor_open())
	var start := economy.money
	economy.buy(economy.vendor["items"][0])
	world.poll()
	assert_eq(economy.money, start - 25)
	economy.sell(104, 12)
	world.poll()
	assert_eq(economy.money, start - 25 + 24, "12 ores at 2 c")


func test_mock_npc_templates_have_distinct_trade_art() -> void:
	server._spawn_npcs(1, Vector2.ZERO)
	var keys := []
	for npc in server.npcs:
		if npc.type == Opcodes.ObjectType.OBJECT_NPC:
			var key: String = server._creature_template(npc.template_id).sprite_key
			assert_true(key.begins_with("npc/"))
			assert_false(keys.has(key))
			keys.append(key)
	assert_eq(keys.size(), 2)


func test_hud_portraits_match_race_and_body() -> void:
	var units := UnitState.new(world)
	for race in GameData.races():
		for body in 2:
			units.add_unit({"guid": 42, "type": Opcodes.ObjectType.OBJECT_PLAYER, "level": 1,
				"name": "Player", "race_id": race.race_id, "body_type": body, "faction": race.faction})
			var unit := units.unit(42)
			var suffix := "female" if body else "male"
			var path := "res://assets/icons/icon.race@%s_%s.png" % [race.code, suffix]
			assert_eq(unit.get("portrait_path", ""), path)
			assert_true(ResourceLoader.exists(path))
