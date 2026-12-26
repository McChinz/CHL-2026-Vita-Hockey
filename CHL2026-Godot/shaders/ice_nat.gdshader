// The ice in a game (nat_arena.gd), drawn by Godot with the game's camera: the sheet and every line, circle, dot and
// hash mark painted under it (worked out for each pixel from the NHL layout the game uses - game.h's Rink - so they
// stay sharp however close the camera comes), the goal creases, the sponsors under the ice and a game's worth of
// skate cuts (the arena atlas), the snow that builds up along the boards, and the roof's lights mirrored in the polish.
// The sheet is a little see-through, so what stands on it shows mirrored below (the reflections: nat_arena.gd); the
// home team's crest is painted under it at centre ice; nat_fx.gd paints what's for you on top (the rings, the aim).
shader_type spatial;
render_mode unshaded, cull_disabled, skip_vertex_transform, shadows_disabled, fog_disabled, blend_mix, depth_draw_never;

#include "res://shaders/chl.gdshaderinc"

uniform sampler2D atlas : filter_linear_mipmap_anisotropic, repeat_disable;
uniform sampler2D scratch : filter_linear_mipmap_anisotropic, repeat_enable;   // (the atlas's skate cuts, on their own)
uniform float use_tex = 0.0;
uniform sampler2D shade_tex : filter_linear, repeat_disable;   // (the players' shadows: nat_arena.gd, shadow_acc.gdshader)
uniform vec4 shade_area = vec4(-5.0, -10.0, 210.0, 105.0);
uniform float use_shade = 0.0;
uniform vec4 r_iceads = vec4(0.007812, 0.5, 0.445312, 0.75);      // (tex_uv.h TA_ICEADS: u0 v0 u1 v1)
uniform sampler2D crest : filter_linear_mipmap_anisotropic, repeat_disable;   // the home team's crest (nat_arena.gd ice_crest)
uniform float has_crest = 0.0;

const float L = 200.0;
const float WD = 85.0;
const float CR = 28.0;
const float CY = 42.5;
const float GL = 11.0;
const float BLUE = 70.0;
const float ADX[4] = float[4](-52.0, -17.5, 17.5, 52.0);      // (the sponsors under the ice: out from centre)
const float LX[4] = float[4](0.16, 0.39, 0.61, 0.84);         // (the roof's lights, along the rink)

varying vec3 vw;
varying float vD;

void vertex() {
	vw = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	vec4 p = chl_pos(vw); vD = p.w;
	p.y *= sign(PROJECTION_MATRIX[1][1]); p.z = -p.z;
	POSITION = p;
}

float aa(float d) { float w = max(fwidth(d), 1e-4); return clamp(0.5 - d / w, 0.0, 1.0); }
float rect(vec2 p, vec2 a, vec2 b) { vec2 c = (a + b) * 0.5, h = abs(b - a) * 0.5; vec2 q = abs(p - c) - h; return max(q.x, q.y); }
float ring(vec2 p, vec2 c, float r0, float r1) { return abs(length(p - c) - (r0 + r1) * 0.5) - (r1 - r0) * 0.5; }
float seg(vec2 p, vec2 a, vec2 b, float hw) { vec2 pa = p - a, ba = b - a; float h = clamp(dot(pa, ba) / dot(ba, ba), 0.0, 1.0); return length(pa - ba * h) - hw; }

// premultiplied layers: what's painted over what
void lay(inout vec3 P, inout float A, vec3 c, float a) { P = c * a + P * (1.0 - a); A = a + A * (1.0 - a); }

vec3 under(vec3 k) { return mix(k, vec3(0.839, 0.878, 0.918), 0.2); }   // (paint under the ice: a little frost over it)

vec4 tex(vec4 r, vec2 uv) { return texture(atlas, vec2(mix(r.x, r.z, uv.x), mix(r.y, r.w, uv.y))); }

void fragment() {
	vec2 p = vw.xy;
	vec3 ice = vec3(0.839, 0.878, 0.918);   // #d6e0ea: a cool grey-white
	// how far in from the boards (the rink's rounded rectangle)
	vec2 q = abs(p - vec2(L * 0.5, CY)) - vec2(L * 0.5 - CR, CY - CR);
	float din = -(length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - CR);
	// the snow along the boards: scraped up by the skates, never quite cleared by the Zamboni
	float sn = (1.0 - smoothstep(0.4, 3.2, din)) * (0.55 + 0.45 * chl_noise(p * vec2(0.9, 0.9)) );
	sn *= 0.7 + 0.3 * chl_noise(p * 3.1);
	ice = mix(ice, vec3(0.93, 0.95, 0.975), sn * 0.75);
	vec3 P = ice * 0.72; float A = 0.72;
	vec3 red = under(vec3(0.824, 0.235, 0.259)), blue = under(vec3(0.192, 0.345, 0.753)), cr = under(vec3(0.541, 0.706, 0.925));
	// the home team's crest at centre ice, painted under it (reads up the ice for the cameras: its top toward +x)
	if (has_crest > 0.5) {
		vec2 cq = vec2(p.y - CY, p.x - L * 0.5) / 7.6;
		if (abs(cq.x) < 1.0 && abs(cq.y) < 1.0) { vec4 k = texture(crest, vec2(cq.x * 0.5 + 0.5, 0.5 - cq.y * 0.5)); lay(P, A, mix(k.rgb, vec3(0.839, 0.878, 0.918), 0.12), k.a); }
	}
	// the skate cuts (the arena atlas: two layers, the bright cuts and over them the same marks turned and darker)
	if (use_tex > 0.5) {
		// (sampled with the slopes of the unbroken tiling, so the tiles' edges don't pick the blurriest picture)
		vec2 t0 = p / vec2(L / 28.0, WD / 12.0); vec2 i0 = floor(t0), f0 = fract(t0);
		vec2 c0 = vec2(mod(i0.y, 2.0), mod(i0.x, 2.0)) * 0.5;   // (which quarter of the picture)
		vec2 g0x = vec2(dFdx(t0).y, -dFdx(t0).x) * 0.5, g0y = vec2(dFdy(t0).y, -dFdy(t0).x) * 0.5;
		vec4 s0 = textureGrad(scratch, c0 + vec2(f0.y, 1.0 - f0.x) * 0.5, g0x, g0y);
		lay(P, A, s0.rgb, s0.a * 0.95 * (1.0 - sn * 0.6));
		vec2 t1 = p / vec2(L / 34.0, WD / 14.0); vec2 i1 = floor(t1), f1 = fract(t1);
		vec2 c1 = vec2(mod(i1.y + i1.x, 2.0), mod(i1.x + 1.0, 2.0)) * 0.5;
		vec4 s1 = textureGrad(scratch, c1 + f1 * 0.5, dFdx(t1) * 0.5, dFdy(t1) * 0.5);
		lay(P, A, s1.rgb * vec3(0.588, 0.651, 0.737), s1.a * 0.7);
		// the sponsors under the ice, reading up the rink the way the cameras look
		for (int k = 0; k < 4; k++) {
			float ax = L * 0.5 + ADX[k];
			vec2 u = vec2((p.y - (CY - 13.0)) / 26.0, 1.0 - (p.x - (ax - 1.9)) / 3.8);
			float in_ad = step(0.0, u.x) * step(u.x, 1.0) * step(0.0, u.y) * step(u.y, 1.0);
			vec4 r = r_iceads; float dv = (r.w - r.y) * 0.25; r.y += dv * float(k); r.w = r.y + dv;
			vec4 s = tex(r, clamp(u, 0.0, 1.0)); lay(P, A, s.rgb, s.a * 0.5 * in_ad);
		}
	}
	// the lines: the red line, the blue lines, the goal lines
	lay(P, A, red, aa(rect(p, vec2(L * 0.5 - 0.5, 0.6), vec2(L * 0.5 + 0.5, WD - 0.6))));
	for (int k = 0; k < 2; k++) { float bx = L * 0.5 + (k == 0 ? -BLUE : BLUE) * 0.5; lay(P, A, blue, aa(rect(p, vec2(bx - 0.5, 0.6), vec2(bx + 0.5, WD - 0.6)))); }
	for (int k = 0; k < 2; k++) { float gx = k == 0 ? GL : L - GL; lay(P, A, red, aa(rect(p, vec2(gx - 0.15, 3.5), vec2(gx + 0.15, WD - 3.5)))); }
	// centre ice: the circle and the dot
	lay(P, A, blue, aa(ring(p, vec2(L * 0.5, CY), 14.6, 15.0)));
	lay(P, A, blue, aa(length(p - vec2(L * 0.5, CY)) - 0.7));
	// the end-zone circles: the circle, the dot, the hash marks and the L's round the dot
	for (int e = 0; e < 2; e++) for (int s = 0; s < 2; s++) {
		vec2 f = vec2(e == 0 ? GL + 20.0 : L - GL - 20.0, CY + (s == 0 ? -22.0 : 22.0));
		lay(P, A, red, aa(ring(p, f, 14.6, 15.0)));
		lay(P, A, red, aa(length(p - f) - 1.0));
		vec2 d = p - f; vec2 ad = abs(d);
		float hm = rect(vec2(ad.x, ad.y), vec2(1.4, 15.0), vec2(1.6, 17.0));               // the hash marks
		float l1 = rect(ad, vec2(2.0, 0.65), vec2(6.0, 0.85)), l2 = rect(ad, vec2(1.9, 0.75), vec2(2.1, 3.75));   // the L's
		lay(P, A, red, aa(min(hm, min(l1, l2))));
	}
	// the neutral-zone dots
	for (int e = 0; e < 2; e++) for (int s = 0; s < 2; s++) {
		vec2 f = vec2(e == 0 ? L * 0.5 - BLUE * 0.5 + 5.0 : L * 0.5 + BLUE * 0.5 - 5.0, CY + (s == 0 ? -22.0 : 22.0));
		lay(P, A, red, aa(length(p - f) - 1.0));
	}
	// the goal creases (light blue, edged in red, ending at the posts: game.h creaseOutline) and the trapezoids
	for (int e = 0; e < 2; e++) {
		float gx = e == 0 ? GL : L - GL, dir = e == 0 ? 1.0 : -1.0;
		vec2 c = vec2((p.x - gx) * dir, p.y - CY);
		const float w = 4.1, sx = 3.6, top = 4.8;
		float xc = (top * top - sx * sx - w * w) / (2.0 * (top - sx)), R = top - xc;
		float d = max(max(-c.x, abs(c.y) - w), length(c - vec2(xc, 0.0)) - R);
		lay(P, A, cr, aa(d));
		lay(P, A, red, aa(max(d, -d - 0.25)) * step(0.02, c.x));
		float bk = e == 0 ? 0.8 : L - 0.8;
		for (int s = 0; s < 2; s++) { float sy = s == 0 ? -1.0 : 1.0; lay(P, A, red, aa(seg(p, vec2(gx, CY + sy * 11.0), vec2(bk, CY + sy * 14.0), 0.1))); }
	}
	// in the nets: the ice a little shaded under the frame and the mesh (the base's shape: game.h's net)
	for (int e = 0; e < 2; e++) {
		float gx = e == 0 ? GL : L - GL, dir = e == 0 ? -1.0 : 1.0;
		float xq = (p.x - gx) * dir / 3.25, yq = abs(p.y - CY) / 4.1;
		float f = pow(max(xq, 0.0), 3.2) + pow(yq, 3.2);
		float sh = step(0.0, xq) * (1.0 - smoothstep(0.72, 1.08, f));
		P *= 1.0 - 0.13 * sh; 
	}
	// the referee's crease
	lay(P, A, red, aa(max(ring(p, vec2(L * 0.5, 0.7), 9.6, 10.0), 0.7 - p.y)));
	// the players' shadows on it, from each of the roof's lights
	if (use_shade > 0.5) P *= texture(shade_tex, vec2((p.x - shade_area.x) / shade_area.z, 1.0 - (p.y - shade_area.y) / shade_area.w)).r;
	// THE POLISH: the roof's lights (nat_arena.gd: 8 banks 74 ft up) mirrored where the ice sends them
	// to the camera, and a little more of the arena's light the flatter you look across it
	vec3 v = normalize(vw - chl_e); vec3 r = vec3(v.xy, -v.z);
	float gl = 0.0;
	if (r.z > 0.02) {
		vec2 hit = vw.xy + r.xy * ((74.0 - vw.z) / r.z);
		for (int i = 0; i < 4; i++) for (int j = 0; j < 2; j++) {
			vec2 lp = vec2(L * LX[i], WD * (j == 0 ? 0.27 : 0.73));
			vec2 dd = (hit - lp) / vec2(9.0, 7.0); float k = dot(dd, dd);
			gl += exp(-k * 1.6) * 0.75 + exp(-k * 0.25) * 0.18;
		}
	}
	P += chl_lamp_light(vw) * 0.4 * A;   // (a goal: the lamp's red on the ice behind the net)
	float graze = pow(1.0 - clamp(-v.z, 0.0, 1.0), 3.0);
	lay(P, A, vec3(1.0), clamp(gl * 0.42 + graze * 0.10, 0.0, 0.65) * (1.0 - sn * 0.5));
	vec3 col = P / max(A, 1e-3);
	ALBEDO = chl_grade(col, vD);
	ALPHA = A;
}
