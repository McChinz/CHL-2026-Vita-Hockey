// The crowd in the stands: the picture of people (made at start: scripts/arena.gd), a little darker up in the high
// rows, and a slow shuffle so they don't look painted on.
shader_type spatial;
render_mode diffuse_burley, specular_disabled, cull_disabled;

uniform sampler2D people : source_color, filter_linear_mipmap, repeat_enable;
uniform float bob = 0.0;

void fragment() {
	vec2 uv = UV;
	uv.y += sin(uv.x * 37.0 + bob * 2.3) * 0.004;
	vec3 c = texture(people, uv).rgb;
	ALBEDO = c * 0.6 * mix(1.0, 0.5, clamp(UV2.y, 0.0, 1.0));   // (the stands are lit less than the ice)
	ROUGHNESS = 0.9;
}
