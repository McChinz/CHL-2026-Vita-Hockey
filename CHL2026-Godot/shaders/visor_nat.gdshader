// A player's visor (nat_skater.gd visor_mesh): clear polycarbonate - you see his eyes through it, and in it the arena:
// the roof's eight banks of lights as sharp sparks, the bright ice below, the dark stands, strongest at a glancing
// angle (a Fresnel), so it shows as a glint across his face rather than a sheet. The shadows' and the glow's cameras
// don't see it.
shader_type spatial;
render_mode unshaded, cull_disabled, skip_vertex_transform, shadows_disabled, fog_disabled, blend_mix, depth_draw_never;

#include "res://shaders/chl.gdshaderinc"
#include "res://shaders/kit_light.gdshaderinc"

varying vec3 wn;
varying vec3 vw;
varying float vD;

void vertex() {
	vec3 w = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	wn = mat3(MODEL_MATRIX) * NORMAL; vw = w; vD = 0.0;
	if (PROJECTION_MATRIX[3][3] > 0.5 || abs(PROJECTION_MATRIX[1][1]) > 40.0) POSITION = vec4(2.0, 2.0, 2.0, 1.0);
	else {
		vec4 p = chl_pos(w); vD = p.w;
		p.y *= sign(PROJECTION_MATRIX[1][1]); p.z = -p.z;
		POSITION = p;
	}
}

void fragment() {
	vec3 n = normalize(wn); vec3 v = normalize(vw - chl_e);
	if (dot(n, v) > 0.0) n = -n;
	float nv = max(0.0, dot(n, -v)), fr = 0.05 + 0.95 * pow(1.0 - nv, 5.0);
	vec3 r = reflect(v, n);
	float sp = 0.0;
	for (int i = 0; i < 8; i++) sp += pow(max(0.0, dot(r, normalize(vec3(LXY[i], LZ) - vw))), 500.0);
	vec3 c = env_refl(r) * 0.95 + vec3(1.0) * sp * 1.5;
	// its edges catch the light (the cut polycarbonate: a bright line round it), the clip along its top is dark
	float fu = fwidth(UV.x) * 1.5 + 1e-4, fv = fwidth(UV.y) * 1.5 + 1e-4;
	float edge = max(1.0 - smoothstep(0.0, 0.04 + fv, UV.y), max(1.0 - smoothstep(0.0, 0.025 + fu, UV.x), smoothstep(0.975 - fu, 1.0, UV.x)));
	float clip = smoothstep(0.84 - fv, 0.86 + fv, UV.y);
	float a = clamp(0.16 + 0.75 * fr + 0.9 * sp + 0.55 * edge, 0.0, 0.92);
	c = mix(mix(c * vec3(0.94, 0.97, 1.0), vec3(0.92, 0.95, 1.0), edge * 0.7), vec3(0.06, 0.065, 0.075) + vec3(0.5) * sp, clip);
	ALBEDO = chl_grade(c, vD);
	ALPHA = mix(a, 0.96, clip);
}
