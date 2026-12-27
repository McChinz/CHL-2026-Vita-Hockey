// The puck in a game (nat_fx.gd): vulcanised rubber, its edge knurled for grip (a diamond crosshatch round the middle
// of its side), the league's mark printed in silver on its faces; lit with the arena's light, mirrored in the ice
// (mirror = 1), and seen by the shadows' camera (straight down: how high it is) and black by the glow's.
// UV: round the side and up it; on a face, across it (0..1). UV2.x: 0 the side, 1 the top, 2 the bottom.
shader_type spatial;
render_mode unshaded, cull_disabled, skip_vertex_transform, shadows_disabled, fog_disabled;

#include "res://shaders/chl.gdshaderinc"

uniform float mirror = 0.0;

varying vec3 vw;
varying vec3 vn;
varying float vD;
varying float vocc;
varying float vglow;

void vertex() {
	vec3 w = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	vn = normalize(mat3(MODEL_MATRIX) * NORMAL);
	vocc = PROJECTION_MATRIX[3][3] > 0.5 ? 1.0 : 0.0;
	vglow = abs(PROJECTION_MATRIX[1][1]) > 40.0 ? 1.0 : 0.0;
	if (vocc > 0.5) { POSITION = mirror > 0.5 ? vec4(2.0, 2.0, 2.0, 1.0) : PROJECTION_MATRIX * VIEW_MATRIX * vec4(w, 1.0); vw = w; }
	else {
		if (mirror > 0.5) { w.z = -w.z; vn.z = -vn.z; }
		vw = w;
		vec4 p = chl_pos(w); vD = p.w;
		p.y *= sign(PROJECTION_MATRIX[1][1]); p.z = -p.z;
		POSITION = p;
	}
}

// the league's mark, a shield (-1..1 across a face): how far outside it
float shield(vec2 p) {
	p.x = abs(p.x);
	float top = p.y - 0.42, side = p.x - 0.36 - 0.12 * (1.0 - smoothstep(-0.5, 0.42, p.y));
	float point = dot(p - vec2(0.0, -0.62), normalize(vec2(0.82, -0.57)));
	return max(max(top, side), point);
}

void fragment() {
	if (vglow > 0.5) { ALBEDO = vec3(0.0); }
	else if (vocc > 0.5) { ALBEDO = vec3(clamp(vw.z / 16.0, 0.0, 1.0)); }
	else {
		vec3 c = vec3(0.045, 0.045, 0.05);
		float face = UV2.x;
		if (face < 0.5) {
			// the knurled band round its middle: two sets of fine diagonal ridges
			float band = smoothstep(0.18, 0.26, UV.y) * (1.0 - smoothstep(0.74, 0.82, UV.y));
			float g1 = sin((UV.x * 96.0 + UV.y * 3.0) * 6.2831853), g2 = sin((UV.x * 96.0 - UV.y * 3.0) * 6.2831853);
			float kn = 0.5 + 0.25 * (g1 + g2);
			c *= 1.0 + band * (kn - 0.5) * 0.9;
		} else {
			vec2 p = UV * 2.0 - 1.0; float r = length(p), w = max(fwidth(r), 1e-3);
			float ring = clamp((r - 0.76) / w + 0.5, 0.0, 1.0) * clamp((0.82 - r) / w + 0.5, 0.0, 1.0);
			float sh = clamp(-shield(p * 1.35) / max(fwidth(p.x) * 1.35, 1e-3) + 0.5, 0.0, 1.0);
			float inner = clamp(-shield(p * 1.35 * 1.25) / max(fwidth(p.x) * 1.7, 1e-3) + 0.5, 0.0, 1.0);
			float ink = max(ring, sh - inner * 0.8) * (face < 1.5 ? 0.75 : 0.35);
			c = mix(c, vec3(0.62, 0.64, 0.68), ink);
		}
		vec3 n = normalize(vn);
		vec3 wp = vw; if (mirror > 0.5) wp.z = -wp.z;
		vec3 v = normalize(wp - chl_e); if (dot(n, v) > 0.0) n = -n;
		vec3 x = chl_light_arena(c, n, 0.55);
		x += vec3(0.16) * pow(1.0 - abs(dot(n, -v)), 3.0);   // (a rim of the arena's light round its edge: it reads on dark and light)
		if (mirror > 0.5) x = chl_refl_h(x, -vw.z, 11.0);
		ALBEDO = chl_grade(x, vD);
	}
}
