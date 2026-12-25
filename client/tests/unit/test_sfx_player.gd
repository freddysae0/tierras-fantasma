extends GutTest
## S6: the short sounds: place, distance, variety and a limit of voices.

var sfx: SfxPlayer
var time := 100.0


func before_each() -> void:
	time = 100.0
	sfx = SfxPlayer.new()
	sfx.now = func() -> float: return time
	sfx.wait_for_files = true
	add_child_autofree(sfx)


func _voice_of(sound: String) -> SfxPlayer.Voice:
	return (sfx.world_voices + sfx.interface_voices).filter(func(v: SfxPlayer.Voice) -> bool: return v.sound == sound)[0]


func test_in_the_world_it_has_a_place_and_a_reach() -> void:
	sfx.listener = Vector2(1000, 1000)
	assert_gt(sfx.play("hit_flesh", Vector2(1050, 1000)), 0)
	var node: AudioStreamPlayer2D = _voice_of("hit_flesh").node
	assert_eq(node.global_position, Vector2(1050, 1000))
	assert_eq(node.max_distance, 16.0 * TerrainData.TILE_PIXELS)
	assert_gt(node.attenuation, 1.0, "it gets quieter on the way")
	assert_eq(node.bus, &"SFX")
	time += 1.0
	assert_eq(sfx.play("hit_flesh", Vector2(1000 + 17 * 32, 1000)), 0, "too far to be heard: it does not take a voice")


func test_the_interface_has_no_place() -> void:
	assert_gt(sfx.play("ui_click"), 0)
	assert_is(_voice_of("ui_click").node, AudioStreamPlayer)
	assert_eq(sfx.play("there is no such sound"), 0)


func test_it_does_not_repeat_itself() -> void:
	var last: AudioStream = null
	var pitches := {}
	for i in 12:
		time += 5.0
		sfx.play("step_grass", Vector2.ZERO)
		var node: AudioStreamPlayer2D = sfx.world_voices.filter(func(v: SfxPlayer.Voice) -> bool: return not v.is_free(time))[0].node
		assert_ne(node.stream, last, "never the same take twice in a row")
		last = node.stream
		pitches[node.pitch_scale] = true
		assert_between(node.pitch_scale, 0.9, 1.1)
	assert_gt(pitches.size(), 6)


func test_the_same_sound_does_not_pile_up() -> void:
	assert_gt(sfx.play("canine_alert", Vector2.ZERO), 0)
	time += 0.05
	assert_eq(sfx.play("canine_alert", Vector2.ZERO), 0, "too soon")
	for i in 6:
		time += 0.1
		sfx.play("canine_alert", Vector2.ZERO)
	assert_eq(sfx.playing("canine_alert"), 3, "a pack is not thirty wolves")


func test_the_important_goes_first() -> void:
	var sounds := ["hit_flesh", "hit_blunt", "hit_armor", "parry", "block", "swing"]
	while sfx.world_voices.any(func(v: SfxPlayer.Voice) -> bool: return v.is_free(time)):
		time += 0.0001
		for v in sfx.world_voices:
			if v.is_free(time):
				v.sound = sounds.pick_random()
				v.priority = 5
				v.started = time
				v.ends_at = time + 10.0
				v.id = 999
				break
	sfx.world_voices[7].priority = 1
	assert_eq(sfx.playing(), sfx.world_voices.size(), "all the voices are taken")
	assert_eq(sfx.play("step_grass", Vector2.ZERO), 0 if sfx.world_voices[7].priority > 1 else sfx.world_voices[7].id, "a step takes the place of a step")
	assert_eq(sfx.play("small_hurt", Vector2.ZERO, 0.0, 1.0, -9), 0, "nothing matters less: it is not heard")
	assert_gt(sfx.play("danger", Vector2.ZERO), 0, "the warning is always heard")
	assert_eq(sfx.playing(), sfx.world_voices.size(), "and there are no more voices than before")
	time += 60.0
	assert_eq(sfx.playing(), 0)


func test_a_sound_can_be_cut() -> void:
	var id := sfx.play("fire_cast", Vector2.ZERO)
	assert_eq(sfx.playing("fire_cast"), 1)
	sfx.stop(id)
	assert_eq(sfx.playing("fire_cast"), 0)
	sfx.stop(0)
