class_name GuildController
extends RefCounted
## Our guild (15): who is in it, its ranks and its message of the day. The
## server decides everything; here we know what each rank can do only to offer
## what it is going to accept.

signal changed
signal invited(inviter_name: String, guild_name: String, expires_in_s: int)
signal message(text: String, color_token: String)
## What happens to the others: a line in the chat is enough.
signal news(text: String)

## Rights of a rank: the bits of the table in 15-social-grupos-y-hermandades.md.
enum Right { CHAT_LISTEN = 1 << 0, CHAT_SPEAK = 1 << 1, INVITE = 1 << 4, REMOVE = 1 << 5, PROMOTE = 1 << 6, DEMOTE = 1 << 7,
	SET_MOTD = 1 << 8, MANAGE_RANKS = 1 << 13 }

const MASTER := 0  # rank_id
const MIN_RANKS := 2
const MAX_RANKS := 10
const MAX_NAME := 24
const MAX_MOTD := 128
const MAX_RANK_NAME := 20
## Social.Guild.CreateLevel and CreateCost of the server: only to tell the player.
const CREATE_LEVEL := 10
const CREATE_COST := 1000
const ROSTER_INTERVAL_MS := 5000
const ACTOR_EVENTS := {Opcodes.GuildEvent.GUILD_EVENT_PROMOTED: "GUILD_NEWS_PROMOTED", Opcodes.GuildEvent.GUILD_EVENT_DEMOTED: "GUILD_NEWS_DEMOTED"}

var world: Transport
var my_guid := 0
var guild := {}  # SMSG_GUILD_ROSTER; {} without a guild
var _roster := PacedRequest.new(ROSTER_INTERVAL_MS)
var _dispatcher := PacketDispatcher.new()


## The commands whose answers are for us, not for SocialController.
static func is_guild_command(command: int) -> bool:
	return command >= Opcodes.SocialCommand.SOCIAL_CMD_GUILD_CREATE and command <= Opcodes.SocialCommand.SOCIAL_CMD_GUILD_SET_LEADER


func _init(world_connection: Transport, own_guid: int) -> void:
	world = world_connection
	my_guid = own_guid
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.register(Opcodes.SMSG_GUILD_ROSTER, func(f: Dictionary) -> void:
		_roster.restart()  # also the one that comes when joining
		guild = f
		changed.emit())
	_dispatcher.register(Opcodes.SMSG_GUILD_INVITE, func(f: Dictionary) -> void:
		invited.emit(f["inviter_name"], f["guild_name"], f["expires_in_s"]))
	_dispatcher.register(Opcodes.SMSG_GUILD_EVENT, _on_event)
	_dispatcher.register(Opcodes.SMSG_SOCIAL_RESULT, _on_result)
	_dispatcher.listen(world)


## Leaving the world: stops listening to the server.
func close() -> void:
	_roster.cancel()
	_dispatcher.close()


## The server does not send it when entering: we ask for it, and again when
## something changes that an event does not say whole.
func ask_roster() -> void:
	_roster.ask(_send_roster)


func _send_roster() -> void:
	world.send_fields(Opcodes.CMSG_GUILD_ROSTER, {})


func found(guild_name: String) -> void:
	if guild_name.strip_edges() != "":
		world.send_fields(Opcodes.CMSG_GUILD_CREATE, {"name": guild_name.strip_edges()})


func invite(player_name: String) -> void:
	if player_name.strip_edges() != "":
		world.send_fields(Opcodes.CMSG_GUILD_INVITE, {"name": player_name.strip_edges()})


func answer_invite(accept: bool) -> void:
	world.send_fields(Opcodes.CMSG_GUILD_ACCEPT if accept else Opcodes.CMSG_GUILD_DECLINE, {})


func leave() -> void:
	world.send_fields(Opcodes.CMSG_GUILD_LEAVE, {})


func remove(guid: int) -> void:
	world.send_fields(Opcodes.CMSG_GUILD_REMOVE, {"guid": guid})


func promote(guid: int) -> void:
	world.send_fields(Opcodes.CMSG_GUILD_PROMOTE, {"guid": guid})


func demote(guid: int) -> void:
	world.send_fields(Opcodes.CMSG_GUILD_DEMOTE, {"guid": guid})


func set_master(guid: int) -> void:
	world.send_fields(Opcodes.CMSG_GUILD_SET_LEADER, {"guid": guid})


func set_motd(text: String) -> void:
	world.send_fields(Opcodes.CMSG_GUILD_MOTD, {"text": text.strip_edges()})


func edit_rank(rank_id: int, rank_name: String, rights: int) -> void:
	_send_rank(Opcodes.GuildRankAction.GUILD_RANK_EDIT, rank_id, rank_name.strip_edges(), rights)


## At the end of the list, with the least any member has.
func add_rank(rank_name: String) -> void:
	if rank_name.strip_edges() != "":
		_send_rank(Opcodes.GuildRankAction.GUILD_RANK_ADD, 0, rank_name.strip_edges(), (Right.CHAT_LISTEN | Right.CHAT_SPEAK) & my_rights())


func delete_rank(rank_id: int) -> void:
	_send_rank(Opcodes.GuildRankAction.GUILD_RANK_DELETE, rank_id, "", 0)


func _send_rank(action: int, rank_id: int, rank_name: String, rights: int) -> void:
	world.send_fields(Opcodes.CMSG_GUILD_RANKS, {"action": action, "rank_id": rank_id, "name": rank_name, "rights": rights})


func in_guild() -> bool:
	return not guild.is_empty()


func member(guid: int) -> Dictionary:
	return _find("guid", guid)


func rank(rank_id: int) -> Dictionary:
	if in_guild():
		for r in guild["ranks"]:
			if r["rank_id"] == rank_id:
				return r
	return {}


func my_rank() -> int:
	return member(my_guid).get("rank_id", 255)


func my_rights() -> int:
	return rank(my_rank()).get("rights", 0)


func can(right: Right) -> bool:
	return my_rights() & right != 0


func is_master() -> bool:
	return in_guild() and my_rank() == MASTER


## Only the ones below us (R31).
func can_remove(m: Dictionary) -> bool:
	return can(Right.REMOVE) and m["rank_id"] > my_rank()


## As far as the rank right below ours.
func can_promote(m: Dictionary) -> bool:
	return can(Right.PROMOTE) and m["rank_id"] > my_rank() + 1


func can_demote(m: Dictionary) -> bool:
	return can(Right.DEMOTE) and m["rank_id"] > my_rank() and m["rank_id"] < guild["ranks"].size() - 1


## Only the lower ones, that can do nothing we cannot.
func can_edit_rank(rank_id: int) -> bool:
	return can(Right.MANAGE_RANKS) and rank_id > my_rank() and rank(rank_id).get("rights", 0) & ~my_rights() == 0


func can_add_rank() -> bool:
	return can(Right.MANAGE_RANKS) and guild["ranks"].size() < MAX_RANKS


## Only the last one, with nobody in it.
func can_delete_rank(rank_id: int) -> bool:
	return can(Right.MANAGE_RANKS) and rank_id > my_rank() and guild["ranks"].size() > MIN_RANKS and rank_id == guild["ranks"].size() - 1 \
		and _find("rank_id", rank_id).is_empty()


## The master has to pass the lead first, unless alone (R34).
func can_leave() -> bool:
	return in_guild() and (not is_master() or guild["members"].size() == 1)


func _find(field: String, value: Variant) -> Dictionary:
	if in_guild():
		for m in guild["members"]:
			if m[field] == value:
				return m
	return {}


func _on_event(f: Dictionary) -> void:
	if not in_guild():
		return  # the one of our own arrival: the roster is on its way
	var actor := _find("name", f["name"])
	var target := _find("name", f["target_name"])
	var said := {"name": f["name"], "target": f["target_name"], "rank": rank(f["rank_id"]).get("name", "")}
	match f["event"]:
		Opcodes.GuildEvent.GUILD_EVENT_JOINED:
			_tell("GUILD_NEWS_JOINED", said)
			ask_roster()  # level, class and zone
		Opcodes.GuildEvent.GUILD_EVENT_LEFT, Opcodes.GuildEvent.GUILD_EVENT_REMOVED:
			var thrown_out: bool = f["event"] == Opcodes.GuildEvent.GUILD_EVENT_REMOVED
			if target.get("guid", 0) == my_guid:
				_outside("GUILD_YOU_WERE_REMOVED" if thrown_out else "GUILD_LEFT")
				return
			guild["members"].erase(target)
			_tell("GUILD_NEWS_REMOVED" if thrown_out else "GUILD_NEWS_LEFT", said)
		Opcodes.GuildEvent.GUILD_EVENT_PROMOTED, Opcodes.GuildEvent.GUILD_EVENT_DEMOTED:
			if not target.is_empty():
				target["rank_id"] = f["rank_id"]
			_tell(ACTOR_EVENTS[f["event"]], said)
		Opcodes.GuildEvent.GUILD_EVENT_LEADER:
			if not actor.is_empty():
				actor["rank_id"] = MASTER + 1
			if not target.is_empty():
				target["rank_id"] = MASTER
			_tell("GUILD_NEWS_LEADER", said)
		Opcodes.GuildEvent.GUILD_EVENT_MOTD:
			guild["motd"] = f["target_name"]
			if guild["motd"] != "":
				_tell("GUILD_NEWS_MOTD", {"text": guild["motd"]})
		Opcodes.GuildEvent.GUILD_EVENT_RANKS:
			ask_roster()
		Opcodes.GuildEvent.GUILD_EVENT_ONLINE, Opcodes.GuildEvent.GUILD_EVENT_OFFLINE:
			var online: bool = f["event"] == Opcodes.GuildEvent.GUILD_EVENT_ONLINE
			if not actor.is_empty():
				actor.merge({"online": int(online), "zone_id": 0, "days_offline": 0}, true)
			if actor.get("guid", 0) != my_guid:
				_tell("GUILD_NEWS_ONLINE" if online else "GUILD_NEWS_OFFLINE", said)
	changed.emit()


func _tell(key: String, values: Dictionary) -> void:
	news.emit(TranslationServer.translate(key).format(values))


func _outside(key: String) -> void:
	if not in_guild():
		return
	guild = {}
	_roster.cancel()
	message.emit(TranslationServer.translate(key), "gold")
	changed.emit()


## What went well shows in the lists and in the news.
func _on_result(f: Dictionary) -> void:
	if not is_guild_command(f["command"]):
		return
	if f["result"] == Opcodes.SocialResult.SOCIAL_OK:
		match f["command"]:
			Opcodes.SocialCommand.SOCIAL_CMD_GUILD_CREATE:
				message.emit(TranslationServer.translate("GUILD_FOUNDED").format({"name": f["name"]}), "gold")
			Opcodes.SocialCommand.SOCIAL_CMD_GUILD_INVITE:
				message.emit(TranslationServer.translate("GUILD_INVITED").format({"name": f["name"]}), "gold")
			Opcodes.SocialCommand.SOCIAL_CMD_GUILD_DECLINE:
				if f["name"] != "":  # to who invited, not to who says no
					message.emit(TranslationServer.translate("GUILD_DECLINED").format({"name": f["name"]}), "gold")
			Opcodes.SocialCommand.SOCIAL_CMD_GUILD_ACCEPT:
				message.emit(TranslationServer.translate("GUILD_ENTERED"), "gold")
			Opcodes.SocialCommand.SOCIAL_CMD_GUILD_LEAVE:
				_outside("GUILD_LEFT")
		return
	if f["command"] == Opcodes.SocialCommand.SOCIAL_CMD_GUILD_ROSTER:  # we asked, not the player
		if f["result"] == Opcodes.SocialResult.SOCIAL_THROTTLED:
			ask_roster()
		elif in_guild():
			guild = {}
			changed.emit()
		return
	message.emit(error_text(f["result"], f["name"]).format({"name": f["name"]}), "error")


## Some errors say something else when they are about a guild, and others when
## they are about ourselves (without a name).
static func error_text(result: int, about: String) -> String:
	var key: String = Opcodes.SocialResult.find_key(result)
	for special: String in (["GUILD_OWN_" + key, "GUILD_" + key] if about == "" else ["GUILD_" + key]):
		var own := String(TranslationServer.translate(special))
		if own != special:
			return own
	return TranslationServer.translate(key)
