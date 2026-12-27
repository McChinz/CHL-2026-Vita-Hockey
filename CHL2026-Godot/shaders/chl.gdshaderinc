// What every shader of Godot's own 3D in a game shares (the players, the rink, the stands, the crowd): the game's
// camera (its clip matrix, set each frame by natives.gd), its light rig and its broadcast grade, so whatever Godot
// draws sits exactly where - and looks just as - the game draws everything else round it.
// Positions are the game's own (feet: x along the rink, y across, z up).

global uniform mat4 chl_m;      // the game's clip matrix (its camera)
global uniform vec4 chl_vs;     // the game's picture inside the screen (bars round it)
global uniform vec3 chl_f;      // which way the camera looks
global uniform vec3 chl_half;   // the light's half vector (the sheen)
global uniform vec3 chl_e;      // where the camera is
global uniform vec4 chl_lamp;   // the lit goal lamp (nat_fx.gd): where it is, how bright (0: dark)

// a point of the game's world on the screen (its w: how far in front of the camera)
vec4 chl_pos(vec3 w) {
	vec4 p = chl_m * vec4(w, 1.0);
	p.xy = p.xy * chl_vs.xy + chl_vs.zw * p.w;
	return p;
}


// the game's light rig (sk_draw3d.cpp lightAt / litV): the rafters' key light, the fill from the camera, the bounce
// off the ice, a rim round every outline and a sheen; c and the result are the game's colours (0..1, not linear)
vec3 chl_light(vec3 c, vec3 n, float ao, float gloss) {
	if (dot(n, chl_f) > 0.0) n = -n;   // (the side facing the camera)
	vec3 L = normalize(vec3(-0.35, 0.45, 1.0));
	float key = max(0.0, dot(n, L)), fc = -dot(n, chl_f), fill = max(0.0, fc), hemi = 0.5 + 0.5 * n.z;
	float k = 0.3 + 0.15 * hemi + 0.48 * key + 0.18 * fill;
	float hv = max(0.0, dot(n, chl_half)), sh = pow(hv, 12.0) * gloss;
	float rm = 1.0 - min(1.0, abs(fc)); rm = rm * rm * rm * (0.07 + 0.13 * hemi);
	float t = key - 0.55 * fill;
	k *= ao; float sp = (sh + rm) * ao;
	return clamp(vec3(c.r * k * (1.0 + 0.075 * t) + sp, c.g * k + sp, c.b * k * (1.0 - 0.085 * t) + sp * 1.04), 0.0, 1.0);
}

// the arena's own light (sk_draw3d.cpp litCol: what the boards, the stands and the nets were built with)
vec3 chl_light_arena(vec3 c, vec3 n, float gloss) {
	if (dot(n, chl_f) > 0.0) n = -n;
	vec3 L = normalize(vec3(-0.35, 0.45, 1.0));
	float key = max(0.0, dot(n, L)), fill = max(0.0, -dot(n, chl_f)), k = 0.5 + 0.38 * key + 0.3 * fill;
	float hv = max(0.0, dot(n, chl_half)), sh = pow(hv, 12.0) * gloss;
	return min(vec3(1.0), c * k + sh);
}

// the broadcast grade, and the haze at the far end (vD: the depth). (The colours stay as they are: Godot's
// Compatibility renderer, the one the app uses, works in the screen's own colours, as the game always did.)
vec3 chl_grade(vec3 x, float vD) {
	x = clamp(x, 0.0, 1.0);
	float l = dot(x, vec3(0.299, 0.587, 0.114)); x = mix(vec3(l), x, 1.1);
	x = clamp(x, 0.0, 1.0); x = mix(x, x * x * (3.0 - 2.0 * x), 0.32 * (1.0 - smoothstep(0.55, 0.9, l)));
	x = x * (1.0 - 0.07 * smoothstep(0.7, 1.0, l));
	x *= mix(vec3(0.965, 0.985, 1.035), vec3(1.025, 1.0, 0.97), smoothstep(0.25, 0.85, l));
	float f = smoothstep(110.0, 340.0, vD) * 0.28; x = mix(x, vec3(0.50, 0.56, 0.66), f);
	return clamp(x, 0.0, 1.0);
}

// the red a lit goal lamp throws round it (on the ice behind the net, the glass, the boards)
vec3 chl_lamp_light(vec3 w) {
	if (chl_lamp.w < 0.002) return vec3(0.0);
	vec3 d = w - chl_lamp.xyz; d.z *= 0.6;
	return vec3(1.0, 0.13, 0.1) * chl_lamp.w * exp(-dot(d, d) / 180.0);
}

// how a colour shows mirrored in the polished ice (sk_draw3d.cpp reflCol): dimmed and cooled
vec3 chl_refl(vec3 c) { return c * 0.78 + vec3(8.0, 12.0, 20.0) / 255.0; }
// ... and fading the further it stands off the ice (h, ft): sharp where a skate meets it, a soft glow by the shoulders
// (the polish is never a mirror: its film of water and its cuts scatter what's higher up; reach: how fast it goes)
vec3 chl_refl_h(vec3 c, float h, float reach) { return mix(chl_refl(c), vec3(0.737, 0.796, 0.859), clamp(h / reach, 0.0, 1.0) * 0.8); }

float chl_hash(float n) { return fract(sin(n * 127.1) * 43758.5453); }
float chl_hash2(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float chl_noise(vec2 p) {
	vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
	return mix(mix(chl_hash2(i), chl_hash2(i + vec2(1.0, 0.0)), f.x), mix(chl_hash2(i + vec2(0.0, 1.0)), chl_hash2(i + vec2(1.0, 1.0)), f.x), f.y);
}
