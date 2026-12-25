extends GutTest
## The mailbox of the world (11): an NPC with the mailbox flag that stands on the
## object already drawn. Its name is seen, it is clicked and it opens the mail.

const WorldSession := preload("res://tests/support/world_session.gd")
const MAILBOX := 131
const GUID := 900

var session: RefCounted
var screen: Node


func before_each() -> void:
	session = WorldSession.new(self)
	screen = await session.start()
	for guid in screen.view.views.keys():
		if guid != 1:
			session.receive(Opcodes.SMSG_OBJECT_DESTROY, {"guid": guid})
	# The simulated server does not know this template: the test says it.
	Game.mock_server.overrides[Opcodes.CMSG_CREATURE_QUERY] = func(_f: Dictionary, _conn: Dictionary) -> Array: return []


func after_each() -> void:
	session.stop()


func _mailbox(away: float) -> EntityView:
	var f := WorldSession.creature(GUID, MAILBOX, screen.player.position.x + away, screen.player.position.y)
	f["type"] = Opcodes.ObjectType.OBJECT_NPC
	f["name"] = "Buzón"
	session.receive(Opcodes.SMSG_OBJECT_CREATE, f)
	session.receive(Opcodes.SMSG_CREATURE_QUERY_RESPONSE, {"entry": MAILBOX, "found": 1, "name": "Buzón", "subname": "",
		"creature_type": 1, "family": "", "rank": 0, "sprite_key": "npc/mailbox", "combat_radius": 0.35,
		"npc_flags": MailController.MAILBOX_FLAG, "disposition": Opcodes.CreatureDisposition.CREATURE_PASSIVE})
	return screen.view.views[GUID]


func test_a_click_on_any_part_of_it_opens_the_mail() -> void:
	var box := _mailbox(2.0)
	for height: float in [0.2, 0.9, 1.5]:  # the post, the box and its roof
		screen.hud.extras.mail_window.visible = false
		screen._right_click(box.tile_position() - Vector2(0, height))
		Game.world.poll()
		assert_true(screen.hud.extras.mail_window.visible, "%s tiles up" % height)
	assert_eq(screen.systems.mail.mailbox_guid, GUID)


func test_from_afar_it_says_so() -> void:
	var box := _mailbox(3.5)
	screen._right_click(box.tile_position() - Vector2(0, 0.9))
	Game.world.poll()
	assert_false(screen.hud.extras.mail_window.visible)
	assert_true(screen.hud.errors.get_children().any(func(l: Label) -> bool: return l.text == "MAIL_TOO_FAR"))


func test_only_its_name_is_drawn() -> void:
	var box := _mailbox(2.0)
	for i in 5:
		await get_tree().process_frame
	assert_false(box.needs_art())
	assert_false(box._preview.is_visible_in_tree(), "the object of the map is its drawing")
	assert_false(box.has_face(), "nothing that a name could cover")
	assert_true(box._name_label.is_visible_in_tree())
	assert_eq(box._name_label.text, "Buzón")
	assert_eq(box.relation, UnitRelation.Kind.ALLY)


func test_the_notice_goes_away_when_the_letters_are_read() -> void:
	var note: Label = screen.hud.extras._mail_note
	session.receive(Opcodes.SMSG_NEW_MAIL, {"unread": 2})
	assert_true(note.is_visible_in_tree())
	assert_eq(note.text, tr("MAIL_UNREAD").format({"n": 2}))
	_mailbox(1.0)
	screen.systems.mail.open(GUID)
	Game.world.poll()
	assert_false(note.visible)
	session.receive(Opcodes.SMSG_NEW_MAIL, {"unread": 1})
	assert_true(note.visible, "another one has arrived")
