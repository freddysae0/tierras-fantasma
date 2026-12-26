extends Node
## Pictures of the interface in the moments that are hard to reach by playing:
## calm, in a fight, hurt, dead and with the bell ringing. It uses the simulated
## server and leaves: res://dev/hud_review.tscn -- --mock --mute --shots=folder
## With "windows" at the end, only the windows.

const MockServer := preload("res://dev/mock_server.gd")
const WORLD := "res://screens/world/world_screen.tscn"

const QUEST := 501

var _screen: Node
var _hud: Hud
var _folder := ""


func _ready() -> void:
	_folder = Game.args.shots_directory
	Game.args.shots_directory = ""  # or the world takes its own ones and leaves
	Game.args.use_mock = true
	Game.mock_server = MockServer.new()
	Game.open_world().connect_to("127.0.0.1", 7410)
	Game.world.poll()
	Game.world.conn["account"] = "prueba"
	Game.world.conn["state"] = Opcodes.STATE_AUTHENTICATED
	Game.session = {"character": {"guid": 1, "name": "Peña", "race_id": 1, "class_id": 1}}
	Game.start_world_backlog()
	Game.world.send_fields(Opcodes.CMSG_PLAYER_LOGIN, {"guid": 1})
	Game.world.poll()
	_screen = load(WORLD).instantiate()
	add_child(_screen)
	_hud = _screen.hud
	while _hud.loading.active or not _screen.view.chunk_built_at(_screen.player.position):
		await get_tree().process_frame
	_hud.extras.hint_panel.modulate.a = 0.0
	if "windows" in OS.get_cmdline_user_args():
		await _seconds(1.0)
		await _windows()
		await _guild_and_fame()
		get_tree().quit()
		return
	await _seconds(6.0)  # the sign with the name of the zone goes away
	await _calm()
	await _fight()
	await _hurt()
	await _dead()
	await _company()
	await _windows()
	get_tree().quit()


func _calm() -> void:
	_receive(Opcodes.SMSG_XP_STATE, {"level": 12, "max_level": 60, "rest_state": 0, "xp": 1900, "xp_to_next": 4800, "rest_xp": 700})
	_hud.errors.show_message("WORLD_TAXI_TRAVELLING", "gold")
	await _seconds(2.5)
	await _shot("calm")


func _fight() -> void:
	var foe := _foe()
	_screen._set_target(foe)
	_health(1, 0.8)
	_health(foe, 0.5)
	_receive(Opcodes.SMSG_COOLDOWN, {"spell_id": _hud.spells.castable()[0], "category_id": 0, "duration_ms": 9000, "gcd_ms": 0})
	_receive(Opcodes.SMSG_COOLDOWN, {"spell_id": _hud.spells.castable()[2], "category_id": 0, "duration_ms": 30000, "gcd_ms": 0})
	await _seconds(3.5)
	_receive(Opcodes.SMSG_COOLDOWN, {"spell_id": _hud.spells.castable()[1], "category_id": 0, "duration_ms": 0, "gcd_ms": 1500})
	_hud.errors.show_message("SPELL_FAILED_ON_COOLDOWN")
	await _seconds(0.5)
	await _shot("fight")


func _hurt() -> void:
	_health(1, 0.18)
	_health(_foe(), 0.12)
	await _seconds(0.7)
	_hud.bell.mood = BellView.Mood.RING
	await _shot("hurt")


func _dead() -> void:
	_health(_hud.target_frame.guid, 0.0)
	await _seconds(0.4)
	await _shot("target_dead")


## With a companion, a quest being followed and a boss.
func _company() -> void:
	_health(1, 0.8)
	_health(_foe(), 0.6)
	Game.world.send_fields(Opcodes.CMSG_GROUP_ACCEPT, {})
	var giver := _named("Hermano Anselmo")
	Game.world.send_fields(Opcodes.CMSG_QUESTGIVER_HELLO, {"npc_guid": giver})
	await _seconds(0.2)
	_screen.quests.open_quest(giver, {"quest_id": QUEST, "status": Opcodes.QuestGiverStatus.QUESTGIVER_AVAILABLE})
	await _seconds(0.2)
	await _seconds(0.5)
	await _shot("quest")
	_screen.quests.accept(giver, QUEST)
	await _seconds(4.0)  # the messages of the fight go away
	_close_windows()
	await _seconds(0.3)
	await _shot("company")
	_hud.chat.submit("jefe")
	await _seconds(1.2)
	await _shot("boss")
	await _seconds(7.0)


func _windows() -> void:
	var extras := _hud.extras
	_screen.systems.trade.propose(_named("Bruma"))
	await _seconds(0.6)
	await _shot("trade")
	_close_windows()
	_receive(Opcodes.SMSG_QUESTGIVER_OFFER_REWARD, {"npc_guid": _named("Hermano Anselmo"), "quest_id": QUEST, "completion_text": "Que Dios te lo pague. Toma, para el camino.",
		"reward_xp": 250, "reward_money": 12345, "reward_items": [{"choice": 0, "item_id": 105, "count": 1}, {"choice": 1, "item_id": 102, "count": 1}, {"choice": 1, "item_id": 103, "count": 5}], "reward_reputation": []})
	_hud.quest_window._rewards.pick(1)
	await _seconds(0.5)
	await _shot("quest_reward")
	_close_windows()
	_screen.inventory.changed.emit()
	_hud.bags_window.open()
	_hud.character_window.open()
	_receive(Opcodes.SMSG_MONEY_UPDATE, {"money": 1234567, "delta": 12345, "delta_negative": 0, "reason": Opcodes.MoneyReasonCode.MONEY_VENDOR_SELL})
	await _seconds(0.5)
	await _shot("bags")
	var jerkin: InventorySlotView = _hud.bags_window._slot_views.values()[0]
	var tag := PanelContainer.new()
	tag.add_theme_stylebox_override("panel", _hud.bags_window.get_theme_stylebox("panel", "TooltipPanel"))
	tag.add_child(jerkin._make_custom_tooltip(jerkin.tooltip_text))
	tag.position = Vector2(640, 170)
	_hud.add_child(tag)
	await _shot("tag")
	tag.queue_free()
	_close_windows()
	_receive(Opcodes.SMSG_DUNGEON_OFFER, {"dungeon_id": 1, "name": "Cripta de la Marea", "description": "Bajo la abadía hay una cripta que el mar llena cada noche.",
		"min_level": 8, "max_level": 12, "players_inside": 0, "bosses_killed": 0, "bosses_total": 2})
	_hud.battle_window.open()
	await _seconds(0.3)
	_hud.battle_window._map.chosen.emit(2)
	_hud.battle_window._defend.pressed.emit()
	await _seconds(0.5)
	await _shot("breach_chosen")
	_hud.battle_window.controller.cancel()
	Game.world.send_fields(Opcodes.CMSG_GROUP_ACCEPT, {})
	for window: Control in [_hud.battle_window, _hud.character_window, _hud.options_window, _hud.spellbook_window, _hud.quest_log_window,
			_hud.help_window, _hud.map_window, extras.dungeon_window, extras.talents_window, extras.group_window, extras.friends_window, extras.professions_window, extras.achievements_window, extras.privacy_window]:
		_close_windows()
		window.open()
		await _seconds(0.5)
		await _shot(window.name.to_snake_case())


## Each state of the guild and of the fame.
func _guild_and_fame() -> void:
	var extras := _hud.extras
	_close_windows()
	extras.guild_window.open()
	await _seconds(0.5)
	await _shot("guild_none")
	_screen.systems.guild.found("Los del Faro")
	await _seconds(0.5)
	extras.guild_window._choose_member(5004)
	await _seconds(0.4)
	await _shot("guild_members")
	extras.guild_window.go_to(GuildWindow.Tab.RANKS)
	extras.guild_window._choose_rank(2)
	await _seconds(0.4)
	await _shot("guild_ranks")
	_close_windows()
	_receive(Opcodes.SMSG_TITLE_CHANGED, {"character_guid": _named("Bruma"), "title_id": 2, "show_in_chat": 1})
	_screen.quests.watch(2)
	await _seconds(0.5)
	await _shot("title_and_watched_faction")
	extras.fame_window.open()
	for tab: Array in FameWindow.TABS:
		extras.fame_window.go_to(tab[0])
		await _seconds(0.6)
		await _shot(String(tab[1]).to_lower())
	_close_windows()


func _close_windows() -> void:
	for window in _hud.find_children("*", "GameWindow", true, false):
		window.visible = false


func _named(who: String) -> int:
	for guid: int in _screen.view.views:
		if _screen.view.views[guid].fields["name"] == who:
			return guid
	return 0


func _foe() -> int:
	for guid: int in _screen.view.views:
		var u: Dictionary = _hud.state.unit(guid)
		if u.get("relation", -1) == UnitRelation.Kind.HOSTILE:
			return guid
	return 0


func _health(guid: int, part: float) -> void:
	var u: Dictionary = _hud.state.unit(guid)
	_receive(Opcodes.SMSG_UNIT_HEALTH, {"guid": guid, "health": int(u["health_max"] * part), "max_health": u["health_max"],
		"power_type": u["power_type"], "power": 62 if guid == 1 else u["power"], "max_power": 100, "secondary_power": 0})


func _receive(opcode: int, fields: Dictionary) -> void:
	Game.world.packet_received.emit(opcode, PacketCodec.write_fields(opcode, fields))


func _seconds(time: float) -> void:
	await get_tree().create_timer(time).timeout


func _shot(label: String) -> void:
	await RenderingServer.frame_post_draw
	get_viewport().get_texture().get_image().save_png(_folder.path_join("hud_%s.png" % label))
