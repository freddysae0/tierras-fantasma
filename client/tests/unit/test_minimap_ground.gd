extends GutTest
## The ground of the minimap is a picture made from the loaded chunks
## (docs/sistemas/17, R13): same colours as the terrain, wherever we are.

const SIDE := 37


func _chunk(cx: int, cy: int, terrain: Callable) -> ChunkView:
	var chunk := ChunkView.new()
	chunk.cx = cx
	chunk.cy = cy
	chunk.corners.resize(TerrainData.CORNERS * TerrainData.CORNERS)
	for y in TerrainData.CORNERS:
		for x in TerrainData.CORNERS:
			chunk.corners[y * TerrainData.CORNERS + x] = terrain.call(cx * TerrainData.CHUNK_SIZE + x, cy * TerrainData.CHUNK_SIZE + y)
	return autofree(chunk)


func _minimap(chunks: Dictionary) -> Minimap:
	var view: WorldView = autofree(WorldView.new())
	view.chunks = chunks
	var map: Minimap = autofree(Minimap.new())
	map.view = view
	return map


func test_every_pixel_has_the_colour_of_its_tile() -> void:
	var ids := TerrainData.ids()
	var terrain := func(x: int, y: int) -> int: return ids[posmod(x / 2 * 7 + y / 2 * 3, 5)]
	var chunks := {}
	for cy in [-1, 0, 1]:
		for cx in [-1, 0, 1]:
			chunks["%d:%d" % [cx, cy]] = _chunk(cx, cy, terrain)
	var map := _minimap(chunks)
	for at in [Vector2(32.5, 30.2), Vector2(63.9, 0.4), Vector2(1.0, 65.0)]:  # inside a chunk and between several
		map.player_position = at
		var image := map.ground_image()
		var origin := Vector2i(((at - Vector2.ONE * 36.0) / 2.0).floor()) * 2
		var wrong := 0
		for y in SIDE:
			for x in SIDE:
				if Vector2(x + 0.5, y + 0.5).distance_to(Vector2.ONE * SIDE / 2.0) > SIDE / 2.0:
					wrong += int(image.get_pixel(x, y).a > 0.0)
					continue
				var tile := origin + Vector2i(x, y) * 2
				var id := TerrainData.corner(chunks["%d:%d" % [floori(tile.x / 64.0), floori(tile.y / 64.0)]].corners, posmod(tile.x, 64), posmod(tile.y, 64))
				wrong += int(not image.get_pixel(x, y).is_equal_approx(Color(TerrainData.color(id), 1.0)) and image.get_pixel(x, y).to_rgba32() != TerrainData.color(id).to_rgba32())
		assert_eq(wrong, 0, "at %s" % at)


func test_what_is_not_loaded_is_clear_and_a_new_chunk_shows_at_once() -> void:
	var ids := TerrainData.ids()
	var chunks := {"0:0": _chunk(0, 0, func(_x: int, _y: int) -> int: return ids[0])}
	var map := _minimap(chunks)
	map.player_position = Vector2(64, 32)
	assert_eq(map.ground_image().get_pixel(30, 18).a, 0.0, "the chunk on the right is not here yet")
	chunks["1:0"] = _chunk(1, 0, func(_x: int, _y: int) -> int: return ids[1])
	assert_eq(map.ground_image().get_pixel(30, 18).to_rgba32(), TerrainData.color(ids[1]).to_rgba32())
	chunks["1:0"] = _chunk(1, 0, func(_x: int, _y: int) -> int: return ids[2])  # another version of it
	assert_eq(map.ground_image().get_pixel(30, 18).to_rgba32(), TerrainData.color(ids[2]).to_rgba32())
