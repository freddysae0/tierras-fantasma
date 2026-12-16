// The afterlife has little colour (S27): the whole screen, interface
// included, goes most of the way to a cold grey and darkens at the edges.
shader_type canvas_item;

uniform float strength : hint_range(0.0, 1.0) = 0.0;
uniform sampler2D screen_texture : hint_screen_texture, repeat_disable, filter_nearest;
uniform vec3 cold : source_color = vec3(0.86, 0.94, 1.0);

const float LOST_COLOR = 0.75;

void fragment() {
	vec3 color = textureLod(screen_texture, SCREEN_UV, 0.0).rgb;
	float light = dot(color, vec3(0.299, 0.587, 0.114));
	vec3 grey = mix(color, vec3(light) * cold, LOST_COLOR);
	grey *= 1.0 - 0.35 * smoothstep(0.35, 0.85, length(SCREEN_UV - 0.5));
	COLOR = vec4(mix(color, grey, strength), 1.0);
}
