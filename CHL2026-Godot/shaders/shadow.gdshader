// The soft dark round a player's skates: the light from the whole roof blocked by his body (so he stands ON the
// ice). A flat disc laid on the ice, darkest in the middle, fading to nothing at its edge.
shader_type spatial;
render_mode unshaded, blend_mix, depth_draw_never, cull_disabled, shadows_disabled;

uniform float strength = 0.5;

void fragment() {
	float r = length(UV - vec2(0.5)) * 2.0;
	float a = 1.0 - smoothstep(0.0, 1.0, r);
	ALBEDO = vec3(0.0);
	ALPHA = strength * a * a;
}
