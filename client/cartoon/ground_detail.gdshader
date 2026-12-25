shader_type canvas_item;
// The small things on the ground (GroundDetails) are all made of ovals: each
// one is a square whose UV goes from the centre of its oval.

void fragment() {
	float d = length(UV);
	COLOR.a *= clamp((1.0 - d) / max(fwidth(d), 0.0001) + 0.5, 0.0, 1.0);
}
