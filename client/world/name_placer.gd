class_name NamePlacer
extends RefCounted
## Finds a place for the names over the heads and the numbers of the fight,
## every frame, so all of them can be read:
## - one name per place, and none over the face of somebody else. The one
##   that has no room is hidden until we get closer;
## - the targeted and the hovered ones always show: without room over the
##   head, the name goes under the feet, or up until it is free;
## - a number jumps over the names it would cross, and goes to one side of the
##   face of a person, where it could not be read;
## - nothing is written under the messages at the top centre (ErrorText): a
##   number goes to the nearest side of them, and the names that always show
##   never use the place where they come out, so they do not move with them.

## Pixels around the screen where names are still looked after.
const MARGIN := 128.0
## Under the feet, in pixels.
const BELOW := 6.0
## A text or a name sent to one side of the messages only changes to the other
## if it is this much nearer.
const KEEP_SIDE := 12.0
## How far to one side a text under the messages goes to make room for another.
const MAX_ASIDE := 60.0
## Between two texts side by side: "12" and "9" must not read "129".
const ASIDE_GAP := 8.0


## [param views]: guid -> EntityView. [param screen]: what the camera sees.
## [param notices]: what the messages cover now, and [param usual_notices]
## where they come out; empty if there are none.
static func place(views: Dictionary, hovered_guid: int, target_guid: int, screen: Rect2, texts: Array,
		notices := Rect2(), usual_notices := Rect2()) -> void:
	var area := screen.grow(MARGIN)
	var order := []
	var faces := {}  # guid -> Rect2
	var people: Array[Rect2] = []  # eyes and mouth of the characters
	for guid in views:
		var e: EntityView = views[guid]
		e.highlighted = guid == hovered_guid or guid == target_guid
		var near := area.has_point(e.position)
		if near and e.has_face():
			faces[guid] = e.face_rect()
			if e.is_character():
				people.append(e.face_rect().grow_individual(-2.0, -8.0, -2.0, 0.0))
		if not e.wants_label() or not (near or e.highlighted):
			e.set_label_visible(false)
			continue
		# Our target first: two highlighted names can also want the same place.
		var rank := e.position.distance_squared_to(screen.get_center())
		order.append([-2.0 if guid == target_guid else (-1.0 if e.highlighted else rank), guid])
	order.sort_custom(func(a: Array, b: Array) -> bool: return a[0] < b[0])
	var shown: Array[Rect2] = []
	for entry in order:
		var e: EntityView = views[entry[1]]
		if e.highlighted:
			var taken := shown + _only_real([notices, usual_notices])
			for guid in faces:
				if guid != entry[1]:
					taken.append(faces[guid])
			e.move_label(_room_for(e, taken))
		elif e.label_shift != 0.0:
			e.move_label(0.0)
		var rect := e.label_rect().grow(1.0)
		var shows := e.highlighted or (_first_touching(rect, shown + _only_real([notices])) < 0 and not _covers_a_face(rect, faces, entry[1]))
		e.set_label_visible(shows)
		if shows:
			shown.append(rect)
	_place_texts(texts, shown, people, notices)


## Without the empty ones: a rectangle of no size also "touches" what is around it.
static func _only_real(rects: Array[Rect2]) -> Array[Rect2]:
	return rects.filter(func(r: Rect2) -> bool: return r.has_area())


static func _covers_a_face(rect: Rect2, faces: Dictionary, own_guid: int) -> bool:
	for guid in faces:
		if rect.intersects(faces[guid]) and guid != own_guid:
			return true
	return false


## How far from its usual place a name that has to show goes, in pixels.
static func _room_for(e: EntityView, taken: Array) -> float:
	var usual := e.label_rect().grow(1.0)
	usual.position.y -= e.label_shift
	# Once moved, it only comes back with some room to spare: it does not flicker.
	if _first_touching(usual.grow(3.0 if e.label_shift != 0.0 else 0.0), taken) < 0:
		return 0.0
	var below := usual
	below.position.y = e.position.y + BELOW
	if _first_touching(below, taken) < 0:
		return below.position.y - usual.position.y
	# The nearest free place, up or down; it keeps the side where it is.
	var up := usual.position.y - _lifted(usual, taken).position.y
	var down := _lowered(below, taken).position.y - below.position.y
	if down < up + KEEP_SIDE * signf(e.label_shift):
		return below.position.y + down - usual.position.y
	return -up


static func _place_texts(texts: Array, names: Array[Rect2], people: Array[Rect2], notices: Rect2) -> void:
	# From the lowest, the newest one: the older ones make room for it.
	texts.sort_custom(func(a: FloatingText, b: FloatingText) -> bool: return a.position.y > b.position.y)
	var taken := names + _only_real([notices])
	var wider: Array[Rect2] = []  # the texts already placed, with the gap at their sides
	for text: FloatingText in texts:
		var rect := text.text_rect()
		var push := _push_out(rect, text.pushed, notices)
		text.position.y += push - text.pushed
		rect.position.y += push - text.pushed
		text.pushed = push
		var face := _first_touching(rect, people)
		if face >= 0:
			var aside := (people[face].size.x + rect.size.x) / 2.0 + 1.0
			var apart := rect.get_center().x - people[face].get_center().x
			var shift := (aside if apart >= 0.0 else -aside) - apart
			text.position.x += shift
			rect.position.x += shift
		if text.pushed > 0.0:  # the messages are right over it
			var shift := _aside(rect, taken + people)
			text.position.x += shift
			rect.position.x += shift
		var free := _lifted(rect, taken + wider)
		if free != rect:
			text.position.y += free.position.y - rect.position.y
			text.pushed = 0.0  # another text or a name sent it there
		taken.append(free)
		# A pixel less, so the one that _aside has just moved stays in its row.
		wider.append(free.grow_individual(ASIDE_GAP - 1.0, 0.0, ASIDE_GAP - 1.0, 0.0))


## How far from its way a text has to be so the messages do not cover it, now
## that it is [param pushed] pixels away: above them or below, the nearest.
static func _push_out(rect: Rect2, pushed: float, notices: Rect2) -> float:
	var way := rect
	way.position.y -= pushed
	if not notices.has_area():
		return pushed  # it stays where it is
	if not way.intersects(notices):
		return 0.0
	var up := way.end.y - notices.position.y
	var down := notices.end.y - way.position.y
	return down if down < up + KEEP_SIDE * signf(pushed) else -up


## The same rectangle, moved up until it touches none of the others.
static func _lifted(rect: Rect2, taken: Array) -> Rect2:
	var touching := _first_touching(rect, taken)
	while touching >= 0:
		rect.position.y = taken[touching].position.y - rect.size.y - 0.5
		touching = _first_touching(rect, taken)
	return rect


## The same rectangle, moved down until it touches none of the others.
static func _lowered(rect: Rect2, taken: Array) -> Rect2:
	var touching := _first_touching(rect, taken)
	while touching >= 0:
		rect.position.y = taken[touching].end.y + 0.5
		touching = _first_touching(rect, taken)
	return rect


## How far to its right or to its left there is room; 0 if it is too far.
static func _aside(rect: Rect2, taken: Array) -> float:
	var best := INF
	for side: float in [1.0, -1.0]:
		var moved := rect
		var touching := _first_touching(moved, taken)
		while touching >= 0 and absf(moved.position.x - rect.position.x) <= MAX_ASIDE:
			var other: Rect2 = taken[touching]
			moved.position.x = other.end.x + ASIDE_GAP if side > 0.0 else other.position.x - rect.size.x - ASIDE_GAP
			touching = _first_touching(moved, taken)
		var shift := moved.position.x - rect.position.x
		if touching < 0 and absf(shift) < absf(best):
			best = shift
	return best if absf(best) <= MAX_ASIDE else 0.0


static func _first_touching(rect: Rect2, others: Array) -> int:
	for i in others.size():
		if rect.intersects(others[i]):
			return i
	return -1
