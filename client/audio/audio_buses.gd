class_name AudioBuses
extends RefCounted
## The channels of the sound (music, effects, ambience) and their volumes.

const BUSES: Array[StringName] = [&"Music", &"SFX", &"Ambience"]


static func create() -> void:
	for bus in BUSES:
		if AudioServer.get_bus_index(bus) == -1:
			AudioServer.add_bus()
			AudioServer.set_bus_name(AudioServer.bus_count - 1, bus)
			AudioServer.set_bus_send(AudioServer.bus_count - 1, &"Master")


## The volumes of Options. At 0 a channel is muted, not just very quiet; the
## switch of all the sound and --mute mute the general one.
static func apply_settings() -> void:
	create()
	var on: bool = Settings.get_value("audio", "enabled") and not Game.args.mute
	for pair in [[&"Master", "master"], [&"Music", "music"], [&"SFX", "sfx"], [&"Ambience", "ambience"]]:
		var bus := AudioServer.get_bus_index(pair[0])
		var volume: float = Settings.get_value("audio", pair[1])
		AudioServer.set_bus_volume_db(bus, linear_to_db(maxf(volume, 0.0001)))
		AudioServer.set_bus_mute(bus, volume <= 0.0 or (pair[0] == &"Master" and not on))
