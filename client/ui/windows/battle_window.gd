class_name BattleWindow
extends GameWindow
## Breach window (B): an open book. On the left page, the front: who has each
## Breach. On the right one, the chosen Breach, how many of ours will go and
## the two big buttons, as the server allows (R6-R7). The bell of the countdown
## is the marker between the pages.

const PAGE := 340.0
const SPINE := 54.0
const COVER := 9.0  # what is seen of the covers around the pages
const PILL := Vector2(52, 20)
const REASONS := {Opcodes.BattleSide.BATTLE_SIDE_ATTACK: "BATTLE_ONLY_ATTACK_ENEMY", Opcodes.BattleSide.BATTLE_SIDE_DEFENSE: "BATTLE_ONLY_DEFEND_OWN"}

var controller: BattleController
var _map := BreachMap.new()
var _phase := UiKit.label("", "Phase")
var _breach := UiKit.dynamic_label("BreachName")
var _owner := UiKit.dynamic_label("Owner")
var _grace := UiKit.dynamic_label("Grace")
var _promise := UiKit.label("", "Promise")
var _estimate := UiKit.dynamic_label("Estimate")
var _crowd := CrowdView.new()
var _tear := TextureRect.new()
var _attack: BigButton
var _defend: BigButton
var _cancel: Button
var _status := UiKit.label("", "Status")
var _spine := Control.new()
var _bell := BellView.new()
var _countdown := ""


func _init() -> void:
	super("BATTLE_TITLE", Vector2(PAGE * 2 + SPINE + 48, 380))
	name = "BattleWindow"
	var cover := UiTheme.paper_style()
	cover.bg_color = UiTheme.color("paper_title")
	cover.content_margin_left = 24
	cover.content_margin_right = 24
	cover.content_margin_top = 18
	cover.content_margin_bottom = 20
	add_theme_stylebox_override("panel", cover)


func setup(battle: BattleController) -> void:
	controller = battle
	controller.state_changed.connect(_rebuild)
	controller.choice_result.connect(func(key: String, is_error: bool) -> void: UiKit.show_status(_status, key, is_error))


func _ready() -> void:
	super()
	UiTheme.style_title(_breach)
	_breach.custom_minimum_size.x = PAGE - SealButton.RADIUS * 2 - _bar.get_theme_constant("separation")
	_breach.mouse_filter = Control.MOUSE_FILTER_PASS
	_bar.add_child(_breach)
	_bar.move_child(_breach, 1)
	var pages := UiKit.hbox(int(SPINE))
	body.add_child(pages)
	pages.add_child(_front_page())
	pages.add_child(_breach_page())
	_build_spine()
	_map.chosen.connect(_select)


func _front_page() -> Control:
	var page := UiKit.vbox(6)
	page.custom_minimum_size.x = PAGE
	UiKit.color_text(_phase, UiTheme.on_paper("text_dim"))
	page.add_child(_phase)
	_map.custom_minimum_size = Vector2(PAGE, 196)
	page.add_child(_map)
	var duel := TextureRect.new()  # the two armies, as the monks drew them
	duel.texture = Ink.art("duel")
	duel.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	duel.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	duel.custom_minimum_size = Vector2(0, 74)
	page.add_child(duel)
	return page


func _breach_page() -> Control:
	var page := UiKit.vbox(6)
	page.custom_minimum_size.x = PAGE
	var top := UiKit.hbox(8)
	var words := UiKit.vbox(6)
	words.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	var chips := UiKit.hbox()
	for chip: Label in [_owner, _grace]:
		UiKit.color_text(chip, UiTheme.color("ink"))
		chips.add_child(chip)
	words.add_child(chips)
	_promise.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_promise.custom_minimum_size.y = 52  # the page does not jump from one to the other
	UiKit.color_text(_promise, UiTheme.on_paper("text_dim"))
	words.add_child(_promise)
	top.add_child(words)
	_tear.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	_tear.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	_tear.custom_minimum_size = Vector2(60, 84)
	top.add_child(_tear)
	page.add_child(top)
	page.add_child(_estimate)
	page.add_child(_crowd)
	var orders := UiKit.hbox(10)
	_attack = BigButton.new("BATTLE_ATTACK_CALL", "seal_wax", _choose.bind(Opcodes.BattleSide.BATTLE_SIDE_ATTACK), "Attack").as_choice()
	_defend = BigButton.new("BATTLE_DEFEND_CALL", "power_mana", _choose.bind(Opcodes.BattleSide.BATTLE_SIDE_DEFENSE), "Defend").as_choice()
	for order in [_attack, _defend]:
		order.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		order.custom_minimum_size.y = 44
		orders.add_child(order)
	page.add_child(orders)
	var foot := UiKit.hbox()
	_status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_status.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_status.custom_minimum_size.y = 36
	foot.add_child(_status)
	_cancel = UiKit.button("BATTLE_CANCEL", func() -> void: controller.cancel(), "Cancel")
	_cancel.size_flags_vertical = Control.SIZE_SHRINK_BEGIN
	foot.add_child(_cancel)
	page.add_child(foot)
	return page


## The bell and its countdown, over the fold of the book.
func _build_spine() -> void:
	_spine.name = "Spine"
	_spine.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_spine)
	_bell.size = Vector2(58, 60)
	_spine.add_child(_bell)
	var pill := Control.new()
	pill.size = PILL
	pill.mouse_filter = Control.MOUSE_FILTER_IGNORE
	pill.draw.connect(func() -> void:
		Ink.box(pill, Rect2(Vector2.ZERO, PILL), UiTheme.color("ink"), PILL.y / 2.0, 0.0)
		Ink.text(pill, pill.get_theme_default_font(), PILL / 2.0, _countdown, UiTheme.size("font"), UiTheme.color("gold")))
	pill.name = "Countdown"
	_spine.add_child(pill)
	_spine.resized.connect(func() -> void:
		_bell.position = Vector2((_spine.size.x - _bell.size.x) / 2.0, -14)
		pill.position = Vector2((_spine.size.x - PILL.x) / 2.0, 48))


func _on_open() -> void:
	controller.refresh()


func _process(_delta: float) -> void:
	if not visible or controller == null or controller.state.is_empty():
		return
	var left := controller.seconds_left()
	var text := BattleController.format_countdown(left)
	if text != _countdown:
		_countdown = text
		_bell.mood = BellView.mood_for(left, controller.is_ringing())
		_spine.get_node("Countdown").queue_redraw()


## The two pages, over the covers.
func _draw() -> void:
	var half := size.x / 2.0
	for right in [false, true]:
		var page := Rect2(COVER + 3.0 if not right else half + 1.0, COVER, half - COVER - 4.0, size.y - COVER * 2.0)
		draw_style_box(Ink.style(UiTheme.color("vellum"), UiTheme.size("radius")), page)
		draw_rect(Rect2(half + 1.0 if right else half - 17.0, page.position.y + 2.0, 16.0, page.size.y - 4.0), UiTheme.color("vellum_dark"))
		draw_style_box(Ink.style(Color.TRANSPARENT, UiTheme.size("radius"), UiTheme.size("ink")), page)


## Name of a Breach: "Brecha <id>" until the region names of the world
## (17, 22) reach the client.
static func brecha_name(b: Dictionary) -> String:
	return TranslationServer.translate("BATTLE_BRECHA").format({"id": b["brecha_id"], "region": b.get("region_id", 0)})


static func _my_faction() -> int:
	return GameData.faction_of(int(Game.session.get("character", {}).get("race_id", 1)))


## What there is to win or to lose: a Breach of the Seal is sewn and its land
## is safer; one of the Veil is open and makes its people stronger.
static func promise_key(owner_faction: int, my_faction: int) -> String:
	var side := "SEAL" if my_faction == GameData.FACTION_SEAL else "VEIL"
	return "BATTLE_%s_%s" % ["KEEP" if owner_faction == my_faction else "WIN", side]


func _rebuild() -> void:
	var s := controller.state
	_phase.text = "BATTLE_PICK_ONE" if controller.is_open() else "BATTLE_STATUS_%s" % Opcodes.BattleStatus.find_key(s["status"])
	_map.show_breaches(s["brechas"])
	if _selected().is_empty():
		_map.selected = _first_choice()
	_show_selected()


func _selected() -> Dictionary:
	for b: Dictionary in controller.state.get("brechas", []):
		if b["brecha_id"] == _map.selected:
			return b
	return {}


## The one we have chosen, or the first one we can go to.
func _first_choice() -> int:
	if controller.has_choice():
		return controller.state["choice_brecha_id"]
	var breaches: Array = controller.state["brechas"]
	for b: Dictionary in breaches:
		if b["can_attack"] == 1 or b["can_defend"] == 1:
			return b["brecha_id"]
	return breaches[0]["brecha_id"] if not breaches.is_empty() else 0


func _select(brecha_id: int) -> void:
	_map.selected = brecha_id
	UiKit.show_status(_status, "", false)
	_show_selected()


func _choose(side: int) -> void:
	controller.choose(_map.selected, side)
	_show_selected()  # the button waits for the answer of the server


func _show_selected() -> void:
	var b := _selected()
	for part: CanvasItem in [_owner, _estimate, _crowd, _tear, _attack, _defend]:
		part.visible = not b.is_empty()
	_grace.visible = not b.is_empty() and b["in_grace"] == 1
	_cancel.visible = controller.is_open() and controller.has_choice()
	if b.is_empty():
		_breach.text = ""
		_promise.text = "BATTLE_NO_FRONT"
		return
	var mine := _my_faction()
	_breach.text = brecha_name(b)
	_owner.text = tr("BATTLE_OWNED_BY_%s" % ("SEAL" if b["owner"] == GameData.FACTION_SEAL else "VEIL"))
	_owner.add_theme_stylebox_override("normal", _chip("land_seal" if b["owner"] == GameData.FACTION_SEAL else "land_veil"))
	_grace.text = _sentence(tr("BATTLE_IN_GRACE"))
	_grace.add_theme_stylebox_override("normal", _chip("vellum_dark"))
	_promise.text = promise_key(b["owner"], mine)
	_tear.texture = Ink.art("tear_open" if b["owner"] == GameData.FACTION_VEIL else "tear_sewn")
	_estimate.text = _sentence(tr(Opcodes.BattleEstimate.find_key(b["own_estimate"])))
	_crowd.show_crowd(b["own_estimate"], mine)
	_set_order(_attack, b, Opcodes.BattleSide.BATTLE_SIDE_ATTACK, b["can_attack"] == 1)
	_set_order(_defend, b, Opcodes.BattleSide.BATTLE_SIDE_DEFENSE, b["can_defend"] == 1)


func _set_order(order: BigButton, b: Dictionary, side: int, allowed: bool) -> void:
	order.disabled = not controller.is_open() or not allowed
	order.set_pressed_no_signal(controller.state["choice_brecha_id"] == b["brecha_id"] and controller.state["choice_side"] == side)
	order.tooltip_text = "" if allowed else REASONS[side]


static func _chip(token: String) -> StyleBoxFlat:
	var s: StyleBoxFlat = Ink.style(UiTheme.color(token), 6, UiTheme.size("ink")).duplicate()
	s.content_margin_left = 8
	s.content_margin_right = 8
	return s


## With its first letter in capitals.
static func _sentence(text: String) -> String:
	return text.left(1).to_upper() + text.substr(1)
