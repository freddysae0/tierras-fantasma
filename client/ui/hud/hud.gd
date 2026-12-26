class_name Hud
extends CanvasLayer
## The v0.1 interface, laid out like WoW with our own art (cliente.md, "La
## interfaz (HUD) de la v0.1"): player and target frames top left, minimap,
## sign of the zone and bell top right, the rabbit with the messages top
## centre, chat bottom left, action bar and road of experience at the bottom,
## the things that open windows bottom right, and the windows and the Esc menu.

## Space between the player's frame and the target's.
const FRAME_GAP := 8.0
## The centre of the minimap, from the top right corner: its serpent needs room.
const MINIMAP_CENTER := Vector2(-80, 70)
const BELL_SIZE := Vector2(60, 50)
const BAR_WIDTH := 448.0
## How often the slow things (bell, zone) are looked at, in seconds.
const SLOW := 0.25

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
var ship_window := ShipWindow.new()
var staff_window := StaffWindow.new()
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
var loading := LoadingScreen.new()
var extras := HudExtras.new()
var herald := Herald.new()
var bell := BellView.new()
var _bell := UiKit.dynamic_label("Bell")
var _bell_note := UiKit.dynamic_label("BellNote")
var _slow_left := 0.0
var _zone := UiKit.dynamic_label("Zone")
var _objects: Array[ObjectButton] = []
var _combat := UiKit.label("HUD_IN_COMBAT", "InCombat")


func setup(unit_state: UnitState, chat_controller: ChatController, battle_controller: BattleController, view: WorldView, my_guid: int) -> void:
	state = unit_state
	chat = chat_controller
	staff_window.chat = chat
	battle = battle_controller
	player_frame.setup(state, my_guid)
	target_frame.setup(state, 0)
	player_frame.view = view
	target_frame.view = view
	minimap.view = view
	map_window.view = view
	chat_frame.setup(chat)
	xp_bar.setup(state)
	battle_window.setup(battle)
	character_window.setup(state)
	chat.error.connect(errors.show_message)
	state.leveled_up.connect(func(level: int) -> void:
		system_line(tr("HUD_LEVEL_UP").format({"level": level})))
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
			if node.theme == null:  # the windows bring theirs, of vellum
				node.theme = node.get_tree().root.theme)


func _ready() -> void:
	name = "Hud"
	player_frame.name = "PlayerFrame"
	player_frame.position = Vector2(6, 4)
	add_child(player_frame)
	_combat.position = Vector2(8, 85)
	_combat.modulate = UiTheme.color("error")
	_combat.visible = false
	add_child(UiKit.inked(_combat))
	target_frame.name = "TargetFrame"
	target_frame.mirrored = true
	add_child(target_frame)
	_build_top_right()

	var top := Control.new()
	top.set_anchors_preset(Control.PRESET_CENTER_TOP)
	add_child(top)
	errors.name = "Errors"
	errors.position = Vector2(-200, 92)
	errors.custom_minimum_size = Vector2(400, 0)
	errors.mouse_filter = Control.MOUSE_FILTER_IGNORE
	herald.setup(errors)
	herald.position = Vector2(0, errors.position.y - Herald.SIZE.y + 5.0)
	top.add_child(herald)
	top.add_child(errors)
	top.add_child(herald.paws)

	var bottom_left := Control.new()
	bottom_left.set_anchors_preset(Control.PRESET_BOTTOM_LEFT)
	add_child(bottom_left)
	chat_frame.position = Vector2(8, -140)
	bottom_left.add_child(chat_frame)

	var bottom := Control.new()
	bottom.set_anchors_preset(Control.PRESET_BOTTOM_WIDE)
	bottom.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(bottom)
	# One panel behind the action bar; under it, the road of the snail.
	var bottom_panel := Panel.new()
	bottom_panel.set_anchors_preset(Control.PRESET_CENTER_BOTTOM)
	bottom_panel.mouse_filter = Control.MOUSE_FILTER_IGNORE
	bottom_panel.add_theme_stylebox_override("panel", _bar_style())
	bottom_panel.position = Vector2(-BAR_WIDTH / 2.0, -118)
	bottom_panel.size = Vector2(BAR_WIDTH, 63)
	bottom.add_child(bottom_panel)
	xp_bar.name = "XpBar"
	xp_bar.set_anchors_preset(Control.PRESET_CENTER_BOTTOM)
	xp_bar.position = Vector2(-BAR_WIDTH / 2.0, -23)
	xp_bar.size = Vector2(BAR_WIDTH, 18)
	xp_bar.mouse_filter = Control.MOUSE_FILTER_IGNORE
	bottom.add_child(xp_bar)
	action_bar.set_anchors_preset(Control.PRESET_CENTER_BOTTOM)
	action_bar.position = Vector2(-(ActionBar.SLOTS * (ActionBar.SLOT_SIZE + 3) - 3) / 2.0, -100)
	bottom.add_child(action_bar)
	cast_bar.set_anchors_preset(Control.PRESET_CENTER_BOTTOM)
	cast_bar.position = Vector2(-100, -138)
	bottom.add_child(cast_bar)
	player_auras.position = Vector2(82, 64)
	add_child(player_auras)
	add_child(target_auras)
	player_frame.resized.connect(_place_target)
	_place_target()

	extras.build_frames(self)

	var bottom_right := UiKit.hbox(2)
	bottom_right.set_anchors_preset(Control.PRESET_BOTTOM_RIGHT)
	bottom_right.grow_horizontal = Control.GROW_DIRECTION_BEGIN
	bottom_right.grow_vertical = Control.GROW_DIRECTION_BEGIN
	bottom_right.offset_right = -6
	bottom_right.offset_bottom = -6
	for thing: Array in [["helmet", "HUD_CHARACTER", "open_character", character_window, "CharacterButton"],
			["sack", "HUD_BAGS", "open_bags", bags_window, "BagsButton"], ["tear", "HUD_BATTLE", "open_battle", battle_window, "BattleButton"],
			["map", "KEY_OPEN_MAP", "open_map", map_window, "MapButton"], ["book", "KEY_OPEN_QUEST_LOG", "open_quest_log", quest_log_window, "QuestLogButton"]]:
		var object := ObjectButton.new(thing[0], thing[1], thing[2], thing[3].toggle, thing[4])
		_objects.append(object)
		bottom_right.add_child(object)
	options_window.visibility_changed.connect(func() -> void:  # the keys may be others now
		for object in _objects:
			object.queue_redraw())
	add_child(bottom_right)

	for w in [battle_window, character_window, options_window, bags_window, map_window, loot_window, gossip_window, spellbook_window, trainer_window, quest_window, quest_log_window, vendor_window, help_window, taxi_window, ship_window, staff_window]:
		add_child(w)
	extras.build_windows(bottom_right)
	_death_panel.name = "DeathPanel"
	_death_panel.visible = false
	_death_panel.set_anchors_preset(Control.PRESET_CENTER_TOP)
	_death_panel.grow_horizontal = Control.GROW_DIRECTION_BOTH
	_death_panel.offset_top = 160  # under the messages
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
	extras.systems = null  # they know each other: neither would be freed
	IconStore.finish()


## The minimap, the sign with the zone and the bell.
func _build_top_right() -> void:
	var top_right := Control.new()
	top_right.set_anchors_preset(Control.PRESET_TOP_RIGHT)
	add_child(top_right)
	minimap.name = "Minimap"
	var mm := UiTheme.size("minimap")
	minimap.size = Vector2(mm, mm)
	minimap.position = MINIMAP_CENTER - minimap.size / 2.0
	top_right.add_child(minimap)
	_zone.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_zone.add_theme_color_override("font_color", UiTheme.color("ink"))
	_zone.add_theme_stylebox_override("normal", ErrorText._sign())
	UiTheme.style_title(_zone)
	_zone.add_theme_font_size_override("font_size", UiTheme.size("font_sign"))
	_zone.visible = false
	top_right.add_child(_zone)
	bell.name = "BellView"
	bell.size = BELL_SIZE
	bell.position = Vector2(MINIMAP_CENTER.x - 74, 158)
	top_right.add_child(bell)
	_bell.position = Vector2(bell.position.x + BELL_SIZE.x - 3, 161)
	_bell.add_theme_font_size_override("font_size", UiTheme.size("font_title"))
	top_right.add_child(UiKit.inked(_bell))
	_bell_note.position = _bell.position + Vector2(0, 23)
	_bell_note.modulate = UiTheme.color("vellum")
	top_right.add_child(UiKit.inked(_bell_note))


static func _bar_style() -> StyleBoxFlat:
	var s := Ink.style(UiTheme.color("bar_panel"), 17, UiTheme.size("ink")).duplicate() as StyleBoxFlat
	s.shadow_color = UiTheme.color("ink")
	s.shadow_size = 1
	s.shadow_offset = Vector2(0, 3)
	return s


## The name of the zone we are in, on its sign under the minimap.
func set_zone(zone_name: String) -> void:
	_zone.visible = zone_name != ""
	_zone.text = UiKit.shortened(zone_name, UiTheme.title_font(), 136.0, UiTheme.size("font_sign"))
	_zone.reset_size()
	_zone.position = Vector2(roundf(MINIMAP_CENTER.x - _zone.get_combined_minimum_size().x / 2.0), 131)


## The target goes after our frame, which grows with a long name.
func _place_target() -> void:
	target_frame.position = Vector2(player_frame.position.x + player_frame.size.x + FRAME_GAP, 4)
	target_auras.position = Vector2(target_frame.position.x + 4, 62)


## The inventory arrives after setup (it needs the world connection).
func setup_inventory(state: InventoryState) -> void:
	inventory = state
	bags_window.setup(state)
	character_window.setup_inventory(bags_window)
	character_window.find_player = func() -> EntityView: return player_frame.portrait.entity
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
	# Its own method, not a lambda: if it is already closed, there is nothing to call.
	get_tree().create_timer(expires_in_ms / 1000.0).timeout.connect(dialog.queue_free)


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


func is_death_shown() -> bool:
	return _death_panel.visible


func _process(delta: float) -> void:
	_update_death_panel()
	extras.update()
	_slow_left -= delta
	if _slow_left <= 0.0:
		_slow_left = SLOW
		_update_bell()


func _update_bell() -> void:
	var known := battle != null and not battle.state.is_empty()
	for part: Control in [bell, _bell, _bell_note]:
		part.visible = known
	if not known:
		return
	var seconds := battle.seconds_left()
	bell.mood = BellView.mood_for(seconds, battle.is_ringing())
	_bell.text = BattleController.format_countdown(seconds)
	_bell_note.text = tr("HUD_BELL_NOW" if bell.mood == BellView.Mood.RING else "HUD_BELL_WAIT")


## Whether the world should ignore movement keys (typing, menu open).
func blocks_movement() -> bool:
	return chat_frame.is_typing() or menu.visible or options_window.visible or loading.active \
		or get_viewport().gui_get_focus_owner() is LineEdit


func set_in_combat(on: bool) -> void:
	_combat.visible = on


func any_window_open() -> bool:
	return menu.visible or _top_window() != null


## The open window in front of the others, or null.
func _top_window() -> GameWindow:
	for i in range(get_child_count() - 1, -1, -1):
		var w := get_child(i) as GameWindow
		if w != null and w.visible:
			return w
	return null


## Quests and vendors arrive after setup (they need the world connection).
func setup_quests_and_economy(quests: QuestController, economy: EconomyController) -> void:
	quest_window.setup(quests, inventory)
	quest_log_window.setup(quests)
	quests.message.connect(func(text: String, token: String) -> void: errors.show_message(text, token))
	vendor_window.setup(economy, inventory)
	bags_window.economy = economy
	# Every income comes here, also the one of the loot: written only once.
	economy.money_changed.connect(func(_m: int, delta: int) -> void:
		if delta > 0:
			system_line(tr("LOOT_MONEY_RECEIVED").format({"money": LootController.format_money(delta)})))


func setup_support(support: SupportController) -> void:
	help_window.setup(support)
	taxi_window.setup(support, func() -> int: return target_frame.guid)
	ship_window.setup(support, func() -> int: return target_frame.guid)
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
		extras.target_cast.follow(spells, guid)
	target_frame.setup(state, guid)


func handle_key(event: InputEvent) -> bool:
	if event.is_action_pressed("ui_cancel"):
		var top := _top_window()
		if top != null:
			top.close()
			return true
		menu.visible = not menu.visible
		return true
	if chat_frame.is_typing():
		return false
	if event.is_action_pressed("open_staff") and Game.session.get("access_level", 0) > 0:
		staff_window.toggle()
		return true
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
	return extras.handle_key(event) or action_bar.handle_key(event)


func _on_battle_result(f: Dictionary) -> void:
	var text := tr("BATTLE_RESULT_HEADER")
	for b in f["brechas"]:
		var key := "BATTLE_RESULT_CHANGED" if b["old_owner"] != b["new_owner"] else "BATTLE_RESULT_HELD"
		text += "\n" + tr(key).format({"region": BattleWindow.brecha_name(b), "of_faction": GameData.of_faction(b["new_owner"])})
	if f["participated"]:
		text += "\n" + tr("BATTLE_RESULT_WON" if f["won"] else "BATTLE_RESULT_LOST")
		if f["fallen"]:
			text += " " + tr("BATTLE_RESULT_FALLEN")
		text += "\n" + tr("BATTLE_RESULT_PERSONAL").format({"xp": f["xp"], "honor": f["honor"]})
	system_line(text)
	battle.ask_chronicle(f["battle_id"])
