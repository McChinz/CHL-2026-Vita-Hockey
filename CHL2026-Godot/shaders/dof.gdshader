// Depth of field's measure (broadcast.gd): the Compatibility renderer can't read the depth buffer back, so the depth
// is written into the frame's alpha instead. Six screen-wide veils, square to the game's camera at steps behind what
// it's on (focus x 1.35, 1.75 ... 3.35), each drawn only where the scene lies farther (the depth test) and multiplying
// the alpha there by .8: a point's alpha says how many lie in front of it - 1 in focus, .26 far behind. post_tv.gdshader
// reads it. One mesh of six quads (UV.x: which), drawn after everything else (render_priority); never in the shadows'
// camera (its layer).
shader_type spatial;
render_mode unshaded, blend_mul, depth_draw_never, cull_disabled, skip_vertex_transform, shadows_disabled, fog_disabled;

#include "res://shaders/chl.gdshaderinc"

uniform float focus = 20.0;     // how far ahead (feet) the camera's subject is
uniform float on = 0.0;

void vertex() {
	float d = focus * (1.35 + 0.4 * UV.x);
	vec4 c = chl_pos(chl_e + chl_f * d);
	vec4 p = vec4(VERTEX.xy * c.w, c.z, c.w);
	p.y *= sign(PROJECTION_MATRIX[1][1]); p.z = -p.z;
	POSITION = on > 0.5 && PROJECTION_MATRIX[3][3] < 0.5 ? p : vec4(2.0, 2.0, 2.0, 1.0);
}

void fragment() {
	ALBEDO = vec3(1.0);
	ALPHA = 0.8;
}
