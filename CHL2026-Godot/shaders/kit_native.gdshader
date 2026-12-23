// The players in a game, drawn by Godot for the C++ game (natives.gd): skinned on the GPU, but placed with the game's
// own camera (its clip matrix, so they sit exactly where the game puts everything else it draws - the rink, their
// shadows, numbers and rings) and lit by the game's own light rig (sk_draw3d.cpp lightAt: the rafters' key light, the
// fill from the camera, the bounce off the ice, a rim round every outline, a sheen), worked out for every pixel. Then
// the game's broadcast grade and the haze at the far end, as on everything else in its 3D.
// The models' space is turned into the game's (feet, z up) by the parent node (natives.gd), so MODEL_MATRIX takes a
// point straight into the game's world.
shader_type spatial;
render_mode unshaded, cull_disabled, skip_vertex_transform, shadows_disabled, fog_disabled;

global uniform mat4 chl_m;
global uniform vec4 chl_vs;
global uniform vec3 chl_f;
global uniform vec3 chl_half;
uniform sampler2D pal : filter_nearest, repeat_disable;
uniform sampler2D tex : filter_linear_mipmap, repeat_enable;
uniform float use_pal = 1.0;
uniform float use_tex = 0.0;
uniform vec4 flat_col = vec4(1.0);
uniform float gloss = 0.1;
uniform float mirror = 0.0;        // (the next pass: his reflection, upside down under the polished ice)

varying vec3 wn;
varying float v_slot;
varying float v_ao;
varying float vD;

void vertex() {
	vec3 w = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	wn = mat3(MODEL_MATRIX) * NORMAL;
	if (mirror > 0.5) w.z = -w.z;
	vec4 p = chl_m * vec4(w, 1.0);
	vD = p.w;
	p.xy = p.xy * chl_vs.xy + chl_vs.zw * p.w;
	p.y *= sign(PROJECTION_MATRIX[1][1]);
	p.z = -p.z;
	POSITION = p;
	v_slot = UV2.x;
	v_ao = UV2.y;
}


void fragment() {
	vec3 n = normalize(wn);
	if (dot(n, chl_f) > 0.0) n = -n;   // (the side facing the camera)
	vec3 c = use_pal > 0.5 ? texelFetch(pal, ivec2(int(v_slot + 0.5), 0), 0).rgb : flat_col.rgb;
	float ao = use_pal > 0.5 ? clamp(v_ao, 0.0, 1.0) : 1.0;
	if (use_tex > 0.5) c *= texture(tex, UV).rgb;
	vec3 L = normalize(vec3(-0.35, 0.45, 1.0));
	float key = max(0.0, dot(n, L)), fc = -dot(n, chl_f), fill = max(0.0, fc), hemi = 0.5 + 0.5 * n.z;
	float k = 0.3 + 0.15 * hemi + 0.48 * key + 0.18 * fill;
	float hv = max(0.0, dot(n, chl_half)), sh = pow(hv, 12.0) * gloss;
	float rm = 1.0 - min(1.0, abs(fc)); rm = rm * rm * rm * (0.07 + 0.13 * hemi);
	float t = key - 0.55 * fill;
	k *= ao; float sp = (sh + rm) * ao;
	vec3 x = vec3(c.r * k * (1.0 + 0.075 * t) + sp, c.g * k + sp, c.b * k * (1.0 - 0.085 * t) + sp * 1.04);
	x = clamp(x, 0.0, 1.0);
	float l = dot(x, vec3(0.299, 0.587, 0.114)); x = mix(vec3(l), x, 1.1);
	x = clamp(x, 0.0, 1.0); x = mix(x, x * x * (3.0 - 2.0 * x), 0.32 * (1.0 - smoothstep(0.55, 0.9, l)));
	x = x * (1.0 - 0.07 * smoothstep(0.7, 1.0, l));
	x *= mix(vec3(0.965, 0.985, 1.035), vec3(1.025, 1.0, 0.97), smoothstep(0.25, 0.85, l));
	if (mirror > 0.5) x = x * 0.78 + vec3(8.0, 12.0, 20.0) / 255.0;   // (dimmed and cooled, as the ice shows it)
	float f = smoothstep(110.0, 340.0, vD) * 0.28; x = mix(x, vec3(0.50, 0.56, 0.66), f);
	ALBEDO = clamp(x, 0.0, 1.0);   // (as it is: the Compatibility renderer works in the screen's own colours)
}
