class_name Hud
extends CanvasLayer
## The v0.1 interface, laid out like WoW with our own art (cliente.md, "La
## interfaz (HUD) de la v0.1"): player and target frames top left, minimap
## and bell countdown top right, red errors top centre, chat bottom left,
## action bar and experience bar at the bottom, bag button bottom right, and
## the windows (Breach, character, options) and the Esc menu.

## Space between the player's frame and the target's.
const FRAME_GAP := 8.0

signal logout_requested
signal quit_requested

var state: UnitState
var chat: ChatController
var battle: BattleController
var player_frame := UnitFrame.new()
var target_frame := UnitFrame.new()
var minimap := Minimap.new()
var errors := ErrorText.new()
var chat_frame := ChatFrame.new()
var xp_bar := XpBar.new()
var battle_window := BattleWindow.new()
var character_window := CharacterWindow.new()
var options_window := OptionsWindow.new()
var bags_window := BagsWindow.new()
var map_window := WorldMapWindow.new()
var loot_window := LootWindow.new()
var gossip_window := GossipWindow.new()
var spellbook_window := SpellbookWindow.new()
var quest_window := QuestWindow.new()
var quest_log_window := QuestLogWindow.new()
var vendor_window := VendorWindow.new()
var help_window := HelpWindow.new()
var taxi_window := TaxiWindow.new()
var trainer_window := TrainerWindow.new()
var action_bar := ActionBar.new()
var cast_bar := CastBar.new()
var player_auras := AuraRow.new()
var target_auras := AuraRow.new()
var spells: SpellState
var death: DeathController
var _death_panel := PanelContainer.new()
var _death_text := UiKit.dynamic_label("DeathText")
var _release := UiKit.button("DEATH_RELEASE", func() -> void: death.release_spirit(), "Release")
var _reclaim := UiKit.button("DEATH_RECLAIM", func() -> void: death.reclaim_corpse(), "Reclaim")
## Our position, for the reclaim button (3 tiles from the corpse).
var player_position := Vector2.ZERO
var inventory: InventoryState
var menu := PanelContainer.new()
var loading := UiKit.label("WORLD_LOADING", "Loading")
var _bell := UiKit.dynamic_label("Bell")
var _combat := UiKit.label("HUD_IN_COMBAT", "InCombat")


func setup(unit_state: UnitState, chat_controller: ChatController, battle_controller: BattleController, view: WorldView, my_guid: int) -> void:
	state = unit_state
	chat = chat_controller
	battle = battle_controller
	player_frame.setup(state, my_guid)
	target_frame.setup(state, 0)
	target_frame.view = view
	minimap.view = view
	minimap.my_guid = my_guid
	map_window.view = view
	chat_frame.setup(chat)
	xp_bar.setup(state)
	battle_window.setup(battle)
	character_window.setup(state)
	chat.error.connect(errors.show_message)
	state.leveled_up.connect(func(level: int) -> void:
		errors.show_message(tr("HUD_LEVEL_UP").format({"level": level}), "gold"))
	state.xp_gained.connect(func(amount: int, source: int) -> void:
		system_line(tr("HUD_XP_GAINED").format({"amount": amount, "source": tr(Opcodes.XpGainSource.find_key(source))})))
	battle.bell_warning.connect(func(minutes: int) -> void:
		errors.show_message(tr("BATTLE_BELL_WARNING").format({"minutes": minutes}), "gold"))
	battle.result_received.connect(_on_battle_result)
	battle.honor_updated.connect(func(f: Dictionary) -> void:
		if f["delta"] != 0:
			system_line(tr("BATTLE_HONOR_GAINED").format({"amount": f["delta"], "total": f["honor_total"]})))
	battle.chronicle_received.connect(func(_id: int, text: String) -> void: system_line(tr("BATTLE_CHRONICLE") + "\n" + text))


func _init() -> void:
	# The theme of the root does not go through a CanvasLayer: each control
	# and window hung from it has to receive it.
	child_entered_tree.connect(func(node: Node) -> void:
		if node is Control or node is Window:
			node.theme = node.get_tree().root.theme)


func _ready() -> void:
	name = "Hud"
	player_frame.name = "PlayerFrame"
	player_frame.position = Vector2(6, 4)
	add_child(player_frame)
	_combat.position = Vector2(56, 52)
	_combat.modulate = UiTheme.color("error")
	_combat.visible = false
	add_child(UiKit.backed(_combat))
	target_frame.name = "TargetFrame"
	target_frame.position = Vector2(184, 4)
	add_child(target_frame)

	var top_right := Control.new()
	top_right.set_anchors_preset(Control.PRESET_TOP_RIGHT)
	add_child(top_right)
	minimap.name = "Minimap"
	var mm := UiTheme.size("minimap")
	minimap.size = Vector2(mm, mm)
	minimap.position = Vector2(-mm - 8, 6)
	top_right.add_child(minimap)
	_bell.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_bell.add_theme_font_size_override("font_size", UiTheme.size("font_small"))
	top_right.add_child(UiKit.backed(_bell))
	_bell.position = Vector2(-mm - 8, mm + 10)
	_bell.size = Vector2(mm, 12)

	var top := Control.new()
	top.set_anchors_preset(Control.PRESET_CENTER_TOP)
	add_child(top)
	errors.name = "Errors"
	errors.position = Vector2(-200, 92)
	errors.custom_minimum_size = Vector2(400, 0)
	errors.mouse_filter = Control.MOUSE_FILTER_IGNORE
	top.add_child(errors)

	var bottom_left := Control.new()
	bottom_left.set_anchors_preset(Control.PRESET_BOTTOM_LEFT)
	add_child(bottom_left)
	chat_frame.position = Vector2(6, -150)
	bottom_left.add_child(chat_frame)

	var bottom := Control.new()
	bottom.set_anchors_preset(Control.PRESET_BOTTOM_WIDE)
	bottom.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(bottom)
	# One panel behind the keys, the action bar and the experience text.
	var bottom_panel := Panel.new()
	bottom_panel.set_anchors_preset(Control.PRESET_CENTER_BOTTOM)
	bottom_panel.mouse_filter = Control.MOUSE_FILTER_IGNORE
	bottom_panel.add_theme_stylebox_override("panel", UiTheme.window_style())
	bottom_panel.position = Vector2(-172, -80)
	bottom_panel.size = Vector2(346, 80)
	bottom.add_child(bottom_panel)
	xp_bar.name = "XpBar"
	xp_bar.set_anchors_preset(Control.PRESET_CENTER_BOTTOM)
	xp_bar.position = Vector2(-172, -10)
	xp_bar.size = Vector2(346, 8)
	bottom.add_child(xp_bar)
	action_bar.set_anchors_preset(Control.PRESET_CENTER_BOTTOM)
	action_bar.position = Vector2(-168, -62)
	bottom.add_child(action_bar)
	cast_bar.set_anchors_preset(Control.PRESET_CENTER_BOTTOM)
	cast_bar.position = Vector2(-100, -100)
	bottom.add_child(cast_bar)
	player_auras.position = Vector2(54, 70)
	add_child(player_auras)
	add_child(target_auras)
	player_frame.resized.connect(_place_target)
	_place_target()

	var bottom_right := UiKit.hbox(2)
	bottom_right.set_anchors_preset(Control.PRESET_BOTTOM_RIGHT)
	bottom_right.grow_horizontal = Control.GROW_DIRECTION_BEGIN
	bottom_right.grow_vertical = Control.GROW_DIRECTION_BEGIN
	bottom_right.offset_right = -6
	bottom_right.offset_bottom = -14
	bottom_right.add_child(UiKit.button("HUD_CHARACTER", func() -> void: character_window.toggle(), "CharacterButton"))
	bottom_right.add_child(UiKit.button("HUD_BATTLE", func() -> void: battle_window.toggle(), "BattleButton"))
	bottom_right.add_child(UiKit.button("HUD_BAGS", func() -> void: bags_window.toggle(), "BagsButton"))
	add_child(bottom_right)

	for w in [battle_window, character_window, options_window, bags_window, map_window, loot_window, gossip_window, spellbook_window, trainer_window, quest_window, quest_log_window, vendor_window, help_window, taxi_window]:
		add_child(w)
	_death_panel.name = "DeathPanel"
	_death_panel.visible = false
	_death_panel.set_anchors_preset(Control.PRESET_CENTER_TOP)
	_death_panel.grow_horizontal = Control.GROW_DIRECTION_BOTH
	_death_panel.offset_top = 156  # under the messages
	_death_panel.custom_minimum_size = Vector2(280, 0)
	_death_panel.add_theme_stylebox_override("panel", UiTheme.window_style())
	var death_box := UiKit.vbox()
	var death_title := UiKit.label("DEATH_TITLE")
	UiTheme.style_title(death_title)
	death_title.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	death_box.add_child(death_title)
	_death_text.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_death_text.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	death_box.add_child(_death_text)
	death_box.add_child(_release)
	death_box.add_child(_reclaim)
	_death_panel.add_child(death_box)
	add_child(_death_panel)

	loading.set_anchors_preset(Control.PRESET_CENTER)
	loading.grow_horizontal = Control.GROW_DIRECTION_BOTH
	add_child(loading)

	menu.name = "Menu"
	menu.visible = false
	menu.set_anchors_preset(Control.PRESET_CENTER)
	menu.grow_horizontal = Control.GROW_DIRECTION_BOTH
	menu.grow_vertical = Control.GROW_DIRECTION_BOTH
	menu.add_theme_stylebox_override("panel", UiTheme.window_style())
	var menu_box := UiKit.vbox(UiTheme.size("gap"))
	menu.add_child(menu_box)
	menu_box.add_child(UiKit.button("OPTIONS_TITLE", _open_options, "Options"))
	menu_box.add_child(UiKit.button("HELP_TITLE", func() -> void:
		menu.visible = false
		help_window.open(), "Help"))
	menu_box.add_child(UiKit.button("WORLD_LOGOUT", func() -> void: logout_requested.emit(), "Logout"))
	menu_box.add_child(UiKit.button("WORLD_QUIT", func() -> void: quit_requested.emit(), "Quit"))
	menu_box.add_child(UiKit.button("WORLD_RESUME", func() -> void: menu.visible = false, "Resume"))
	add_child(menu)


func _exit_tree() -> void:
	IconStore.finish()


## The target goes after our frame, which grows with a long name.
func _place_target() -> void:
	target_frame.position = Vector2(player_frame.position.x + player_frame.size.x + FRAME_GAP, 4)
	target_auras.position = Vector2(target_frame.position.x + 48, 70)


## The inventory arrives after setup (it needs the world connection).
func setup_inventory(state: InventoryState) -> void:
	inventory = state
	bags_window.setup(state)
	state.failed.connect(errors.show_message)


## Death, loot and NPC talk arrive after setup (they need the world connection).
func setup_death_and_loot(death_controller: DeathController, loot: LootController, gossip: GossipController) -> void:
	death = death_controller
	death.failed.connect(errors.show_message)
	death.resurrect_offered.connect(_offer_resurrection)
	loot_window.setup(loot, inventory)
	loot.failed.connect(func(key: String) -> void:
		if key != "LOOT_OK":
			errors.show_message(key))
	loot.money_received.connect(func(amount: int) -> void:
		system_line(tr("LOOT_MONEY_RECEIVED").format({"money": LootController.format_money(amount)})))
	loot.pending.connect(func(items: int, _money: int) -> void:
		system_line(tr("LOOT_PENDING").format({"items": items})))
	gossip_window.setup(gossip)
	gossip.failed.connect(errors.show_message)


func _offer_resurrection(caster_guid: int, caster_name: String, expires_in_ms: int) -> void:
	var dialog := UiKit.question("DEATH_TITLE", tr("DEATH_RESURRECT_PROMPT").format({"name": caster_name}),
		"DEATH_ACCEPT", "DEATH_DECLINE")
	dialog.confirmed.connect(func() -> void: death.answer_resurrect(caster_guid, true))
	dialog.canceled.connect(func() -> void: death.answer_resurrect(caster_guid, false))
	add_child(dialog)
	dialog.popup_centered()
	get_tree().create_timer(expires_in_ms / 1000.0).timeout.connect(func() -> void:
		if is_instance_valid(dialog):
			dialog.queue_free())


func _update_death_panel() -> void:
	if death == null:
		return
	_death_panel.visible = death.state != DeathController.State.ALIVE
	_keep_menu_clear()
	if not _death_panel.visible:
		return
	if _death_panel.get_index() != get_child_count() - 1:
		_death_panel.move_to_front()  # nothing may cover its buttons
	_release.visible = death.state == DeathController.State.DEAD
	_reclaim.visible = death.can_reclaim(player_position)
	if death.state == DeathController.State.DEAD:
		_death_text.text = tr("DEATH_AUTO_RELEASE").format({"s": death.seconds_to_auto_release()})
	elif death.seconds_to_reclaim() > 0:
		_death_text.text = tr("DEATH_RECLAIM_IN").format({"s": death.seconds_to_reclaim()})
	else:
		_death_text.text = tr("DEATH_GHOST")


## The menu goes in the centre, or under the death window if they would touch.
func _keep_menu_clear() -> void:
	if not menu.visible:
		return
	var y := roundf((menu.get_viewport_rect().size.y - menu.size.y) / 2)
	if _death_panel.visible:
		y = maxf(y, _death_panel.get_rect().end.y + FRAME_GAP)
	menu.position.y = y


func _open_options() -> void:
	menu.visible = false
	options_window.open()


## A line in the chat's System tab (and General).
func system_line(text: String) -> void:
	chat_frame._on_line({"message_id": 0, "chat_type": ChatController.SYSTEM, "channel_id": 0, "sender": "", "text": text})


func _process(_delta: float) -> void:
	_update_death_panel()
	if battle != null and not battle.state.is_empty():
		_bell.text = "%s %s" % [tr("BATTLE_BELL_SHORT"), BattleController.format_countdown(battle.seconds_left())]


## Whether the world should ignore movement keys (typing, menu open).
func blocks_movement() -> bool:
	return chat_frame.is_typing() or menu.visible or options_window.visible


func set_in_combat(on: bool) -> void:
	_combat.visible = on


func any_window_open() -> bool:
	for w in [options_window, battle_window, character_window, bags_window, map_window, loot_window, gossip_window, spellbook_window, trainer_window, quest_window, quest_log_window, vendor_window, help_window, taxi_window]:
		if w.visible:
			return true
	return menu.visible


## Quests and vendors arrive after setup (they need the world connection).
func setup_quests_and_economy(quests: QuestController, economy: EconomyController) -> void:
	quest_window.setup(quests, inventory)
	quest_log_window.setup(quests)
	quests.message.connect(func(text: String, token: String) -> void: errors.show_message(text, token))
	vendor_window.setup(economy, inventory)
	bags_window.economy = economy
	economy.money_changed.connect(func(_m: int, delta: int) -> void:
		if delta > 0:
			system_line(tr("LOOT_MONEY_RECEIVED").format({"money": LootController.format_money(delta)})))


func setup_support(support: SupportController) -> void:
	help_window.setup(support)
	taxi_window.setup(support, func() -> int: return target_frame.guid)
	support.notice.connect(func(text: String, token: String) -> void:
		errors.show_message(text, token)
		system_line(text))
	support.summoned.connect(func(gm_name: String, _seconds: int) -> void:
		var dialog := UiKit.question("GM_SUMMON_TITLE", tr("GM_SUMMON_PROMPT").format({"name": gm_name}))
		dialog.confirmed.connect(func() -> void: support.answer_summon(true))
		dialog.canceled.connect(func() -> void: support.answer_summon(false))
		add_child(dialog)
		dialog.popup_centered())


## Spells arrive after setup (they need the world connection and our guid).
func setup_spells(state: SpellState, cast_on_target: Callable) -> void:
	spells = state
	action_bar.setup(state, cast_on_target)
	cast_bar.setup(state)
	player_auras.setup(state, player_frame.guid)
	target_auras.setup(state, 0)
	spellbook_window.setup(state)
	trainer_window.setup(state)
	state.failed.connect(errors.show_message)


func set_target(guid: int) -> void:
	if spells != null:
		target_auras.setup(spells, guid)
	target_frame.setup(state, guid)


func handle_key(event: InputEvent) -> bool:
	if event.is_action_pressed("ui_cancel"):
		for w in [options_window, battle_window, character_window, bags_window, map_window, loot_window, gossip_window, spellbook_window, trainer_window, quest_window, quest_log_window, vendor_window, help_window, taxi_window]:
			if w.visible:
				w.close()
				return true
		menu.visible = not menu.visible
		return true
	if chat_frame.is_typing():
		return false
	if event.is_action_pressed("open_battle"):
		battle_window.toggle()
		return true
	if event.is_action_pressed("open_character"):
		character_window.toggle()
		return true
	if event.is_action_pressed("open_bags"):
		bags_window.toggle()
		return true
	if event.is_action_pressed("open_map"):
		map_window.toggle()
		return true
	if event.is_action_pressed("open_spellbook"):
		spellbook_window.toggle()
		return true
	if event.is_action_pressed("open_quest_log"):
		quest_log_window.toggle()
		return true
	if action_bar.handle_key(event):
		return true
	return false


func _on_battle_result(f: Dictionary) -> void:
	var text := tr("BATTLE_RESULT_HEADER")
	for b in f["brechas"]:
		var key := "BATTLE_RESULT_CHANGED" if b["old_owner"] != b["new_owner"] else "BATTLE_RESULT_HELD"
		text += "\n" + tr(key).format({"region": BattleWindow.brecha_name(b), "faction": GameData.faction_name(b["new_owner"])})
	if f["participated"]:
		text += "\n" + tr("BATTLE_RESULT_WON" if f["won"] else "BATTLE_RESULT_LOST")
		if f["fallen"]:
			text += " " + tr("BATTLE_RESULT_FALLEN")
		text += "\n" + tr("BATTLE_RESULT_PERSONAL").format({"xp": f["xp"], "honor": f["honor"]})
	system_line(text)
	battle.ask_chronicle(f["battle_id"])
