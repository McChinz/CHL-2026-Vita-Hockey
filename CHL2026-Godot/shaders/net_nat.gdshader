// A net's mesh (net.gdshaderinc), see-through over whatever is behind it.
shader_type spatial;
render_mode unshaded, cull_disabled, skip_vertex_transform, shadows_disabled, fog_disabled, blend_mix, depth_draw_never;

#include "res://shaders/net.gdshaderinc"

void vertex() {
	vec3 w = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	vn = normalize(mat3(MODEL_MATRIX) * NORMAL);
	w = net_place(w, vn, UV2);
	vw = w; vao = COLOR.a;
	vec4 p = chl_pos(w); vD = p.w;
	p.y *= sign(PROJECTION_MATRIX[1][1]); p.z = -p.z;
	POSITION = p;
}

void fragment() {
	float prof; float k = net_cords(UV, prof);
	vec3 c = COLOR.rgb * (0.7 + 0.3 * prof) * mix(0.82, 1.0, vao);
	c = chl_light_arena(c, normalize(vn), 0.05);
	ALBEDO = chl_grade(c, vD);
	ALPHA = k * 0.96;
}
