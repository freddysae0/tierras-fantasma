extends GutTest
## C6: LPC layers, sheet rows and palette ramps.


func test_sheet_rows_follow_the_lpc_order() -> void:
	# LPC rows: back, left, front, right. Protocol facing: 0 down, 1 left, 2 right, 3 up.
	assert_eq(LpcCharacter.sheet_row("walk", 3), 8, "up = back row")
	assert_eq(LpcCharacter.sheet_row("walk", 1), 9)
	assert_eq(LpcCharacter.sheet_row("walk", 0), 10, "down = front row")
	assert_eq(LpcCharacter.sheet_row("walk", 2), 11)
	assert_eq(LpcCharacter.sheet_row("slash", 0), 14)


func test_ramp_texture_has_the_colours_in_order() -> void:
	var tex := LpcCharacter.ramp_texture(["#000000", "#808080", "#ffffff"])
	var img := tex.get_image()
	assert_eq(img.get_width(), 3)
	assert_almost_eq(img.get_pixel(1, 0).r, 0.5, 0.01)


func test_without_art_it_falls_back_to_the_provisional_character() -> void:
	if LpcCharacter.has_art():
		pending("the LPC art is exported: this checks the fallback only")
		return
	var c := LpcCharacter.new()
	add_child_autofree(c)
	c.setup(1, {"skin_tone": 2})
	assert_eq(c.get_child_count(), 1)
	assert_true(c.get_child(0) is CharacterPreview)


func test_skin_uses_an_exact_swap_and_hair_a_ramp() -> void:
	var m := {"palettes": {"skin_swap": {"from": ["#111111", "#222222"], "5": [["#003300", "#006600"], ["#004400", "#008800"]]},
		"hair": [["#000000", "#ffffff"]]}}
	var skin: Dictionary = LpcCharacter._recolour_for(m, "skin", 5, {"skin_tone": 1})
	assert_eq(skin["swap_to"], ["#004400", "#008800"])
	assert_eq(LpcCharacter._recolour_for(m, "skin", 1, {}), {}, "humans keep the LPC skin")
	assert_eq(LpcCharacter._recolour_for(m, "hair", 1, {"hair_color": 3})["ramp"], ["#000000", "#ffffff"])
	var material := LpcCharacter.recolour_material(skin)
	assert_eq(material.get_shader_parameter("mode"), 1)
	assert_eq(material.get_shader_parameter("swap_count"), 2)


func test_layers_from_the_real_manifest() -> void:
	if not LpcCharacter.has_art():
		pending("no character art exported")
		return
	var human := LpcCharacter.layers_for(1, {"body_type": 0, "head": 0, "hair_style": 2, "beard": 0})
	var slots := human.map(func(l: Dictionary) -> String: return l["slot"])
	for slot in ["body_type", "head", "hair_style", "torso", "legs", "feet"]:
		assert_true(slot in slots, "humans have %s" % slot)
	assert_false("beard" in slots, "beard 0 = no beard")
	assert_false("race_feature" in slots)
	var zs := human.map(func(l: Dictionary) -> int: return int(l["z"]))
	var sorted := zs.duplicate()
	sorted.sort()
	assert_eq(zs, sorted, "drawn bottom to top")
	var elf := LpcCharacter.layers_for(3, {"body_type": 1})
	assert_true(elf.any(func(l: Dictionary) -> bool: return l["slot"] == "race_feature"), "elves always have their ears")
	assert_true(elf.all(func(l: Dictionary) -> bool: return int(l.get("body_type", -1)) in [-1, 1]), "only female-body layers")
	var dwarf := LpcCharacter.layers_for(2, {"beard": 2, "hair_color": 3})
	var beard: Dictionary = dwarf.filter(func(l: Dictionary) -> bool: return l["slot"] == "beard")[0]
	assert_true(String(beard["file"]).begins_with("char.beard_dwarf"))
	assert_true(beard["recolour"].has("swap_to"), "beards take the chosen hair colour")
	for layer in human + elf + dwarf:
		assert_true(ResourceLoader.exists(LpcCharacter.ART_DIR.path_join(layer["file"])), "%s exists" % layer["file"])


func test_server_sprite_keys_map_to_existing_mob_art() -> void:
	assert_eq(MobSprite.art_for("creature/boar"), "mob.boar")
	assert_eq(MobSprite.art_for("creature/wolf_grey"), "mob.wolf")
	assert_eq(MobSprite.art_for("mob.deer"), "mob.deer")
	for key in ["boar", "wolf_grey", "deer", "bandit", "plague_revenant", "drowned", "will_o_wisp", "breach_goblin",
			"breach_goblin_chief", "stone_giant", "santa_compana", "cuelebre", "hare", "rat", "raven"]:
		var path := "res://assets/mobs/%s.png" % MobSprite.art_for("creature/" + key)
		assert_true(ResourceLoader.exists(path), "%s has art" % key)


func test_creature_death_uses_sheet_then_holds_last_pose() -> void:
	var view := EntityView.new()
	add_child_autofree(view)
	view.setup({"type": Opcodes.ObjectType.OBJECT_CREATURE, "template_id": 1, "guid": 1,
		"x": 0, "y": 0, "facing": 1, "name": "Boar", "faction": 0}, false)
	var mob := view._preview as MobSprite
	view.set_dead(true)
	mob._process(0.0)
	assert_eq(mob.rotation_degrees, 0.0)
	assert_eq(mob._sprite.frame_coords, Vector2i(0, 13))
	mob._process(0.2)
	assert_eq(mob._sprite.frame_coords, Vector2i(1, 13))
	view.set_dead(true)
	mob._process(2.0)
	assert_eq(mob._sprite.frame_coords, Vector2i(3, 13))
	view.set_dead(false)
	mob._process(0.0)
	assert_eq(mob._sprite.frame_coords, Vector2i(0, 1))


func test_trades_have_distinct_outfits() -> void:
	var seen := []
	for outfit in EntityView.OUTFITS.values():
		assert_false(seen.has(outfit))
		seen.append(outfit)


func test_combat_poses_return_to_walk_and_never_interrupt_death() -> void:
	var mob := MobSprite.new()
	add_child_autofree(mob)
	mob.setup(1)
	mob.play_attack()
	assert_eq(mob._sprite.frame_coords, Vector2i(0, 6))
	mob._process(0.51)
	assert_eq(mob._sprite.frame_coords, Vector2i(3, 6))
	mob._process(0.2)
	assert_eq(mob._sprite.frame_coords, Vector2i(0, 2))
	mob.play_hurt()
	mob._process(0.18)
	assert_eq(mob._sprite.frame_coords, Vector2i(1, 10))
	mob._process(0.18)
	assert_eq(mob._sprite.frame_coords, Vector2i(0, 2))
	mob.set_dead(true)
	mob.play_hurt()
	mob.play_attack()
	assert_eq(mob._sprite.frame_coords, Vector2i(0, 14))

func test_mount_and_pet_catalogue_keys_are_preserved() -> void:
	for key in ["mount.horse", "pet.warlock_imp"]:
		assert_eq(MobSprite.art_for(key), key)


func test_all_world_object_kinds_resolve_to_textures() -> void:
	var objects: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(WorldObjectView.OBJECTS_PATH))
	for data in objects.objects:
		var object := WorldObjectView.new()
		add_child_autofree(object)
		object.setup({"kind": int(data.id), "x": 1, "y": 1})
		assert_not_null(object._sprite, data.code)


func test_creatures_use_real_art_before_the_query_returns() -> void:
	var keys := {1: "mob.wolf", 2: "mob.boar", 3: "mob.deer", 4: "mob.highwayman", 15: "mob.crow"}
	for entry in keys:
		var mob := MobSprite.new()
		add_child_autofree(mob)
		mob.setup(entry)
		assert_null(mob._fallback)
		if mob._sprite != null:
			var expected: String = keys[entry]
			assert_eq(mob._sprite.texture.resource_path.get_file(), expected + ".png")
		mob.setup(entry, "mob.hare")
		assert_eq(mob._sprite.texture.resource_path.get_file(), "mob.hare.png")


func test_small_swimmers_keep_their_heads_above_water() -> void:
	for entry in [13, 14]:
		var view := EntityView.new()
		add_child_autofree(view)
		view.setup({"type": Opcodes.ObjectType.OBJECT_CREATURE, "template_id": entry, "guid": entry,
			"x": 0, "y": 0, "facing": 0, "name": "", "faction": 0}, false)
		view.set_swimming(true)
		var mob := view._preview as MobSprite
		var sheet := mob._sprite.texture.get_image()
		var visible_height := int(view._clip.size.y - mob.position.y - mob._sprite.position.y)
		for row in 4:
			for col in 4:
				var crop := sheet.get_region(Rect2i(col * 32, row * 32, 32, visible_height))
				assert_gte(crop.get_used_rect().size.y, 3)
		view.set_swimming(false)
		assert_eq(view._clip.size.y, 128.0)
