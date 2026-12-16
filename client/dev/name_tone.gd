extends RefCounted
## Which of the colours of S68 (odd/tasks/calidad-del-juego.md) a name or a
## dot has: red, yellow or green, or "other". It only looks at the colour that
## is drawn, whatever the game does to choose it. Never exported.

const MIN_SATURATION := 0.3
const MIN_BRIGHTNESS := 0.35
## Degrees of hue, from and to.
const TONES := {"red": [-20.0, 22.0], "yellow": [40.0, 66.0], "green": [75.0, 165.0]}
## Two dots of the same colour look different if one is this much bigger.
const SIZE_RATIO := 1.4
const DOT_REACH := 5  # pixels around the centre of a dot


static func of(color: Color) -> String:
	if color.s < MIN_SATURATION or color.v < MIN_BRIGHTNESS:
		return "other"
	var hue := color.h * 360.0
	for tone in TONES:
		var range_of: Array = TONES[tone]
		if (hue >= range_of[0] and hue <= range_of[1]) or hue - 360.0 >= range_of[0]:
			return tone
	return "other"


## The colour of the letters of a label: that of its theme with every
## modulate above it. Fading out does not change it.
static func drawn(label: Label) -> Color:
	var color := label.label_settings.font_color if label.label_settings != null else label.get_theme_color("font_color")
	color *= label.self_modulate
	var node: Node = label
	while node is CanvasItem:
		color *= (node as CanvasItem).modulate
		node = node.get_parent()
	color.a = 1.0
	return color


## The dot at a point of a capture: {color, tone, pixels: how many together
## have its same colour}. Empty if the point is out of the picture.
static func dot(image: Image, at: Vector2) -> Dictionary:
	var center := Vector2i(at.floor())
	var bounds := Rect2i(Vector2i.ZERO, image.get_size())
	if not bounds.has_point(center):
		return {}
	var color := image.get_pixelv(center)
	var reach := bounds.intersection(Rect2i(center, Vector2i.ONE).grow(DOT_REACH))
	var found := {center: true}
	var pending: Array[Vector2i] = [center]
	while not pending.is_empty():
		var p: Vector2i = pending.pop_back()
		for step: Vector2i in [Vector2i.LEFT, Vector2i.RIGHT, Vector2i.UP, Vector2i.DOWN]:
			var next := p + step
			if reach.has_point(next) and not found.has(next) and image.get_pixelv(next).is_equal_approx(color):
				found[next] = true
				pending.append(next)
	return {"color": color.to_html(false), "tone": of(color), "pixels": found.size()}


## Whether the dot of [param guid] joins no other of [param dots] (those of
## UnitDots, with where they are drawn in "at"): same colour and touching.
static func is_alone(guid: int, dots: Array) -> bool:
	var mine: Dictionary = dots.filter(func(d: Dictionary) -> bool: return d["guid"] == guid).front()
	return dots.all(func(d: Dictionary) -> bool:
		var reach := (UnitDots.PLAYER_RADIUS if d["player"] else UnitDots.RADIUS) \
			+ (UnitDots.PLAYER_RADIUS if mine["player"] else UnitDots.RADIUS) + 1.0
		return d["guid"] == guid or d["color"] != mine["color"] or d["at"].distance_to(mine["at"]) > reach)


## Whether a player could tell one dot from the other.
static func are_distinct(one: Dictionary, other: Dictionary) -> bool:
	if one["tone"] != other["tone"]:
		return true
	if one["tone"] == "other" and one["color"] != other["color"]:
		return true
	return maxf(one["pixels"], other["pixels"]) / maxf(1.0, minf(one["pixels"], other["pixels"])) >= SIZE_RATIO
