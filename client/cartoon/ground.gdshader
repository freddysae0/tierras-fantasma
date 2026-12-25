shader_type canvas_item;
// Paints the ground of a chunk: flat patches with round, wavy edges and a
// darker rim, water and lava that move, and walls with some height.
//
// The terrain lives on the corners of the tiles. All the corners around us are
// in one picture (CartoonGround) that repeats like a floor tile, so a chunk
// sees those of its neighbours and there are no seams. Everything here is
// worked out from the position in the world, in tiles.
//
// Who wins where terrains meet: the water if it has more than half of the mix
// of the four corners (WorldView.water_at counts on it), otherwise the ground
// with more weight. The walls go on top.

uniform sampler2D corners : filter_nearest, repeat_enable; // id, wall, water, solid
uniform sampler2D masses : filter_linear, repeat_enable; // the same picture, blended
uniform sampler2D palette : filter_nearest; // one column per id; rows: colour, spots, edge
uniform float map_side = 384.0; // corners per side of that picture
// How far the waves of an edge move it, in the mix of the corners, and how much
// the corners of a shore are rounded (those of the rest, all they can be).
uniform float wobble = 0.1;
uniform float shore_rounding = 0.4;
uniform vec3 night = vec3(1.0); // the light that the world has now (CartoonGround.set_light)

const vec3 INK = vec3(0.165, 0.110, 0.212);
const float PX = 1.0 / 32.0; // a pixel of the world, in tiles
// A wall rises this much over its place and comes down this much in front of
// it. Together they fit in the half tile around it where nobody can stand.
const float WALL_UP = 19.0 * PX;
const float WALL_DOWN = 11.0 * PX;
const vec2 CAST = vec2(0.62, 0.26) * 30.0 * PX; // its shadow (Puppet.SHADOW_CAST)

// CartoonGround.Kind
const int WATER = 1;
const int WALL = 2;
const int LIQUID = 3;
const int VOID = 4;
const int PLANKS = 5;
const int TILES = 6;
const int FURROWS = 7;
const int SPIRIT = 8;
const int ICE = 9;
const int COBBLE = 10;

varying vec2 world; // in tiles: the corner n is at n

void vertex() {
	world = (MODEL_MATRIX * vec4(VERTEX, 0.0, 1.0)).xy * PX;
}

// --- Noise ------------------------------------------------------------------

float hash(vec2 cell) {
	uvec2 q = uvec2(ivec2(cell));
	uint h = q.x * 374761393u + q.y * 668265263u;
	h = (h ^ (h >> 13u)) * 1274126177u;
	return float((h ^ (h >> 16u)) & 65535u) / 65535.0;
}

float noise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = p - i;
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), f.x), mix(hash(i + vec2(0.0, 1.0)), hash(i + 1.0), f.x), f.y);
}

// --- The corners ------------------------------------------------------------

vec4 corner(vec2 at) {
	return texelFetch(corners, ivec2(mod(at, map_side)), 0);
}

int id_of(vec4 texel) {
	return int(texel.r * 255.0 + 0.5);
}

vec4 card(int id, int row) {
	return texelFetch(palette, ivec2(id, row), 0);
}

int kind_of(int id) {
	return int(card(id, 0).a * 255.0 + 0.5);
}

float rank_of(int id) {
	return card(id, 1).a;
}

vec4 weights(vec2 t) {
	return vec4((1.0 - t.x) * (1.0 - t.y), t.x * (1.0 - t.y), (1.0 - t.x) * t.y, t.x * t.y);
}

// Edges that go through the tiles without a kink: near the sides of a tile the
// mix hardly changes along them.
vec2 rounded(vec2 t) {
	return t * t * (3.0 - 2.0 * t);
}

// How a value on the four corners changes across the tile, once rounded. It is
// also used for the shore, where it is close enough and does not jump.
vec2 slope(vec4 v, vec2 t) {
	vec2 r = rounded(t);
	return vec2(mix(v.y - v.x, v.w - v.z, r.y), mix(v.z - v.x, v.w - v.y, r.x)) * 6.0 * t * (1.0 - t);
}

// How much of everything there is around a point, very smooth (a cubic
// B-spline over 4 x 4 corners, read in four goes).
vec4 around(vec2 p) {
	vec2 i = floor(p);
	vec2 f = p - i;
	vec2 g = 1.0 - f;
	vec2 w1 = (4.0 - 6.0 * f * f + 3.0 * f * f * f) / 6.0;
	vec2 w3 = f * f * f / 6.0;
	vec2 near = g * g * g / 6.0 + w1;
	vec2 far = 1.0 - near;
	vec2 a = (i - 0.5 + w1 / near) / map_side;
	vec2 b = (i + 1.5 + w3 / far) / map_side;
	return mix(mix(textureLod(masses, a, 0.0), textureLod(masses, vec2(b.x, a.y), 0.0), far.x),
		mix(textureLod(masses, vec2(a.x, b.y), 0.0), textureLod(masses, b, 0.0), far.x), far.y);
}

// How deep inside a wall a point is, in tiles (negative outside), and which.
float wall_depth(vec2 p, out int id) {
	vec2 i = floor(p);
	vec2 t = p - i;
	vec4 c[4] = { corner(i), corner(i + vec2(1.0, 0.0)), corner(i + vec2(0.0, 1.0)), corner(i + 1.0) };
	vec4 is_wall = vec4(c[0].g, c[1].g, c[2].g, c[3].g);
	vec4 part = weights(rounded(t)) * is_wall;
	float most = 0.0;
	for (int n = 0; n < 4; n++) {
		if (part[n] > most) {
			most = part[n];
			id = id_of(c[n]);
		}
	}
	return (dot(part, vec4(1.0)) - 0.5) / max(length(slope(is_wall, t)), 0.7);
}

// --- What each thing looks like inside -------------------------------------

// A line of a drawing: 1 on it, 0 out of it. d: distance to it, both in tiles.
float stroke(float d, float half_width, float aa) {
	return 1.0 - smoothstep(half_width - aa * 0.5, half_width + aa * 0.5, d);
}

// Little curved strokes that come and go here and there.
float ripples(vec2 p, float aa, float speed) {
	vec2 size = vec2(2.6, 1.3);
	float row = floor(p.y / size.y);
	p.x += hash(vec2(row, 7.0)) * size.x;
	vec2 cell = floor(p / size);
	float luck = hash(cell + 31.0);
	vec2 at = (p / size - cell - 0.5) * size;
	at -= vec2(hash(cell + 3.0) - 0.5, hash(cell + 5.0) - 0.5) * vec2(0.9, 0.5);
	float life = sin(TIME * speed + luck * 40.0);
	at.x -= life * 0.12;
	float wide = mix(0.2, 0.52, luck) * smoothstep(-0.2, 0.7, life);
	float bend = at.y - 0.07 * cos(at.x * 7.0);
	float d = length(vec2(max(abs(at.x) - wide, 0.0), bend));
	return stroke(d, 0.035 * smoothstep(0.0, 0.1, wide), aa) * step(0.35, luck);
}

// Boards or stones in rows: x, how much of a joint; y, a number of each piece.
vec2 pieces(vec2 p, vec2 size, float round_by, float aa) {
	float row = floor(p.y / size.y);
	p.x += (mod(row, 2.0) * 0.5 + hash(vec2(row, 11.0)) * 0.3) * size.x;
	vec2 cell = floor(p / size);
	vec2 at = abs(p - (cell + 0.5) * size) - size * 0.5 + round_by;
	float d = length(max(at, 0.0)) + min(max(at.x, at.y), 0.0) - round_by;
	return vec2(1.0 - stroke(d + 0.028, 0.0, aa), hash(cell));
}

// What has its own light looks the same at any hour: the night, which comes
// after this shader, only takes away what is added here.
vec3 own_light(int id, vec3 color) {
	bool glows = kind_of(id) == LIQUID && card(id, 2).a > 0.2;
	return glows ? color / max(night, vec3(0.1)) : color;
}

// blot: 0 or 1, the same patches for every terrain.
vec3 paint(int id, vec2 p, float aa, float blot) {
	vec4 base = card(id, 0);
	vec3 color = base.rgb;
	vec3 spot = card(id, 1).rgb;
	vec3 edge = card(id, 2).rgb;
	int kind = int(base.a * 255.0 + 0.5);
	if (kind == PLANKS) {
		vec2 board = pieces(p, vec2(2.6, 0.56), 0.05, aa);
		color = mix(color, spot, step(0.6, board.y));
		color = mix(color, edge, 0.12 * step(board.y, 0.14));
		return mix(color, edge, board.x * 0.5);
	}
	if (kind == TILES) {
		vec2 slab = pieces(p, vec2(1.5, 1.25), 0.1, aa);
		color = mix(color, spot, step(0.55, slab.y));
		return mix(color, edge, slab.x * 0.38);
	}
	if (kind == COBBLE) { // round stones, only here and there
		vec2 stone = pieces(p, vec2(0.62, 0.52), 0.2, aa);
		return mix(color, mix(spot, edge, stone.x * 0.45), step(0.45, stone.y));
	}
	if (kind == FURROWS) {
		float wave = abs(fract(p.y * 1.4 + (noise(p * vec2(0.8, 0.3)) - 0.5) * 0.35) - 0.5);
		color = mix(color, spot, 1.0 - smoothstep(0.19 - aa, 0.19 + aa, wave));
		return mix(color, edge, 0.5 * (1.0 - smoothstep(0.045 - aa, 0.045 + aa, wave)));
	}
	if (kind == LIQUID) {
		// Bright veins between slow bubbles of the darker tone.
		vec2 flow = p + vec2(noise(p * 0.7 + TIME * 0.12), noise(p * 0.7 + 40.0 - TIME * 0.1)) * 1.6;
		float vein = abs(noise(flow * 0.9) - 0.5);
		color = mix(color, edge, 0.4 * smoothstep(0.27, 0.27 + aa, vein));
		return own_light(id, mix(color, spot, 1.0 - smoothstep(0.055, 0.055 + aa, vein)));
	}
	if (kind == VOID) {
		vec2 cell = floor(p * 1.3);
		vec2 at = fract(p * 1.3) - 0.5 - (vec2(hash(cell), hash(cell + 9.0)) - 0.5) * 0.7;
		float shine = step(0.6, hash(cell + 4.0)) * (0.5 + 0.5 * sin(TIME * 1.5 + hash(cell) * 30.0));
		return mix(color, spot, shine * stroke(length(at), 0.05, aa * 1.3));
	}
	color = mix(color, spot, blot * (kind == SPIRIT ? 0.22 : 1.0));
	if (kind == SPIRIT) {
		float vein = abs(noise(p * 0.55 + vec2(TIME * 0.05, 60.0)) - 0.5);
		float pulse = 0.55 + 0.25 * sin(TIME * 1.7 + p.x * 0.6 + p.y * 0.4);
		color = mix(color, spot, pulse * (1.0 - smoothstep(0.012, 0.012 + aa * 0.6, vein)));
	} else if (kind == ICE) {
		float across = (p.x + p.y * 1.4) * 0.5;
		float luck = hash(vec2(floor(across), floor((p.y - p.x * 0.4) * 0.35)));
		float shine = abs(fract(across) - 0.5);
		color = mix(color, vec3(1.0), 0.65 * step(0.62, luck) * (1.0 - smoothstep(0.09 - aa, 0.09, shine)));
	}
	return color;
}

// --- All together -----------------------------------------------------------

// The two terrains of a class with more weight in a tile. The one on top is the
// one that comes later in the list, not the one with more weight.
struct Meeting {
	int top; // -1: there is none of that class
	int low; // -1: there is only one
	float over; // more than 0 where the top one wins, 1 where it is alone
	vec4 side; // which corners belong to each one: 1 the top, -1 the low
};

Meeting meet(int id[4], vec4 taken, vec4 w) {
	Meeting m = Meeting(-1, -1, 1.0, vec4(0.0));
	float top_weight = 0.0;
	float low_weight = 0.0;
	for (int i = 0; i < 4; i++) {
		if (taken[i] < 0.5) continue;
		float sum = 0.0;
		bool seen = false;
		for (int j = 0; j < 4; j++) {
			if (id[j] != id[i]) continue;
			sum += w[j];
			seen = seen || j < i;
		}
		if (seen) continue;
		if (sum > top_weight || m.top < 0) {
			m.low = m.top;
			low_weight = top_weight;
			m.top = id[i];
			top_weight = sum;
		} else if (sum > low_weight || m.low < 0) {
			m.low = id[i];
			low_weight = sum;
		}
	}
	if (m.low < 0) return m;
	m.over = top_weight - low_weight;
	if (rank_of(m.low) > rank_of(m.top)) {
		int other = m.low;
		m.low = m.top;
		m.top = other;
		m.over = -m.over;
	}
	for (int i = 0; i < 4; i++) m.side[i] = float(id[i] == m.top) - float(id[i] == m.low);
	return m;
}

void fragment() {
	vec2 cell = floor(world);
	vec2 t = world - cell;
	vec4 w = weights(rounded(t));
	vec4 c[4] = { corner(cell), corner(cell + vec2(1.0, 0.0)), corner(cell + vec2(0.0, 1.0)), corner(cell + 1.0) };
	int id[4] = { id_of(c[0]), id_of(c[1]), id_of(c[2]), id_of(c[3]) };
	vec4 is_wall = vec4(c[0].g, c[1].g, c[2].g, c[3].g);
	vec4 is_water = vec4(c[0].b, c[1].b, c[2].b, c[3].b);
	float aa = max(fwidth(world.x), fwidth(world.y)); // a pixel of the screen
	float wave = (noise(world * 1.15) * 0.65 + noise(world * 2.6 + 50.0) * 0.35 - 0.5) * 4.0 * wobble;
	// Big patches of the second tone.
	float field = noise(mat2(vec2(0.8, 0.6), vec2(-0.6, 0.8)) * world * 0.3) * 0.72 + noise(world * 0.85 + 17.0) * 0.28;
	float blur = fwidth(field) * 0.7 + 0.0001;
	float blot = smoothstep(0.56 - blur, 0.56 + blur, field);
	vec4 mass = around(world);
	float open = mass.b + (noise(world * 0.8 + 90.0) - 0.5) * 0.14; // water: how far the land is
	float open_blur = fwidth(open) * 0.7 + 0.0001;

	Meeting floors = meet(id, vec4(1.0) - is_wall - is_water, w);
	int top = floors.top;
	int low = floors.low;
	vec3 color = vec3(0.0);
	vec3 rim = vec3(0.0);
	if (top >= 0) {
		if (low >= 0) {
			vec2 way = slope(floors.side, t);
			float steep = max(length(way), 0.8);
			float over = floors.over;
			bool straight = card(top, 2).a > 0.5 || card(low, 2).a > 0.5;
			if (!straight) over += wave * (1.0 - min(abs(over), 1.0));
			float d = over / steep; // tiles inside the upper one
			vec2 normal = way / steep;
			vec3 upper = vec3(0.0);
			vec3 lower = vec3(0.0);
			if (d > -aa) {
				// The rim: thicker on the side that we see of its thickness.
				float thick = (2.2 + 3.2 * max(-normal.y, 0.0)) * PX;
				upper = mix(card(top, 2).rgb, paint(top, world, aa, blot), smoothstep(thick - aa * 0.5, thick + aa * 0.5, d));
			}
			if (d < aa) {
				lower = paint(low, world, aa, blot);
				// The upper one takes the light from it on the lower right side.
				float shade = (3.0 + 5.0 * max(dot(-normal, vec2(0.45, 0.9)), 0.0)) * PX;
				if (kind_of(low) == LIQUID) {
					lower = mix(own_light(low, card(low, 1).rgb), lower, smoothstep(2.5 * PX, 2.5 * PX + aa, -d));
				} else {
					lower = mix(lower, INK, 0.22 * (1.0 - smoothstep(shade - aa, shade + aa, -d)));
				}
			}
			color = mix(lower, upper, smoothstep(-aa * 0.5, aa * 0.5, d));
			rim = card(d > 0.0 ? top : low, 2).rgb;
		} else {
			color = paint(top, world, aa, blot);
			rim = card(top, 2).rgb;
		}
	}

	float wet = dot(weights(mix(t, rounded(t), shore_rounding)), is_water);
	if (wet > 0.0) {
		float over = 2.0 * wet - 1.0;
		over += wave * (1.0 - abs(over));
		vec2 way = 2.0 * slope(is_water, t);
		float steep = max(length(way), 1.2);
		float d = wet > 0.999 ? 9.0 : over / steep; // tiles from the shore
		vec2 normal = way / steep;
		// The bank: its thickness is seen where the water is in front of it.
		float bank = (2.0 + 4.5 * max(normal.y, 0.0)) * PX;
		color = mix(rim, color, smoothstep(bank - aa * 0.5, bank + aa * 0.5, -d));
		if (d > -aa) {
			Meeting waters = meet(id, is_water, w);
			vec3 base = card(waters.top, 0).rgb;
			vec3 light = card(waters.top, 1).rgb;
			if (waters.low >= 0) { // deep and shallow meet in three steps
				float over = waters.over + wave * (1.0 - min(abs(waters.over), 1.0));
				float blur = aa * 2.0;
				float share = 0.5 * smoothstep(-0.42 - blur, -0.42 + blur, over) + 0.5 * smoothstep(0.3 - blur, 0.3 + blur, over);
				base = mix(card(waters.low, 0).rgb, base, share);
				light = mix(card(waters.low, 1).rgb, light, share);
			}
			// Clear near the shore; darker patches away from it.
			vec3 water = mix(base, light, 0.5 * (1.0 - smoothstep(0.80 - open_blur, 0.80 + open_blur, open)));
			water = mix(water, base * 0.92, 0.6 * blot * smoothstep(0.95 - open_blur, 0.95 + open_blur, open));
			water = mix(water, light, 0.75 * ripples(world, aa, 0.9) * smoothstep(0.75, 0.95, mass.b));
			float under_bank = 6.0 * PX * max(normal.y, 0.0);
			water = mix(water, INK, 0.2 * (1.0 - smoothstep(under_bank, under_bank + aa, d)));
			// Foam: a line that breathes on the shore and another that leaves it.
			float breath = sin(TIME * 1.1 + noise(world * 0.4) * 9.0);
			float start = 5.0 * PX * max(normal.y, 0.0);
			float line = stroke(abs(d - start - (2.0 + breath * 0.7) * PX), 1.3 * PX, aa);
			float away = fract(TIME * 0.16 + noise(world * 0.3 + 8.0));
			float broken = smoothstep(0.42, 0.5, noise(world * 1.7 + 23.0));
			float second = stroke(abs(d - start - (4.0 + away * 9.0) * PX), 0.8 * PX, aa) * (1.0 - away) * broken;
			water = mix(water, vec3(1.0), max(line * 0.85, second * 0.7));
			color = mix(color, water, smoothstep(-aa * 0.5, aa * 0.5, d));
		}
	}

	if (mass.a > 0.0) {
		// Less light next to what stands.
		color = mix(color, INK, 0.34 * smoothstep(0.0, 0.6, mass.a));
	}
	if (mass.g > 0.0 || around(world - CAST).g > 0.0) {
		int wall = 0;
		int ignored = 0;
		float shadow = max(wall_depth(world - CAST, ignored),
			max(wall_depth(world - CAST * 0.66, ignored), wall_depth(world - CAST * 0.33, ignored)));
		color = mix(color, INK, 0.3 * smoothstep(-aa * 0.5, aa * 0.5, shadow));
		// Its flat top is its place moved up; its front, all it goes through.
		float foot = wall_depth(world - vec2(0.0, WALL_DOWN), wall);
		float body = foot;
		float roof = foot;
		for (int i = 1; i <= 4; i++) { // the last one is the top
			int there = 0;
			roof = wall_depth(world + vec2(0.0, mix(-WALL_DOWN, WALL_UP, float(i) * 0.25)), there);
			if (roof > body || (i == 4 && roof > -2.0 * PX)) wall = there;
			body = max(body, roof);
		}
		if (body > -aa) {
			vec3 top_color = card(wall, 0).rgb;
			vec3 face = card(wall, 2).rgb;
			float made_of = card(wall, 2).a; // 0 nothing, 0.5 boards, 1 bricks
			if (made_of > 0.25) {
				vec2 piece = made_of > 0.75 ? pieces(world, vec2(0.75, 0.31), 0.06, aa) : pieces(world.yx + 0.5, vec2(9.0, 0.36), 0.03, aa);
				face = mix(face, top_color, 0.24 * step(0.62, piece.y));
				face = mix(face, INK, 0.4 * piece.x);
			}
			face = mix(face, INK, 0.32 * (1.0 - smoothstep(7.0 * PX - aa, 7.0 * PX + aa, foot)));
			top_color = mix(top_color, card(wall, 1).rgb, blot);
			// A clear edge where the top ends, and a line under it.
			top_color = mix(mix(top_color, vec3(1.0), 0.35), top_color, smoothstep(2.4 * PX - aa * 0.5, 2.4 * PX + aa * 0.5, roof));
			vec3 built = mix(face, INK, 0.75 * smoothstep(-1.7 * PX - aa * 0.5, -1.7 * PX + aa * 0.5, roof));
			built = mix(built, top_color, smoothstep(-aa * 0.5, aa * 0.5, roof));
			built = mix(INK, built, smoothstep(1.8 * PX - aa * 0.5, 1.8 * PX + aa * 0.5, body));
			color = mix(color, built, smoothstep(-aa * 0.5, aa * 0.5, body));
		}
	}
	COLOR.rgb = color;
}
