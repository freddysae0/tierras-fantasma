class_name GossipWindow
extends GameWindow
## What an NPC says and the options it offers (08, gossip menu).

var gossip: GossipController
var _text := UiKit.dynamic_label("Text")
var _options := UiKit.vbox(2)


func _init() -> void:
	super("GOSSIP_TITLE", Vector2(260, 120))
	name = "GossipWindow"


func setup(controller: GossipController) -> void:
	gossip = controller
	controller.menu_opened.connect(_show)
	controller.menu_closed.connect(func() -> void: visible = false)


func _ready() -> void:
	super()
	_text.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_text.custom_minimum_size = Vector2(240, 0)
	body.add_child(_text)
	body.add_child(_options)


func _show(menu: Dictionary) -> void:
	open()
	_text.text = tr(menu["text_key"])
	for child in _options.get_children():
		child.queue_free()
	for option in menu["options"]:
		var b := UiKit.dynamic_button(tr(option["text_key"]), gossip.select.bind(option["index"]))
		b.alignment = HORIZONTAL_ALIGNMENT_LEFT
		_options.add_child(b)
