class_name FameController
extends RefCounted
## Titles, leaderboards and statistics (20). The names of the titles and the
## seasons are game data (client/data/achievements.json, generated).

signal titles_changed
signal board_changed
signal statistics_changed
## Somebody in sight, or us, has changed the title: what goes with the name.
signal title_shown(guid: int, title_id: int)
signal message(text: String, color_token: String)

const PAGE_SIZE := 25
const LAST_PAGE := 9
## The rhythm the server accepts.
const TITLE_INTERVAL_MS := 5000
const BOARD_INTERVAL_MS := 3000
const STATISTICS_INTERVAL_MS := 5000

var world: Transport
var my_guid := 0
var titles: Array[int] = []
var active_title := 0
var show_in_chat := false
## What we want to look at, and the last answer about it ({} while it comes).
var wanted := {"board": Opcodes.LeaderboardBoard.BOARD_SEASON_HONOR, "faction_side": 0, "page": 0}
var board := {}
var statistics := {}  # StatisticId -> value
var _title_request := PacedRequest.new(TITLE_INTERVAL_MS)
var _board_request := PacedRequest.new(BOARD_INTERVAL_MS)
var _statistics_request := PacedRequest.new(STATISTICS_INTERVAL_MS)
var _wanted_title := {}
var _wants_statistics := false
var _dispatcher := PacketDispatcher.new()


static func title(id: int) -> Dictionary:
	for t in AchievementController.data()["titles"]:
		if int(t["id"]) == id:
			return t
	return {}


static func season_name(id: int) -> String:
	for s in AchievementController.data()["seasons"]:
		if int(s["season_id"]) == id:
			return s["name"]
	return ""


## «Escudera Aldara» or «Aldara, la Trazamapas»; the name alone without a title.
static func titled(character_name: String, title_id: int, body_type: int) -> String:
	var t := title(title_id)
	if t.is_empty():
		return character_name
	var text := title_text(t, body_type)
	return "%s %s" % [text, character_name] if t["position"] == "prefix" else "%s, %s" % [character_name, text]


## [param body_type]: 0, the male form; 1, the female one (characters.json).
static func title_text(t: Dictionary, body_type: int) -> String:
	return t["text_female" if body_type == 1 else "text_male"]


func _init(world_connection: Transport, own_guid: int) -> void:
	world = world_connection
	my_guid = own_guid
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.register(Opcodes.SMSG_KNOWN_TITLES, func(f: Dictionary) -> void:
		titles.assign(f["titles"].map(func(t: Dictionary) -> int: return t["title_id"]))
		show_in_chat = f["show_in_chat"] == 1
		_show_title(my_guid, f["active_title"]))
	_dispatcher.register(Opcodes.SMSG_TITLE_EARNED, func(f: Dictionary) -> void:
		if not titles.has(f["title_id"]):
			titles.append(f["title_id"])
		titles_changed.emit())
	_dispatcher.register(Opcodes.SMSG_TITLE_LOST, func(f: Dictionary) -> void:
		titles.erase(f["title_id"])
		if active_title == f["title_id"]:
			_show_title(my_guid, 0)
		titles_changed.emit())
	_dispatcher.register(Opcodes.SMSG_SET_TITLE_RESULT, func(f: Dictionary) -> void:
		if f["result"] != Opcodes.TitleResult.TITLE_OK:
			message.emit(TranslationServer.translate(Opcodes.TitleResult.find_key(f["result"])), "error")
		titles_changed.emit())
	_dispatcher.register(Opcodes.SMSG_TITLE_CHANGED, func(f: Dictionary) -> void:
		if f["character_guid"] == my_guid:
			show_in_chat = f["show_in_chat"] == 1
		_show_title(f["character_guid"], f["title_id"]))
	_dispatcher.register(Opcodes.SMSG_LEADERBOARD, _on_board)
	_dispatcher.register(Opcodes.SMSG_STATISTICS, func(f: Dictionary) -> void:
		_wants_statistics = false
		for s in f["stats"]:
			statistics[s["stat"]] = s["value"]
		statistics_changed.emit())
	_dispatcher.listen(world)


## Leaving the world: stops listening to the server.
func close() -> void:
	_wants_statistics = false
	for request: PacedRequest in [_title_request, _board_request, _statistics_request]:
		request.cancel()
	_dispatcher.close()


## 0: without a title.
func choose_title(title_id: int, in_chat: bool) -> void:
	_wanted_title = {"title_id": title_id, "show_in_chat": int(in_chat)}
	_title_request.ask(_send_title)


func _send_title() -> void:
	world.send_fields(Opcodes.CMSG_SET_TITLE, _wanted_title)


func look_at_board(which: int, faction_side: int, page: int) -> void:
	wanted = {"board": which, "faction_side": faction_side, "page": clampi(page, 0, LAST_PAGE)}
	board = {}
	_board_request.ask(_send_board)
	board_changed.emit()


func _send_board() -> void:
	world.send_fields(Opcodes.CMSG_LEADERBOARD_QUERY, wanted)


func ask_statistics() -> void:
	_wants_statistics = true
	_statistics_request.ask(_send_statistics)


## If it is too soon the server says nothing: we ask again.
func _send_statistics() -> void:
	world.send_fields(Opcodes.CMSG_STATISTICS_QUERY, {})
	_statistics_request.when_free(func() -> void:
		if _wants_statistics:
			_statistics_request.ask(_send_statistics))


## The server does not say how many pages there are: a page that is not full
## is the last one.
func has_next_page() -> bool:
	return not board.is_empty() and board["rows"].size() == PAGE_SIZE and wanted["page"] < LAST_PAGE


func _on_board(f: Dictionary) -> void:
	if f["result"] == Opcodes.LeaderboardResult.LEADERBOARD_RATE_LIMITED:
		_board_request.ask(_send_board)
		return
	for field: String in wanted:
		if f[field] != wanted[field]:
			return  # the player has already asked for another one
	board = f
	board_changed.emit()


func _show_title(guid: int, title_id: int) -> void:
	if guid == my_guid:
		active_title = title_id
		titles_changed.emit()
	title_shown.emit(guid, title_id)
