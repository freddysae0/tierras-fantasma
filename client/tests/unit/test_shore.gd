extends GutTest
## S58 (calidad-del-juego.md): on the shore, who has drawn water under the
## feet looks in the water, and who has land, on land.

const WorldSession := preload("res://tests/support/world_session.gd")
const MIDDLE := 10  # the corner where the shore passes
const SOLE := 4  # half the width of the feet, in pixels

var world: WorldView
var _images := {}  # sheet key -> Image


func before_each() -> void:
	world = WorldView.new()
	add_child_autofree(world)
	world.set_process(false)  # only _dip() moves things here


## A coast with the land on one side, or on one diagonal.
func _coast(land: int, land_side: Vector2) -> void:
	var corners := PackedByteArray()
	corners.resize(TerrainData.CORNERS * TerrainData.CORNERS)
	for y in TerrainData.CORNERS:
		for x in TerrainData.CORNERS:
			var on_land := (Vector2(x, y) - Vector2(MIDDLE, MIDDLE)).dot(land_side) > 0.0
			corners[y * TerrainData.CORNERS + x] = land if on_land else _id("water_shallow")
	for chunk in world.chunks.values():
		chunk.free_with_objects()
	world.chunks.clear()
	world._build_queue.clear()
	world.add_chunk({"map_id": 1, "cx": 0, "cy": 0, "version": 1, "decal_seed": 1, "corners": corners, "objects": []})


func _id(code: String) -> int:
	return TerrainData.ids().filter(func(id: int) -> bool: return TerrainData.code(id) == code)[0]


func _entity(type: int, art: String = "") -> EntityView:
	var f := WorldSession.creature(900, 0, 5.0, 5.0)
	f.merge({"type": type, "race_id": 1 if type == Opcodes.ObjectType.OBJECT_PLAYER else 0}, true)
	var e := world.create_entity(f, true)
	if art != "":
		e.apply_creature_template({"name": "", "sprite_key": art})
	return e


## Puts it there, as the world does each frame.
func _dip(e: EntityView, tiles: Vector2) -> void:
	e.position = tiles * TerrainData.TILE_PIXELS
	world._put_in_water()


## Whether the pixel drawn there is water: blue, or the same as in the water sheet.
func _is_water_pixel(pixel: Vector2i) -> bool:
	var tile := pixel / 32
	var corners: PackedByteArray = world.chunks["0:0"].corners
	var resolved := TerrainData.resolve(TerrainData.corner(corners, tile.x, tile.y), TerrainData.corner(corners, tile.x + 1, tile.y),
		TerrainData.corner(corners, tile.x, tile.y + 1), TerrainData.corner(corners, tile.x + 1, tile.y + 1))
	var key := TerrainArt.key_of(resolved)
	if not _images.has(key):
		var sheet: Variant = world.terrain_art.sheet_for(resolved)[0]
		_images[key] = sheet if sheet is Image else sheet.get_image()
	var c: Color = _images[key].get_pixel(pixel.x % 128, pixel.y % 128)
	return c.b > c.r + 0.1 and c.b >= c.g - 0.04


## 1: all water under the feet; 0: all land; -1: some of each.
func _ground(tiles: Vector2) -> int:
	var at := Vector2i(tiles * 32.0)
	var wet := 0
	for x in range(-SOLE, SOLE + 1):
		for y in [-2, 0, 2]:
			wet += int(_is_water_pixel(at + Vector2i(x, y)))
	return 1 if wet == (SOLE * 2 + 1) * 3 else (0 if wet == 0 else -1)


func _looks_in_water(e: EntityView) -> bool:
	return e.swimming and (e.dead or e._clip.clip_contents)


func test_the_feet_agree_with_the_drawing() -> void:
	var person := _entity(Opcodes.ObjectType.OBJECT_PLAYER)
	var wrong := []
	var checked := [0, 0]
	for land in ["grass", "sand", "dirt"]:  # two drawn transitions and one composed
		for side: Vector2 in [Vector2.UP, Vector2.DOWN, Vector2.LEFT, Vector2.RIGHT, Vector2(1, 1), Vector2(-1, 1)]:
			_coast(_id(land), side)
			for x in range(8 * 32, 12 * 32, 5):
				for y in range(8 * 32, 12 * 32, 5):
					var at := Vector2(x, y) / 32.0
					var ground := _ground(at)
					if ground == -1:
						continue
					_dip(person, at)
					checked[ground] += 1
					if _looks_in_water(person) != (ground == 1):
						wrong.append([land, side, at, ground])
	assert_gt(mini(checked[0], checked[1]), 1000)
	var on_water := wrong.filter(func(w: Array) -> bool: return w[3] == 1)
	assert_eq(on_water.size(), 0, "nobody stands on water: %s" % [on_water.slice(0, 5)])
	# A tooth of the drawn edge can go further than the feet.
	assert_lte(wrong.size() - on_water.size(), checked[0] / 1000, "wet feet on land: %s" % [wrong.slice(0, 5)])


func test_people_spirits_and_creatures() -> void:
	_coast(_id("grass"), Vector2.DOWN)
	var in_drawn_water := Vector2(10.5, 10.2)  # a land tile for the server
	assert_false(world.is_water(10, 10), "where you swim has not changed")
	assert_eq(_ground(in_drawn_water), 1)
	for art in ["", "mob.wolf", "mob.plague_rat"]:
		var e := _entity(Opcodes.ObjectType.OBJECT_PLAYER if art == "" else Opcodes.ObjectType.OBJECT_CREATURE, art)
		_dip(e, in_drawn_water)
		assert_true(_looks_in_water(e), "alive %s" % art)
		e.set_dead(true, true)
		_dip(e, in_drawn_water)
		assert_true(e.swimming and not e._clip.clip_contents, "dead, it floats whole %s" % art)
		e.set_dead(false)
		e.set_ghost(true)
		_dip(e, in_drawn_water)
		assert_true(_looks_in_water(e), "spirit %s" % art)
		_dip(e, Vector2(10.5, 10.9))
		assert_false(_looks_in_water(e), "on land %s" % art)
		assert_eq(e._clip.size.y, EntityView.CLIP.y)


func test_the_cut_is_never_on_the_land() -> void:
	var e := _entity(Opcodes.ObjectType.OBJECT_PLAYER)
	_coast(_id("grass"), Vector2.UP)  # the land is behind the legs
	for pixel in 40:
		_dip(e, Vector2(10.5, 9.5 + pixel / 32.0))
		if _looks_in_water(e):
			assert_gte(e.position.y - (EntityView.CLIP.y - e._clip.size.y), 9.5 * 32.0 - 1.0, "%d px from the shore" % pixel)


func test_it_does_not_flicker_walking_along_the_shore() -> void:
	var e := _entity(Opcodes.ObjectType.OBJECT_PLAYER)
	var ways := {Vector2.DOWN: Vector2.RIGHT, Vector2.UP: Vector2.RIGHT, Vector2.LEFT: Vector2.DOWN, Vector2.RIGHT: Vector2.DOWN}
	for side: Vector2 in ways:
		_coast(_id("grass"), side)
		for offset in range(-20, 21, 2):
			var changes := 0
			var before := -1
			for step in 200:
				_dip(e, Vector2(MIDDLE, MIDDLE) + side * (0.5 + offset / 32.0) + ways[side] * step * 0.05)
				var now := int(_looks_in_water(e))
				changes += int(before != -1 and now != before)
				before = now
			assert_eq(changes, 0, "%s %d" % [side, offset])


func test_going_in_is_gradual_until_swimming() -> void:
	var e := _entity(Opcodes.ObjectType.OBJECT_PLAYER)
	_coast(_id("grass"), Vector2.DOWN)
	var depths := []
	for pixel in range(0, 48):  # from the land to the tiles where you swim
		_dip(e, Vector2(10.5, 11.2 - pixel / 32.0))
		depths.append(EntityView.CLIP.y - e._clip.size.y)
	assert_eq(depths[0], 0.0)
	assert_eq(depths.back(), float(EntityView.SUBMERGE_PX))
	var sorted := depths.duplicate()
	sorted.sort()
	assert_eq(depths, sorted, "deeper and deeper")
	for i in range(1, depths.size()):
		if depths[i - 1] > 0.0:
			assert_lte(depths[i] - depths[i - 1], 1.0)


## S64: who has the body of a person sinks as deep as a player.
func test_creatures_with_the_body_of_a_person_sink_as_we_do() -> void:
	_coast(_id("grass"), Vector2.DOWN)
	var deep := Vector2(10.5, 5.5)
	var us := _entity(Opcodes.ObjectType.OBJECT_PLAYER)
	_dip(us, deep)
	for art in ["mob.highwayman", "mob.draugr", "mob.cultist", "mob.kobold", "mob.wraith", "mob.giant"]:
		var e := _entity(Opcodes.ObjectType.OBJECT_CREATURE, art)
		_dip(e, deep)
		assert_eq(e._clip.size.y, us._clip.size.y, art)
		e.set_dead(true, true)
		assert_false(e._clip.clip_contents, "%s: dead, it floats whole" % art)
	for art in ["mob.plague_rat", "mob.wolf"]:  # the others, up to their knees
		var e := _entity(Opcodes.ObjectType.OBJECT_CREATURE, art)
		_dip(e, deep)
		assert_between(EntityView.CLIP.y - e._clip.size.y, 1.0, e._preview.body_size.y * 0.3, art)


## S64: the rings on the water, alive and dead, never go over the land.
func test_no_ripple_is_drawn_on_the_land() -> void:
	var us := _entity(Opcodes.ObjectType.OBJECT_PLAYER)
	var bear := _entity(Opcodes.ObjectType.OBJECT_CREATURE, "mob.bear")
	var on_land := []
	var drawn := 0
	for land in ["grass", "sand", "dirt"]:
		for side: Vector2 in [Vector2.UP, Vector2.DOWN, Vector2.LEFT, Vector2.RIGHT, Vector2(1, 1), Vector2(-1, 1)]:
			_coast(_id(land), side)
			for e: EntityView in [us, bear]:
				for dead in [false, true]:
					e.set_dead(dead, true)
					for step in range(0, 40, 3):
						_dip(e, Vector2(MIDDLE, MIDDLE) + side * (0.6 - step / 16.0) + side.orthogonal() * step * 0.07)
						if not e.swimming:
							continue
						for grow in [0.0, 0.5, 0.99]:
							for point: Vector2 in e.ripple_lines(grow, true) + e.ripple_lines(grow, false):
								drawn += 1
								if not _is_water_pixel(Vector2i((e.position + point).floor())):
									on_land.append([land, side, e.position, point])
	assert_gt(drawn, 5000)
	assert_eq(on_land.size(), 0, str(on_land.slice(0, 4)))


func test_the_ripples_are_whole_in_open_water() -> void:
	_coast(_id("grass"), Vector2.DOWN)
	var us := _entity(Opcodes.ObjectType.OBJECT_PLAYER)
	_dip(us, Vector2(10.5, 5.5))
	var rings: PackedVector2Array = us.ripple_lines(0.5, true) + us.ripple_lines(0.5, false)
	var box := Rect2(rings[0], Vector2.ZERO)
	for point in rings:
		box = box.expand(point)
	assert_almost_eq(box.size.x, 24.0, 1.0)
	assert_almost_eq(box.size.y, 24.0, 1.0)
