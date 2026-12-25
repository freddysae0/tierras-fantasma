class_name BreachMap
extends Control
## The front as a drawing of a map: the land of the Seal, blue, against the one
## of the Veil, salmon. A Breach is a tear with an eye if it belongs to the
## Veil, and a sewn one with a seal if it belongs to the Seal. It is not to
## scale: it says who has each one, not where it is.

signal chosen(brecha_id: int)

const TAG_HEIGHT := 18.0
const TEAR := Vector2(36, 60)
const MARK := Vector2(78, 82)  # a tear and its name
const SMOOTH := 6  # pieces of curve between two points
const BORDER: PackedVector2Array = [Vector2(0.50, 0.22), Vector2(0.47, 0.38), Vector2(0.52, 0.56), Vector2(0.48, 0.78), Vector2(0.51, 1.0)]
const HILLS_SEAL: PackedVector2Array = [Vector2(0.06, 0.90), Vector2(0.11, 0.94), Vector2(0.36, 0.28), Vector2(0.42, 0.92)]
const HILLS_VEIL: PackedVector2Array = [Vector2(0.92, 0.32), Vector2(0.58, 0.90), Vector2(0.63, 0.94)]

var selected := 0:
	set(value):
		selected = value
		for mark in _marks.values():
			mark.queue_redraw()
var _marks := {}  # brecha_id -> Button


func _init() -> void:
	name = "BreachMap"
	clip_contents = true
	resized.connect(_place)


## Where [param count] tears go in the land of one side, from 0 to 1.
static func places(count: int) -> PackedVector2Array:
	if count == 1:
		return [Vector2(0.5, 0.55)]
	if count == 2:
		return [Vector2(0.3, 0.3), Vector2(0.7, 0.75)]
	var spots := PackedVector2Array()
	var rows := ceili(count / 2.0)
	for i in count:
		spots.append(Vector2(0.25 if i % 2 == 0 else 0.75, 0.16 + 0.8 * (i / 2 + 0.5) / rows))
	return spots


func show_breaches(breaches: Array) -> void:
	for mark: Button in _marks.values():
		mark.queue_free()
	_marks.clear()
	for b: Dictionary in breaches:
		var mark := Button.new()
		mark.name = "Breach%d" % b["brecha_id"]
		mark.focus_mode = Control.FOCUS_NONE
		mark.size = MARK
		mark.set_meta("owner", int(b["owner"]))
		for state in ["normal", "hover", "pressed", "disabled", "focus"]:
			mark.add_theme_stylebox_override(state, StyleBoxEmpty.new())
		mark.pressed.connect(func() -> void: chosen.emit(b["brecha_id"]))
		mark.draw.connect(_draw_mark.bind(mark, int(b["brecha_id"]), BattleWindow.brecha_name(b)))
		mark.mouse_entered.connect(mark.queue_redraw)
		mark.mouse_exited.connect(mark.queue_redraw)
		add_child(mark)
		_marks[int(b["brecha_id"])] = mark
	_place()


func _place() -> void:
	for faction in [GameData.FACTION_SEAL, GameData.FACTION_VEIL]:
		var side := _marks.values().filter(func(m: Button) -> bool: return m.get_meta("owner") == faction)
		var spots := places(side.size())
		var land := Rect2(0.0 if faction == GameData.FACTION_SEAL else size.x * 0.5, 0, size.x * 0.5, size.y)
		var small := minf(1.0, size.y * 0.8 / (ceilf(side.size() / 2.0) * MARK.y)) if side.size() > 2 else 1.0
		for i in side.size():
			side[i].scale = Vector2(small, small)
			var room := MARK * small
			side[i].position = (land.position + spots[i] * land.size - room / 2.0).clamp(Vector2(2, 2), size - room - Vector2(2, 2)).round()


func _draw() -> void:
	var ink := UiTheme.color("ink")
	var whole := Rect2(Vector2.ZERO, size)
	draw_rect(whole, UiTheme.color("portrait_sky"))
	var middle := _curve(BORDER)
	var veil := middle.duplicate()
	veil.append(Vector2(1.02, 1.0) * size)
	veil.append_array(_curve([Vector2(1.02, 0.12), Vector2(0.86, 0.06), Vector2(0.7, 0.12), Vector2(0.58, 0.10), Vector2(0.505, 0.20)]))
	var seal := middle.duplicate()
	seal.append(Vector2(-0.02, 1.0) * size)
	seal.append_array(_curve([Vector2(-0.02, 0.14), Vector2(0.14, 0.08), Vector2(0.29, 0.14), Vector2(0.42, 0.10), Vector2(0.495, 0.20)]))
	Ink.shape(self, seal, UiTheme.color("land_seal"))
	Ink.shape(self, veil, UiTheme.color("land_veil"))
	draw_polyline(middle, UiTheme.color("vellum"), 3.0, true)
	for i in range(0, middle.size() - 2, 4):
		draw_polyline(middle.slice(i, i + 3), ink, 3.0, true)
	for hills: Array in [[HILLS_SEAL, "land_seal"], [HILLS_VEIL, "land_veil"]]:
		for at: Vector2 in hills[0]:
			var foot := at * size
			Ink.shape(self, [foot + Vector2(-8, 0), foot + Vector2(0, -15), foot + Vector2(8, 0)], UiTheme.color(hills[1]).darkened(0.2))
	draw_style_box(Ink.style(Color.TRANSPARENT, 0, UiTheme.size("ink")), whole)


## A soft line through [param points] (from 0 to 1).
func _curve(points: PackedVector2Array) -> PackedVector2Array:
	var line := PackedVector2Array()
	for i in points.size() - 1:
		var before := points[maxi(i - 1, 0)]
		var after := points[mini(i + 2, points.size() - 1)]
		for step in SMOOTH:
			line.append(points[i].cubic_interpolate(points[i + 1], before, after, step / float(SMOOTH)) * size)
	line.append(points[points.size() - 1] * size)
	return line


func _draw_mark(mark: Button, brecha_id: int, text: String) -> void:
	var center := Vector2(MARK.x / 2.0, TEAR.y / 2.0 + 2.0)
	var is_selected := brecha_id == selected
	if is_selected:
		for i in 16:
			mark.draw_arc(center, 31.0, TAU * i / 16.0, TAU * (i + 0.6) / 16.0, 4, Color.WHITE, 3.0, true)
	var art := Ink.art("tear_open" if mark.get_meta("owner") == GameData.FACTION_VEIL else "tear_sewn")
	mark.set_meta("art", art)  # the canvas does not keep it alive
	var tear := TEAR * (1.08 if mark.is_hovered() else 1.0)
	mark.draw_texture_rect(art, Rect2(center - tear / 2.0, tear), false)
	var font := mark.get_theme_font("font")
	var letters := UiTheme.size("font_small")
	var words := UiKit.shortened(text, font, MARK.x - 12.0, letters)
	var width := font.get_string_size(words, HORIZONTAL_ALIGNMENT_LEFT, -1, letters).x + 12.0
	var tag := Rect2((MARK.x - width) / 2.0, MARK.y - TAG_HEIGHT, width, TAG_HEIGHT)
	Ink.box(mark, tag, UiTheme.color("gold" if is_selected else "vellum"), 6, 0.0)
	mark.draw_string(font, Vector2(tag.position.x + 6.0, tag.get_center().y + (font.get_ascent(letters) - font.get_descent(letters)) / 2.0),
		words, HORIZONTAL_ALIGNMENT_LEFT, -1, letters, UiTheme.color("ink"))
