extends GutTest
## Inventory and items (09, 10) against the simulated server: the client
## only asks; the slots change when the server answers.

const MockServer := preload("res://dev/mock_server.gd")
const TransportMock := preload("res://dev/transport_mock.gd")

var server: RefCounted
var world: Transport
var inv: InventoryState
var errors: Array = []


func before_each() -> void:
	errors = []
	server = MockServer.new()
	world = TransportMock.new(server)
	world.connect_to("127.0.0.1", 7401)
	world.poll()
	world.conn["account"] = "prueba"
	world.conn["state"] = Opcodes.STATE_AUTHENTICATED
	inv = InventoryState.new(world)
	inv.failed.connect(func(k: String) -> void: errors.append(k))
	world.send_fields(Opcodes.CMSG_PLAYER_LOGIN, {"guid": 1})
	world.poll()
	world.poll()  # item templates


func test_snapshot_and_templates_on_login() -> void:
	assert_eq(inv.item_at(0, 14)["item_id"], 101, "sword in the main hand")
	assert_eq(inv.item_at(0, 22)["count"], 5)
	assert_eq(inv.template(101)["name"], "Espada de hierro")
	assert_eq(inv.templates.size(), 5)
	assert_eq(inv.instance(inv.item_at(0, 14)["item_guid"])["max_durability"], 40, "instance data arrives too")
	assert_false(inv.is_broken(inv.item_at(0, 14)["item_guid"]))


func test_unknown_template_is_not_asked_again() -> void:
	inv.template(999)
	world.poll()
	assert_eq(inv.template(999), {}, "found = 0")
	var sent: int = world.packets_sent
	inv.template(999)
	assert_eq(world.packets_sent, sent)


func test_moving_to_an_empty_slot() -> void:
	inv.move(Vector2i(0, 22), Vector2i(0, 30))
	assert_true(inv.item_at(0, 30).is_empty(), "nothing changes until the server answers")
	world.poll()
	assert_eq(inv.item_at(0, 30)["item_id"], 103)
	assert_true(inv.item_at(0, 22).is_empty())


func test_equip_takes_off_and_wrong_slot() -> void:
	inv.use_slot(Vector2i(0, 21))  # leather chest -> chest slot 4
	world.poll()
	assert_eq(inv.item_at(0, 4)["item_id"], 102)
	inv.use_slot(Vector2i(0, 4))  # take it off
	world.poll()
	assert_true(inv.item_at(0, 4).is_empty())
	inv.move(Vector2i(0, 23), Vector2i(0, 0))  # ore on the head
	world.poll()
	assert_eq(errors, ["INV_WRONG_SLOT"])


## Takes note of what is asked (09, "Usar un objeto").
class Notebook extends Transport:
	var sent: Array = []
	func send(opcode: int, payload: PackedByteArray, _channel: int = CHANNEL_RELIABLE) -> void:
		sent.append([opcode, PacketCodec.read_fields(opcode, payload)])


func test_right_click_uses_what_cannot_be_worn() -> void:
	var note := Notebook.new()
	inv.world = note
	var ore := inv.item_at(0, 23)
	inv.use_slot(Vector2i(0, 23))
	assert_eq(note.sent.size(), 1)
	assert_eq(note.sent[0][0], Opcodes.CMSG_USE_ITEM)
	assert_eq(note.sent[0][1]["item_guid"], ore["item_guid"])
	assert_eq([note.sent[0][1]["container"], note.sent[0][1]["slot"]], [0, 23])


func test_why_an_item_could_not_be_used() -> void:
	var answer := func(result: int, reason: int) -> void:
		inv.dispatch(Opcodes.SMSG_USE_ITEM_RESULT, PacketCodec.write_fields(Opcodes.SMSG_USE_ITEM_RESULT,
			{"request_id": 1, "result": result, "reason": reason}))
	answer.call(Opcodes.UseItemResult.USE_ITEM_OK, 0)
	assert_eq(errors, [], "nothing to say")
	answer.call(Opcodes.UseItemResult.USE_ITEM_REQUIREMENTS, 0)
	answer.call(Opcodes.UseItemResult.USE_ITEM_CAST_FAILED, Opcodes.SpellFailReason.SPELL_FAILED_ON_COOLDOWN)
	assert_eq(errors, ["USE_ITEM_REQUIREMENTS", "SPELL_FAILED_ON_COOLDOWN"])
	for key in Opcodes.UseItemResult.keys():
		if key != "USE_ITEM_OK" and key != "USE_ITEM_CAST_FAILED":
			assert_ne(tr(key), key, "%s has a text" % key)


func test_split_and_stack() -> void:
	inv.split(Vector2i(0, 23), Vector2i(0, 31), 4)
	world.poll()
	assert_eq(inv.item_at(0, 23)["count"], 8)
	assert_eq(inv.item_at(0, 31)["count"], 4)
	inv.move(Vector2i(0, 31), Vector2i(0, 23))
	world.poll()
	assert_eq(inv.item_at(0, 23)["count"], 12)
	assert_true(inv.item_at(0, 31).is_empty())


func test_destroying_uncommon_needs_confirmation() -> void:
	assert_true(inv.needs_destroy_confirm(Vector2i(0, 21)))
	assert_false(inv.needs_destroy_confirm(Vector2i(0, 23)))
	inv.destroy(Vector2i(0, 21), false)
	world.poll()
	assert_eq(errors, ["INV_CONFIRM_REQUIRED"])
	inv.destroy(Vector2i(0, 21), true)
	world.poll()
	assert_true(inv.item_at(0, 21).is_empty())


func test_slot_keeps_the_icon_alive_until_cleared() -> void:
	var slot := InventorySlotView.new()
	add_child_autofree(slot)
	inv.templates[42] = {"found": 1, "icon_key": "icon.ore@iron", "name": "Iron", "armor": 0,
		"damage_max": 0, "stats": [], "required_level": 1, "description": ""}
	slot.show_item({"item_id": 42, "item_guid": 1}, inv)
	assert_true(ResourceLoader.has_cached("res://assets/icons/icon.ore@iron.png"))
	slot.show_item({}, inv)
	assert_true(slot._item.is_empty())
