class_name WeatherView
extends CanvasLayer
## Draws the weather over the world and under the interface. The particles are
## points that go round the screen, all of them in one or two drawing calls;
## the fog is a shader. Each kind is described in data/ambience.json.

const FOG := preload("res://ambience/fog.gdshader")
const MARGIN := 24.0  # pixels around the screen, so nothing appears out of nowhere
const SPLASHES := 26
const FOG_DRIFT := Vector2(9.0, 2.0)

var camera: Camera2D
var weather := {"kind": "clear", "strength": 0.0}
## The light of the world, which does not reach this layer by itself.
var light := Color.WHITE

var _field := Field.new()
var _fog := ColorRect.new()
var _eye := Vector2(INF, INF)
var _drift := Vector2.ZERO


func _init() -> void:
	name = "WeatherView"
	layer = 0  # over the world, which is in the same one; under the Hud (1)
	_fog.set_anchors_preset(Control.PRESET_FULL_RECT)
	_fog.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_fog.material = ShaderMaterial.new()
	(_fog.material as ShaderMaterial).shader = FOG
	_fog.visible = false
	add_child(_field)
	add_child(_fog)


func particle_count() -> int:
	return _field.points.size() if _field.visible else 0


func fog_strength() -> float:
	return (_fog.material as ShaderMaterial).get_shader_parameter("strength") if _fog.visible else 0.0


func _process(delta: float) -> void:
	var rules := Weather.rules(weather["kind"])
	var strength: float = weather["strength"]
	var screen := _fog.get_viewport_rect().size
	var eye := camera.get_screen_center_position() if camera != null and camera.is_inside_tree() else Vector2.ZERO
	# What we walk is not walked by the rain: it stays in the world.
	var moved := eye - _eye if _eye.is_finite() and eye.distance_to(_eye) < 200.0 else Vector2.ZERO
	_eye = eye
	_field.modulate = light.lerp(Color.WHITE, 0.15)
	_field.update(rules, strength, screen, moved, delta)
	var amount := float(rules.get("fog", 0.0)) * strength
	_fog.visible = amount > 0.01
	if _fog.visible:
		_drift += FOG_DRIFT * delta * (6.0 if rules.has("count") else 1.0)
		var m := _fog.material as ShaderMaterial
		m.set_shader_parameter("strength", amount)
		m.set_shader_parameter("fog_color", Color(String(rules["fog_color"])) * light)
		m.set_shader_parameter("screen", screen)
		m.set_shader_parameter("camera", (eye - screen / 2.0).round())
		m.set_shader_parameter("drift", _drift)


## The falling particles.
class Field extends Node2D:
	var points := PackedVector2Array()
	var _phases := PackedFloat32Array()
	var _lines := PackedVector2Array()
	var _splashes := PackedVector2Array()
	var _color := Color.WHITE
	var _width := 1.0
	var _time := 0.0

	func update(rules: Dictionary, strength: float, screen: Vector2, moved: Vector2, delta: float) -> void:
		# As many as for the screen of the design, whatever the size of this one.
		var full := float(rules.get("count", 0)) * clampf(screen.x * screen.y / (960.0 * 540.0), 0.25, 2.5)
		_set_count(roundi(full * strength), screen)
		visible = not points.is_empty()
		if not visible:
			return
		_time += delta
		var speed := Vector2(rules["speed"][0], rules["speed"][1])
		var trail := speed.normalized() * float(rules["length"])
		var sway := float(rules.get("sway", 0.0))
		_color = Color(String(rules["color"]))
		_width = rules["width"]
		var room := screen + Vector2.ONE * WeatherView.MARGIN * 2.0
		var step := speed * delta - moved
		_lines.resize(points.size() * 2)
		for i in points.size():
			# Each one a bit faster or slower than the next: they are not a curtain.
			var p := points[i] + step + speed * (delta * (_phases[i] - 0.5) * 0.5)
			p = Vector2(fposmod(p.x, room.x), fposmod(p.y, room.y))
			points[i] = p
			var drawn := p - Vector2.ONE * WeatherView.MARGIN
			if sway > 0.0:
				drawn.x += sin(_time * (0.8 + _phases[i]) + _phases[i] * TAU) * sway
			_lines[i * 2] = drawn
			_lines[i * 2 + 1] = drawn + trail
		_splashes.clear()
		if rules.get("splash", false):
			_add_splashes(screen, strength)
		queue_redraw()

	## Drops that break on the ground: a small line here and there, for a moment.
	func _add_splashes(screen: Vector2, strength: float) -> void:
		for i in int(WeatherView.SPLASHES * strength):
			var turn := floori(_time * 7.0 + i * 0.37)
			var at := (Vector2(Weather.draw(i, turn, 1), Weather.draw(i, turn, 2)) * screen).floor()
			_splashes.append_array([at, at + Vector2(-2, -2), at + Vector2(1, 0), at + Vector2(3, -2)])

	func _set_count(count: int, screen: Vector2) -> void:
		var before := points.size()
		if count == before:
			return
		points.resize(count)
		_phases.resize(count)
		for i in range(before, count):
			points[i] = Vector2(randf(), randf()) * (screen + Vector2.ONE * WeatherView.MARGIN * 2.0)
			_phases[i] = randf()

	func _draw() -> void:
		if points.is_empty():
			return
		draw_multiline(_lines, _color, _width)
		if not _splashes.is_empty():
			draw_multiline(_splashes, _color, 1.0)
