shader_type canvas_item;
render_mode blend_mul, unshaded;
// The light of the place: warm where the sun comes from (up and to the left,
// the side opposite to the shadows) and a little darker towards the corners.

uniform vec3 sun : source_color = vec3(1.0, 0.985, 0.93);
uniform vec3 shade : source_color = vec3(0.80, 0.78, 0.92);

void fragment() {
	vec2 at = UV * 2.0 - 1.0;
	float corner = smoothstep(0.75, 1.5, length(at * vec2(0.95, 1.0)));
	float away = smoothstep(-0.6, 1.6, dot(at, vec2(0.62, 0.55)));
	COLOR = vec4(mix(sun, shade, clamp(corner * 0.75 + away * 0.28, 0.0, 1.0)), 1.0);
}
