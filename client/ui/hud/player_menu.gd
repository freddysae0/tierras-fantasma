class_name PlayerMenu
extends PopupMenu
## What we can do with another player of our side: a right click on the frame
## of our target, as in WoW. Only what the server allows with them.

enum Item { WHISPER, INVITE, TRADE, FRIEND, GUILD, IGNORE }

const TEXTS := {Item.WHISPER: "CHAT_MENU_WHISPER", Item.INVITE: "GROUP_INVITE", Item.TRADE: "TRADE_ASK",
	Item.FRIEND: "FRIENDS_ADD", Item.GUILD: "GUILD_INVITE", Item.IGNORE: "FRIENDS_IGNORE"}

signal whisper_requested(player_name: String)

var social: SocialController
var trade: TradeController
var guild: GuildController
var _guid := 0
var _player_name := ""


func setup(social_controller: SocialController, trade_controller: TradeController, guild_controller: GuildController) -> void:
	name = "PlayerMenu"
	social = social_controller
	trade = trade_controller
	guild = guild_controller
	id_pressed.connect(choose)


func open_for(guid: int, player_name: String, at: Vector2) -> void:
	_guid = guid
	_player_name = player_name
	clear()
	for item: int in TEXTS:
		if item == Item.INVITE and (not social.can_invite() or social.is_member(guid)):
			continue
		if item == Item.FRIEND and social.is_friend(guid):
			continue
		if item == Item.GUILD and (not guild.can(GuildController.Right.INVITE) or not guild.member(guid).is_empty()):
			continue
		add_item(TEXTS[item], item)
	reset_size()
	position = Vector2i(at)
	popup()


func choose(item: int) -> void:
	match item:
		Item.WHISPER: whisper_requested.emit(_player_name)
		Item.INVITE: social.invite(_player_name)
		Item.TRADE: trade.propose(_guid)
		Item.FRIEND: social.add_friend(_player_name)
		Item.GUILD: guild.invite(_player_name)
		Item.IGNORE: social.ignore(_player_name)
