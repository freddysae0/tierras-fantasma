extends GutTest
## The sounds of the interface, of the prizes, of the crafts and of the
## journeys: one for each thing that happens, and none for what was already so.

const WorldSession := preload("res://tests/support/world_session.gd")
const TransportMock := preload("res://dev/transport_mock.gd")
const MockServer := preload("res://dev/mock_server.gd")

const COPPER_VEIN := 1  # node types of the server
const HERB_RUE := 3
const DUNGEON_MAP := 1004

var session: RefCounted
var screen: Node
var ambience: WorldAmbience
var sfx: SfxPlayer
var _time := 1000.0


func before_each() -> void:
	session = WorldSession.new(self)
	screen = await session.start()
	ambience = screen.get_node("WorldAmbience")
	sfx = Audio.sfx
	sfx.wait_for_files = true
	sfx.now = func() -> float: return _time
	sfx._last_time.clear()  # the clock of each file of tests is another one
	ambience.events.set_ready()
	sfx.stop_all()


func after_each() -> void:
	session.stop()
	sfx.wait_for_files = false
	sfx.now = func() -> float: return Time.get_ticks_msec() / 1000.0
	sfx._last_time.clear()


# ------------------------------------------------------------ interface ---

func test_a_button_clicks_unless_what_it_does_already_sounds() -> void:
	var plain := UiKit.button("COMMON_BACK", func() -> void: pass)
	var opens_map := UiKit.button("MAP_TITLE", func() -> void: screen.hud.map_window.toggle())
	add_child_autofree(plain)
	add_child_autofree(opens_map)
	await _press(plain)
	assert_eq(sfx.playing("ui_click"), 1)
	await _press(opens_map)
	assert_eq(sfx.playing("map_open"), 1)
	assert_eq(_interface(), ["map_open"], "the map, without the button")
	await _press(opens_map)
	assert_eq(sfx.playing("map_close"), 1)


func test_boxes_choices_sliders_and_tabs_have_their_own() -> void:
	var box := CheckBox.new()
	var choice := Button.new()
	choice.toggle_mode = true
	var slider := HSlider.new()
	for control: Control in [box, choice, slider]:
		add_child_autofree(control)
	await _press(box)
	assert_eq(sfx.playing("ui_check"), 1)
	assert_eq(sfx.playing("ui_click"), 0)
	await _press(choice)
	assert_eq(sfx.playing("ui_tab"), 1)
	_quiet()
	slider.value = 40
	assert_eq(sfx.playing("ui_slider"), 1)
	(screen.hud.chat_frame._tab_bar as TabBar).tab_clicked.emit(1)
	assert_eq(sfx.playing("ui_tab"), 1)


func test_only_the_big_buttons_answer_to_the_mouse_over_them() -> void:
	var small := UiKit.button("COMMON_BACK", func() -> void: pass)
	var big := BigButton.new("COMMON_BACK", "seal_wax", func() -> void: pass)
	add_child_autofree(small)
	add_child_autofree(big)
	_quiet()
	small.mouse_entered.emit()
	assert_eq(sfx.playing(), 0)
	big.mouse_entered.emit()
	assert_eq(sfx.playing("ui_hover"), 1)
	_quiet()
	big.disabled = true
	big.mouse_entered.emit()
	assert_eq(sfx.playing(), 0, "it cannot be pressed")


func test_writing_in_the_chat_is_heard() -> void:
	_quiet()
	screen.hud.chat_frame.input.text_changed.emit("h")
	assert_eq(sfx.playing("ui_type"), 1)


func test_the_windows_sound_like_what_they_are_made_of() -> void:
	for pair in [[screen.hud.bags_window, "bag", "ui_close"], [screen.hud.spellbook_window, "page", "page"],
			[screen.hud.options_window, "ui_open", "ui_close"], [screen.hud.extras.mail_window, "mailbox", "ui_close"]]:
		_quiet()
		pair[0].visible = true
		assert_eq(sfx.playing(pair[1]), 1, "%s opens" % pair[0].name)
		_quiet()
		pair[0].visible = false
		assert_eq(sfx.playing(pair[2]), 1, "%s closes" % pair[0].name)


func test_the_races_sound_like_their_side() -> void:
	var before := Game.world
	Game.world = TransportMock.new(MockServer.new())
	var creation: Control = load("res://screens/character_create/character_create.tscn").instantiate()
	add_child(creation)
	await _press(creation.find_child("RaceOrc", true, false))
	assert_eq(sfx.playing("faction_veil"), 1)
	assert_eq(_interface(), ["faction_veil"], "without the click")
	await _press(creation.find_child("RaceHuman", true, false))
	assert_eq(sfx.playing("faction_seal"), 1)
	creation.free()
	Game.world = before


# --------------------------------------------------------------- things ---

func test_each_kind_of_armour_is_heard_when_it_is_put_on() -> void:
	for case in [[2, 0, 13, "equip_weapon"], [3, 0, 11, "equip_jewel"], [3, 0, 17, "page"], [3, 1, 5, "equip_cloth"], [3, 2, 5, "equip_leather"],
			[3, 3, 5, "equip_mail"], [3, 4, 5, "equip_plate"], [3, 5, 16, "equip_plate"]]:
		var entry: int = 900000 + case[0] * 1000 + case[1] * 100 + case[2]
		_template(entry, {"item_class": case[0], "item_subclass": case[1], "inventory_type": case[2]})
		_hears(Opcodes.SMSG_INVENTORY_UPDATE, {"slots": [_slot(4, entry, entry)]}, case[3])
	_hears(Opcodes.SMSG_INVENTORY_UPDATE, {"slots": [_slot(4, 0, 0)]}, "unequip")


func test_a_two_handed_weapon_that_takes_off_the_shield_is_one_sound() -> void:
	_template(900001, {"item_class": 2, "item_subclass": 1, "inventory_type": 15})
	_receive(Opcodes.SMSG_INVENTORY_UPDATE, {"slots": [_slot(15, 71, 900001)]})
	_hears(Opcodes.SMSG_INVENTORY_UPDATE, {"slots": [_slot(14, 72, 900001), _slot(15, 0, 0)]}, "equip_weapon")


func test_what_moves_in_the_bag_is_not_dressing() -> void:
	_template(900001, {"item_class": 2})
	_hears(Opcodes.SMSG_INVENTORY_UPDATE, {"slots": [_slot(30, 71, 900001)]}, "")


func test_destroying_and_using_know_what_they_were_about() -> void:
	_template(900002, {"item_class": 0, "item_subclass": 3})
	var at := Vector2i(0, 30)
	_receive(Opcodes.SMSG_INVENTORY_UPDATE, {"slots": [_slot(30, 71, 900002)]})
	var world: Transport = screen.inventory.world
	screen.inventory.world = TransportMock.new(MockServer.new())  # the answers are ours
	screen.inventory.use_slot(at)
	_hears(Opcodes.SMSG_USE_ITEM_RESULT, {"request_id": screen.inventory._next_request}, "eat")
	_hears(Opcodes.SMSG_USE_ITEM_RESULT, {"request_id": screen.inventory._next_request}, "", "only once")
	screen.inventory.destroy(at, true)
	_hears(Opcodes.SMSG_INVENTORY_UPDATE, {"request_id": screen.inventory._next_request, "slots": [_slot(30, 0, 0)]}, "item_destroy")
	screen.inventory.world = world


func test_what_does_not_fit_is_not_any_error() -> void:
	_hears(Opcodes.SMSG_INVENTORY_ERROR, {"error": Opcodes.InventoryError.INV_FULL}, "bag_full")
	_hears(Opcodes.SMSG_INVENTORY_ERROR, {"error": Opcodes.InventoryError.INV_WRONG_SLOT}, "ui_error")
	_hears(Opcodes.SMSG_LOOT_ACTION_FAILED, {"result": Opcodes.LootResult.LOOT_INV_FULL}, "bag_full")
	_hears(Opcodes.SMSG_VENDOR_RESULT, {"result": Opcodes.VendorResult.VENDOR_INV_FULL}, "bag_full")
	_hears(Opcodes.SMSG_QUEST_RESULT, {"result": Opcodes.QuestResult.QUEST_RESULT_INVENTORY_FULL}, "bag_full")


func test_a_piece_breaks_only_once() -> void:
	_receive(Opcodes.SMSG_DURABILITY_UPDATE, {"items": [{"item_guid": 71, "durability": 3, "max_durability": 40}]})
	var broken := {"items": [{"item_guid": 71, "durability": 0, "max_durability": 40}]}
	_hears(Opcodes.SMSG_DURABILITY_UPDATE, broken, "item_broken")
	_hears(Opcodes.SMSG_DURABILITY_UPDATE, broken, "")
	_hears(Opcodes.SMSG_VENDOR_RESULT, {"action": Opcodes.VendorAction.VENDOR_ACTION_REPAIR}, "repair")


# --------------------------------------------------------------- prizes ---

func test_the_best_thing_of_the_loot_is_what_sounds() -> void:
	for quality in 5:
		_template(900010 + quality, {"quality": quality})
	var loot_id := 7  # each corpse has its own: the same one again is only a refresh
	for case in [[[], "loot_open"], [[0, 1], "loot_open"], [[1, 2], "loot_uncommon"], [[3, 2], "loot_rare"], [[1, 4, 3], "loot_epic"]]:
		loot_id += 1
		_hears(Opcodes.SMSG_LOOT_RESPONSE, {"loot_id": loot_id, "items": _loot(case[0])}, case[1])


func test_a_thing_never_seen_sounds_when_the_server_says_what_it_is() -> void:
	_hears(Opcodes.SMSG_LOOT_RESPONSE, {"loot_id": 7, "items": _loot([9])}, "")
	_quiet()
	_template(900019, {"quality": 3})
	assert_eq(sfx.playing("loot_rare"), 1)
	_quiet()
	_template(900020, {"quality": 4})
	assert_eq(sfx.playing(), 0, "another one, of a tooltip, is no loot")


func test_money_sounds_once_for_each_thing() -> void:
	var paid := {"delta": 12, "delta_negative": 1}
	_hears(Opcodes.SMSG_MONEY_UPDATE, {"delta": 12, "reason": Opcodes.MoneyReasonCode.MONEY_LOOT}, "money")
	_hears(Opcodes.SMSG_MONEY_UPDATE, paid.merged({"reason": Opcodes.MoneyReasonCode.MONEY_VENDOR_BUY}), "money_spend")
	_hears(Opcodes.SMSG_MONEY_UPDATE, paid.merged({"reason": Opcodes.MoneyReasonCode.MONEY_REPAIR}), "", "the hammer")
	_hears(Opcodes.SMSG_MONEY_UPDATE, {"delta": 12, "reason": Opcodes.MoneyReasonCode.MONEY_QUEST}, "", "the quest")


func test_only_the_experience_of_a_creature_has_its_sigh() -> void:
	_hears(Opcodes.SMSG_XP_GAINED, {"amount": 5, "source": Opcodes.XpGainSource.XP_SOURCE_CREATURE}, "xp_gain")
	_hears(Opcodes.SMSG_XP_GAINED, {"amount": 5, "source": Opcodes.XpGainSource.XP_SOURCE_QUEST}, "")


func test_learning_and_discovering() -> void:
	_hears(Opcodes.SMSG_TALENTS, {"result": Opcodes.TalentResult.TALENT_INFO}, "")
	_hears(Opcodes.SMSG_TALENTS, {"result": Opcodes.TalentResult.TALENT_OK}, "talent_learn")
	_hears(Opcodes.SMSG_TRAINER_BUY_RESULT, {}, "spell_learn")
	_hears(Opcodes.SMSG_TRAINER_BUY_RESULT, {"result": Opcodes.TrainerBuyResult.TRAINER_BUY_NOT_ENOUGH_MONEY}, "ui_error")
	_hears(Opcodes.SMSG_EXPLORATION, {"name": "Cala"}, "zone_discover")


func test_reputation_sounds_when_its_rank_goes_up() -> void:
	_hears(Opcodes.SMSG_REPUTATION_UPDATE, {"faction_id": 1, "standing": 500, "delta": 25}, "", "each creature gives some")
	_hears(Opcodes.SMSG_REPUTATION_UPDATE, {"faction_id": 1, "standing": 3010, "delta": 25}, "reputation_up")
	_hears(Opcodes.SMSG_REPUTATION_UPDATE, {"faction_id": 1, "standing": 2990, "delta": -20}, "")


# --------------------------------------------------------------- people ---

func test_letters_invitations_and_who_comes_and_goes() -> void:
	_hears(Opcodes.SMSG_NEW_MAIL, {"unread": 1}, "ui_mail")
	_hears(Opcodes.SMSG_GROUP_INVITE, {"inviter_name": "Bruma", "expires_in_s": 30}, "group_invite")
	_hears(Opcodes.SMSG_GROUP_LIST, _group([1, 2]), "group_join")
	_hears(Opcodes.SMSG_GROUP_LIST, _group([1, 2]), "", "a new leader is nobody new")
	_hears(Opcodes.SMSG_GROUP_LIST, _group([1, 2, 3]), "group_join")
	_hears(Opcodes.SMSG_GROUP_LIST, _group([1, 3]), "group_leave")
	_hears(Opcodes.SMSG_GROUP_LIST, _group([]), "group_leave")


func test_a_trade_opens_and_ends() -> void:
	_hears(Opcodes.SMSG_TRADE_STATUS, {"trade_id": 5, "status": Opcodes.TradeStatus.TRADE_OPEN, "other_guid": 2}, "trade_open")
	_hears(Opcodes.SMSG_TRADE_STATUS, {"trade_id": 5, "status": Opcodes.TradeStatus.TRADE_COMPLETE, "other_guid": 2}, "trade_done")
	_hears(Opcodes.SMSG_TRADE_STATUS, {"status": Opcodes.TradeStatus.TRADE_CANCELLED, "reason": Opcodes.TradeReason.TRADE_REASON_TOO_FAR}, "ui_error")


# --------------------------------------------------------------- crafts ---

func test_each_craft_has_its_sound() -> void:
	for case in [["profession.mining", "smelt"], ["profession.blacksmithing", "craft_smith"], ["profession.alchemy", "craft_alchemy"]]:
		_hears(Opcodes.SMSG_CRAFT_START, {"recipe_id": _recipe_of(case[0]), "cast_ms": 2000, "remaining": 1}, case[1])
	for sound in SoundBank.rules()["craft"].values():
		assert_false(SoundBank.takes(sound).is_empty(), sound)


func test_a_series_is_finished_only_once_and_what_goes_wrong_is_told() -> void:
	var recipe := _recipe_of("profession.blacksmithing")
	_receive(Opcodes.SMSG_CRAFT_START, {"recipe_id": recipe, "remaining": 2})
	_hears(Opcodes.SMSG_CRAFT_RESULT, {"recipe_id": recipe}, "", "one more to go")
	_receive(Opcodes.SMSG_CRAFT_START, {"recipe_id": recipe, "remaining": 1})
	_hears(Opcodes.SMSG_CRAFT_RESULT, {"recipe_id": recipe}, "craft_done")
	_hears(Opcodes.SMSG_CRAFT_RESULT, {"result": Opcodes.CraftResult.CRAFT_FAILED}, "craft_fail")
	_hears(Opcodes.SMSG_CRAFT_RESULT, {"result": Opcodes.CraftResult.CRAFT_NO_STATION}, "ui_error")
	_quiet()
	_receive(Opcodes.SMSG_CRAFT_START, {"recipe_id": recipe, "remaining": 1})
	_receive(Opcodes.SMSG_CRAFT_RESULT, {"result": Opcodes.CraftResult.CRAFT_INTERRUPTED})
	assert_eq(sfx.playing(), 0, "the hammer stops with us")


func test_the_craft_that_goes_up_is_heard_instead_of_the_piece() -> void:
	_receive(Opcodes.SMSG_PROFESSIONS, {"professions": [{"profession_id": 4, "skill": 10, "max_skill": 75, "rank": 1}]})
	_hears(Opcodes.SMSG_SKILL_UPDATE, {"profession_id": 4, "skill": 10, "max_skill": 150, "rank": 2}, "")
	_hears(Opcodes.SMSG_SKILL_UPDATE, {"profession_id": 4, "skill": 11, "max_skill": 150, "rank": 2}, "craft_skill_up")
	_receive(Opcodes.SMSG_CRAFT_RESULT, {})
	assert_eq(sfx.playing("craft_done"), 0)


func test_veins_and_plants_give_and_run_out() -> void:
	_node(950, COPPER_VEIN, "Veta de cobre")
	_node(951, HERB_RUE, "Ruda")
	_hears(Opcodes.SMSG_GATHER_START, {"node_guid": 950, "cast_ms": 3000}, "gather_ore")
	_hears(Opcodes.SMSG_GATHER_RESULT, {"node_guid": 950}, "gather_ore_done")
	_hears(Opcodes.SMSG_GATHER_START, {"node_guid": 951, "cast_ms": 3000}, "gather_herb")
	_hears(Opcodes.SMSG_GATHER_RESULT, {"node_guid": 951}, "loot_item")
	_receive(Opcodes.SMSG_GATHER_START, {"node_guid": 950, "cast_ms": 3000})
	_receive(Opcodes.SMSG_OBJECT_DESTROY, {"guid": 950})
	_hears(Opcodes.SMSG_GATHER_RESULT, {"node_guid": 950}, "gather_empty")
	_hears(Opcodes.SMSG_GATHER_RESULT, {"result": Opcodes.GatherResult.GATHER_NO_TOOL}, "ui_error")


# ------------------------------------------------------------- journeys ---

func test_going_into_a_dungeon_and_out_of_it() -> void:
	_hears(Opcodes.SMSG_DUNGEON_RESULT, {"result": Opcodes.DungeonResult.DUNGEON_LEVEL_TOO_LOW}, "door_locked")
	_hears(Opcodes.SMSG_TELEPORT, _arrival(DUNGEON_MAP, Opcodes.TeleportCause.TELEPORT_SERVER), "dungeon_enter")
	_hears(Opcodes.SMSG_TELEPORT, _arrival(1, Opcodes.TeleportCause.TELEPORT_SERVER), "dungeon_exit")


func test_the_way_home_and_the_post_horses() -> void:
	var here: int = screen.view.map_id
	_hears(Opcodes.SMSG_HEARTHSTONE_RESULT, {"result": Opcodes.HearthstoneResult.HEARTH_CASTING, "seconds": 10}, "hearth_cast")
	_receive(Opcodes.SMSG_HEARTHSTONE_RESULT, {"result": Opcodes.HearthstoneResult.HEARTH_INTERRUPTED})
	assert_eq(sfx.playing(), 0, "it is cut short")
	_hears(Opcodes.SMSG_HEARTHSTONE_RESULT, {"result": Opcodes.HearthstoneResult.HEARTH_COOLDOWN, "seconds": 60}, "ui_error")
	_hears(Opcodes.SMSG_TELEPORT, _arrival(here, Opcodes.TeleportCause.TELEPORT_HEARTHSTONE), "teleport")
	_hears(Opcodes.SMSG_TAXI_RESULT, {}, "gallop")
	_hears(Opcodes.SMSG_TELEPORT, _arrival(here, Opcodes.TeleportCause.TELEPORT_TAXI_ARRIVAL), "mount_off")


func test_the_battle_warns_and_takes_your_oath() -> void:
	_hears(Opcodes.SMSG_BATTLE_BELL_WARNING, {"minutes_left": 15}, "breach_warning")
	_hears(Opcodes.SMSG_BATTLE_CHOICE_RESULT, {"result": Opcodes.BattleChoiceResult.BATTLE_CHOICE_OK, "brecha_id": 3}, "breach_join")
	_hears(Opcodes.SMSG_BATTLE_CHOICE_RESULT, {"result": Opcodes.BattleChoiceResult.BATTLE_CHOICE_CANCELLED}, "")


func test_the_hour_of_the_breaches_comes_in_order() -> void:
	_at_hour(17.99)
	_quiet()
	_receive(Opcodes.SMSG_BATTLE_RESULT, {"participated": 1, "won": 1})  # a moment before our clock says it
	_receive(Opcodes.SMSG_BATTLE_CHRONICLE, {"found": 1, "text": "Ayer"})
	_at_hour(18.0)
	var order := []
	Audio.music.stop_now()
	for i in 200:
		for sound: String in _playing():
			if not order.has(sound):
				order.append(sound)
				if sound == "battle_won":
					assert_eq(Audio.music._once, "", "the music waits for it")
		_time += 0.1
		ambience._process(0.1)
	assert_eq(order, ["bell_big", "breach_open", "battle_won", "chronicle"])
	assert_eq(Audio.music._once, "victory")
	Audio.music.stop_now()


func test_each_one_hears_how_the_battle_went() -> void:
	for how in [[{"participated": 1, "won": 0}, "battle_lost"], [{"participated": 0}, "breach_seal"]]:
		_quiet()
		_receive(Opcodes.SMSG_BATTLE_RESULT, how[0])
		ambience._process(3.0)
		assert_eq(_playing(), [how[1]])
	_quiet()
	_receive(Opcodes.SMSG_BATTLE_CHRONICLE, {"found": 0})
	ambience._process(3.0)
	assert_eq(_playing(), [], "there is none")


func test_dawn_and_dusk_are_heard_only_under_the_sky() -> void:
	_at_hour(6.4)
	_quiet()
	_at_hour(6.6)
	assert_eq(_playing(), ["day_break"])
	_at_hour(20.7)
	_quiet()
	_at_hour(20.8)
	assert_eq(_playing(), ["night_fall"])
	ambience.dungeon_id = 2
	_quiet()
	_at_hour(6.6)
	assert_eq(_playing(), [], "in a dungeon there is no sky")


func test_people_greet_and_say_goodbye_with_their_voice() -> void:
	_npc(810, 1)
	_quiet()
	_receive(Opcodes.SMSG_GOSSIP_MENU, {"npc_guid": 810, "text_key": "gossip.greeting.vendor", "options": [{"index": 0, "action": 0, "text_key": "x"}]})
	assert_eq(_playing(), ["npc_hello"], "the voice, without the window")
	assert_almost_eq(_pitch_of("npc_hello"), 1.2, 0.09)
	_quiet()
	screen.hud.gossip_window.close()
	assert_eq(_playing(), ["npc_bye"])
	_npc(811, 0)
	_hears(Opcodes.SMSG_GOSSIP_MENU, {"npc_guid": 811, "text_key": "gossip.greeting.spirit_healer"}, "npc_mourner")
	assert_almost_eq(_pitch_of("npc_mourner"), 1.0, 0.09)


func test_choosing_what_we_came_for_is_not_a_goodbye() -> void:
	_npc(810, 0)
	_receive(Opcodes.SMSG_GOSSIP_MENU, {"npc_guid": 810, "options": [{"index": 0, "action": 0, "text_key": "x"}]})
	_quiet()
	screen.hud.gossip_window._choose(0)
	assert_eq(sfx.playing("npc_bye"), 0)
	screen.hud.vendor_window.visible = true
	assert_eq(sfx.playing("npc_shop"), 1)
	assert_eq(sfx.playing("ui_open"), 0)


func test_the_city_lives_the_battle() -> void:
	ambience.zone_id = 11
	for how in [[1, "crowd_cheer"], [0, "crowd_gasp"]]:
		_quiet()
		_receive(Opcodes.SMSG_BATTLE_RESULT, {"participated": 1, "won": how[0]})
		var heard := false
		for i in 80:
			_time += 0.1
			ambience._process(0.1)
			heard = heard or sfx.playing(how[1]) == 1
		assert_true(heard, how[1])
	Audio.music.stop_now()


func test_swimming_is_not_walking() -> void:
	var me: EntityView = screen.view.views[1]
	assert_eq(_steps(me), {"step": true})
	me.set_swimming(true)
	assert_eq(_steps(me), {"splash": true, "swim": true})
	me.set_swimming(false)
	assert_eq(_steps(me), {"swim_out": true, "step": true})


func test_hooves_are_not_boots() -> void:
	var me: Vector2 = screen.player.position
	screen.creatures.templates[990002] = {"entry": 990002, "sprite_key": "mob.pooka", "name": "Púca"}
	_receive(Opcodes.SMSG_OBJECT_CREATE, WorldSession.creature(901, 990002, me.x + 1.0, me.y))
	assert_eq(_steps(screen.view.views[901]), {"hoof_step": true})


func test_arriving_inside_an_inn_is_not_opening_its_door() -> void:
	var me: EntityView = screen.view.views[1]
	ambience._heard_objects = {"0:0": [["inn", me.position]]}
	_receive(Opcodes.SMSG_TELEPORT, _arrival(screen.view.map_id, Opcodes.TeleportCause.TELEPORT_HEARTHSTONE))
	_quiet()
	ambience._look_around(me)
	assert_true(ambience.near_inn)
	assert_eq(sfx.playing(), 0)
	ambience._heard_objects = {}
	ambience._look_around(me)
	assert_eq(sfx.playing("door_close"), 1, "leaving it on foot, yes")


func test_nothing_sounds_until_the_world_is_there() -> void:
	ambience.events._ready = false
	_template(900001, {"item_class": 2})
	_hears(Opcodes.SMSG_INVENTORY_UPDATE, {"slots": [_slot(14, 71, 900001)]}, "")
	_hears(Opcodes.SMSG_GROUP_LIST, _group([1, 2]), "")
	_hears(Opcodes.SMSG_DURABILITY_UPDATE, {"items": [{"item_guid": 71, "durability": 0, "max_durability": 40}]}, "")
	ambience.events.set_ready()
	_hears(Opcodes.SMSG_GROUP_LIST, _group([1, 2]), "", "they were already there")
	_hears(Opcodes.SMSG_DURABILITY_UPDATE, {"items": [{"item_guid": 71, "durability": 0, "max_durability": 40}]}, "", "it was already broken")


# -------------------------------------------------------------- helpers ---

## What this message sounds like: that and nothing else ("" is silence).
func _hears(opcode: int, fields: Dictionary, sound: String, why: String = "") -> void:
	_quiet()
	_receive(opcode, fields)
	var heard := _playing()
	assert_eq(heard, [sound] if sound != "" else [], "%s %s" % [Opcodes.name_of(opcode), why])


func _playing() -> Array:
	return (sfx.world_voices + sfx.interface_voices).filter(func(v: SfxPlayer.Voice) -> bool: return not v.is_free(_time)) \
		.map(func(v: SfxPlayer.Voice) -> String: return v.sound)


func _quiet() -> void:
	sfx.stop_all()
	_time += 10.0


## What the interface plays now; in the world somebody may be walking by.
func _interface() -> Array:
	return sfx.interface_voices.filter(func(v: SfxPlayer.Voice) -> bool: return not v.is_free(_time)) \
		.map(func(v: SfxPlayer.Voice) -> String: return v.sound)


func _press(button: BaseButton) -> void:
	_quiet()
	button.pressed.emit()
	await wait_process_frames(2)


func _npc(guid: int, body_type: int) -> void:
	var me: Vector2 = screen.player.position
	_receive(Opcodes.SMSG_OBJECT_CREATE, WorldSession.creature(guid, 120, me.x + 1.0, me.y).merged(
		{"type": Opcodes.ObjectType.OBJECT_NPC, "body_type": body_type}, true))


func _pitch_of(sound: String) -> float:
	for v in sfx.interface_voices:
		if v.sound == sound:
			return v.node.pitch_scale
	return 0.0


## A winter day, with Madrid an hour ahead of UTC.
func _at_hour(hour: float) -> void:
	ambience.clock.hear_server({"bell_at_utc": int(1766620800 + (hour - 1.0) * 3600), "seconds_left": 0})
	ambience._process(0.0)


## The kinds of step of a unit that crosses some tiles, next to our ears.
func _steps(e: EntityView) -> Dictionary:
	var heard := {}
	sfx.listener = e.position
	_quiet()
	for i in 40:
		_time += 0.05
		e.position.x += 6.4 if i < 20 else -6.4
		ambience.footsteps._walk(e, 0.05)
		for sound: String in _playing():
			heard["step" if sound.begins_with("step_") else sound] = true
	return heard


## The fields a test does not care about go at zero.
func _receive(opcode: int, fields: Dictionary) -> void:
	var all := {}
	for f in Opcodes.FIELDS[opcode]:
		all[f[0]] = "" if f[1] == "string" else ([] if f[1] == "array" else 0)
	all.merge(fields, true)
	session.receive(opcode, all)


func _template(entry: int, more: Dictionary) -> void:
	_receive(Opcodes.SMSG_ITEM_QUERY_RESPONSE, {"entry": entry, "found": 1, "name": "Cosa", "max_stack": 1}.merged(more, true))


func _slot(slot: int, item_guid: int, entry: int) -> Dictionary:
	return {"container": 0, "slot": slot, "item_guid": item_guid, "item_id": entry, "count": 1 if item_guid != 0 else 0}


func _loot(qualities: Array) -> Array:
	var items := []
	for quality: int in qualities:
		items.append({"loot_slot": items.size(), "entry": 900010 + quality, "count": 1, "state": 0})
	return items


func _group(guids: Array) -> Dictionary:
	return {"group_id": 0 if guids.is_empty() else 9, "leader_guid": 1,
		"members": guids.map(func(g: int) -> Dictionary: return {"guid": g, "name": "J%d" % g, "online": 1, "level": 5, "class_id": 1})}


func _node(guid: int, node_type: int, node_name: String) -> void:
	var me: Vector2 = screen.player.position
	_receive(Opcodes.SMSG_OBJECT_CREATE, WorldSession.creature(guid, node_type, me.x + 1.0, me.y).merged(
		{"type": Opcodes.ObjectType.OBJECT_GAMEOBJECT, "name": node_name}, true))


func _recipe_of(profession: String) -> int:
	for r in ProfessionController.data()["recipes"]:
		if ProfessionController.profession(int(r["profession_id"]))["name_key"] == profession:
			return int(r["recipe_id"])
	return 0


func _arrival(map_id: int, cause: int) -> Dictionary:
	return {"map_id": map_id, "x": screen.player.position.x, "y": screen.player.position.y, "cause": cause}
