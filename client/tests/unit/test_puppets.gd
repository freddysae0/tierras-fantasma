extends GutTest
## The puppets drawn by code (odd/tasks/estilo-cartoon.md, S2, S3 and S6).

const PLAYER := Opcodes.ObjectType.OBJECT_PLAYER
const CREATURE := Opcodes.ObjectType.OBJECT_CREATURE


func _person(race: int = 1, class_id: int = 1) -> CharacterPuppet:
	var puppet := CharacterPuppet.new()
	add_child_autofree(puppet)
	puppet.setup(race, {"class_id": class_id})
	return puppet


func _creature(key: String) -> CreaturePuppet:
	var puppet := CreaturePuppet.new()
	add_child_autofree(puppet)
	puppet.setup_creature(0, key)
	return puppet


func test_every_race_class_and_trade_can_be_drawn() -> void:
	for race in range(1, 9):
		for entry in GameData.classes():
			var puppet := _person(race, int(entry["class_id"]))
			assert_gt(puppet.pose().part_count(), 10, "race %d, %s" % [race, entry["name"]])
	var outfits: Dictionary = CharacterPuppet.data()["outfits"]
	for trade: String in EntityView.NPC_HAIR:
		assert_true(outfits.has(trade), trade)


func test_classes_and_trades_do_not_look_alike() -> void:
	for group in ["classes", "outfits"]:
		var seen := []
		for id: String in CharacterPuppet.data()[group]:
			var card: Dictionary = CharacterPuppet.data()[group][id]
			assert_false(seen.has(card), "%s %s" % [group, id])
			seen.append(card)


## How long the arm of the weapon is, compared with one that hangs.
func _arm_length(puppet: CharacterPuppet, blow: float) -> float:
	return puppet.shoulder(1.0).distance_to(puppet._strong_arm(blow, 0.0, 0.0, 0.0).hand) / puppet.arm_rest()


## The arms are rubber: in a blow they get much longer, and then they come back.
func test_the_arm_stretches_in_a_blow() -> void:
	var puppet := _person()
	puppet.action.attack()
	var most := 0.0
	for i in 60:
		puppet._process(UnitAction.ATTACK_SECONDS / 60.0)
		var blow := puppet.action.progress(UnitAction.Kind.ATTACK)
		if blow >= 0.0:
			most = maxf(most, _arm_length(puppet, blow))
	assert_gt(most, 1.4)
	assert_almost_eq(_arm_length(puppet, -1.0), 1.0, 0.1)


func test_every_creature_the_client_knew_has_its_card() -> void:
	for file in DirAccess.get_files_at("res://assets/mobs"):
		if file.ends_with(".png.import"):
			var key := file.trim_suffix(".png.import")
			assert_false(CreaturePuppet.card_for(key).is_empty(), key)


func test_the_keys_of_the_server_find_their_card() -> void:
	assert_eq(CreaturePuppet.art_for("creature/boar"), "mob.boar")
	assert_eq(CreaturePuppet.art_for("creature/wolf_grey"), "mob.wolf")
	assert_eq(CreaturePuppet.art_for("mob.deer"), "mob.deer")
	for key in ["mount.horse", "pet.warlock_imp"]:
		assert_eq(CreaturePuppet.art_for(key), key)
	for key in ["boar", "wolf_grey", "deer", "bandit", "plague_revenant", "drowned", "will_o_wisp", "breach_goblin",
			"breach_goblin_chief", "stone_giant", "santa_compana", "cuelebre", "hare", "rat", "raven"]:
		assert_false(_creature("creature/" + key).provisional, key)
	assert_true(_creature("creature/no_such_art").provisional)


func test_every_creature_walks_strikes_is_hit_and_dies() -> void:
	for key: String in CreaturePuppet.cards():
		var puppet := _creature(key)
		puppet.moving = true
		for deed: Callable in [puppet.action.stop, puppet.action.attack, puppet.action.cast, puppet.action.hurt, puppet.action.die]:
			deed.call()
			puppet.walked += 7.0
			puppet._process(0.1)
			var parts := puppet.pose().part_count()
			assert_between(parts, 3, PuppetPen.MAX_PARTS, "%s, %s" % [key, UnitAction.Kind.find_key(puppet.action.kind)])


func test_what_nobody_sees_is_not_worked_out() -> void:
	var puppet := _person()
	puppet.every_frame = true
	puppet.position = Vector2(100, 100)
	await get_tree().process_frame
	puppet.set_process(false)
	var before := Puppet.drawn
	puppet._process(0.02)
	await get_tree().process_frame  # PuppetStage draws at the end of the frame
	assert_eq(Puppet.drawn, before + 1)
	puppet.position = Vector2(-5000, 0)
	puppet._process(0.02)
	await get_tree().process_frame
	assert_eq(Puppet.drawn, before + 1)


func test_small_swimmers_keep_their_heads_above_water() -> void:
	for key in ["mob.hare", "mob.plague_rat"]:
		var puppet := _creature(key)
		assert_lt(puppet.water_depth(), puppet.body_size.y * 0.5, key)


func test_nothing_in_the_client_uses_the_old_sheets_of_characters() -> void:
	assert_false(DirAccess.dir_exists_absolute("res://characters") and not DirAccess.get_files_at("res://characters").is_empty())


## At rest the arms hang at both sides: the hands clear of the belly, and the
## shoulders under the chin, or they look like cheeks.
func test_the_arms_hang_at_the_sides_and_under_the_chin() -> void:
	for race in range(1, 9):
		for class_id in range(1, 11):
			var puppet := _person(race, class_id)
			var what := "race %d class %d" % [race, class_id]
			for arm: CharacterPuppet.Arm in [puppet._strong_arm(-1.0, 0.0, 0.0, 0.0), puppet._weak_arm(-1.0, 0.0, 0.0, 0.0)]:
				# In the units of the body, where the belly is 9.8 wide at its middle.
				var up := (arm.hand.y - (CharacterPuppet.CHEST - 1.5)) / 10.6
				var belly := 9.8 * sqrt(maxf(0.0, 1.0 - up * up))
				assert_gt(absf(arm.hand.x) - CharacterPuppet.HAND, belly, what)
				assert_gt(absf(arm.elbow.x), belly, what)
			var head: float = puppet._race.get("head", 1.0)
			var chin := CharacterPuppet.SHOULDER * puppet._tall + (CharacterPuppet.NECK - CharacterPuppet.HEAD_SIZE.y) * head
			assert_lt(puppet.shoulder(1.0).y + CharacterPuppet.ARM_WIDTH, chin + 0.6, what)


## In a crowd there is not time for all of them in every frame, but nobody is
## forgotten and our own character never waits.
func test_a_crowd_takes_turns() -> void:
	var us := _person()
	us.every_frame = true
	var crowd: Array[Puppet] = [us]
	for i in 39:
		crowd.append(_person())
	for puppet in crowd:
		if puppet.get_parent() == null:
			add_child_autofree(puppet)
		puppet.set_process(false)
	var turns := {}
	for frame in 12:
		PuppetStage.pose_ms = PuppetStage.BUDGET_MS / 8.0  # there is time for eight
		var before := Puppet.drawn
		for puppet in crowd:
			puppet._until_draw -= 1.0 / 60.0
			puppet._pen.parts.clear()
			PuppetStage.ask(puppet)
		await get_tree().process_frame
		assert_between(Puppet.drawn - before, PuppetStage.AT_LEAST, 8, "what fits in the frame")
		for puppet in crowd:
			if puppet._pen.part_count() > 0:
				turns[puppet] = turns.get(puppet, 0) + 1
	assert_eq(turns[us], 12, "ours, in every frame")
	assert_eq(turns.size(), crowd.size(), "everybody had a turn")


func test_who_leaves_while_waiting_is_forgotten() -> void:
	var gone := CharacterPuppet.new()
	gone.setup(1, {})
	PuppetStage.ask(gone)
	gone.free()
	await get_tree().process_frame
	assert_true(PuppetStage._waiting.is_empty())


func test_a_puppet_that_asks_twice_is_drawn_once() -> void:
	var puppet := CreaturePuppet.new()
	puppet.setup_creature(0, "mob.wolf")
	add_child_autofree(puppet)
	await get_tree().process_frame
	await get_tree().process_frame
	puppet.set_process(false)
	var before := Puppet.drawn
	for i in 6:  # enough to share them between threads
		PuppetStage.ask(puppet)
	await get_tree().process_frame
	assert_eq(Puppet.drawn, before + 1)
	assert_false(puppet.waiting, "it can ask again")


## The one of the character list, while there is nobody to show.
func test_a_person_without_a_name_yet_is_not_drawn() -> void:
	var puppet := CharacterPuppet.new()
	puppet.position = Vector2(100, 100)
	add_child_autofree(puppet)
	await get_tree().process_frame
	puppet._process(1.0)
	assert_false(puppet.waiting)


## Creatures wear nothing, and they are somebody all the same.
func test_every_creature_asks_to_be_drawn_once_it_is_known() -> void:
	for key: String in CreaturePuppet.cards():
		var puppet := CreaturePuppet.new()
		puppet.position = Vector2(100, 100)
		add_child_autofree(puppet)
		puppet.set_process(false)
		assert_false(puppet._in_sight(), "%s: nobody yet" % key)
		puppet.setup_creature(0, key)
		assert_true(puppet._in_sight(), key)


# --- Turning: nothing comes or goes at once ---------------------------------------------

## What is drawn of a colour over the body, from 0 (nothing) to 1.
func _seen_over(pen: PuppetPen, color: Color, body: Color) -> float:
	var over := 0.0
	var past_body := false
	for i in range(0, pen.parts.size(), PuppetPen.NUMBERS):
		var painted := pen.parts[i + 2].w
		if painted == PuppetPen._packed(body):
			past_body = true
			over = 0.0
		elif past_body and painted == PuppetPen._packed(color):
			over = maxf(over, absf(pen.parts[i + 3].z))
	return over


func test_what_passes_over_the_body_comes_out_little_by_little() -> void:
	var pen := PuppetPen.new()
	var last := 0.0
	var steps := 0
	for i in 40:
		pen.clear()
		pen.elapsed = INF if i == 0 else 1.0 / 60.0
		pen.group(Vector3.ZERO)
		pen.is_the_body()
		pen.ball(Vector3.ZERO, Vector3.ONE * 10.0, Color.RED)
		pen.group(Vector3.ZERO, -5.0 if i < 10 else 5.0)
		pen.ball(Vector3(5, 0, 0), Vector3.ONE * 4.0, Color.BLUE)
		pen.finish()
		var now := _seen_over(pen, Color.BLUE, Color.RED)
		assert_lt(now - last, 0.5, "pose %d" % i)
		if now > 0.0 and now < 1.0:
			steps += 1
			assert_eq(pen.part_count(), 6, "it is also whole behind the body")
		last = now
	assert_gt(steps, 1)
	assert_eq(last, 1.0)
	assert_eq(pen.part_count(), 4, "once it is over, it is only there")
	assert_false(pen.is_sliding())


## The part of the arm that goes over the body slides from the hand to the shoulder.
func test_an_arm_comes_out_from_the_hand_to_the_shoulder() -> void:
	var pen := PuppetPen.new()
	var last := 0.0
	for degrees in 91:
		pen.yaw = deg_to_rad(-degrees)
		pen.clear()
		pen.group(Vector3.ZERO)
		pen.limb_over(Vector3(9, 20, 0), Vector3(14, 17, -1), Vector3(14, 11, 1), 3.0, 3.0, Color.RED, 4.0)
		var length := 0.0
		if pen._group.fills.size() > 0:
			length = absf(pen._group.fills[0].y - pen._group.fills[2].y) / 9.0
		assert_between(length - last, -0.001, 0.25, "%d degrees" % degrees)
		last = length
	assert_almost_eq(last, 1.0, 0.001)


## Still, looking at any of the four sides, everybody is whole.
func test_nothing_is_half_way_when_it_stands() -> void:
	var everybody: Array[Puppet] = []
	for class_id in range(1, 11):
		everybody.append(_person(1, class_id))
	for key: String in CreaturePuppet.cards():
		everybody.append(_creature(key))
	for puppet in everybody:
		for facing in 4:
			puppet.facing = facing
			puppet.settle()
			puppet.pose()
			assert_false(puppet._pen.is_sliding())


func test_it_turns_little_by_little_and_showing_its_face() -> void:
	var puppet := _person()
	for pair: Array in [[1, 2], [2, 1], [0, 3], [3, 0], [0, 1]]:
		puppet.facing = pair[0]
		puppet.settle()
		puppet.facing = pair[1]
		var shows_face := false
		for i in 60:
			var before := puppet._yaw
			puppet._process(1.0 / 60.0)
			assert_lt(absf(angle_difference(before, puppet._yaw)), Puppet.MOST_TURN / 60.0 + 0.001)
			shows_face = shows_face or cos(puppet._yaw) > 0.9
		assert_almost_eq(angle_difference(puppet._yaw, Puppet.yaw_of(pair[1])), 0.0, 0.02, str(pair))
		assert_true(shows_face, "by the front %s" % [pair])


func test_a_real_turn_is_followed_at_once_and_a_correction_is_not() -> void:
	var puppet := _person()
	puppet.head_for(Vector2(2, 0), 1.0 / 60.0)
	puppet.head_for(Vector2(0, 2), 1.0 / 60.0)
	assert_eq(puppet.travel, Vector2.DOWN)
	puppet.head_for(Vector2(0.5, 2), 1.0 / 60.0)
	assert_lt(puppet.travel.x, 0.1)
	puppet.head_for(Vector2(-0.1, -0.1), 1.0 / 60.0)
	assert_gt(puppet.travel.y, 0.5, "a tiny step back does not turn it round")


## From the side to the back, the hand of the shield comes out from behind it once
## and stays: it used to come, go and come again.
func test_the_hand_of_the_shield_does_not_come_and_go() -> void:
	var puppet := _person()
	assert_eq(puppet._wear.get("offhand", ""), "shield")
	var skin := PuppetPen._packed(puppet._skin)
	var rim := PuppetPen._packed(puppet._wear["trim"])
	puppet.facing = 2
	puppet.settle()
	puppet.pose()
	puppet.facing = 3
	var changes := 0
	var was_out := false
	for i in 40:
		puppet._process(1.0 / 60.0)
		var pen := puppet.pose()
		var shield := -1
		var hand := -1
		for n in range(0, pen.parts.size(), PuppetPen.NUMBERS):
			if absf(pen.parts[n + 3].z) < 1.0 or int(pen.parts[n + 3].x) != PuppetPen.Kind.BALL:
				continue
			if pen.parts[n + 2].w == rim and is_equal_approx(pen.parts[n + 1].x, 8.2):
				shield = n
			elif pen.parts[n + 2].w == skin and is_equal_approx(pen.parts[n + 1].x, CharacterPuppet.HAND) and pen.parts[n].x < 0.0:
				hand = n
		assert_gt(shield, -1)
		assert_gt(hand, -1)
		changes += int((hand > shield) != was_out)
		was_out = hand > shield
	assert_eq(changes, 1)
	assert_true(was_out)
