class_name FriendsWindow
extends GameWindow
## Friends and ignored players (O; 15): add by name, whisper, invite, remove.
## Level, class and zone only show with a mutual friendship, as the server says.

signal whisper_requested(player_name: String)

var social: SocialController
var _friends := UiKit.vbox(2)
var _ignores := UiKit.vbox(2)
var _name := LineEdit.new()


func _init() -> void:
	super("FRIENDS_TITLE", Vector2(400, 160))
	name = "FriendsWindow"


func setup(controller: SocialController) -> void:
	social = controller
	controller.friends_changed.connect(_refresh)
	controller.group_changed.connect(_refresh)


func _ready() -> void:
	super()
	var row := UiKit.hbox()
	_name.placeholder_text = "GROUP_NAME"
	_name.max_length = 12
	_name.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_name.text_submitted.connect(func(_t: String) -> void: _use_name(social.add_friend))
	row.add_child(_name)
	row.add_child(UiKit.button("FRIENDS_ADD", func() -> void: _use_name(social.add_friend), "Add"))
	row.add_child(UiKit.button("FRIENDS_IGNORE", func() -> void: _use_name(social.ignore), "Ignore"))
	body.add_child(row)
	body.add_child(_friends)
	body.add_child(_ignores)


func _use_name(what: Callable) -> void:
	what.call(_name.text)
	_name.text = ""
	_name.release_focus()


func _on_open() -> void:
	_rebuild()


func _refresh() -> void:
	if visible:
		_rebuild()


func _rebuild() -> void:
	for child in _friends.get_children() + _ignores.get_children():
		child.queue_free()
	if social.friends.is_empty():
		_friends.add_child(UiKit.label("FRIENDS_NONE"))
	var ordered := social.friends.duplicate()
	ordered.sort_custom(func(a: Dictionary, b: Dictionary) -> bool:
		return a["online"] > b["online"] or a["online"] == b["online"] and String(a["name"]).naturalnocasecmp_to(b["name"]) < 0)
	for f in ordered:
		var row := UiKit.hbox()
		row.add_child(_text_of(f))
		if f["online"] == 1:
			row.add_child(UiKit.button("CHAT_MENU_WHISPER", func() -> void: whisper_requested.emit(f["name"])))
			if social.can_invite() and not social.is_member(f["guid"]):
				row.add_child(UiKit.button("GROUP_INVITE", social.invite.bind(f["name"])))
		row.add_child(UiKit.button("FRIENDS_REMOVE", social.remove_friend.bind(f["guid"])))
		_friends.add_child(row)
	if not social.ignores.is_empty():
		_ignores.add_child(UiKit.label("FRIENDS_IGNORES"))
	for i in social.ignores:
		var row := UiKit.hbox()
		var l := UiKit.dynamic_label()
		l.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		l.text = i["name"]
		row.add_child(l)
		row.add_child(UiKit.button("FRIENDS_REMOVE", social.stop_ignoring.bind(i["guid"])))
		_ignores.add_child(row)


func _text_of(f: Dictionary) -> Label:
	var l := UiKit.dynamic_label()
	l.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	l.text = f["name"]
	if f["online"] == 1:
		l.text += " · %s %d" % [GameData.klass(f["class_id"]).get("name", ""), f["level"]]
		var zone: String = PlacesState.zone_info(f["zone_id"]).get("name", "")
		if zone != "":
			l.text += " · " + zone
	else:
		l.text += " · " + tr("GROUP_OFFLINE" if f["mutual"] == 1 else "FRIENDS_NOT_MUTUAL")
		UiKit.color_text(l, UiTheme.on_paper("text_dim"))
	return l
