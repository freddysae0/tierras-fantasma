// The smoke of the afterlife (S27): two layers of noise drifting at different
// speeds, in few tones so it looks drawn with pixels. It moves with the world,
// and is thinner around the middle of the screen, where our character is.
shader_type canvas_item;

uniform float strength : hint_range(0.0, 1.0) = 0.0;
uniform vec2 camera = vec2(0.0); // pixels of the world in the middle of the screen
uniform vec2 screen = vec2(960.0, 540.0);
uniform vec3 smoke_color : source_color = vec3(0.80, 0.84, 0.88);

const float TONES = 7.0;

float hash(vec2 p) {
	vec3 q = fract(vec3(p.xyx) * 0.1031);
	q += dot(q, q.yzx + 33.33);
	return fract((q.x + q.y) * q.z);
}

float noise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), f.x), mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), f.x), f.y);
}

float clouds(vec2 p) {
	return noise(p) * 0.55 + noise(p * 2.1 + 17.0) * 0.3 + noise(p * 4.3 + 41.0) * 0.15;
}

void fragment() {
	vec2 pixel = floor(UV * screen / 2.0) * 2.0;
	vec2 from_centre = (pixel - screen * 0.5) / screen.y;
	vec2 world = pixel + camera;
	// The wind also bends the smoke, so it curls instead of sliding.
	vec2 bend = vec2(noise(world / 90.0 + TIME * 0.15), noise(world / 90.0 - TIME * 0.12 + 9.0)) - 0.5;
	float far = clouds(world / vec2(190.0, 110.0) + vec2(TIME * 0.10, TIME * 0.03) + bend * 0.5);
	float near = clouds((pixel + camera * 1.25) / vec2(120.0, 62.0) + vec2(-TIME * 0.17, TIME * 0.07) + bend * 0.9);
	float smoke = smoothstep(0.38, 0.78, far) * 0.5 + smoothstep(0.45, 0.80, near) * 0.5;
	smoke *= mix(0.35, 1.0, smoothstep(0.08, 0.45, length(from_centre * vec2(0.8, 1.0))));
	// Between two tones, a checkerboard.
	float checker = mod(pixel.x / 2.0 + pixel.y / 2.0, 2.0) * 0.5;
	float tone = floor(smoke * TONES + checker) / TONES;
	COLOR = vec4(smoke_color, clamp(tone, 0.0, 1.0) * 0.82 * strength);
}
