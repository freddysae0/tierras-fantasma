class_name WorldClock
extends RefCounted
## What time it is in the world: that of Madrid, as in the bells of the
## Breaches (AGENTS.md, decision 16), and the same for everybody. As in WoW,
## a day of the game is a real one ("hours_per_day" in data/ambience.json).
##
## The server says its time with the bell (SMSG_BATTLE_STATE: bell_at_utc and
## seconds_left). Until it does, the clock of this computer is used.

const HOUR := 3600
const DAY := 86400

## The clocks, replaceable in the tests: UTC of this computer and milliseconds
## that only go forward.
var local_utc: Callable = Time.get_unix_time_from_system
var ticks_msec: Callable = Time.get_ticks_msec

var _server_utc := 0.0
var _heard_at_msec := -1


func hear_server(battle_state: Dictionary) -> void:
	_server_utc = float(battle_state["bell_at_utc"]) - float(battle_state["seconds_left"])
	_heard_at_msec = ticks_msec.call()


func knows_server_time() -> bool:
	return _heard_at_msec >= 0


func utc() -> float:
	if knows_server_time():
		return _server_utc + (float(ticks_msec.call()) - _heard_at_msec) / 1000.0
	return local_utc.call()


## 0 to 24.
func hour() -> float:
	return hour_at(utc())


static func hour_at(at_utc: float) -> float:
	var hours := (at_utc + madrid_offset(int(at_utc))) / HOUR
	return fposmod(hours * 24.0 / float(AmbienceData.data()["day"]["hours_per_day"]), 24.0)


## Seconds that Madrid is ahead of UTC: two hours from the last Sunday of March
## to the last one of October, at 01:00 UTC; otherwise, one.
static func madrid_offset(at_utc: int) -> int:
	var year: int = Time.get_datetime_dict_from_unix_time(at_utc)["year"]
	var summer := at_utc >= _last_sunday(year, 3) and at_utc < _last_sunday(year, 10)
	return 2 * HOUR if summer else HOUR


## 01:00 UTC of the last Sunday of a month of 31 days.
static func _last_sunday(year: int, month: int) -> int:
	var last := Time.get_unix_time_from_datetime_dict({"year": year, "month": month, "day": 31, "hour": 1, "minute": 0, "second": 0})
	return last - int(Time.get_datetime_dict_from_unix_time(last)["weekday"]) * DAY
