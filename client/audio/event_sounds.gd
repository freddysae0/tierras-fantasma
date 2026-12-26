class_name EventSounds
extends RefCounted
## Turns what the server says into sounds, all but the fights (WorldSounds):
## things, prizes, people, crafts and journeys. It only listens, and each
## thing that happens has one sound: what another message already tells is
## silent. Nothing sounds until set_ready(), so entering the world does not
## play at once everything that was already so.

signal victory
## Of the battle for the Breaches: they wait for the bell (WorldAmbience).
signal battle_told(sound: String)

const LOOT_BY_QUALITY: Array[String] = ["loot_open", "loot_open", "loot_uncommon", "loot_rare", "loot_epic"]
## Money that comes and goes with something that already sounds.
const MONEY_TOLD_ELSEWHERE := [Opcodes.MoneyReasonCode.MONEY_REPAIR, Opcodes.MoneyReasonCode.MONEY_TRADE, Opcodes.MoneyReasonCode.MONEY_QUEST,
	Opcodes.MoneyReasonCode.MONEY_TRAINING, Opcodes.MoneyReasonCode.MONEY_OTHER]
const REPUTATION_PATH := "res://data/reputation.json"
static var _tiers: Array = []

var view: WorldView
var inventory: InventoryState
var sfx: SfxPlayer
var my_guid := 0

var _dispatcher := PacketDispatcher.new()
var _ready := false
var _worn := {}  # equipment slot -> item_guid
var _broken := {}  # item_guid -> true
var _loot: Array = []  # entries of the loot that has not sounded yet
var _loot_waits := false
var _companions: Array = []  # guids of our group, without us
var _skills := {}  # profession_id -> skill
var _npc_pitch := 1.0  # of who we are talking to
var _crafts_left := 0  # of the series, with the one being made
var _work := 0  # the sound of what our hands are doing, to cut it short


func _init(world: Transport, world_view: WorldView, items: InventoryState, player: SfxPlayer, own_guid: int) -> void:
	view = world_view
	inventory = items
	sfx = player
	my_guid = own_guid
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_listen_things()
	_listen_rewards()
	_listen_people()
	_listen_crafts()
	_listen_journeys()
	_listen_battles()
	_dispatcher.listen(world)
	inventory.template_arrived.connect(_tell_loot)


func close() -> void:
	_dispatcher.close()
	if inventory.template_arrived.is_connected(_tell_loot):
		inventory.template_arrived.disconnect(_tell_loot)


func set_ready() -> void:
	_ready = true


func is_ready() -> bool:
	return _ready


func _listen_things() -> void:
	_dispatcher.register(Opcodes.SMSG_INVENTORY_FULL, func(f: Dictionary) -> void:
		_worn.clear()
		_dress(f["slots"]))
	_dispatcher.register(Opcodes.SMSG_INVENTORY_UPDATE, func(f: Dictionary) -> void:
		var dressing := _dress(f["slots"])
		var destroyed: bool = inventory.take_asked(f["request_id"]).get("what", "") == "destroy"
		_ours("item_destroy" if destroyed else dressing))
	_dispatcher.register(Opcodes.SMSG_INVENTORY_ERROR, func(f: Dictionary) -> void:
		inventory.take_asked(f["request_id"])
		_refused(Opcodes.InventoryError.find_key(f["error"])))
	_dispatcher.register(Opcodes.SMSG_USE_ITEM_RESULT, func(f: Dictionary) -> void:
		var asked := inventory.take_asked(f["request_id"])
		if f["result"] == Opcodes.UseItemResult.USE_ITEM_OK:
			var sound := item_sound("use", inventory.template(asked["item_id"])) if not asked.is_empty() else ""
			_ours(sound)
		else:
			_refused(Opcodes.UseItemResult.find_key(f["result"])))
	_dispatcher.register(Opcodes.SMSG_ITEM_INSTANCE_DATA, func(f: Dictionary) -> void: _wear_out([f]))
	_dispatcher.register(Opcodes.SMSG_DURABILITY_UPDATE, func(f: Dictionary) -> void: _wear_out(f["items"]))
	_dispatcher.register(Opcodes.SMSG_VENDOR_RESULT, func(f: Dictionary) -> void:
		if f["result"] != Opcodes.VendorResult.VENDOR_OK:
			_refused(Opcodes.VendorResult.find_key(f["result"]))
		elif f["action"] == Opcodes.VendorAction.VENDOR_ACTION_REPAIR:
			_ours("repair"))


func _listen_rewards() -> void:
	_dispatcher.register(Opcodes.SMSG_LOOT_RESPONSE, func(f: Dictionary) -> void:
		if f["result"] != Opcodes.LootResult.LOOT_OK:
			_refused(Opcodes.LootResult.find_key(f["result"])))
	_dispatcher.register(Opcodes.SMSG_LOOT_REMOVED, func(_f: Dictionary) -> void: _ours("loot_item"))
	_dispatcher.register(Opcodes.SMSG_MONEY_UPDATE, func(f: Dictionary) -> void:
		if f["delta"] > 0 and f["reason"] not in MONEY_TOLD_ELSEWHERE:
			_ours("money_spend" if f["delta_negative"] == 1 else "money"))
	_dispatcher.register(Opcodes.SMSG_XP_GAINED, func(f: Dictionary) -> void:
		if f["source"] == Opcodes.XpGainSource.XP_SOURCE_CREATURE:  # the others have their own sound
			_ours("xp_gain"))
	_dispatcher.register(Opcodes.SMSG_QUEST_RESULT, func(f: Dictionary) -> void:
		if f["result"] == Opcodes.QuestResult.QUEST_RESULT_ACCEPTED:
			_ours("quest_accept")
		elif f["result"] == Opcodes.QuestResult.QUEST_RESULT_ABANDONED:
			_ours("page")
		else:
			_refused(Opcodes.QuestResult.find_key(f["result"])))
	for pair in [[Opcodes.SMSG_QUESTUPDATE_PROGRESS, "quest_progress"], [Opcodes.SMSG_QUESTUPDATE_COMPLETE, "quest_ready"],
			[Opcodes.SMSG_QUESTUPDATE_FAILED, "quest_fail"], [Opcodes.SMSG_QUEST_REWARD, "quest_done"], [Opcodes.SMSG_LEVELUP_INFO, "level_up"],
			[Opcodes.SMSG_EXPLORATION, "zone_discover"]]:
		_dispatcher.register(pair[0], func(_f: Dictionary) -> void: _ours(pair[1]))
	_dispatcher.register(Opcodes.SMSG_LEVELUP_VISUAL, func(f: Dictionary) -> void:
		if f["guid"] != my_guid:
			_by_unit("level_up", f["guid"]))
	_dispatcher.register(Opcodes.SMSG_ACHIEVEMENT_EARNED, func(f: Dictionary) -> void:
		if f["character_guid"] == my_guid:
			_ours("achievement"))
	_dispatcher.register(Opcodes.SMSG_REPUTATION_UPDATE, func(f: Dictionary) -> void:
		if reputation_tier(f["standing"]) > reputation_tier(f["standing"] - f["delta"]):  # each creature gives some
			_ours("reputation_up"))
	_dispatcher.register(Opcodes.SMSG_TALENTS, func(f: Dictionary) -> void:
		if f["result"] == Opcodes.TalentResult.TALENT_OK:
			_ours("talent_learn")
		elif f["result"] != Opcodes.TalentResult.TALENT_INFO:
			_refused(Opcodes.TalentResult.find_key(f["result"])))
	for lesson in [[Opcodes.SMSG_TRAINER_BUY_RESULT, Opcodes.TrainerBuyResult], [Opcodes.SMSG_LEARN_PROFESSION_RESULT, Opcodes.ProfessionResult],
			[Opcodes.SMSG_LEARN_RECIPE_RESULT, Opcodes.ProfessionResult]]:
		_dispatcher.register(lesson[0], func(f: Dictionary) -> void:
			if f["result"] == 0:
				_ours("spell_learn")
			else:
				_refused(lesson[1].find_key(f["result"])))
	for answer in [[Opcodes.SMSG_LOOT_ACTION_FAILED, Opcodes.LootResult], [Opcodes.SMSG_MAIL_RESULT, Opcodes.MailResult]]:
		_dispatcher.register(answer[0], func(f: Dictionary) -> void:
			if f["result"] != 0:
				_refused(answer[1].find_key(f["result"])))


func _listen_people() -> void:
	_dispatcher.register(Opcodes.SMSG_MESSAGECHAT, func(f: Dictionary) -> void:
		if f["chat_type"] == Opcodes.ChatMsgType.CHAT_MSG_WHISPER:
			_ours("ui_message"))
	_dispatcher.register(Opcodes.SMSG_GOSSIP_MENU, func(f: Dictionary) -> void:
		var npc: EntityView = view.views.get(f["npc_guid"])
		var is_woman: bool = npc != null and npc.fields["body_type"] == 1
		_npc_pitch = float(SoundBank.rules()["npc_female_pitch"]) if is_woman else 1.0
		_npc_says("npc_mourner" if String(f["text_key"]).ends_with("spirit_healer") else "npc_hello"))
	_dispatcher.register(Opcodes.SMSG_NEW_MAIL, func(_f: Dictionary) -> void: _ours("ui_mail"))
	_dispatcher.register(Opcodes.SMSG_GROUP_INVITE, func(_f: Dictionary) -> void: _ours("group_invite"))
	_dispatcher.register(Opcodes.SMSG_GROUP_LIST, func(f: Dictionary) -> void:
		var before := _companions
		_companions = f["members"].map(func(m: Dictionary) -> int: return m["guid"]).filter(func(guid: int) -> bool: return guid != my_guid)
		if _companions.any(func(guid: int) -> bool: return not before.has(guid)):
			_ours("group_join")
		elif before.any(func(guid: int) -> bool: return not _companions.has(guid)):
			_ours("group_leave"))
	_dispatcher.register(Opcodes.SMSG_TRADE_STATUS, func(f: Dictionary) -> void:  # opening it is its window
		if f["status"] == Opcodes.TradeStatus.TRADE_COMPLETE:
			_ours("trade_done")
		elif f["status"] == Opcodes.TradeStatus.TRADE_CANCELLED:
			if f["reason"] == Opcodes.TradeReason.TRADE_REASON_CANCELLED:
				_ours("ui_close")
			else:
				_refused(Opcodes.TradeReason.find_key(f["reason"])))


func _listen_crafts() -> void:
	_dispatcher.register(Opcodes.SMSG_PROFESSIONS, func(f: Dictionary) -> void:
		_skills.clear()
		for p in f["professions"]:
			_skills[p["profession_id"]] = p["skill"])
	_dispatcher.register(Opcodes.SMSG_SKILL_UPDATE, func(f: Dictionary) -> void:
		if f["skill"] > _skills.get(f["profession_id"], f["skill"]):
			_ours("craft_skill_up")
		_skills[f["profession_id"]] = f["skill"])
	_dispatcher.register(Opcodes.SMSG_GATHER_START, func(f: Dictionary) -> void:
		var node: EntityView = view.views.get(f["node_guid"])
		if node != null:
			_work = _at("gather_herb" if is_plant(node.fields) else "gather_ore", node.position))
	_dispatcher.register(Opcodes.SMSG_GATHER_RESULT, func(f: Dictionary) -> void:
		if f["result"] == Opcodes.GatherResult.GATHER_OK:
			var node: EntityView = view.views.get(f["node_guid"])
			if node == null:  # it was the last of it
				_finished("gather_empty")
			else:
				_finished("loot_item" if is_plant(node.fields) else "gather_ore_done")
		elif f["result"] == Opcodes.GatherResult.GATHER_INTERRUPTED:
			sfx.stop(_work)
		else:
			_refused(Opcodes.GatherResult.find_key(f["result"])))
	_dispatcher.register(Opcodes.SMSG_CRAFT_START, func(f: Dictionary) -> void:
		_crafts_left = f["remaining"]
		_work = _ours(craft_sound(f["recipe_id"])))
	_dispatcher.register(Opcodes.SMSG_CRAFT_RESULT, _on_craft_result)


func _on_craft_result(f: Dictionary) -> void:
	match f["result"]:
		Opcodes.CraftResult.CRAFT_OK:
			if _crafts_left <= 1:
				_finished("craft_done")
		Opcodes.CraftResult.CRAFT_FAILED: _ours("craft_fail")
		Opcodes.CraftResult.CRAFT_INTERRUPTED: sfx.stop(_work)
		_: _refused(Opcodes.CraftResult.find_key(f["result"]))


func _listen_journeys() -> void:
	_dispatcher.register(Opcodes.SMSG_TELEPORT, func(f: Dictionary) -> void: _ours(_arrival(f)))
	_dispatcher.register(Opcodes.SMSG_DUNGEON_RESULT, func(f: Dictionary) -> void:
		if f["result"] != Opcodes.DungeonResult.DUNGEON_OK:
			_ours("door_locked"))
	_dispatcher.register(Opcodes.SMSG_TAXI_RESULT, func(f: Dictionary) -> void:
		_ours("gallop" if f["result"] == Opcodes.TaxiResult.TAXI_OK else "ui_error"))
	_dispatcher.register(Opcodes.SMSG_SHIP_RESULT, func(f: Dictionary) -> void:
		if f["result"] >= Opcodes.ShipResult.SHIP_MISSED:
			_ours("ui_error"))
	_dispatcher.register(Opcodes.SMSG_HEARTHSTONE_RESULT, _on_hearthstone)


func _on_hearthstone(f: Dictionary) -> void:
	match f["result"]:
		Opcodes.HearthstoneResult.HEARTH_CASTING: _work = _ours("hearth_cast")
		Opcodes.HearthstoneResult.HEARTH_INTERRUPTED: sfx.stop(_work)
		Opcodes.HearthstoneResult.HEARTH_DONE: pass  # the teleport tells it
		_: _ours("ui_error")


func _listen_battles() -> void:
	_dispatcher.register(Opcodes.SMSG_BATTLE_BELL_WARNING, func(_f: Dictionary) -> void: _ours("breach_warning"))
	_dispatcher.register(Opcodes.SMSG_BATTLE_CHOICE_RESULT, func(f: Dictionary) -> void:
		if f["result"] == Opcodes.BattleChoiceResult.BATTLE_CHOICE_OK and f["brecha_id"] != 0:
			_ours("breach_join"))
	_dispatcher.register(Opcodes.SMSG_BATTLE_RESULT, func(f: Dictionary) -> void:
		if not _ready:
			return
		if f["participated"] == 0:
			battle_told.emit("breach_seal")
		else:
			battle_told.emit("battle_won" if f["won"] == 1 else "battle_lost")
			if f["won"] == 1:
				victory.emit())
	_dispatcher.register(Opcodes.SMSG_BATTLE_CHRONICLE, func(f: Dictionary) -> void:
		if _ready and f["found"] == 1:
			battle_told.emit("chronicle"))


## We leave without asking for anything.
func say_goodbye() -> void:
	_npc_says("npc_bye")


func _npc_says(sound: String) -> void:
	if _ready:
		sfx.play(sound, SfxPlayer.NOWHERE, 0.0, _npc_pitch)


static func is_plant(node_fields: Dictionary) -> bool:
	var art := NodeSprite.art_for(node_fields["template_id"], node_fields["name"])
	return art.begins_with("node.herb") or art in ["node.cotton", "node.mushroom_ring"]


## The sound of a thing in a list of sounds.json ("equip", "use"), by its
## "class:subclass:slot" or the beginning of it. "" if it has none.
static func item_sound(list: String, template: Dictionary) -> String:
	if template.is_empty():
		return ""
	var sounds: Dictionary = SoundBank.rules()[list]
	var kind := "%d:%d:%d" % [template["item_class"], template["item_subclass"], template["inventory_type"]]
	while not sounds.has(kind) and kind.contains(":"):
		kind = kind.left(kind.rfind(":"))
	return sounds.get(kind, "")


static func craft_sound(recipe_id: int) -> String:
	var recipe := ProfessionController.recipe(recipe_id)
	var profession := ProfessionController.profession(int(recipe.get("profession_id", 0)))
	return SoundBank.rules()["craft"].get(String(profession.get("name_key", "")).get_slice(".", 1), "craft")


## The rank of a reputation (Neutral, Amigo…), from the lowest.
static func reputation_tier(standing: int) -> int:
	if _tiers.is_empty():
		_tiers = JSON.parse_string(FileAccess.get_file_as_string(REPUTATION_PATH))["tiers"]
	return _tiers.filter(func(t: Dictionary) -> bool: return standing >= t["min_value"]).size()


## Puts on and takes off what the server says and returns how it sounds:
## putting something on, if there is both.
func _dress(slots: Array) -> String:
	var sound := ""
	for s in slots:
		if s["container"] != 0 or s["slot"] >= InventoryState.EQUIPMENT_SLOTS or s["item_guid"] == _worn.get(s["slot"], 0):
			continue
		_worn[s["slot"]] = s["item_guid"]
		if s["item_guid"] != 0:
			sound = item_sound("equip", inventory.template(s["item_id"]))
		elif sound == "":
			sound = "unequip"
	return sound


func _wear_out(items: Array) -> void:
	for item in items:
		if item["max_durability"] == 0 or item["durability"] > 0:
			_broken.erase(item["item_guid"])
		elif not _broken.has(item["item_guid"]):
			_broken[item["item_guid"]] = true
			_ours("item_broken")


## The best thing there is gives the sound. Of a thing seen for the first time
## we do not know how good it is until its template arrives.
## The loot of a corpse opens (LootController): not each time it is refreshed.
func loot_opened(loot: Dictionary) -> void:
	_loot = loot["items"].filter(func(i: Dictionary) -> bool: return i["state"] != Opcodes.LootSlotState.LOOT_SLOT_TAKEN) \
		.map(func(i: Dictionary) -> int: return i["entry"])
	_loot_waits = true
	_tell_loot()


func _tell_loot(_arrived: int = 0) -> void:
	if not _loot_waits:
		return
	var best := 0
	for entry: int in _loot:
		best = maxi(best, int(inventory.template(entry).get("quality", 0)))
	if _loot.all(func(entry: int) -> bool: return inventory.templates.has(entry)):
		_loot_waits = false
		_ours(LOOT_BY_QUALITY[mini(best, LOOT_BY_QUALITY.size() - 1)])


func _arrival(f: Dictionary) -> String:
	if f["cause"] == Opcodes.TeleportCause.TELEPORT_TAXI_ARRIVAL:
		return "mount_off"
	if f["cause"] in [Opcodes.TeleportCause.TELEPORT_SHIP_CROSSING, Opcodes.TeleportCause.TELEPORT_SHIP_ARRIVAL]:
		return ""
	if f["map_id"] != view.map_id and f["cause"] == Opcodes.TeleportCause.TELEPORT_SERVER:
		if f["map_id"] >= WorldAmbience.DUNGEON_MAPS:
			return "dungeon_enter"
		if view.map_id >= WorldAmbience.DUNGEON_MAPS:
			return "dungeon_exit"
	return "teleport"


## What comes out of our work, unless it has also made us better at it.
func _finished(sound: String) -> void:
	if sfx.playing("craft_skill_up") == 0:
		_ours(sound)


## The server says no: that there is no room is not like any other reason.
func _refused(why: String) -> void:
	_ours("bag_full" if why.ends_with("INV_FULL") or why.ends_with("INVENTORY_FULL") else "ui_error")


## Where a unit is.
func _by_unit(sound: String, guid: int) -> void:
	var e: EntityView = view.views.get(guid)
	if e != null:
		_at(sound, e.position)


func _at(sound: String, position: Vector2) -> int:
	return sfx.play(sound, position) if _ready else 0


func _ours(sound: String) -> int:
	return sfx.play(sound) if _ready and sound != "" else 0
