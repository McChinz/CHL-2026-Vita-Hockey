// The players' shadows on the ice (nat_arena.gd), worked out once a frame for the whole rink: from the players' heights
// seen straight down (occ: kit_native.gdshader writes them for a camera over centre ice), a soft shadow away from each
// of the eight banks of lights in the roof - each fainter the farther its light - the way NHL ice shows a fan of faint
// shadows round every player, and the dark right under the skates and pads where they meet the ice. 1: lit.
shader_type canvas_item;
render_mode blend_disabled;

uniform sampler2D occ : filter_linear, repeat_disable;
uniform vec4 area = vec4(-5.0, -10.0, 210.0, 105.0);   // (the maps: x, y of a corner and their size, ft)
uniform float strength = 0.6;

const vec2 LXY[8] = vec2[8](vec2(32.0, 22.95), vec2(78.0, 22.95), vec2(122.0, 22.95), vec2(168.0, 22.95),
	vec2(32.0, 62.05), vec2(78.0, 62.05), vec2(122.0, 62.05), vec2(168.0, 62.05));
const float LZ = 74.0;

float occH(vec2 p) { return texture(occ, vec2((p.x - area.x) / area.z, 1.0 - (p.y - area.y) / area.w)).r * 16.0; }

void fragment() {
	vec2 p = area.xy + vec2(UV.x, 1.0 - UV.y) * area.zw;
	float sh = 0.0, tw = 0.0;
	for (int i = 0; i < 8; i++) {
		vec2 d = LXY[i] - p; float hl = max(length(d), 0.5); vec2 dir = d / hl; float slope = LZ / hl;
		float wt = 1.0 / (1.0 + (hl * hl + LZ * LZ) / 5200.0);
		float reach = min(11.0 / slope, 16.0), o = 0.0;
		for (int k = 0; k < 6; k++) {
			float t = reach * (float(k) + 0.35) / 6.0;
			float h = occH(p + dir * t);
			o = max(o, step(0.04, h) * smoothstep(t * slope - 0.9, t * slope + 0.5, h));
		}
		sh += wt * o; tw += wt;
	}
	sh /= tw;
	// under and round them: the dark where skates and pads meet the ice, and a soft halo where the whole roof's light
	// is cut off by the player standing over it
	float ao = 0.0, halo = 0.0;
	for (int k = 0; k < 8; k++) {
		float a = 6.2832 * float(k) / 8.0; vec2 dv = vec2(cos(a), sin(a));
		float h = occH(p + dv * 0.75); ao += step(0.04, h) * (1.0 - smoothstep(1.2, 3.5, h));
		halo += step(0.04, occH(p + dv * 1.6)) + step(0.04, occH(p + dv.yx * vec2(1.0, -1.0) * 2.6)) * 0.6;
	}
	ao /= 8.0; halo /= 12.8;
	COLOR = vec4(vec3(clamp(1.0 - strength * sh - 0.32 * ao - 0.22 * halo, 0.0, 1.0)), 1.0);
}
