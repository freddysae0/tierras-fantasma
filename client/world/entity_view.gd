class_name EntityView
extends Node2D
## A character or creature in the world: its puppet, its name and its marks.
## Remote entities are drawn about 100 ms behind the server, interpolating
## between the last positions received, so they move smoothly even with
## irregular packets. The local player is moved by LocalPlayer instead.
##
## It stands on a ground seen at a slant (WorldTilt), so it is stretched back:
## its own measures are in pixels of its drawing, not of the world.

const LITTLE_LIFE := 0.3  # part of its life under which it looks worn out
const INTERPOLATION_DELAY_MS := 100.0
const MAX_SNAPSHOTS := 20
const TICK_MS := Movement.TICK_SECONDS * 1000.0
## The server only sends positions while a unit moves. After this long without
## any it was standing still, not walking slowly towards the next one.
const STANDING_MS := TICK_MS * 4
## Further than this (tiles) between two positions is a teleport.
const TELEPORT_DISTANCE := 5.0
## If the positions come late, catch up at most this many times its own speed.
const CATCH_UP := 2.0

## The light of the world now (WorldAmbience). What this node draws itself, the
## quest marker and the ripples, has none (DayNight.unlit()): the ripples take it from here.
static var light := Color.WHITE

var guid := 0
var fields := {}
var is_local := false
var _preview: Node2D  # CharacterPuppet, CreaturePuppet or NodeSprite: all have facing and moving
var _name_label: Label
var _snapshots: Array = []  # [local msec, Vector2 tiles, facing]
var _last_tick := -1
var _drawn := Vector2.ZERO  # tiles
## The art is put on later by the world, a little per frame (WorldView).
var _deferred := false
var _needs_art := false
## How many times its art has been put on: 0, still waiting for it.
var art_version := 0
var _look := {}  # what the art is chosen with: the fields, or the NPC's outfit
var _sprite_key := ""
var _tint := Color.WHITE  # of the living unit (the spirit healer is translucent)
## Positions change every server tick (50 ms) but frames are drawn at 60 fps:
## a unit counts as walking while it moved in the last MOVING_HOLD_MS, so the
## walk animation does not flicker between standing and walking frames.
const MOVING_HOLD_MS := 150
var _last_moved_msec := -100000
var dead := false
var _health_known := false
var lootable := false
var _loot_sparkle: LootSparkle
var ghost := false
## What it is to us (the world screen knows): the colour of its name.
var relation := UnitRelation.Kind.NONE:
	set(kind):
		relation = kind
		if _name_label != null:
			_name_label.modulate = UnitRelation.color(kind)
const GHOST_TINT := Color(0.75, 0.85, 1.0, 0.85)
## The dead: darker than the living, but still with their own colours. That they
## lie on the ground is what tells them apart.
const DEAD_TINT := Color(0.7, 0.7, 0.74)
## A ghost's opacity (times that of the tint), how much it changes, and how
## long each breath takes.
const GHOST_OPACITY := 0.62
const GHOST_BREATH := 0.14
const GHOST_BREATH_SECONDS := 4.0
## Quest giver marker ("!" or "?", colour token), empty if none (16).
var quest_marker: Array = []
var _quest_sign: QuestSign
## In the water, swimming or wading by the shore: the lower body is hidden as
## if under the water, with ripples around; set by the world every frame.
var swimming := false
var _water := 0.0  # how much water there is under the feet (WorldView.water_at)
## Height of the body hidden under the water, in pixels.
const SUBMERGE_PX := 14
## Where the water begins (the shore is drawn at 0.5), and how far from there
## one has to go to be in or out: standing on the very edge does not flicker.
const SHORE := 0.5
const SHORE_MARGIN := 0.03
const RIPPLE_STEPS := 16  # straight lines in half a ring
## The ragged edge of the shore reaches up to 0.68 of the mix of water_at().
const RIPPLE_WATER := 0.72
## func(tiles: Vector2) -> float: water drawn at a point (WorldView.water_at).
var water_at: Callable
var _water_depth := SUBMERGE_PX
var _clip := Control.new()
var _shadow_layer: Node
## Its drawing is an object of the map (a mailbox): here, only its name.
var is_object := false
var ship: ShipView  # null for everything that is not a ship
## On the deck of one: it is the ship that moves, and there is no water under the feet.
var on_board := false
## Middle of the body over the feet, in tiles: where a click looks for it.
var click_height := 0.5
## Under the mouse or targeted: the name shows its title (<Banquera>) and a
## gathering node shows its name at all (set by the world every frame).
var highlighted := false:
	set(on):
		if on != highlighted:
			highlighted = on
			_refresh_label()
var _base_name := ""
var _title := ""
## Bottom of the name over what has no body (a gathering node), in pixels
## above the ground. The others have their own height (Puppet.body_size).
const NAME_BOTTOM := -54
const NAME_GAP := 4  # between a head and its name
## The box that cuts the body at the water line: bigger than any body.
const CLIP := Vector2(420, 360)
const LABEL_SIZE := Vector2(200, 32)
## How far the name is now from its usual place (NamePlacer).
var label_shift := 0.0


## [param deferred]: leave the art for needs_art() and put_art_on(), so many
## entities coming into sight do not stop a frame.
func setup(create_fields: Dictionary, local: bool, deferred: bool = false) -> void:
	fields = create_fields
	guid = create_fields["guid"]
	is_local = local
	name = "Entity_%d" % guid
	material = DayNight.unlit()
	var tiles := Vector2(create_fields["x"], create_fields["y"])
	scale = WorldTilt.UPRIGHT
	position = tiles * TerrainData.TILE_PIXELS
	_drawn = tiles
	_snapshots.append([_now_ms(), tiles, create_fields["facing"]])
	_look = create_fields
	_deferred = deferred
	match create_fields["type"]:
		Opcodes.ObjectType.OBJECT_CREATURE:
			_preview = CreaturePuppet.new()
		Opcodes.ObjectType.OBJECT_GAMEOBJECT:
			_preview = NodeSprite.new()
		_:
			_preview = CharacterPuppet.new()
			(_preview as Puppet).every_frame = local
	_preview.facing = create_fields["facing"]
	# The body is drawn inside a clipping box whose bottom edge is the water
	# line when swimming (Control.clip_contents also clips Node2D children).
	# Out of the water nothing is clipped: the soles are under the position.
	_clip.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_clip.position = Vector2(-CLIP.x / 2.0, -CLIP.y)
	_clip.size = CLIP
	add_child(_clip)
	_preview.position = Vector2(CLIP.x / 2.0, CLIP.y)
	_clip.add_child(_preview)
	# A creature's art comes with its template: until then, nothing is drawn.
	var has_template: bool = create_fields["type"] in [Opcodes.ObjectType.OBJECT_CREATURE, Opcodes.ObjectType.OBJECT_NPC] \
		and create_fields["template_id"] != 0
	if not (_deferred and has_template):
		_request_art()
	_name_label = Label.new()
	_name_label.auto_translate_mode = Node.AUTO_TRANSLATE_MODE_DISABLED
	_name_label.mouse_filter = Control.MOUSE_FILTER_IGNORE
	# The theme of the root does not go through a Node2D: the label has to receive it.
	_name_label.tree_entered.connect(func() -> void: _name_label.theme = get_tree().root.theme)
	_name_label.add_theme_font_size_override("font_size", UiTheme.size("font_small"))
	# Dark outline: the name reads on sand, stone and water alike.
	_name_label.add_theme_constant_override("outline_size", 4)
	_name_label.add_theme_color_override("font_outline_color", Color(0.05, 0.04, 0.03, 0.9))
	_name_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_name_label.vertical_alignment = VERTICAL_ALIGNMENT_BOTTOM
	_name_label.size = LABEL_SIZE
	move_label(0.0)
	# Names go above every body, not behind the next character (y-sort).
	_name_label.z_index = 50
	_name_label.modulate = UnitRelation.color(relation)
	_name_label.material = DayNight.unlit()  # as readable by night as by day
	add_child(_name_label)
	_base_name = create_fields["name"]
	_refresh_label()


func _request_art() -> void:
	_needs_art = true
	if not _deferred:
		put_art_on()


## The phase of the fight against it (0: none): some bosses change with it.
func set_phase(phase: int) -> void:
	var creature := _preview as CreaturePuppet
	if creature == null or creature.phase == phase:
		return
	creature.phase = phase
	if CreaturePuppet.changes_in(fields["template_id"]):
		_request_art()


## Whether the art has to be put on (or changed).
func needs_art() -> bool:
	return _needs_art


func put_art_on() -> void:
	_needs_art = false
	art_version += 1
	if _preview is CreaturePuppet:
		(_preview as CreaturePuppet).setup_creature(fields["template_id"], _sprite_key)
	elif _preview is CharacterPuppet:
		(_preview as CharacterPuppet).setup(_race_for(fields), _look)
	else:
		(_preview as NodeSprite).setup(fields["template_id"], fields["name"])
	if _shadow_layer != null:
		cast_shadow_in(_shadow_layer)
	if swimming:
		_update_waterline()
	if _name_label != null:
		move_label(label_shift)  # now we know how tall it is


## Where its shadow is drawn (WorldView): under everybody, not only under it.
func cast_shadow_in(layer: Node) -> void:
	_shadow_layer = layer
	var body := puppet()
	if art_version > 0 and body != null and body.shadow == null:
		body.cast_shadow_in(layer, self)
		_refresh_shadow()


## A spirit casts none, and under the water there is no ground.
func _refresh_shadow() -> void:
	var body := puppet()
	if body != null and body.shadow != null:
		body.shadow.cast = not ghost and not (swimming and not dead)


## What is drawn of it.
func puppet() -> Puppet:
	return (_preview as NodeSprite).puppet if _preview is NodeSprite else _preview as Puppet


## Whether this unit wants its name on screen (the world hides the ones that
## overlap a closer name). Our own name is not shown (as in WoW); gathering
## nodes only under the mouse.
func wants_label() -> bool:
	if is_local:
		return false
	if fields.get("type") == Opcodes.ObjectType.OBJECT_GAMEOBJECT:
		return highlighted
	return true


## Something of its drawing, in pixels of the world.
func _in_world(rect: Rect2) -> Rect2:
	return Rect2(position + rect.position * scale, rect.size * scale)


## Name rectangle in world pixels (the text, not the whole label box).
func label_rect() -> Rect2:
	var text_size := _name_label.get_minimum_size()
	return _in_world(Rect2(Vector2(-text_size.x / 2.0, _name_bottom() + label_shift / scale.y - text_size.y), text_size))


func _name_bottom() -> float:
	return -(_preview as Puppet).body_size.y - NAME_GAP if _preview is Puppet and art_version > 0 else float(NAME_BOTTOM)


## Puts the name [param shift] pixels of the world away from its usual place.
func move_label(shift: float) -> void:
	label_shift = shift
	_name_label.position = Vector2(-LABEL_SIZE.x / 2.0, _name_bottom() + shift / scale.y - LABEL_SIZE.y)


## Whether there is a face that the names of others should not cover.
func has_face() -> bool:
	return visible and not dead and not is_object and not _preview is NodeSprite


func is_character() -> bool:
	return _preview is CharacterPuppet and not _preview is CreaturePuppet


## Its whole body, in world pixels: where it can be clicked.
func body_rect() -> Rect2:
	var body := (_preview as Puppet).body_size if _preview is Puppet else Vector2(24, 24)
	return _in_world(Rect2(-body.x / 2.0, -body.y, body.x, body.y))


## The upper half of its body, in world pixels.
func face_rect() -> Rect2:
	var body := body_rect()
	return Rect2(body.position, body.size * Vector2(1.0, 0.5))


func set_label_visible(on: bool) -> void:
	_name_label.visible = on


## The title a player has chosen (20) goes with the name; 0, without one.
func wear_title(title_id: int) -> void:
	_base_name = FameController.titled(fields["name"], title_id, int(fields.get("body_type", 0)))
	_refresh_label()


func _refresh_label() -> void:
	if _name_label == null:
		return
	_name_label.text = _base_name + ("\n" + _title if highlighted and _title != "" else "")


static func _now_ms() -> float:
	return Time.get_ticks_usec() / 1000.0


## A new server position (SMSG_MOVE_UPDATE): where it was at [param at_ms]
## (local clock, see WorldView), tick [param server_tick]. Without them, now.
func push_snapshot(x: float, y: float, facing: int, server_tick: int = -1, at_ms: float = -1.0) -> void:
	if server_tick >= 0:
		if server_tick <= _last_tick:
			return  # the unreliable channel gave us an older one
		_last_tick = server_tick
	var to := Vector2(x, y)
	var last: Array = _snapshots.back()
	# A dead player that goes somewhere is a spirit (the last step before
	# dying can arrive late).
	if dead and is_character() and to.distance_to(tile_position()) > 1.0:
		set_dead(false)
		set_ghost(true)
	var at := maxf(at_ms if at_ms >= 0.0 else _now_ms(), last[0] + 1.0)
	if to.distance_to(last[1]) > TELEPORT_DISTANCE:
		_snapshots.clear()
		_drawn = to
	elif at - last[0] > STANDING_MS:
		_snapshots.append([at - TICK_MS, last[1], last[2]])
	_snapshots.append([at, to, facing])
	if _snapshots.size() > MAX_SNAPSHOTS:
		_snapshots.pop_front()


## Local player: placed directly from the prediction.
func set_local_position(tiles: Vector2, facing: int) -> void:
	_place(tiles * TerrainData.TILE_PIXELS)
	_preview.facing = facing


func _process(delta: float) -> void:
	_breathe(delta)
	if swimming:
		queue_redraw()
		if dead:  # rocked by the water
			_clip.position.y = -CLIP.y + sin(Time.get_ticks_msec() / 600.0)
	if is_local or _snapshots.is_empty() or dead:
		return
	var render_time := _now_ms() - INTERPOLATION_DELAY_MS
	var from: Array = _snapshots[0]
	var to: Array = _snapshots[0]
	for s in _snapshots:
		if s[0] <= render_time:
			from = s
		else:
			to = s
			break
	if to == from or to[0] == from[0]:
		to = from
	var t := 0.0 if to == from else clampf(float(render_time - from[0]) / float(to[0] - from[0]), 0.0, 1.0)
	var tiles: Vector2 = (from[1] as Vector2).lerp(to[1], t)
	var pace: float = fields.get("speed", 0.0)
	if to != from:
		pace = maxf(pace, (from[1] as Vector2).distance_to(to[1]) / (to[0] - from[0]) * 1000.0)
	_drawn = _drawn.move_toward(tiles, maxf(pace, 1.0) * CATCH_UP * delta)
	_place(_drawn * TerrainData.TILE_PIXELS)
	_preview.facing = to[2]


func _place(new_position: Vector2) -> void:
	var now := Time.get_ticks_msec()
	if _preview is Puppet:
		var step := new_position - position
		_preview.walked += step.length()
		_preview.head_for(step, get_process_delta_time())
	if new_position != position:
		_last_moved_msec = now
	position = new_position
	_preview.moving = now - _last_moved_msec < MOVING_HOLD_MS and not on_board
	if ship != null:
		ship.facing = _preview.facing
		ship.moving = _preview.moving


## A character without a race (NPCs): human for the Seal and neutral, orc for the Veil.
static func _race_for(f: Dictionary) -> int:
	if int(f["race_id"]) > 0:
		return f["race_id"]
	return 5 if int(f["faction"]) == GameData.FACTION_VEIL else 1


## Hair of each trade; its clothes are in data/characters_cartoon.json.
const NPC_HAIR := {"guard": [0, 0], "vendor": [3, 2], "banker": [1, 0], "innkeeper": [4, 3],
	"trainer": [5, 1], "profession_trainer": [2, 2], "flight_master": [3, 3], "ship_captain": [4, 1], "spirit_healer": [2, 3]}


## Creature template info (08): the real name, subname and art (creatures)
## or outfit (NPCs). Empty if the server does not know it: the provisional look.
func apply_creature_template(t: Dictionary) -> void:
	if t.is_empty():
		_request_art()
		return
	var sprite_key: String = t.get("sprite_key", "")
	var is_ship := sprite_key == ShipView.SPRITE_KEY
	if is_ship and ship == null:
		ship = ShipView.new()
		add_child(ship)
	is_object = is_ship or MailController.is_mailbox(t)
	_clip.visible = not is_object
	if is_ship:
		_request_art()
	elif is_object:
		click_height = 0.85  # the box is on top of its post
	elif is_character() and sprite_key.begins_with("npc/"):
		var trade := sprite_key.get_file()
		for suffix in ["_seal", "_veil", "_neutral"]:
			trade = trade.trim_suffix(suffix)
		var look := fields.duplicate()
		if NPC_HAIR.has(trade):
			look["hair_style"] = NPC_HAIR[trade][0]
			look["hair_color"] = NPC_HAIR[trade][1]
		look["outfit"] = trade
		_look = look
		_request_art()
		if trade == "spirit_healer":
			_tint = Color(0.75, 0.85, 1.0, 0.7)
			_clip.self_modulate.a = _tint.a
			_fade_as_one(true)
			_refresh_tint()
	elif _preview is CreaturePuppet:
		_sprite_key = sprite_key
		_request_art()
	else:
		_request_art()
	_base_name = t["name"]
	var parts: Array[String] = []
	if String(t.get("subname", "")) != "":
		parts.append("<%s>" % t["subname"])
	var rank_key: String = CreatureCache.RANK_KEYS.get(int(t.get("rank", 0)), "")
	if rank_key != "":
		parts.append("(%s)" % tr(rank_key))
	_title = " ".join(parts)
	_refresh_label()


func show_combat_pose(attacking: bool) -> void:
	if not _preview is Puppet:
		return
	if attacking:
		(_preview as Puppet).action.attack()
	else:
		(_preview as Puppet).action.hurt()


## Starts a spell that takes [param seconds]: the arms stay up until
## release_cast() or interrupt_cast().
func show_cast(seconds: float) -> void:
	if _preview is Puppet:
		(_preview as Puppet).action.cast(seconds)


## The spell goes off: lowers the arms, or the whole gesture if it was instant.
func release_cast() -> void:
	if _preview is Puppet:
		var action := (_preview as Puppet).action
		if action.is_holding():
			action.release()
		else:
			action.cast()


func interrupt_cast() -> void:
	if _preview is Puppet and (_preview as Puppet).action.is_holding():
		(_preview as Puppet).action.stop()


## Health of another unit (03). Without any it is dead: for creatures, this is
## all the server says. If it is the first we know of it, it already was.
func set_health(health: int) -> void:
	if health <= 0 and not ghost:
		set_dead(true, not _health_known)
	elif health > 0 and (dead or ghost):
		set_ghost(false)
		set_dead(false)
	_health_known = true


## How much of its life is left, from 0 to 1: with little, its face shows it.
func set_life_left(part: float) -> void:
	if _preview is CharacterPuppet:
		(_preview as CharacterPuppet).mood = CharacterFace.Mood.TIRED if part <= LITTLE_LIFE else CharacterFace.Mood.CALM


## Dead units lie on the ground (07); a corpse we can loot sparkles (12).
func set_dead(is_dead: bool, at_once: bool = false) -> void:
	dead = is_dead
	_refresh_tint()
	if _preview is Puppet and dead:
		(_preview as Puppet).action.die(at_once)
	elif _preview is Puppet and (_preview as Puppet).action.kind == UnitAction.Kind.DEATH:
		(_preview as Puppet).action.stop()
	_preview.moving = false
	_update_waterline()
	queue_redraw()


func set_lootable(can_loot: bool) -> void:
	lootable = can_loot
	if lootable and _loot_sparkle == null:
		_loot_sparkle = LootSparkle.new()
		add_child(_loot_sparkle)
	elif not lootable and _loot_sparkle != null:
		_loot_sparkle.queue_free()
		_loot_sparkle = null


## A ghost (07): pale and translucent. It comes and goes little by little,
## with the rest of the afterlife (GhostVeil).
func set_ghost(is_ghost: bool) -> void:
	if is_ghost != ghost:
		ghost = is_ghost
		# The whole body fades as one drawing: with each piece on its own, the
		# legs show through the tunic and all together they look solid.
		_fade_as_one(true)
	_refresh_tint()
	_refresh_shadow()


## How solid a ghost is goes slowly up and down, like a breath.
func _breathe(delta: float) -> void:
	var wanted := 1.0 if dead else _tint.a
	if ghost:
		wanted = GHOST_TINT.a * GHOST_OPACITY * (1.0 + GHOST_BREATH / GHOST_OPACITY * sin(Time.get_ticks_msec() / 1000.0 * TAU / GHOST_BREATH_SECONDS))
	if _clip.self_modulate.a != wanted:
		_clip.self_modulate.a = move_toward(_clip.self_modulate.a, wanted, delta / GhostVeil.FADE_SECONDS)
		if not ghost and _clip.self_modulate.a == 1.0:
			_fade_as_one(false)


## What CanvasGroup does, on the node we already have.
func _fade_as_one(on: bool) -> void:
	RenderingServer.canvas_item_set_canvas_group_mode(_clip.get_canvas_item(),
		RenderingServer.CANVAS_GROUP_MODE_TRANSPARENT if on else RenderingServer.CANVAS_GROUP_MODE_DISABLED, 10.0, true, 10.0, false)
	if not on:
		_clip.queue_redraw()  # forgets the picture of the group


func _refresh_tint() -> void:
	# Only the colour: how solid it is belongs to the whole (_breathe).
	_preview.modulate = Color(DEAD_TINT if dead else (GHOST_TINT if ghost else _tint), 1.0)


func set_swimming(on: bool) -> void:
	set_water(1.0 if on else 0.0)


## [param amount]: 0 on land, 1 where you swim; in between, by the shore, the
## feet go under little by little.
func set_water(amount: float) -> void:
	if amount == _water:
		return
	_water = amount
	var on := amount > SHORE + (-SHORE_MARGIN if swimming else SHORE_MARGIN)
	if on or swimming:
		swimming = on
		_update_waterline()
		queue_redraw()


func _update_waterline() -> void:
	_water_depth = SUBMERGE_PX
	if _preview is CreaturePuppet:
		_water_depth = mini(SUBMERGE_PX, (_preview as CreaturePuppet).water_depth())
	# At the very shore only the soles, which are under the position. It grows
	# slower than the distance to the land, or the cut would show on the grass.
	_water_depth = roundi(_water_depth * clampf(inverse_lerp(SHORE, 1.0, _water), 0.0, 1.0))
	# The dead lie on the surface: cutting them would leave only their boots.
	var sunk := swimming and not dead
	if _preview is CharacterPuppet:
		(_preview as CharacterPuppet).gestures_on = not swimming  # nobody squats in the water
	_clip.size.y = CLIP.y - (_water_depth if sunk else 0)
	_clip.clip_contents = sunk
	_clip.position.y = -CLIP.y
	_refresh_shadow()


func set_quest_marker(marker: Array) -> void:
	quest_marker = marker
	_quest_sign = QuestSign.update(_quest_sign, self, marker,
		func() -> float: return _name_bottom() + label_shift - _name_label.get_minimum_size().y)


func _draw() -> void:
	if swimming and dead:
		_draw_ripples(1500.0, 0.6, 0.6)  # around the floating body
	elif swimming:
		# Ripples on the water line, pulsing; fainter behind the body.
		_draw_ripples(300.0, 0.7, 0.35)


## Two rings that open, one after the other, every [param period] msec.
func _draw_ripples(period: float, front_alpha: float, back_alpha: float) -> void:
	for i in 2:
		var grow := fmod(Time.get_ticks_msec() / period + i * 0.5, 1.0)
		for front: bool in [true, false]:
			var lines := ripple_lines(grow, front)
			if not lines.is_empty():
				draw_multiline(lines, Color(0.85 * light.r, 0.95 * light.g, light.b, (front_alpha if front else back_alpha) * (1.0 - grow)), 1.0)


## Half a ring on the water (its front, under the body, or its back), opened
## from 0 to 1: pairs of points around our position. None goes over the land.
func ripple_lines(grow: float, front: bool) -> PackedVector2Array:
	var center := Vector2(0, -_water_depth + 1)
	var radius := Vector2.ONE * (9.0 + grow * 6.0)
	var gap := 0.05 * PI  # at both sides of the body
	if dead:
		var wide := 18.0
		if _preview is CreaturePuppet:  # seen from the front, half as long
			wide = maxf(12.0, (_preview as Puppet).body_size.x * (0.5 if _preview.facing in [1, 2] else 0.35))
		center = Vector2(0, -8)
		radius = Vector2(1.0, 0.6) * (wide + grow * 10.0)
		gap = 0.0
	var from := gap if front else PI + gap
	var lines := PackedVector2Array()
	for i in RIPPLE_STEPS:
		var a := center + Vector2.from_angle(lerpf(from, from + PI - gap * 2.0, float(i) / RIPPLE_STEPS)) * radius
		var b := center + Vector2.from_angle(lerpf(from, from + PI - gap * 2.0, float(i + 1) / RIPPLE_STEPS)) * radius
		if _on_water(a) and _on_water(b):
			lines.append_array([a, b])
	return lines


func _on_water(offset: Vector2) -> bool:
	return not water_at.is_valid() or water_at.call((position + offset * scale) / TerrainData.TILE_PIXELS) >= RIPPLE_WATER


## A copy of its drawing, standing and facing us, for its portrait; null while
## its art has not arrived (art_version 0) or if it has none.
func portrait() -> Node2D:
	if not has_art():
		return null
	var copy: Node2D
	if _preview is CreaturePuppet:
		copy = CreaturePuppet.new()
		(copy as CreaturePuppet).phase = (_preview as CreaturePuppet).phase
		(copy as CreaturePuppet).setup_creature(fields["template_id"], _sprite_key)
	elif _preview is CharacterPuppet:
		copy = CharacterPuppet.new()
		(copy as CharacterPuppet).setup(_race_for(fields), _look)
	else:
		copy = NodeSprite.new()
		(copy as NodeSprite).setup(fields["template_id"], fields["name"])
	return copy


## Somebody who plays: in the interface it has its portrait (PortraitArt).
func is_player() -> bool:
	return int(fields.get("type", -1)) == Opcodes.ObjectType.OBJECT_PLAYER


## The portrait of a player, [param tall] pixels high. A dead one has its eyes shut.
func player_portrait(tall: float) -> Sprite2D:
	return PortraitArt.figure(_race_for(fields), _look, tall, dead or ghost)


## Whether it is drawn with its own art, not with the provisional figure.
func has_art() -> bool:
	if _preview is Puppet:
		return art_version > 0 and not (_preview as Puppet).provisional
	return not (_preview as NodeSprite)._provisional


## The position in tiles where it is drawn now.
func tile_position() -> Vector2:
	return position / TerrainData.TILE_PIXELS
