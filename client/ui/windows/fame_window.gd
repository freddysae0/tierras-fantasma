class_name FameWindow
extends GameWindow
## What is said of us (H; 16 and 20): our titles, what each faction thinks of
## us, the leaderboards of the season and our statistics.

enum Tab { TITLES, REPUTATION, BOARDS, STATISTICS }

const TABS := [[Tab.TITLES, "FAME_TAB_TITLES"], [Tab.REPUTATION, "FAME_TAB_REPUTATION"], [Tab.BOARDS, "FAME_TAB_BOARDS"], [Tab.STATISTICS, "FAME_TAB_STATISTICS"]]
const LIST_SIZE := Vector2(470, 220)
const SIDES := [0, GameData.FACTION_SEAL, GameData.FACTION_VEIL]  # 0: both

var fame: FameController
var quests: QuestController
## func() -> Dictionary: our own character, as the server created it.
var own_look: Callable = func() -> Dictionary: return {}
var _tab := Tab.TITLES
var _tabs := UiKit.hbox(2)
var _above := UiKit.vbox(2)
var _list := UiKit.vbox(2)
var _below := UiKit.hbox()


func _init() -> void:
	super("FAME_TITLE", Vector2(500, 200))
	name = "FameWindow"


func setup(controller: FameController, quest_controller: QuestController) -> void:
	fame = controller
	quests = quest_controller
	for pair: Array in [[fame.titles_changed, Tab.TITLES], [quests.reputation_changed, Tab.REPUTATION], [fame.board_changed, Tab.BOARDS], [fame.statistics_changed, Tab.STATISTICS]]:
		(pair[0] as Signal).connect(func() -> void:
			if visible and _tab == pair[1]:
				_rebuild())


func _ready() -> void:
	super()
	body.add_child(_tabs)
	for tab: Array in TABS:
		var b := UiKit.button(tab[1], go_to.bind(tab[0]), "Tab_%d" % tab[0])
		b.toggle_mode = true
		_tabs.add_child(b)
	body.add_child(_above)
	var scroll := ScrollContainer.new()
	scroll.custom_minimum_size = LIST_SIZE
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	_list.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	var beside_the_bar := MarginContainer.new()
	beside_the_bar.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	beside_the_bar.add_theme_constant_override("margin_right", 6)
	beside_the_bar.add_child(_list)
	scroll.add_child(beside_the_bar)
	body.add_child(scroll)
	body.add_child(_below)


func _on_open() -> void:
	go_to(_tab)


func go_to(tab: Tab) -> void:
	_tab = tab
	match tab:
		Tab.BOARDS:
			_look(fame.wanted["board"], fame.wanted["faction_side"], fame.wanted["page"])  # rebuilds
			return
		Tab.STATISTICS:
			fame.ask_statistics()
	_rebuild()


func _rebuild() -> void:
	UiKit.empty([_above, _list, _below])
	for tab: Array in TABS:
		(_tabs.get_node("Tab_%d" % tab[0]) as Button).set_pressed_no_signal(tab[0] == _tab)
	match _tab:
		Tab.TITLES: _show_titles()
		Tab.REPUTATION: _show_reputation()
		Tab.BOARDS: _show_board()
		Tab.STATISTICS: _show_statistics()


## A line of the list: a text that takes the room and what goes at its right.
func _row(text: String, right: String = "") -> HBoxContainer:
	var row := UiKit.hbox()
	var left_label := UiKit.dynamic_label()
	left_label.text = text
	left_label.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	row.add_child(left_label)
	if right != "":
		var right_label := UiKit.dynamic_label()
		right_label.text = right
		row.add_child(right_label)
	return row


func _dim(text_key: String) -> Label:
	var l := UiKit.label(text_key)
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	l.custom_minimum_size.x = LIST_SIZE.x - 20
	UiKit.color_text(l, UiTheme.on_paper("text_dim"))
	return l


# --- titles ---

func _show_titles() -> void:
	var look: Dictionary = own_look.call()
	var our_name: String = look.get("name", "")
	var body_type: int = look.get("body_type", 0)
	var heading := UiKit.dynamic_label("KnownAs")
	heading.text = tr("FAME_KNOWN_AS").format({"name": FameController.titled(our_name, fame.active_title, body_type)})
	UiTheme.style_title(heading)
	UiKit.color_text(heading, UiTheme.on_paper("gold"))
	_above.add_child(heading)
	if fame.titles.is_empty():
		_list.add_child(_dim("FAME_NO_TITLES"))
		return
	for id: int in [0] + fame.titles:
		var b := UiKit.dynamic_button(FameController.titled(our_name, id, body_type) if id != 0 else tr("FAME_WITHOUT_TITLE"), _choose_title.bind(id))
		b.name = "Title_%d" % id
		b.alignment = HORIZONTAL_ALIGNMENT_LEFT
		b.toggle_mode = true
		b.button_pressed = id == fame.active_title
		_list.add_child(b)


## The server answers at once, or in a while if we have just changed it.
func _choose_title(id: int) -> void:
	fame.choose_title(id, id != 0)
	_rebuild()


# --- reputation ---

static func tier_of(standing: int) -> Dictionary:
	var found := {}
	for t in QuestController.reputation_data()["tiers"]:
		if standing >= int(t["min_value"]):
			found = t
	return found


## [what we have over the start of the tier, how much the tier takes].
static func progress_of(standing: int) -> Array[int]:
	var data := QuestController.reputation_data()
	var top := int(data["max_value"]) + 1
	for t in data["tiers"]:
		if int(t["min_value"]) > standing:
			top = int(t["min_value"])
			break
	var bottom := int(tier_of(standing)["min_value"])
	return [standing - bottom, top - bottom]


func _show_reputation() -> void:
	_above.add_child(_dim("FAME_REPUTATION_HINT"))
	for f in QuestController.reputation_data()["factions"]:
		var id := int(f["id"])
		if not quests.reputation.has(id):
			continue  # we do not know them yet
		var progress := progress_of(quests.reputation[id])
		var row := _row(f["name"], "%s · %d/%d" % [tier_of(quests.reputation[id])["name"], progress[0], progress[1]])
		var watched := quests.watched_faction == id
		var b := UiKit.button("FAME_WATCHING" if watched else "FAME_WATCH", quests.watch.bind(0 if watched else id), "Watch_%d" % id)
		b.toggle_mode = true
		b.button_pressed = watched
		row.add_child(b)
		_list.add_child(row)


# --- leaderboards ---

func _look(which: int, side: int, page: int) -> void:
	fame.look_at_board(which, side, page)


func _show_board() -> void:
	var wanted := fame.wanted
	var boards := UiKit.hbox(2)
	for key: String in Opcodes.LeaderboardBoard:
		var id: int = Opcodes.LeaderboardBoard[key]
		boards.add_child(_choice(key, id == wanted["board"], _look.bind(id, wanted["faction_side"], 0)))
	_above.add_child(boards)
	var sides := UiKit.hbox(2)
	for side: int in SIDES:
		var text := tr("FAME_BOTH_SIDES") if side == 0 else GameData.faction_name(side)
		var b := UiKit.dynamic_button(text, _look.bind(wanted["board"], side, 0))
		b.name = "Side_%d" % side
		b.toggle_mode = true
		b.button_pressed = side == wanted["faction_side"]
		sides.add_child(b)
	_above.add_child(sides)
	var board := fame.board
	if board.is_empty():
		_list.add_child(_dim("FAME_LOADING"))
		return
	if board["result"] != Opcodes.LeaderboardResult.LEADERBOARD_OK:
		_list.add_child(_dim(Opcodes.LeaderboardResult.find_key(board["result"])))
		return
	_above.add_child(_own_place(board))
	if board["rows"].is_empty():
		_list.add_child(_dim("FAME_BOARD_EMPTY"))
	for r in board["rows"]:
		var row := _row("%d. %s · %s" % [r["rank"], r["name"], GameData.klass(r["class_id"]).get("name", "")], str(r["value"]))
		UiKit.color_text(row.get_child(0), UiTheme.on_paper("faction_seal" if r["faction_side"] == GameData.FACTION_SEAL else "faction_veil"))
		_list.add_child(row)
	var back := UiKit.button("FAME_PAGE_BACK", _look.bind(wanted["board"], wanted["faction_side"], wanted["page"] - 1), "PageBack")
	back.disabled = wanted["page"] == 0
	_below.add_child(back)
	var next := UiKit.button("FAME_PAGE_NEXT", _look.bind(wanted["board"], wanted["faction_side"], wanted["page"] + 1), "PageNext")
	next.disabled = not fame.has_next_page()
	_below.add_child(next)


func _choice(text_key: String, chosen: bool, on_pressed: Callable) -> Button:
	var b := UiKit.button(text_key, on_pressed, text_key.to_pascal_case())
	b.toggle_mode = true
	b.button_pressed = chosen
	return b


func _own_place(board: Dictionary) -> Label:
	var l := UiKit.dynamic_label("OwnPlace")
	var parts: Array[String] = [tr("FAME_OWN_PLACE").format({"rank": board["own_rank"], "value": board["own_value"]}) if board["own_rank"] > 0 else tr("FAME_NO_PLACE")]
	var season := FameController.season_name(board["season_id"])
	if season != "":
		parts.append(season)
	if board["computed_at"] > 0:
		var date := Time.get_datetime_dict_from_unix_time(board["computed_at"] + int(Time.get_time_zone_from_system()["bias"]) * 60)
		parts.append(tr("FAME_COMPUTED_AT").format({"time": "%02d:%02d" % [date["hour"], date["minute"]]}))
	l.text = " · ".join(parts)
	UiKit.color_text(l, UiTheme.on_paper("gold"))
	return l


# --- statistics ---

func _show_statistics() -> void:
	if fame.statistics.is_empty():
		_list.add_child(_dim("FAME_LOADING"))
		return
	for key: String in Opcodes.StatisticId:
		_list.add_child(_row(tr("FAME_" + key), str(fame.statistics.get(Opcodes.StatisticId[key], 0))))
