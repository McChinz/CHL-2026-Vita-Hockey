// The ice: the painted sheet (lines, circles, snow at the boards) with the skate marks over it at two sizes - long
// strides and tight turns - so it never reads as a repeat. Polished and glossy where it's clean, duller in the cuts.
shader_type spatial;
render_mode diffuse_burley, specular_schlick_ggx;

uniform sampler2D sheet : source_color, filter_linear_mipmap_anisotropic, repeat_disable;
uniform sampler2D cuts : filter_linear_mipmap_anisotropic, repeat_enable;
uniform vec2 rink_ft = vec2(200.0, 85.0);
uniform float cut_k = 0.6;

varying vec2 v_ft;

void vertex() {
	v_ft = UV * rink_ft;
}

void fragment() {
	vec3 c = texture(sheet, UV).rgb;
	float k1 = texture(cuts, v_ft / 11.0).r - 0.5;
	float k2 = texture(cuts, v_ft.yx / 27.0 + vec2(0.37, 0.71)).r - 0.5;
	float k = k1 * 0.85 + k2 * 0.65;
	ALBEDO = c * (1.0 + k * cut_k);
	ROUGHNESS = clamp(0.1 + abs(k) * 0.9, 0.08, 0.6);
	SPECULAR = 0.65;
}
