extends GutTest
## S35: the dead can be recognised and are not mistaken for the living
## (calidad-del-juego.md).

const WorldSession := preload("res://tests/support/world_session.gd")
const FRONT := 0
const SIDE := 2

var session: RefCounted
var screen: Node


func before_each() -> void:
	session = WorldSession.new(self)
	screen = await session.start()


func after_each() -> void:
	session.stop()


func _add(guid: int, sprite_key: String, facing: int) -> EntityView:
	var f := WorldSession.creature(guid, 0, 33.0, 33.0)
	f["facing"] = facing
	var view := EntityView.new()
	view.setup(f, false)
	view.apply_creature_template({"name": "Criatura", "sprite_key": sprite_key, "subname": "Mercader"})
	screen.view.entities.add_child(view)
	return view


## The drawing on screen: its average brightness (with its tint) and its outline.
func _seen(view: EntityView) -> Dictionary:
	view._preview._process(0.0)
	var sprite := (view._preview as MobSprite)._sprite
	var image := sprite.texture.get_image()
	if image.is_compressed():
		image.decompress()
	var cell := Vector2i(image.get_size()) / Vector2i(sprite.hframes, sprite.vframes)
	var part := image.get_region(Rect2i(sprite.frame_coords * cell, cell))
	var light := 0.0
	var shape := {}
	for y in cell.y:
		for x in cell.x:
			var c := part.get_pixel(x, y)
			if c.a > 0.9:
				light += (c * view._preview.modulate).get_luminance()
				shape[Vector2i(x, y)] = c
	return {"light": light / shape.size(), "shape": shape}


func test_the_dead_are_recognised_and_not_mistaken_for_the_living() -> void:
	for art in ["creature/boar", "creature/wolf", "creature/hare", "creature/rat"]:
		for facing in [FRONT, SIDE]:
			var living := _seen(_add(900, art, facing))
			var body := _add(901, art, facing)
			body.set_dead(true, true)
			var dead := _seen(body)
			var what := "%s %d" % [art, facing]
			assert_gt(dead["light"], living["light"] * 0.5, "%s: not a black stain" % what)
			assert_lt(dead["light"], living["light"] * 0.85, "%s: darker than a living one" % what)
			var same: int = dead["shape"].keys().filter(func(p: Vector2i) -> bool: return living["shape"].get(p) == dead["shape"][p]).size()
			assert_lt(same, dead["shape"].size() / 2, "%s: another drawing, lying" % what)


func test_dead_players_and_our_own_body_look_alike() -> void:
	screen.player_view.set_dead(true, true)
	var f := WorldSession.creature(902, 0, 33.0, 33.0)
	f.merge({"type": Opcodes.ObjectType.OBJECT_PLAYER, "race_id": 1}, true)
	session.receive(Opcodes.SMSG_OBJECT_CREATE, f)
	var other: EntityView = screen.view.views[902]
	other.set_dead(true, true)
	session.receive(Opcodes.SMSG_CORPSE_LOCATION, {"map_id": screen.view.map_id, "x": 33.0, "y": 34.0, "reclaim_in_ms": 0})
	var ours: EntityView = screen.own_corpse._body
	assert_eq(ours._preview.modulate, other._preview.modulate)
	assert_between(ours._preview.modulate.get_luminance(), 0.6, 0.85)
	assert_eq(ours._preview.modulate.a, 1.0)
