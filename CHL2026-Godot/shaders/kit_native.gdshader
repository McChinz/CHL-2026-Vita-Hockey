// The players in a game, drawn by Godot for the C++ game (natives.gd): skinned on the GPU, placed with the game's own
// camera (chl.gdshaderinc), and lit the way an NHL arena lights them for television: the eight banks of lights high
// over the ice (nat_arena.gd LIGHTS - the tops of shoulders and helmets brightest, a highlight of each bank in anything
// glossy), the bright ice bouncing light up under them, the dark stands round them, and a rim of light along the
// outline. Each part answers the light as what it's made of (kind, and on a body each colour slot):
//   jersey  knit polyester - matte, with a sheen at a glancing angle and the knit close up
//   pants   nylon shell - a soft, broad shine     socks  knit - matte
//   gloves  nylon and leather                      helmet, mask  glossy plastic - the arena in it, a spark of each light
//   skates  a glossy boot on a steel blade         skin  soft, warm in its shadows    stick  satin carbon, matte tape
//   pads    a goalie's synthetic leather, its stitched channels
// A second camera (nat_arena.gd: the shadows) looks straight down on the players: for it this writes how high each
// point of them is, which makes their shadows on the ice. A third (broadcast.gd: the boards' glow) sees them black.
// The models' space is turned into the game's (feet, z up) by the parent node (natives.gd), so MODEL_MATRIX takes a
// point straight into the game's world.
shader_type spatial;
render_mode unshaded, cull_disabled, skip_vertex_transform, shadows_disabled, fog_disabled;

#include "res://shaders/chl.gdshaderinc"
#include "res://shaders/kit_light.gdshaderinc"
#include "res://shaders/kit_jersey.gdshaderinc"

uniform sampler2D pal : filter_nearest, repeat_disable;
uniform sampler2D tex : filter_linear_mipmap, repeat_enable;
uniform float use_pal = 1.0;
uniform float use_tex = 0.0;
uniform vec4 flat_col = vec4(1.0);
uniform float gloss = 0.1;
uniform float mirror = 0.0;        // (the next pass: his reflection, upside down under the polished ice)
uniform int kind = 0;              // 0 a skater's body, 1 gloves, 2 a helmet, 3 skates, 4 skin, 5 a stick, 6 a goalie's body, 7 his gear, 8 his mask
uniform float rest_uv = 0.0;       // the mesh carries its bind pose (UV, UV2.y; UV2.x: slot + .05 + .85 ao): his sweater's marks (kit_jersey)
uniform vec4 build = vec4(0.0);    // his build (nat_skater.gd _build): how far his torso, shoulder pads, arms and legs are filled out (metres)
uniform vec4 slim = vec4(0.0);     // ... and a lean or narrow man's: how much of each part's own thickness is taken in (COLOR.r: the point's distance from the part's middle, / .4 m)

varying vec3 wn;
varying vec3 vw;
varying vec3 vm;
varying float v_slot;
varying float v_ao;
varying float vD;
varying float vocc;
varying float vglow;
varying vec3 vrest;

void vertex() {
	if (rest_uv > 0.5 && kind == 0 && dot(build, build) + dot(slim, slim) > 0.0) {   // (his build: the body filled out along its surface, by where on him it is)
		vec3 r = vec3(UV, UV2.y); float ax = abs(r.x);
		float arm = smoothstep(0.25, 0.35, ax) * smoothstep(0.98, 1.1, r.y);
		float leg = 1.0 - smoothstep(0.84, 0.97, r.y);
		float torso = (1.0 - arm) * (1.0 - leg);
		float sh = smoothstep(1.3, 1.46, r.y) * smoothstep(0.1, 0.2, ax) * (1.0 - smoothstep(0.42, 0.52, ax));
		float neck = smoothstep(1.48, 1.58, r.y) * (1.0 - smoothstep(0.08, 0.16, ax));   // (not the collar: his head stays put)
		float thighs = leg * smoothstep(0.55, 0.7, r.y);   // (the breezers fill out most; the socks less)
		float d = (torso * build.x + sh * build.y + arm * build.z + leg * build.w * (0.55 + 0.45 * thighs)) * (1.0 - neck);
		// (a lean man's kit a size smaller: each part taken in by its own share - the pads and the sweater keep their shape)
		d -= COLOR.r * 0.4 * ((torso - sh * torso) * slim.x + sh * slim.y + arm * slim.z + leg * slim.w) * (1.0 - neck);
		VERTEX += normalize(NORMAL) * d;
	}
	vec3 w = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	wn = mat3(MODEL_MATRIX) * NORMAL;
	vm = VERTEX;
	vocc = PROJECTION_MATRIX[3][3] > 0.5 ? 1.0 : 0.0;   // (the shadows' camera, straight down: orthographic)
	vglow = abs(PROJECTION_MATRIX[1][1]) > 40.0 ? 1.0 : 0.0;   // (the glow's camera, broadcast.gd: a 1-degree lens - he only hides what glows)
	if (vocc > 0.5) {
		POSITION = mirror > 0.5 ? vec4(2.0, 2.0, 2.0, 1.0) : PROJECTION_MATRIX * VIEW_MATRIX * vec4(w, 1.0);
		vw = w;
	} else {
		if (mirror > 0.5) w.z = -w.z;
		vw = w;
		vec4 p = chl_pos(w); vD = p.w;
		p.y *= sign(PROJECTION_MATRIX[1][1]); p.z = -p.z;
		POSITION = p;
	}
	if (rest_uv > 0.5) { v_slot = floor(UV2.x); v_ao = (fract(UV2.x) - 0.05) / 0.85; vrest = vec3(UV, UV2.y); }
	else { v_slot = UV2.x; v_ao = UV2.y; vrest = vec3(0.0); }
}

void fragment() {
	vec3 rdx = dFdx(vrest), rdy = dFdy(vrest);   // (the bind pose's gradients: the marks' sharpness)
	if (vglow > 0.5) ALBEDO = vec3(0.0);
	else if (vocc > 0.5) {
		ALBEDO = vec3(clamp(vw.z / 16.0, 0.0, 1.0));   // (how high: the shadows read it)
	} else {
		vec3 n = normalize(wn);
		vec3 wp = vw; if (mirror > 0.5) wp.z = -wp.z;
		vec3 v = normalize(wp - chl_e);
		if (dot(n, v) > 0.0) n = -n;   // (the side facing the camera)
		int slot = int(v_slot + 0.5);
		vec3 c = use_pal > 0.5 ? texelFetch(pal, ivec2(slot, 0), 0).rgb : flat_col.rgb;
		float ao = use_pal > 0.5 ? clamp(v_ao, 0.0, 1.0) : 1.0;
		if (use_tex > 0.5) c *= texture(tex, UV).rgb;
		// what it's made of
		Mat m = mat_plain(gloss);
		if (kind == 0 || kind == 6) {
			bool pants = kind == 0 ? (slot == 3 || slot == 6) : (slot == 3 || slot == 4 || slot == 8);
			bool sock = kind == 0 && (slot == 4 || slot >= 26);
			if (pants) m = mat_nylon(); else if (sock) m = mat_knit(); else m = mat_jersey();
			float kf = pants ? 1.0 : knit(vm, wp, vD);
			c *= kf;
			if (rest_uv > 0.5 && kind == 0) {   // (the cloth's folds: the light bent by them, their valleys a little darker)
				float fr = 1.0 - smoothstep(18.0, 60.0, vD);
				if (fr > 0.0) {
					// (the folds' field in feet: the bind pose's metres scaled as the game scales him, about 2.1x... a fold is a fold)
					float h = folds(vrest, pants) * fr;
					n = fold_n(n, wp, h * 3.28, 1.0);
					c *= 1.0 - 0.14 * clamp(-h / 0.012, 0.0, 1.0);
				}
			}
			if (rest_uv > 0.5 && !pants && !sock) c = kit_jersey(c, vrest, rdx, rdy, kind == 6);
		}
		else if (kind == 1) { if (slot == 3) m = mat_leather(); else m = mat_nylon(); }
		else if (kind == 2 || kind == 8) m = mat_gloss();
		else if (kind == 3) { if (slot == 2) m = mat_steel(); else if (slot == 0 || slot == 4) m = mat_gloss(); else m = mat_plain(0.3); }
		else if (kind == 4) m = mat_skin();
		else if (kind == 5) {
			if (use_pal > 0.5 && slot == 1) {   // (a blade's tape: matte cloth, wound on in overlapping turns)
				m = mat_plain(0.04);
				float q = (vm.x * 26.0 + vm.z * 14.0); float w = fwidth(q) + 1e-4;
				c *= 1.0 - 0.13 * (1.0 - smoothstep(0.0, 0.12 + w, abs(fract(q) - 0.5) * 2.0 - 0.78)) * (1.0 - smoothstep(0.3, 0.8, w));
			} else m = mat_satin();
		}
		else if (kind == 7) { m = mat_leather(); c *= channels(vm); }
		vec3 x = player_light(c, n, v, wp, ao, m);
		if (mirror > 0.5) x = chl_refl_h(x, -vw.z, 11.0);
		ALBEDO = chl_grade(x, vD);
	}
}
