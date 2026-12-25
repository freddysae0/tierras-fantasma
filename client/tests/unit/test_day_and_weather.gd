extends GutTest
## S6: the hour, its light and the weather are the same for everybody.

const HOUR := 3600


static func _utc(year: int, month: int, day: int, hour: int, minute: int = 0) -> int:
	return Time.get_unix_time_from_datetime_dict({"year": year, "month": month, "day": day, "hour": hour, "minute": minute, "second": 0})


func test_the_hour_is_that_of_madrid() -> void:
	assert_almost_eq(WorldClock.hour_at(_utc(2026, 12, 25, 11, 30)), 12.5, 0.001, "winter: one hour more")
	assert_almost_eq(WorldClock.hour_at(_utc(2026, 7, 1, 23)), 1.0, 0.001, "summer: two")
	assert_almost_eq(WorldClock.hour_at(_utc(2027, 3, 28, 0, 59)), 1.0 + 59.0 / 60.0, 0.001, "the night of the change")
	assert_almost_eq(WorldClock.hour_at(_utc(2027, 3, 28, 1)), 3.0, 0.001)
	assert_almost_eq(WorldClock.hour_at(_utc(2026, 10, 25, 0, 59)), 2.0 + 59.0 / 60.0, 0.001)
	assert_almost_eq(WorldClock.hour_at(_utc(2026, 10, 25, 1)), 2.0, 0.001)


## Two players with their clocks wrong see the same.
func test_the_server_says_the_time() -> void:
	var now := _utc(2026, 12, 25, 20)
	var hours := []
	for wrong in [-5 * HOUR, 3 * HOUR]:
		var clock := WorldClock.new()
		var ticks := [1000]
		clock.local_utc = func() -> float: return float(now + wrong)
		clock.ticks_msec = func() -> int: return ticks[0]
		assert_false(clock.knows_server_time())
		assert_almost_eq(clock.utc(), float(now + wrong), 0.001, "until the server speaks, ours")
		clock.hear_server({"bell_at_utc": now + 3 * HOUR, "seconds_left": 3 * HOUR})
		ticks[0] += 1800 * 1000
		hours.append(clock.hour())
	assert_almost_eq(hours[0], 21.5, 0.001)
	assert_almost_eq(hours[1], 21.5, 0.001)


func test_the_light_goes_round_without_jumps_and_never_leaves_us_blind() -> void:
	var before := DayNight.sky(0.0)
	assert_eq(DayNight.sky(24.0), before, "midnight joins")
	var view := DayNight.new()
	autofree(view)
	for i in range(1, 24 * 20 + 1):
		var light := DayNight.sky(i / 20.0)
		assert_lt(absf(light.r - before.r) + absf(light.g - before.g) + absf(light.b - before.b), 0.1, "at %s h" % (i / 20.0))
		before = light
		for kind in AmbienceData.data()["weather"]:
			view.hour = i / 20.0
			view.weather = {"kind": kind, "strength": 1.0}
			if view.wanted().get_luminance() < DayNight.DARKEST - 0.001:
				fail_test("too dark at %s h with %s" % [i / 20.0, kind])
	assert_eq(DayNight.sky(13.0), Color.WHITE, "at noon, the colours of the drawings")
	assert_gt(DayNight.sky(0.0).b, DayNight.sky(0.0).r * 1.3, "the night is blue")
	assert_gt(DayNight.sky(20.0).r, DayNight.sky(20.0).b * 1.3, "and the sunset, orange")
	assert_true(DayNight.is_night(23.0) and DayNight.is_night(3.0) and not DayNight.is_night(12.0))


func test_the_torches_go_on_at_night() -> void:
	var view := DayNight.new()
	add_child_autofree(view)
	view.set_process(false)
	var house := Node2D.new()
	var torch := PointLight2D.new()
	torch.energy = 1.4
	house.add_child(torch)
	add_child_autofree(house)
	view.hour = 13.0
	view.jump()
	view.adopt(house)
	view._process(0.1)
	assert_false(torch.enabled, "by day it costs nothing")
	view.hour = 0.0
	for i in 40:
		view._process(0.1)
	assert_true(torch.enabled)
	assert_almost_eq(torch.energy, 1.4, 0.001, "its own strength")
	view.indoors = Color("9a9ab4")
	view.hour = 13.0
	for i in 40:
		view._process(0.1)
	assert_gt(torch.energy, 0.5, "in a dungeon it is never day")
	assert_almost_eq(view.color.r, Color("9a9ab4").r, 0.01)


func test_the_weather_only_depends_on_the_zone_and_the_hour() -> void:
	# These numbers cannot change: two versions of the game would see different skies.
	assert_almost_eq(Weather.draw(20, 1234), Weather.draw(20, 1234), 0.0)
	assert_ne(Weather.draw(20, 1234), Weather.draw(21, 1234))
	assert_almost_eq(Weather.draw(20, 1234, 5), GOLDEN_DRAW, 0.0000001)
	var seen := {}
	for zone in [1, 6, 23, 26, 33, 34, 36]:
		var climate: Dictionary = AmbienceData.data()["climates"][AmbienceData.zone(zone)["climate"]]
		var days := {}
		for slot in 2000:
			var kind := Weather.kind_in_slot(zone, slot + 1000000)
			days[kind] = days.get(kind, 0) + 1
			seen[kind] = true
		var total := 0.0
		for kind in climate:
			total += climate[kind]
		for kind in climate:
			assert_almost_eq(days.get(kind, 0) / 2000.0, climate[kind] / total, 0.05, "%s in zone %d" % [kind, zone])
	for kind in ["rain", "storm", "snow", "fog", "ash", "leaves"]:
		assert_true(seen.has(kind), kind)


## The same three numbers, through the same formula written in Python.
const GOLDEN_DRAW := 0.7453068746253848


func test_the_weather_comes_and_goes_little_by_little() -> void:
	var from := 1797328800.0
	var before := Weather.at(1, from)
	for i in range(1, 4 * 3600 / 5):
		var now := Weather.at(1, from + i * 5.0)
		if now["kind"] == before["kind"]:
			assert_lt(absf(now["strength"] - before["strength"]), 0.2)
		else:
			assert_lt(now["strength"] + before["strength"], 0.3, "it changes when there is hardly any")
		before = now


## Never flashes in a row: they can hurt whoever looks at them.
func test_lightning_is_rare_and_always_has_its_thunder() -> void:
	var strikes := 0
	var last := -INF
	for turn in range(1000, 1400):
		var at := Weather.lightning_time(36, turn)
		if is_finite(at):
			strikes += 1
			assert_gt(at - last, 0.8)
			last = at
			assert_almost_eq(Weather.lightning(36, at + 0.01), 1.0, 0.05)
			assert_eq(Weather.lightning(36, at + Weather.FLASH_SECONDS + 0.01), 0.0)
			assert_between(Weather.thunder_delay(36, turn), 0.4, 3.4)
	assert_between(strikes, 120, 240)


func test_the_particles_are_few_and_stay_in_the_world() -> void:
	var view := WeatherView.new()
	add_child_autofree(view)
	view.set_process(false)
	for kind: String in AmbienceData.data()["weather"]:
		view.weather = {"kind": kind, "strength": 1.0}
		var start := Time.get_ticks_usec()
		for i in 30:
			view._process(1.0 / 60.0)
		var ms := (Time.get_ticks_usec() - start) / 30000.0
		assert_lt(ms, 1.5, "%s takes %.2f ms per frame" % [kind, ms])
		assert_eq(view.particle_count() > 0, Weather.rules(kind).has("count"), kind)
		assert_eq(view.fog_strength() > 0.0, Weather.rules(kind).has("fog"), kind)
	view.weather = {"kind": "clear", "strength": 0.0}
	view._process(0.1)
	assert_eq(view.particle_count(), 0, "a clear sky draws nothing")


func test_small_life() -> void:
	var life := SmallLife.new()
	add_child_autofree(life)
	life.set_process(false)
	life.fireflies = 1.0
	life._process(0.1)
	assert_eq(life.fly_count(), SmallLife.FIREFLIES)
	life.eye += Vector2(5000, 0)
	life._process(0.1)
	for p in life._flies:
		assert_true(Rect2(life.eye - life.screen / 2.0, life.screen).grow(20).has_point(p), "they come with us")
	life.fireflies = 0.0
	life.birds = "crow"
	var seen := 0
	for i in 1200:
		life._process(0.1)
		seen = maxi(seen, life.bird_count())
	assert_eq(life.fly_count(), 0)
	assert_between(seen, 1, 5)
	for i in 100:
		life.raise_dust(Vector2.ZERO, Color.WHITE)
	assert_eq(life.dust_count(), SmallLife.MAX_DUST)
	life._process(SmallLife.DUST_SECONDS + 0.1)
	assert_eq(life.dust_count(), 0)
