extends GutTest
## The window of the Breaches: the map on the left, the chosen one on the right.

const WorldSession := preload("res://tests/support/world_session.gd")
const MINE := 2  # of the Seal, as the character of the session
const THEIRS := 1

var session: RefCounted
var book: BattleWindow


func before_each() -> void:
	session = WorldSession.new(self)
	book = (await session.start()).hud.battle_window
	book.open()
	_receive()
	await wait_process_frames(3)


func after_each() -> void:
	session.stop()


func _breach(id: int, owner: int, estimate: int) -> Dictionary:
	return {"brecha_id": id, "region_id": 10 + id, "owner": owner, "category_id": 1, "in_grace": int(id == MINE), "own_estimate": estimate,
		"can_attack": int(owner == GameData.FACTION_VEIL), "can_defend": int(owner == GameData.FACTION_SEAL)}


func _receive(choice := 0, side := 0, status := Opcodes.BattleStatus.BATTLE_OPEN, breaches := []) -> void:
	if breaches.is_empty():
		breaches = [_breach(THEIRS, 2, Opcodes.BattleEstimate.BATTLE_ESTIMATE_PLENTY), _breach(MINE, 1, Opcodes.BattleEstimate.BATTLE_ESTIMATE_FEW)]
	book.controller._on_state({"battle_id": 1, "status": status, "bell_at_utc": 100000, "seconds_left": 5000, "brechas": breaches,
		"choice_brecha_id": choice, "choice_side": side, "choice_mode": 0, "choice_supplies": []})


func test_a_breach_of_the_enemy_can_only_be_attacked() -> void:
	book._map.chosen.emit(THEIRS)
	assert_false(book._attack.disabled)
	assert_true(book._defend.disabled)
	assert_eq(book._defend.tooltip_text, "BATTLE_ONLY_DEFEND_OWN")
	assert_false(book._grace.visible)


func test_ours_can_only_be_defended_and_says_it_is_in_grace() -> void:
	book._map.chosen.emit(MINE)
	assert_true(book._attack.disabled)
	assert_false(book._defend.disabled)
	assert_true(book._grace.visible)
	assert_eq(book._crowd._faces.size(), 2, "few of ours")


func test_the_choice_of_the_server_is_the_page_that_opens() -> void:
	book._map.selected = 0
	_receive(MINE, Opcodes.BattleSide.BATTLE_SIDE_DEFENSE)
	assert_eq(book._map.selected, MINE)
	assert_true(book._defend.button_pressed)
	assert_true(book._cancel.visible)


## A click is a request: until the server answers, nothing is chosen.
func test_the_button_waits_for_the_server() -> void:
	book._map.chosen.emit(THEIRS)
	book._attack.button_pressed = true
	book._attack.pressed.emit()
	assert_false(book._attack.button_pressed)
	assert_false(book._cancel.visible)


func test_with_the_choices_closed_there_is_nothing_to_press() -> void:
	_receive(0, 0, Opcodes.BattleStatus.BATTLE_LOCKED)
	assert_true(book._attack.disabled and book._defend.disabled)
	assert_eq(book._phase.text, "BATTLE_STATUS_BATTLE_LOCKED")


func test_every_promise_has_its_text() -> void:
	for owner_faction in [1, 2]:
		for mine in [1, 2]:
			var key := BattleWindow.promise_key(owner_faction, mine)
			assert_ne(tr(key), key)


func test_the_tears_do_not_step_on_each_other() -> void:
	for count in range(1, 9):
		var breaches := []
		for i in count:
			breaches.append(_breach(i + 1, 2, 0))
		_receive(0, 0, Opcodes.BattleStatus.BATTLE_OPEN, breaches)
		await wait_process_frames(1)
		var seen: Array[Rect2] = []
		for mark: Button in book._map._marks.values():
			var area := mark.get_global_rect()
			assert_true(book._map.get_global_rect().encloses(area), "%d: %s" % [count, area])
			for other in seen:
				assert_false(other.grow(-1).intersects(area), "%d breaches" % count)
			seen.append(area)


func test_without_a_front_the_book_says_so() -> void:
	book.controller.state["brechas"] = []
	book._map.selected = 0
	book._rebuild()
	assert_false(book._attack.visible)
	assert_eq(book._promise.text, "BATTLE_NO_FRONT")
