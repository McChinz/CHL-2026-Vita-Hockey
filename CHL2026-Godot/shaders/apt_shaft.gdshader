// Sunbeams (scripts/apt): the afternoon light through each window as a soft column of haze - additive, brightest
// in its middle and near the window, fading as it goes (the floor and walls cut it off where it meets them).
shader_type spatial;
render_mode unshaded, blend_add, depth_draw_never, cull_disabled, shadows_disabled, fog_disabled;

uniform vec3 col : source_color = vec3(1.0, 0.78, 0.5);
uniform float k = 0.18;

void fragment() {
	float across = pow(sin(clamp(UV.x, 0.0, 1.0) * PI), 1.6);
	float along = pow(1.0 - clamp(UV.y, 0.0, 1.0), 1.4);
	float dust = 0.85 + 0.15 * sin(UV.y * 40.0 + TIME * 0.3) * sin(UV.x * 23.0 - TIME * 0.2);
	ALBEDO = col * across * along * dust * k;
}
