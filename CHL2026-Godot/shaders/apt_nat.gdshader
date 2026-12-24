// The Be a Pro apartment (nat_apt.gd), drawn by Godot with the game's camera: apt.cpp builds it as ever and hands over
// each vertex as painted (natworld.h NatApt), with what it's made of, whose switch lights it and how much of each bulb
// reaches it past the walls. Lit here, per pixel:
//   the bulbs        bare, each on its switch (fading on and off): a hot spot round each on the ceiling and the walls
//                    near it, the room beyond falling off; what stands between a bulb and the floor casts its shadow
//   the sun          through the south and west windows, low in the afternoon: a patch of each window on the floor,
//                    the furniture, the far wall - its frame and its cross in it, and the furniture's shadows
//   daylight         each room's windows lighting it softly (none in the bathroom); the light round a lit room
//   the shade        the floor plan's (apt_ao: the corners, under and round the furniture), the walls' feet and tops
//   what it's made of  paint's stipple, carpet's pile, the planks' grain, marble's polish, fabric's weave and sheen,
//                    tile's grout, metal's glint; the bulbs, the screens and the sky glow (the glow camera sees only those)
// The floor plan (apt_ao, 4 texels a foot): R, G the shade; B how tall what stands there is (the shadows march over it).
shader_type spatial;
render_mode unshaded, cull_disabled, skip_vertex_transform, shadows_disabled, fog_disabled, depth_draw_opaque;

#include "res://shaders/chl.gdshaderinc"

uniform vec4 lamp_p[12];      // each bulb: x y z, its strength
uniform float lamp_on[12];    // (eased: a bulb fades up and down)
uniform int nlamp = 0;
uniform float room_on[6];     // each switch, eased (living room, kitchen, bedroom, office, bathroom, man cave)
uniform vec4 win_a[8];        // each window: along x (0) or y (1), where, from, to
uniform vec4 win_b[8];        // its sill, its top, whose room (the sun: only in it), -
uniform int nwin = 0;
uniform vec3 sun = vec3(-0.42, -0.66, 0.62);   // toward the sun (normalised in the script)
uniform float sun_k = 1.05;
uniform vec3 eye;
uniform vec3 size = vec3(34.0, 26.0, 9.0);   // the apartment: x, y, the ceiling
uniform sampler2D ao_map : filter_linear, repeat_disable;
uniform vec2 ao_size = vec2(34.0, 26.0);     // (feet the map covers)
uniform float has_ao = 0.0;
uniform int dbg = 0;          // (tests: 1 the colours as painted, 2 the bulbs reaching it, 3 the shade, 4 which way it faces, 5 the sun)

varying vec3 vw;
varying vec3 vn;
varying flat float vmat;
varying flat float vgrp;
varying float vglow;
varying vec4 vis0;
varying vec4 vis1;
varying vec4 vis2;
varying float vD;

void vertex() {
	vw = VERTEX; vn = NORMAL; vmat = UV.x; vgrp = UV.y; vglow = UV2.x; vis0 = CUSTOM0; vis1 = CUSTOM1; vis2 = CUSTOM2;
	if (abs(vmat - 17.0) < 0.5) vw.z += mix(-0.05, 0.05, room_on[int(vgrp + 0.5)]);   // (a switch's toggle: up when it's on)
	vec4 p = chl_pos(vw); vD = p.w;
	p.y *= sign(PROJECTION_MATRIX[1][1]); p.z = -p.z;
	POSITION = p;
}

float vis_at(int i) { vec4 a = i < 4 ? vis0 : (i < 8 ? vis1 : vis2); int k = i - (i / 4) * 4; return k == 0 ? a.x : (k == 1 ? a.y : (k == 2 ? a.z : a.w)); }

// how tall what stands at q is (feet)
float tall(vec2 q) { ivec2 t = ivec2(floor(q * 4.0)); ivec2 sz = textureSize(ao_map, 0); if (t.x < 0 || t.y < 0 || t.x >= sz.x || t.y >= sz.y) return 0.0; return texelFetch(ao_map, t, 0).b * size.z; }
// the light along d from p (a little off its surface) - 1 clear, 0 in the shadow of what stands in the way; marched
// over the floor plan until the ray's above everything (n steps), a hair of softness at the edge
float hshadow(vec3 p, vec3 d, float far, int n, float jit) {
	if (has_ao < 0.5 || d.z <= 0.02) return 1.0;
	float len = min(far, (7.7 - p.z) / d.z); if (len <= 0.0) return 1.0;
	float dt = len / float(n), lit = 1.0;
	for (int i = 0; i < n; i++) {
		float t = (float(i) + 0.7) * dt; vec3 q = p + d * t;
		float h = tall(q.xy); if (h > q.z) lit = min(lit, clamp((q.z - h) * 3.0 + 1.0, 0.0, 1.0));
		if (lit < 0.02) break;
	}
	return lit;
}
// the sun through the windows: how much reaches p (in room g) - the opening, its frame and cross
float sunlight(vec3 p, int g) {
	float s = 0.0; int gs = g == 1 ? 0 : g;   // (the kitchen's open to the living room)
	for (int i = 0; i < nwin; i++) {
		vec4 a = win_a[i], b = win_b[i];
		int wg = int(b.z + 0.5); if (wg == 1) wg = 0;
		if (wg != gs) continue;
		bool ax = a.x < 0.5; float dd = ax ? sun.y : sun.x; if (abs(dd) < 1e-3) continue;
		float t = (a.y - (ax ? p.y : p.x)) / dd; if (t <= 0.0) continue;
		vec3 h = p + sun * t; float u = ax ? h.x : h.y, v = h.z;
		float pen = 0.03 + t * 0.016;   // (the edge: softer the farther it falls)
		float lo = a.z + 0.12, hi = a.w - 0.12, mid = (a.z + a.w) * 0.5, zm = (b.x + b.y) * 0.5;
		float k = smoothstep(lo - pen, lo + pen, u) * (1.0 - smoothstep(hi - pen, hi + pen, u)) * smoothstep(b.x + 0.05 - pen, b.x + 0.05 + pen, v) * (1.0 - smoothstep(b.y - 0.12 - pen, b.y - 0.12 + pen, v));
		k *= smoothstep(0.06, 0.06 + pen * 2.0, abs(u - mid)) * smoothstep(0.06, 0.06 + pen * 2.0, abs(v - zm));   // (its cross)
		s = max(s, k);
	}
	return s;
}

void fragment() {
	vec3 c = COLOR.rgb;
	int m = int(vmat + 0.5), g = clamp(int(vgrp + 0.5), 0, 5);
	float ron = room_on[g];
	bool gcam = abs(PROJECTION_MATRIX[1][1]) > 40.0;   // (the glow's camera - broadcast.gd: what glows, and nothing else)
	if (vglow > 0.5) {   // the screens, the sky through the windows, the LEDs
		vec3 e = c * 1.04; ALBEDO = gcam ? e * e * 0.45 : chl_grade(e, 0.0);
	} else if (m == 16 && ron > 0.02) {   // a bulb, lit
		vec3 e = mix(vec3(0.55, 0.54, 0.5), vec3(1.0, 0.97, 0.84), ron); ALBEDO = gcam ? vec3(1.0, 0.86, 0.6) * ron * 1.4 : e;
	} else if (gcam) { ALBEDO = vec3(0.0); }
	else {
	vec3 V = normalize(eye - vw);
	vec3 n = normalize(vn); if (dot(n, V) < 0.0) n = -n;   // (the side you see)
	vec3 an = abs(n);
	vec2 puv = an.z > max(an.x, an.y) ? vw.xy : (an.x > an.y ? vw.yz : vw.xz);   // (along the surface)
	float fine = 1.0 - smoothstep(7.0, 20.0, vD);   // (fine detail fades with distance: no shimmer)
	float jit = chl_hash2(FRAGCOORD.xy);
	float gloss = 0.0, shin = 16.0, sheen = 0.0;
	// ---- what it's made of
	if (m == 1 || m == 2) {   // paint: a roller's stipple (and the bathroom's tiled up to the rail)
		float st = chl_noise(puv * 2.3) * 0.6 + chl_noise(puv * 9.0) * 0.4 * fine; c *= 0.962 + 0.07 * st;
		if (g == 4 && m == 1 && an.z < 0.5 && vw.z < 4.3) {
			vec2 t = fract(puv / 0.5); float gr = min(min(t.x, 1.0 - t.x), min(t.y, 1.0 - t.y));
			c *= mix(0.8, 1.0, smoothstep(0.0, 0.035, gr) * 0.9 + 0.1 * (1.0 - fine)); gloss = 0.4; shin = 48.0;
			if (vw.z > 4.1) c *= 0.88; }
	} else if (m == 3) {      // carpet: pile
		float k = chl_noise(puv * 13.0) * 0.55 + chl_noise(puv * 47.0) * 0.45 * fine; c *= 0.88 + 0.2 * k; sheen = 0.05;
	} else if (m == 4) {      // linoleum: waxed, worn
		gloss = 0.26; shin = 26.0; c *= 0.97 + 0.05 * chl_noise(puv * 6.0);
	} else if (m == 5 || m == 6 || m == 9) {   // the planks, the wood: the grain along them
		vec2 gq = an.z > 0.7 ? puv : (an.x > an.y ? vw.yz : vw.xz);
		float gr = chl_noise(vec2(gq.x * 0.6, gq.y * 9.0)) * 0.6 + chl_noise(vec2(gq.x * 2.0, gq.y * 30.0)) * 0.4 * fine;
		c *= 0.89 + 0.2 * gr; gloss = m == 6 ? 0.36 : (m == 5 ? 0.24 : 0.2); shin = 30.0;
	} else if (m == 7) {      // marble: polished
		gloss = 0.62; shin = 90.0; c *= 0.98 + 0.04 * chl_noise(puv * 3.0);
	} else if (m == 8) {      // fabric: the weave, a soft sheen at the edges
		float w = chl_noise(puv * 40.0) * fine; c *= 0.95 + 0.09 * w; sheen = 0.14;
	} else if (m == 10) {     // stone counters: speckled, sealed
		c *= 0.9 + 0.18 * chl_hash2(floor(puv * 36.0)) * (0.4 + 0.6 * fine); gloss = 0.42; shin = 60.0;
	} else if (m == 11) {     // metal
		gloss = 0.85; shin = 56.0; c *= 0.86 + 0.18 * clamp(n.z * 0.5 + 0.5, 0.0, 1.0);
	} else if (m == 12) {     // plastic, enamel, porcelain
		gloss = 0.42; shin = 64.0;
	} else if (m == 13) {     // glass
		gloss = 0.8; shin = 110.0;
	} else if (m == 14) {     // leather: creases, a low shine
		c *= 0.93 + 0.12 * chl_noise(puv * 7.0); gloss = 0.3; shin = 14.0; sheen = 0.05;
	} else if (m == 15) {     // floor tile
		gloss = 0.38; shin = 50.0;
	} else if (m == 16) {     // a bulb, off
		c = vec3(0.55, 0.54, 0.5); gloss = 0.6; shin = 40.0;
	} else if (m == 17) {     // a switch's toggle (lit up a touch when it's on)
		c *= mix(0.82, 1.0, ron);
	}
	// ---- the light
	vec3 ps = vw + n * 0.2;   // (where the shadows are marched from: off the surface)
	// daylight: each room by its windows (none in the bathroom); the light round a lit room, off its walls
	float win = g == 4 ? 0.0 : 1.0;
	vec3 wd = g == 2 ? vec3(-1.0, 0.0, 0.0) : (g == 3 ? vec3(1.0, 0.0, 0.0) : vec3(0.0, -1.0, 0.0));
	float wdist = g == 2 ? vw.x : (g == 3 ? size.x - vw.x : vw.y);
	float day = win * (0.13 + 0.15 * max(0.0, dot(n, wd)) * max(0.0, 1.0 - wdist / 17.0) + 0.05 * max(0.0, 1.0 - wdist / 9.0));
	float amb = 0.12 + 0.08 * max(0.0, n.z) + 0.035 * an.x + day + 0.1 * ron;
	vec3 lamp = vec3(0.0), spec = vec3(0.0); int nsh = 0;
	for (int i = 0; i < nlamp; i++) {
		float on = lamp_on[i]; if (on < 0.005) continue;
		float vis = vis_at(i); if (vis < 0.004) continue;
		vec3 d = lamp_p[i].xyz - vw; float d2 = dot(d, d), dl = sqrt(d2) + 1e-4; vec3 ld = d / dl;
		float nd = max(0.0, dot(n, ld)), k = lamp_p[i].w;
		float att = on * vis * k * (1.0 / (1.0 + d2 * 0.016) + 1.1 / (1.0 + d2 * 0.4));   // (the room's falloff, and the hot spot round the bulb)
		if (att > 0.07 && nd > 0.0 && nsh < 3) { att *= mix(0.35, 1.0, hshadow(ps, ld, dl - 0.6, 10, jit)); nsh++; }   // (the furniture's shadows)
		lamp += vec3(att * (0.22 + 0.78 * nd));
		if (gloss > 0.0 && nd > 0.0) spec += vec3(1.0, 0.95, 0.82) * att * gloss * pow(max(0.0, dot(n, normalize(ld + V))), shin) * 1.6;
	}
	// the sun
	float sn = 0.0, nds = dot(n, sun);
	if (nds > 0.0 && win > 0.5 && nwin > 0) { sn = sunlight(vw, g); if (sn > 0.002) sn *= hshadow(ps, sun, 40.0, 18, jit); }
	vec3 sunc = vec3(1.0, 0.9, 0.72) * sun_k * sn * nds;
	if (gloss > 0.0 && sn > 0.0) spec += vec3(1.0, 0.92, 0.78) * sun_k * sn * gloss * pow(max(0.0, dot(n, normalize(sun + V))), shin * 1.5) * 2.0;
	// the windows in the polish (the floors, the counters)
	if (gloss > 0.0) { vec3 r = reflect(-V, n); spec += vec3(0.85, 0.9, 1.0) * win * gloss * 0.14 * pow(max(0.0, dot(r, wd)), 6.0) * max(0.0, 1.0 - wdist / 22.0); }
	// ---- the shade: the floor plan's (the walls' corners, under and round the furniture), the walls' feet and tops
	float ao = 1.0;
	if (has_ao > 0.5) {
		if (n.z > 0.7 && vw.z < 0.35) ao = texture(ao_map, vw.xy / ao_size).g;
		else if (n.z < -0.7 && vw.z > size.z - 0.35) ao = texture(ao_map, vw.xy / ao_size).r;
		else if (an.z < 0.5) ao = clamp(texture(ao_map, (vw.xy + n.xy * 0.3) / ao_size).r / 0.655, 0.0, 1.0);
	}
	if (an.z < 0.7) ao *= mix(0.7, 1.0, smoothstep(0.0, 1.25, vw.z)) * mix(0.84, 1.0, smoothstep(0.0, 0.9, size.z - vw.z));
	vec3 lc = vec3(amb) * vec3(0.95, 0.99, 1.05) * ao + lamp * vec3(1.04, 0.96, 0.84) * (0.55 + 0.45 * ao) + sunc;   // (daylight a touch cool, the bulbs warm, the sun golden)
	vec3 col = c * lc + spec * (0.4 + 0.6 * ao);
	col += c * sheen * pow(1.0 - max(0.0, dot(n, V)), 3.0) * (0.4 + amb + lamp.x);
	col = mix(col, 0.76 + 0.24 * (1.0 - exp(-(col - 0.76) / 0.24)), step(0.76, col));   // (a soft shoulder: the hot spots don't clip)
	ALBEDO = chl_grade(col, 0.0);
	if (dbg == 1) ALBEDO = COLOR.rgb;
	if (dbg == 2) ALBEDO = vec3(vis0.x, vis0.y, vis0.z);
	if (dbg == 3) ALBEDO = vec3(ao);
	if (dbg == 4) ALBEDO = n * 0.5 + 0.5;
	if (dbg == 5) ALBEDO = vec3(sn);
	if (dbg == 6) ALBEDO = vec3(sunlight(vw, g), nds, float(nwin) / 8.0);
	if (dbg == 7) ALBEDO = vec3(tall(vw.xy) / 9.0, hshadow(ps, sun, 40.0, 18, jit), 0.0);
	}
}
