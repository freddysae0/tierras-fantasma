class_name QuestSign
extends Node2D
## The sign of a quest giver, floating over its name and big enough to be seen
## from far away: a picture of its own for each thing it has for us.

const PICTURES := {"!gold": "fx.quest_mark@available", "?gold": "fx.quest_mark@deliver", "?text_dim": "fx.quest_mark@progress", "!text_dim": "fx.quest_mark@available"}
const PICTURE_SECONDS := 0.5  # each of its two
const NOT_YET := Color(0.7, 0.7, 0.72)

var marker: Array = []
## Gives the height, in pixels, of the top of the name, wherever it is now.
var _name_top: Callable


## Puts, changes or takes away the sign of [param owner_view]; returns the one
## it has now, or null.
static func update(current: QuestSign, owner_view: Node2D, new_marker: Array, name_top: Callable) -> QuestSign:
	if new_marker.is_empty():
		if current != null:
			current.queue_free()
		return null
	if current == null:
		current = QuestSign.new()
		current.z_index = 50  # with the names, over every body
		current._name_top = name_top
		current.material = DayNight.unlit()  # seen from far away by night too
		owner_view.add_child(current)
	current.marker = new_marker
	return current


func _process(_delta: float) -> void:
	queue_redraw()


func _draw() -> void:
	var pictures := FxSprite.frames_of(PICTURES[marker[0] + marker[1]])
	var bottom: float = _name_top.call()
	if pictures.is_empty():
		var font: Font = UiTheme.title_font() if UiTheme.title_font() != null else ThemeDB.fallback_font
		draw_string(font, Vector2(-6, bottom), marker[0], HORIZONTAL_ALIGNMENT_CENTER, 12, UiTheme.size("font_title"), UiTheme.color(marker[1]))
		return
	var picture: Texture2D = pictures[int(Time.get_ticks_msec() / 1000.0 / PICTURE_SECONDS) % pictures.size()]
	draw_texture(picture, Vector2(-picture.get_width() / 2.0, bottom - picture.get_height()).round(),
		Color.WHITE if marker[1] == "gold" else NOT_YET)
