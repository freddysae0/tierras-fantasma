extends GutTest
## S40: opening a window does not stop the game, the first time either.
## What can be slow (files of a cold disk, many tiles) goes to other threads.

const WorldSession := preload("res://tests/support/world_session.gd")
const MockWorld := preload("res://dev/mock_world.gd")
const MockServer := preload("res://dev/mock_server.gd")
const MAX_STOP_MSEC := 50.0

var session: RefCounted
var screen: Node
var hud: Hud


func before_each() -> void:
	session = WorldSession.new(self)
	screen = await session.start()
	hud = screen.hud
	await wait_process_frames(3)


func after_each() -> void:
	IconStore.in_background = false
	session.stop()


## The map of someone who has explored everything around.
func test_the_map_opens_at_once_and_fills_in() -> void:
	var cache := ChunkCache.new("user://test_chunk_cache_stops")
	cache.clear()
	var world := MockWorld.new()
	var centre := Vector2i(screen.player.position) / TerrainData.CHUNK_SIZE
	var corners: PackedByteArray = world.chunk(screen.view.map_id, centre.x, centre.y)["corners"]
	for cy in range(centre.y - 5, centre.y + 6):
		for cx in range(centre.x - 5, centre.x + 6):
			cache.save_chunk({"map_id": screen.view.map_id, "cx": cx, "cy": cy, "version": 1, "generator_version": 1,
				"corners": corners, "decal_seed": 1, "objects": []})
	hud.map_window.cache = cache
	assert_lt(await _longest_frame(func() -> void: hud.map_window.open()), MAX_STOP_MSEC)
	var until := Time.get_ticks_msec() + 5000
	while hud.map_window.missing_tiles() > 0 and Time.get_ticks_msec() < until:
		await get_tree().process_frame
	assert_eq(hud.map_window.missing_tiles(), 0, "all the visible land is drawn")
	assert_true(hud.map_window.has_tile(centre + Vector2i(-3, 2)), "also what is only in the cache")
	hud.map_window.close()
	cache.clear()


## The answers of a vendor with many goods arrive together: each one only
## touches its own line.
func test_a_name_that_arrives_only_changes_its_line() -> void:
	screen.inventory.world = Transport.new()  # only our answers
	_open_vendor(30)
	var lines := hud.vendor_window._list.get_children().filter(func(b: Node) -> bool: return not b.is_queued_for_deletion())
	assert_eq(lines.size(), 30)
	session.receive(Opcodes.SMSG_BUYBACK_LIST, {"items": []})  # right after the goods
	for i in 30:
		session.receive(Opcodes.SMSG_ITEM_QUERY_RESPONSE, _item(5000 + i))
	await wait_process_frames(2)
	for i in 30:
		assert_true(is_instance_valid(lines[i]) and lines[i].text.contains("Mercancía %d" % (5000 + i)))


func test_the_closed_bags_do_no_work() -> void:
	var view: InventorySlotView = hud.character_window._slot_views[Vector2i(0, 0)]
	hud.character_window.close()
	screen.inventory.slots[Vector2i(0, 0)] = {"container": 0, "slot": 0, "item_guid": 900, "item_id": 5000, "count": 1}
	screen.inventory.changed.emit()
	assert_ne(int(view._item.get("item_id", 0)), 5000)
	hud.character_window.open()
	assert_eq(int(view._item.get("item_id", 0)), 5000, "up to date when they open")


## Reading an icon from a cold disk took 12 ms, and up to 120.
func test_the_icons_are_read_in_another_thread() -> void:
	IconStore.finish()
	IconStore.in_background = true
	hud.bags_window.open()
	hud.spellbook_window.open()
	var icon: TextureRect = hud.spellbook_window._list.find_children("*", "TextureRect", true, false).back()
	assert_null(icon.texture, "opening does not wait for the files")
	var until := Time.get_ticks_msec() + 5000
	while IconStore.pending() > 0 and Time.get_ticks_msec() < until:
		await get_tree().process_frame
	assert_not_null(icon.texture)
	var with_icon := hud.bags_window._slot_views.values().filter(func(v: InventorySlotView) -> bool: return v._icon != null)
	assert_gt(with_icon.size(), 0)


func _longest_frame(action: Callable) -> float:
	var before := Time.get_ticks_usec()
	action.call()
	var longest := 0.0
	for i in 60:
		await get_tree().process_frame
		var now := Time.get_ticks_usec()
		longest = maxf(longest, (now - before) / 1000.0)
		before = now
	return longest


func _open_vendor(count: int) -> void:
	var items := []
	for i in count:
		items.append({"item_entry": 5000 + i, "price": 10, "stock": -1, "batch": 1})
	session.receive(Opcodes.SMSG_LIST_INVENTORY, {"vendor_guid": 5, "can_repair": 1, "items": items})


func _item(entry: int) -> Dictionary:
	var t: Dictionary = MockServer.new()._item_template(103)
	return t.merged({"entry": entry, "found": 1, "name": "Mercancía %d" % entry}, true)
