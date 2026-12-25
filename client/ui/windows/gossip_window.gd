class_name GossipWindow
extends GameWindow
## What an NPC says and the options it offers (08, gossip menu).

## We go away without choosing anything.
signal left

var gossip: GossipController
var _chosen := false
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
	visibility_changed.connect(func() -> void:
		if not visible and not _chosen:
			left.emit())


func _show(menu: Dictionary) -> void:
	_chosen = false
	open()
	_text.text = text_of(menu["text_key"])
	for child in _options.get_children():
		child.queue_free()
	for option in menu["options"]:
		var b := UiKit.dynamic_button(text_of(option["text_key"]), _choose.bind(option["index"]))
		b.alignment = HORIZONTAL_ALIGNMENT_LEFT
		_options.add_child(b)


## The window of the option (vendor, trainer…) takes the place of this one; if
## the server answers with another menu, it opens again.
func _choose(index: int) -> void:
	_chosen = true
	close()
	gossip.select(index)


## Text of a server key: "gossip.option.vendor" is GOSSIP_OPTION_VENDOR in our texts.
static func text_of(server_key: String) -> String:
	return TranslationServer.translate(server_key.to_upper().replace(".", "_"))
