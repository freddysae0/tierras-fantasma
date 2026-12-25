class_name BossFrame
extends PanelContainer
## The boss we fight (08, SMSG_ENCOUNTER), at the top, by the minimap: name,
## phase and time, a big health bar and what it is casting.

const WIDTH := 270
const BAR := Vector2(WIDTH - 10, 16)

var encounter: EncounterController
var units: UnitState
var creatures: CreatureCache
var _name := UiKit.dynamic_label("BossName")
var _phase := UiKit.dynamic_label("Phase")
var _bar := Control.new()
var _health := UiKit.dynamic_label("Health")
var _cast := UnitCastBar.new(BAR.x)
var _cast_room := Control.new()


func _init() -> void:
	name = "BossFrame"
	visible = false
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_theme_stylebox_override("panel", UiTheme.window_style())
	var box := UiKit.vbox(2)
	add_child(box)
	var top := UiKit.hbox()
	_name.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_name.modulate = UiTheme.color("relation_hostile")
	_phase.modulate = UiTheme.color("text_dim")
	top.add_child(_name)
	top.add_child(_phase)
	box.add_child(top)
	_bar.custom_minimum_size = BAR
	_bar.draw.connect(_draw_health)
	_health.size = BAR
	_health.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_bar.add_child(_health)
	box.add_child(_bar)
	_cast_room.custom_minimum_size = Vector2(BAR.x, 14)  # always there: the frame does not jump
	_cast_room.add_child(_cast)
	box.add_child(_cast_room)


func setup(controller: EncounterController, unit_state: UnitState, spells: SpellState, cache: CreatureCache) -> void:
	encounter = controller
	units = unit_state
	creatures = cache
	controller.changed.connect(func() -> void:
		visible = not controller.fight.is_empty()
		_cast.follow(spells, controller.fight.get("boss_guid", 0))
		_show())


func boss_name() -> String:
	var u := units.unit(encounter.fight.get("boss_guid", 0))
	var t := creatures.get_template(encounter.fight.get("template_id", 0))
	return t.get("name", u.get("name", ""))


func _process(_delta: float) -> void:
	if visible:
		_show()


func _show() -> void:
	if encounter.fight.is_empty():
		return
	var phase: int = encounter.fight["phase"]
	var clock := "%d:%02d" % [encounter.seconds() / 60, encounter.seconds() % 60]
	_phase.text = ("%s · " % tr("BOSS_PHASE").format({"n": phase}) if phase > 0 else "") + clock
	_name.text = UiKit.shortened(boss_name(), get_theme_default_font(), BAR.x - 110)
	_health.text = "%d %%" % ceili(health_ratio() * 100.0)
	_cast.refresh()
	_bar.queue_redraw()


## 0 to 1; whole until its health is known.
func health_ratio() -> float:
	var u := units.unit(encounter.fight.get("boss_guid", 0))
	return clampf(float(u["health"]) / u["health_max"], 0.0, 1.0) if not u.is_empty() else 1.0


func _draw_health() -> void:
	_bar.draw_rect(Rect2(Vector2.ZERO, BAR), UiTheme.color("health_bg"))
	_bar.draw_rect(Rect2(Vector2.ZERO, Vector2(BAR.x * health_ratio(), BAR.y)), UiTheme.color("boss_health"))
	_bar.draw_rect(Rect2(Vector2.ZERO, BAR), UiTheme.color("panel_border_light"), false, 1.0)
