shader_type canvas_item;
// Draws a whole puppet (or a tree, or a rock) from the list of its pieces.
//
// The mesh is always the same: vertex (n, i) is the point i of the outline of
// the piece n, once just inside the edge and once just outside, transparent.
// Here each one finds its place, so turning a puppet or bending its arms costs
// the processor nothing but writing down where each piece starts and ends.
// The list is written by PuppetPen, which explains what each piece is.

const int RING = 24;
const int HALF = 12;
const int MAX_PARTS = 160;
const float TILT = 0.5;
// The shade keeps the colour alive: mixed with ink, a pale cheek looked dirty.
const vec3 SHADE = vec3(0.82, 0.74, 0.83);
const vec2 LOW = vec2(0.45, 0.9); // where the shade is

uniform vec4 parts[640];
uniform int part_count = 0;
uniform float yaw = 0.0;
uniform float fade = 0.32;
uniform vec4 tint : source_color = vec4(1.0, 1.0, 1.0, 0.0);
// What happens to the whole body: squashed by a hit, lying on the ground.
uniform vec2 body_x = vec2(1.0, 0.0);
uniform vec2 body_y = vec2(0.0, 1.0);
uniform vec2 body_at = vec2(0.0);
// When it is a shadow: how far down and right the top of something falls.
uniform bool is_shadow = false;
uniform vec2 cast = vec2(0.62, 0.26);

// Parallax and wind, only for what stands in the world (see WorldTilt).
uniform bool in_world = false;
uniform float wind = 0.0; // pixels that the top of something 100 tall sways
global uniform vec2 world_eye;
global uniform float world_lean;

varying vec4 paint;
varying vec3 inside; // where in the piece: for the shade
varying flat int shade_kind;

vec2 project(vec3 v) {
	float depth = v.z * cos(yaw) - v.x * sin(yaw);
	return vec2(v.x * cos(yaw) + v.z * sin(yaw), -v.y + depth * TILT);
}

vec2 flat_radii(vec3 r) {
	vec2 turn = vec2(cos(yaw), sin(yaw));
	float wide = length(r.xz * turn);
	float deep = length(r.xz * turn.yx);
	return vec2(wide, sqrt(r.y * r.y + deep * deep * TILT * TILT * 0.5));
}

vec3 unpack(float packed) {
	return vec3(floor(packed / 65536.0), floor(mod(packed, 65536.0) / 256.0), mod(packed, 256.0)) / 255.0;
}

// The upper lid of an eye and its lower edge at [x], from -1 (its top) to 1.
// The upper one has a height and a slant (PuppetPen.packed_lid); as it comes
// down it bends the other way, and the lower one goes up to meet it.
vec2 eyelids(float packed, float x) {
	float lid = floor(packed) / 1000.0 - 2.0;
	float slant = fract(packed) * 4.0 - 2.0;
	float down = smoothstep(-0.2, 0.45, lid);
	float bow = max(1.0 - x * x, 0.0);
	return vec2(lid + slant * x - mix(0.35, -0.2, down) * bow, min(sqrt(bow), mix(1.0, 0.5 + 0.2 * bow, down)));
}

void vertex() {
	int part = int(VERTEX.x + 0.5);
	int i = int(VERTEX.y + 0.5);
	float edge = UV.x * 2.0 - 1.0;
	vec4 a = parts[part * 4];
	vec4 b = parts[part * 4 + 1];
	vec4 c = parts[part * 4 + 2];
	vec4 d = parts[part * 4 + 3];
	int kind = int(d.x + 0.5);
	float grow = d.y + edge * fade;
	vec2 circle = vec2(cos(TAU * (float(i) + 0.5) / 24.0), sin(TAU * (float(i) + 0.5) / 24.0));
	vec2 at = vec2(0.0);
	paint = vec4(unpack(c.w), UV.x > 0.5 ? 0.0 : abs(d.z));
	inside = vec3(circle, 0.0);
	shade_kind = 0;
	bool on_ground = false;
	bool light = false;
	if (part >= part_count) {
		at = vec2(0.0);
	} else if (kind <= 2) { // a limb: 0 in space, 1 on screen, 2 the trail of a blow
		vec2 from = kind == 0 ? project(a.xyz) : a.xy;
		vec2 bend = kind == 0 ? project(b.xyz) : b.xy;
		vec2 to = kind == 0 ? project(c.xyz) : c.xy;
		int station = i < HALF ? i : RING - 1 - i;
		float side = i < HALF ? 1.0 : -1.0;
		float t = clamp(float(station - 3) / 5.0, 0.0, 1.0);
		// The round ends: how far out each of their points is.
		int tip = min(station, HALF - 1 - station);
		float cap = tip == 0 ? 0.978 : (tip == 1 ? 0.78 : (tip == 2 ? 0.42 : 0.0));
		if (station < HALF / 2) cap = -cap;
		vec2 along = mix(bend - from, to - bend, t);
		vec2 dir = dot(along, along) > 0.0001 ? normalize(along) : vec2(0.0, 1.0);
		vec2 normal = vec2(dir.y, -dir.x);
		vec2 out_dir = normal * side * sqrt(1.0 - cap * cap) + dir * cap;
		at = mix(mix(from, bend, t), mix(bend, to, t), t) + out_dir * max(mix(a.w, b.w, t) + grow, 0.02);
		float low = dot(normal, LOW) > 0.0 ? 1.0 : -1.0;
		inside = vec3(side * low, float(station) / 11.0, 0.0);
		shade_kind = d.w > 0.5 ? 2 : 0;
		if (kind == 2) {
			paint.a *= t * t;
			light = true;
		}
	} else if (kind == 3) { // a ball, turned on screen by c.x
		vec2 local = circle * max(flat_radii(b.xyz) + grow, vec2(0.05));
		at = project(a.xyz) + vec2(local.x * cos(c.x) - local.y * sin(c.x), local.x * sin(c.x) + local.y * cos(c.x));
		shade_kind = d.w > 0.5 ? 1 : 0;
	} else if (kind == 4) { // an ellipse on screen, turned by b.z
		vec2 local = circle * max(b.xy + grow, vec2(0.05));
		at = a.xy + vec2(local.x * cos(b.z) - local.y * sin(b.z), local.x * sin(b.z) + local.y * cos(b.z));
		shade_kind = d.w > 0.5 ? 1 : 0;
	} else if (kind == 5) { // something flat stuck on a ball: narrower near the edge
		float front = (b.z * cos(yaw) - b.x * sin(yaw)) / max(length(b.xyz), 0.01);
		vec2 radii = vec2(a.w * min(1.0, front * 0.5 + 0.55), b.w);
		vec2 local = circle * max(radii + grow, vec2(0.05));
		local.x *= smoothstep(0.12, 0.42, front); // down to nothing at the edge: it does not vanish at once
		float turn = c.x;
		at = project(a.xyz + b.xyz) + vec2(local.x * cos(turn) - local.y * sin(turn), local.x * sin(turn) + local.y * cos(turn));
		if (front < 0.12) at = vec2(0.0);
	} else if (kind == 8) { // an eye, or what is in it: cut by its edge and by its lids
		float front = (b.z * cos(yaw) - b.x * sin(yaw)) / max(length(b.xyz), 0.01);
		vec2 spot = c.xy + circle * c.z; // 1 is the edge of the eye
		spot /= max(1.0, length(spot));
		// Where both lids meet is the corner: nothing goes further.
		vec2 lids = eyelids(d.w, spot.x);
		if (lids.x > lids.y) {
			float open_x = 0.0;
			float shut_x = spot.x;
			for (int n = 0; n < 8; n++) {
				float x = (open_x + shut_x) * 0.5;
				lids = eyelids(d.w, x);
				if (lids.x > lids.y) shut_x = x; else open_x = x;
			}
			spot.x = open_x;
			lids = eyelids(d.w, open_x);
		}
		spot.y = clamp(spot.y, min(lids.x, lids.y), lids.y);
		vec2 local = spot * vec2(a.w * min(1.0, front * 0.75 + 0.35), b.w) + circle * grow;
		local.x *= smoothstep(0.12, 0.42, front);
		at = project(a.xyz + b.xyz) + local;
		if (front < 0.12) at = vec2(0.0);
	} else if (kind == 6) { // light or air: fades from the middle
		at = a.xy + circle * b.xy * (UV.x > 0.5 ? 1.0 : a.w);
		on_ground = d.w > 0.5;
		light = true;
	} else { // a slab: the parallelogram a, b, c with its corners rounded by a.w
		vec2 p = project(a.xyz);
		vec2 q = project(b.xyz);
		vec2 r = project(c.xyz);
		vec2 u = normalize(q - p);
		vec2 v = normalize(r - q);
		int corner = i / 6;
		float turn = float(i % 6) / 5.0 * PI * 0.5;
		vec2 place = corner == 0 ? p : (corner == 1 ? q : (corner == 2 ? r : p + r - q));
		vec2 first = corner == 0 ? -u : (corner == 1 ? -v : (corner == 2 ? u : v));
		vec2 second = corner == 0 ? -v : (corner == 1 ? u : (corner == 2 ? v : -u));
		vec2 way = first * cos(turn) + second * sin(turn);
		at = place - (first + second) * a.w + way * (a.w + grow);
		inside = vec3(way, 0.0);
	}
	if (is_shadow) {
		if (light) at = vec2(0.0);
		paint.rgb = vec3(0.0);
	} else if (d.z > 0.0 && !light) {
		paint.rgb = mix(paint.rgb, tint.rgb, tint.a);
	}
	if (!on_ground) at = body_x * at.x + body_y * at.y + body_at;
	vec2 root = MODEL_MATRIX[3].xy;
	if (wind > 0.0 && !on_ground) {
		float tall = max(-at.y, 0.0) / 100.0;
		at.x += wind * tall * tall * (sin(TIME * 1.3 + root.x * 0.011 + root.y * 0.007) + 0.4 * sin(TIME * 3.1 + root.x * 0.05));
	}
	if (in_world && !is_shadow) at.x += (root.x - world_eye.x) * world_lean * max(-at.y, 0.0);
	if (is_shadow) at = vec2(at.x - at.y * cast.x, -at.y * cast.y);
	VERTEX = at;
}

void fragment() {
	vec3 color = paint.rgb;
	float dark = 0.0;
	if (shade_kind == 1) { // a slice along the lower right edge, thinner at both ends
		float turn = atan(inside.y, inside.x) + 0.611;
		if (turn < 0.0) turn += TAU;
		float t = turn / 3.229;
		if (t < 1.0) dark = step(0.985 - 0.5 * sin(PI * t), length(inside.xy));
	} else if (shade_kind == 2) {
		dark = step(1.0 - 0.75 * sin(PI * clamp(inside.y, 0.0, 1.0)), inside.x);
	}
	COLOR = vec4(color * mix(vec3(1.0), SHADE, dark), paint.a);
}
