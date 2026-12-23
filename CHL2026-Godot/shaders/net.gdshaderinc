// A net's mesh (nat_arena.gd _net): white nylon cord in square, knotted cells, laced to the frame - its cords worked out
// for each pixel (round, a little uneven, a knot at every crossing), so they stay fine however close the camera comes
// and blur into a white veil far away. The mesh hangs: built with a sag and a bow, and a shot that goes in pushes the
// back of it out where the puck hit and sends a ripple across it (bulge, from the game's NetBulge), the whole net
// jiggling on its pegs (shift).
// UV: the cells (one a unit); UV2: how far up the wall (0 the base, 1 the top shelf) and along it (0 one post, 1 the
// other), which pin it to the frame; NORMAL: outward.

#include "res://shaders/chl.gdshaderinc"

uniform float cord = 0.07;           // a cord's half width (in cells)
uniform vec4 bulge = vec4(0.0);      // the push (ft), where across (y), how high (z), how long ago (s)
uniform float ripple = 0.0;          // (ft)
uniform vec3 shift = vec3(0.0);      // the jiggle
uniform float mirror = 0.0;

varying vec3 vw;
varying vec3 vn;
varying float vD;
varying float vao;

vec3 net_place(vec3 w, vec3 n, vec2 pin) {
	float hold = sin(3.14159 * clamp(pin.x, 0.0, 1.0)) * smoothstep(0.0, 0.12, pin.y) * smoothstep(1.0, 0.88, pin.y);
	vec3 out_dir = vec3(n.xy, 0.0);
	float d = length(vec2(w.y - bulge.y, (w.z - bulge.z) * 1.2));
	float push = bulge.x * exp(-d * d / 3.6);
	float wave = ripple * sin(d * 3.1 - bulge.w * 23.0) * exp(-d * 0.42) * smoothstep(0.0, 0.08, bulge.w);
	return w + out_dir * (push + wave) * hold + shift;
}

// how much of a pixel is cord, and how it's lit across the cord (0 at its edges, 1 on top)
float net_cords(vec2 g, out float prof) {
	float cx = floor(g.x + 0.5), cy = floor(g.y + 0.5);
	float dx = abs(fract(g.x + 0.5 + 0.045 * sin(g.y * 2.3 + cx * 1.7)) - 0.5);
	float dy = abs(fract(g.y + 0.5 + 0.045 * sin(g.x * 1.9 + cy * 2.9)) - 0.5);
	float d = min(dx, dy);
	float fw = max(fwidth(g.x), fwidth(g.y));
	float aa = fw * 0.75 + 1e-4;
	float w = cord * (0.9 + 0.2 * chl_hash2(vec2(cx, cy)));
	float k = 1.0 - smoothstep(w - aa, w + aa, d);
	float kn = 1.0 - smoothstep(w * 1.75 - aa, w * 1.75 + aa, length(vec2(dx, dy)));   // the knots
	prof = max(sqrt(clamp(1.0 - (d / max(w, 1e-4)) * (d / max(w, 1e-4)), 0.0, 1.0)), kn);
	k = max(k, kn);
	return mix(k, 0.24, smoothstep(0.22, 0.55, fw));   // (far away: a veil)
}
