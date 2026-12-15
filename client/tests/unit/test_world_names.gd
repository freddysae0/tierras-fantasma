extends GutTest
## S45 and S47: the names go over the heads, cover no face and leave the
## numbers of the fight alone (calidad-del-juego.md).

const WorldSession := preload("res://tests/support/world_session.gd")
const MOBS := "res://assets/mobs"
## The rows of a sheet with the creature on its feet: walk, attack and hurt.
const LIVING_ROWS := 12

var session: RefCounted
var screen: Node


func after_each() -> void:
	if session != null:
		session.stop()
		session = null


func _enter_world() -> void:
	session = WorldSession.new(self)
	screen = await session.start()
	for guid in screen.view.views.keys():
		if guid != 1:
			session.receive(Opcodes.SMSG_OBJECT_DESTROY, {"guid": guid})


## Pixels from the feet to the top of the highest drawing of a sheet.
func _height_of(sheet: Image) -> int:
	var cell := Vector2i(sheet.get_width() / MobSprite.COLUMNS, sheet.get_height() / MobSprite.ROWS)
	var top := cell.y
	for row in LIVING_ROWS:
		for column in MobSprite.COLUMNS:
			var used := sheet.get_region(Rect2i(Vector2i(column, row) * cell, cell)).get_used_rect()
			if used.has_area():
				top = mini(top, used.position.y)
	return cell.y - 4 - top


func _sheets() -> Array:
	return Array(DirAccess.get_files_at(MOBS)).filter(func(f: String) -> bool: return f.ends_with(".png.import")) \
		.map(func(f: String) -> String: return f.trim_suffix(".png.import"))


func _creature(guid: int, art: String, at: Vector2, title: String = "Lobo gris") -> EntityView:
	var f := WorldSession.creature(guid, 0, at.x, at.y)
	f["name"] = title
	session.receive(Opcodes.SMSG_OBJECT_CREATE, f)
	var view: EntityView = screen.view.views[guid]
	view.apply_creature_template({"name": title, "sprite_key": art, "subname": "Plaga del valle", "rank": 0})
	view.put_art_on()
	return view


func test_every_name_is_over_the_head_in_every_direction() -> void:
	assert_gt(_sheets().size(), 30)
	for art: String in _sheets():
		var view := EntityView.new()
		add_child_autofree(view)
		view.setup(WorldSession.creature(900, 0, 0.0, 0.0), false)
		view.apply_creature_template({"name": "Criatura", "sprite_key": art, "subname": "Plaga"})
		view.highlighted = true
		var height := _height_of((load(MOBS.path_join(art + ".png")) as Texture2D).get_image())
		var bottom := view.label_rect().end.y
		assert_lte(bottom, -float(height), "%s: %d px tall" % [art, height])
		assert_gt(bottom, -float(height) - 16.0, "%s: close to it (%d px tall)" % [art, height])


func test_the_name_does_not_move_with_the_drawing() -> void:
	await _enter_world()
	var view := _creature(900, "mob.giant", screen.player.position + Vector2(4, 0))
	await get_tree().process_frame
	var before := view._name_label.position
	for pose in [true, false]:
		view.show_combat_pose(pose)
		for facing in 4:
			view._preview.facing = facing
			await get_tree().process_frame
			assert_eq(view._name_label.position, before)


func _text_rect(label: Label) -> Rect2:
	var size := label.get_minimum_size()
	var box := label.get_global_rect()
	return Rect2(Vector2(box.get_center().x - size.x / 2.0, box.position.y if label is FloatingText else box.end.y - size.y), size)


func _names() -> Dictionary:
	var found := {}
	for guid in screen.view.views:
		var view: EntityView = screen.view.views[guid]
		if view._name_label.is_visible_in_tree():
			found[guid] = _text_rect(view._name_label)
	return found


func _face_of_player() -> Rect2:
	return Rect2(screen.player_view.global_position + Vector2(-12, -48), Vector2(24, 22))


func test_no_name_covers_a_face_and_the_target_keeps_its_name() -> void:
	await _enter_world()
	var me: Vector2 = screen.player.position
	_creature(900, "mob.boar", me + Vector2(0.2, 0.9), "Jabalí de monte")
	_creature(901, "mob.wolf", me + Vector2(-0.8, 0.5))
	_creature(902, "mob.wolf", me + Vector2(0.8, -0.2))
	for target in [0, 900, 901, 902]:
		if target != 0:
			screen.hud.set_target(target)
		for i in 3:
			await get_tree().process_frame
		var names := _names()
		if target != 0:
			assert_has(names, target, "the target keeps its name")
		for guid in names:
			assert_false(names[guid].intersects(_face_of_player()), "%d with target %d" % [guid, target])
			for other in names:
				assert_true(other == guid or not names[guid].intersects(names[other]), "%d and %d" % [guid, other])


func test_the_numbers_of_three_creatures_can_always_be_read() -> void:
	await _enter_world()
	var me: Vector2 = screen.player.position
	for i in 3:
		_creature(900 + i, "mob.wolf", me + [Vector2(0.1, -0.9), Vector2(-0.7, -0.4), Vector2(0.2, 0.8)][i])
	screen.hud.set_target(900)
	var clashes := []
	for i in 90:
		if i % 10 == 0:
			var victim: int = [900, 901, 902, 1][(i / 10) % 4]
			session.receive(Opcodes.SMSG_DAMAGE_LOG, {"attacker_guid": 1 if victim != 1 else 900, "victim_guid": victim, "spell_id": 0, "amount": 11 + i,
				"school": 0, "hit_result": Opcodes.AttackHitResult.HIT_NORMAL, "critical": int(i % 20 == 0), "blocked": 0, "overkill": 0})
		await get_tree().process_frame
		await get_tree().process_frame
		var names := _names()
		var texts: Array = screen.view.entities.get_children().filter(func(n: Node) -> bool: return n is FloatingText and not n.is_queued_for_deletion())
		for t: FloatingText in texts:
			for guid in names:
				if _text_rect(t).grow(-1.0).intersects(names[guid]):
					clashes.append("%s over the name of %d" % [t.text, guid])
			if _text_rect(t).intersects(Rect2(screen.player_view.global_position + Vector2(-9, -41), Vector2(18, 14))):
				clashes.append("%s on our face" % t.text)
			for other: FloatingText in texts:
				if other != t and _text_rect(t).grow(-1.0).intersects(_text_rect(other).grow(-1.0)):
					clashes.append("%s over %s" % [t.text, other.text])
		if not names.has(900):
			clashes.append("no name on the target")
	assert_eq(clashes, [])


## Many orders and rhythms: two hits in the same frame, or some frames apart.
func test_the_numbers_make_room_for_each_other() -> void:
	await _enter_world()
	var dice := RandomNumberGenerator.new()
	dice.seed = 47
	var clashes := []
	for round_number in 25:
		var texts: Array[FloatingText] = []
		for i in 6:
			texts.append(FloatingText.spawn(screen.view.entities, Vector2(300 + dice.randi_range(0, 30), 300 + dice.randi_range(0, 12)),
				["Esquiva", "12", "11!"][dice.randi() % 3], Color.WHITE, dice.randf() < 0.4))
			for frame in dice.randi_range(0, 3):
				await get_tree().process_frame
		await get_tree().process_frame
		for i in texts.size():
			for j in i:
				if _text_rect(texts[i]).intersects(_text_rect(texts[j])):
					clashes.append("%s over %s" % [texts[i].text, texts[j].text])
		for text in texts:
			text.free()
	assert_eq(clashes, [])
