// How an NHL arena lights the players for television (kit_native.gdshader): the eight banks of lights 74 ft over the
// ice (nat_arena.gd LIGHTS), each a little stronger the nearer it is; the ice under them a big white bounce; the dark
// stands round them; a rim of light along every outline. And what the players are made of.

const vec2 LXY[8] = vec2[8](vec2(32.0, 22.95), vec2(78.0, 22.95), vec2(122.0, 22.95), vec2(168.0, 22.95),
	vec2(32.0, 62.05), vec2(78.0, 62.05), vec2(122.0, 62.05), vec2(168.0, 62.05));
const float LZ = 74.0;

// a material: its shine (spec, how tight: power), a spark of each light (sharp), the arena reflected in it (env), a
// cloth's sheen at a glancing angle, how far the light wraps round it, its rim, and warmth in its shadows (skin)
struct Mat { float spec; float power; float sharp; float env; float sheen; float wrap; float rim; vec3 sss; };
Mat mat_plain(float g) { return Mat(g * 0.6, 14.0, 0.0, 0.0, 0.05, 0.3, 1.0, vec3(0.0)); }
Mat mat_jersey() { return Mat(0.05, 8.0, 0.0, 0.0, 0.34, 0.4, 1.0, vec3(0.0)); }
Mat mat_nylon() { return Mat(0.22, 18.0, 0.0, 0.03, 0.14, 0.3, 1.0, vec3(0.0)); }
Mat mat_knit() { return Mat(0.03, 6.0, 0.0, 0.0, 0.26, 0.4, 1.0, vec3(0.0)); }
Mat mat_leather() { return Mat(0.26, 22.0, 0.0, 0.04, 0.08, 0.28, 1.0, vec3(0.0)); }
Mat mat_gloss() { return Mat(0.5, 60.0, 0.9, 0.42, 0.0, 0.2, 1.0, vec3(0.0)); }
Mat mat_steel() { return Mat(0.9, 80.0, 1.0, 0.85, 0.0, 0.1, 0.6, vec3(0.0)); }
Mat mat_skin() { return Mat(0.1, 14.0, 0.0, 0.0, 0.08, 0.5, 0.8, vec3(0.06, 0.022, 0.01)); }
Mat mat_satin() { return Mat(0.3, 30.0, 0.0, 0.1, 0.0, 0.2, 1.0, vec3(0.0)); }

// the arena in something glossy: the roof's lights above, the dark stands level with it, the white ice below
vec3 env_refl(vec3 r) {
	vec3 e = mix(vec3(0.09, 0.1, 0.13), vec3(0.85, 0.86, 0.9), smoothstep(0.35, 0.9, r.z));
	return e + vec3(0.62, 0.68, 0.75) * smoothstep(-0.12, -0.55, r.z);
}

// a sweater's knit, close up (m: the model's own space, metres, so it stays on him; vD: how far, ft)
float knit(vec3 m, vec3 w, float vD) {
	float f = 1.0 - smoothstep(14.0, 30.0, vD);
	if (f <= 0.0) return 1.0;
	float a = sin(m.y * 900.0) * sin((m.x + m.z) * 700.0 + sin(m.y * 450.0) * 1.5);
	return 1.0 - 0.045 * f * (0.5 + 0.5 * a);
}

// a goalie's pads: the stitched channels down them (m: the gear's own space)
float channels(vec3 m) {
	float q = abs(fract(m.y * 15.0) - 0.5); float w = fwidth(m.y * 15.0) + 1e-4;
	return 1.0 - 0.12 * (1.0 - smoothstep(0.03, 0.03 + w * 1.5, q)) * (1.0 - smoothstep(0.2, 0.6, w));
}

// c: its colour; n: facing the camera; v: the camera's way to it; w: where it is; ao: its baked shade
vec3 player_light(vec3 c, vec3 n, vec3 v, vec3 w, float ao, Mat m) {
	float dif = 0.0, sp = 0.0, sh = 0.0, tw = 0.0;
	for (int i = 0; i < 8; i++) {
		vec3 d = vec3(LXY[i], LZ) - w; float dd = dot(d, d); vec3 l = d * inversesqrt(dd);
		float wt = 1.0 / (1.0 + dd / 5200.0);
		dif += wt * clamp((dot(n, l) + m.wrap) / (1.0 + m.wrap), 0.0, 1.0);
		float nh = max(0.0, dot(n, normalize(l - v)));
		sp += wt * pow(nh, m.power);
		sh += wt * pow(nh, 700.0);
		tw += wt;
	}
	dif /= tw; sp /= tw; sh *= 0.5;
	float nv = max(0.0, dot(n, -v)), fr = pow(1.0 - nv, 3.0);
	float amb = 0.24 + 0.32 * max(0.0, -n.z) + 0.05 * max(0.0, n.z);   // (the stands round them, the white ice under them)
	float k = (amb + 0.66 * dif + 0.1 * nv) * ao;
	vec3 x = c * k;
	x += c * m.sheen * fr * (0.5 + 0.5 * dif) * 0.9;
	x += m.sss * (1.0 - dif) * ao;
	x += vec3(1.0) * (m.spec * sp + m.sharp * sh) * ao;
	x = mix(x, env_refl(reflect(v, n)) * (0.7 + 0.3 * ao), m.env * (0.25 + 0.75 * fr));
	x += vec3(0.95, 0.97, 1.0) * fr * (0.1 + 0.16 * max(0.0, n.z)) * m.rim * ao;
	return x;
}
