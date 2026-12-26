class_name GroupWindow
extends GameWindow
## Our group (G; 15): who is in it, inviting by name or our target, leaving
## and, for the leader, removing somebody, passing the lead and the loot.

const LOOT_METHODS := [Opcodes.LootMethod.LOOT_FREE, Opcodes.LootMethod.LOOT_ROUND_ROBIN, Opcodes.LootMethod.LOOT_MASTER, Opcodes.LootMethod.LOOT_NEED_GREED]
## Qualities from which the loot is rolled for or given by the master.
const THRESHOLDS := [2, 3, 4]

var social: SocialController
## func() -> String: the name of the friendly player we have selected, or "".
var target_name: Callable = func() -> String: return ""
var _members := UiKit.vbox(2)
var _name := LineEdit.new()
var _invite_row := UiKit.hbox()
var _loot := UiKit.vbox(2)
var _leave := UiKit.button("GROUP_LEAVE", func() -> void: social.leave_group(), "Leave")


func _init() -> void:
	super("GROUP_TITLE", Vector2(330, 120))
	name = "GroupWindow"


func setup(controller: SocialController) -> void:
	social = controller
	controller.group_changed.connect(func() -> void:
		if visible:
			_rebuild())


func _ready() -> void:
	super()
	body.add_child(_members)
	_name.placeholder_text = "GROUP_NAME"
	_name.max_length = 12
	_name.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_name.text_submitted.connect(func(_t: String) -> void: _invite())
	_invite_row.add_child(_name)
	_invite_row.add_child(UiKit.button("GROUP_INVITE", _invite, "Invite"))
	body.add_child(_invite_row)
	body.add_child(_loot)
	body.add_child(_leave)


func _on_open() -> void:
	_name.text = target_name.call()
	_rebuild()


func _invite() -> void:
	social.invite(_name.text)
	_name.text = ""
	_name.release_focus()


func _rebuild() -> void:
	for child in _members.get_children() + _loot.get_children():
		child.get_parent().remove_child(child)
		child.queue_free()
	_invite_row.visible = social.can_invite()
	_leave.visible = social.in_group()
	if not social.in_group():
		_members.add_child(UiKit.label("GROUP_NONE"))
		return
	for m in social.group["members"]:
		var row := UiKit.hbox()
		var text := UiKit.dynamic_label()
		text.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		text.text = "%s · %s" % [m["name"], tr("GROUP_LEVEL").format({"level": m["level"]})] if m["online"] == 1 else "%s · %s" % [m["name"], tr("GROUP_OFFLINE")]
		if social.is_leader(m["guid"]):
			text.text += " · " + tr("GROUP_LEADER")
			UiKit.color_text(text, UiTheme.on_paper("gold"))
		row.add_child(text)
		if social.is_leader() and m["guid"] != social.my_guid:
			if m["online"] == 1:
				row.add_child(UiKit.button("GROUP_MAKE_LEADER", social.set_leader.bind(m["guid"])))
			row.add_child(UiKit.button("GROUP_UNINVITE", social.uninvite.bind(m["guid"])))
		_members.add_child(row)
	_rebuild_loot()


func _rebuild_loot() -> void:
	var now: int = social.group["loot_method"]
	var threshold: int = social.group["loot_threshold"]
	var master: int = social.group["master_guid"]
	_loot.add_child(UiKit.label("GROUP_LOOT"))
	var methods := UiKit.hbox(2)
	for method: int in LOOT_METHODS:
		var who := social.my_guid if method == Opcodes.LootMethod.LOOT_MASTER else 0  # until another one is chosen
		methods.add_child(_option(UiKit.button(Opcodes.LootMethod.find_key(method), social.set_loot.bind(method, threshold, who)), now == method))
	_loot.add_child(methods)
	if now == Opcodes.LootMethod.LOOT_MASTER:
		_loot.add_child(UiKit.label("GROUP_MASTER"))
		var masters := HFlowContainer.new()
		for m in social.group["members"]:
			var b := _option(UiKit.dynamic_button(m["name"], social.set_loot.bind(now, threshold, m["guid"])), m["guid"] == master)
			b.name = "Master_%d" % m["guid"]
			b.disabled = b.disabled or m["online"] == 0
			masters.add_child(b)
		_loot.add_child(masters)
	_loot.add_child(UiKit.label("GROUP_THRESHOLD"))
	var thresholds := UiKit.hbox(2)
	for quality: int in THRESHOLDS:
		thresholds.add_child(_option(UiKit.button("ITEM_QUALITY_%d" % quality, social.set_loot.bind(now, quality, master)), quality == threshold))
	_loot.add_child(thresholds)


## One of several, as it is now; only the leader changes it.
func _option(b: Button, chosen: bool) -> Button:
	b.toggle_mode = true
	b.set_pressed_no_signal(chosen)
	b.toggled.connect(func(_on: bool) -> void: b.set_pressed_no_signal(chosen))  # until the server says so
	b.disabled = not social.is_leader()
	return b
