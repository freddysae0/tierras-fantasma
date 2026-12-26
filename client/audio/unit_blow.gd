class_name UnitBlow
extends RefCounted
## What somebody hits with and what a body is made of, for the sound of a blow
## (data/sounds.json: "weapons", "attacks" and "bodies").

const MAIN_HAND := 14  # equipment slots (10-inventario-y-equipo.md)
const RANGED := 16
const ITEM_WEAPON := 2


## How the weapon of a unit sounds: {swing, hit, shot, draw}. Of the others we
## know what is drawn; of ourselves, with [param items], what we carry.
static func weapon_of(fields: Dictionary, template: Dictionary, items: InventoryState = null, far: bool = false) -> Dictionary:
	var kind := _carried(items, far)
	return SoundBank.rules()["weapons"][kind if kind != "" else _drawn(fields, template)]


## The sound of a blow with a weapon on a body: only what is not flesh changes it.
static func hit(weapon: Dictionary, fields: Dictionary, template: Dictionary) -> String:
	return SoundBank.rules()["body_hits"].get(body_of(fields, template), weapon["hit"])


static func body_of(fields: Dictionary, template: Dictionary) -> String:
	var bodies: Dictionary = SoundBank.rules()["bodies"]
	var family: String = template.get("family", "")
	if bodies["family"].has(family):
		return bodies["family"][family]
	var art := UnitVoice.art_of(fields, template)
	return bodies["art"].get(art, "flesh") if art != "" else bodies["class"].get(str(int(fields["class_id"])), "flesh")


## "" while we do not know what we carry.
static func _carried(items: InventoryState, far: bool) -> String:
	if items == null or items.slots.is_empty():
		return ""
	var item := items.item_at(0, RANGED if far else MAIN_HAND)
	if item.is_empty():
		return "" if far else "fist"
	var t: Dictionary = items.templates.get(item["item_id"], {})
	var kinds: Array = SoundBank.rules()["weapon_by_subclass"]
	return kinds[t["item_subclass"]] if t.get("item_class", -1) == ITEM_WEAPON and t["item_subclass"] < kinds.size() else ""


static func _drawn(fields: Dictionary, template: Dictionary) -> String:
	var looks := CharacterPuppet.data()
	var art := UnitVoice.art_of(fields, template)
	if art == "":
		var trade := String(template.get("sprite_key", "")).get_file()  # "npc/guard_seal"
		for outfit: String in looks["outfits"]:
			if trade.begins_with(outfit):
				return looks["outfits"][outfit].get("weapon", "fist")
		return looks["classes"].get(str(int(fields["class_id"])), {}).get("weapon", "fist")
	var attacks: Dictionary = SoundBank.rules()["attacks"]
	var card := CreaturePuppet.card_for(UnitVoice.art_with_variant(fields, template))
	if attacks.has(art) or card.get("kind", "") != "person":
		return attacks.get(art, "claw")
	return looks["outfits"].get(card["look"].get("outfit", ""), {}).get("weapon", "fist")
