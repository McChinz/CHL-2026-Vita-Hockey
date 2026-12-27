// What's on a skater's sweater, painted by where each point of it sits on him standing in the bind pose (the mesh
// carries that: kit_native.gdshader's rest), so it rides the cloth however he moves: the crest on his chest, his number
// and name across his back, the collar's laced V with the league's shield, his number on each shoulder. Each mark is a
// flat panel in that pose (kit_decals.gdshaderinc, from the pack's anchors), seen straight on: a point takes the mark
// under it if it's close enough to the panel's plane. Numbers and letters come from the jersey sheet (kit_glyphs.png:
// white fill, dark outline - the fill and the outline each take their own colour), the crest from the team's picture.
// Sizes are the C++ game's (sk_draw3d.cpp number, nameBar, emblem3D), in the pack's skater units (DC_SU), a little
// bigger where the real thing is: an NHL back number is a foot tall.

#include "res://shaders/kit_decals.gdshaderinc"
#include "res://shaders/kit_decals_goalie.gdshaderinc"

uniform sampler2D glyphs : filter_linear_mipmap, repeat_disable;
uniform sampler2D crest : filter_linear_mipmap, repeat_disable;
uniform float has_crest = 0.0;
uniform float num = -1.0;          // his number (< 0: none)
uniform vec4 nm0 = vec4(-1.0);     // his last name: the sheet's glyphs (10-35: A-Z), < 0 past its end (12 in three)
uniform vec4 nm1 = vec4(-1.0);
uniform vec4 nm2 = vec4(-1.0);
uniform vec3 num_fill = vec3(1.0);
uniform vec3 num_line = vec3(0.1);
uniform vec3 num_sleeve = vec3(1.0);
uniform vec3 lace_col = vec3(1.0);
uniform vec3 collar_col = vec3(1.0);   // (a goalie's collar insert, round the V-neck's colour)
uniform vec3 vneck_col = vec3(1.0);
uniform float stripes = 0.0;       // (an official's sweater: black and white stripes up and down it; 2 a referee's, with an orange band round each arm)

const vec2 TRI[3] = vec2[3](vec2(-1.0, 0.175), vec2(1.0, 0.175), vec2(0.0, -1.0));   // (a goalie's collar V: .035 above, .2 below, x .13)
const vec2 SHIELD[9] = vec2[9](vec2(-0.5, 0.46), vec2(0.0, 0.5), vec2(0.5, 0.46), vec2(0.49, 0.05), vec2(0.42, -0.22), vec2(0.24, -0.41), vec2(0.0, -0.5), vec2(-0.24, -0.41), vec2(-0.42, -0.22));

// one glyph of the sheet (0-9 digits, 10-35 letters) at q (0..1 across, 0..1 up), its size on screen from g (q's
// gradients): its fill (1 the glyph's fill, 0 its outline) and how much of it is there
vec2 kj_glyph(float gi, vec2 q, vec4 g) {
	if (gi < 0.0 || q.x < 0.0 || q.x > 1.0 || q.y < 0.0 || q.y > 1.0) return vec2(0.0);
	float col = mod(gi, 8.0), row = floor(gi / 8.0 + 0.001);
	vec2 uv = vec2((col * 100.0 + 4.0 + q.x * 92.0) / 800.0, (row * 136.0 + 4.0 + (1.0 - q.y) * 128.0) / 680.0);
	vec2 sc = vec2(92.0 / 800.0, -128.0 / 680.0);
	vec4 t = textureGrad(glyphs, uv, g.xy * sc, g.zw * sc);
	return vec2(t.r, t.a);
}

// a line of glyphs (the sheet's: up to 12, in ga gb gc, < 0 past the end) centred on st's origin, h0 tall, spaced by
// their ink as real lettering is (gap: between one's ink and the next's, of the height) and squeezed across, as the
// game's nameBar does, to fit mw (a little shorter too, down to .8 of it); g: st's gradients. Painted over c
vec3 kj_text(vec3 c, vec2 st, vec4 g, vec4 ga, vec4 gb, vec4 gc, float h0, float mw, float gap, vec3 fill, vec3 line) {
	float w0 = h0 * 0.72, tot = 0.0, n = 0.0;
	for (int k = 0; k < 12; k++) {
		float gi = k < 4 ? ga[k] : (k < 8 ? gb[k - 4] : gc[k - 8]);
		if (gi < 0.0) break;
		vec2 ink = KJ_INK[int(gi + 0.5)]; tot += (ink.y - ink.x) * w0 + (k > 0 ? gap * h0 : 0.0); n += 1.0;
	}
	float sx = tot > mw ? mw / tot : 1.0, h = h0 * max(0.8, sx);
	float x = st.x / sx + tot * 0.5;
	if (n < 0.5 || x < 0.0 || x > tot || abs(st.y) > h * 0.5) return c;
	vec4 gg = vec4(g.x / (w0 * sx), g.y / h, g.z / (w0 * sx), g.w / h);   // (the gradients in a glyph's own 0..1)
	float pen = 0.0;
	for (int k = 0; k < 12; k++) {
		if (float(k) >= n) break;
		float gi = k < 4 ? ga[k] : (k < 8 ? gb[k - 4] : gc[k - 8]);
		vec2 ink = KJ_INK[int(gi + 0.5)]; float org = pen - ink.x * w0;
		if (x >= org && x <= org + w0) {
			vec2 t = kj_glyph(gi, vec2((x - org) / w0, st.y / h + 0.5), gg);
			c = mix(c, mix(line, fill, t.x), t.y);
		}
		pen += (ink.y - ink.x) * w0 + gap * h0;
	}
	return c;
}

// a mark's panel: where p sits on it (across to the reader's right, up), and how far off its plane
vec3 kj_on(vec3 p, vec3 P, vec3 N, vec3 U, vec3 R) { vec3 d = p - P; return vec3(dot(d, R), dot(d, U), dot(d, N)); }

float kj_seg(vec2 p, vec2 a, vec2 b) { vec2 pa = p - a, ba = b - a; float h = clamp(dot(pa, ba) / dot(ba, ba), 0.0, 1.0); return length(pa - ba * h); }

// how far inside the shield (sz its size, o its centre) s is - its edge clockwise, so inside is right of each: > 0 in
float kj_in_shield(vec2 s, vec2 o, vec2 sz) {
	float dmin = 1e9;
	for (int i = 0; i < 9; i++) { vec2 a = SHIELD[i] * sz + o, e = SHIELD[(i + 1) % 9] * sz + o - a; dmin = min(dmin, (e.y * (s.x - a.x) - e.x * (s.y - a.y)) / length(e)); }
	return dmin;
}
float kj_in_tri(vec2 s, vec2 o, vec2 sz) {
	float dmin = 1e9;
	for (int i = 0; i < 3; i++) { vec2 a = TRI[i] * sz + o, e = TRI[(i + 1) % 3] * sz + o - a; dmin = min(dmin, (e.y * (s.x - a.x) - e.x * (s.y - a.y)) / length(e)); }
	return dmin;
}

// the collar's V (a goalie's: its insert, in the collar's colour edged round the V-neck's), its lace crossed in an X,
// the league's shield above it with CHL across it. s: on the panel, in the body's units (fw: a pixel in them)
vec3 kj_collar(vec3 c, vec2 s, float fw, vec4 g, bool gk) {
	if (gk) {
		vec2 sc = vec2(0.0);
		c = mix(c, collar_col, smoothstep(-fw, fw, kj_in_tri(s, sc, vec2(0.13, 0.2))));
		c = mix(c, vneck_col, smoothstep(-fw, fw, kj_in_tri(s, sc, vec2(0.13, 0.2) * 0.66)));
	}
	vec2 lo = gk ? vec2(0.0, -0.06) : vec2(0.0, -0.075), lv = gk ? vec2(0.045, 0.05) : vec2(0.042, 0.048); float lw = gk ? 0.012 : 0.011;
	float dl = min(kj_seg(s, lo - lv, lo + lv), kj_seg(s, lo + vec2(lv.x, -lv.y), lo + vec2(-lv.x, lv.y)));
	c = mix(c, lace_col * 0.92, 1.0 - smoothstep(lw - fw, lw + fw, dl));
	vec2 sc = gk ? vec2(0.0, 0.01) : vec2(0.0, 0.025), sz = gk ? vec2(0.085, 0.1) : vec2(0.08, 0.095);
	c = mix(c, vec3(0.79, 0.81, 0.84), smoothstep(-fw, fw, kj_in_shield(s, sc, sz)));
	c = mix(c, vec3(0.08, 0.09, 0.11), smoothstep(-fw, fw, kj_in_shield(s, sc, sz * 0.8)));
	return kj_text(c, s - sc - vec2(0.0, 0.12 * sz.y), g, vec4(12.0, 17.0, 21.0, -1.0), vec4(-1.0), vec4(-1.0), 0.36 * sz.y, 0.62 * sz.x, 0.04, vec3(0.95, 0.96, 0.97), vec3(0.08, 0.09, 0.11));
}

// a panel's gradients across the screen (on it: across, up)
vec4 kj_grad(vec3 dx, vec3 dy, vec3 R, vec3 U) { return vec4(dot(dx, R), dot(dx, U), dot(dy, R), dot(dy, U)); }

// the sweater's marks over its colour c at p (the point in the bind pose; dx, dy: its gradients across the screen);
// gk: a goalie's sweater (his own panels and sizes: kit_decals_goalie.gdshaderinc; no shoulder numbers)
vec3 kit_jersey(vec3 c, vec3 p, vec3 dx, vec3 dy, bool gk) {
	float su = gk ? DG_S : DC_SU;
	vec4 none = vec4(-1.0);
	float nn = floor(num + 0.5);
	if (stripes > 0.5 && !gk) {   // (an inch and a half each, round him)
		vec3 R = normalize(DC_CREST_R); float u = dot(p, R) / (0.13 * su);
		float w = length(vec2(dot(dx, R), dot(dy, R))) / (0.13 * su) + 1e-4;
		float st = smoothstep(0.5 - w, 0.5 + w, abs(fract(u) - 0.5) * 2.0);
		c = mix(c, vec3(0.06, 0.065, 0.08), st);
		if (stripes > 1.5) {   // (a referee: the orange band round each upper arm, under the shoulder's number)
			for (int side = 0; side < 2; side++) {
				vec3 P = side == 0 ? DC_SLEEVE_L_P : DC_SLEEVE_R_P, N = side == 0 ? DC_SLEEVE_L_N : DC_SLEEVE_R_N, U = side == 0 ? DC_SLEEVE_L_U : DC_SLEEVE_R_U;
				vec3 d = p - P; float al = dot(d, U) / su, nz = dot(d, N) / su; vec3 rr = d - U * dot(d, U);
				float fw = length(vec2(dot(dx, U), dot(dy, U))) / su + 1e-4;
				float band = smoothstep(-0.3 - fw, -0.3 + fw, al) * (1.0 - smoothstep(-0.17 - fw, -0.17 + fw, al));
				band *= step(-0.42, nz) * step(length(rr) / su, 0.42);
				c = mix(c, vec3(0.98, 0.4, 0.07), band);
			}
		}
	}
	vec4 nd = nn >= 10.0 ? vec4(floor(nn / 10.0), nn - 10.0 * floor(nn / 10.0), -1.0, -1.0) : vec4(nn, -1.0, -1.0, -1.0);
	// the crest
	{
		vec3 P = gk ? DG_CREST_P : DC_CREST_P, N = gk ? DG_CREST_N : DC_CREST_N, U = gk ? DG_CREST_U : DC_CREST_U, R = gk ? DG_CREST_R : DC_CREST_R;
		vec3 o = kj_on(p, P, N, U, R); float cr = (gk ? 0.27 : 0.2) * su;
		if (has_crest > 0.5 && abs(o.x) < cr && abs(o.y) < cr && o.z > -0.06 && o.z < 0.05) {
			vec2 uv = vec2(o.x / (2.0 * cr) + 0.5, 0.5 - o.y / (2.0 * cr));
			vec4 g = kj_grad(dx, dy, R, U) / (2.0 * cr);
			vec4 t = textureGrad(crest, uv, vec2(g.x, -g.y), vec2(g.z, -g.w));
			c = mix(c, t.rgb, t.a);
		}
	}
	// the number on his back (a foot tall, as the NHL's are; a skater's a touch lower than the pack's anchor, clear of
	// his name)
	if (num >= 0.0) {
		vec3 P = gk ? DG_NUMBER_P : DC_NUMBER_P - DC_NUMBER_U * 0.02, N = gk ? DG_NUMBER_N : DC_NUMBER_N, U = gk ? DG_NUMBER_U : DC_NUMBER_U, R = gk ? DG_NUMBER_R : DC_NUMBER_R;
		vec3 o = kj_on(p, P, N, U, R);
		if (o.z > -0.07 && o.z < 0.06) c = kj_text(c, o.xy, kj_grad(dx, dy, R, U), nd, none, none, 0.5 * su, 1.0, 0.03, num_fill, num_line);
	}
	// his name across the shoulders
	if (nm0.x >= 0.0) {
		vec3 P = gk ? DG_NAME_P : DC_NAME_P, N = gk ? DG_NAME_N : DC_NAME_N, U = gk ? DG_NAME_U : DC_NAME_U, R = gk ? DG_NAME_R : DC_NAME_R;
		vec3 o = kj_on(p, P, N, U, R);
		if (o.z > -0.06 && o.z < 0.05) c = kj_text(c, o.xy, kj_grad(dx, dy, R, U), nm0, nm1, nm2, (gk ? 0.17 : 0.15) * su, (gk ? 1.05 : 0.82) * su, 0.06, num_fill, num_line);
	}
	// the collar's V
	{
		vec3 P = gk ? DG_COLLAR_P : DC_COLLAR_P, N = gk ? DG_COLLAR_N : DC_COLLAR_N, U = gk ? DG_COLLAR_U : DC_COLLAR_U, R = gk ? DG_COLLAR_R : DC_COLLAR_R;
		vec3 o = kj_on(p, P, N, U, R);
		if (abs(o.x) < 0.14 * su && abs(o.y) < 0.22 * su && abs(o.z) < 0.05) {
			vec4 g = kj_grad(dx, dy, R, U) / su;
			c = kj_collar(c, o.xy / su, max(length(g.xz), length(g.yw)), g, gk);
		}
	}
	// his number on each shoulder (a skater's)
	if (num >= 0.0 && !gk) {
		vec3 sl = dot(num_sleeve, vec3(0.299, 0.587, 0.114)) > 0.55 ? vec3(0.09, 0.13, 0.18) : vec3(0.97, 0.98, 0.99);
		for (int side = 0; side < 2; side++) {
			vec3 P = side == 0 ? DC_SLEEVE_L_P : DC_SLEEVE_R_P, N = side == 0 ? DC_SLEEVE_L_N : DC_SLEEVE_R_N, U = side == 0 ? DC_SLEEVE_L_U : DC_SLEEVE_R_U, R = side == 0 ? DC_SLEEVE_L_R : DC_SLEEVE_R_R;
			vec3 o = kj_on(p, P, N, U, R);
			if (o.z > -0.04 && o.z < 0.04) c = kj_text(c, o.xy, kj_grad(dx, dy, R, U), nd, none, none, 0.2 * su, 1.0, 0.03, num_sleeve, sl);
		}
	}
	return c;
}
