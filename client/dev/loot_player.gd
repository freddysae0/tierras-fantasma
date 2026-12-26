extends "res://dev/group_player.gd"
## One of the three clients of a game about sharing loot (--play-mode=loot,
## tools/jugar.ps1 -Botin): A, B and C are of the Seal and hunt together, once
## per case of S9-S12 of odd/tasks/sistema-12-botin.md. In the data of this
## game every creature drops one GOOD and one COMMON (tools/multijugador.py),
## which afterwards counts them in the database: none lost, none repeated.

const ATTEMPTS := 5  # to kill something, in each hunt
const GOOD := 241  # a ring of uncommon quality, for anybody from level 12 on
const COMMON := 414
const NEED := Opcodes.LootRollChoice.LOOT_ROLL_NEED
const GREED := Opcodes.LootRollChoice.LOOT_ROLL_GREED
const PASS := Opcodes.LootRollChoice.LOOT_ROLL_PASS
const BUTTONS := {NEED: "Need", GREED: "Greed", PASS: "Pass"}
const ROLL_TIMEOUT := 60.0  # Loot.RollSeconds

var _told := []  # [opcode, fields] of what the server says about loot
var _hunt := 0
var _corpse := 0


func _run() -> void:
	if not await _register() or not await _create():
		await _finish("enter_failed")
		return
	_world_since = Time.get_ticks_msec()
	if not await _meet("in_world") or EVERYBODY.any(sync.is_gone):
		await _finish("somebody_missing")
		return
	await _go_where_it_is_prepared("loot")
	await _make_a_group()
	await _need_beats_greed()
	await _nobody_answers()
	await _wins_while_away()
	await _comes_back_in_time()
	await _master_gives()
	await _free_for_all()
	await _leaves_the_group_and_wins()
	await _finish("done")


# --- The script ----------------------------------------------------------------

func _make_a_group() -> void:
	if role == "A":
		await _wait_posts("waiting_to_join", ["B", "C"], 30.0)  # nobody hears an invitation before that
		for who in ["B", "C"]:
			_social().invite(sync.read("self", who)["name"])
			await _wait_posts("joined", [who], 30.0)
	else:
		sync.post("waiting_to_join")
		await _wait_for(func() -> bool: return _question() != null, 60.0)
		if _question() != null:  # it is modal: while it is open no other button works
			_question().get_ok_button().pressed.emit()
		await _wait_for(_social().in_group, 10.0)
		sync.post("joined")
	await _wait_for(func() -> bool: return _social().group.get("members", []).size() == 3, 10.0)
	check(1, "S9", "a_new_group_rolls_what_is_uncommon", _social().group.get("loot_method") == Opcodes.LootMethod.LOOT_NEED_GREED
		and _social().group.get("loot_threshold") == 2, {"group": _social().group.get("loot_method")})
	await _meet("grouped")


## In the middle of a fight nobody may leave the world.
func _log_out() -> bool:
	await _wait_for(func() -> bool: return not _world().combat.in_combat, 20.0)
	return await super()


func _question() -> ConfirmationDialog:
	for dialog: ConfirmationDialog in _world().find_children("*", "ConfirmationDialog", true, false):
		if dialog.visible:
			return dialog
	return null


func _need_beats_greed() -> void:
	await _kill_one()
	await _open_in_order(2)
	await _see_the_roll(2)
	await _choose({"A": GREED, "B": NEED, "C": PASS}[role])
	await _expect_winner(2, "S10", "B")
	await _leave_the_corpse()


func _nobody_answers() -> void:
	await _kill_one()
	await _open_in_order(3)
	await _see_the_roll(3)
	var passed := await _wait_for(func() -> bool: return _heard_of(Opcodes.SMSG_LOOT_ALL_PASSED).size() > 0, ROLL_TIMEOUT + 10.0)
	check(3, "S11", "without_an_answer_everybody_passes", passed, {})
	var had := _count(GOOD)
	await _leave_the_corpse()
	sync.post("got_after_passing", {"rings": _count(GOOD) - had})
	await _wait_posts("got_after_passing", EVERYBODY, 30.0)
	var rings := EVERYBODY.map(func(who: String) -> int: return int(sync.read("got_after_passing", who).get("rings", 0)))
	check(3, "S10", "one_takes_what_nobody_wanted", rings.count(1) == 1 and rings.count(0) == 2, {"rings": rings})


## C chooses need and logs out: the ring is its own, by mail.
func _wins_while_away() -> void:
	await _kill_one()
	await _open_in_order(4)
	await _see_the_roll(4)
	if role == "C":
		await _choose(NEED)
		await _log_out()
		sync.post("away_with_need")
		await _wait_posts("won_by_who_is_away", ["A", "B"], 60.0)
		await _enter()
		check(4, "S11", "the_prize_comes_by_mail", await _wait_for(func() -> bool: return _systems().mail.unread > 0, 10.0), {"unread": _systems().mail.unread})
	else:
		await _wait_posts("away_with_need", ["C"], 60.0)
		await _choose(GREED)
		await _expect_winner(4, "S11", "C")
		check(4, "S11", "says_that_it_goes_by_mail", _good_wins().any(func(f: Dictionary) -> bool: return f["by_mail"] == 1), {})
		sync.post("won_by_who_is_away")
	await _meet("back_from_mail", 90.0)
	await _leave_the_corpse()


## C logs out without choosing and comes back: the roll is still there.
func _comes_back_in_time() -> void:
	await _kill_one()
	await _open_in_order(5)
	await _see_the_roll(5)
	if role == "C":
		await _log_out()
		await _enter()
		var again := await _wait_for(func() -> bool: return not _good_rolls().is_empty(), 5.0)
		check(5, "S11", "the_roll_comes_again", again and _systems().rolls.seconds_left(_good_rolls()[0]) < ROLL_TIMEOUT - 15.0,
			{"rolls": _good_rolls().size(), "left": _systems().rolls.seconds_left(_good_rolls()[0]) if again else -1})
		await shot("the_roll_again")
		await _choose(NEED)
		sync.post("chosen_after_coming_back")
	else:
		await _wait_posts("chosen_after_coming_back", ["C"], 60.0)
		await _choose(GREED)
	await _expect_winner(5, "S11", "C")
	await _leave_the_corpse()


func _master_gives() -> void:
	await _share_with(Opcodes.LootMethod.LOOT_MASTER, _guids["A"])
	var had := _count(GOOD)
	await _kill_one()
	await _open_in_order(6)
	var there := _loot_items().any(func(i: Dictionary) -> bool: return i["entry"] == GOOD)
	check(6, "S9", "only_the_master_sees_what_is_good", there == (role == "A"), {"sees": there})
	check(6, "S9", "nothing_is_rolled", _good_rolls().is_empty(), {})
	await _meet("master_looked", 60.0)
	if role == "A":
		await _open()
		for item in _loot_items():
			if item["entry"] == GOOD:
				await press("Item_%d" % item["loot_slot"])
				await _wait(0.3)
				await shot("master_asks_who")
				var menu: PopupMenu = _world().hud.loot_window.candidates_menu
				for i in menu.item_count:
					if menu.get_item_metadata(i) == _guids["C"]:
						menu.index_pressed.emit(i)
				menu.hide()
		await _wait(1.0)
	await _meet("master_gave", 60.0)
	check(6, "S9", "the_master_gives_it_to_c", _count(GOOD) == had + (1 if role == "C" else 0), {"had": had, "has": _count(GOOD)})
	await _leave_the_corpse()


func _free_for_all() -> void:
	await _share_with(Opcodes.LootMethod.LOOT_FREE)
	var had := _count(GOOD)
	await _kill_one()
	if role == "B":
		await _open()
		await shot("free_for_all")
		_world().loot.take_all()
		await _wait(1.0)
	await _meet("b_took_all", 60.0)
	check(7, "S9", "b_takes_it_without_a_roll", _count(GOOD) == had + (1 if role == "B" else 0) and _heard_of(Opcodes.SMSG_LOOT_START_ROLL).is_empty(),
		{"had": had, "has": _count(GOOD)})
	await _leave_the_corpse()


## In turns; B leaves the group in the middle of the roll and wins it.
func _leaves_the_group_and_wins() -> void:
	await _share_with(Opcodes.LootMethod.LOOT_ROUND_ROBIN)
	await _kill_one()
	await _open_in_order(8)
	await _see_the_roll(8)
	if role == "B":
		_social().leave_group()
		await _wait_for(func() -> bool: return not _social().in_group(), 5.0)
		sync.post("left")
	await _wait_posts("left", ["B"], 30.0)
	await _choose(NEED if role == "B" else PASS)
	await _expect_winner(8, "S11", "B")
	await _leave_the_corpse()


# --- Hunting -------------------------------------------------------------------

## A finds a creature and waits for the others beside it before killing it.
func _kill_one() -> void:
	_hunt += 1
	_told.clear()
	_corpse = 0
	if role == "A":
		for attempt in ATTEMPTS:
			if await _hunt_down(attempt):
				break
		sync.post("killed_%d" % _hunt, {"guid": _corpse})
	else:
		for attempt in ATTEMPTS:
			await _wait_for(func() -> bool: return _killed() or _has_prey(attempt), 90.0)
			if _killed():
				break
			await _help_with(attempt)
		await _wait_posts("killed_%d" % _hunt, ["A"], 60.0)
		_corpse = PartySync.guid_of(sync.read("killed_%d" % _hunt, "A"))
	check(_hunt + 1, "S18", "a_creature_dies", _corpse != 0, {})
	await _wait(1.0)


func _killed() -> bool:
	return sync.missing("killed_%d" % _hunt, ["A"]).is_empty()


func _prey_step(attempt: int) -> String:
	return "prey_%d_%d" % [_hunt, attempt]


func _has_prey(attempt: int) -> bool:
	return sync.missing(_prey_step(attempt), ["A"]).is_empty()


func _hunt_down(attempt: int) -> bool:
	var tones: Dictionary = sync.read("creatures", PREPARER)
	var with_loot: Array = sync.read("with_loot", PREPARER).get("entries", []).map(func(e: float) -> int: return int(e))
	var prey := _nearest(func(e: Node) -> bool:
		var entry := int(e.fields["template_id"])  # the small animals drop nothing
		return (e.fields["type"] == Opcodes.ObjectType.OBJECT_CREATURE and not e.dead and with_loot.has(entry)
			and tones.get(str(entry), {}).get("1", "green") != "green"))
	var near := prey != 0 and await _go_to(func() -> Vector2: return _tile_of(prey), 3.0, 40.0)
	if not near:
		await _explore()
		prey = 0
	var here: Vector2 = _world().player.position
	sync.post(_prey_step(attempt), {"x": here.x, "y": here.y, "guid": prey})
	await _wait_posts("there_%d_%d" % [_hunt, attempt], ["B", "C"], 70.0)
	if prey == 0 or not await _kill(prey):
		return false
	_corpse = prey
	return true


## The others go where A is, so that the loot is also theirs, and fight too.
func _help_with(attempt: int) -> void:
	var at: Dictionary = sync.read(_prey_step(attempt), "A")
	await _travel_to(Vector2(at.get("x", 0.0), at.get("y", 0.0)), 6.0, 60.0)
	sync.post("there_%d_%d" % [_hunt, attempt])
	if PartySync.guid_of(at) != 0:
		await _kill(PartySync.guid_of(at))


## True once it is dead.
func _kill(prey: int) -> bool:
	var until := Time.get_ticks_msec() + 40000
	while Time.get_ticks_msec() < until:
		var e: Node = _world().view.views.get(prey)
		if e == null:
			return false
		if e.dead:
			return true
		if _distance(prey) > ATTACK_RANGE:
			await _go_to(func() -> Vector2: return _tile_of(prey), ATTACK_RANGE, 2.0)
		if _world().combat.attacking != prey:
			_world().combat.attack(prey)
		await key(KEY_1)
		await _wait(0.5)
	return false


# --- The corpse ------------------------------------------------------------------

func _open() -> bool:
	if not await _go_to(func() -> Vector2: return _tile_of(_corpse), 1.2, 20.0):
		return false
	_world().loot.open(_corpse)
	return await _wait_for(_world().loot.is_open, 3.0)


## One after another, and nobody closes until all have looked: what is not
## good is only for whose turn it is, and only this one can see it.
func _open_in_order(number: int) -> void:
	var before := {"B": "A", "C": "B"}
	if before.has(role):
		await _wait_posts("opened_%d" % _hunt, [before[role]], 60.0)
	var opened := await _open()
	await shot("corpse_%d" % number)
	sync.post("opened_%d" % _hunt, {"common": _loot_items().any(func(i: Dictionary) -> bool: return i["entry"] == COMMON), "opened": opened})
	await _wait_posts("opened_%d" % _hunt, EVERYBODY, 60.0)
	var owners := EVERYBODY.filter(func(who: String) -> bool: return sync.read("opened_%d" % _hunt, who).get("common", false))
	check(number, "S9", "one_has_the_turn", owners.size() == 1, {"owners": owners})


func _see_the_roll(number: int) -> void:
	var shown := await _wait_for(func() -> bool: return not _good_rolls().is_empty() and _panel().visible, 5.0)
	check(number, "S16", "the_roll_is_shown", shown, {"rolls": _good_rolls().size()})
	await shot("roll_%d" % number)
	await _meet("saw_roll_%d" % _hunt, 60.0)


## With the buttons of the panel, all the rolls there are: sometimes the
## creature drops something else that is good.
func _choose(choice: int) -> void:
	for i in 6:
		var waiting: Array = _systems().rolls.waiting()
		if waiting.is_empty():
			return
		var roll: Dictionary = waiting[0]
		var ours := choice if roll["can_need"] == 1 or choice != NEED else GREED
		var row: Control = _panel().row_of(roll["roll_id"])
		if row == null or not await click(row.find_child(BUTTONS[ours], true, false)):
			problem("roll_button_did_not_work", {"choice": ours, "entry": roll["entry"], "can_need": roll["can_need"]})
		await _wait(0.4)


func _expect_winner(number: int, spec: String, who: String) -> void:
	await _wait_for(func() -> bool: return not _good_wins().is_empty(), ROLL_TIMEOUT + 10.0)
	var won := _good_wins()
	var right: bool = won.size() == 1 and won[0]["winner_guid"] == _guids[who]
	check(number, spec, "wins_%s" % who, right, {"won": won})
	await _wait(0.5)
	await shot("won_%d" % number)


## Each takes what it may, A the last: nothing is left behind.
func _leave_the_corpse() -> void:
	await _meet("done_with_%d" % _hunt, 90.0)
	for who in ["C", "B", "A"]:
		if role == who:
			if _corpse != 0 and await _open():
				_world().loot.take_all()
				await _wait(0.6)
				_world().loot.release()
				await _wait(0.4)
			_close_windows()
			sync.post("cleaned_%d" % _hunt)
		await _wait_posts("cleaned_%d" % _hunt, [who], 40.0)


func _share_with(method: int, master: int = 0) -> void:
	if role == "A":
		_social().set_loot(method, 2, master)
	var set_up := await _wait_for(func() -> bool: return _social().group.get("loot_method", -1) == method, 10.0)
	check(_hunt + 2, "S9", "the_group_knows_the_method", set_up, {"method": method})
	await _meet("method_%d" % method, 60.0)


# --- Senses --------------------------------------------------------------------

func _on_packet(opcode: int, payload: PackedByteArray) -> void:
	super(opcode, payload)
	if opcode in [Opcodes.SMSG_LOOT_START_ROLL, Opcodes.SMSG_LOOT_ROLL, Opcodes.SMSG_LOOT_ROLL_WON, Opcodes.SMSG_LOOT_ALL_PASSED]:
		_told.append([opcode, PacketCodec.read_fields(opcode, payload)])


func _heard_of(opcode: int) -> Array:
	return _told.filter(func(t: Array) -> bool: return t[0] == opcode).map(func(t: Array) -> Dictionary: return t[1])


## Who won the ring: the other things that drop do not matter here.
func _good_wins() -> Array:
	var ours := _heard_of(Opcodes.SMSG_LOOT_START_ROLL).filter(func(f: Dictionary) -> bool: return f["entry"] == GOOD).map(func(f: Dictionary) -> int: return f["roll_id"])
	return _heard_of(Opcodes.SMSG_LOOT_ROLL_WON).filter(func(f: Dictionary) -> bool: return ours.has(f["roll_id"]))


func _systems() -> WorldSystems:
	return _world().hud.extras.systems


func _social() -> SocialController:
	return _systems().social


func _panel() -> RollPanel:
	return _world().hud.extras.roll_panel


func _good_rolls() -> Array:
	return _systems().rolls.waiting().filter(func(r: Dictionary) -> bool: return r["entry"] == GOOD) if _in_world() else []


func _loot_items() -> Array:
	return _world().loot.loot.get("items", [])


func _count(entry: int) -> int:
	var total := 0
	for item: Dictionary in _world().hud.inventory.slots.values():
		if item["item_id"] == entry:
			total += item["count"]
	return total
