// The crowd in a game (nat_arena.gd): thousands of 3D fans, one MultiMesh instance each, posed on the GPU every frame
// from a seated model (nat_arena.gd fan_mesh: its parts tagged in UV2.x - torso, head, hair, cap, the arms' upper and
// fore halves, the legs' thighs and shins) - so they cost the game nothing. Each fan has its own looks and its own
// mind (INSTANCE_CUSTOM: skin + hair * 6 + cap * 36; what they wear - 0 a T-shirt, 1 a long-sleeved top, 2 the home
// sweater, 3 its other colour, 4 the visitors' sweater, 5 a dark jacket, 6 a T-shirt in the home colour, 7 one in the
// visitors', 8 a home hoodie; who they cheer for (0 the home side, 1 nobody much, 2 the visitors) and how keen they are;
// a seed; COLOR: their own shirt's colour and, in a, their trousers):
//   in play     they sit and follow the puck with their heads, now and then clap, lean in, wave, take a drink
//   a goal      the scoring side's fans are up out of their seats one after another, arms up, pumping, jumping,
//               clapping over their heads; the other side's slump, heads down, a few hands on heads
//   the intro   everyone up and clapping
//   a big hit   the keenest jump up
// Some have long hair, some a beard, a hoodie its hood (the model's optional parts: UV.y), some a belly.
// mood: (the home side's cheer, the visitors', everyone up, the buzz), 0..1, eased in nat_arena.gd.
shader_type spatial;
render_mode unshaded, cull_disabled, skip_vertex_transform, shadows_disabled, fog_disabled;

#include "res://shaders/chl.gdshaderinc"

uniform vec3 home_col = vec3(0.145, 0.388, 0.922);
uniform vec3 home_str = vec3(0.973, 0.98, 0.988);
uniform vec3 away_col = vec3(0.863, 0.149, 0.149);
uniform vec3 away_str = vec3(0.973, 0.98, 0.988);
uniform vec4 mood = vec4(0.0);
uniform vec3 puck = vec3(100.0, 42.5, 0.0);
uniform float t = 0.0;
uniform float pose = -1.0;         // (tests: every fan in one pose)

// the seated model's joints (nat_arena.gd fan_mesh: feet, x toward the ice, y to his left, z up from the seat)
const vec3 P0 = vec3(-0.05, 0.0, 0.32);
const vec3 N0 = vec3(-0.10, 0.0, 2.06);
const vec3 HC = vec3(-0.06, 0.0, 2.46);
const vec3 S0L = vec3(-0.10, 0.56, 1.68);
const vec3 E0L = vec3(0.08, 0.62, 0.95);
const vec3 H0L = vec3(0.02, 0.24, 0.30);
const vec3 K0L = vec3(1.30, 0.27, 0.36);
const vec3 P1 = vec3(1.12, 0.0, 1.70);   // the pelvis, standing (in front of the seat, over his feet)

const vec3 SKIN[6] = vec3[6](vec3(0.945, 0.776, 0.647), vec3(0.878, 0.69, 0.549), vec3(0.776, 0.549, 0.384), vec3(0.659, 0.443, 0.31), vec3(0.49, 0.314, 0.22), vec3(0.353, 0.227, 0.157));
const vec3 HAIR[6] = vec3[6](vec3(0.11, 0.10, 0.10), vec3(0.23, 0.165, 0.125), vec3(0.37, 0.26, 0.19), vec3(0.72, 0.58, 0.35), vec3(0.6, 0.6, 0.6), vec3(0.11, 0.10, 0.10));
const vec3 PANTS[4] = vec3[4](vec3(0.23, 0.29, 0.39), vec3(0.12, 0.137, 0.168), vec3(0.54, 0.48, 0.36), vec3(0.29, 0.31, 0.35));

varying vec3 vn;
varying vec3 vcol;
varying float vD;
varying float vao;
varying float vz;
varying float vlz;

mat3 rotX(float a) { float c = cos(a), s = sin(a); return mat3(vec3(1.0, 0.0, 0.0), vec3(0.0, c, s), vec3(0.0, -s, c)); }
mat3 rotY(float a) { float c = cos(a), s = sin(a); return mat3(vec3(c, 0.0, -s), vec3(0.0, 1.0, 0.0), vec3(s, 0.0, c)); }
mat3 rotZ(float a) { float c = cos(a), s = sin(a); return mat3(vec3(c, s, 0.0), vec3(-s, c, 0.0), vec3(0.0, 0.0, 1.0)); }

// an arm's pose (its left-arm values: the right arm mirrors roll and yaw): pitch (up over the front), roll (out to the
// side), yaw (across the body), elbow (+ straightens it)
vec4 armPose(int k, float a, float pump, float clap) {
	if (k == 1) return vec4(-2.5 + 0.22 * pump, -0.40, 0.0, 0.8 + 0.25 * pump);         // up in a V, pumping
	if (k == 2) return vec4(-2.75, 0.13 + 0.07 * clap, 0.0, 1.0);                          // clapping over the head
	if (k == 3) return vec4(-0.62, 0.05, -0.36 - 0.12 * clap, -0.5);                      // clapping in front
	if (k == 4) return vec4(-2.15, -0.65, 0.0, -1.7);                                     // hands on the head
	if (k == 5) return vec4(-2.35, -0.55, 0.0, 0.3 + 0.45 * sin(a));                      // a wave
	if (k == 6) return vec4(-0.8, 0.0, -0.25, -1.7);                                      // a drink
	if (k == 7) return vec4(-0.3, 0.10, -0.15, -0.5);                                     // elbows on the knees
	return vec4(0.0);
}

void vertex() {
	vec4 cu = INSTANCE_CUSTOM;
	float g = UV2.x + 0.5, slot = UV2.y + 0.5;
	float seed = cu.w;
	float h1 = chl_hash(seed * 91.7 + 0.13), h2 = chl_hash(seed * 47.3 + 1.7), h3 = chl_hash(seed * 13.9 + 4.1), h4 = chl_hash(seed * 29.1 + 2.9), h5 = chl_hash(seed * 7.3 + 9.2);
	float al = floor(cu.z + 0.01), energy = fract(cu.z + 0.01);
	vec3 org = MODEL_MATRIX[3].xyz;
	vec3 fw = normalize(MODEL_MATRIX[0].xyz), lf = normalize(MODEL_MATRIX[1].xyz);
	float ph = seed * 61.0;
	// THE MOOD: up out of the seat (S), slumped (D)
	float up = al < 0.5 ? mood.x : (al > 1.5 ? mood.y : max(mood.x * 0.5, mood.y * 0.2));
	float down = al < 0.5 ? mood.y : (al > 1.5 ? mood.x : 0.0);
	up = max(up, mood.z * (0.55 + 0.45 * energy));
	up = max(up, mood.w * smoothstep(0.45, 0.9, energy));
	float th = 0.03 + 0.6 * h1;
	float S = smoothstep(th, th + 0.22, up);
	float D = smoothstep(0.08 + 0.4 * h2, 0.3 + 0.4 * h2, down) * (1.0 - S);
	// what the arms do: cheering (once up), or something of their own while they sit
	float pump = sin(t * (5.0 + 3.0 * h4) + ph), clap = sin(t * (8.5 + 3.0 * h5) + ph * 1.3);
	int cheerL = h3 < 0.42 ? 1 : (h3 < 0.62 ? 2 : (h3 < 0.8 ? 3 : 1));
	int cheerR = h3 < 0.42 ? 1 : (h3 < 0.62 ? 2 : (h3 < 0.8 ? 3 : 1));
	if (h3 > 0.8 && h3 < 0.9) cheerL = 0;   // (a fist pump: one arm)
	float act = chl_noise(vec2(t * 0.09 + seed * 37.0, seed * 11.0));
	int idleL = 0, idleR = 0; float idleK = smoothstep(0.78, 0.84, act);
	if (h4 < 0.55) { idleL = 3; idleR = 3; idleK = max(idleK, smoothstep(0.5, 0.75, mood.w + mood.z * 0.0)); }   // (clapping along)
	else if (h4 < 0.68) { idleR = 5; }
	else if (h4 < 0.8) { idleR = 6; }
	else { idleL = 7; idleR = 7; idleK = max(idleK, step(0.9, h4)); }
	if (D > 0.01 && h5 < 0.3) { idleL = 4; idleR = 4; idleK = max(idleK, D); }
	float cheerK = smoothstep(0.35, 0.9, S);
	if (pose > -0.5) {   // (tests)
		int pk = int(pose + 0.5); S = pk >= 1 && pk <= 3 ? 1.0 : 0.0; D = pk == 4 ? 1.0 : 0.0;
		cheerL = pk; cheerR = pk; cheerK = pk >= 1 && pk <= 3 ? 1.0 : 0.0; idleL = pk; idleR = pk; idleK = pk >= 4 ? 1.0 : 0.0; }
	vec4 aL = mix(armPose(idleL, t * 9.0 + ph, pump, clap) * idleK, armPose(cheerL, t * 9.0 + ph, pump, clap), cheerK);
	vec4 aR = mix(armPose(idleR, t * 9.0 + ph, pump, clap) * idleK, armPose(cheerR, t * 9.0 + ph, pump, clap), cheerK);
	// THE BODY: up over his feet; leaning in, back or slumped; a little sway; a jump when it's a goal
	float lean = -0.04 + 0.12 * (h2 - 0.5) + 0.38 * D + (idleL == 7 ? 0.3 * idleK : 0.0);
	lean = mix(lean, -0.06 + 0.05 * pump, S);
	float sway = 0.05 * sin(t * 0.6 + ph) + (h1 - 0.5) * 0.1;
	float jump = S * cheerK * energy * 0.32 * max(0.0, sin(t * 6.2 + ph));
	vec3 Pp = mix(P0, P1, S) + vec3(0.0, 0.0, jump);
	mat3 Rt = rotZ(sway) * rotY(lean);
	// THE HEAD: on the puck (as far as a neck turns), looking down at the ice; down when it's gone in the wrong net
	vec3 toP = puck - (org + vec3(0.0, 0.0, 3.0));
	float hx = dot(toP, fw), hy = dot(toP, lf);
	float yaw = clamp(atan(hy, max(0.01, hx) + 0.6 * length(vec2(hx, hy)) * step(hx, 0.0)), -1.15, 1.15) * (0.9 - 0.45 * S) + (h2 - 0.5) * 0.35 + 0.1 * sin(t * 0.43 + ph);
	float nod = clamp(atan(-toP.z, length(vec2(hx, hy))) * 0.7, -0.15, 0.6) + 0.55 * D - 0.35 * S * cheerK;
	// the parts (some only some fans have: long hair, a beard, a hoodie's hood - folded away inside him on the rest)
	vec3 v = VERTEX, n = NORMAL, o, on;
	float code0 = cu.x + 0.01; float hair0 = mod(floor(code0 / 6.0), 6.0); int outfit0 = int(cu.y + 0.01);
	float tag = UV.y;
	if (tag > 0.5) {
		bool shown = tag < 1.5 ? (chl_hash(seed * 3.3 + 0.7) < 0.3 && hair0 < 4.5) : (tag < 2.5 ? chl_hash(seed * 5.1 + 0.3) < 0.2 : (outfit0 == 8 || (outfit0 == 5 && chl_hash(seed * 2.2) < 0.35)));
		if (!shown) v = g < 1.0 ? P0 : HC;
	}
	if (g < 1.0 && tag < 0.5) {   // (a belly on some: the front of the waist and the chest pushed out)
		float belly = max(0.0, h1 * 1.25 - 0.62) * 0.3;
		v.x += belly * smoothstep(-0.12, 0.12, v.x) * smoothstep(0.45, 0.85, v.z) * (1.0 - smoothstep(1.05, 1.45, v.z));
	}
	if (g < 1.0) { o = Rt * (v - P0) + Pp; on = Rt * n; }
	else if (g < 4.0) {
		vec3 N1 = Rt * (N0 - P0) + Pp; mat3 Rh = Rt * rotZ(yaw) * rotY(nod);
		vec3 lv = v - N0;
		float code = cu.x + 0.01; float hairI = mod(floor(code / 6.0), 6.0), capI = floor(code / 36.0);
		if (g >= 2.0 && g < 3.0 && hairI > 4.5) lv = (HC - N0) + (lv - (HC - N0)) * 0.9;   // (bald: the hair inside the head)
		if (g >= 3.0 && capI < 0.5) lv = HC - N0;                                           // (no cap: none drawn)
		o = Rh * lv + N1; on = Rh * n;
	} else if (g < 8.0) {
		bool left = g < 6.0, fore = (g >= 5.0 && g < 6.0) || g >= 7.0;
		vec4 a = left ? aL : aR;
		vec3 S0 = left ? S0L : S0L * vec3(1.0, -1.0, 1.0), E0 = left ? E0L : E0L * vec3(1.0, -1.0, 1.0);
		float sg = left ? 1.0 : -1.0;
		mat3 Ra = Rt * rotZ(a.z * sg) * rotX(a.y * sg) * rotY(a.x);
		vec3 S1 = Rt * (S0 - P0) + Pp;
		if (!fore) { o = Ra * (v - S0) + S1; on = Ra * n; }
		else { vec3 E1 = Ra * (E0 - S0) + S1; mat3 Rf = Ra * rotY(a.w); o = Rf * (v - E0) + E1; on = Rf * n; }
	} else {
		bool left = g < 10.0, shin = (g >= 9.0 && g < 10.0) || g >= 11.0;
		vec3 H0 = left ? H0L : H0L * vec3(1.0, -1.0, 1.0), K0 = left ? K0L : K0L * vec3(1.0, -1.0, 1.0);
		vec3 H1 = Pp + (H0 - P0); mat3 Rth = rotY(S * 1.42);
		if (!shin) { o = Rth * (v - H0) + H1; on = Rth * n; }
		else { vec3 K1 = Rth * (K0 - H0) + H1; o = (v - K0) + K1; on = n; }
	}
	// THE LOOKS: what each part is made of (UV2.y: shirt, its trim, skin, hair, trousers, shoes, cap, forearm)
	float code = cu.x + 0.01; int skinI = int(mod(code, 6.0)), hairI = int(mod(floor(code / 6.0), 6.0)), capI = int(floor(code / 36.0));
	int outfit = int(cu.y + 0.01);
	vec3 shirt = COLOR.rgb, trim = COLOR.rgb * 0.82;
	if (outfit == 2) { shirt = home_col; trim = home_str; }
	else if (outfit == 3) { shirt = home_str; trim = home_col; }
	else if (outfit == 4) { shirt = away_col; trim = away_str; }
	else if (outfit == 5) { shirt = COLOR.rgb * 0.45; trim = shirt; }
	else if (outfit == 6) { shirt = home_col; trim = home_col * 0.85; }
	else if (outfit == 7) { shirt = away_col; trim = away_col * 0.85; }
	else if (outfit == 8) { shirt = home_col * 0.9; trim = home_str; }
	vec3 skin = SKIN[skinI];
	bool sweater = outfit >= 2 && outfit <= 4;
	vec3 sleeve = (outfit == 0 || outfit == 6 || outfit == 7) ? skin : shirt;
	vec3 col = shirt;
	if (slot >= 10.0) { col = slot < 11.0 ? (sweater ? trim : sleeve) : (slot < 12.0 ? (h5 > 0.5 ? vec3(0.86, 0.86, 0.87) : vec3(0.1, 0.1, 0.11)) : (sweater ? trim : shirt)); }
	else if (slot >= 1.0 && slot < 2.0) col = trim;
	else if (slot >= 2.0 && slot < 3.0) col = skin;
	else if (slot >= 3.0 && slot < 4.0) col = HAIR[hairI];
	else if (slot >= 4.0 && slot < 5.0) col = PANTS[int(COLOR.a * 3.0 + 0.5)];
	else if (slot >= 5.0 && slot < 6.0) col = vec3(0.12, 0.12, 0.13) + vec3(0.6) * step(0.8, h5);
	else if (slot >= 6.0 && slot < 7.0) col = capI == 1 ? home_col : (capI == 2 ? vec3(0.13, 0.14, 0.17) : away_col);
	else if (slot >= 7.0 && slot < 8.0) col = sleeve;
	else if (slot >= 8.0 && slot < 9.0) col = vec3(0.07, 0.06, 0.06);   // (the eyes)
	else if (slot >= 9.0 && slot < 10.0) col = skin * 0.62;              // (the mouth)
	bool flesh = (slot >= 2.0 && slot < 3.0) || slot >= 8.0 && slot < 10.0 || (slot >= 7.0 && slot < 8.0 && sleeve == skin);
	if (!flesh) col *= 0.9 + 0.2 * h4;   // (no two the same: worn, faded, new)
	vcol = col;
	vao = UV.x;
	vlz = o.z;
	vec3 w = (MODEL_MATRIX * vec4(o, 1.0)).xyz;
	vn = normalize(mat3(MODEL_MATRIX) * on);
	vz = w.z;
	vec4 p = chl_pos(w); vD = p.w;
	p.y *= sign(PROJECTION_MATRIX[1][1]); p.z = -p.z;
	POSITION = p;
}

void fragment() {
	// lit from the rafters: the tops of heads and shoulders brightest, the faces modelled under the brows and chin, the
	// laps and legs in the shade of the row in front
	vec3 n = normalize(vn); if (dot(n, chl_f) > 0.0) n = -n;
	float key = max(0.0, dot(n, normalize(vec3(-0.25, 0.3, 1.0)))), fill = max(0.0, -dot(n, chl_f)), hemi = 0.5 + 0.5 * n.z;
	float rm = 1.0 - min(1.0, abs(dot(n, chl_f))); rm = rm * rm * rm * 0.12;
	float lap = mix(0.72, 1.0, smoothstep(0.2, 1.2, vlz));
	float k = (0.24 + 0.14 * hemi + 0.5 * key + 0.16 * fill) * vao * lap;
	vec3 x = min(vec3(1.0), vcol * k * vec3(1.03, 1.0, 0.97) + rm * vao);
	x *= mix(0.88, 0.66, smoothstep(6.0, 44.0, vz));   // (the stands are lit less than the ice, the high rows least)
	ALBEDO = chl_grade(x, vD);
}
