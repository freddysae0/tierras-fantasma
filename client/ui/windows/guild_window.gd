class_name GuildWindow
extends GameWindow
## Our guild (J; 15): its members, its ranks and its message of the day.
## Choosing a member shows what our rank lets us do with them; without a
## guild, this is where one is founded.

signal whisper_requested(player_name: String)

enum Tab { MEMBERS, RANKS }

const LIST_SIZE := Vector2(470, 170)
const RIGHT_TEXTS := {GuildController.Right.CHAT_LISTEN: "GUILD_RIGHT_CHAT_LISTEN", GuildController.Right.CHAT_SPEAK: "GUILD_RIGHT_CHAT_SPEAK",
	GuildController.Right.INVITE: "GUILD_RIGHT_INVITE", GuildController.Right.REMOVE: "GUILD_RIGHT_REMOVE",
	GuildController.Right.PROMOTE: "GUILD_RIGHT_PROMOTE", GuildController.Right.DEMOTE: "GUILD_RIGHT_DEMOTE",
	GuildController.Right.SET_MOTD: "GUILD_RIGHT_SET_MOTD", GuildController.Right.MANAGE_RANKS: "GUILD_RIGHT_MANAGE_RANKS"}

var guilds: GuildController
## func() -> String: the name of the friendly player we have selected, or "".
var target_name: Callable = func() -> String: return ""
var _tab := Tab.MEMBERS
var _member := 0  # guid of the chosen one
var _rank := -1  # rank_id of the chosen one
var _outside := UiKit.vbox()
var _inside := UiKit.vbox()
var _guild_name := LineEdit.new()
var _heading := UiKit.dynamic_label("Heading")
var _motd := UiKit.dynamic_label("Motd")
var _motd_row := UiKit.hbox()
var _motd_edit := LineEdit.new()
var _tabs := UiKit.hbox(2)
var _list := UiKit.vbox(2)
var _invite_row := UiKit.hbox()
var _invite_name := LineEdit.new()
var _actions := HFlowContainer.new()
var _rank_name := LineEdit.new()
var _rank_editor := UiKit.vbox(2)


func _init() -> void:
	super("GUILD_TITLE", Vector2(500, 200))
	name = "GuildWindow"


func setup(controller: GuildController) -> void:
	guilds = controller
	controller.changed.connect(func() -> void:
		if visible:
			_rebuild())


func _ready() -> void:
	super()
	_build_outside()
	_build_inside()
	body.add_child(_outside)
	body.add_child(_inside)


func _build_outside() -> void:
	var text := UiKit.dynamic_label("FoundText")
	text.text = tr("GUILD_NONE").format({"level": GuildController.CREATE_LEVEL, "money": LootController.format_money(GuildController.CREATE_COST)})
	text.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	text.custom_minimum_size.x = LIST_SIZE.x
	_outside.add_child(text)
	_outside.add_child(_field_row(_guild_name, "GUILD_NAME", GuildController.MAX_NAME, "GUILD_FOUND", func() -> void: guilds.found(_guild_name.text)))


func _build_inside() -> void:
	UiTheme.style_title(_heading)
	UiKit.color_text(_heading, UiTheme.on_paper("gold"))
	_inside.add_child(_heading)
	_motd.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_motd.custom_minimum_size.x = LIST_SIZE.x
	_inside.add_child(_motd)
	_motd_row = _field_row(_motd_edit, "GUILD_MOTD_WRITE", GuildController.MAX_MOTD, "GUILD_MOTD_SAVE", func() -> void: guilds.set_motd(_motd_edit.text))
	_inside.add_child(_motd_row)
	_inside.add_child(_tabs)
	var scroll := ScrollContainer.new()
	scroll.custom_minimum_size = LIST_SIZE
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	_list.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	scroll.add_child(_list)
	_inside.add_child(scroll)
	_inside.add_child(_rank_editor)
	_actions.custom_minimum_size.x = LIST_SIZE.x
	_inside.add_child(_actions)
	_invite_row = _field_row(_invite_name, "GROUP_NAME", 12, "GUILD_INVITE", func() -> void: guilds.invite(_invite_name.text))
	_inside.add_child(_invite_row)


## A field with its button: Enter does the same. It empties itself, except
## the message of the day, which stays to be corrected.
func _field_row(field: LineEdit, placeholder: String, max_length: int, button_text: String, use: Callable) -> HBoxContainer:
	var row := UiKit.hbox()
	field.placeholder_text = placeholder
	field.max_length = max_length
	field.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	var go := func() -> void:
		use.call()
		if field != _motd_edit:
			field.text = ""
		field.release_focus()
	field.text_submitted.connect(func(_t: String) -> void: go.call())
	row.add_child(field)
	row.add_child(UiKit.button(button_text, go, button_text.to_pascal_case()))
	return row


func _on_open() -> void:
	_invite_name.text = target_name.call()
	if guilds.in_guild():
		guilds.ask_roster()  # levels and zones change without telling
		_motd_edit.text = guilds.guild["motd"]
	_rebuild()


func _rebuild() -> void:
	UiKit.empty([_tabs, _list, _actions, _rank_editor])
	_outside.visible = not guilds.in_guild()
	_inside.visible = guilds.in_guild()
	if not guilds.in_guild():
		return
	var members: Array = guilds.guild["members"]
	_heading.text = tr("GUILD_HEADING").format({"name": guilds.guild["name"], "online": _online(members), "n": members.size()})
	_motd.text = tr("GUILD_MOTD").format({"text": guilds.guild["motd"]})
	_motd.visible = guilds.guild["motd"] != ""
	_motd_row.visible = guilds.can(GuildController.Right.SET_MOTD)
	_invite_row.visible = _tab == Tab.MEMBERS and guilds.can(GuildController.Right.INVITE)
	for tab: Array in [[Tab.MEMBERS, "GUILD_TAB_MEMBERS"], [Tab.RANKS, "GUILD_TAB_RANKS"]]:
		var b := UiKit.button(tab[1], go_to.bind(tab[0]))
		b.toggle_mode = true
		b.button_pressed = tab[0] == _tab
		_tabs.add_child(b)
	if _tab == Tab.MEMBERS:
		_show_members(members)
	else:
		_show_ranks()


func go_to(tab: Tab) -> void:
	_tab = tab
	_rebuild()


static func _online(members: Array) -> int:
	return members.filter(func(m: Dictionary) -> bool: return m["online"] == 1).size()


# --- members ---

func _show_members(members: Array) -> void:
	if guilds.member(_member).is_empty():
		_member = 0
	var ordered := members.duplicate()
	ordered.sort_custom(func(a: Dictionary, b: Dictionary) -> bool:
		if a["online"] != b["online"]:
			return a["online"] > b["online"]
		return a["rank_id"] < b["rank_id"] or a["rank_id"] == b["rank_id"] and String(a["name"]).naturalnocasecmp_to(b["name"]) < 0)
	for m in ordered:
		var b := UiKit.dynamic_button(_text_of(m), _choose_member.bind(m["guid"]))
		b.name = "Member_%d" % m["guid"]
		_as_row(b, m["guid"] == _member)
		if m["online"] == 0:
			UiKit.color_text(b, UiTheme.color("text_dim"))  # on the button, not on the paper
		_list.add_child(b)
	_show_actions(guilds.member(_member))


static func _as_row(b: Button, chosen: bool) -> void:
	b.alignment = HORIZONTAL_ALIGNMENT_LEFT
	b.toggle_mode = true
	b.button_pressed = chosen
	b.clip_text = true
	b.size_flags_horizontal = Control.SIZE_EXPAND_FILL


func _choose_member(guid: int) -> void:
	_member = 0 if guid == _member else guid
	_rebuild()


func _text_of(m: Dictionary) -> String:
	var parts: Array[String] = [m["name"], guilds.rank(m["rank_id"]).get("name", ""),
		"%s %d" % [GameData.klass(m["class_id"]).get("name", ""), m["level"]]]
	if m["online"] == 1:
		parts.append(PlacesState.zone_info(m["zone_id"]).get("name", ""))
	else:
		parts.append(tr("GUILD_OFFLINE_TODAY") if m["days_offline"] == 0 else tr("GUILD_OFFLINE_DAYS").format({"n": m["days_offline"]}))
	return " · ".join(parts.filter(func(p: String) -> bool: return p != ""))


func _show_actions(m: Dictionary) -> void:
	if not m.is_empty() and m["guid"] != guilds.my_guid:
		if m["online"] == 1:
			_actions.add_child(UiKit.button("CHAT_MENU_WHISPER", func() -> void: whisper_requested.emit(m["name"]), "Whisper"))
		if guilds.can_promote(m):
			_actions.add_child(UiKit.button("GUILD_PROMOTE", guilds.promote.bind(m["guid"]), "Promote"))
		if guilds.can_demote(m):
			_actions.add_child(UiKit.button("GUILD_DEMOTE", guilds.demote.bind(m["guid"]), "Demote"))
		if guilds.can_remove(m):
			_actions.add_child(UiKit.button("GUILD_REMOVE", _sure.bind("GUILD_REMOVE_PROMPT", {"name": m["name"]}, guilds.remove.bind(m["guid"])), "Remove"))
		if guilds.is_master():
			_actions.add_child(UiKit.button("GUILD_MAKE_MASTER", _sure.bind("GUILD_MAKE_MASTER_PROMPT", {"name": m["name"]}, guilds.set_master.bind(m["guid"])), "MakeMaster"))
	elif guilds.can_leave():
		var alone: bool = guilds.guild["members"].size() == 1
		_actions.add_child(UiKit.button("GUILD_DISBAND" if alone else "GUILD_LEAVE",
			_sure.bind("GUILD_DISBAND_PROMPT" if alone else "GUILD_LEAVE_PROMPT", {"name": guilds.guild["name"]}, guilds.leave), "Leave"))
	else:
		var text := UiKit.label("GUILD_MASTER_STAYS")
		UiKit.color_text(text, UiTheme.on_paper("text_dim"))
		_actions.add_child(text)


## What cannot be undone asks first.
func _sure(text_key: String, values: Dictionary, what: Callable) -> void:
	var dialog := UiKit.question("GUILD_TITLE", tr(text_key).format(values))
	dialog.confirmed.connect(what)
	add_child(dialog)
	dialog.popup_centered()


# --- ranks ---

func _show_ranks() -> void:
	var ranks: Array = guilds.guild["ranks"]
	if guilds.rank(_rank).is_empty():
		_rank = -1
	for r in ranks:
		var many: int = guilds.guild["members"].filter(func(m: Dictionary) -> bool: return m["rank_id"] == r["rank_id"]).size()
		var b := UiKit.dynamic_button(tr("GUILD_RANK_ROW").format({"rank": r["name"], "n": many}), _choose_rank.bind(r["rank_id"]))
		b.name = "Rank_%d" % r["rank_id"]
		_as_row(b, r["rank_id"] == _rank)
		_list.add_child(b)
	if _rank != -1:
		_show_rank_editor(guilds.rank(_rank))
	if guilds.can_add_rank():
		_actions.add_child(UiKit.button("GUILD_RANK_ADD", func() -> void: guilds.add_rank(tr("GUILD_RANK_NEW")), "AddRank"))
	if _rank != -1 and guilds.can_delete_rank(_rank):
		_actions.add_child(UiKit.button("GUILD_RANK_DELETE", guilds.delete_rank.bind(_rank), "DeleteRank"))


func _choose_rank(rank_id: int) -> void:
	_rank = -1 if rank_id == _rank else rank_id
	_rebuild()


## What a rank can do. Only the lower ones can be changed, and never to give
## something we do not have.
func _show_rank_editor(r: Dictionary) -> void:
	var ours := guilds.can_edit_rank(r["rank_id"])
	var boxes := GridContainer.new()
	boxes.columns = 2
	boxes.add_theme_constant_override("h_separation", 14)
	for right: int in RIGHT_TEXTS:
		var box := CheckBox.new()
		box.name = "Right_%d" % right
		box.text = RIGHT_TEXTS[right]
		box.focus_mode = Control.FOCUS_NONE
		box.button_pressed = r["rights"] & right != 0
		box.disabled = not ours or not guilds.can(right)
		boxes.add_child(box)
	_rank_editor.add_child(boxes)
	if not ours:
		return
	var row := UiKit.hbox()
	_rank_name = LineEdit.new()
	_rank_name.name = "RankName"
	_rank_name.text = r["name"]
	_rank_name.max_length = GuildController.MAX_RANK_NAME
	_rank_name.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	row.add_child(_rank_name)
	row.add_child(UiKit.button("GUILD_RANK_SAVE", func() -> void:
		var rights: int = r["rights"]  # the bits we do not show stay as they are
		for right: int in RIGHT_TEXTS:
			var on: bool = (boxes.get_node("Right_%d" % right) as CheckBox).button_pressed
			rights = rights | right if on else rights & ~right
		guilds.edit_rank(r["rank_id"], _rank_name.text, rights), "SaveRank"))
	_rank_editor.add_child(row)
