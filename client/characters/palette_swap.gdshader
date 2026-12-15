// Recolouring of LPC pieces, two ways:
// - swap: exact colour-by-colour replacement (skin: the 6 light-skin LPC
//   colours -> the race's skin, art/palettes/char.json "swap"), so the LPC
//   body and our pieces change tone together, without banding;
// - ramp: for pieces drawn in white/grey (hair, cloth), the brightness picks a
//   colour from a ramp (dark -> light). Near-black outlines stay as they are.
shader_type canvas_item;

const int MAX_SWAP = 8;

uniform int mode = 0; // 0 none, 1 swap, 2 ramp
uniform vec4 swap_from[MAX_SWAP];
uniform vec4 swap_to[MAX_SWAP];
uniform int swap_count = 0;
uniform sampler2D ramp : filter_nearest;

// The unit's tint (grey when dead, translucent as a ghost), lost otherwise
// because fragment() writes the colour from scratch.
varying vec4 tint;

void vertex() {
	tint = COLOR;
}

void fragment() {
	vec4 src = texture(TEXTURE, UV);
	COLOR = src;
	if (src.a > 0.0 && mode == 1) {
		for (int i = 0; i < MAX_SWAP; i++) {
			if (i >= swap_count) {
				break;
			}
			if (distance(src.rgb, swap_from[i].rgb) < 0.01) {
				COLOR = vec4(swap_to[i].rgb, src.a);
				break;
			}
		}
	} else if (src.a > 0.0 && mode == 2) {
		float lum = dot(src.rgb, vec3(0.299, 0.587, 0.114));
		if (lum > 0.08) {
			COLOR = vec4(texture(ramp, vec2(clamp(lum, 0.0, 1.0), 0.5)).rgb, src.a);
		}
	}
	COLOR *= tint;
}
