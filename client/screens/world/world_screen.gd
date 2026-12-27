extends Node2D
## In the world: the terrain and entities (WorldView), our character with
## prediction (LocalPlayer), and the interface (Hud) with chat, frames,
## minimap, Breach window and menus. Each system has its own controller
## listening to the world connection.

const SELECT := "res://screens/character_select/character_select.tscn"
const TARGET_RANGE := 30.0  # tiles, for Tab
const HINT_RANGE := 8.0  # tiles: something to talk to, fight or loot
const CLICK_RADIUS := 0.8  # tiles around an entity that select it

var controller: WorldController
var view := WorldView.new()
var player: LocalPlayer
var player_view: EntityView
var my_guid := 0
var my_faction := 0
var units: UnitState
var chat: ChatController
var battle: BattleController
var inventory: InventoryState
var combat: CombatController
var creatures: CreatureCache
var death: DeathController
var loot: LootController
var gossip: GossipController
var spells: SpellState
var quests: QuestController
var economy: EconomyController
var support: SupportController
var poses: UnitPoses
var systems: WorldSystems
var ghost_veil := GhostVeil.new()
var own_corpse := OwnCorpse.new()
var hud := Hud.new()

var _dispatcher := PacketDispatcher.new()
## Our connection: Game.world is null as soon as it closes, and this screen
## is still there for a frame.
var _world: Transport
## Waypoints of the click-to-move route (tiles); empty when not walking to a click.
var _route: Array[Vector2] = []
var _ready_logged := false
var _autowalk_left := 0.0
## Travelling by post house or ship (until the arrival teleport) or
## frozen by a GM: no movement inputs at all.
var _travelling := false
## Farther than this (tiles), a teleport needs the loading screen.
const FAR_AWAY := 200.0
var _frozen := false
var _was_corpse := false


func _ready() -> void:
	my_guid = int(Game.session.get("character", {}).get("guid", 0))
	# Who is around may arrive before our own character, who says it too.
	my_faction = GameData.faction_of(int(Game.session.get("character", {}).get("race_id", 0)))
	view.name = "WorldView"
	add_child(view)
	_world = Game.world
	controller = WorldController.new(Game.world)
	controller.log_event = Log.info
	controller.in_background = true
	units = UnitState.new(Game.world)
	units.my_guid = my_guid
	chat = ChatController.new(Game.world)
	chat.line_added.connect(func(line: Dictionary) -> void:
		if line["chat_type"] in ChatController.OUT_LOUD:
			view.attention.speaks(line["sender_guid"]))
	battle = BattleController.new(Game.world)
	inventory = InventoryState.new(Game.world)
	combat = CombatController.new(Game.world, my_guid)
	combat.damage.connect(_on_damage)
	combat.swing_error.connect(_on_attack_refused)
	combat.combat_changed.connect(func(on: bool) -> void: hud.set_in_combat(on))
	creatures = CreatureCache.new(Game.world)
	creatures.arrived.connect(_on_creature_template)
	death = DeathController.new(Game.world)
	death.state_changed.connect(_on_death_state)
	death.released.connect(_on_moved_by_death)
	death.resurrected.connect(_on_resurrected)
	loot = LootController.new(Game.world)
	loot.lootable_changed.connect(func(guid: int, can: bool) -> void:
		var e: EntityView = view.views.get(guid)
		if e != null:
			e.set_lootable(can))
	gossip = GossipController.new(Game.world)
	add_child(ghost_veil)
	ghost_veil.camera = view.camera
	own_corpse.view = view
	own_corpse.minimap = hud.minimap
	add_child(own_corpse)
	add_child(hud)
	hud.setup(units, chat, battle, view, my_guid)
	hud.setup_inventory(inventory)
	hud.setup_death_and_loot(death, loot, gossip)
	spells = SpellState.new(Game.world, my_guid)
	spells.attack_refused.connect(_on_attack_refused)
	hud.setup_spells(spells, func(spell_id: int) -> void: spells.cast(spell_id, hud.target_frame.guid))
	# The texts of the quests seen are kept for the tracker: the log only has their ids.
	quests = QuestController.new(Game.world, QuestTexts.new("" if Game.args.use_mock else "user://cache/quests.json"))
	quests.giver_status_changed.connect(func(guid: int, status: int) -> void:
		var e: EntityView = view.views.get(guid)
		if e != null:
			e.set_quest_marker(QuestController.marker(status)))
	economy = EconomyController.new(Game.world)
	hud.setup_quests_and_economy(quests, economy)
	support = SupportController.new(Game.world)
	hud.setup_support(support)
	systems = WorldSystems.new(Game.world, view, units, quests, creatures, my_guid)
	hud.extras.setup(systems, view)
	_connect_systems()
	gossip.option_chosen.connect(_on_gossip_option)
	hud.map_window.cache = controller.cache
	var ambience := WorldAmbience.new(Game.world, view, controller, creatures, inventory, battle, death, my_guid)
	add_child(ambience)
	hud.gossip_window.left.connect(ambience.events.say_goodbye)
	loot.opened.connect(ambience.events.loot_opened)
	hud.logout_requested.connect(func() -> void: Game.world.send_fields(Opcodes.CMSG_LOGOUT_REQUEST, {}))
	hud.quit_requested.connect(func() -> void: Game.quit(0, "menu_quit"))
	controller.chunks_announced.connect(view.keep_only)
	controller.is_loaded = view.has_chunk
	controller.chunk_ready.connect(view.add_chunk)
	controller.object_created.connect(_on_object_created)
	controller.object_destroyed.connect(_on_object_destroyed)
	controller.object_moved.connect(view.move_entity)
	poses = UnitPoses.new(Game.world, view, my_guid)
	controller.move_acknowledged.connect(_on_move_ack)
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.log_event = Log.info
	_dispatcher.register(Opcodes.SMSG_LOGOUT_RESPONSE, _on_logout_response)
	_dispatcher.register(Opcodes.SMSG_LOGOUT_COMPLETE, func(_f: Dictionary) -> void: Game.change_screen(SELECT))
	_dispatcher.register(Opcodes.SMSG_SESSION_CLOSED, func(f: Dictionary) -> void:
		Game.logout_with_notice("SESSION_CLOSED_%s" % Opcodes.SessionCloseReason.find_key(f["reason"])))
	_dispatcher.register(Opcodes.SMSG_TELEPORT, _on_teleport)
	_dispatcher.register(Opcodes.SMSG_TAXI_RESULT, func(f: Dictionary) -> void:
		if f["result"] == Opcodes.TaxiResult.TAXI_OK:
			_travelling = true  # no movement until the arrival teleport (17)
			hud.errors.show_message("WORLD_TAXI_TRAVELLING", "gold")
		else:
			hud.errors.show_message(Opcodes.TaxiResult.find_key(f["result"])))
	_dispatcher.register(Opcodes.SMSG_SHIP_RESULT, _on_ship)
	_dispatcher.register(Opcodes.SMSG_FROZEN_STATE, func(f: Dictionary) -> void:
		_frozen = f["frozen"] == 1
		hud.errors.show_message("WORLD_FROZEN" if _frozen else "WORLD_UNFROZEN", "gold"))
	_dispatcher.register(Opcodes.SMSG_UNIT_DIED, func(f: Dictionary) -> void:
		var e: EntityView = view.views.get(f["guid"])
		if e != null and not e.is_local:
			e.set_dead(true))
	_dispatcher.register(Opcodes.SMSG_AI_REACTION, func(f: Dictionary) -> void:
		var e: EntityView = view.views.get(f["guid"])
		if e != null:
			var key: String = {Opcodes.AiReaction.AI_REACTION_AGGRO: "COMBAT_AGGRO", Opcodes.AiReaction.AI_REACTION_FLEE: "COMBAT_FLEE",
				Opcodes.AiReaction.AI_REACTION_EVADE: "COMBAT_EVADE"}.get(f["reaction"], "")
			if key != "":
				FloatingText.spawn(view.entities, OverFeet.at(e, OverFeet.WORDS), tr(key), UiTheme.color("error"), true))
	_dispatcher.listen(Game.world)
	# Packets that arrived while the screen was changing (verify world, our own
	# object, chunks, health, death state…): replayed through the connection's
	# signal, so every system listening now sees them, in order.
	for p in Game.take_world_backlog():
		Game.world.packet_received.emit(p[0], p[1])
	battle.refresh()
	var intro: Dictionary = Game.session.get("intro", {})
	if not intro.is_empty():
		hud.system_line(tr("INTRO_%s" % GameData.race(intro["race_id"]).get("code", "human").to_upper()))
		Game.session.erase("intro")


func _exit_tree() -> void:
	_dispatcher.close()
	for system in [controller, units, chat, battle, inventory, combat, creatures, death, loot, gossip, spells, quests, economy, support, poses, systems]:
		system.close()
	if player != null:
		Log.info("world.left", {"x": snappedf(player.position.x, 0.01), "y": snappedf(player.position.y, 0.01),
			"inputs": player.sequence, "pending": player.pending.size(), "corrections": player.corrections,
			"chunks_downloaded": controller.chunks_downloaded, "chunks_from_cache": controller.chunks_from_cache,
			"entities": view.views.size()})


func _connect_systems() -> void:
	units.leveled_up.connect(func(_level: int) -> void: quests.refresh_givers())  # some may have new ones for us
	hud.extras.party_frames.selected.connect(func(guid: int) -> void:
		if view.views.has(guid):
			_set_target(guid))
	var hints := systems.hints
	hud.options_window.toggled.connect(func(_option: String) -> void: hints.refresh())
	gossip.menu_opened.connect(func(_menu: Dictionary) -> void: hints.done("talk"))
	quests.list_opened.connect(func(_f: Dictionary) -> void: hints.done("talk"))
	quests.details_opened.connect(func(_f: Dictionary) -> void: hints.done("talk"))
	loot.opened.connect(func(_loot: Dictionary) -> void: hints.done("loot"))
	combat.damage.connect(func(f: Dictionary) -> void:
		if f["attacker_guid"] == my_guid:
			hints.done("attack"))
	hud.loading.begin("")


## What is within reach decides which hint is of use.
func _update_hints() -> void:
	systems.hints.at(player.position)
	var near := {"talk": false, "attack": false, "loot": false}
	if death.state == DeathController.State.ALIVE:
		for e: EntityView in view.views.values():
			if e.is_local or e.tile_position().distance_to(player.position) > HINT_RANGE:
				continue
			if e.dead:
				near["loot"] = near["loot"] or e.lootable
			elif e.relation in [UnitRelation.Kind.HOSTILE, UnitRelation.Kind.NEUTRAL] and e.fields["type"] == Opcodes.ObjectType.OBJECT_CREATURE:
				near["attack"] = true
			elif e.fields["type"] == Opcodes.ObjectType.OBJECT_NPC:
				near["talk"] = true
	for hint: String in near:
		systems.hints.offer(hint, near[hint])


func _on_object_created(fields: Dictionary) -> void:
	var local: bool = fields["guid"] == my_guid
	var entity := view.create_entity(fields, local)
	units.add_unit(fields)
	if fields["type"] == Opcodes.ObjectType.OBJECT_NPC:
		quests.query_status(fields["guid"])
	if fields["type"] == Opcodes.ObjectType.OBJECT_CREATURE or fields["type"] == Opcodes.ObjectType.OBJECT_NPC:
		var template := creatures.get_template(fields["template_id"])
		if creatures.is_answered(fields["template_id"]):
			entity.apply_creature_template(template)
		if loot.lootable.has(fields["guid"]):
			entity.set_lootable(true)
	_refresh_relation(entity)
	if not local and fields["is_ghost"] == 1:
		entity.set_ghost(true)  # its health is 0 too: without this it would be a body
	if local:
		if my_faction != fields["faction"]:
			my_faction = fields["faction"]
			for other: EntityView in view.views.values():
				_refresh_relation(other)
		player_view = entity
		player = LocalPlayer.new(Vector2(fields["x"], fields["y"]), fields["speed"], fields["facing"])
		player.is_walkable = view.is_walkable
		player.is_water = view.is_water
		player.send = func(opcode: int, f: Dictionary, channel: int) -> void: _world.send_fields(opcode, f, channel)
		hud.player_frame.setup(units, my_guid)
		_show_death_state()  # we can enter the world dead or as a ghost


## Friend or enemy: in the world, on the maps and in its frame.
func _refresh_relation(e: EntityView) -> void:
	var of_creature: bool = e.fields["type"] in [Opcodes.ObjectType.OBJECT_CREATURE, Opcodes.ObjectType.OBJECT_NPC]
	e.relation = UnitRelation.of(e.fields, my_faction, creatures.get_template(e.fields["template_id"]) if of_creature else {})
	units.set_relation(e.guid, e.relation)


func _on_object_destroyed(guid: int) -> void:
	view.destroy_entity(guid)
	units.remove_unit(guid)
	quests.forget_giver(guid)
	if hud.target_frame.guid == guid:
		_set_target(0)


## SMSG_TELEPORT (17): the server puts us somewhere else. Place the
## character, forget the inputs it will never acknowledge and start the
## prediction again from there.
func _on_teleport(f: Dictionary) -> void:
	_travelling = f["cause"] == Opcodes.TeleportCause.TELEPORT_SHIP_CROSSING  # still on board
	_route.clear()
	if player == null:
		return
	if f["map_id"] != view.map_id:
		view.keep_only(f["map_id"], [])  # another map: its chunks will be announced
		systems.changed_map()
		hud.loading.begin(systems.dungeon.state.get("name", ""))
	elif player.position.distance_to(Vector2(f["x"], f["y"])) > FAR_AWAY:
		hud.loading.begin("")  # the other side of the sea: nothing of it is here yet
	player.teleport(Vector2(f["x"], f["y"]), f["facing"])
	player_view.set_local_position(player.position, player.facing)
	Log.info("world.teleported", {"cause": Opcodes.TeleportCause.find_key(f["cause"]), "map_id": f["map_id"]})


## What became of our passage (17).
func _on_ship(f: Dictionary) -> void:
	var text := tr(Opcodes.ShipResult.find_key(f["result"])).format({"s": f["seconds"]})
	match f["result"]:
		Opcodes.ShipResult.SHIP_PASSAGE: hud.errors.show_message(text, "gold")
		Opcodes.ShipResult.SHIP_DEPARTED:
			_travelling = true
			_route.clear()
			hud.errors.show_message(text, "gold")
		_: hud.errors.show_message(text)


## To the graveyard as a ghost, or to another map.
func _on_moved_by_death(at: Vector2, map_id: int) -> void:
	_on_teleport({"map_id": map_id, "x": at.x, "y": at.y, "facing": player.facing if player != null else 0,
		"cause": Opcodes.TeleportCause.TELEPORT_SERVER})


## Back to life, nearly always where our spirit is. The server may say it with
## inputs of ours still waiting, so this is a correction and not a teleport:
## taking us there at once threw us one or two steps back, and then forward.
func _on_resurrected(at: Vector2, map_id: int) -> void:
	if player == null or map_id != view.map_id:
		_on_moved_by_death(at, map_id)
		return
	player.settle(at)
	if player.last_correction > LocalPlayer.SMOOTH_CORRECTION_LIMIT:
		_route.clear()  # it started somewhere else
	Log.info("player.resurrected", {"correction": snappedf(player.last_correction, 0.01), "pending": player.pending.size()})


func _on_move_ack(fields: Dictionary) -> void:
	if player == null:
		return
	player.acknowledge(fields["sequence"], Vector2(fields["x"], fields["y"]), fields["speed"])
	if player.last_correction > 0.5:
		Log.info("move.corrected", {"distance": snappedf(player.last_correction, 0.01), "pending": player.pending.size()})


func _process(delta: float) -> void:
	controller.poll()
	creatures.poll()
	inventory.poll()
	if player == null:
		return
	player.running = (Input.is_key_pressed(KEY_SHIFT) or (Game.args.autorun and _autowalk_left > 0.0)) and not hud.blocks_movement()
	player.advance(delta, _input_direction)
	player_view.set_local_position(player.drawn_position(), player.facing)
	hud.minimap.player_position = player.position
	hud.player_position = player.position
	if loot.is_open():
		var corpse: EntityView = view.views.get(loot.loot["target_guid"])
		if corpse == null or player.position.distance_to(corpse.tile_position()) > LootController.CLOSE_RANGE:
			hud.loot_window.close()  # walked away: the window closes by itself (12)
	hud.map_window.player_position = player.position
	view.hovered_guid = _entity_at(view.get_global_mouse_position() / TerrainData.TILE_PIXELS)
	view.target_guid = hud.target_frame.guid
	view.notices = hud.errors.taken_area()
	view.usual_notices = hud.errors.usual_area()
	_update_status(delta)


## Keyboard first; otherwise follow the route to the clicked point.
func _input_direction() -> int:
	if hud.blocks_movement() or _travelling or _frozen or death.state == DeathController.State.DEAD:
		_route.clear()
		return 0
	if _autowalk_left > 0.0:
		_autowalk_left -= Movement.TICK_SECONDS
		return 3  # east
	var v := Input.get_vector("move_left", "move_right", "move_up", "move_down")
	if v != Vector2.ZERO:
		_route.clear()
		return Movement.direction_from_vector(v)
	while not _route.is_empty():
		var to: Vector2 = _route[0] - player.position
		if to.length() > 0.2:
			return Movement.direction_from_vector(to)
		_route.pop_front()
	return 0


func _unhandled_input(event: InputEvent) -> void:
	if event.is_action_pressed("ui_cancel") and hud.target_frame.guid != 0 and not hud.any_window_open():
		_set_target(0)  # Esc first clears the target (and stops attacking)
		get_viewport().set_input_as_handled()
	elif hud.handle_key(event):
		get_viewport().set_input_as_handled()
	elif event.is_action_pressed("target_next"):
		_target_next()
		get_viewport().set_input_as_handled()
	elif event is InputEventMouseButton and event.pressed and event.button_index == MOUSE_BUTTON_RIGHT and player != null:
		_right_click(view.get_global_mouse_position() / TerrainData.TILE_PIXELS)
	elif event is InputEventMouseButton and event.pressed and event.button_index == MOUSE_BUTTON_LEFT and player != null:
		get_viewport().gui_release_focus()  # from a name being written in a window
		var at := view.get_global_mouse_position() / TerrainData.TILE_PIXELS
		var clicked := _entity_at(at)
		if clicked != 0:
			_set_target(clicked)
		else:
			_route = Pathfinder.find_path(player.position, at, view.is_walkable)
			if _route.is_empty():
				hud.errors.show_message("WORLD_NO_PATH")


## The entity under the mouse (its body is drawn above its feet).
func _set_target(guid: int) -> void:
	hud.set_target(guid)
	combat.select(guid)


## Right click (as in WoW) attacks enemies and neutral creatures, talks to our
## NPCs and only selects anyone else. Whether we can attack, the server says.
func _right_click(at: Vector2) -> void:
	var clicked := _entity_at(at)
	if clicked == 0:
		return
	var e: EntityView = view.views[clicked]
	var type: int = e.fields["type"]
	if e.dead and e.lootable:
		if player.position.distance_to(e.tile_position()) <= LootController.OPEN_RANGE:
			loot.open(clicked)
		else:
			hud.errors.show_message("LOOT_TOO_FAR")
	elif e.relation in [UnitRelation.Kind.HOSTILE, UnitRelation.Kind.NEUTRAL]:
		if e.dead or e.ghost or death.state != DeathController.State.ALIVE:
			_set_target(clicked)
		else:
			hud.set_target(clicked)
			combat.attack(clicked)
	elif type == Opcodes.ObjectType.OBJECT_GAMEOBJECT:
		if player.position.distance_to(e.tile_position()) <= ProfessionController.GATHER_RANGE:
			systems.professions.gather(clicked)
		else:
			hud.errors.show_message("GATHER_TOO_FAR")
	elif type == Opcodes.ObjectType.OBJECT_NPC:
		_set_target(clicked)
		if MailController.is_mailbox(creatures.get_template(e.fields["template_id"])):
			if player.position.distance_to(e.tile_position()) <= MailController.RANGE:
				systems.mail.open(clicked)
			else:
				hud.errors.show_message("MAIL_TOO_FAR")
		elif quests.is_quest_giver(clicked):
			quests.hello(clicked)
		else:
			gossip.hello(clicked)  # also vendors, trainers and the spirit healer as a ghost
	else:
		_set_target(clicked)


## The server does not say which rule forbids it: for a living enemy player, we
## tell the ones of fights between players (05, decision 28).
func _on_attack_refused(text_key: String) -> void:
	var e: EntityView = view.views.get(hud.target_frame.guid)
	if text_key in ["SWING_CANT_ATTACK", "SPELL_FAILED_BAD_TARGET"] and e != null and not e.dead and not e.ghost \
			and e.fields["type"] == Opcodes.ObjectType.OBJECT_PLAYER and e.relation == UnitRelation.Kind.HOSTILE:
		text_key = "COMBAT_CANT_ATTACK_PLAYER"
	hud.errors.show_message(text_key)


## The window that goes with a gossip option (the server also gets the choice).
func _on_gossip_option(npc_guid: int, action: int) -> void:
	match action:
		Opcodes.GossipAction.GOSSIP_ACTION_OPEN_VENDOR: economy.open_vendor(npc_guid)
		Opcodes.GossipAction.GOSSIP_ACTION_OPEN_TRAINER: spells.trainer_list(npc_guid)
		Opcodes.GossipAction.GOSSIP_ACTION_OPEN_PROFESSION_TRAINER:
			if view.views.has(npc_guid):
				hud.extras.profession_trainer_window.show_trainer(npc_guid, view.views[npc_guid].fields["template_id"])
		Opcodes.GossipAction.GOSSIP_ACTION_BIND_HOME: support.bind_at(npc_guid)
		Opcodes.GossipAction.GOSSIP_ACTION_OPEN_FLIGHT_MASTER: support.ask_taxi(npc_guid)
		Opcodes.GossipAction.GOSSIP_ACTION_OPEN_SHIPS: support.ask_ships(npc_guid)
		Opcodes.GossipAction.GOSSIP_ACTION_SPIRIT_HEAL: death.spirit_healer(npc_guid)
		Opcodes.GossipAction.GOSSIP_ACTION_QUEST_LIST: quests.hello(npc_guid)


func _on_creature_template(entry: int) -> void:
	for guid in view.views:
		var e: EntityView = view.views[guid]
		if (e.fields["type"] == Opcodes.ObjectType.OBJECT_CREATURE or e.fields["type"] == Opcodes.ObjectType.OBJECT_NPC) and e.fields["template_id"] == entry:
			e.apply_creature_template(creatures.get_template(entry))
			_refresh_relation(e)


func _on_death_state(state: DeathController.State) -> void:
	if _was_corpse and player != null:
		player.forget_inputs()
	_was_corpse = state == DeathController.State.DEAD
	Log.info("player.death_state", {"state": DeathController.State.find_key(state)})
	_show_death_state()
	if state != DeathController.State.ALIVE:
		combat.stop()
		_set_target(0)


func _show_death_state() -> void:
	ghost_veil.set_on(death.state == DeathController.State.GHOST)
	if player_view != null:
		own_corpse.follow(death, player_view.fields)
		player_view.set_ghost(death.state == DeathController.State.GHOST)
		player_view.set_dead(death.state == DeathController.State.DEAD)


func _on_damage(f: Dictionary) -> void:
	systems.fx.show_damage(f, _show_damage)
	var attacker: EntityView = view.views.get(f["attacker_guid"])
	if attacker != null and f["spell_id"] == 0:
		attacker.show_combat_pose(true)


## When the blow or its spell arrives.
func _show_damage(f: Dictionary) -> void:
	var victim: EntityView = view.views.get(f["victim_guid"])
	if victim == null:
		return
	if f["amount"] > 0:
		victim.show_combat_pose(false)
	var crit: bool = f["critical"] == 1 or f["hit_result"] == Opcodes.AttackHitResult.HIT_CRIT
	FloatingText.spawn(view.entities, OverFeet.at(victim, OverFeet.DAMAGE), CombatController.damage_text(f),
		UiTheme.color(CombatFx.number_token(f, my_guid)), crit)


func _entity_at(tiles: Vector2) -> int:
	var best := 0
	var best_distance := CLICK_RADIUS
	for guid in view.views:
		if guid == my_guid:
			continue
		var e: EntityView = view.views[guid]
		var d := tiles.distance_to(e.tile_position() - Vector2(0, e.click_height))
		if e.body_rect().has_point(tiles * TerrainData.TILE_PIXELS):
			d = minf(d, CLICK_RADIUS / 2.0)  # on its body, however tall it is
		if d < best_distance:
			best = guid
			best_distance = d
	return best


## Tab: the nearest unit that is not the current target (WoW cycles by distance).
func _target_next() -> void:
	var candidates := []
	for guid in view.views:
		if guid == my_guid:
			continue
		var d: float = player.position.distance_to(view.views[guid].tile_position())
		if d <= TARGET_RANGE:
			candidates.append([d, guid])
	if candidates.is_empty():
		return
	candidates.sort()
	var current := hud.target_frame.guid
	var index := 0
	for i in candidates.size():
		if candidates[i][1] == current:
			index = (i + 1) % candidates.size()
	_set_target(candidates[index][1])


func _update_status(delta: float = 0.0) -> void:
	var loading := not view.chunk_built_at(player.position)
	# Only when entering or changing of map: after that, the chunks around are
	# prepared before the player reaches them.
	if hud.loading.active and systems.places.zone.get("name", "") != "" and hud.loading.place() == "":
		hud.loading.set_place(systems.places.zone["name"])
	hud.loading.update(not loading, systems.built_around(player.position), delta)
	if not hud.loading.active:
		systems.places.at(player.position, view.map_id)
		_update_hints()
	var size := TerrainData.CHUNK_SIZE
	Game.debug_info = {
		"pos": "%s · %s" % [UiKit.decimal(player.position.x, 2), UiKit.decimal(player.position.y, 2)],
		"chunk": "%d, %d" % [floori(player.position.x / size), floori(player.position.y / size)],
		"chunks": "%d (+%d)" % [view.chunks.size(), view.pending_chunks()],
		"entities": str(view.views.size()),
		"corrections": str(player.corrections),
		"build_ms": UiKit.decimal(view.last_build_ms, 2),
	}
	if not loading and not _ready_logged:
		_ready_logged = true
		Log.info("world.ready", {"chunks": view.chunks.size(), "from_cache": controller.chunks_from_cache,
			"downloaded": controller.chunks_downloaded, "entities": view.views.size(),
			"x": snappedf(player.position.x, 0.01), "y": snappedf(player.position.y, 0.01)})
		_autowalk_left = Game.args.autowalk_seconds
		_after_ready()


func _after_ready() -> void:
	if not Game.args.shots_directory.is_empty():
		await get_tree().create_timer(1.5).timeout
		await Game.take_shot("world_alone")
		chat.submit("Hola, ¿alguien para ir a la Brecha?")
		hud.battle_window.open()
		await get_tree().create_timer(0.5).timeout
	if await Game.take_shot("world"):
		hud.battle_window.close()
		hud.bags_window.open()
		hud.map_window.open()
		hud.map_window.position = Vector2(8, 56)
		hud.bags_window.position = Vector2(470, 120)
		await get_tree().create_timer(0.3).timeout
		await Game.take_shot("world_windows")
		Game.quit(0, "shots_done")


func _on_logout_response(fields: Dictionary) -> void:
	if fields["result"] != Opcodes.LogoutResult.LOGOUT_OK:
		hud.errors.show_message("WORLD_LOGOUT_%s" % Opcodes.LogoutResult.find_key(fields["result"]))
	elif fields["instant"] == 0:
		hud.errors.show_message("WORLD_LOGOUT_WAIT", "gold")
