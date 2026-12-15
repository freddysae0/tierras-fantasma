extends GutTest
## S37: a body with loot sparkles, and nothing hides it (calidad-del-juego.md).

const WorldSession := preload("res://tests/support/world_session.gd")


func _body(facing: int) -> EntityView:
	var f := WorldSession.creature(900, 0, 33.0, 33.0)
	f["facing"] = facing
	var view := EntityView.new()
	add_child_autofree(view)
	view.setup(f, false)
	view.apply_creature_template({"name": "Lobo", "sprite_key": "creature/wolf"})
	view.set_dead(true, true)
	return view


## Over its own body; whoever stands in front of it covers both (S49).
func test_the_sparkle_is_drawn_over_the_body_and_under_who_is_in_front() -> void:
	for facing in 4:
		var view := _body(facing)
		view.set_lootable(true)
		var sparkle: Node2D = view.get_node_or_null("LootSparkle")
		assert_not_null(sparkle)
		if sparkle == null:
			return
		assert_true(sparkle.is_visible_in_tree())
		assert_gt(sparkle.get_index(), view._clip.get_index(), "over this body")
		assert_eq(sparkle.z_index, view._clip.z_index, "and in its place among the others")
		assert_lt(sparkle.z_index, view._name_label.z_index)


func test_only_while_there_is_loot() -> void:
	var view := _body(0)
	assert_null(view.get_node_or_null("LootSparkle"))
	view.set_lootable(true)
	view.set_lootable(true)
	await get_tree().process_frame
	assert_not_null(view.get_node_or_null("LootSparkle"))
	view.set_lootable(false)
	await get_tree().process_frame
	assert_null(view.get_node_or_null("LootSparkle"))


func test_there_is_always_a_whole_star() -> void:
	var view := _body(0)
	view.set_lootable(true)
	var sparkle: Node2D = view.get_node_or_null("LootSparkle")
	assert_not_null(sparkle)
	if sparkle == null:
		return
	for i in 60:
		var sizes: Array = sparkle.star_sizes(i * 0.05)
		assert_eq(sizes.max(), 3, "at %.2f s: %s" % [i * 0.05, sizes])
