// The boards' LED ads (nat_arena.gd), the way an NHL arena's digital dasher boards run: one LED band all the way round
// the rink, between the kick plate and the rail, showing
//   0 the sponsors   a panel each (the arena atlas's ads), the line-up changing every few seconds
//   1 a ticker       the sponsors scrolling round the rink
//   2 a message      big dot-matrix letters marching round (CHL 2026, the teams), over the teams' colours
//   3 a goal         GOAL! and the scorer's name racing round, strobing in his team's colours
// Each change runs round the rink as a wave from where the play is (wipe), a bright line at its front. Close up you see
// the LEDs; it lights itself, and its reflection is in the ice (mirror).
// UV: x how far round the rink (ft), y up the band (0..1).
shader_type spatial;
render_mode unshaded, cull_disabled, skip_vertex_transform, shadows_disabled, fog_disabled;

#include "res://shaders/chl.gdshaderinc"

uniform sampler2D atlas : filter_linear_mipmap_anisotropic, repeat_disable;
uniform vec4 r_ads = vec4(0.007812, 0.404297, 0.5, 0.486328);   // (tex_uv.h TA_ADS: 8 ads, 4 x 2)
uniform float mirror = 0.0;
uniform float per = 520.0;          // the rink's way round (ft)
uniform float t = 0.0;
// what was showing (A) and what's coming in (B): x the mode, y its line-up, z when it started (t), w how fast it scrolls (ft/s)
uniform vec4 stA = vec4(0.0);
uniform vec4 stB = vec4(0.0);
uniform vec3 a1 = vec3(0.1, 0.3, 0.9);
uniform vec3 a2 = vec3(1.0);
uniform vec3 b1 = vec3(0.1, 0.3, 0.9);
uniform vec3 b2 = vec3(1.0);
uniform int msgA[32];
uniform int lenA = 0;
uniform int msgB[32];
uniform int lenB = 0;
uniform float wipe = 1e4;           // how far the change has run (ft, each way)
uniform float wipe_at = 0.0;        // where it started (ft round the rink)

const float PW = 7.6;               // a sponsor's panel (ft: the ads are 3 to 1)
const float DOT = 0.2667;           // the message's LEDs (9 rows on the band)

// a 5 x 7 font: A-Z, 0-9, space ! - . & ' >  (each glyph 7 rows of 5 bits, the top row first)
const int FONT[301] = int[301](
	14,17,17,31,17,17,17, 30,17,17,30,17,17,30, 14,17,16,16,16,17,14, 28,18,17,17,17,18,28, 31,16,16,30,16,16,31,
	31,16,16,30,16,16,16, 14,17,16,23,17,17,15, 17,17,17,31,17,17,17, 14,4,4,4,4,4,14, 7,2,2,2,2,18,12,
	17,18,20,24,20,18,17, 16,16,16,16,16,16,31, 17,27,21,21,17,17,17, 17,17,25,21,19,17,17, 14,17,17,17,17,17,14,
	30,17,17,30,16,16,16, 14,17,17,17,21,18,13, 30,17,17,30,20,18,17, 15,16,16,14,1,1,30, 31,4,4,4,4,4,4,
	17,17,17,17,17,17,14, 17,17,17,17,17,10,4, 17,17,17,21,21,21,10, 17,17,10,4,10,17,17, 17,17,17,10,4,4,4,
	31,1,2,4,8,16,31,
	14,17,19,21,25,17,14, 4,12,4,4,4,4,14, 14,17,1,2,4,8,31, 31,2,4,2,1,17,14, 2,6,10,18,31,2,2,
	31,16,30,1,1,17,14, 6,8,16,30,17,17,14, 31,1,2,4,8,8,8, 14,17,17,14,17,17,14, 14,17,17,15,1,2,12,
	0,0,0,0,0,0,0, 4,4,4,4,4,0,4, 0,0,0,31,0,0,0, 0,0,0,0,0,12,12, 12,18,20,8,21,18,13, 4,4,8,0,0,0,0,
	16,8,4,2,4,8,16);

varying vec3 vw;
varying float vD;

void vertex() {
	vec3 w = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	if (mirror > 0.5) w.z = -w.z;
	vw = w;
	vec4 p = chl_pos(w); vD = p.w;
	p.y *= sign(PROJECTION_MATRIX[1][1]); p.z = -p.z;
	POSITION = p;
}

vec3 ad(float k, vec2 u) {   // sponsor k's picture, u across it (0..1) and up (0..1)
	float a = mod(k, 8.0); vec2 c = vec2(mod(a, 4.0), floor(a / 4.0));
	vec2 q = vec2((c.x + clamp(u.x, 0.01, 0.99)) * 0.25, (c.y + 1.0 - clamp(u.y, 0.02, 0.98)) * 0.5);
	return texture(atlas, mix(r_ads.xy, r_ads.zw, q)).rgb;
}

// a message in dot-matrix letters marching round the rink (s: how far round, v: up the band)
float letters(float s, float v, int len, bool isA) {
	if (len <= 0) return 0.0;
	float pdots = float(len + 3) * 6.0;              // (the message, then a gap)
	float xd = mod(s / DOT, pdots); float yd = (1.0 - v) * 9.0;
	float ci = floor(xd / 6.0), cx = floor(mod(xd, 6.0)), ry = floor(yd) - 1.0;
	vec2 f = vec2(fract(xd), fract(yd));
	float dotk = 1.0 - smoothstep(0.30, 0.42, length(f - 0.5));
	if (ci >= float(len) || cx > 4.0 || ry < 0.0 || ry > 6.0) {
		if (ci == float(len) + 1.0 && cx < 5.0 && ry >= 0.0 && ry <= 6.0) {   // (a chevron in the gap)
			int row = FONT[42 * 7 + int(ry)]; return float((row >> (4 - int(cx))) & 1) * dotk * 0.75; }
		return 0.0; }
	int g = isA ? msgA[int(ci)] : msgB[int(ci)];
	int row = FONT[g * 7 + int(ry)];
	return float((row >> (4 - int(cx))) & 1) * dotk;
}

vec3 show(vec4 st, vec3 c1, vec3 c2, float s, float v, bool isA) {
	float mode = st.x, age = t - st.z;
	float sc = s + st.w * age;                       // (scrolling)
	if (mode < 1.5) {   // the sponsors: a panel each (mode 1: scrolling round)
		float k = floor(sc / PW), u = fract(sc / PW);
		vec3 c = ad(k * 3.0 + st.y, vec2(u, v));
		float gap = smoothstep(0.0, 0.015, u) * smoothstep(1.0, 0.985, u);
		return c * gap;
	}
	float on = letters(sc, v, isA ? lenA : lenB, isA);
	float lit = 0.07 * (1.0 - smoothstep(0.30, 0.42, length(fract(vec2(sc / DOT, (1.0 - v) * 9.0)) - 0.5)));   // (the dark LEDs)
	if (mode < 2.5) {   // a message over the teams' colours, a slow sweep between them
		float sw = 0.5 + 0.5 * sin(s * 0.06 - age * 1.4);
		vec3 bg = mix(c1, c2, sw) * (0.22 + 0.1 * v);
		return mix(bg + vec3(lit), vec3(1.0), on);
	}
	// a goal: the scorer's colour strobing, bright and dark bands racing round under the letters (c2: their ink)
	float strobe = step(0.5, fract(age * 2.4));
	float band = step(0.5, fract(s / 9.0 - age * 2.2));
	vec3 bg = c1 * mix(0.38, 0.9, band) * mix(0.72, 1.0, strobe) + vec3(lit);
	return mix(bg, c2 * 1.05, on);
}

void fragment() {
	float s = UV.x, v = UV.y;
	// the change, running both ways round the rink from where it started
	float ds = mod(s - wipe_at + per * 4.0, per); ds = min(ds, per - ds);
	bool newer = ds < wipe;
	vec3 c = newer ? show(stB, b1, b2, s, v, false) : show(stA, a1, a2, s, v, true);
	c += vec3(0.9, 0.95, 1.0) * exp(-pow((ds - wipe) / 0.9, 2.0)) * step(wipe, per * 0.5 + 2.0);   // (its front)
	// the LEDs themselves, close up; a little of the arena's light off the panel's face
	float px = 0.055; vec2 g = abs(fract(vec2(s, vw.z) / px) - 0.5);
	float grid = mix(1.0, 0.72 + 0.28 * (1.0 - smoothstep(0.32, 0.5, max(g.x, g.y))), 1.0 - smoothstep(0.25, 0.6, fwidth(s / px)));
	c = c * grid * 1.04 + vec3(0.025, 0.03, 0.035);
	if (mirror > 0.5) c = chl_refl(c);
	// (for the glow's camera - broadcast.gd, a 1-degree lens - its light alone: the deep colours most, as LEDs bloom)
	if (abs(PROJECTION_MATRIX[1][1]) > 40.0) { float mx = max(c.r, max(c.g, c.b)); ALBEDO = c * c * (0.6 + 0.4 * mx) * (mirror > 0.5 ? 0.6 : 1.0); }
	else ALBEDO = chl_grade(c, vD);
}
