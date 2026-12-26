class_name MapMarks
extends RefCounted
## What the minimap and the big map mark besides the units: where to go for our
## quests, who gives or receives one, and the places we know (17). Each kind
## has its own shape, so none depends on its colour alone.

const ICON_SIZE := 16.0

var view: WorldView
var quests: QuestController
var places: PlacesState
static var _icons := {}  # icon key -> Texture2D


## Quest givers in sight with something for us:
## [{tiles, sign ("!" or "?"), color, urgent}], the urgent ones at the end.
func givers() -> Array[Dictionary]:
	var list: Array[Dictionary] = []
	if view == null or quests == null:
		return list
	for guid in quests.giver_status:
		var marker := QuestController.marker(quests.giver_status[guid])
		if marker.is_empty() or not view.views.has(guid):
			continue
		var mark := {"guid": guid, "tiles": (view.views[guid] as EntityView).tile_position(), "sign": marker[0], "color": UiTheme.color(marker[1]), "urgent": marker[1] == "gold"}
		if mark["urgent"]:
			list.append(mark)
		else:
			list.push_front(mark)
	return list


## Where to go for our quests on this map (QuestController.places_to_go).
func goals() -> Array[Dictionary]:
	return quests.places_to_go(view.map_id) if view != null and quests != null else ([] as Array[Dictionary])


## The nearest goal to a point, or {}. The distance is to the edge of its area.
func nearest_goal(from: Vector2) -> Dictionary:
	var best := {}
	var best_distance := INF
	for goal in goals():
		var distance := maxf(0.0, from.distance_to(goal["at"]) - goal["radius"])
		if distance < best_distance:
			best = goal
			best_distance = distance
	return best


## The place where a goal is done: an outlined area with its sign in the middle.
static func draw_goal(canvas: CanvasItem, at: Vector2, radius: float, turn_in: bool) -> void:
	var color := UiTheme.color("gold")
	if radius > 3.0:
		canvas.draw_circle(at, radius, Color(color, 0.18))
		canvas.draw_arc(at, radius, 0.0, TAU, 32, UiTheme.color("window"), 3.0)
		canvas.draw_arc(at, radius, 0.0, TAU, 32, color, 1.0)
	if turn_in:
		draw_sign(canvas, at, "?", color)
	else:
		draw_cross(canvas, at, color)


## The sign of a quest giver, readable over any ground.
static func draw_sign(canvas: CanvasItem, at: Vector2, sign_text: String, color: Color) -> void:
	canvas.draw_circle(at, 6.0, UiTheme.color("window"))
	var font: Font = UiTheme.title_font() if UiTheme.title_font() != null else ThemeDB.fallback_font
	canvas.draw_string(font, (at + Vector2(-6, 5)).round(), sign_text, HORIZONTAL_ALIGNMENT_CENTER, 12, UiTheme.size("font_title"), color)


## An objective: a target, four strokes around a dot.
static func draw_cross(canvas: CanvasItem, at: Vector2, color: Color) -> void:
	at = at.round()
	var parts := [Rect2(at + Vector2(-1, -5), Vector2(2, 3)), Rect2(at + Vector2(-1, 2), Vector2(2, 3)),
		Rect2(at + Vector2(-5, -1), Vector2(3, 2)), Rect2(at + Vector2(2, -1), Vector2(3, 2)), Rect2(at - Vector2.ONE, Vector2(2, 2))]
	for part in parts:
		canvas.draw_rect(part.grow(1), UiTheme.color("window"))
	for part in parts:
		canvas.draw_rect(part, color)


## An arrow whose tip is at [param tip], pointing along [param out].
static func draw_arrow(canvas: CanvasItem, tip: Vector2, out: Vector2, color: Color) -> void:
	var side := out.orthogonal() * 5.0
	var arrow := PackedVector2Array([tip, tip - out * 7.0 + side, tip - out * 7.0 - side])
	canvas.draw_polyline(arrow + PackedVector2Array([arrow[0], arrow[1]]), UiTheme.color("window"), 3.0)
	canvas.draw_colored_polygon(arrow, color)


## A place of the world by its kind (PlacesState.Kind).
static func draw_place(canvas: CanvasItem, at: Vector2, kind: int) -> void:
	at = at.round()
	var dark := UiTheme.color("window")
	var light := UiTheme.color("text")
	match kind:
		PlacesState.Kind.CAPITAL:
			_draw_icon(canvas, at, "icon.map_marker@city", ICON_SIZE)
		PlacesState.Kind.TOWN, PlacesState.Kind.HAMLET:
			_draw_house(canvas, at, 5.0 if kind == PlacesState.Kind.TOWN else 3.5)
		PlacesState.Kind.GRAVEYARD:
			for part: Rect2 in [Rect2(at + Vector2(-1, -5), Vector2(3, 11)), Rect2(at + Vector2(-4, -2), Vector2(9, 3))]:
				canvas.draw_rect(part.grow(1), dark)
			for part: Rect2 in [Rect2(at + Vector2(-1, -5), Vector2(3, 11)), Rect2(at + Vector2(-4, -2), Vector2(9, 3))]:
				canvas.draw_rect(part, light)
		PlacesState.Kind.BREACH:
			_draw_icon(canvas, at, "icon.map_marker@breach_veil", ICON_SIZE)
		PlacesState.Kind.CAMP:
			_draw_shape(canvas, PackedVector2Array([at + Vector2(0, -5), at + Vector2(6, 5), at + Vector2(-6, 5)]), UiTheme.color("neutral"))
			canvas.draw_line(at + Vector2(0, -1), at + Vector2(0, 5), dark, 2.0)
		PlacesState.Kind.DUNGEON:  # a gate
			_draw_shape(canvas, PackedVector2Array([at + Vector2(-6, 6), at + Vector2(-6, -2), at + Vector2(-3, -6), at + Vector2(3, -6), at + Vector2(6, -2), at + Vector2(6, 6)]), light)
			canvas.draw_rect(Rect2(at + Vector2(-3, -2), Vector2(6, 8)), dark)
		PlacesState.Kind.PORT:  # an anchor
			for wide: float in [4.0, 2.0]:
				var color := dark if wide > 2.0 else light
				canvas.draw_line(at + Vector2(0, -4), at + Vector2(0, 6), color, wide)
				canvas.draw_line(at + Vector2(-3, -2), at + Vector2(3, -2), color, wide)
				canvas.draw_arc(at + Vector2(0, 1), 5.0, 0.15 * PI, 0.85 * PI, 10, color, wide)
				canvas.draw_arc(at + Vector2(0, -6), 2.0, 0.0, TAU, 10, color, wide * 0.75)
		_:  # a landmark, or something newer than this client
			_draw_shape(canvas, PackedVector2Array([at + Vector2(0, -5), at + Vector2(5, 0), at + Vector2(0, 5), at + Vector2(-5, 0)]), light)


static func _draw_house(canvas: CanvasItem, at: Vector2, size: float) -> void:
	_draw_shape(canvas, PackedVector2Array([at + Vector2(-size, size), at + Vector2(-size, 0), at + Vector2(0, -size), at + Vector2(size, 0), at + Vector2(size, size)]), UiTheme.color("text"))
	canvas.draw_rect(Rect2(at + Vector2(-1, size - 4), Vector2(2, 4)), UiTheme.color("window"))


static func _draw_shape(canvas: CanvasItem, points: PackedVector2Array, color: Color) -> void:
	canvas.draw_colored_polygon(points, color)
	canvas.draw_polyline(points + PackedVector2Array([points[0]]), UiTheme.color("window"), 1.5)


static func _draw_icon(canvas: CanvasItem, at: Vector2, icon_key: String, wide: float) -> void:
	if not _icons.has(icon_key):
		_icons[icon_key] = null
		IconStore.give(icon_key, func(icon: Texture2D) -> void: _icons[icon_key] = icon)
	var icon: Texture2D = _icons[icon_key]
	if icon != null:
		canvas.draw_texture_rect(icon, Rect2(at - Vector2.ONE * wide / 2.0, Vector2.ONE * wide), false)


## Leaving the world: the next one asks for its icons again.
static func forget_icons() -> void:
	_icons.clear()
