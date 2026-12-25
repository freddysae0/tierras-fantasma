class_name LootSparkle
extends Node2D
## Three little stars that twinkle over a body with loot (12). They are drawn
## after it and in its place among the others: whoever stands in front of the
## body covers them too. The dark outline is to be seen on snow as on mud.

const PLACES := [Vector2(-8, -7), Vector2(1, -18), Vector2(9, -5)]
const TWINKLE_SECONDS := 1.5
const ARM := 3  # pixels of the arms of a whole star
const OUTLINE := Color(0.16, 0.1, 0.05)
const GOLD := Color(1.0, 0.82, 0.25)
const CORE := Color(1.0, 0.98, 0.85)


func _init() -> void:
	name = "LootSparkle"
	material = DayNight.unlit()  # it also shines at night


func _process(_delta: float) -> void:
	queue_redraw()


## How big each star is at that moment, from 0 to ARM. They take turns: there
## is always a whole one.
func star_sizes(seconds: float) -> Array:
	return range(PLACES.size()).map(func(i: int) -> int:
		return roundi(ARM * sin(PI * fposmod(seconds / TWINKLE_SECONDS + float(i) / PLACES.size(), 1.0))))


func _draw() -> void:
	var sizes := star_sizes(Time.get_ticks_msec() / 1000.0)
	for i in sizes.size():
		var arm: int = sizes[i]
		if arm == 0:
			continue
		var rays := [Rect2(PLACES[i] - Vector2(arm, 0), Vector2(arm * 2 + 1, 1)), Rect2(PLACES[i] - Vector2(0, arm), Vector2(1, arm * 2 + 1))]
		if arm == ARM:
			rays.append(Rect2(PLACES[i] - Vector2.ONE, Vector2(3, 3)))
		for ray: Rect2 in rays:
			draw_rect(ray.grow(1), OUTLINE)
		for ray: Rect2 in rays:
			draw_rect(ray, GOLD)
		draw_rect(Rect2(PLACES[i], Vector2.ONE).grow(1 if arm == ARM else 0), CORE)
