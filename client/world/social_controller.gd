class_name SocialController
extends RefCounted
## Friends, ignored players and our group (15). The server keeps the lists and
## the group; the client asks by name or guid and shows what it answers.

signal friends_changed
signal group_changed
signal invited(inviter_name: String, expires_in_s: int)
signal message(text: String, color_token: String)

const MAX_GROUP := 5

var world: Transport
var my_guid := 0
var friends: Array = []
var ignores: Array = []
var group := {}  # SMSG_GROUP_LIST; {} without a group
var _dispatcher := PacketDispatcher.new()


func _init(world_connection: Transport, own_guid: int) -> void:
	world = world_connection
	my_guid = own_guid
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.register(Opcodes.SMSG_FRIEND_LIST, func(f: Dictionary) -> void:
		friends = f["friends"]
		ignores = f["ignores"]
		friends_changed.emit())
	_dispatcher.register(Opcodes.SMSG_FRIEND_STATUS, _on_friend_status)
	_dispatcher.register(Opcodes.SMSG_GROUP_INVITE, func(f: Dictionary) -> void: invited.emit(f["inviter_name"], f["expires_in_s"]))
	_dispatcher.register(Opcodes.SMSG_GROUP_LIST, func(f: Dictionary) -> void:
		group = f if f["group_id"] != 0 else {}
		group_changed.emit())
	_dispatcher.register(Opcodes.SMSG_SOCIAL_RESULT, _on_result)
	_dispatcher.listen(world)


## Leaving the world: stops listening to the server.
func close() -> void:
	_dispatcher.close()


func add_friend(player_name: String) -> void:
	if player_name.strip_edges() != "":
		world.send_fields(Opcodes.CMSG_ADD_FRIEND, {"name": player_name.strip_edges(), "note": ""})


func remove_friend(guid: int) -> void:
	world.send_fields(Opcodes.CMSG_DEL_FRIEND, {"guid": guid})


func ignore(player_name: String) -> void:
	if player_name.strip_edges() != "":
		world.send_fields(Opcodes.CMSG_ADD_IGNORE, {"name": player_name.strip_edges()})


func stop_ignoring(guid: int) -> void:
	world.send_fields(Opcodes.CMSG_DEL_IGNORE, {"guid": guid})


func is_friend(guid: int) -> bool:
	return friends.any(func(f: Dictionary) -> bool: return f["guid"] == guid)


func invite(player_name: String) -> void:
	if player_name.strip_edges() != "":
		world.send_fields(Opcodes.CMSG_GROUP_INVITE, {"name": player_name.strip_edges()})


func answer_invite(accept: bool) -> void:
	world.send_fields(Opcodes.CMSG_GROUP_ACCEPT if accept else Opcodes.CMSG_GROUP_DECLINE, {})


func uninvite(guid: int) -> void:
	world.send_fields(Opcodes.CMSG_GROUP_UNINVITE, {"guid": guid})


func leave_group() -> void:
	world.send_fields(Opcodes.CMSG_GROUP_LEAVE, {})


func set_leader(guid: int) -> void:
	world.send_fields(Opcodes.CMSG_GROUP_SET_LEADER, {"guid": guid})


## [param master_guid]: who shares it out, only with a master looter.
func set_loot(method: int, threshold: int, master_guid: int = 0) -> void:
	world.send_fields(Opcodes.CMSG_GROUP_SET_LOOT, {"method": method, "threshold": threshold, "master_guid": master_guid})


func in_group() -> bool:
	return not group.is_empty()


func is_leader(guid: int = 0) -> bool:
	return in_group() and group["leader_guid"] == (guid if guid != 0 else my_guid)


func is_member(guid: int) -> bool:
	return in_group() and group["members"].any(func(m: Dictionary) -> bool: return m["guid"] == guid)


## The others of our group.
func companions() -> Array:
	return group["members"].filter(func(m: Dictionary) -> bool: return m["guid"] != my_guid) if in_group() else []


## Whether we can invite: alone, or as the leader of a group with room.
func can_invite() -> bool:
	return not in_group() or is_leader() and group["members"].size() < MAX_GROUP


func _on_friend_status(f: Dictionary) -> void:
	var status: int = f["status"]
	var known := friends.filter(func(e: Dictionary) -> bool: return e["guid"] == f["guid"])
	if status == Opcodes.FriendStatus.FRIEND_REMOVED:
		friends = friends.filter(func(e: Dictionary) -> bool: return e["guid"] != f["guid"])
	elif known.is_empty():
		friends.append({"guid": f["guid"], "name": f["name"], "mutual": f["mutual"], "online": f["online"], "level": f["level"],
			"class_id": f["class_id"], "zone_id": f["zone_id"], "note": ""})
	else:
		(known[0] as Dictionary).merge(f, true)
	message.emit(TranslationServer.translate(Opcodes.FriendStatus.find_key(status)).format({"name": f["name"]}), "gold")
	friends_changed.emit()


## What went well shows in the lists; only the invitation needs saying.
func _on_result(f: Dictionary) -> void:
	if GuildController.is_guild_command(f["command"]):
		return  # GuildController tells it
	var key: String = Opcodes.SocialResult.find_key(f["result"])
	if f["result"] != Opcodes.SocialResult.SOCIAL_OK:
		message.emit(TranslationServer.translate(key).format({"name": f["name"]}), "error")
		return
	var said: String = {Opcodes.SocialCommand.SOCIAL_CMD_GROUP_INVITE: "GROUP_INVITED", Opcodes.SocialCommand.SOCIAL_CMD_GROUP_DECLINE: "GROUP_DECLINED",
		Opcodes.SocialCommand.SOCIAL_CMD_GROUP_LEAVE: "GROUP_LEFT", Opcodes.SocialCommand.SOCIAL_CMD_GROUP_UNINVITE: "GROUP_REMOVED",
		Opcodes.SocialCommand.SOCIAL_CMD_ADD_IGNORE: "FRIENDS_IGNORED"}.get(f["command"], "")
	if said != "" and (f["name"] != "" or f["command"] == Opcodes.SocialCommand.SOCIAL_CMD_GROUP_LEAVE):
		message.emit(TranslationServer.translate(said).format({"name": f["name"]}), "gold")
