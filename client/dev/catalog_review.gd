extends Node2D
## Render the non-actor catalogue at native resolution in the client.
## Group equal-length sequences so the closing transition is visible twice.

const PREVIEW_FPS := 6.0
var page := 0
var sequences: Array[Array] = []


func _ready() -> void:
	var groups := {}
	var manifest := WorldObjectView.assets_manifest()
	for id in manifest:
		var entry: Dictionary = manifest[id]
		if entry.group in ["characters", "mobs"]:
			continue
		var key := "%s_%d" % [entry.group, entry.frames]
		if not groups.has(key):
			groups[key] = []
		groups[key].append(id)
	for key in groups:
		var pos := Vector2i(4, 4)
		var height := 0
		for id in groups[key]:
			var entry: Dictionary = manifest[id]
			var size := Vector2i(entry.size[0], entry.size[1])
			if pos.x + size.x > 960:
				pos = Vector2i(4, pos.y + height + 4)
				height = 0
			if pos.y + size.y > 540:
				await show_page(key)
				pos = Vector2i(4, 4)
				height = 0
			var frames := []
			for i in int(entry.frames):
				var suffix := "#%d" % i if entry.frames > 1 else ""
				var path := "res://assets/%s/%s%s.png" % [entry.group, id, suffix]
				var texture := load(path) as Texture2D
				if texture == null or Vector2i(texture.get_size()) != size:
					push_error(path)
					get_tree().quit(1)
					return
				frames.append(texture)
			var sprite := Sprite2D.new()
			sprite.position = pos
			sprite.centered = false
			add_child(sprite)
			sequences.append(frames)
			pos.x += size.x + 4
			height = maxi(height, size.y)
		await show_page(key)
	get_tree().quit()


func show_page(key: String) -> void:
	var count := sequences[0].size()
	var start := Time.get_ticks_msec()
	for frame in (1 if count == 1 else 2 * count + 1):
		for index in sequences.size():
			get_child(index).texture = sequences[index][frame % count]
		await Game.take_shot("catalog_%s_%02d_%02d" % [key, page, frame])
		while Time.get_ticks_msec() - start < (frame + 1) * 1000.0 / PREVIEW_FPS:
			await get_tree().process_frame
	for sprite in get_children():
		remove_child(sprite)
		sprite.queue_free()
	sequences.clear()
	page += 1
