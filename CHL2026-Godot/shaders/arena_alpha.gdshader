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
		if (UV.y > -1.0) {   // (a pane: UV how far round the rink, how high up the glass)
			// each pane sits at its own slight angle in its posts, so each throws back its own light: a soft band of the
			// rafters' banks high on it (sliding as the camera moves), the bright ice in its foot, and low down the
			// smudges and puck marks
			float pid = floor(UV.x / 8.0 + 0.5); float tilt = chl_hash(pid * 3.7 + 0.4) - 0.5;
			vec3 r = reflect(v, n);
			float band = exp(-pow((UV.y / 5.5 - 0.66 - tilt * 0.3 + 0.4 * r.z) * 3.2, 2.0)) * (0.55 + 0.45 * chl_hash(pid * 1.3));
			float foot = 1.0 - smoothstep(0.0, 1.4, UV.y);
			float sm = smoothstep(0.6, 0.92, chl_noise(vec2(UV.x * 0.8, UV.y * 1.7) + pid)) * (1.0 - smoothstep(0.6, 3.2, UV.y));
			c.a = clamp(c.a * (0.8 + 0.4 * streak) + f * 0.2 + band * 0.07 + foot * 0.05 + sm * 0.07, 0.0, 0.48);
			c.rgb = mix(c.rgb, vec3(0.95, 0.97, 1.0), clamp(f * 0.6 + band * 0.55 + foot * 0.5 + sm * 0.4, 0.0, 1.0));
		} else {
			c.a = clamp(c.a * (0.8 + 0.4 * streak) + f * 0.12, 0.0, 0.5);
			c.rgb = mix(c.rgb, vec3(0.92, 0.96, 1.0), f * 0.5);
		}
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
