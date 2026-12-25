class_name RealmCard
extends BaseButton
## A realm to choose: its island at the left, with more houses the more people
## live there, asleep if the realm is closed; its name and how it is, at the right.

const SIZE := Vector2(600, 92)
const VIEW := Rect2(6, 6, 190, 76)
const DROP := 5.0
const CORNER := 14.0
const STATUS_COLORS := {Opcodes.RealmStatus.REALM_ONLINE: "success", Opcodes.RealmStatus.REALM_OFFLINE: "text_disabled",
	Opcodes.RealmStatus.REALM_FULL: "error", Opcodes.RealmStatus.REALM_RECOMMENDED: "success"}
const HOUSES := {Opcodes.RealmPopulation.POPULATION_LOW: 1, Opcodes.RealmPopulation.POPULATION_MEDIUM: 2,
	Opcodes.RealmPopulation.POPULATION_HIGH: 3, Opcodes.RealmPopulation.POPULATION_FULL: 4}

var whale := WhaleIsland.new()
var _view := Control.new()
var _places := {}  # label -> where it goes
var _recommended: bool


func _init(realm: Dictionary, on_pressed: Callable) -> void:
	name = "Realm%d" % realm["id"]
	theme = UiTheme.paper()
	focus_mode = Control.FOCUS_NONE
	mouse_filter = Control.MOUSE_FILTER_PASS  # the wheel moves the list
	custom_minimum_size = SIZE
	disabled = realm["status"] == Opcodes.RealmStatus.REALM_OFFLINE
	_recommended = realm["status"] == Opcodes.RealmStatus.REALM_RECOMMENDED
	pressed.connect(on_pressed)
	_view.position = VIEW.position
	_view.size = VIEW.size
	_view.clip_children = CanvasItem.CLIP_CHILDREN_AND_DRAW
	_view.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_view.draw.connect(func() -> void:
		_view.draw_style_box(Ink.style(UiTheme.color("dusk_high" if disabled else "dusk_edge"), CORNER - 5.0), Rect2(Vector2.ZERO, VIEW.size)))
	add_child(_view)
	whale.scale = Vector2(0.46, 0.46)
	whale.position = Vector2(108, 62)
	whale.asleep = disabled
	whale.houses = HOUSES.get(int(realm["population"]), 1)
	_view.add_child(whale)
	var sea := Panel.new()
	sea.add_theme_stylebox_override("panel", Ink.style(UiTheme.color("sea_middle" if disabled else "sea_near"), 0.0))
	sea.position = Vector2(0, 62)
	sea.size = Vector2(VIEW.size.x, 30)
	sea.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_view.add_child(sea)

	var title := _text(realm["name"], Rect2(212, 8, 260, 30), "Title")
	UiTheme.style_title(title)
	title.add_theme_font_size_override("font_size", UiTheme.size("font_race"))
	var status := _text(tr("REALM_STATUS_%s" % Opcodes.RealmStatus.find_key(realm["status"])), Rect2(212, 38, 200, 18), "Status")
	UiKit.color_text(status, UiTheme.on_paper(STATUS_COLORS.get(int(realm["status"]), "text")))
	if realm["status"] != Opcodes.RealmStatus.REALM_FULL:  # or it would say it twice
		_text(tr("REALM_%s" % Opcodes.RealmPopulation.find_key(realm["population"])), Rect2(212, 56, 200, 18), "Population")
	var mine := _text(_characters(int(realm["characters"])), Rect2(400, 38, 184, 18), "Mine")
	mine.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	for change in [mouse_entered, mouse_exited, button_down, button_up]:
		change.connect(_show_state)


## Until it has its font, a label can be wider than its place.
func _ready() -> void:
	for line: Label in _places:
		line.position = _places[line].position
		line.size = _places[line].size


func _characters(count: int) -> String:
	if count == 0:
		return tr("REALM_CHARACTERS_NONE")
	return tr("REALM_CHARACTERS_ONE") if count == 1 else tr("REALM_CHARACTERS").format({"n": count})


func _text(words: String, rect: Rect2, node_name: String) -> Label:
	var line := UiKit.dynamic_label(node_name)
	line.text = words
	_places[line] = rect
	add_child(line)
	return line


func _show_state() -> void:
	if is_hovered() and not disabled and not button_pressed:
		whale.spout()
	queue_redraw()


func _draw() -> void:
	var card := Rect2(0, 0, SIZE.x, SIZE.y - DROP)
	var bright := is_hovered() and not disabled
	draw_style_box(Ink.style(UiTheme.color("ink"), CORNER), Rect2(card.position + Vector2(0, DROP), card.size))
	draw_style_box(Ink.style(UiTheme.color("paper_slot" if disabled else "paper_field" if bright else "vellum"), CORNER, 3), card)
	if bright or _recommended:
		draw_style_box(Ink.style(UiTheme.color("ink"), CORNER), card)
		draw_style_box(Ink.style(UiTheme.color("gold"), CORNER - 2.0), card.grow(-2.5))
		draw_style_box(Ink.style(UiTheme.color("paper_field" if bright else "vellum"), CORNER - 5.0), card.grow(-6.0))
	draw_style_box(Ink.style(UiTheme.color("ink"), CORNER - 3.0), VIEW.grow(2.0))
