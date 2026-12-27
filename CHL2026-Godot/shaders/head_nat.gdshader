// A player's face (nat_skater.gd: the pack's sculpted head, each player's own): the head's blend shapes are his dials
// and his expression (the game's weights); here his eyes are opened to their shape - inside the opening the lid's skin
// sinks back behind the eyeball, so the lid's edge rolls in to meet it (as the game's own headHQ does) - and his skin
// is painted: the picture in his own tone, the lashes along the upper lid and a pink rim along the lower, his stubble
// or beard and his brows in his hair's colour, his freckles, scar or lines. Then lit as skin is - light soaks into it
// and comes back warm in its shadows, a soft sheen on the forehead, the nose and the cheekbones, the pores close up,
// warmer on the nose, the cheeks and the lips. part 1: an eyeball (white, his irises' colour, wet); part 2: his hair
// under the helmet (strands running down and back, in his colour). Mirrored in the ice, unseen by the glow's camera,
// and for the shadows' camera, how high it is - as kit_native.gdshader.
shader_type spatial;
render_mode unshaded, cull_disabled, skip_vertex_transform, shadows_disabled, fog_disabled;

#include "res://shaders/chl.gdshaderinc"
#include "res://shaders/kit_light.gdshaderinc"

uniform sampler2D tex : filter_linear_mipmap, repeat_disable;     // the skin picture (and the ears', the irises')
uniform sampler2D over : filter_linear_mipmap, repeat_disable;    // stubble, beards, marks, brows
uniform float mirror = 0.0;
uniform int part = 0;
uniform float H = 0.2865;                 // (metres: chin to crown - the head's units)
uniform vec3 tint = vec3(1.0);            // his skin over the picture's own
uniform vec3 eye_c = vec3(0.24, 0.1126, 0.5228);   // the left eye's centre (head units)
uniform vec3 c0 = vec3(0.0, 0.0, 0.45);   // the head's middle (its rays)
uniform float hr = 0.049;                 // (how far behind the eyeball the opened lid sinks)
uniform vec4 eyes = vec4(0.056, 0.02, 0.0135, 0.0);   // his eyes' opening: half width, up, down, the outer corner's tilt
uniform float hood = 0.0;
uniform vec2 lid = vec2(0.0);             // his heritage's lids: x the inner corner's fold (and a low, soft crease), y how full the lids are (< 0: deep-set)
uniform vec4 grid = vec4(0.000326, 0.000488, 0.666, 0.999);   // the picture's grid: u, v of point 0, the grid's span in u, v
uniform vec4 hair_box = vec4(0.0);        // the grid's box the beard's and marks' cells cover
uniform vec4 brow_box = vec4(0.0);
uniform vec4 beard_cell = vec4(0.0);      // (pixels in the overlay picture: x, y, w, h; w 0: none)
uniform vec4 mark_cell = vec4(0.0);
uniform vec4 brow_cell = vec4(0.0);
uniform vec2 over_size = vec2(2048.0);
uniform vec3 beard_col = vec3(0.16, 0.11, 0.08);
uniform vec3 brow_col = vec3(0.18, 0.13, 0.09);
uniform vec4 brow_s = vec4(1.0, 0.5, 0.9, 0.0);   // his brows: thickness, arch, how dark, how high
uniform vec4 iris_cell = vec4(0.0);       // (an eyeball: the iris's cell of the skin picture, uv)
uniform vec3 hair_col = vec3(0.23, 0.16, 0.11);
uniform int hair_st = 0;                  // his hair's style (nat_skater.gd hair_line: where it starts)

varying vec3 wn;
varying vec3 vw;
varying vec3 vm;
varying float vD;
varying float vocc;
varying float vglow;
varying float vlid;
varying float vao;

// his eye's opening at u (out from its middle, head units; uh: in half widths, < 0 toward his nose): its upper and lower
// edges. A fold over the inner corner shortens the opening on that side and brings the upper lid down over it
vec2 lid_edges(float u, float uh) {
	float ue = uh < 0.0 ? uh * (1.0 + 0.22 * lid.x) : uh, k = max(0.0, 1.0 - ue * ue);
	float top = eyes.y * pow(k, 0.7) * (1.0 - 0.2 * uh) + eyes.w * u - hood * 0.004 - lid.x * 0.003 * smoothstep(0.2, -0.9, uh);
	return vec2(top, -eyes.z * pow(k, 0.8) + eyes.w * 0.6 * u);
}

void vertex() {
	vec3 p = VERTEX / H; vec3 nn = NORMAL; vlid = -1.0;
	if (part == 0 && COLOR.r > 0.25) {   // (an eye's lids: open them to his shape)
		float sg = COLOR.r > 0.75 ? -1.0 : 1.0; vec3 EC = vec3(eye_c.x, eye_c.y * sg, eye_c.z);
		float u = (p.y - EC.y) * sg, v = p.z - EC.z, uh = u / eyes.x;
		vec2 tb = lid_edges(u, uh); float top = tb.x, bot = tb.y;
		float inn = min(top - v, v - bot); float s = clamp(inn / 0.0075 + 0.5, 0.0, 1.0); s = s * s * (3.0 - 2.0 * s);
		if (p.x < EC.x) s = 0.0;
		if (s > 0.0) {
			vec3 d = normalize(p - c0), oc = c0 - EC; float bb = dot(d, oc), cc = dot(oc, oc) - hr * hr, disc = bb * bb - cc;
			if (disc > 0.0) { float t = -bb + sqrt(disc); vec3 q = c0 + d * t; p = mix(p, q, s); nn = normalize(mix(nn, normalize(q - EC), s)); }
			else s = 0.0;
		}
		vlid = s + (v > 0.0 ? 0.0 : 2.0);
	}
	vm = p; vao = part == 0 ? UV2.y : 1.0;
	vec3 w = (MODEL_MATRIX * vec4(p * H, 1.0)).xyz;
	wn = mat3(MODEL_MATRIX) * nn;
	vocc = PROJECTION_MATRIX[3][3] > 0.5 ? 1.0 : 0.0;
	vglow = abs(PROJECTION_MATRIX[1][1]) > 40.0 ? 1.0 : 0.0;
	if (vocc > 0.5) {
		POSITION = mirror > 0.5 ? vec4(2.0, 2.0, 2.0, 1.0) : PROJECTION_MATRIX * VIEW_MATRIX * vec4(w, 1.0);
		vw = w;
	} else {
		if (mirror > 0.5) w.z = -w.z;
		vw = w;
		vec4 q = chl_pos(w); vD = q.w;
		q.y *= sign(PROJECTION_MATRIX[1][1]); q.z = -q.z;
		POSITION = q;
	}
}

// one of the overlay's cells over its box of the grid (g: where on the grid)
vec4 ovl(vec2 g, vec4 box, vec4 cell) {
	if (cell.z <= 0.0 || g.x < box.x || g.x > box.z || g.y < box.y || g.y > box.w) return vec4(0.0);
	vec2 t = (g - box.xy) / (box.zw - box.xy);
	return texture(over, (cell.xy + t * cell.zw) / over_size);
}

// where his hair starts, head units up from the chin, th degrees round from the middle of his face (nat_skater.gd's
// hair_line: the game's own) - worked out per point, so the hairline is a clean, slightly ragged line, not the mesh's steps
float hair_line(float th, int st) {
	float a = abs(th); float front = (st == 1 || st == 7) ? 0.84 : 0.82; float l;
	if (a < 58.0) l = front + 0.03 * cos(th / 58.0 * PI);
	else if (a < 82.0) l = front - (a - 58.0) / 24.0 * 0.25;
	else if (a < 104.0) l = front - 0.25 - (a - 82.0) / 22.0 * 0.3;
	else l = 0.26;
	if (st == 3 && a > 96.0) l = min(l, 0.26 - min(1.0, (a - 96.0) / 44.0) * 0.36);
	if (st == 5) { if (a > 92.0) l = min(l, 0.2 - min(1.0, (a - 92.0) / 40.0) * 0.55); else if (a > 66.0) l = min(l, 0.6 - (a - 66.0) / 26.0 * 0.45); }
	if (st == 4 && a < 58.0) l -= 0.015;
	return l;
}

float hsh(vec3 p) { return fract(sin(dot(p, vec3(127.1, 311.7, 74.7))) * 43758.5453); }
float vnoise(vec3 p) {
	vec3 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
	return mix(mix(mix(hsh(i), hsh(i + vec3(1, 0, 0)), f.x), mix(hsh(i + vec3(0, 1, 0)), hsh(i + vec3(1, 1, 0)), f.x), f.y),
		mix(mix(hsh(i + vec3(0, 0, 1)), hsh(i + vec3(1, 0, 1)), f.x), mix(hsh(i + vec3(0, 1, 1)), hsh(i + vec3(1, 1, 1)), f.x), f.y), f.z);
}

void fragment() {
	if (vglow > 0.5) ALBEDO = vec3(0.0);
	else if (vocc > 0.5) ALBEDO = vec3(clamp(vw.z / 16.0, 0.0, 1.0));
	else {
		vec3 n = normalize(wn);
		vec3 wp = vw; if (mirror > 0.5) wp.z = -wp.z;
		vec3 v = normalize(wp - chl_e);
		if (dot(n, v) > 0.0) n = -n;
		vec3 c; Mat m = mat_skin(); float ao = clamp(vao, 0.0, 1.0);
		if (part == 1) {   // an eyeball: the picture's iris looked at straight on, the white round it, wet
			vec3 d = normalize(vm);
			c = texture(tex, iris_cell.xy + vec2(0.5 + d.y * 0.5, 0.5 - d.z * 0.5) * iris_cell.zw).rgb;
			c *= 0.86 * mix(0.62, 1.0, smoothstep(-0.2, 0.6, d.x));   // (in the shadow of the lids round its edge)
			c *= mix(0.55, 1.0, smoothstep(0.55, 0.05, d.z));   // (and the upper lid's shadow across its top)
			m = Mat(0.45, 90.0, 0.9, 0.06, 0.0, 0.1, 0.3, vec3(0.0));
		} else if (part == 2) {   // his hair: fine strands running down and back, a little lighter at their tips
			float th = degrees(atan(vm.y, vm.x - c0.x));
			float rag = (vnoise(vec3(th * 0.35, vm.z * 30.0, 1.0)) - 0.5) * 0.03 + (vnoise(vec3(th * 2.0, 0.0, 7.0)) - 0.5) * 0.012;
			if (vm.z < hair_line(th, hair_st) + rag) discard;
			float px = fwidth(vm.z * 90.0) + 1e-4;
			float st = vnoise(vec3(vm.y * 120.0, vm.x * 120.0, vm.z * 14.0)) * 0.6 + vnoise(vec3(vm.y * 300.0, vm.x * 300.0, vm.z * 30.0)) * 0.4;
			c = hair_col * mix(1.0, 0.7 + 0.6 * st, 1.0 - smoothstep(0.4, 1.4, px));
			m = Mat(0.16, 40.0, 0.0, 0.0, 0.18, 0.25, 1.0, vec3(0.0));
		} else {
			vec2 g = (UV - grid.xy) / grid.zw;
			c = texture(tex, UV).rgb * tint;
			// (the picture's a little too orange for skin under arena light - but dark skin keeps its warmth and richness,
			// and shows the light's sheen more: greyed down it reads as mud)
			float dk = 1.0 - smoothstep(0.3, 0.75, dot(tint, vec3(0.3, 0.55, 0.15)));
			c = mix(vec3(dot(c, vec3(0.3, 0.55, 0.15))), c, 0.84 + 0.2 * dk) * (1.0 + 0.1 * dk);
			// no skin is one flat colour: a faint mottle, warmer and cooler; where he shaves, the shadow of the beard
			float mt = vnoise(vm * 9.0) - 0.5; c *= vec3(1.0 + mt * 0.07, 1.0 + mt * 0.035, 1.0 - mt * 0.02);
			float jaw = smoothstep(0.34, 0.22, vm.z) * smoothstep(0.1, 0.24, vm.x) + smoothstep(0.33, 0.29, vm.z) * smoothstep(0.24, 0.2, vm.z) * smoothstep(0.3, 0.36, vm.x);
			float dark = clamp(1.25 - dot(beard_col, vec3(2.0)), 0.0, 1.0);   // (the darker his hair, the more it shows)
			c = mix(c, c * vec3(0.8, 0.82, 0.86), clamp(jaw, 0.0, 1.0) * dark * 0.5);
			// the skin's warmth: a flush on the nose, the cheeks and the lips, the ears pinker
			float front = smoothstep(0.26, 0.42, vm.x) * (1.0 - smoothstep(0.62, 0.72, vm.z)) * smoothstep(0.22, 0.34, vm.z);
			c *= mix(vec3(1.0), vec3(1.06, 0.93, 0.9), front * 0.55);
			// the lids, worked out exactly where this point is against his eye's opening (a clean line however coarse the
			// mesh): the lashes along the upper lid's edge, thickest in the middle, a wet pink rim along the lower, the
			// crease above the upper lid, the socket a little darker round it
			{
				float sg = vm.y > 0.0 ? 1.0 : -1.0; vec3 EC = vec3(eye_c.x, eye_c.y * sg, eye_c.z);
				float u = (vm.y - EC.y) * sg, vv = vm.z - EC.z, uh = u / eyes.x;
				vec2 tb = lid_edges(u, uh); float top = tb.x, bot = tb.y;
				float fo = clamp(lid.x, 0.0, 1.0), ue = uh < 0.0 ? uh * (1.0 + 0.22 * lid.x) : uh;   // (with a fold: the crease low and soft, the lashes tucked under it at the inner corner)
				float near = step(EC.x - 0.03, vm.x) * (1.0 - smoothstep(1.05, 1.35, abs(uh)));
				float aw = fwidth(vv) + 1e-4;
				float lash = (1.0 - smoothstep(0.0, 0.0045 + aw, vv - top)) * smoothstep(-aw, aw * 0.5, vv - top + 0.001) * smoothstep(1.08, 0.7, abs(ue)) * near;
				float rim = (1.0 - smoothstep(0.0, 0.0028 + aw, bot - vv)) * smoothstep(-aw, aw * 0.5, bot - vv + 0.0008) * smoothstep(1.0, 0.6, abs(ue)) * near;
				float crease = exp(-pow((vv - top - 0.016 + 0.0085 * fo - 0.004 * hood) / (0.004 + 0.001 * fo), 2.0)) * smoothstep(1.1, 0.4, abs(uh)) * near * (1.0 - 0.65 * fo);
				float sock = exp(-(uh * uh * 0.55 + pow(vv / 0.05, 2.0))) * near * (1.0 - 0.45 * clamp(lid.y, 0.0, 1.0) + 0.35 * clamp(-lid.y, 0.0, 1.0));
				c *= 1.0 - 0.14 * sock - 0.12 * crease;
				c = mix(c, vec3(0.588, 0.36, 0.33) * tint, rim * 0.7);
				c = mix(c, vec3(0.06, 0.045, 0.04), lash * 0.92);
			}
			vec4 o = ovl(g, hair_box, mark_cell); c = mix(c, o.rgb * tint, o.a);
			o = ovl(g, hair_box, beard_cell); c = mix(c, o.rgb * beard_col, o.a * 0.92);
			{   // his brows, drawn where they grow over each eye: thick at the inner end, tapering to the tail, their arch and
				// weight by his style, their hairs combed out along them
				float sg = vm.y > 0.0 ? 1.0 : -1.0; vec3 EC = vec3(eye_c.x, eye_c.y * sg, eye_c.z);
				float u = (vm.y - EC.y) * sg, uh = u / 0.062, vv = vm.z - EC.z;
				float vb = 0.054 + brow_s.y * 0.013 * (1.0 - pow((uh - 0.15) / 1.25, 2.0)) - 0.005 * uh + brow_s.w;
				float thk = mix(0.0115, 0.0042, smoothstep(-1.0, 1.3, uh)) * brow_s.x;
				float aw = fwidth(vv) + 1e-4;
				float bm = (1.0 - smoothstep(thk - aw, thk + aw * 1.5, abs(vv - vb))) * smoothstep(-1.28, -1.02, uh) * (1.0 - smoothstep(1.12, 1.38, uh)) * step(EC.x - 0.05, vm.x);
				float hairs = vnoise(vec3(u * 700.0, (vv - vb) * 160.0 - uh * 2.0, 3.0)), fine = 1.0 - smoothstep(0.6, 2.0, fwidth(u * 700.0));
				bm *= mix(0.85, 0.55 + 0.7 * hairs, fine) * brow_s.z;
				c = mix(c, brow_col, clamp(bm, 0.0, 1.0));
			}
			// the helmet's brim shades his forehead and brows (the rafters' lights are high over him)
			c *= mix(1.0, 0.72, smoothstep(0.62, 0.76, vm.z) * smoothstep(0.05, 0.25, vm.x));
			// pores and the fine grain of skin, close up (a ripple in its light), fading out further off
			float px = fwidth(vm.x * 400.0) + 1e-4, fine = 1.0 - smoothstep(0.5, 2.0, px);
			float pr = vnoise(vm * 400.0) - 0.5; float gr = vnoise(vm * 130.0) - 0.5;
			n = normalize(n + (vec3(pr, gr, pr * gr) * 0.12) * fine);
			c *= 1.0 + (gr * 0.08 + pr * 0.05) * fine;
			// a soft sheen where skin is oily: the forehead, the nose, the cheekbones
			float oily = smoothstep(0.2, 0.42, vm.x) * smoothstep(0.42, 0.55, vm.z) * (1.0 - smoothstep(0.78, 0.9, vm.z));
			m.spec = 0.1 + 0.16 * oily + 0.1 * dk * (0.4 + oily); m.power = 18.0 + 22.0 * oily;
		}
		vec3 x = player_light(c, n, v, wp, ao, m);
		if (mirror > 0.5) x = chl_refl_h(x, -vw.z, 11.0);
		ALBEDO = chl_grade(x, vD);
	}
}
