extends "res://dev/auto_player.gd"
## One of the three clients of a multiplayer game (--play-mode=group,
## tools/jugar.ps1 -Multijugador): A and B are of the Seal, C of the Veil.
## They play together the same script against the same server and write down
## whether S68-S71 of odd/tasks/calidad-del-juego.md are true for each of them.
##
## They wait for each other with PartySync. Levels and places are prepared by
## tools/multijugador.py (role P) while the characters are out of the world:
## there is no shortcut in the server. A check that fails does not stop the
## game: it is written down and the script goes on. Never exported.

const PartySync := preload("res://dev/party_sync.gd")
const NameTone := preload("res://dev/name_tone.gd")
const EVERYBODY := ["A", "B", "C"]
const PREPARER := "P"
const VIEW_RADIUS := 42.0  # tiles: further than this nobody is seen (21, R15)
const FIGHT_SECONDS := 150.0
## Closer than this (tiles) the dot of another is under our own in the maps.
const MIN_APART := 5.0
const STRETCH := 25.0  # tiles of a long way walked at a time
## A stop this long in the middle of a walk is seen as a jerk.
const LONGEST_STOP_MS := 200.0

var role := ""
var sync_directory := ""
## "protocol": if a click does not attack, ask the server directly, to rehearse
## the rest of the script. What the click did is written down all the same.
var attack_by := "click"

var sync: RefCounted
var _guids := {}  # role -> guid
var _chosen_look := {}
var _names := {}  # guid -> name, of everybody seen
var _zone := {}  # last SMSG_ZONE_CHANGED
var _heard := {}  # what the server has said since _listen_again()
var _health := {}  # guid -> every health we have been told, in order
var _connected_world: Node


func _ready() -> void:
	report["role"] = role
	report["checks"] = []
	report["attack_by"] = attack_by
	sync = PartySync.new(sync_directory, role)
	_listen_again()
	super()


func _run() -> void:
	if not await _register() or not await _create():
		await _finish("enter_failed")
		return
	_world_since = Time.get_ticks_msec()
	# Without one of the three, the rest would look like faults of the game.
	if not await _meet("in_world") or EVERYBODY.any(sync.is_gone):
		await _finish("somebody_missing")
		return
	await _allies_meet()
	await _go_where_it_is_prepared("safe")
	await _no_attacks_where_it_is_safe()
	await _go_where_it_is_prepared("contested")
	await _everybody_is_seen()
	await _one_walks()
	await _fight_to_the_death()
	await _no_attacks_between_allies()
	await _one_logs_out_and_returns_as_a_novice()
	await _one_walks_away()
	await _one_disconnects()
	await _finish("done")


func _finish(result: String) -> void:
	var moved := {}
	for guid in probe.others:
		moved[_names.get(guid, str(guid))] = probe.others[guid]
	report["others_moving"] = moved
	sync.post(PartySync.GONE, {"result": result})
	await super(result)


# --- The script ----------------------------------------------------------------

## 1. In the starting zone of both: they see each other, and cannot fight.
func _allies_meet() -> void:
	if role == "C":
		await _meet("allies_met", 120.0)
		return
	var other := "B" if role == "A" else "A"
	if role == "B":  # both start on the same tile: their dots would be one
		var aside := _find_tile(_is_dry_and_apart, 12)
		await _go_to(func() -> Vector2: return aside, 0.5, 15.0)
	await _meet("allies_apart", 60.0, ["A", "B"])
	await _look_at(1, other)
	_check_creature_names(1)
	await _meet("allies_looked", 60.0, ["A", "B"])
	if role == "A":
		await _try_to_attack(1, other, "ally", false)
	await _meet("allies_met", 120.0)


func _is_dry_and_apart(x: int, y: int) -> bool:
	var view: Node = _world().view
	return view.is_walkable(x, y) and view.water_at(Vector2(x + 0.5, y + 0.5)) == 0.0 \
		and Vector2(x, y).distance_to(_world().player.position) >= MIN_APART + 1.0


## 2. Both of level 12, but in a starting zone: neither blows nor spells.
func _no_attacks_where_it_is_safe() -> void:
	check(2, "S70", "zone_is_safe", _zone.get("pvp", 1) == 0, {"zone": _zone})
	if role != "B":
		await _look_at(2, "C" if role == "A" else "A")
	_check_creature_names(2)
	await _meet("safe_looked", 60.0)
	if role == "A":
		await _try_to_attack(2, "C", "enemy_in_a_safe_zone", false)
	await _meet("safe_done", 90.0)


## 3. In the contested zone the three see each other: world, minimap and map.
func _everybody_is_seen() -> void:
	check(3, "S70", "zone_is_contested", _zone.get("pvp", 0) == 1, {"zone": _zone, "level": _level()})
	for who in _others():
		await _look_at(3, who)
	await _meet("contested_looked", 90.0)


## 4. A walks and runs; the others must see it move without jerks.
func _one_walks() -> void:
	var guid: int = _guids.get("A", 0)
	if role != "A":
		probe.others.erase(guid)
		probe.forget()
	await _meet("ready_to_walk", 60.0)
	if role == "A":
		var started: Vector2 = _world().player.position
		for run in [false, true]:
			hold(KEY_SHIFT, run)
			for leg in [[KEY_D, 2.0], [KEY_A, 2.0], [KEY_S, 1.0], [KEY_W, 1.0]]:
				hold(leg[0], true)
				await _wait(leg[1])
				hold(leg[0], false)
		hold(KEY_SHIFT, false)
		await _wait(1.0)
		sync.post("walked", {"away": started.distance_to(_world().player.position)})
		await _meet("seen_walking", 60.0)
		return
	await _wait(3.0)
	await shot("seen_walking")
	await _wait_posts("walked", ["A"], 60.0)
	var seen: Dictionary = probe.others.get(guid, {})
	# 6 s walking (4 tiles/s) and 6 s running (6.4), less what the turns take.
	var expected := 6.0 * (4.0 + 4.0 * Movement.RUN_FACTOR) * TerrainData.TILE_PIXELS
	check(4, "S71", "seen_walking", seen.get("pixels", 0.0) > expected * 0.8, {"pixels": seen.get("pixels", 0.0), "expected": expected})
	check(4, "S71", "seen_without_jumps", null if seen.is_empty() else seen["jumps"] == 0 and seen["longest_stop_ms"] <= LONGEST_STOP_MS, seen)
	await _meet("seen_walking", 60.0)


## 5. A attacks C, C defends itself, one dies, is a ghost and comes back.
func _fight_to_the_death() -> void:
	_health.clear()
	if role == "A":
		await _try_to_attack(5, "C", "enemy", true)
		sync.post("attacked")
	elif role == "C":
		await _wait_posts("attacked", ["A"], 60.0)
		await _try_to_attack(5, "A", "enemy_back", true)
	await _meet("fighting", 60.0)
	if role == "B":
		await shot("fight_seen")
	else:
		await _fight_until_one_dies(_guids["C" if role == "A" else "A"])
	sync.post("fought", {"dead": _in_world() and _world().death.state != DeathController.State.ALIVE})
	await _wait_posts("fought", EVERYBODY, FIGHT_SECONDS + 30.0)
	var fallen := ""
	for who in ["A", "C"]:
		if sync.read("fought", who).get("dead", false):
			fallen = who
	check(5, "S70", "one_dies", fallen != "", {"who": fallen})
	if fallen == "":
		for what in ["health_drops", "seen_dying", "ghost_is_not_seen", "seen_back_to_life"]:
			check(5, "S71", what, null, {"why": "nobody_died"})
		return
	await _check_health(fallen)
	if role == fallen:
		await _come_back_to_life()
	else:
		await _see_it_come_back(fallen)
	await _meet("after_the_fight", 60.0)


## 6. Same faction, level and zone: they cannot.
func _no_attacks_between_allies() -> void:
	if role == "A":
		await _try_to_attack(6, "B", "ally_in_the_contested_zone", false)
	await _meet("allies_tried", 90.0)


## 7. B logs out: nobody sees it. It returns with level 9: C cannot attack it.
func _one_logs_out_and_returns_as_a_novice() -> void:
	if role == "B":
		await _log_out()
		sync.post("out_novice")
		await _wait_posts("placed_novice", [PREPARER], 60.0)
		await _enter()
		check(7, "S70", "is_a_novice", _level() == 9, {"level": _level()})
	else:
		check(7, "S71", "vanishes_on_logout", await _wait_for(func() -> bool: return not _sees("B"), 50.0), {})
		await shot("without_b")
		check(7, "S71", "returns", await _wait_for(func() -> bool: return _sees("B"), 60.0), {})
	await _meet("novice_is_back", 90.0)
	if role == "C":
		await _try_to_attack(7, "B", "novice", false)
	await _meet("novice_tried", 90.0)


## 7. A goes far away: it is no longer seen, neither does it see the others.
func _one_walks_away() -> void:
	if role == "A":
		hold(KEY_SHIFT, true)
		for leg in 6:
			var to: Vector2 = _world().player.position + Vector2(10, 0)
			await _go_to(func() -> Vector2: return to, 1.0, 6.0)
		hold(KEY_SHIFT, false)
		await _wait(1.0)
		sync.post("far", {"x": _world().player.position.x})
		check(7, "S71", "vanish_when_far", not _sees("B") and not _sees("C"), {"x": _world().player.position.x})
	else:
		await _wait_posts("far", ["A"], 60.0)
		check(7, "S71", "vanishes_when_far", await _wait_for(func() -> bool: return not _sees("A"), 5.0), {})
	await shot("far")
	await _meet("far_seen", 60.0)


## 7. C closes the game without logging out.
func _one_disconnects() -> void:
	if role == "C":
		await _wait(0.5)  # it leaves as it is: _run() ends here
	elif role == "B":
		await _wait_posts("the_end", ["C"], 30.0)
		check(7, "S71", "vanishes_on_disconnect", await _wait_for(func() -> bool: return not _sees("C"), 15.0), {})
		await shot("alone")


# --- Looking at the others -------------------------------------------------------

func _others() -> Array:
	return EVERYBODY.filter(func(who: String) -> bool: return who != role)


func _view_of(who: String) -> Node:
	return _world().view.views.get(_guids.get(who, 0)) if _in_world() else null


func _sees(who: String) -> bool:
	return _view_of(who) != null


## Everything S68 and S71 say about how a player looks to another.
func _look_at(number: int, who: String) -> void:
	var seen := await _wait_for(func() -> bool: return _sees(who) and _view_of(who).has_art(), 20.0)
	check(number, "S71", "sees_%s" % who, seen, {})
	if not _sees(who):
		return
	await _wait(1.0)  # the minimap refreshes every 0.25 s
	var e: Node = _view_of(who)
	var theirs: Dictionary = sync.read("self", who)
	var label := _label_of(e, theirs["name"])
	check(number, "S71", "name_%s" % who, label != null and label.is_visible_in_tree(), {"expected": theirs["name"]})
	var looks := {"race_id": int(e.fields["race_id"]), "class_id": int(e.fields["class_id"])}
	var expected := {"race_id": int(theirs["race_id"]), "class_id": int(theirs["class_id"])}
	for slot in GameData.APPEARANCE_SLOTS:
		looks[slot] = int(e.fields[slot])
		expected[slot] = int(theirs["look"][slot])
	check(number, "S71", "looks_%s" % who, looks == expected, {"seen": looks, "expected": expected})
	var tone := expected_tone(_faction(role), _faction(who))
	if label != null:
		_check_tone(number, "name_tone_%s" % who, NameTone.drawn(label), tone)
	click_on(_world(), _guids[who], MOUSE_BUTTON_LEFT)
	await _wait(0.5)
	var framed: bool = _world().hud.target_frame.guid == _guids[who]
	check(number, "S69", "click_selects_%s" % who, framed, {})
	if framed:
		_check_tone(number, "frame_tone_%s" % who, NameTone.drawn(_label_of(_world().hud.target_frame, theirs["name"])), tone)
	await shot("sees_%s" % who)
	await _check_dots(number, who, tone)
	await _forget_target()


func _label_of(node: Node, text: String) -> Label:
	for label: Label in node.find_children("*", "Label", true, false):
		if label.text.begins_with(text):
			return label
	return null


## Minimap and map: there is a dot, of its colour and unlike those of creatures.
func _check_dots(number: int, who: String, tone: String) -> void:
	var picture := await _picture()
	var mini_at := _minimap_point(_guids[who])
	_check_dot(number, "minimap", who, tone, picture, mini_at)
	# Dots that touch or cover each other cannot be measured: they are left out.
	var dots := UnitDots.of(_world().view)
	for dot in dots:
		dot["at"] = _minimap_point(dot["guid"])
	var measurable := picture != null and mini_at != Vector2.INF and NameTone.is_alone(_guids[who], dots) \
		and _distance(_guids[who]) >= MIN_APART - 0.5
	var mine := {}
	if measurable:
		mine = NameTone.dot_of(picture, dots.filter(func(d: Dictionary) -> bool: return d["guid"] == _guids[who]).front())
	var creatures := []
	for unit in dots:
		if not unit["player"] and unit["at"] != Vector2.INF and picture != null and NameTone.is_alone(unit["guid"], dots):
			var seen := NameTone.dot_of(picture, unit)
			if not seen.is_empty():
				creatures.append(seen)
	var alike := creatures.filter(func(d: Dictionary) -> bool: return not mine.is_empty() and not NameTone.is_bigger(mine, d))
	check(number, "S71", "minimap_unlike_creatures_%s" % who, null if not measurable or creatures.is_empty() else not mine.is_empty() and alike.is_empty(),
		{"dot": mine, "creatures": creatures.size(), "alike": alike.slice(0, 3)})
	await key(Settings.get_value("keys", "open_map"))
	await _wait(1.5)
	picture = await _picture()
	var map: Node = _world().hud.map_window
	check(number, "S71", "map_opens", map.visible, {})
	var offset: Vector2 = (map.MAP_SIZE / 2 - map.player_position).round()
	_check_dot(number, "map", who, tone, picture, map._canvas.get_global_transform_with_canvas() * (offset + _tile_of(_guids[who])))
	await shot("map_with_%s" % who)
	await key(Settings.get_value("keys", "open_map"))


func _check_dot(number: int, where: String, who: String, tone: String, picture: Image, at: Vector2) -> void:
	var hidden := _distance(_guids[who]) < MIN_APART - 0.5
	var dot := NameTone.dot(picture, at) if picture != null and at != Vector2.INF and not hidden else {}
	var tile := _tile_of(_guids[who])
	var ground := TerrainData.color(maxi(0, _world().hud.minimap._terrain_at(floori(tile.x), floori(tile.y)))).to_html(false)
	check(number, "S71", "%s_dot_%s" % [where, who], null if dot.is_empty() else dot["color"] != ground, {"dot": dot, "ground": ground})
	check(number, "S68", "%s_tone_%s" % [where, who], null if dot.is_empty() else dot["tone"] == tone, {"dot": dot, "expected": tone})


## Where the minimap draws somebody, on screen; INF if it is out of it.
func _minimap_point(guid: int) -> Vector2:
	var minimap: Control = _world().hud.minimap
	var radius := minimap.size.x / 2.0
	var away: Vector2 = (_tile_of(guid) - _world().player.position) * radius / minimap.TILES_RADIUS
	if away.length() >= radius - UnitDots.PLAYER_RADIUS:
		return Vector2.INF
	return minimap.get_global_transform_with_canvas() * (Vector2(radius, radius) + away)


## What is on screen, or null without a window.
func _picture() -> Image:
	if DisplayServer.get_name() == "headless":
		return null
	await RenderingServer.frame_post_draw
	var image := get_viewport().get_texture().get_image()
	probe.forget()
	return image


## What the colour of a name must be, for a player of [param mine].
static func expected_tone(mine: int, theirs: int) -> String:
	return "green" if mine == theirs else "red"


func _check_tone(number: int, what: String, color: Color, expected: String) -> void:
	check(number, "S68", what, NameTone.of(color) == expected, {"color": color.to_html(false), "tone": NameTone.of(color), "expected": expected})


## The names of the creatures and people around, with what the data of the
## server says they are (posted by the tool); plants and veins, none of the three.
func _check_creature_names(number: int) -> void:
	var tones: Dictionary = sync.read("creatures", PREPARER)
	var wrong := []
	var looked := {}
	for guid in _world().view.views:
		var e: Node = _world().view.views[guid]
		var type := int(e.fields["type"])
		var label := _label_of(e, e._base_name)
		if type == Opcodes.ObjectType.OBJECT_PLAYER or label == null:
			continue
		var tone := NameTone.of(NameTone.drawn(label))
		var expected := "other"
		if type != Opcodes.ObjectType.OBJECT_GAMEOBJECT:
			expected = tones.get(str(int(e.fields["template_id"])), {}).get(str(_faction(role)), "")
			if expected == "":
				continue
		looked[expected] = int(looked.get(expected, 0)) + 1
		if tone != expected:
			var line := "%s: %s, expected %s" % [e._base_name, tone, expected]
			if not wrong.has(line):
				wrong.append(line)
	check(number, "S68", "creature_name_tones", null if looked.is_empty() else wrong.is_empty(), {"looked": looked, "wrong": wrong})


# --- Fighting --------------------------------------------------------------------

## A right click and an ability on somebody. With [param allowed], both must
## hurt; without it, nothing happens and, unless it is an ally, the game says why.
func _try_to_attack(number: int, who: String, case: String, allowed: bool) -> void:
	var guid: int = _guids.get(who, 0)
	if not _sees(who) or not await _go_to(func() -> Vector2: return _tile_of(guid), ATTACK_RANGE, 25.0):
		check(number, "S70", "attack_" + case, null, {"why": "not_reachable"})
		return
	await _wait_for(func() -> bool: return _world().hud.errors.get_child_count() == 0, 5.0)
	_listen_again()
	click_on(_world(), guid, MOUSE_BUTTON_RIGHT)
	await _wait(1.0)
	await shot("right_click_" + case)
	check(number, "S69", "right_click_selects_" + case, _world().hud.target_frame.guid == guid, {})
	var started: bool = _heard["attacks"].has(guid)
	if allowed:
		check(number, "S69", "right_click_attacks_" + case, started, _heard.duplicate(true))
	else:
		# An ally is not even asked for; an enemy is, and the server refuses.
		var harmless := not (asked_to_attack(_heard) if _faction(who) == _faction(role) else started)
		check(number, "S69", "right_click_does_not_attack_" + case, harmless, _heard.duplicate(true))
		if _faction(who) != _faction(role):
			check(number, "S69", "refusal_is_explained_" + case, _heard["messages"].any(_is_spanish), {"messages": _heard["messages"]})
	if attack_by == "protocol" and not started:
		_world().combat.attack(guid)
		await _wait(1.0)
		report["steps"].append({"at": _clock(), "step": "asked_by_protocol", "case": case, "started": _heard["attacks"].has(guid),
			"answers": _heard["swing_errors"].duplicate()})
	if _world().combat.selection != guid:
		click_on(_world(), guid, MOUSE_BUTTON_LEFT)
	await key(KEY_1)
	await _wait(3.0)  # some take 2 s to cast
	await shot("ability_" + case)
	if allowed:
		return  # what each blow does is seen in the fight
	check(number, "S70", "cannot_hurt_" + case, _heard["attacks"].is_empty() and _heard["blows"] == 0 and _heard["spells"] == 0,
		_heard.duplicate(true))
	_world().combat.stop()
	await _forget_target()


## Whether the game asked the server to attack, with leave or without it.
static func asked_to_attack(heard: Dictionary) -> bool:
	return not heard["attacks"].is_empty() or not heard["swing_errors"].is_empty()


## Esc, but only with a target: without one it opens the menu.
func _forget_target() -> void:
	if _world().hud.target_frame.guid != 0:
		await key(KEY_ESCAPE)


## Blows and abilities, following the other if it moves away.
func _fight_until_one_dies(guid: int) -> void:
	var until := Time.get_ticks_msec() + int(FIGHT_SECONDS * 1000)
	var captured := false
	while _in_world() and Time.get_ticks_msec() < until and _world().death.state == DeathController.State.ALIVE:
		var e: Node = _world().view.views.get(guid)
		if e == null or e.dead:
			break
		if _distance(guid) > ATTACK_RANGE:
			await _go_to(func() -> Vector2: return _tile_of(guid), ATTACK_RANGE, 2.0)
		if _world().combat.attacking != guid:
			click_on(_world(), guid, MOUSE_BUTTON_RIGHT)
			if attack_by == "protocol":
				_world().combat.attack(guid)
		await key(KEY_1)
		await _wait(0.8)
		if not captured:
			captured = true
			await shot("fighting")
	await _wait(0.5)
	check(5, "S70", "blows_hurt", _heard["blows"] > 0, _heard.duplicate(true))
	check(5, "S70", "abilities_hurt", _heard["spells"] > 0, {"spells": _heard["spells"], "errors": _heard["spell_errors"]})


## Every client was told the same: the health that drops until there is none.
func _check_health(fallen: String) -> void:
	var told: Array = _health.get(_guids[fallen], [])
	sync.post("health", {"told": told})
	await _wait_posts("health", [fallen], 20.0)
	var theirs: Array = sync.read("health", fallen).get("told", [])
	var unknown := told.filter(func(h: int) -> bool: return not theirs.has(float(h)))
	check(5, "S70", "health_drops", told.size() > 1 and told.back() == 0 and unknown.is_empty(), {"told": told, "not_told_to_the_fallen": unknown})


func _come_back_to_life() -> void:
	check(5, "S71", "knows_it_is_dead", _world().death.state == DeathController.State.DEAD, {})
	await shot("dead")
	await _meet("saw_dead", 30.0)
	await press("Release")
	await _wait(2.5)
	check(5, "S70", "is_a_ghost", _world().death.state == DeathController.State.GHOST, {})
	await shot("ghost")
	var corpse: Dictionary = _world().death.corpse
	if not corpse.is_empty():
		await _travel_to(Vector2(corpse["x"], corpse["y"]), 2.0, 90.0)
	var can := await _wait_for(func() -> bool: return _world().death.can_reclaim(_world().player.position), 40.0)
	await shot("at_corpse")
	sync.post("at_corpse")
	await _wait_posts("saw_ghost", _others(), 30.0)
	if can:
		await press("Reclaim")
		await _wait(1.5)
	check(5, "S70", "comes_back_to_life", _world().death.state == DeathController.State.ALIVE, {"could_reclaim": can})
	sync.post("alive")
	await shot("alive_again")


func _see_it_come_back(fallen: String) -> void:
	check(5, "S71", "seen_dying", await _wait_for(func() -> bool: return _sees(fallen) and _view_of(fallen).dead, 5.0), {})
	await shot("sees_it_dead")
	await _meet("saw_dead", 30.0)
	await _wait_posts("at_corpse", [fallen], 180.0)
	await _wait(1.0)
	# It is by its body, a few steps away: the living must not know (07, R6).
	check(5, "S71", "ghost_is_not_seen", not _sees(fallen), {"seen": _sees(fallen)})
	await shot("does_not_see_the_ghost")
	sync.post("saw_ghost")
	await _wait_posts("alive", [fallen], 40.0)
	var alive := func() -> bool: return _sees(fallen) and not _view_of(fallen).ghost and not _view_of(fallen).dead
	check(5, "S71", "seen_back_to_life", await _wait_for(alive, 5.0), {"health": _world().units.unit(_guids[fallen]).get("health", 0) if _in_world() else 0})
	await _wait(1.0)
	await shot("sees_it_alive")


## A text for the player, not a key.
static func _is_spanish(text: String) -> bool:
	return text.contains(" ") and not text.contains("_") and text != text.to_upper()


# --- Entering and leaving ----------------------------------------------------------

func _register() -> bool:
	if not await _wait_screen("login"):
		return false
	if not await press_when_ready("Register"):
		return false
	await _wait(0.5)
	_type("Account", account)
	_type("Password", password)
	_type("Repeat", password)
	await press("AcceptTerms")
	await press("Submit")
	await _wait(2.5)
	if not await _wait_ready("Submit"):  # the account is still being created
		return false
	_type("Account", account)
	_type("Password", password)
	await press("Submit")
	if not await _wait_screen("realms"):
		return false
	await _wait(1.0)
	if _is_screen("realms"):
		await press("Realm1")
	return await _wait_screen("select")


func _create() -> bool:
	if not await press_when_ready("Create"):
		return false
	if not await _wait_screen("create"):
		return false
	var controller: RefCounted = get_tree().current_scene.controller
	controller.set_race(character["race_id"])
	controller.set_class(character["class_id"])
	await press("Random")  # a look of its own
	_chosen_look = controller.appearance.duplicate()
	_type("Name", character["name"])
	await shot("created")
	await press("Submit")
	if not await _wait_screen("select"):
		return false
	await _wait(1.0)
	return await _enter()


func _enter() -> bool:
	if Game.world != null and not Game.world.packet_received.is_connected(_on_packet):
		Game.world.packet_received.connect(_on_packet)
	# The server gives a list of characters every 2 s: until then, no button.
	if not await press_when_ready("Enter"):
		await shot("enter_failed")
		return false
	if not await _wait_screen("world") or not await _wait_for(func() -> bool: return _in_world() and _world()._ready_logged):
		await shot("enter_failed")
		return false
	_listen_to_the_world()
	sync.post("self", {"guid": _world().my_guid, "name": character["name"], "race_id": character["race_id"],
		"class_id": character["class_id"], "look": _chosen_look})
	return true


func _log_out() -> bool:
	_close_windows()
	for i in 3:
		if not _world().hud.menu.visible:
			await key(KEY_ESCAPE)
	await _wait(0.3)
	await press("Logout")
	if not await _wait_screen("select", 45.0):
		return false
	await _wait(1.0)
	return true


## Out, wait to be placed (level and position) and in again.
func _go_where_it_is_prepared(place: String) -> void:
	_zone = {}
	if not await _log_out():
		problem("logout_did_not_return", {"place": place})
	sync.post("out_" + place)
	if not await _wait_posts("placed_" + place, [PREPARER], 90.0):
		problem("not_prepared", {"place": place})
	if not await _enter():
		problem("could_not_enter_again", {"place": place})
	await _meet("in_" + place, 90.0)
	await _wait(1.0)


# --- Listening to the server -------------------------------------------------------

func _listen_again() -> void:
	_heard = {"attacks": [], "blows": 0, "spells": 0, "swing_errors": [], "spell_errors": [], "messages": []}


func _on_packet(opcode: int, payload: PackedByteArray) -> void:
	if opcode == Opcodes.SMSG_ZONE_CHANGED:
		var fields: Variant = PacketCodec.read_fields(opcode, payload)
		if fields != null:
			_zone = fields


## Each time we enter, the world screen and its systems are new.
func _listen_to_the_world() -> void:
	var w := _world()
	if w == _connected_world:
		return
	_connected_world = w
	w.combat.attack_changed.connect(func(attacker: int, victim: int, on: bool) -> void:
		if on and attacker == w.my_guid:
			_heard["attacks"].append(victim))
	w.combat.swing_error.connect(func(reason: String) -> void: _heard["swing_errors"].append(reason))
	w.combat.damage.connect(func(f: Dictionary) -> void:
		if f["attacker_guid"] == w.my_guid and f["amount"] > 0:
			_heard["blows" if f["spell_id"] == 0 else "spells"] += 1)
	w.spells.failed.connect(func(reason: String) -> void: _heard["spell_errors"].append(reason))
	w.units.unit_changed.connect(func(guid: int) -> void:
		var health := int(w.units.unit(guid).get("health", 0))
		var told: Array = _health.get_or_add(guid, [])
		if w.units.unit(guid).get("health_max", 1) > 1 and (told.is_empty() or told.back() != health):
			told.append(health))


func _process(delta: float) -> void:
	super(delta)
	if not _in_world():
		return
	for guid in _world().view.views:
		_names[guid] = _world().view.views[guid]._base_name
	for label in _world().hud.errors.get_children():  # what the player reads in red
		if label is Label and NameTone.of(NameTone.drawn(label)) == "red":
			var text: String = tr(label.text)
			if not _heard["messages"].has(text):
				_heard["messages"].append(text)


func _level() -> int:
	return int(_world().units.unit(_world().my_guid).get("level", 0)) if _in_world() else 0


static func _faction(who: String) -> int:
	return GameData.FACTION_VEIL if who == "C" else GameData.FACTION_SEAL


# --- Hands and waits ---------------------------------------------------------------

## Presses a button as soon as it can be pressed, and again if the click is
## lost, as a person would. Each lost click is written down all the same.
func press_when_ready(node_name: String, timeout: float = 15.0) -> bool:
	var until := Time.get_ticks_msec() + int(timeout * 1000)
	while Time.get_ticks_msec() < until:
		var button := await _wait_ready(node_name, (until - Time.get_ticks_msec()) / 1000.0)
		if button == null:
			return false
		if await click(button):
			return true
		await _wait(0.3)
	return false


## The visible button of that name once it is enabled and does not move any
## more; null if it never is.
func _wait_ready(node_name: String, timeout: float = 15.0) -> BaseButton:
	var until := Time.get_ticks_msec() + int(timeout * 1000)
	var still_frames := 0
	var last: BaseButton = null
	var place := Rect2()
	while Time.get_ticks_msec() < until:
		var found: BaseButton = null
		for node: BaseButton in get_tree().root.find_children(node_name, "BaseButton", true, false):
			if node.is_visible_in_tree() and not node.disabled:
				found = node
		still_frames = still_frames + 1 if found != null and found == last and found.get_global_rect() == place else 0
		if still_frames >= 3:
			return found
		last = found
		place = found.get_global_rect() if found != null else Rect2()
		await get_tree().process_frame
	problem("button_not_ready", {"button": node_name})
	return null


## Clicks on the body of a unit with an event of the mouse, where it is drawn:
## if the interface covers it, the interface gets the click.
##
## The world asks the system where the pointer is instead of reading the event.
## Moving the pointer would bother whoever is using the computer (and there is
## one for three clients), so for this one event the world is moved under it.
static func click_on(world: Node, guid: int, button: MouseButton) -> void:
	var e: Node2D = world.view.views.get(guid)
	if e == null:
		return
	var viewport: Viewport = world.get_viewport()
	var before := viewport.canvas_transform
	var at := before * (e.position + Vector2(0, -TerrainData.TILE_PIXELS / 2.0))
	for pressed in [true, false]:
		var event := InputEventMouseButton.new()
		event.button_index = button
		event.pressed = pressed
		event.position = at
		event.global_position = at
		viewport.canvas_transform = Transform2D(0.0, viewport.get_mouse_position() - at) * before
		viewport.push_input(event, true)
		viewport.canvas_transform = before


## Far away, where the land is not loaded yet and there is no route to it: in
## stretches, trying at the sides if something is in the way.
func _travel_to(target: Vector2, close_enough: float, timeout: float) -> bool:
	var until := Time.get_ticks_msec() + int(timeout * 1000)
	while _in_world() and Time.get_ticks_msec() < until:
		var away: Vector2 = target - _world().player.position
		if away.length() <= close_enough:
			return true
		if await _go_to(func() -> Vector2: return target, close_enough, 20.0):
			return true
		for turn in [0.0, 0.5, -0.5, 1.0, -1.0]:
			var stretch: Vector2 = _world().player.position + away.limit_length(STRETCH).rotated(turn)
			if await _go_to(func() -> Vector2: return stretch, 1.5, 12.0):
				break
		await get_tree().process_frame
	return false


## Says that we have arrived at a step and waits for the others. False if
## somebody does not come.
func _meet(step_name: String, timeout: float = 120.0, who: Array = EVERYBODY) -> bool:
	sync.post(step_name)
	var all := await _wait_posts(step_name, who, timeout)
	for other in who:
		var guid: int = PartySync.guid_of(sync.read("self", other))
		if guid != 0:
			_guids[other] = guid
	return all


func _wait_posts(step_name: String, who: Array, timeout: float) -> bool:
	if await _wait_for(func() -> bool: return sync.missing(step_name, who).is_empty(), timeout):
		return true
	problem("nobody_came", {"step": step_name, "missing": sync.missing(step_name, who)})
	return false


## [param ok]: true, false, or null if it could not be checked.
func check(number: int, spec: String, what: String, ok: Variant, seen: Dictionary) -> void:
	report["checks"].append({"step": number, "spec": spec, "role": role, "check": what, "ok": ok, "seen": seen.duplicate(true), "at": _clock(), "shot": _shot_number})
	Log.info("play.check", {"step": number, "spec": spec, "check": what, "ok": ok})
