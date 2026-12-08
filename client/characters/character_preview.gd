class_name CharacterPreview
extends Node2D
## Provisional character drawn with shapes, until the LPC layers arrive (C6).
## Shows race (skin), appearance indices and facing; turns slowly through the
## four directions when [member spin] is on.

const SKIN := {  # race_id -> skin tones (placeholder palette)
	1: [Color("f1c7a1"), Color("d9a47a"), Color("b07a52"), Color("7d5236"), Color("5a3a26")],
	2: [Color("e8b894"), Color("c98f6c"), Color("a26c4c"), Color("7c4f37"), Color("e0c0a8")],
	3: [Color("f6dcc4"), Color("e6c3a4"), Color("cfa784"), Color("b48c6e"), Color("f0e6d8")],
	4: [Color("f4cfb0"), Color("e2b28e"), Color("c79570"), Color("a8775a"), Color("f7e0c6")],
	5: [Color("7fa35a"), Color("6a8f48"), Color("587a3b"), Color("8fae6c"), Color("4f6b33")],
	6: [Color("7f8f94"), Color("6c7b80"), Color("5b6a70"), Color("90a0a4"), Color("4c5a5f")],
	7: [Color("9cbf5a"), Color("86a84b"), Color("b2cf73"), Color("71913e"), Color("c3d98d")],
	8: [Color("c9c7b8"), Color("b5b3a3"), Color("a19f8f"), Color("dedccd"), Color("8f8d7e")],
}
const HAIR := [Color("2b1d14"), Color("5a3a1e"), Color("a0672f"), Color("d9b25f"), Color("b7b7b7"), Color("8a2f24")]
const OUTLINE := Color("1a1418")
const DIRECTIONS := [0, 1, 3, 2]  # down, left, up, right (turning)

var race_id := 1
var appearance := {"body_type": 0, "skin_tone": 0, "head": 0, "hair_style": 0, "hair_color": 0, "beard": 0}
## 0 down, 1 left, 2 right, 3 up (as in the protocol).
var facing := 0
var spin := true
var pixel_scale := 3

var _time := 0.0


func setup(race: int, look: Dictionary) -> void:
	race_id = race
	for slot in appearance:
		appearance[slot] = int(look.get(slot, 0))
	queue_redraw()


func _process(delta: float) -> void:
	_time += delta
	if spin:
		facing = DIRECTIONS[int(_time / 1.5) % DIRECTIONS.size()]
	queue_redraw()


func _draw() -> void:
	var s := float(pixel_scale)
	var skins: Array = SKIN.get(race_id, SKIN[1])
	var skin: Color = skins[int(appearance["skin_tone"]) % skins.size()]
	var hair: Color = HAIR[int(appearance["hair_color"]) % HAIR.size()]
	var wide := 2.0 if int(appearance["body_type"]) == 1 else 0.0
	var short := race_id == 2 or race_id == 4 or race_id == 7
	var height := 18.0 if short else 24.0
	var bob := roundf(sin(_time * 4.0)) * 0.5
	# Shadow, body, head (outlined), hair and beard: blocky on purpose.
	draw_rect(Rect2(-8 * s, -1 * s, 16 * s, 3 * s), Color(0.2, 0.13, 0.15, 0.6))
	var body := Rect2((-5 - wide) * s, (-height * 0.55 + bob) * s, (10 + wide * 2) * s, height * 0.55 * s)
	draw_rect(body.grow(s), OUTLINE)
	draw_rect(body, Color("6d5a4a"))
	var head := Rect2(-5 * s, (-height + bob) * s, 10 * s, 10 * s)
	draw_rect(head.grow(s), OUTLINE)
	draw_rect(head, skin)
	if int(appearance["hair_style"]) > 0:
		var tall := 2.0 + int(appearance["hair_style"]) % 3
		draw_rect(Rect2(-5 * s, (-height - tall + 2 + bob) * s, 10 * s, tall * s), hair)
	if facing != 3:
		var eye_y := (-height + 5 + bob) * s
		var offsets := {0: [-3, 2], 1: [-4], 2: [3]}
		for ox in offsets.get(facing, []):
			draw_rect(Rect2(ox * s, eye_y, s, s), OUTLINE)
		if int(appearance["beard"]) > 0:
			draw_rect(Rect2(-4 * s, (-height + 7 + bob) * s, 8 * s, (1 + int(appearance["beard"])) * s), hair)
