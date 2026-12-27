class_name CharacterFace
extends RefCounted
## The face of a character: the eyes, brows and mouth it was created with, and
## what they do with each mood. It only says the shape; CharacterPuppet draws it.

enum Mood { CALM, FIERCE, FOCUSED, PAINED, TIRED, HAPPY, SURPRISED, SLEEPY, DEAD }

const SECONDS := 0.07  # how fast one mood becomes another
## Numbers of a shape, all of them from 0 to 1 or in pixels of the drawing:
## big, tall: of the eye; lid: how closed it is, from its rest (0) to shut (1) or wide open (-1); slant: of the lid and the brow,
## positive when angry, negative when sad; brow_up, arch, thick, long: of the
## brow; wide, curve (positive smiles), skew, open, teeth: of the mouth.
const PLAIN := {"big": 1.0, "tall": 1.0, "lid": 0.0, "slant": 0.0, "brow_slant": 0.0, "brow_up": 0.0,
		"arch": 0.8, "thick": 1.0, "long": 1.0, "wide": 1.0, "curve": 0.0, "skew": 0.0, "open": 0.0, "teeth": 0.0}
const EYES: Array[Dictionary] = [
	{},  # round
	{"lid": 0.38, "tall": 0.95},  # sleepy
	{"lid": 0.26, "slant": 0.55, "tall": 0.92},  # stern
	{"big": 1.12, "tall": 1.06, "lid": -0.6},  # wide open
	{"big": 0.74, "tall": 0.8},  # small
	{"lid": 0.22, "slant": -0.5, "big": 1.04, "tall": 0.95},  # gentle
]
const BROWS: Array[Dictionary] = [
	{},  # soft
	{"arch": 0.1, "thick": 1.55, "long": 1.1},  # thick and straight
	{"brow_slant": 0.75, "thick": 1.15, "arch": 0.4},  # frowning
	{"arch": 1.9, "thick": 0.7, "brow_up": 0.7},  # thin and arched
	{"brow_slant": -0.7, "arch": 0.5},  # worried
	{"arch": 0.5, "thick": 1.7, "long": 0.65},  # short
]
const MOUTHS: Array[Dictionary] = [
	{"curve": 0.1},  # calm
	{"curve": 1.0},  # smile
	{"curve": -0.9, "wide": 0.95},  # sullen
	{"curve": 0.5, "skew": 1.0},  # to one side
	{"curve": -0.2, "wide": 0.5},  # small
	{"curve": 1.0, "wide": 1.3, "open": 0.5, "teeth": 0.8},  # grin
]
## What each mood adds to the face, and what it sets, whatever the face is.
const ADDS := {
	Mood.FIERCE: {"brow_slant": 1.0, "slant": 0.4, "lid": 0.12, "brow_up": -0.6},
	Mood.FOCUSED: {"brow_slant": 0.55, "lid": 0.2, "brow_up": -0.3},
	Mood.PAINED: {"brow_slant": -0.9, "lid": 0.55, "brow_up": 0.2},
	Mood.TIRED: {"brow_slant": -0.6, "lid": 0.3, "slant": -0.3},
	Mood.HAPPY: {"brow_up": 0.9, "arch": 0.5},
	Mood.SURPRISED: {"brow_up": 1.5, "arch": 0.6, "big": 0.1, "lid": -1.0},
	Mood.SLEEPY: {"brow_up": 0.4, "lid": 0.5},
}
const SETS := {
	Mood.FIERCE: {"open": 0.75, "teeth": 1.0, "wide": 1.15, "curve": -0.5, "skew": 0.0},
	Mood.FOCUSED: {"open": 0.45, "teeth": 0.0, "wide": 0.7, "curve": 0.0, "skew": 0.0},
	Mood.PAINED: {"open": 0.55, "teeth": 1.0, "wide": 1.1, "curve": -0.9, "skew": 0.0},
	Mood.TIRED: {"open": 0.3, "teeth": 0.0, "wide": 0.7, "curve": -0.6, "skew": 0.0},
	Mood.HAPPY: {"open": 0.8, "teeth": 0.0, "wide": 1.2, "curve": 0.6, "skew": 0.0},
	Mood.SURPRISED: {"open": 0.8, "teeth": 0.0, "wide": 0.6, "curve": 0.0, "skew": 0.0},
	Mood.DEAD: {"lid": 1.0, "slant": 0.0, "open": 0.0, "teeth": 0.0, "wide": 0.8, "curve": -0.6, "skew": 0.0},
}

var mood := Mood.CALM
var shape := PLAIN.duplicate()
var _own := PLAIN.duplicate()
var _then := -1.0


## [param look]: the options of the character; one that is not there is the first.
func setup(look: Dictionary) -> void:
	_own = PLAIN.duplicate()
	for part: Array in [[EYES, "eyes"], [BROWS, "brows"], [MOUTHS, "mouth"]]:
		_own.merge(part[0][posmod(int(look.get(part[1], 0)), part[0].size())], true)
	_own["brow_slant"] += _own["slant"] * 0.35  # the brow goes with its eye
	shape = _own.duplicate()
	_then = -1.0


## The face at [param time]: it goes to its mood little by little. A gesture can
## open its mouth and shut its eyes, from 0 to 1 (a yawn).
func advance(time: float, mouth_open := 0.0, eyes_shut := 0.0) -> void:
	var aim := aim_of(mood)
	aim["lid"] = lerpf(aim["lid"], 1.0, eyes_shut)
	if mouth_open > 0.0:
		var yawn := smoothstep(0.0, 0.35, mouth_open)
		aim["open"] = maxf(aim["open"], mouth_open * 1.3)
		for part: Array in [["wide", 0.75], ["teeth", 0.0], ["curve", 0.0], ["skew", 0.0]]:
			aim[part[0]] = lerpf(aim[part[0]], part[1], yawn)
		aim["brow_up"] += 0.7 * yawn
	var share := 1.0 if _then < 0.0 or time < _then else 1.0 - exp(-(time - _then) / SECONDS)
	_then = time
	for key: String in aim:
		shape[key] = lerpf(shape[key], aim[key], share)


## The whole face with a mood.
func aim_of(which: Mood) -> Dictionary:
	var aim := _own.duplicate()
	var more: Dictionary = ADDS.get(which, {})
	for key: String in more:
		aim[key] += more[key]
	aim.merge(SETS.get(which, {}), true)
	aim["lid"] = clampf(aim["lid"], -1.0, 1.0)
	return aim
