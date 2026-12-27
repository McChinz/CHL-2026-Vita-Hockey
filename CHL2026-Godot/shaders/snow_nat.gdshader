// The snow off the skates in a game (nat_fx.gd): one MultiMesh, a puff facing the camera for each bit the game keeps
// (INSTANCE_CUSTOM: its size, how much is left 0..1, a seed). A lumpy white clump with a darker rim (so it reads over
// white ice) in a soft cool mist that grows as it fades.
shader_type spatial;
render_mode unshaded, cull_disabled, skip_vertex_transform, shadows_disabled, fog_disabled, blend_mix, depth_draw_never;

#include "res://shaders/chl.gdshaderinc"

varying vec2 q;
varying vec4 cu;
varying float vD;

void vertex() {
	cu = INSTANCE_CUSTOM; vec3 o = MODEL_MATRIX[3].xyz;
	vec3 f = normalize(chl_f), r = normalize(cross(f, vec3(0.0, 0.0, 1.0))), u = cross(r, f);
	float R = cu.x * (3.0 - 1.3 * cu.y);   // (the mist's size: the quad)
	vec3 w = o + (r * VERTEX.x + u * VERTEX.y) * R - f * 0.3;
	q = VERTEX.xy;
	vec4 p = chl_pos(w); vD = p.w;
	p.y *= sign(PROJECTION_MATRIX[1][1]); p.z = -p.z;
	POSITION = p;
}

void fragment() {
	float k = cu.y, sz = cu.x, R = sz * (3.0 - 1.3 * k), rs = sz * (0.6 + 0.4 * k) / R;
	float d = length(q), an = atan(q.y, q.x);
	float lump = 1.0 + 0.2 * sin(an * 3.0 + cu.z * 6.28) + 0.1 * sin(an * 7.0 + cu.z * 17.0);
	float e = rs * lump;
	float mist = exp(-d * d * 4.5) * 0.13 * k * (1.0 - smoothstep(0.85, 1.0, d));
	float core = 1.0 - smoothstep(e * 0.6, e, d);
	vec3 c = mix(vec3(0.667, 0.729, 0.824), vec3(0.99, 0.995, 1.0), core);
	c = mix(c, vec3(0.47, 0.55, 0.67), 0.55 * smoothstep(e * 0.45, e * 0.95, d) * core);
	ALBEDO = chl_grade(c, vD);
	ALPHA = clamp(max(mist, core * 0.95 * k), 0.0, 1.0);
}
