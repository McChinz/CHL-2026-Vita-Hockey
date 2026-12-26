// The apartment's glass (scripts/apt): windows, the shower's frosted panel, a smoked table top, bottles. Lit (the
// bulbs and the sun catch it), see-through but more of a mirror toward its edges.
shader_type spatial;
render_mode blend_mix, depth_draw_never, cull_disabled, diffuse_burley, specular_schlick_ggx, shadows_disabled;

uniform vec4 tint : source_color = vec4(0.85, 0.92, 0.95, 0.08);
uniform float edge = 0.35;      // (how much more it shows at a glancing look)
uniform float rough = 0.04;
uniform float frost = 0.0;      // (frosted: milky all over)

vec3 lin(vec3 c) { return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(0.04045, c)); }

void fragment() {
	float f = pow(1.0 - clamp(abs(dot(NORMAL, VIEW)), 0.0, 1.0), 4.0);
	ALBEDO = tint.rgb * lin(COLOR.rgb);
	ALPHA = clamp(tint.a + f * edge + frost, 0.0, 0.95);
	ROUGHNESS = rough; SPECULAR = 0.9; METALLIC = 0.0;
}
