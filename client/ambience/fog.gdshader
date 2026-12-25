shader_type canvas_item;
// Fog, or sand in the air: two layers of slow clouds anchored to the world,
// in steps of two pixels like the rest of the drawing. Thinner in the middle
// of the screen, where our character is.

uniform float strength : hint_range(0.0, 1.0) = 0.0;
uniform vec3 fog_color : source_color = vec3(0.8, 0.85, 0.9);
uniform vec2 screen = vec2(960.0, 540.0);
uniform vec2 camera = vec2(0.0);
uniform vec2 drift = vec2(0.0);

float random(vec2 p) {
	p = fract(p * vec2(123.34, 345.45));
	p += dot(p, p + 34.345);
	return fract(p.x * p.y);
}

float cloud(vec2 p) {
	vec2 cell = floor(p);
	vec2 f = smoothstep(0.0, 1.0, fract(p));
	return mix(mix(random(cell), random(cell + vec2(1.0, 0.0)), f.x),
		mix(random(cell + vec2(0.0, 1.0)), random(cell + vec2(1.0, 1.0)), f.x), f.y);
}

void fragment() {
	vec2 at = floor((UV * screen + camera) / 2.0) * 2.0;
	float n = 0.62 * cloud((at + drift) / vec2(210.0, 120.0)) + 0.38 * cloud((at - drift * 0.6) / vec2(90.0, 54.0) + 17.0);
	vec2 from_centre = (UV - 0.5) * vec2(1.0, 0.8);
	float hole = smoothstep(0.05, 0.6, length(from_centre));
	float a = strength * (0.18 + 0.82 * smoothstep(0.25, 0.85, n)) * mix(0.45, 1.0, hole);
	COLOR = vec4(fog_color, floor(a * 24.0) / 24.0);
}
