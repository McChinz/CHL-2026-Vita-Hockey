// The arena's see-through parts in a game (nat_arena.gd): the glass round the rink (clearer face on, a sheen across
// it the flatter you look, its top edge catching the light), the stanchions that hold it, and the nets' mesh (its
// cords worked out for each pixel, so they stay fine however close the camera comes).
// COLOR: the colour and how see-through; UV: the mesh's cords (one a unit).
shader_type spatial;
render_mode unshaded, cull_disabled, skip_vertex_transform, shadows_disabled, fog_disabled, blend_mix, depth_draw_never;

#include "res://shaders/chl.gdshaderinc"

uniform float kind = 0.0;          // 0 the glass, 1 a net's mesh, 2 plain
uniform float cord = 0.06;         // (the mesh: the cords' half width, in cords)

varying vec3 vw;
varying vec3 vn;
varying float vD;

void vertex() {
	vw = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	vn = normalize(mat3(MODEL_MATRIX) * NORMAL);
	vec4 p = chl_pos(vw); vD = p.w;
	p.y *= sign(PROJECTION_MATRIX[1][1]); p.z = -p.z;
	POSITION = p;
}

void fragment() {
	vec4 c = COLOR;
	vec3 n = normalize(vn); vec3 v = normalize(vw - chl_e);
	if (kind < 0.5) {
		float f = pow(1.0 - abs(dot(n, v)), 5.0);
		float streak = 0.5 + 0.5 * sin(vw.x * 0.21 + vw.y * 0.17 + vw.z * 0.9);
		c.a = clamp(c.a * (0.8 + 0.4 * streak) + f * 0.12, 0.0, 0.4);
		c.rgb = mix(c.rgb, vec3(0.92, 0.96, 1.0), f * 0.5);
	} else if (kind < 1.5) {
		vec2 g = abs(fract(UV + 0.5) - 0.5); float d = min(g.x, g.y);
		float w = fwidth(d) * 0.9 + 1e-4;
		float k = 1.0 - smoothstep(cord - w, cord + w, d);
		k = mix(k, 0.35, smoothstep(0.25, 0.6, fwidth(UV.x) + fwidth(UV.y)));   // (far away the cords blur into a haze)
		c.rgb = chl_light_arena(c.rgb, n, 0.1);
		c.a = mix(c.a, 0.95, k);
	} else {
		c.rgb = chl_light_arena(c.rgb, n, 0.3);
	}
	ALBEDO = chl_grade(c.rgb, vD);
	ALPHA = c.a;
}
