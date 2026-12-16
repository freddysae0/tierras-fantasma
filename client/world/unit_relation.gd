class_name UnitRelation
extends RefCounted
## What another unit is to us: the colour of its name, of its frame and of its
## dot on the maps, and whether the right click attacks it. Only here it is
## decided; whether the attack is allowed, the server says.

enum Kind { NONE, HOSTILE, NEUTRAL, ALLY }

const TOKENS := {Kind.NONE: "text", Kind.HOSTILE: "relation_hostile", Kind.NEUTRAL: "relation_neutral", Kind.ALLY: "relation_ally"}


## [param unit]: the fields of SMSG_OBJECT_CREATE. [param template]: that of a
## creature or an NPC, {} if it has not arrived: until then it does not attack.
static func of(unit: Dictionary, my_faction: int, template: Dictionary = {}) -> Kind:
	var type: int = unit["type"]
	var faction: int = unit["faction"]
	if type == Opcodes.ObjectType.OBJECT_GAMEOBJECT:
		return Kind.NONE
	if faction != 0:
		return Kind.ALLY if faction == my_faction else Kind.HOSTILE
	if type == Opcodes.ObjectType.OBJECT_PLAYER:
		return Kind.NONE
	if template.get("disposition", 0) == Opcodes.CreatureDisposition.CREATURE_AGGRESSIVE:
		return Kind.HOSTILE
	return Kind.ALLY if type == Opcodes.ObjectType.OBJECT_NPC else Kind.NEUTRAL


static func color(kind: Kind) -> Color:
	return UiTheme.color(TOKENS[kind])
