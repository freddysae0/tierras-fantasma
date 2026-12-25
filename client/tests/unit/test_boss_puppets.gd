extends GutTest
## Each boss has its own drawing, and some change it with the phase of the fight.

const TEMPLATES := "res://../server/data/s08_creatures/creature_templates/mazmorra_%d.json"
const BOSS_RANK := 3


func _boss(entry: int, phase := 0) -> CreaturePuppet:
	var boss := CreaturePuppet.new()
	boss.phase = phase
	add_child_autofree(boss)
	boss.setup_creature(entry)
	return boss


func test_every_boss_of_the_dungeons_has_its_own_card() -> void:
	for dungeon in range(1, 9):
		var templates: Variant = JSON.parse_string(FileAccess.get_file_as_string(TEMPLATES % dungeon))
		var list: Array = templates if templates is Array else templates.values().filter(func(v: Variant) -> bool: return v is Array)[0]
		for t: Dictionary in list:
			if int(t.get("rank", 0)) == BOSS_RANK:
				assert_false(CreaturePuppet.boss_card(int(t["entry"])).is_empty(), "%d %s" % [t["entry"], t["name"]])


func test_no_two_bosses_look_the_same() -> void:
	var seen := {}
	for entry: String in CreaturePuppet.bosses():
		var card := CreaturePuppet.boss_card(int(entry))
		assert_false(seen.has(card), "%s looks like %s" % [entry, seen.get(card, "")])
		seen[card] = entry


func test_they_can_be_drawn_in_every_phase_direction_and_moment() -> void:
	for entry: String in CreaturePuppet.bosses():
		var phases: Array = [0] + CreaturePuppet.bosses()[entry].get("phases", {}).keys()
		for phase: Variant in phases:
			var boss := _boss(int(entry), int(phase))
			assert_false(boss.provisional, entry)
			for kind: String in ["stand", "attack", "die"]:
				if kind == "attack":
					boss.action.attack()
					boss.action.advance(0.2)
				elif kind == "die":
					boss.action.die()
					boss.action.advance(10.0)
				for i in 8:
					boss._yaw = i * TAU / 8.0
					assert_between(boss.pose().part_count(), 5, 160, "%s phase %s, %s" % [entry, phase, kind])
			assert_gt(boss.body_size.y, 20.0, entry)
			assert_gt(boss.face_area().get_area(), 100.0, entry)


func test_a_phase_changes_the_card_and_without_a_fight_it_is_the_first_one() -> void:
	CreaturePuppet.bosses()["9999"] = {"like": "mob.wolf", "size": 2.0, "phases": {"2": {"like": "mob.wolf", "size": 3.0}}}
	assert_eq(CreaturePuppet.boss_card(9999)["kind"], "quadruped")
	assert_eq(CreaturePuppet.boss_card(9999, 1)["size"], 2.0)
	assert_eq(CreaturePuppet.boss_card(9999, 2)["size"], 3.0)
	var view := EntityView.new()
	add_child_autofree(view)
	view.setup({"guid": 5, "type": Opcodes.ObjectType.OBJECT_CREATURE, "template_id": 9999, "name": "", "x": 0.0, "y": 0.0, "facing": 0}, false)
	view.put_art_on()
	view.set_phase(2)
	view.put_art_on()
	assert_eq((view._preview as CreaturePuppet).size, 3.0)
	view.set_phase(0)
	view.put_art_on()
	assert_eq((view._preview as CreaturePuppet).size, 2.0)
	CreaturePuppet.bosses().erase("9999")
