class_name WorldSystems
extends RefCounted
## The controllers of the world that came after the first ones: places,
## dungeons, bosses, warned areas, group and friends, trade, mail,
## professions, achievements, guild, fame, privacy and the first hints. The world screen creates one
## and closes it when leaving.

var creatures: CreatureCache
var places: PlacesState
var marks := MapMarks.new()
var fx := CombatFx.new()
var ground := GroundZones.new()
var encounter: EncounterController
var dungeon: DungeonController
var social: SocialController
var rolls: LootRolls
var trade: TradeController
var mail: MailController
var professions: ProfessionController
var achievements: AchievementController
var guild: GuildController
var fame: FameController
var privacy: PrivacyController
var hints := Hints.new()
var _all: Array = []


func _init(world: Transport, view: WorldView, units: UnitState, quests: QuestController, templates: CreatureCache, my_guid: int) -> void:
	creatures = templates
	places = PlacesState.new(world)
	encounter = EncounterController.new(world)
	dungeon = DungeonController.new(world)
	social = SocialController.new(world, my_guid)
	rolls = LootRolls.new(world)
	trade = TradeController.new(world)
	mail = MailController.new(world)
	professions = ProfessionController.new(world)
	achievements = AchievementController.new(world, my_guid)
	guild = GuildController.new(world, my_guid)
	fame = FameController.new(world, my_guid)
	privacy = PrivacyController.new(world)
	fame.title_shown.connect(_show_title.bind(view))
	marks.view = view
	marks.quests = quests
	marks.places = places
	fx.setup(world, view, units, my_guid)
	view.add_child(fx)
	encounter.changed.connect(_show_phase.bind(view))
	ground.setup(world)
	view.add_child(ground)
	view.move_child(ground, view.entities.get_index())  # on the terrain, under everybody
	_all = [places, encounter, dungeon, social, rolls, trade, mail, professions, achievements, guild, fame, privacy, fx, ground]
	guild.ask_roster()  # the server does not send it when entering


func close() -> void:
	for system in _all:
		system.close()
	MapMarks.forget_icons()


## The boss we fight looks as its phase says; without a fight, as always.
func _show_phase(view: WorldView) -> void:
	for guid: int in view.views:
		view.views[guid].set_phase(encounter.fight["phase"] if encounter.is_boss(guid) else 0)


func _show_title(guid: int, title_id: int, view: WorldView) -> void:
	if view.views.has(guid):
		view.views[guid].wear_title(title_id)


## Another map: nothing of the old one stays.
func changed_map() -> void:
	ground.clear()
	encounter.forget()


## 0 to 1: how much of the land around a point is ready to be seen.
func built_around(tiles: Vector2) -> float:
	var ready_chunks := 0
	for y in range(-1, 2):
		for x in range(-1, 2):
			ready_chunks += int(marks.view.chunk_built_at(tiles + Vector2(x, y) * TerrainData.CHUNK_SIZE))
	return ready_chunks / 9.0
