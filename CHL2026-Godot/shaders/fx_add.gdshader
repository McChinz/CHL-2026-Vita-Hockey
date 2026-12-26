// Light added over a game's picture (nat_fx.gd), with the game's camera: the goal lamps' glow and the beams they
// sweep round, the red they throw on the ice behind the net, the camera flashes in the stands (one MultiMesh:
// INSTANCE_CUSTOM size, how much is left, -, a seed) and the shot target's halo. The broadcast glow (broadcast.gd)
// blooms them too: they're on its layer.
shader_type spatial;
render_mode unshaded, cull_disabled, skip_vertex_transform, shadows_disabled, fog_disabled, blend_add, depth_draw_never;

#include "res://shaders/chl.gdshaderinc"

uniform float kind = 0.0;   // 0 a glow facing the camera, 1 the camera flashes, 2 a beam (UV.x along, UV.y across), 3 light lying on the ice
uniform vec4 rc = vec4(1.0);                 // its colour, a: how strong
uniform vec4 rp = vec4(1.0, 0.0, 0.0, 0.0);  // a glow: its radius, a star's strength; on the ice: its half-lengths

varying vec2 q;
varying vec4 cu;

void vertex() {
	vec3 o = MODEL_MATRIX[3].xyz, w;
	vec3 f = normalize(chl_f), r = normalize(cross(f, vec3(0.0, 0.0, 1.0))), u = cross(r, f);
	cu = vec4(0.0);
	if (kind < 0.5) { w = o + (r * VERTEX.x + u * VERTEX.y) * rp.x - f * 0.5; q = VERTEX.xy; }
	else if (kind < 1.5) { cu = INSTANCE_CUSTOM; w = o + (r * VERTEX.x + u * VERTEX.y) * cu.x; q = VERTEX.xy; }
	else if (kind < 2.5) { w = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz; q = UV; }
	else { w = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz; q = VERTEX.xy; }
	vec4 p = chl_pos(w);
	p.y *= sign(PROJECTION_MATRIX[1][1]); p.z = -p.z;
	POSITION = p;
}

void fragment() {
	vec3 c = rc.rgb; float a = 0.0;
	if (kind < 0.5) {
		float d2 = dot(q, q);
		a = (exp(-d2 * 9.0) * 0.7 + exp(-d2 * 3.0) * 0.3) * (1.0 - smoothstep(0.8, 1.0, sqrt(d2)));
		a += rp.y * (exp(-abs(q.y) * 70.0) * (1.0 - abs(q.x)) + exp(-abs(q.x) * 70.0) * (1.0 - abs(q.y)));
		a *= rc.a;
	} else if (kind < 1.5) {
		// a flash: a white-hot point, a cool halo round it and a four-pointed glint
		float d2 = dot(q, q), k = cu.y;
		float core = exp(-d2 * 45.0), halo = exp(-d2 * 9.0) * 0.22;
		float star = (exp(-abs(q.y) * 90.0) * pow(max(0.0, 1.0 - abs(q.x)), 2.0) + exp(-abs(q.x) * 90.0) * pow(max(0.0, 1.0 - abs(q.y)), 2.0)) * 0.65;
		c = mix(vec3(0.78, 0.84, 1.0), vec3(1.0, 0.98, 0.94), clamp(core * 2.0 + star, 0.0, 1.0));
		a = (core + halo + star) * k * (1.0 - smoothstep(0.85, 1.0, sqrt(d2)));
	} else if (kind < 2.5) {
		// a beam: brightest at the lamp, fading out along it and to its edges
		a = rc.a * (1.0 - q.x) * (1.0 - q.x) * exp(-q.y * q.y * 3.0) * smoothstep(0.0, 0.04, q.x);
	} else {
		float d2 = dot(q / max(rp.xy, vec2(1e-3)), q / max(rp.xy, vec2(1e-3)));
		a = rc.a * exp(-d2 * 2.6) * (1.0 - smoothstep(0.7, 1.0, d2));
	}
	ALBEDO = c;
	ALPHA = clamp(a, 0.0, 1.0);
}
