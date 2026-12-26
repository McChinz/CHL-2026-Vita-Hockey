// What's painted on the ice for you in a game (nat_fx.gd), drawn by Godot with the game's camera and worked out for
// each pixel so they stay crisp close up: the rings under the players (stamina filling round from the top, you, the
// man with the puck, the open bench door), the faceoff timing rings, the shot target standing in the net mouth, the
// aim cone and the puck's shadow. Each is a flat quad (a ring's centre at its origin; lp: feet from it in its plane).
shader_type spatial;
render_mode unshaded, cull_disabled, skip_vertex_transform, shadows_disabled, fog_disabled, blend_mix, depth_draw_never;

#include "res://shaders/chl.gdshaderinc"

uniform float kind = 0.0;   // 0 a ring, 1 the faceoff rings, 2 the shot target, 3 the aim cone (its own colours), 4 a soft shadow
uniform vec4 rp = vec4(2.0, 0.3, 1.0, 0.0);   // a ring: radius, width, how much of it in rc (from the top round), the disc inside it (how see-through)
uniform vec4 rc = vec4(1.0);                  // its colour (and alpha)
uniform vec4 rr = vec4(0.0, 0.0, 0.0, 0.35);  // the rest of it
uniform vec4 fo = vec4(7.5, 2.3, 0.3, 5.0);            // the faceoff: the circle, the window's radius, its half-width, the closing ring's radius
uniform float t = 0.0;

varying vec3 vw;
varying vec2 lp;
varying float vD;

void vertex() {
	vw = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	lp = VERTEX.xy * vec2(length(MODEL_MATRIX[0].xyz), length(MODEL_MATRIX[1].xyz));
	vec4 p = chl_pos(vw); vD = p.w;
	p.y *= sign(PROJECTION_MATRIX[1][1]); p.z = -p.z;
	POSITION = p;
}

// how much of a pixel at d is between r0 and r1 (smooth over a pixel)
float band(float d, float r0, float r1) { float w = max(fwidth(d), 1e-4); return clamp((d - r0) / w + 0.5, 0.0, 1.0) * clamp((r1 - d) / w + 0.5, 0.0, 1.0); }
float disc(float d, float r) { float w = max(fwidth(d), 1e-4); return clamp((r - d) / w + 0.5, 0.0, 1.0); }
void lay(inout vec3 P, inout float A, vec3 c, float a) { P = c * a + P * (1.0 - a); A = a + A * (1.0 - a); }

void fragment() {
	vec3 P = vec3(0.0); float A = 0.0; float d = length(lp);
	const vec3 INK = vec3(0.02, 0.035, 0.08);
	if (kind < 0.5) {
		float r0 = rp.x, r1 = rp.x + rp.y, mid = 0.5 * (r0 + r1), hw = 0.5 * rp.y;
		lay(P, A, INK, 0.24 * (1.0 - smoothstep(0.0, 0.3, abs(d - mid) - hw)));   // (a soft dark edge: it reads on the white ice)
		if (rp.w > 0.0) lay(P, A, rc.rgb, rp.w * disc(d, r0));
		float u = fract((atan(lp.y, lp.x) + 1.5707963) / 6.2831853);   // (round from the top, the way the game fills it)
		float uw = max(fwidth(d) / (6.2831853 * max(d, 0.05)), 1e-4);
		float on = rp.z >= 0.999 ? 1.0 : clamp((rp.z - u) / uw + 0.5, 0.0, 1.0) * step(0.001, rp.z);
		vec4 c = mix(rr, rc, on);
		float k = 1.0 - abs(d - mid) / max(hw, 1e-3);   // (a glossy stripe of paint: brighter along its middle)
		lay(P, A, min(vec3(1.0), c.rgb * (0.82 + 0.36 * k) + 0.12 * k * on), c.a * band(d, r0, r1));
	} else if (kind < 1.5) {
		float R = fo.x, Rt = fo.y, hb = fo.z, rg = fo.w;
		float hit = 1.0 - smoothstep(hb, hb + 0.35, abs(rg - Rt));   // (the closing ring inside the window: now!)
		float pulse = 0.5 + 0.5 * sin(t * 26.0);
		lay(P, A, vec3(0.86, 0.15, 0.17), (0.26 + 0.3 * smoothstep(0.0, R, d)) * disc(d, R));   // the circle: a red wash, deeper to its edge
		lay(P, A, INK, 0.45 * band(d, R, R + 0.25));
		lay(P, A, vec3(1.0, 0.55, 0.55), 0.35 * band(d, R - 0.2, R));
		lay(P, A, mix(vec3(0.145, 0.388, 0.922), vec3(0.62, 0.82, 1.0), hit * pulse), 0.92 * band(d, max(0.0, Rt - hb), Rt + hb));   // the window
		lay(P, A, INK, 0.5 * band(d, rg - 0.38, rg + 0.38));
		lay(P, A, mix(vec3(0.133, 0.773, 0.369), vec3(0.9, 1.0, 0.9), hit * pulse), band(d, rg - 0.26, rg + 0.26));   // the closing ring
		lay(P, A, vec3(1.0), 0.9 * disc(d, 0.3));
	} else if (kind < 2.5) {
		// the shot target: a solid ring standing in the net mouth (rc: what it would find), a faint fill, a dot
		lay(P, A, rc.rgb, 0.16 * disc(d, 0.84));
		lay(P, A, INK, 0.4 * band(d, 1.06, 1.16));
		float k = 1.0 - abs(d - 0.95) / 0.11;
		lay(P, A, min(vec3(1.0), rc.rgb * (0.78 + 0.5 * k) + 0.15 * k), band(d, 0.84, 1.06));
		lay(P, A, min(vec3(1.0), rc.rgb + 0.25), disc(d, 0.17));
	} else if (kind < 3.5) {
		// the aim cone: UV.y how far out (0 the puck, 1 the target), UV.x / UV.y across it (-1..1)
		float tt = UV.y, s = tt > 1e-4 ? UV.x / tt : 0.0;
		float a = COLOR.a * (0.3 + 0.7 * smoothstep(0.0, 0.7, tt)) * (1.0 - smoothstep(0.84, 1.0, abs(s)));
		lay(P, A, COLOR.rgb, a);
		lay(P, A, mix(COLOR.rgb, vec3(1.0), 0.55), 0.55 * smoothstep(0.82, 0.92, abs(s)) * (1.0 - smoothstep(0.93, 1.0, abs(s))) * smoothstep(0.04, 0.3, tt));
		lay(P, A, mix(COLOR.rgb, vec3(1.0), 0.4), 0.6 * smoothstep(0.965, 0.99, tt) * (1.0 - smoothstep(0.84, 1.0, abs(s))));   // (its far edge)
	} else {
		lay(P, A, INK, rc.a * (1.0 - smoothstep(0.0, 1.0, d / max(rp.x, 1e-3))) * (1.0 - smoothstep(0.0, 1.0, d / max(rp.x, 1e-3))));
	}
	ALBEDO = chl_grade(P / max(A, 1e-4), vD);
	ALPHA = A;
}
