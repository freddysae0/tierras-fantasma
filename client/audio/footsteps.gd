class_name Footsteps
extends Node
## The steps of whoever walks near us: one for each cycle of its drawing, with
## the sound of the ground it is on. Running on dry ground raises dust.

const DUST_FROM := 5.0  # tiles per second: faster than this is running
const HEARD_TILES := 9.0
const SWIM_STROKE := 2.0  # steps that a stroke lasts
const JUMP_PIXELS := 64.0  # more than this in a frame is not walking

var view: WorldView
var creatures: CreatureCache
var sfx: SfxPlayer
var life: SmallLife

var _units := {}  # guid -> [last position, pixels since its last step, was in the water]


func _init(world_view: WorldView, creature_cache: CreatureCache, player: SfxPlayer, small_life: SmallLife) -> void:
	name = "Footsteps"
	view = world_view
	creatures = creature_cache
	sfx = player
	life = small_life


## The ground at a point, by its nearest corner: its id in terrain.json, or -1.
static func ground_at(world: WorldView, tiles: Vector2) -> int:
	var size := TerrainData.CHUNK_SIZE
	var chunk := Vector2i((tiles / size).floor())
	var piece: ChunkView = world.chunks.get("%d:%d" % [chunk.x, chunk.y])
	if piece == null:
		return -1
	var corner := Vector2i((tiles - Vector2(chunk * size)).round())
	return TerrainData.corner(piece.corners, corner.x, corner.y)


## The sound of walking there ("grass", "stone"…).
static func surface(ground: int) -> String:
	var steps: Dictionary = SoundBank.rules()["steps"]
	return steps.get(TerrainData.code(ground), steps["default"])


func _process(delta: float) -> void:
	var gone := _units.duplicate()
	for guid in view.views:
		var e: EntityView = view.views[guid]
		if e.position.distance_to(sfx.listener) > HEARD_TILES * TerrainData.TILE_PIXELS:
			continue
		gone.erase(guid)
		_walk(e, delta)
	for guid in gone:
		_units.erase(guid)


func _walk(e: EntityView, delta: float) -> void:
	var known: Array = _units.get(e.guid, [])
	if known.is_empty():
		_units[e.guid] = [e.position, 0.0, e.swimming]
		return
	var moved := e.position.distance_to(known[0])
	known[0] = e.position
	if e.swimming != known[2]:
		known[2] = e.swimming
		if moved < JUMP_PIXELS and not e.dead:
			sfx.play("splash" if e.swimming else "swim_out", e.position)
	if moved == 0.0 or moved > JUMP_PIXELS or e.dead or e.ghost or e.fields["type"] == Opcodes.ObjectType.OBJECT_GAMEOBJECT:
		return
	known[1] += moved
	var art := UnitVoice.art_of(e.fields, creatures.templates.get(e.fields["template_id"], {}))
	var cycle := CharacterPuppet.STRIDE if art == "" else maxf(CreaturePuppet.stride_of(art), 24.0)
	if e.swimming:
		cycle *= SWIM_STROKE
	if known[1] < cycle:
		return
	known[1] = fmod(known[1], cycle)
	if art != "" and not UnitVoice.has_steps(art):
		return
	var ground := ground_at(view, e.tile_position())
	var under := "water" if e.swimming else surface(ground)
	var sound: String = "swim" if e.swimming else SoundBank.rules()["steps_by_art"].get(art, "step_" + under)
	sfx.play(sound, e.position, 0.0 if e.is_local else float(SoundBank.rules()["others_db"]), 1.0, 1 if e.is_local else 0)
	if life != null and moved / maxf(delta, 0.001) > DUST_FROM * TerrainData.TILE_PIXELS and SoundBank.rules()["dusty"].has(under):
		life.raise_dust(e.position, TerrainData.color(ground).lightened(0.25))
