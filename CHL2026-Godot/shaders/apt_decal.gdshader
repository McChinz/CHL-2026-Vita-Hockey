// The apartment's marks (scripts/apt): holes and cracks in the drywall, stains, scuffs, the soft shadow under a
// thing - a picture with its own alpha laid a hair off the surface, lit like the surface under it.
shader_type spatial;
render_mode blend_mix, depth_draw_never, cull_back, diffuse_burley, specular_schlick_ggx;

uniform sampler2D tex : source_color, hint_default_white, filter_linear_mipmap, repeat_disable;
uniform float rough = 0.9;

vec3 lin(vec3 c) { return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(0.04045, c)); }

void vertex() { POSITION = PROJECTION_MATRIX * (MODELVIEW_MATRIX * vec4(VERTEX, 1.0)); POSITION.z += 0.00002 * POSITION.w; }

void fragment() {
	vec4 t = texture(tex, UV);
	ALBEDO = lin(COLOR.rgb) * t.rgb; ALPHA = t.a * COLOR.a; ROUGHNESS = rough; SPECULAR = 0.3;
}
