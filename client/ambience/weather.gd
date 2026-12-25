class_name Weather
extends RefCounted
## What the weather is like in a zone at a moment. Nobody sends it: it comes
## out of the zone and the time, so everyone sees the same. The day is divided
## into slots of some minutes, and each zone draws one kind for each, with the
## odds of its climate (data/ambience.json).

const LIGHTNING_EVERY := 9  # seconds: at most one flash in each
const LIGHTNING_ODDS := 0.45
const FLASH_SECONDS := 0.35


## A number from 0 to 1 that only depends on the three given. Our own
## arithmetic, not hash(): it has to be the same in every version.
static func draw(a: int, b: int, c: int = 0) -> float:
	var h := 2166136261
	for value in [a, b, c]:
		for shift in [0, 8, 16, 24]:
			h = ((h ^ ((value >> shift) & 0xFF)) * 16777619) & 0xFFFFFFFF
	h = ((h ^ (h >> 15)) * 2246822519) & 0xFFFFFFFF
	h = ((h ^ (h >> 13)) * 3266489917) & 0xFFFFFFFF
	return float(h ^ (h >> 16)) / 4294967296.0


static func slot_seconds() -> int:
	return int(AmbienceData.data()["weather_slot_minutes"]) * 60


static func kind_in_slot(zone_id: int, slot: int) -> String:
	var climate: String = AmbienceData.zone(zone_id).get("climate", "mild")
	var odds: Dictionary = AmbienceData.data()["climates"][climate]
	var total := 0.0
	for kind in odds:
		total += odds[kind]
	var point := draw(zone_id, slot) * total
	for kind in odds:
		point -= odds[kind]
		if point < 0.0:
			return kind
	return "clear"


## {kind, strength}: strength goes up at the start and down at the end, unless
## the slot next to it has the same weather.
static func at(zone_id: int, utc: float) -> Dictionary:
	var size := slot_seconds()
	var slot := floori(utc / size)
	var kind := kind_in_slot(zone_id, slot)
	var into := utc - float(slot) * size
	var fade := float(AmbienceData.data()["weather_fade_seconds"])
	var strength := 1.0
	if into < fade and kind_in_slot(zone_id, slot - 1) != kind:
		strength = into / fade
	elif size - into < fade and kind_in_slot(zone_id, slot + 1) != kind:
		strength = (size - into) / fade
	return {"kind": kind, "strength": strength}


static func rules(kind: String) -> Dictionary:
	return AmbienceData.data()["weather"].get(kind, {})


## The light of a lightning at that moment, 0 to 1: one soft flash that fades,
## never several in a row.
static func lightning(zone_id: int, utc: float) -> float:
	var since := utc - lightning_time(zone_id, floori(utc / LIGHTNING_EVERY))
	return 1.0 - since / FLASH_SECONDS if since >= 0.0 and since < FLASH_SECONDS else 0.0


## When it strikes within a turn of LIGHTNING_EVERY seconds; INF if it does not.
static func lightning_time(zone_id: int, turn: int) -> float:
	if draw(zone_id, turn, 77) >= LIGHTNING_ODDS:
		return INF
	return (turn + draw(zone_id, turn, 78) * 0.9) * LIGHTNING_EVERY


## How far that one is, in seconds until its thunder is heard.
static func thunder_delay(zone_id: int, turn: int) -> float:
	return 0.4 + 3.0 * draw(zone_id, turn, 79)
