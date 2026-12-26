// Build mode: what you're looking at (scripts/apt), drawn again over itself - a soft pulsing rim of light.
shader_type spatial;
render_mode unshaded, blend_add, depth_draw_never, cull_back, shadows_disabled, fog_disabled;

uniform vec3 col : source_color = vec3(0.35, 0.75, 1.0);
uniform float k = 1.0;

void fragment() {
	float f = pow(1.0 - clamp(abs(dot(NORMAL, VIEW)), 0.0, 1.0), 2.2);
	float p = 0.65 + 0.35 * sin(TIME * 4.5);
	ALBEDO = col * (0.14 + 0.8 * f) * p * k;
}
