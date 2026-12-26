class_name HudExtras
extends RefCounted
## The parts of the interface that hang from WorldSystems: quest tracker,
## big announcements, boss and party frames, hints and the windows of
## talents, group, friends, guild, professions, trade, mail, achievements,
## fame, privacy and dungeons. The Hud creates one and only gives it its place.

## Action of the keys -> the window it opens.
const WINDOW_KEYS := {"open_talents": "talents_window", "open_friends": "friends_window", "open_professions": "professions_window",
	"open_achievements": "achievements_window", "open_group": "group_window", "open_guild": "guild_window", "open_fame": "fame_window"}
## The menu of windows at the bottom right: [text, window].
const MENU: Array = [["QUESTLOG_TITLE", "quest_log_window"], ["SPELLBOOK_TITLE", "spellbook_window"], ["TALENTS_TITLE", "talents_window"],
	["PROFESSIONS_TITLE", "professions_window"], ["GROUP_TITLE", "group_window"], ["FRIENDS_TITLE", "friends_window"],
	["GUILD_TITLE", "guild_window"], ["ACHIEVEMENTS_TITLE", "achievements_window"], ["FAME_TITLE", "fame_window"], ["MAP_TITLE", "map_window"],
	["PRIVACY_TITLE", "privacy_window"]]
const LEVELS_PER_TALENT_ROW := 10

var hud: Hud
var systems: WorldSystems
var tracker := QuestTracker.new()
var announcer := Announcer.new()
var boss_frame := BossFrame.new()
var party_frames := PartyFrames.new()
var roll_panel := RollPanel.new()
var hint_panel := HintPanel.new()
var target_cast := UnitCastBar.new(118.0)
var talents_window := TalentsWindow.new()
var group_window := GroupWindow.new()
var friends_window := FriendsWindow.new()
var professions_window := ProfessionsWindow.new()
var profession_trainer_window := ProfessionTrainerWindow.new()
var trade_window := TradeWindow.new()
var mail_window := MailWindow.new()
var achievements_window := AchievementsWindow.new()
var dungeon_window := DungeonWindow.new()
var guild_window := GuildWindow.new()
var fame_window := FameWindow.new()
var privacy_window := PrivacyWindow.new()
var watched_faction := WatchedFaction.new()
var player_menu := PlayerMenu.new()
var _mail_note := UiKit.dynamic_label("MailNote")
var _dungeon_told := 0  # the one whose name has been shown
var _dungeon_button := UiKit.button("DUNGEON_TITLE", func() -> void: dungeon_window.toggle(), "DungeonButton")
var _windows_menu := PopupMenu.new()


## The frames go under the windows.
func build_frames(owner: Hud) -> void:
	hud = owner
	tracker.set_anchors_preset(Control.PRESET_TOP_RIGHT)
	tracker.grow_horizontal = Control.GROW_DIRECTION_BEGIN
	tracker.offset_right = -6
	tracker.offset_top = 212
	hud.add_child(tracker)
	party_frames.position = Vector2(8, 102)
	hud.add_child(party_frames)
	hud.add_child(roll_panel)
	boss_frame.set_anchors_preset(Control.PRESET_TOP_RIGHT)
	boss_frame.grow_horizontal = Control.GROW_DIRECTION_BEGIN
	boss_frame.offset_right = -158  # by the minimap
	boss_frame.offset_top = 6
	hud.add_child(boss_frame)
	hud.add_child(announcer)
	hud.add_child(hint_panel)
	hud.add_child(target_cast)
	var notes := UiKit.vbox(2)
	notes.name = "Notes"
	notes.set_anchors_preset(Control.PRESET_TOP_RIGHT)
	notes.grow_horizontal = Control.GROW_DIRECTION_BEGIN
	notes.offset_right = -8
	notes.offset_top = 210  # under the countdown of the bell
	_mail_note.modulate = UiTheme.color("gold")
	notes.add_child(UiKit.backed(_mail_note))
	_mail_note.visible = false
	_dungeon_button.visible = false
	notes.add_child(_dungeon_button)
	notes.add_child(watched_faction)
	hud.add_child(notes)
	notes.resized.connect(func() -> void: tracker.offset_top = 212.0 + notes.size.y)


func build_windows(bottom_right: Control) -> void:
	for w in [talents_window, group_window, friends_window, professions_window, profession_trainer_window, trade_window, mail_window, achievements_window, dungeon_window,
			guild_window, fame_window, privacy_window]:
		hud.add_child(w)
	for entry in MENU:
		_windows_menu.add_item(entry[0])
	_windows_menu.index_pressed.connect(func(i: int) -> void: _window(MENU[i][1]).toggle())
	hud.add_child(_windows_menu)
	hud.add_child(player_menu)
	var more := ObjectButton.new("chest", "HUD_MORE", "", _open_menu, "MoreButton")
	bottom_right.add_child(more)
	bottom_right.move_child(more, 0)


func setup(world_systems: WorldSystems, screen_view: WorldView) -> void:
	systems = world_systems
	var quests: QuestController = systems.marks.quests
	tracker.setup(quests)
	tracker.log_requested.connect(func() -> void: hud.quest_log_window.open())
	hud.minimap.marks = systems.marks
	hud.map_window.marks = systems.marks
	hud.map_window.places = systems.places
	hud.map_window.level = func() -> int: return hud.state.level
	boss_frame.setup(systems.encounter, hud.state, hud.spells, systems.creatures)
	party_frames.setup(systems.social, hud.state)
	party_frames.window_requested.connect(func() -> void: group_window.open())
	roll_panel.setup(systems.rolls, hud.inventory, party_frames)
	hud.loot_window.name_of = _player_name
	hint_panel.setup(systems.hints)
	talents_window.setup(hud.spells)
	group_window.setup(systems.social)
	group_window.target_name = func() -> String: return _friendly_target(screen_view)
	friends_window.setup(systems.social)
	guild_window.setup(systems.guild)
	guild_window.target_name = group_window.target_name
	fame_window.setup(systems.fame, quests)
	fame_window.own_look = func() -> Dictionary: return Game.session["character"]
	privacy_window.setup(systems.privacy)
	watched_faction.setup(quests)
	player_menu.setup(systems.social, systems.trade, systems.guild)
	for who_asks: Object in [friends_window, guild_window, player_menu]:
		who_asks.connect("whisper_requested", func(who: String) -> void: hud.chat_frame.open_input("/w %s " % who))
	hud.target_frame.gui_input.connect(func(event: InputEvent) -> void:
		var who := _friendly_target(screen_view)
		if who != "" and event is InputEventMouseButton and event.pressed and event.button_index == MOUSE_BUTTON_RIGHT:
			player_menu.open_for(hud.target_frame.guid, who, event.global_position)
			hud.target_frame.accept_event())
	professions_window.setup(systems.professions, hud.inventory)
	profession_trainer_window.setup(systems.professions, hud.inventory, hud.state)
	trade_window.setup(systems.trade, hud.inventory, hud.state)
	hud.bags_window.trade_window = trade_window
	mail_window.setup(systems.mail, hud.inventory)
	achievements_window.setup(systems.achievements)
	dungeon_window.setup(systems.dungeon)
	_connect_news()


func _window(field: String) -> GameWindow:
	return get(field) if field in self else hud.get(field)


func _connect_news() -> void:
	systems.places.zone_changed.connect(_announce_zone)
	systems.places.discovered.connect(func(place: String) -> void:
		hud.system_line(hud.tr("ZONE_DISCOVERED").format({"name": place}))
		announcer.announce({"kind": "place", "head": hud.tr("ANNOUNCE_DISCOVERED"), "title": place, "token": "gold"}))
	systems.places.place_entered.connect(func(place: Dictionary) -> void: _announce_entry(place["name"]))
	hud.state.level_gained.connect(_announce_level)
	systems.encounter.boss_defeated.connect(func(_guid: int, template_id: int) -> void:
		var boss: String = systems.creatures.get_template(template_id).get("name", "")
		# After his last words, which come just before.
		announcer.announce({"kind": "victory", "head": hud.tr("BOSS_DEFEATED"), "title": boss, "token": "gold", "seconds": 5.0}))
	systems.encounter.phase_changed.connect(func(phase: int) -> void:
		if phase > 0:
			hud.errors.show_message(hud.tr("BOSS_PHASE").format({"n": phase}), "gold"))
	hud.chat.line_added.connect(_on_chat)
	systems.social.message.connect(_say)
	systems.social.invited.connect(func(who: String, seconds: int) -> void:
		_ask("GROUP_TITLE", hud.tr("GROUP_INVITE_PROMPT").format({"name": who}), systems.social.answer_invite, seconds))
	systems.rolls.told.connect(_tell_roll)
	systems.guild.message.connect(_say)
	systems.guild.news.connect(hud.system_line)
	systems.guild.invited.connect(func(who: String, guild: String, seconds: int) -> void:
		_ask("GUILD_TITLE", hud.tr("GUILD_INVITE_PROMPT").format({"name": who, "guild": guild}), systems.guild.answer_invite, seconds))
	systems.fame.message.connect(_say)
	systems.privacy.message.connect(_say)
	systems.trade.proposed.connect(func(guid: int) -> void:
		_ask("TRADE_TITLE", hud.tr("TRADE_PROMPT").format({"name": hud.state.unit(guid).get("name", "?")}), systems.trade.answer, 30))
	systems.trade.message.connect(func(key: String, ok: bool) -> void: hud.errors.show_message(key, "gold" if ok else "error"))
	systems.mail.unread_changed.connect(func(unread: int) -> void:
		_mail_note.visible = unread > 0
		_mail_note.text = hud.tr("MAIL_UNREAD").format({"n": unread}))
	systems.professions.message.connect(_say)
	systems.professions.gathered.connect(func(items: Array) -> void:
		for item in items:
			_got(item["item_id"], item["count"]))
	systems.dungeon.state_changed.connect(func(state: Dictionary) -> void:
		_dungeon_button.visible = not state.is_empty()
		if state.get("dungeon_id", 0) != _dungeon_told:  # it comes again with each boss killed
			_dungeon_told = state.get("dungeon_id", 0)
			if _dungeon_told != 0:
				_announce_entry(state["name"]))
	systems.achievements.earned.connect(func(who: String, what: Dictionary, ours: bool) -> void:
		hud.system_line(hud.tr("ACHIEVEMENTS_NEWS").format({"name": who, "achievement": what["name"]}))
		if ours:
			announcer.announce({"kind": "achievement", "head": hud.tr("ACHIEVEMENTS_EARNED"), "title": what["name"],
				"lines": [what["description"]], "token": "gold"}))


func _say(text: String, token: String) -> void:
	hud.errors.show_message(text, token)
	if token != "error":
		hud.system_line(text)


func _got(item_id: int, count: int) -> void:
	var item: String = hud.inventory.template(item_id).get("name", hud.tr("BAGS_LOADING_ITEM"))
	hud.system_line(hud.tr("PROF_GOT").format({"item": item, "n": count}))


## A line of the chat for each thing that happens in a roll.
func _tell_roll(what: String, f: Dictionary) -> void:
	var who: int = f.get("winner_guid", f.get("player_guid", 0))
	var item: String = hud.inventory.template(f["entry"]).get("name", "") if f["entry"] != 0 else ""
	if item == "":
		item = hud.tr("LOOT_ROLL_SOMETHING")
	elif f["count"] > 1:
		item += " ×%d" % f["count"]
	var choice: String = Opcodes.LootRollChoice.find_key(f.get("choice", 0))
	var key: String = {"choice": choice.replace("LOOT_ROLL", "LOOT_CHOSE"), "number": "LOOT_ROLLED", "won": "LOOT_WON", "passed": "LOOT_ALL_PASSED"}[what]
	if f.get("by_mail", 0) == 1:
		key += "_BY_MAIL"
	if who == systems.social.my_guid:
		key += "_YOU"
	hud.system_line(hud.tr(key).format({"name": _player_name(who), "item": item, "choice": hud.tr(choice).to_lower(), "number": f.get("number", 0)}))


## Somebody of the group or in sight; otherwise, just "somebody".
func _player_name(guid: int) -> String:
	for m in systems.social.group.get("members", []):
		if m["guid"] == guid:
			return m["name"]
	return hud.state.unit(guid).get("name", hud.tr("LOOT_ROLL_SOMEONE"))


## A question from another player that expires.
func _ask(title: String, text: String, answer: Callable, seconds: int) -> void:
	var dialog := UiKit.question(title, text, "COMMON_ACCEPT", "COMMON_REFUSE")
	dialog.confirmed.connect(answer.bind(true))
	dialog.canceled.connect(answer.bind(false))
	hud.add_child(dialog)
	dialog.popup_centered()
	hud.get_tree().create_timer(seconds).timeout.connect(dialog.queue_free)


func _announce_zone(zone: Dictionary) -> void:
	hud.set_zone(zone["name"])
	if zone["name"] == "":
		return
	var lines: Array[String] = []
	if zone["max_level"] > 0:
		lines.append(hud.tr("ZONE_LEVELS").format({"levels": PlacesState.level_range(zone["min_level"], zone["max_level"])}))
	if zone["owner"] != 0:
		lines.append(hud.tr("ZONE_OWNER").format({"of_faction": GameData.of_faction(zone["owner"])}))
	if zone["sanctuary"] == 1:
		lines.append(hud.tr("ZONE_SANCTUARY"))
	elif zone["pvp"] == 1:
		lines.append(hud.tr("ZONE_PVP"))
	announcer.announce({"kind": "zone", "title": zone["name"], "lines": lines,
		"token": PlacesState.level_token(hud.state.level, zone["min_level"], zone["max_level"]) if zone["max_level"] > 0 else "gold"})


## A town or a dungeon. Not if its name is already on screen: just discovered.
func _announce_entry(place: String) -> void:
	if announcer.current().get("title", "") != place:
		announcer.announce({"kind": "entry", "title": place, "token": "gold"})


## What the new level gives, as the server says it.
func _announce_level(f: Dictionary) -> void:
	var lines: Array[String] = []
	var gains: Array[String] = []
	if f["health_delta"] > 0:
		gains.append(hud.tr("LEVEL_HEALTH").format({"n": f["health_delta"]}))
	if f["power_delta"] > 0:
		gains.append(hud.tr("LEVEL_POWER").format({"n": f["power_delta"]}))
	var stats := ["STAT_STRENGTH", "STAT_AGILITY", "STAT_STAMINA", "STAT_INTELLECT", "STAT_SPIRIT"]
	for i in mini(stats.size(), f["stat_deltas"].size()):
		if f["stat_deltas"][i]["delta"] > 0:
			gains.append("+%d %s" % [f["stat_deltas"][i]["delta"], hud.tr(stats[i])])
	if not gains.is_empty():
		lines.append(" · ".join(gains))
	if f["new_spells_available"] > 0:
		lines.append(hud.tr("LEVEL_SPELLS").format({"n": f["new_spells_available"]}))
	if f["talent_points"] > 0:
		lines.append(hud.tr("LEVEL_TALENT").format({"key": UiKit.key_name(Settings.get_value("keys", "open_talents"))}))
	announcer.announce({"kind": "level", "head": hud.tr("LEVEL_HEAD"), "title": hud.tr("LEVEL_TITLE").format({"level": f["new_level"]}),
		"lines": lines, "token": "gold", "seconds": 6.0})


## What the boss of the fight says, also big.
func _on_chat(line: Dictionary) -> void:
	if systems.encounter.is_boss(line.get("sender_guid", 0)):
		announcer.announce({"kind": "boss", "head": line["sender"], "title": line["raw_text"], "token": "chat_yell", "seconds": 5.0}, true)


func _friendly_target(view: WorldView) -> String:
	var e: EntityView = view.views.get(hud.target_frame.guid)
	return e.fields["name"] if e != null and e.fields["type"] == Opcodes.ObjectType.OBJECT_PLAYER and e.relation == UnitRelation.Kind.ALLY else ""


func _open_menu() -> void:
	_windows_menu.reset_size()
	var button: Control = hud.find_child("MoreButton", true, false)
	var at := button.get_global_rect()
	_windows_menu.position = Vector2i(at.position.x + at.size.x - _windows_menu.size.x, at.position.y - _windows_menu.size.y - 2)
	_windows_menu.popup()


## Every frame, from the Hud.
func update() -> void:
	announcer.paused = hud.loading.active
	if hud.is_death_shown():
		announcer.modulate.a = 0.0  # its panel is there
	target_cast.position = Vector2(hud.target_frame.position.x + 4, 46)
	target_cast.refresh()
	roll_panel.refresh()
	hud.target_frame.hide_mood(target_cast.visible)


func handle_key(event: InputEvent) -> bool:
	for action: String in WINDOW_KEYS:
		if event.is_action_pressed(action):
			_window(WINDOW_KEYS[action]).toggle()
			return true
	return false


