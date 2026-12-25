extends Node
## Autoload "Audio": everything that sounds. It lives through the changes of
## screen, so the music does not stop between the login and the world. The
## world (WorldAmbience) says what fits; outside it, the music of the menu.
##   Audio.play("quest_done")
## The volumes are in AudioBuses.

var sfx: SfxPlayer
var music: MusicDirector
var layers: LoopLayers


func _ready() -> void:
	AudioBuses.apply_settings()
	sfx = SfxPlayer.new()
	music = MusicDirector.new()
	layers = LoopLayers.new()
	for part: Node in [sfx, music, layers]:
		add_child(part)
	add_child(UiSounds.new(sfx))
	music.piece_changed.connect(func(piece: String) -> void: Log.info("audio.music_changed", {"piece": piece}))
	SoundBank.preload_effects()
	menu()


func _exit_tree() -> void:
	music.stop_now()
	layers.stop_now()
	sfx.stop_all()
	SoundBank.finish()


## A sound of the interface, or of the world if it has a position (pixels).
func play(sound: String, at: Vector2 = SfxPlayer.NOWHERE) -> int:
	return sfx.play(sound, at)


## Out of the world: the screens before it.
func menu() -> void:
	music.want(AmbienceData.data()["menu"]["music"])
	layers.want(AmbienceData.data()["menu"]["ambience"])
	layers.want_places([])
