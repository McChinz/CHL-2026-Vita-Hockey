// The arena's solid parts in a game (nat_arena.gd): the boards and their kick plate, rail and ads, the nets' frames,
// the stands' concrete and seats, the walls, the roof and its lights, the ribbon board and the scoreboard - placed with
// the game's camera and lit with its arena light, then its grade. The same meshes drawn mirrored (mirror = 1) are their
// reflections under the polished ice.
// Each vertex: COLOR its colour (the game's, 0..1) and how much light it takes (a: 0 lit by itself, 1 by the arena),
// UV the atlas (use_tex), UV2.x a glow (screens, lights), UV2.y its shade (ambient occlusion).
shader_type spatial;
render_mode unshaded, cull_disabled, skip_vertex_transform, shadows_disabled, fog_disabled;

#include "res://shaders/chl.gdshaderinc"

uniform sampler2D atlas : filter_linear_mipmap_anisotropic, repeat_disable;
uniform float use_tex = 0.0;
uniform float mirror = 0.0;
uniform float kind = 0.0;          // 0 plain, 1 the boards (puck marks and scuffs), 2 the suites' windows, 3 the stands (dimmer the higher),
                                   // 4 painted steel (a net's frame: the arena in its clear coat; UV: along the tube, round it -
                                   // the net laced on round its back), 5 fabric (a net's skirt: its weave and folds)
uniform float gloss = 0.2;
uniform vec3 tint = vec3(1.0);
uniform vec3 shift = vec3(0.0);    // (a net: its jiggle on its pegs after a goal)
uniform float lace = 0.0;          // (painted steel: the net's lacing round it, a loop every this many ft)

varying vec3 vw;
varying vec3 vn;
varying float vD;

void vertex() {
	vec3 w = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz + shift;
	vn = normalize(mat3(MODEL_MATRIX) * NORMAL);
	if (mirror > 0.5) w.z = -w.z;
	vw = w;
	vec4 p = chl_pos(w); vD = p.w;
	p.y *= sign(PROJECTION_MATRIX[1][1]); p.z = -p.z;
	POSITION = p;
}

void fragment() {
	vec3 c = COLOR.rgb * tint;
	if (use_tex > 1.5) { vec4 t = texture(atlas, UV); c = mix(c, t.rgb, t.a); }   // (a picture over its colour)
	else if (use_tex > 0.5) c *= texture(atlas, UV).rgb;
	vec3 w = vw; if (mirror > 0.5) w.z = -w.z;
	if (kind > 0.5 && kind < 1.5) {
		// the boards: black puck marks low down, grey scuffs where the players lean in, cleaner up top
		vec2 q = vec2(w.x * 0.97 + w.y * 1.03, w.z);
		float h = 1.0 - smoothstep(0.9, 2.6, q.y);
		float pm = smoothstep(0.9, 0.95, chl_noise(q * vec2(4.3, 7.9))) * smoothstep(0.45, 0.7, chl_noise(q * vec2(0.35, 1.0))) * h;
		float sc = smoothstep(0.6, 0.95, chl_noise(q * vec2(0.22, 6.0))) * (0.4 + 0.6 * h);
		c *= 1.0 - 0.6 * pm - 0.07 * sc;
	}
	if (kind > 1.5 && kind < 2.5) {
		// the suites: lit windows between dark mullions, a few with the blinds down
		float u = fract(UV.x), id = floor(UV.x);
		float win = step(0.12, u) * step(u, 0.88) * step(0.2, UV.y) * step(UV.y, 0.82);
		float on = step(0.55, chl_hash(id * 7.1)) * (0.35 + 0.25 * chl_hash(id * 3.7));
		vec3 glass = vec3(0.06, 0.07, 0.09) + vec3(0.04, 0.05, 0.07) * (1.0 - UV.y);
		c = mix(vec3(0.035, 0.04, 0.05), mix(glass, vec3(0.85, 0.7, 0.48), on), win);
	}
	vec3 n = normalize(vn);
	if (kind > 4.5 && kind < 5.5) {
		// fabric: a fine weave, and soft folds where it hangs
		vec2 q = vec2(w.x + w.y, w.z) * 14.0;
		float weave = 0.975 + 0.025 * (step(0.5, fract(q.x)) == step(0.5, fract(q.y)) ? 1.0 : 0.0);
		float fold = 0.95 + 0.05 * sin((w.x * 0.7 + w.y * 1.3) * 2.6 + sin(w.z * 2.0) * 0.8);
		c *= weave * fold;
	}
	vec3 x = mix(c, chl_light_arena(c, n, gloss), COLOR.a);
	if (kind > 3.5 && kind < 4.5) {
		// painted steel: the arena in its clear coat - the roof's lights looking up, the dark crowd level with it, the
		// bright ice and boards looking down - strongest at a glancing angle; a tight highlight of the rafters' light
		vec3 v = normalize(w - chl_e); if (dot(n, v) > 0.0) n = -n;
		vec3 r = reflect(v, n);
		vec3 env = mix(vec3(0.10, 0.11, 0.14), vec3(1.0, 0.98, 0.95), smoothstep(0.3, 0.85, r.z)) + vec3(0.62, 0.68, 0.75) * smoothstep(-0.15, -0.6, r.z);
		float fr = 0.07 + 0.55 * pow(1.0 - abs(dot(n, -v)), 4.0);
		x = mix(x * 0.92, env, fr) + vec3(1.0) * pow(max(0.0, dot(r, normalize(vec3(-0.35, 0.45, 1.0)))), 60.0) * 0.6;
		if (lace > 0.0) {
			// the lacing: the net's edge cord wound round the back of the tube, a loop at every cell
			float a = sin(6.28318 * UV.y);
			float s0 = fract(UV.x / lace + UV.y * 0.8);
			float k = smoothstep(0.2, 0.45, a) * (1.0 - smoothstep(0.08, 0.16, abs(s0 - 0.5)));
			x = mix(x, chl_light_arena(vec3(0.93, 0.94, 0.95), n, 0.05) * (0.78 + 0.22 * a), k);
		}
	}
	if (kind > 2.5 && kind < 3.5) x *= mix(0.86, 0.64, smoothstep(6.0, 44.0, w.z));
	x = x * UV2.y + c * UV2.x;
	x += chl_lamp_light(w) * 0.55;   // (a goal: the lamp's red on the glass's frame, the boards, the net)
	if (mirror > 0.5) x = chl_refl_h(x, w.z, 30.0);
	ALBEDO = chl_grade(x, vD);
}
