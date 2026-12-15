class_name NamePlacer
extends RefCounted
## Finds a place for the names over the heads and the numbers of the fight,
## every frame, so all of them can be read:
## - one name per place, and none over the face of somebody else. The one
##   that has no room is hidden until we get closer;
## - the targeted and the hovered ones always show: without room over the
##   head, the name goes under the feet, or up until it is free;
## - a number jumps over the names it would cross, and goes to one side of the
##   face of a person, where it could not be read.

## Pixels around the screen where names are still looked after.
const MARGIN := 128.0
## Under the feet, in pixels.
const BELOW := 6.0


## [param views]: guid -> EntityView. [param screen]: what the camera sees.
static func place(views: Dictionary, hovered_guid: int, target_guid: int, screen: Rect2, texts: Array) -> void:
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
			var taken := shown.duplicate()
			for guid in faces:
				if guid != entry[1]:
					taken.append(faces[guid])
			e.move_label(_room_for(e, taken))
		elif e.label_shift != 0.0:
			e.move_label(0.0)
		var rect := e.label_rect().grow(1.0)
		var shows := e.highlighted or (_first_touching(rect, shown) < 0 and not _covers_a_face(rect, faces, entry[1]))
		e.set_label_visible(shows)
		if shows:
			shown.append(rect)
	_place_texts(texts, shown, people)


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
	return _lifted(usual, taken).position.y - usual.position.y


static func _place_texts(texts: Array, names: Array[Rect2], people: Array[Rect2]) -> void:
	# From the lowest, the newest one: the older ones make room for it.
	texts.sort_custom(func(a: FloatingText, b: FloatingText) -> bool: return a.position.y > b.position.y)
	var taken := names.duplicate()
	for text: FloatingText in texts:
		var rect := text.text_rect()
		var face := _first_touching(rect, people)
		if face >= 0:
			var aside := (people[face].size.x + rect.size.x) / 2.0 + 1.0
			var apart := rect.get_center().x - people[face].get_center().x
			var shift := (aside if apart >= 0.0 else -aside) - apart
			text.position.x += shift
			rect.position.x += shift
		var free := _lifted(rect, taken)
		text.position.y += free.position.y - rect.position.y
		taken.append(free)


## The same rectangle, moved up until it touches none of the others.
static func _lifted(rect: Rect2, taken: Array) -> Rect2:
	var touching := _first_touching(rect, taken)
	while touching >= 0:
		rect.position.y = taken[touching].position.y - rect.size.y - 0.5
		touching = _first_touching(rect, taken)
	return rect


static func _first_touching(rect: Rect2, others: Array) -> int:
	for i in others.size():
		if rect.intersects(others[i]):
			return i
	return -1
