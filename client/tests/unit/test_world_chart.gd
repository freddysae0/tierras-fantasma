extends GutTest
## The chart of the world in the big map: every zone with its levels, and the
## colours of the land only where the character has been.

const WorldSession := preload("res://tests/support/world_session.gd")

var session: RefCounted
var screen: Node


func before_each() -> void:
	session = WorldSession.new(self)
	screen = await session.start()


func after_each() -> void:
	session.stop()


func test_the_zones_go_from_1_to_60_without_a_gap() -> void:
	var levels := {}
	for z in WorldChart.zones():
		for level in range(z["min_level"], z["max_level"] + 1):
			levels[level] = true
	assert_eq(levels.size(), 60)
	assert_eq(WorldChart.continents().size(), 6)


func test_from_afar_the_map_is_the_chart() -> void:
	var map: WorldMapWindow = screen.hud.map_window
	map.view.map_id = WorldChart.map_id()
	map.open()
	assert_false(map.uses_chart())
	while map.step < WorldMapWindow.STEPS.back():
		map.zoom(true)
	assert_true(map.uses_chart())
	map._update_tiles()
	assert_not_null(map._chart._shown)
	assert_eq(map.zone_labels().size(), WorldChart.zones().size())
	# The whole world fits.
	var side := float(WorldChart.data()["map_tiles"]) / map.step
	assert_lte(side, 640.0)


func test_only_what_we_have_seen_has_colours() -> void:
	var chart := WorldChart.new()
	var zone: Dictionary = WorldChart.zones()[0]
	var chunk := Vector2i(zone["at"] / TerrainData.CHUNK_SIZE)
	var pixel := chunk * 4 + Vector2i.ONE
	chart.reveal(func() -> Array[Vector2i]: return [])
	assert_true(chart._shown.get_image().get_pixelv(pixel).is_equal_approx(WorldChart.UNKNOWN_LAND))
	chart.forget()
	chart.reveal(func() -> Array[Vector2i]: return [chunk])
	assert_eq(chart._shown.get_image().get_pixelv(pixel), WorldChart._ground.get_pixelv(pixel))
