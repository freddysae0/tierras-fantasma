extends Node2D
## Run res://dev/art_review.tscn with --shots=<folder>. Development only.

var _elapsed := 0.0
var mobs: Array[MobSprite] = []
var people: Array[LpcCharacter] = []
var ground_motion := Vector2.ZERO
## Pixels per second the creatures and the characters walk; 0, one drawing
## per capture (the sheets frame by frame).
var mob_speed := 0.0
var character_speed := 0.0
const CHARACTER_FPS := 8.0
var floor_tile := preload("res://assets/terrain/terrain.grass.png")


func _draw() -> void:
	# A tracking camera at the standard walk speeds (tiles per second).
	for band in [Rect2(0, 0, 960, 383), Rect2(0, 383, 960, 157)]:
		var speed := 1.5 if band.position.y == 0 else 4.0
		var offset := (ground_motion * speed * TerrainData.TILE_PIXELS).round()
		draw_texture_rect_region(floor_tile, band, Rect2(offset, band.size), Color.WHITE, false, false)


func _process(delta: float) -> void:
	for mob in mobs:
		mob.walked += delta * (mob_speed if mob_speed > 0.0 else mob._cycle_pixels / MobSprite.COLUMNS * MobSprite.ACTION_FPS)
	for person in people:
		person.walked += delta * (character_speed if character_speed > 0.0 else WalkCycle.character_pixels() / 8.0 * CHARACTER_FPS)


func _ready() -> void:
	texture_repeat = CanvasItem.TEXTURE_REPEAT_ENABLED
	for file in DirAccess.get_files_at(MobSprite.MOBS_DIR):
		if not file.ends_with(".png"):
			continue
		var mob := MobSprite.new()
		add_child(mob)
		# Mount and pet sheets already use their catalogue IDs.
		mob.setup(0, file.get_basename())
		mob.position = Vector2(48 + 86 * (mobs.size() % 11), 94 + 90 * (mobs.size() / 11))
		if file == "mob.kraken.png":
			mob.position += Vector2(26, 19)
		elif file == "mob.lindworm.png":
			mob.position.x += 20
		elif file == "mob.giant.png":
			mob.position.y += 26
		elif file == "mob.black_dog.png":
			mob.position.y -= 24
		mobs.append(mob)
	for race in [1, 5]:
		for trade in EntityView.OUTFITS:
			var npc := EntityView.new()
			add_child(npc)
			npc.setup({"guid": people.size(), "name": "", "race_id": race, "faction": 0,
				"type": Opcodes.ObjectType.OBJECT_NPC, "facing": 0, "x": 0, "y": 0, "template_id": 0}, true)
			npc.apply_creature_template({"name": "", "sprite_key": "npc/" + trade})
			npc.position = Vector2(30 + people.size() * 60, 446)
			people.append(npc._preview)
	for race in range(1, 9):
		for body in 2:
			var person := LpcCharacter.new()
			add_child(person)
			person.setup(race, {"body_type": body})
			person.position = Vector2(30 + ((race - 1) * 2 + body) * 60, 524)
			people.append(person)
	for direction in [0, 1, 3, 2]:
		floor_tile = load("res://assets/terrain/terrain.grass%s.png" % ("_dry" if direction in [1, 3] else ""))
		queue_redraw()
		for actor in mobs + people:
			actor.facing = direction
			actor.moving = true
		for i in 16:
			await capture(direction, "walk", i)
		for person in people:
			person.moving = false
		await get_tree().process_frame
		await get_tree().process_frame
		for person in people:
			person.moving = true
		for i in 16:
			await capture(direction, "lpc", i, CHARACTER_FPS)
		var axis: Vector2 = [Vector2.DOWN, Vector2.LEFT, Vector2.RIGHT, Vector2.UP][direction]
		mob_speed = 1.5 * TerrainData.TILE_PIXELS
		character_speed = 4.0 * TerrainData.TILE_PIXELS
		for i in 24:
			ground_motion = axis * (i / 12.0)
			queue_redraw()
			await capture(direction, "travel", i, 12.0)
		mob_speed = 0.0
		character_speed = 0.0
		ground_motion = Vector2.ZERO
		queue_redraw()
		for mob in mobs:
			mob.play_attack()
		for i in 4:
			await capture(direction, "attack", i)
		for mob in mobs:
			mob.play_hurt()
		for i in 2:
			await capture(direction, "hurt", i)
		for mob in mobs:
			mob.set_dead(true)
		for i in 4:
			await capture(direction, "death", i)
		for mob in mobs:
			mob.set_dead(false)
	get_tree().quit()


func capture(direction: int, action: String, frame: int, fps := MobSprite.ACTION_FPS) -> void:
	# Sample the centre of each frame, without accumulating screenshot latency.
	if frame == 0:
		_elapsed = 0.0
	var target := (frame + 0.5) / fps
	while _elapsed + 0.00001 < target:
		await get_tree().process_frame
		_elapsed += get_process_delta_time()
	await Game.take_shot("%d_%s_%02d" % [direction, action, frame])
