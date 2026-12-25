extends GutTest
## The slanted camera that leans towards the mouse, and what goes with it: the
## parallax, the clicks and the shadows (odd/tasks/estilo-cartoon.md).

const WorldSession := preload("res://tests/support/world_session.gd")

var session: RefCounted
var screen: Node
var camera: MouseCamera


func before_each() -> void:
	session = WorldSession.new(self)
	screen = await session.start()
	camera = screen.view.camera


func after_each() -> void:
	session.stop()


## The mouse at a point of the screen, from -1 to 1, for some seconds.
func _look_at(where: Vector2, seconds: float = 2.0) -> void:
	var half := camera.get_viewport_rect().size / 2.0
	camera._inside = true
	camera._pointer = Vector2.ZERO
	camera.point_at(half + where * half)
	for i in int(seconds * 60):
		camera.advance(1.0 / 60.0)


func test_it_leans_towards_the_mouse_up_to_a_limit() -> void:
	_look_at(Vector2(1, 0))
	assert_almost_eq(camera.offset.x, MouseCamera.REACH.x, 1.0)
	assert_almost_eq(camera.offset.y, 0.0, 1.0)
	_look_at(Vector2(-9, -9))  # out of the screen
	assert_lte(absf(camera.offset.x), MouseCamera.REACH.x)
	assert_lte(absf(camera.offset.y), MouseCamera.REACH.y)
	assert_lt(camera.offset.x, -60.0)
	assert_lt(camera.offset.y, -40.0)


func test_it_stays_still_near_the_middle_and_moves_smoothly() -> void:
	_look_at(Vector2(0.08, 0.05))
	assert_eq(camera.offset, Vector2.ZERO)
	_look_at(Vector2(1, 1), 1.0 / 60.0)
	assert_lt(camera.offset.length(), 14.0, "not all at once")


func test_it_comes_back_when_the_mouse_leaves() -> void:
	_look_at(Vector2(1, 1))
	camera.notification(Node.NOTIFICATION_WM_MOUSE_EXIT)
	for i in 180:
		camera.advance(1.0 / 60.0)
	assert_almost_eq(camera.offset.length(), 0.0, 0.5)


func test_our_character_never_leaves_the_screen() -> void:
	var seen := camera.get_viewport_rect().size / camera.zoom
	assert_lt(MouseCamera.REACH.x, seen.x / 4.0)
	assert_lt(MouseCamera.REACH.y, seen.y / 4.0)


## The names and the parallax trust _eye: it has to be what the camera shows.
func test_the_world_knows_what_the_slanted_camera_looks_at() -> void:
	for where: Vector2 in [Vector2.ZERO, Vector2(1, 0), Vector2(-1, 1)]:
		_look_at(where)
		screen.view._process(0.0)
		camera.force_update_scroll()
		var to_screen: Transform2D = screen.view.get_viewport().get_canvas_transform()
		var middle := camera.get_viewport_rect().size / 2.0
		assert_almost_eq((to_screen * screen.view._eye).distance_to(middle), 0.0, 1.0)
		assert_almost_eq(to_screen.get_scale().y / to_screen.get_scale().x, WorldTilt.GROUND, 0.001)


func test_clicking_the_body_selects_it_however_tall_it_is() -> void:
	var at: Vector2 = screen.player.position + Vector2(4, 0)
	session.receive(Opcodes.SMSG_OBJECT_CREATE, WorldSession.creature(900, 0, at.x, at.y))
	var view: EntityView = screen.view.views[900]
	view.apply_creature_template({"name": "Gigante", "sprite_key": "mob.giant"})
	view.put_art_on()
	var head := view.body_rect().get_center() - Vector2(0, view.body_rect().size.y * 0.4)
	assert_eq(screen._entity_at(head / TerrainData.TILE_PIXELS), 900)
	assert_eq(screen._entity_at(at + Vector2(0, 2.0)), 0)


func test_everybody_casts_a_shadow_but_spirits_and_swimmers() -> void:
	var at: Vector2 = screen.player.position + Vector2(2, 0)
	session.receive(Opcodes.SMSG_OBJECT_CREATE, WorldSession.creature(900, 2, at.x, at.y))
	for i in 5:
		await get_tree().process_frame
	var view: EntityView = screen.view.views[900]
	view.put_art_on()
	var shadow := (view._preview as Puppet).shadow
	assert_eq(shadow.get_parent(), screen.view.shadows)
	assert_true(shadow.cast)
	view.set_swimming(true)
	assert_false(shadow.cast)
	view.set_swimming(false)
	view.set_ghost(true)
	assert_false(shadow.cast)
	screen.view.destroy_entity(900)
	for i in 3:
		await get_tree().process_frame
	assert_false(is_instance_valid(shadow), "it goes with its owner")


func test_the_shadows_are_under_everybody_and_over_the_ground() -> void:
	var view: WorldView = screen.view
	assert_between(view.shadows.get_index(), view.terrain_root.get_index() + 1, view.entities.get_index() - 1)


func test_a_spell_lights_what_is_around_and_goes_out() -> void:
	var at: Vector2 = screen.player.position + Vector2(2, 0)
	session.receive(Opcodes.SMSG_OBJECT_CREATE, WorldSession.creature(900, 2, at.x, at.y))
	var view: EntityView = screen.view.views[900]
	view.put_art_on()
	screen.view._process(0.0)
	var before: int = screen.view.lights.lit()
	view.show_cast(3.0)
	view.puppet().action.advance(0.3)
	screen.view._process(0.0)
	assert_eq(screen.view.lights.lit(), before + 1)
	view.interrupt_cast()
	screen.view._process(0.0)
	assert_eq(screen.view.lights.lit(), before)


func test_there_are_never_more_lamps_than_the_limit() -> void:
	for i in 10:
		var at: Vector2 = screen.player.position + Vector2(i * 0.3, 1)
		session.receive(Opcodes.SMSG_OBJECT_CREATE, WorldSession.creature(900 + i, 0, at.x, at.y))
		var view: EntityView = screen.view.views[900 + i]
		view.apply_creature_template({"name": "Fuego", "sprite_key": "mob.will_o_wisp"})
		view.put_art_on()
	screen.view._process(0.0)
	assert_eq(screen.view.lights.lit(), UnitLights.LAMPS)


func test_the_lights_are_soft_by_day_and_strong_at_night() -> void:
	var at: Vector2 = screen.player.position + Vector2(2, 0)
	session.receive(Opcodes.SMSG_OBJECT_CREATE, WorldSession.creature(900, 0, at.x, at.y))
	var unit: EntityView = screen.view.views[900]
	unit.apply_creature_template({"name": "Fuego", "sprite_key": "mob.will_o_wisp"})
	unit.put_art_on()
	var only := {900: unit}
	var around := Rect2(unit.position - Vector2(200, 200), Vector2(400, 400))
	var lights: UnitLights = screen.view.lights
	lights.shine(only, around, 0.0)
	var by_day: float = lights._lamps[0].energy
	lights.shine(only, around, UnitLights.NIGHT)
	var ratio := UnitLights.ENERGY_BY_NIGHT / UnitLights.ENERGY_BY_DAY
	assert_between(lights._lamps[0].energy / by_day, ratio * 0.8, ratio * 1.2, "the flame flickers a little")
